// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMWidget.h"
#include "QMCharacterPanel.generated.h"

class UQMContainerView;
class UQMPreviewView;
class UTextBlock;
class UVerticalBox;

/** The character in 3D, surrounded by the equipment slots, and the stats it gets from its equipment. */
UCLASS(meta = (DisplayName = "Quartermaster Character Panel"))
class QUARTERMASTERUI_API UQMCharacterPanel : public UQMWidget
{
	GENERATED_BODY()

public:
	/** True if the player's inventory has equipment slots that this panel can show. */
	static bool HasEquipment(const UQMInventoryComponent* Inventory);

	/** The picture of the character. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMPreviewView* GetPreview() const { return Preview; }

	virtual UQMWidget* GetFirstView() const override;

protected:
	virtual void BuildTree() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** The first half of the equipment slots. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMContainerView> LeftSlots;

	/** The second half of the equipment slots. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMContainerView> RightSlots;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMPreviewView> Preview;

	/** Filled with a line for every stat. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> StatBox;

private:
	UFUNCTION()
	void HandleInventoryChanged(UQMInventoryComponent* ChangedInventory);

	void SetInventory(UQMInventoryComponent* NewInventory);
	void RefreshSlots();
	void RefreshStats();

	UPROPERTY(Transient)
	TObjectPtr<UQMInventoryComponent> Inventory;

	int32 SlotCount = INDEX_NONE;
	FString ShownStats;
	bool bDirty = true;
};
