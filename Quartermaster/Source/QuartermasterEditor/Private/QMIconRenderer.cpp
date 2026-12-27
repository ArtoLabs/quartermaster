// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMIconRenderer.h"

#include "AssetCompilingManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ContentStreaming.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureCube.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Items/QMItemDefinition.h"
#include "Math/Float16Color.h"
#include "Misc/App.h"
#include "Misc/ObjectThumbnail.h"
#include "Misc/PackageName.h"
#include "ObjectTools.h"
#include "PreviewScene.h"
#include "QMAssetFacts.h"
#include "ShaderCompiler.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	constexpr float IconFieldOfView = 20.f;

	/** Empty border around the item, as a fraction of the shorter side of the icon. */
	constexpr float IconMargin = 0.045f;

	/** A studio with a transparent background. */
	class FIconScene : public FPreviewScene
	{
	public:
		FIconScene()
			: FPreviewScene(ConstructionValues().SetCreatePhysicsScene(false).SetTransactional(false).SetForceMipsResident(true).AllowAudioPlayback(false).SetSkyBrightness(1.6f))
		{
			// The camera looks along the negative X axis. Positive Y is on the left side of the picture.
			DirectionalLight->SetWorldRotation(FVector(-0.9f, -0.75f, -1.f).Rotation());
			DirectionalLight->SetIntensity(4.2f);
			DirectionalLight->SetLightColor(FLinearColor(1.f, 0.95f, 0.88f));
			AddLight(FVector(-1.f, 1.f, -0.15f), 1.1f, FLinearColor(0.78f, 0.87f, 1.f));
			AddLight(FVector(1.f, 0.5f, -0.55f), 2.f, FLinearColor(0.85f, 0.92f, 1.f));
			if (UTextureCube* Sky = LoadObject<UTextureCube>(nullptr, TEXT("/Engine/MapTemplates/Sky/DaylightAmbientCubemap.DaylightAmbientCubemap")))
			{
				SetSkyCubemap(Sky);
			}

			Camera = NewObject<USceneCaptureComponent2D>(GetTransientPackage(), NAME_None, RF_Transient);
			Camera->bCaptureEveryFrame = false;
			Camera->bCaptureOnMovement = false;
			Camera->FOVAngle = IconFieldOfView;
			Camera->CaptureSource = SCS_SceneColorHDR;
			Camera->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
			Camera->ShowFlags.SetAtmosphere(false);
			Camera->ShowFlags.SetFog(false);
			Camera->ShowFlags.SetGlobalIllumination(false);
			Camera->ShowFlags.SetLumenGlobalIllumination(false);
			Camera->ShowFlags.SetLumenReflections(false);
			Camera->ShowFlags.SetScreenSpaceReflections(false);
			Camera->ShowFlags.SetAmbientOcclusion(false);
			Camera->ShowFlags.SetMotionBlur(false);
			Camera->ShowFlags.SetEyeAdaptation(false);
			Camera->ShowFlags.SetBloom(false);
			AddComponent(Camera, FTransform::Identity);
		}

		/** Puts the item in front of the camera. Returns its size, or an invalid box if there is nothing to see. */
		FBox ShowItem(const UQMItemDefinition& Item)
		{
			UObject* Mesh = Item.WorldMesh.LoadSynchronous();
			UClass* ActorClass = Item.WorldActorClass.LoadSynchronous();
			if (ActorClass)
			{
				FActorSpawnParameters Parameters;
				Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				Parameters.ObjectFlags = RF_Transient;
				Actor = GetWorld()->SpawnActor<AActor>(ActorClass, FTransform::Identity, Parameters);
			}
			if (Actor)
			{
				TInlineComponentArray<UMeshComponent*> Components(Actor);
				for (UMeshComponent* Component : Components)
				{
					if (Component->IsVisible() && !Component->bHiddenInGame && !Component->IsEditorOnly())
					{
						Meshes.Add(Component);
					}
				}
			}
			if (Meshes.Num() == 0)
			{
				if (UStaticMesh* StaticMesh = Cast<UStaticMesh>(Mesh))
				{
					UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(GetTransientPackage(), NAME_None, RF_Transient);
					Component->SetStaticMesh(StaticMesh);
					Meshes.Add(Component);
				}
				else if (USkeletalMesh* SkeletalMesh = Cast<USkeletalMesh>(Mesh))
				{
					USkeletalMeshComponent* Component = NewObject<USkeletalMeshComponent>(GetTransientPackage(), NAME_None, RF_Transient);
					Component->SetSkeletalMeshAsset(SkeletalMesh);
					Meshes.Add(Component);
				}
				if (Meshes.Num() > 0)
				{
					AddComponent(Meshes[0], FTransform(FQuat::Identity, FVector::ZeroVector, Item.WorldScale));
				}
			}

			FBox Box(ForceInit);
			for (UMeshComponent* Component : Meshes)
			{
				if (UStaticMeshComponent* StaticMesh = Cast<UStaticMeshComponent>(Component))
				{
					// The details of Nanite meshes arrive over several frames. The simplified mesh is there at once.
					StaticMesh->bForceDisableNanite = true;
					StaticMesh->ForcedLodModel = 1;
				}
				else if (USkeletalMeshComponent* SkeletalMesh = Cast<USkeletalMeshComponent>(Component))
				{
					SkeletalMesh->SetForcedLOD(1);
				}
				Component->SetTextureForceResidentFlag(true);
				Component->MarkRenderStateDirty();
				Camera->ShowOnlyComponents.Add(Component);
				Box += Component->Bounds.GetBox();
			}
			return Box;
		}

		/** Turns everything around a point. */
		void Turn(const FVector& Center, const FQuat& Rotation)
		{
			const FTransform Transform = FTransform(-Center) * FTransform(Rotation);
			if (Actor)
			{
				Actor->SetActorTransform(Actor->GetActorTransform() * Transform);
				return;
			}
			for (UMeshComponent* Component : Meshes)
			{
				Component->SetWorldTransform(Component->GetComponentTransform() * Transform);
			}
		}

		void Capture(float Radius, UTextureRenderTarget2D& Target)
		{
			const float Distance = Radius / FMath::Sin(FMath::DegreesToRadians(IconFieldOfView * 0.5f));
			Camera->SetWorldLocationAndRotation(FVector(Distance, 0.f, 0.f), FRotator(0.f, 180.f, 0.f));
			Camera->TextureTarget = &Target;
			// Worlds without a level do not do this on their own.
			SkyLight->SetCaptureIsDirty();
			USkyLightComponent::UpdateSkyCaptureContents(GetWorld());

			// The first picture only makes sure that all textures and shaders are there. Shaders are not compiled before they are used.
			for (int32 Index = 0; Index < 3; ++Index)
			{
				Camera->CaptureScene();
				FlushRenderingCommands();
				FAssetCompilingManager::Get().FinishAllCompilation();
				if (GShaderCompilingManager)
				{
					GShaderCompilingManager->FinishAllCompilation();
				}
				IStreamingManager::Get().StreamAllResources(3.f);
			}
		}

		virtual void AddReferencedObjects(FReferenceCollector& Collector) override
		{
			FPreviewScene::AddReferencedObjects(Collector);
			Collector.AddReferencedObject(Camera);
			Collector.AddReferencedObject(Actor);
			Collector.AddReferencedObjects(Meshes);
		}

	private:
		void AddLight(const FVector& Direction, float Intensity, const FLinearColor& Color)
		{
			UDirectionalLightComponent* Light = NewObject<UDirectionalLightComponent>(GetTransientPackage(), NAME_None, RF_Transient);
			Light->Intensity = Intensity;
			Light->LightColor = Color.ToFColor(true);
			Light->CastShadows = false;
			AddComponent(Light, FTransform(Direction.Rotation()));
		}

		TObjectPtr<USceneCaptureComponent2D> Camera = nullptr;
		TObjectPtr<AActor> Actor = nullptr;
		TArray<TObjectPtr<UMeshComponent>> Meshes;
	};

	/**
	 * Finds the side from which an object is recognized best. Long objects show their broad side and stand upright, lie on
	 * their side, or lean if there is only a square for them. Everything else is seen from slightly above.
	 */
	FQuat ChooseView(const FBox& Box, const FIntPoint& Size)
	{
		const FVector Extent = Box.GetSize();
		if (!FQMAssetFacts::IsLong(Extent))
		{
			const bool bFlat = Extent.Z < FMath::Max(Extent.X, Extent.Y) * 0.3f;
			return FRotator(bFlat ? -52.f : -20.f, 0.f, 0.f).Quaternion() * FRotator(0.f, 35.f, 0.f).Quaternion();
		}
		const int32 Long = Extent.X >= Extent.Y && Extent.X >= Extent.Z ? 0 : (Extent.Y >= Extent.Z ? 1 : 2);
		const int32 Wide = Extent[(Long + 1) % 3] >= Extent[(Long + 2) % 3] ? (Long + 1) % 3 : (Long + 2) % 3;
		const int32 Thin = 3 - Long - Wide;

		// What stands in the world stands in the picture. Otherwise the pivot is usually at the handle, so the other end is the tip.
		const double Tip = Long != 2 && Box.GetCenter()[Long] < -Extent[Long] * 0.05 ? -1.0 : 1.0;
		const bool bLying = Size.X > Size.Y;
		FMatrix Axes = FMatrix::Identity;
		Axes.SetAxis(Long, (bLying ? FVector(0.0, -1.0, 0.0) : FVector(0.0, 0.0, 1.0)) * Tip);
		Axes.SetAxis(Wide, bLying ? FVector(0.0, 0.0, 1.0) : FVector(0.0, 1.0, 0.0));
		Axes.SetAxis(Thin, FVector(1.0, 0.0, 0.0));
		if (Axes.Determinant() < 0.0)
		{
			// The front or the upper side stays visible.
			Axes.SetAxis(Wide, bLying ? FVector(0.0, 0.0, -1.0) : FVector(0.0, -1.0, 0.0));
		}
		FQuat View = Axes.ToQuat();

		// A slight turn shows that the object has some depth.
		View = FQuat(bLying ? FVector::YAxisVector : FVector::ZAxisVector, FMath::DegreesToRadians(24.0)) * View;
		if (Size.X == Size.Y)
		{
			View = FQuat(FVector::XAxisVector, FMath::DegreesToRadians(45.0)) * View;
		}
		return View;
	}

	/** The same curve as in the material for previews. */
	float MapTone(float Value)
	{
		return FMath::Clamp((Value * (2.51f * Value + 0.03f)) / (Value * (2.43f * Value + 0.59f) + 0.14f), 0.f, 1.f);
	}

	/** Cuts out what is visible and scales it to the size of the icon. Colors are multiplied by the opacity. */
	bool ScaleToFit(const TArray<FFloat16Color>& Source, int32 SourceSize, const FIntPoint& Size, TArray<FLinearColor>& OutPixels)
	{
		FIntRect Visible(SourceSize, SourceSize, 0, 0);
		for (int32 Y = 0; Y < SourceSize; ++Y)
		{
			for (int32 X = 0; X < SourceSize; ++X)
			{
				// The alpha channel of the scene color contains the inverse opacity.
				if (Source[Y * SourceSize + X].A.GetFloat() < 0.97f)
				{
					Visible.Include(FIntPoint(X, Y));
				}
			}
		}
		if (Visible.Width() < 2 || Visible.Height() < 2)
		{
			return false;
		}
		const float Margin = FMath::Min(Size.X, Size.Y) * IconMargin;
		const FVector2f Room(Size.X - Margin * 2.f, Size.Y - Margin * 2.f);
		const float Step = FMath::Max((Visible.Width() + 1) / Room.X, (Visible.Height() + 1) / Room.Y);
		const FVector2f Center((Visible.Min.X + Visible.Max.X + 1) * 0.5f, (Visible.Min.Y + Visible.Max.Y + 1) * 0.5f);

		OutPixels.SetNumUninitialized(Size.X * Size.Y);
		const int32 Samples = FMath::Clamp(FMath::CeilToInt32(Step), 1, 8);
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				FLinearColor Sum(0.f, 0.f, 0.f, 0.f);
				for (int32 Sample = 0; Sample < Samples * Samples; ++Sample)
				{
					const float OffsetX = X + (Sample % Samples + 0.5f) / Samples - Size.X * 0.5f;
					const float OffsetY = Y + (Sample / Samples + 0.5f) / Samples - Size.Y * 0.5f;
					const int32 SourceX = FMath::FloorToInt32(Center.X + OffsetX * Step);
					const int32 SourceY = FMath::FloorToInt32(Center.Y + OffsetY * Step);
					if (SourceX >= 0 && SourceY >= 0 && SourceX < SourceSize && SourceY < SourceSize)
					{
						const FLinearColor Pixel = Source[SourceY * SourceSize + SourceX].GetFloats();
						const float Opacity = FMath::Clamp(1.f - Pixel.A, 0.f, 1.f);
						if (Opacity > 0.f)
						{
							// Mapping every sample on its own keeps bright edges smooth.
							Sum += FLinearColor(MapTone(Pixel.R / Opacity), MapTone(Pixel.G / Opacity), MapTone(Pixel.B / Opacity)) * Opacity;
						}
					}
				}
				OutPixels[Y * Size.X + X] = Sum / static_cast<float>(Samples * Samples);
			}
		}
		return true;
	}

	/** Adds a soft shadow, which separates dark items from dark slots, and converts the picture for a texture. */
	void Finish(const TArray<FLinearColor>& Source, const FIntPoint& Size, TArray<FColor>& OutPixels)
	{
		constexpr float ShadowStrength = 0.55f;
		const int32 Radius = FMath::Max(2, FMath::Min(Size.X, Size.Y) / 64);
		const int32 Offset = Radius;
		TArray<float> Shadow;
		TArray<float> Blurred;
		Shadow.SetNumZeroed(Size.X * Size.Y);
		Blurred.SetNumZeroed(Size.X * Size.Y);
		for (int32 Index = 0; Index < Shadow.Num(); ++Index)
		{
			Shadow[Index] = Source[Index].A;
		}
		for (int32 Pass = 0; Pass < 4; ++Pass)
		{
			// Two passes in each direction come close to a gaussian blur.
			const FIntPoint Direction = Pass % 2 == 0 ? FIntPoint(1, 0) : FIntPoint(0, 1);
			for (int32 Y = 0; Y < Size.Y; ++Y)
			{
				for (int32 X = 0; X < Size.X; ++X)
				{
					float Sum = 0.f;
					for (int32 Step = -Radius; Step <= Radius; ++Step)
					{
						const FIntPoint Position = FIntPoint(X, Y) + Direction * Step;
						Sum += Position.X >= 0 && Position.Y >= 0 && Position.X < Size.X && Position.Y < Size.Y ? Shadow[Position.Y * Size.X + Position.X] : 0.f;
					}
					Blurred[Y * Size.X + X] = Sum / (Radius * 2 + 1);
				}
			}
			Swap(Shadow, Blurred);
		}

		OutPixels.SetNumUninitialized(Size.X * Size.Y);
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				const FLinearColor& Pixel = Source[Y * Size.X + X];
				const float Below = Y >= Offset ? Shadow[(Y - Offset) * Size.X + X] * ShadowStrength : 0.f;
				const float Opacity = Pixel.A + Below * (1.f - Pixel.A);
				const FLinearColor Color = Opacity > 0.f ? FLinearColor(Pixel.R / Opacity, Pixel.G / Opacity, Pixel.B / Opacity, Opacity) : FLinearColor(0.f, 0.f, 0.f, 0.f);
				OutPixels[Y * Size.X + X] = Color.ToFColor(true);
			}
		}
	}

	/** Pictures have the proportions of the item in a grid. */
	FIntPoint ChooseIconSize(const FIntPoint& GridSize)
	{
		const FIntPoint Cells(FMath::Clamp(GridSize.X, 1, 16), FMath::Clamp(GridSize.Y, 1, 16));
		const int32 Longest = FMath::Max(Cells.X, Cells.Y);

		// Only textures whose sizes are powers of two can have smaller versions for small slots. All others get by with fewer pixels.
		int32 PixelsPerCell = FMath::IsPowerOfTwo(Cells.X) && FMath::IsPowerOfTwo(Cells.Y) ? 128 : 96;
		while (PixelsPerCell * Longest < 256)
		{
			PixelsPerCell *= 2;
		}
		while (PixelsPerCell * Longest > 1024)
		{
			PixelsPerCell /= 2;
		}
		return Cells * PixelsPerCell;
	}

	UTexture2D* StoreIcon(UQMItemDefinition& Item, const FIntPoint& Size, const TArray<FColor>& Pixels)
	{
		if (!Item.IsAsset())
		{
			return nullptr;
		}
		const FString IconName = TEXT("T_") + Item.GetName();
		UTexture2D* Texture = Item.Icon.GetAssetName() == IconName ? Item.Icon.LoadSynchronous() : nullptr;
		if (!Texture)
		{
			const FString PackageName = FPackageName::GetLongPackagePath(Item.GetOutermost()->GetName()) / TEXT("Icons") / IconName;
			Texture = FPackageName::DoesPackageExist(PackageName) || FindPackage(nullptr, *PackageName) ? LoadObject<UTexture2D>(nullptr, *(PackageName + TEXT(".") + IconName), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
			if (!Texture)
			{
				UPackage* Package = CreatePackage(*PackageName);
				Package->FullyLoad();
				Texture = NewObject<UTexture2D>(Package, *IconName, RF_Public | RF_Standalone);
				FAssetRegistryModule::AssetCreated(Texture);
			}
		}
		Texture->Modify();
		Texture->PreEditChange(nullptr);
		Texture->Source.Init(Size.X, Size.Y, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Pixels.GetData()));
		Texture->SRGB = true;
		Texture->LODGroup = TEXTUREGROUP_UI;
		Texture->CompressionSettings = TC_BC7;
		Texture->MipGenSettings = FMath::IsPowerOfTwo(Size.X) && FMath::IsPowerOfTwo(Size.Y) ? TMGS_SimpleAverage : TMGS_NoMipmaps;
		Texture->Filter = TF_Trilinear;
		Texture->AddressX = TA_Clamp;
		Texture->AddressY = TA_Clamp;
		Texture->NeverStream = true;
		Texture->PostEditChange();
		Texture->MarkPackageDirty();
		return Texture;
	}
}

bool QMIconRenderer::Render(const UQMItemDefinition& Item, const FIntPoint& Size, TArray<FColor>& OutPixels)
{
	if (!FApp::CanEverRender() || Size.X < 4 || Size.Y < 4)
	{
		return false;
	}
	FIconScene Scene;
	const FBox Box = Scene.ShowItem(Item);
	if (!Box.IsValid || Box.GetSize().IsNearlyZero())
	{
		return false;
	}
	Scene.Turn(Box.GetCenter(), ChooseView(Box, Size));

	// Much larger than needed, because the item only covers a part of the picture and is scaled down for smooth edges.
	const int32 PictureSize = FMath::Clamp(FMath::Max(Size.X, Size.Y) * 6, 1024, 2048);
	const TStrongObjectPtr<UTextureRenderTarget2D> Target(NewObject<UTextureRenderTarget2D>(GetTransientPackage(), NAME_None, RF_Transient));
	Target->RenderTargetFormat = RTF_RGBA16f;
	Target->ClearColor = FLinearColor(0.f, 0.f, 0.f, 1.f);
	Target->bAutoGenerateMips = false;
	Target->InitAutoFormat(PictureSize, PictureSize);
	Target->UpdateResourceImmediate(true);
	Scene.Capture(static_cast<float>(Box.GetExtent().Size()), *Target);

	// Other ways to read the picture scale all values by the brightest one, so that a single highlight would turn it black.
	TArray<FFloat16Color> Picture;
	FTextureRenderTargetResource* Resource = Target->GameThread_GetRenderTargetResource();
	TArray<FLinearColor> Scaled;
	if (!Resource || !Resource->ReadFloat16Pixels(Picture) || Picture.Num() != PictureSize * PictureSize || !ScaleToFit(Picture, PictureSize, Size, Scaled))
	{
		return false;
	}
	Finish(Scaled, Size, OutPixels);
	return true;
}

UTexture2D* QMIconRenderer::CreateIcon(UQMItemDefinition& Item)
{
	const FIntPoint Size = ChooseIconSize(Item.GridSize);
	TArray<FColor> Pixels;
	return Render(Item, Size, Pixels) ? StoreIcon(Item, Size, Pixels) : nullptr;
}

UTexture2D* QMIconRenderer::CreateIconFromThumbnail(UQMItemDefinition& Item, UObject& Asset)
{
	constexpr int32 Size = 256;
	constexpr float CornerRadius = 24.f;
	if (!FApp::CanEverRender())
	{
		return nullptr;
	}
	FObjectThumbnail Thumbnail;
	ThumbnailTools::RenderThumbnail(&Asset, Size, Size, ThumbnailTools::EThumbnailTextureFlushMode::AlwaysFlush, nullptr, &Thumbnail);
	const TArray<uint8>& Data = Thumbnail.GetUncompressedImageData();
	if (Thumbnail.GetImageWidth() != Size || Thumbnail.GetImageHeight() != Size || Data.Num() != Size * Size * 4)
	{
		return nullptr;
	}
	// Thumbnails of some types stay black if the editor has no window.
	bool bEmpty = true;
	for (int32 Index = 0; bEmpty && Index < Data.Num(); ++Index)
	{
		bEmpty = Index % 4 == 3 || Data[Index] == 0;
	}
	if (bEmpty)
	{
		return nullptr;
	}
	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(Size * Size);
	for (int32 Index = 0; Index < Pixels.Num(); ++Index)
	{
		// Thumbnails have no useful alpha channel. Round corners look better in slots than a plain square.
		const FVector2f Position(FMath::Abs(Index % Size + 0.5f - Size * 0.5f), FMath::Abs(Index / Size + 0.5f - Size * 0.5f));
		const FVector2f Corner = Position - FVector2f(Size * 0.5f - CornerRadius, Size * 0.5f - CornerRadius);
		const float Distance = Corner.X > 0.f && Corner.Y > 0.f ? Corner.Size() - CornerRadius : -1.f;
		Pixels[Index] = FColor(Data[Index * 4 + 2], Data[Index * 4 + 1], Data[Index * 4], static_cast<uint8>(FMath::Clamp(0.5f - Distance, 0.f, 1.f) * 255.f));
	}
	return StoreIcon(Item, FIntPoint(Size, Size), Pixels);
}
