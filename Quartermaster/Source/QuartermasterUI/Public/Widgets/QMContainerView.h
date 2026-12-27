// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Inventory/QMInventoryList.h"
#include "Widgets/QMItemView.h"
#include "QMContainerView.generated.h"

struct FQMContainerConfig;
struct FQMFootprint;

/**
 * Shows one container of an inventory, no matter whether it consists of slots, a grid or a list. Items can be dragged in
 * and out. To use it in your own widgets, place it there and choose the container. It shows the inventory of the player
 * unless Set Container is called.
 */
UCLASS(meta = (DisplayName = "Quartermaster Container"))
class QUARTERMASTERUI_API UQMContainerView : public UQMItemView
{
	GENERATED_BODY()

public:
	UQMContainerView();

	/** The container of the player's inventory that is shown automatically. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster", meta = (Categories = "Quartermaster.Container"))
	FGameplayTag ContainerTag;

	/** Only show these slots. All of them are shown if the list is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster")
	TArray<int32> OnlySlots;

	/** Slots next to each other. 0 uses the project setting. Grids always have the width of the container. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster", meta = (ClampMin = "0"))
	int32 SlotsPerRow = 0;

	/** Size of a slot. 0 uses the size of the theme. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster", meta = (ClampMin = "0"))
	float SlotSize = 0.f;

	/** Shows a container of any inventory. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetContainer(UQMInventoryComponent* NewInventory, const FQMContainerId& NewContainer);

	/** Shows only some of the slots, in this order. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetSlots(const TArray<int32>& Slots, int32 NewSlotsPerRow);

	/** Slots and grids dim items that do not match, lists hide them. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetFilter(const FQMItemFilter& NewFilter);

	/** The inventory that is shown. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMInventoryComponent* GetInventory() const { return Inventory; }

	/** The container that is shown. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	const FQMContainerId& GetContainer() const { return Container; }

	/** The slot that belongs to a cell. */
	FQMSlotRef GetSlotOfCell(int32 Cell) const;

	/** What would happen if the item that is being moved was put down at the cursor. */
	EQMResult GetDropResult() const;

	/** Updates the content immediately instead of before the next frame. */
	void Refresh();

	virtual bool GetItemInCell(int32 Cell, FQMItemContext& Item) const override;
	virtual FText GetEmptyCellText(int32 Cell) const override;
	virtual bool PlaceCarried(int32 Cell) override;

protected:
	virtual int32 GetCellCount() const override { return CellCount; }
	virtual FBox2f GetOccupiedArea(int32 Cell) const override;
	virtual void PaintContent(FQMPainter& Painter) const override;

	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual bool NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual void NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	/** An item as it is drawn, together with everything that does not change from frame to frame. */
	struct FShownItem
	{
		FQMInventoryEntry Entry;
		int32 Cell = 0;
		FString Note;
		bool bMatches = true;
		bool bUnusable = false;
		bool bHasRequirements = false;
		bool bUsable = false;
	};

	/** What the item that is being moved would do here. */
	struct FDropPreview
	{
		FGuid ItemId;
		FQMSlotRef Slot;
		int32 Quantity = 0;
		int32 Rotation = 0;
		EQMResult Result = EQMResult::NothingToDo;
	};

	UFUNCTION()
	void HandleInventoryChanged(UQMInventoryComponent* ChangedInventory);

	void BindInventory(bool bBind);
	const FQMContainerConfig* FindConfig() const;
	void UpdateUsability();
	void PaintSlots(FQMPainter& Painter, const FQMContainerConfig& Config) const;
	void PaintList(FQMPainter& Painter) const;
	void PaintDropPreview(FQMPainter& Painter, const FQMContainerConfig& Config) const;
	FQMFootprint GetCarriedFootprint() const;
	/** Where the item that is being moved would go if it was put into a cell. In grids, the middle of the item is at the cursor. */
	FQMSlotRef GetDropSlot(int32 Cell) const;
	EQMResult PreviewDrop(const FQMSlotRef& TargetSlot) const;
	void SetPointer(const FGeometry& Geometry, const FVector2D& ScreenPosition);
	const FShownItem* FindShownItem(int32 Cell) const { return CellItems.IsValidIndex(Cell) && Shown.IsValidIndex(CellItems[Cell]) ? &Shown[CellItems[Cell]] : nullptr; }

	UPROPERTY(Transient)
	TObjectPtr<UQMInventoryComponent> Inventory;

	/** Keeps the definitions of the items in Shown alive. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> ShownObjects;

	FQMContainerId Container;
	FQMItemFilter Filter;
	EQMContainerLayout ContainerLayout = EQMContainerLayout::Slots;
	int32 CellCount = 0;
	TArray<FShownItem> Shown;
	/** Index in Shown for every cell. */
	TArray<int32> CellItems;
	/** Items that block slots elsewhere, such as two-handed weapons. */
	TMap<int32, int32> Blockers;

	/** Position of the mouse in this widget, if it is used. */
	TOptional<FVector2f> Pointer;
	mutable FDropPreview DropPreview;
	mutable bool bPreviewValid = false;
	bool bDirty = true;
	bool bChosenByCode = false;
	bool bAnyRequirements = false;
	float TimeSinceUsability = 0.f;
};
