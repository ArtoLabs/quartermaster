// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMPreviewView.h"

#include "Components/Image.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "QMPreviewStage.h"
#include "QMUISettings.h"
#include "RHI.h"

void UQMPreviewView::BuildTree()
{
	PreviewImage = Make<UImage>();
	PreviewImage->SetVisibility(ESlateVisibility::HitTestInvisible);
	PreviewImage->SetColorAndOpacity(FLinearColor::Transparent);
	WidgetTree->RootWidget = PreviewImage;
	SetVisibility(ESlateVisibility::Visible);
}

AQMPreviewStage* UQMPreviewView::GetStage()
{
	UWorld* World = GetWorld();
	if (!Stage && World && World->IsGameWorld() && !World->bIsTearingDown && FApp::CanEverRender())
	{
		UClass* StageClass = UQMUISettings::Get().PreviewStageClass.LoadSynchronous();
		// Every stage gets a place of its own, for example for two players in front of the same screen.
		const int32 Index = FMath::Max(0, GetOwningLocalPlayer() ? GetOwningLocalPlayer()->GetLocalPlayerIndex() : 0);
		const FVector Location(GetUniqueID() % 64 * 5000.0, Index * 5000.0, 900000.0);
		FActorSpawnParameters Parameters;
		Parameters.ObjectFlags = RF_Transient;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Stage = World->SpawnActor<AQMPreviewStage>(StageClass ? StageClass : AQMPreviewStage::StaticClass(), Location, FRotator::ZeroRotator, Parameters);
	}
	return Stage;
}

void UQMPreviewView::NativeDestruct()
{
	if (IsValid(Stage))
	{
		Stage->Destroy();
	}
	Stage = nullptr;
	Super::NativeDestruct();
}

void UQMPreviewView::ShowActor(AActor* Actor)
{
	EnsureTree();
	if (AQMPreviewStage* Target = GetStage())
	{
		Target->ShowActor(Actor);
	}
}

bool UQMPreviewView::ShowItem(const UQMItemDefinition* Item)
{
	EnsureTree();
	AQMPreviewStage* Target = GetStage();
	return Target && Target->ShowItem(Item);
}

void UQMPreviewView::Rotate(FVector2D Degrees)
{
	if (IsValid(Stage))
	{
		Stage->Rotate(Degrees);
	}
}

void UQMPreviewView::Zoom(float Amount)
{
	if (IsValid(Stage))
	{
		Stage->Zoom(Amount);
	}
}

void UQMPreviewView::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!IsValid(Stage) || !PreviewImage)
	{
		return;
	}
	const FVector2D Size = MyGeometry.GetAbsoluteSize();
	Stage->Capture(FIntPoint(FMath::RoundToInt(Size.X), FMath::RoundToInt(Size.Y)), InDeltaTime);
	if (!Material && Stage->GetTexture())
	{
		if (UMaterialInterface* Base = UQMUISettings::Get().PreviewMaterial.LoadSynchronous())
		{
			Material = UMaterialInstanceDynamic::Create(Base, this);
			PreviewImage->SetBrushFromMaterial(Material);
			PreviewImage->SetColorAndOpacity(FLinearColor::White);
		}
	}
	if (Material && Material->K2_GetTextureParameterValue(TEXT("Preview")) != Stage->GetTexture())
	{
		Material->SetTextureParameterValue(TEXT("Preview"), Stage->GetTexture());
	}
}

FReply UQMPreviewView::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton ? FReply::Handled().CaptureMouse(TakeWidget()) : FReply::Unhandled();
}

FReply UQMPreviewView::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return HasMouseCapture() ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
}

FReply UQMPreviewView::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (HasMouseCapture())
	{
		const FVector2D Delta = InMouseEvent.GetCursorDelta();
		Rotate(FVector2D(-Delta.X * 0.6, Delta.Y * 0.4));
	}
	return FReply::Handled();
}

FReply UQMPreviewView::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Zoom(InMouseEvent.GetWheelDelta() * 0.2f);
	return FReply::Handled();
}
