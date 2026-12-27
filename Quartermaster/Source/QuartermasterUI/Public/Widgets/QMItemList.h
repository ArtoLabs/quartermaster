// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMItemView.h"
#include "QMItemList.generated.h"

/** An entry of an item list. */
USTRUCT(BlueprintType)
struct QUARTERMASTERUI_API FQMListItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	FQMItemContext Item;

	/** Shown instead of the name of the item. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	FText Label;

	/** Shown instead of the icon of the item. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Shown at the end of the row. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	FText Detail;

	/** Shown at the end of the row instead of the detail, with the icons of the coins. Negative for things without a price. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	int64 Price = -1;

	/** Currency of the price. Empty for the default currency of the project. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	FName Currency;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	FLinearColor DetailColor = FLinearColor::White;

	/** Entries that are not available are dimmed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	bool bAvailable = true;
};

DECLARE_DELEGATE_RetVal(bool, FQMDropDelegate);

/** Shows any items, not only the contents of an inventory: goods with prices, recipes, or what somebody offers. */
UCLASS(meta = (DisplayName = "Quartermaster Item List"))
class QUARTERMASTERUI_API UQMItemList : public UQMItemView
{
	GENERATED_BODY()

public:
	/** An item was dropped here. Return true if it was accepted. */
	FQMDropDelegate OnDropped;

	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetItems(const TArray<FQMListItem>& NewItems);

	/** Shown while the list is empty. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetEmptyText(const FText& Text) { EmptyText = Text; }

	/** Shows slots instead of rows. There are at least as many slots as given here. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void ShowAsSlots(int32 NewSlotsPerRow, int32 MinimumSlots);

	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetSelectedItem(int32 Index) { SelectedItem = Index; }

	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	int32 GetSelectedItem() const { return SelectedItem; }

	const TArray<FQMListItem>& GetItems() const { return Items; }

	virtual bool GetItemInCell(int32 Cell, FQMItemContext& Item) const override;
	virtual bool PlaceCarried(int32 Cell) override { return OnDropped.IsBound() && OnDropped.Execute(); }

protected:
	virtual int32 GetCellCount() const override { return bRows ? FMath::Max(1, Items.Num()) : FMath::Max(MinimumCells, Items.Num()); }
	virtual bool CanDrag(int32 Cell) const override { return OnDropped.IsBound(); }
	virtual void PaintContent(FQMPainter& Painter) const override;
	virtual void BuildTree() override;
	virtual bool NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual void NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;

private:
	void UpdateCellSize();

	UPROPERTY(Transient)
	TArray<FQMListItem> Items;

	FText EmptyText;
	int32 MinimumCells = 0;
	int32 TileColumns = 0;
	int32 SelectedItem = INDEX_NONE;
};
