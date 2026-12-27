// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMPreviewStage.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Items/QMItemDefinition.h"
#include "QMSettings.h"

namespace
{
	/** Pictures are rendered larger than they are shown, which smooths the edges. */
	constexpr float Supersampling = 2.f;
	constexpr float FieldOfView = 24.f;
}

AQMPreviewStage::AQMPreviewStage()
{
	PrimaryActorTick.bCanEverTick = false;
	SetCanBeDamaged(false);
	bNetLoadOnClient = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Turntable = CreateDefaultSubobject<USceneComponent>(TEXT("Turntable"));
	Turntable->SetupAttachment(RootComponent);

	Camera = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->bCaptureEveryFrame = false;
	Camera->bCaptureOnMovement = false;
	Camera->bAlwaysPersistRenderingState = true;
	Camera->FOVAngle = FieldOfView;
	Camera->CaptureSource = SCS_SceneColorHDR;
	Camera->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Camera->ShowFlags.SetAtmosphere(false);
	Camera->ShowFlags.SetFog(false);
	Camera->ShowFlags.SetVolumetricFog(false);
	Camera->ShowFlags.SetCloud(false);
	Camera->ShowFlags.SetSkyLighting(false);
	Camera->ShowFlags.SetGlobalIllumination(false);
	Camera->ShowFlags.SetLumenGlobalIllumination(false);
	Camera->ShowFlags.SetLumenReflections(false);
	Camera->ShowFlags.SetScreenSpaceReflections(false);
	Camera->ShowFlags.SetReflectionEnvironment(false);
	Camera->ShowFlags.SetAmbientOcclusion(false);
	Camera->ShowFlags.SetDistanceFieldAO(false);
	Camera->ShowFlags.SetDecals(false);
	Camera->ShowFlags.SetMotionBlur(false);
	Camera->ShowFlags.SetEyeAdaptation(false);
	Camera->ShowFlags.SetBloom(false);

	// Only the meshes on this stage are lit by these lights, and by no others.
	const auto CreateLight = [this](const TCHAR* Name, const FVector& Direction, float Intensity, const FLinearColor& Color, bool bShadows)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(Name);
		Light->SetupAttachment(RootComponent);
		Light->SetRelativeLocation(Direction.GetSafeNormal() * 600.f);
		Light->bUseInverseSquaredFalloff = false;
		Light->LightFalloffExponent = 0.01f;
		Light->AttenuationRadius = 3000.f;
		Light->Intensity = Intensity;
		Light->SetLightColor(Color);
		Light->SourceRadius = 60.f;
		Light->CastShadows = bShadows;
		Light->bAffectsWorld = true;
		Light->LightingChannels.bChannel0 = false;
		Light->LightingChannels.bChannel2 = true;
		return Light;
	};
	KeyLight = CreateLight(TEXT("KeyLight"), FVector(0.8f, 0.7f, 0.8f), 4.4f, FLinearColor(1.f, 0.94f, 0.86f), true);
	FillLight = CreateLight(TEXT("FillLight"), FVector(0.9f, -0.9f, 0.1f), 1.8f, FLinearColor(0.72f, 0.82f, 1.f), false);
	RimLight = CreateLight(TEXT("RimLight"), FVector(-1.f, -0.5f, 0.9f), 4.2f, FLinearColor(0.8f, 0.88f, 1.f), false);
}

void AQMPreviewStage::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Clear();
	Super::EndPlay(EndPlayReason);
}

void AQMPreviewStage::Clear()
{
	for (const FCopiedMesh& Mesh : CopiedMeshes)
	{
		if (UMeshComponent* Copy = Mesh.Copy.Get())
		{
			Copy->DestroyComponent();
		}
	}
	CopiedMeshes.Reset();
	for (const TPair<TWeakObjectPtr<USkinnedMeshComponent>, uint8>& Changed : PreviousTickOptions)
	{
		if (USkinnedMeshComponent* Mesh = Changed.Key.Get())
		{
			Mesh->VisibilityBasedAnimTickOption = static_cast<EVisibilityBasedAnimTickOption>(Changed.Value);
		}
	}
	PreviousTickOptions.Reset();
	Camera->ShowOnlyComponents.Reset();
	bShowsItem = false;
}

void AQMPreviewStage::PrepareMesh(UMeshComponent& Mesh)
{
	Mesh.SetupAttachment(Turntable);
	Mesh.SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh.SetCanEverAffectNavigation(false);
	Mesh.SetVisibleInSceneCaptureOnly(true);
	Mesh.LightingChannels.bChannel0 = false;
	Mesh.LightingChannels.bChannel2 = true;
	Mesh.bSelfShadowOnly = true;
	Mesh.BoundsScale = 1.5f;
	Mesh.RegisterComponent();
	Camera->ShowOnlyComponents.Add(&Mesh);
}

// -------------------------------------------------------------------------------------------------------------- Characters

TArray<UMeshComponent*> AQMPreviewStage::FindMeshes() const
{
	TArray<UMeshComponent*> Result;
	AActor* Actor = Subject.Get();
	if (!Actor)
	{
		return Result;
	}
	TArray<AActor*> Actors;
	Actor->GetAttachedActors(Actors, true, true);
	Actors.Insert(Actor, 0);
	for (const AActor* Part : Actors)
	{
		if (Part->IsHidden())
		{
			continue;
		}
		TInlineComponentArray<UMeshComponent*> Components(Part);
		for (UMeshComponent* Component : Components)
		{
			// Meshes the player cannot see because the camera is inside the character belong to it nevertheless. Arms that only
			// the player sees do not.
			if (Component->IsRegistered() && Component->GetVisibleFlag() && !Component->bHiddenInGame && !Component->bOnlyOwnerSee && !Component->IsEditorOnly()
				&& (Component->IsA<USkeletalMeshComponent>() || Component->IsA<UStaticMeshComponent>()))
			{
				Result.Add(Component);
			}
		}
	}
	return Result;
}

void AQMPreviewStage::CopyMeshes(const TArray<UMeshComponent*>& Meshes)
{
	Clear();
	for (UMeshComponent* Original : Meshes)
	{
		UMeshComponent* Copy = nullptr;
		if (USkeletalMeshComponent* OriginalMesh = Cast<USkeletalMeshComponent>(Original))
		{
			if (!OriginalMesh->GetSkeletalMeshAsset())
			{
				continue;
			}
			USkeletalMeshComponent* Mesh = NewObject<USkeletalMeshComponent>(this, NAME_None, RF_Transient);
			Mesh->SetSkeletalMeshAsset(OriginalMesh->GetSkeletalMeshAsset());
			PrepareMesh(*Mesh);
			Mesh->SetLeaderPoseComponent(OriginalMesh, true);
			for (const TPair<FName, float>& Morph : OriginalMesh->GetMorphTargetCurves())
			{
				Mesh->SetMorphTarget(Morph.Key, Morph.Value);
			}

			// Otherwise the pose would freeze while the original is out of sight.
			PreviousTickOptions.Emplace(OriginalMesh, static_cast<uint8>(OriginalMesh->VisibilityBasedAnimTickOption));
			OriginalMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			Copy = Mesh;
		}
		else if (const UStaticMeshComponent* OriginalStatic = Cast<UStaticMeshComponent>(Original))
		{
			if (!OriginalStatic->GetStaticMesh())
			{
				continue;
			}
			UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
			Mesh->SetStaticMesh(OriginalStatic->GetStaticMesh());
			PrepareMesh(*Mesh);
			Copy = Mesh;
		}
		for (int32 Index = 0; Index < Original->GetNumMaterials(); ++Index)
		{
			Copy->SetMaterial(Index, Original->GetMaterial(Index));
		}
		CopiedMeshes.Add({ Original, Copy });
	}
}

void AQMPreviewStage::ShowActor(AActor* NewSubject)
{
	Clear();
	Subject = NewSubject;
	SubjectRotation = FRotator::ZeroRotator;
	ZoomLevel = ShownZoom = 0.f;
	ShownHeight = 0.f;
	if (NewSubject)
	{
		CopyMeshes(FindMeshes());
		OnActorShown(NewSubject);
	}
}

// ------------------------------------------------------------------------------------------------------------------- Items

bool AQMPreviewStage::ShowItem(const UQMItemDefinition* Item)
{
	Clear();
	Subject = nullptr;
	SubjectRotation = FRotator(-12.f, 150.f, 0.f);
	ZoomLevel = ShownZoom = 0.f;
	ShownHeight = 0.f;
	UObject* Mesh = Item ? Item->WorldMesh.LoadSynchronous() : nullptr;
	UMeshComponent* Component = nullptr;
	if (USkeletalMesh* SkeletalMesh = Cast<USkeletalMesh>(Mesh))
	{
		USkeletalMeshComponent* SkeletalComponent = NewObject<USkeletalMeshComponent>(this, NAME_None, RF_Transient);
		SkeletalComponent->SetSkeletalMeshAsset(SkeletalMesh);
		Component = SkeletalComponent;
	}
	else if (UStaticMesh* StaticMesh = Cast<UStaticMesh>(Mesh))
	{
		UStaticMeshComponent* StaticComponent = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		StaticComponent->SetStaticMesh(StaticMesh);
		Component = StaticComponent;
	}
	if (!Component)
	{
		return false;
	}
	PrepareMesh(*Component);
	// Turn it around its middle, wherever its pivot is.
	Component->SetRelativeLocation(-Component->CalcBounds(FTransform::Identity).Origin);
	CopiedMeshes.Add({ nullptr, Component });
	bShowsItem = true;
	return true;
}

// ------------------------------------------------------------------------------------------------------------------ Camera

void AQMPreviewStage::Rotate(const FVector2D& Degrees)
{
	SubjectRotation.Yaw += Degrees.X;
	if (bShowsItem)
	{
		SubjectRotation.Pitch = FMath::Clamp(SubjectRotation.Pitch + Degrees.Y, -80.f, 80.f);
	}
}

void AQMPreviewStage::Zoom(float Amount)
{
	ZoomLevel = FMath::Clamp(ZoomLevel + Amount, bShowsItem ? -0.4f : 0.f, 1.f);
}

FBox AQMPreviewStage::GetSubjectBounds() const
{
	FBox Box(ForceInit);
	for (const FCopiedMesh& Mesh : CopiedMeshes)
	{
		if (const UMeshComponent* Copy = Mesh.Copy.Get())
		{
			// The bounds are enlarged for culling, which would leave too much room around the picture.
			const FBoxSphereBounds Bounds = Copy->Bounds;
			Box += FBox::BuildAABB(Bounds.Origin, Bounds.BoxExtent / FMath::Max(1.f, Copy->BoundsScale));
		}
	}
	return Box;
}

void AQMPreviewStage::UpdateCamera(float DeltaTime, float AspectRatio)
{
	const FBox Bounds = GetSubjectBounds();
	if (!Bounds.IsValid)
	{
		return;
	}
	const FVector Base = GetActorLocation();
	const float HalfAngle = FMath::DegreesToRadians(FieldOfView * 0.5f);
	ShownZoom = FMath::FInterpTo(ShownZoom, ZoomLevel, DeltaTime, 10.f);

	float Height = 0.f;
	FVector Center = Base;
	if (bShowsItem)
	{
		Height = static_cast<float>(Bounds.GetExtent().Size()) * 2.f;
	}
	else
	{
		// Characters move while they breathe. The camera must not follow every movement.
		Height = static_cast<float>(FMath::Max(Bounds.GetSize().Z, Bounds.GetSize().Y / FMath::Max(AspectRatio, 0.1f))) * 1.06f;
		Center.Z = Bounds.GetCenter().Z;
		if (ShownHeight > 0.f && FMath::Abs(Height / ShownHeight - 1.f) < 0.06f)
		{
			Height = ShownHeight;
			Center = ShownCenter;
		}
		ShownHeight = Height;
		ShownCenter = Center;
		// Zooming in moves towards the face.
		Center.Z += Height * 0.32f * FMath::Max(0.f, ShownZoom);
	}
	const float VisibleHeight = Height * (1.f - 0.62f * FMath::Max(0.f, ShownZoom) - 0.9f * FMath::Min(0.f, ShownZoom));

	// The field of view of a capture is horizontal.
	const float Distance = VisibleHeight * 0.5f * FMath::Min(1.f, AspectRatio) / FMath::Tan(HalfAngle);
	Camera->FOVAngle = AspectRatio < 1.f ? FieldOfView : FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(HalfAngle) * AspectRatio));
	Camera->SetWorldLocationAndRotation(Center + FVector(Distance + Bounds.GetExtent().X, 0.f, 0.f), FRotator(0.f, 180.f, 0.f));
}

void AQMPreviewStage::Capture(const FIntPoint& Size, float DeltaTime)
{
	if (Size.X < 8 || Size.Y < 8)
	{
		return;
	}
	if (AActor* Actor = Subject.Get())
	{
		// Something was put on or taken off.
		const TArray<UMeshComponent*> Meshes = FindMeshes();
		bool bSame = Meshes.Num() == CopiedMeshes.Num();
		for (int32 Index = 0; bSame && Index < Meshes.Num(); ++Index)
		{
			bSame = Meshes[Index] == CopiedMeshes[Index].Original.Get();
		}
		if (!bSame)
		{
			CopyMeshes(Meshes);
		}
		// Everything keeps its place relative to the feet of the character. Which way the character looks does not matter.
		const FBox ActorBounds = Actor->GetComponentsBoundingBox();
		const FTransform Origin(FRotator(0.f, Actor->GetActorRotation().Yaw, 0.f), FVector(Actor->GetActorLocation().X, Actor->GetActorLocation().Y, ActorBounds.Min.Z));
		for (const FCopiedMesh& Mesh : CopiedMeshes)
		{
			const UMeshComponent* Original = Mesh.Original.Get();
			UMeshComponent* Copy = Mesh.Copy.Get();
			if (Original && Copy)
			{
				Copy->SetRelativeTransform(Original->GetComponentTransform().GetRelativeTransform(Origin));
			}
		}
	}
	Turntable->SetRelativeRotation(SubjectRotation);

	const auto GetPixels = [this](int32 Length) { return FMath::Clamp(FMath::DivideAndRoundUp(FMath::RoundToInt(Length * Supersampling), 16) * 16, 16, 2048); };
	const FIntPoint Pixels(GetPixels(Size.X), GetPixels(Size.Y));
	const bool bSizeSettled = Pixels == LastPixels;
	LastPixels = Pixels;
	if (!RenderTarget || (bSizeSettled && FIntPoint(RenderTarget->SizeX, RenderTarget->SizeY) != Pixels))
	{
		// Every size gets a texture of its own. Resizing one is not safe while the size changes in several frames in a row:
		// the render thread would create the texture for an earlier picture with the size of a later one.
		RenderTarget = NewObject<UTextureRenderTarget2D>(this, NAME_None, RF_Transient);
		RenderTarget->RenderTargetFormat = RTF_RGBA16f;
		RenderTarget->ClearColor = FLinearColor(0.f, 0.f, 0.f, 1.f);
		RenderTarget->bAutoGenerateMips = false;
		RenderTarget->InitAutoFormat(Pixels.X, Pixels.Y);
		RenderTarget->UpdateResourceImmediate(true);
		Camera->TextureTarget = RenderTarget;
	}
	UpdateCamera(DeltaTime, static_cast<float>(Size.X) / FMath::Max(1, Size.Y));
	Camera->CaptureScene();
}
