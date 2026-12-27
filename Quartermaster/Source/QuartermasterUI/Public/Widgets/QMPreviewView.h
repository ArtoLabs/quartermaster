// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMWidget.h"
#include "QMPreviewView.generated.h"

class AQMPreviewStage;
class UImage;
class UMaterialInstanceDynamic;
class UQMItemDefinition;

/** A character or an item in 3D that can be turned with the mouse or the right stick. */
UCLASS(meta = (DisplayName = "Quartermaster Preview"))
class QUARTERMASTERUI_API UQMPreviewView : public UQMWidget
{
	GENERATED_BODY()

public:
	/** Shows an actor with everything it wears. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void ShowActor(AActor* Actor);

	/** Returns false if the item has no mesh. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	bool ShowItem(const UQMItemDefinition* Item);

	/** Turns the actor, in degrees. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void Rotate(FVector2D Degrees);

	/** Moves the camera closer or farther away. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void Zoom(float Amount);

protected:
	virtual void BuildTree() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UImage> PreviewImage;

private:
	AQMPreviewStage* GetStage();

	UPROPERTY(Transient)
	TObjectPtr<AQMPreviewStage> Stage;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;
};
