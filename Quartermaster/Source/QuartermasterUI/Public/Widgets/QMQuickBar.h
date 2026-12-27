// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMItemView.h"
#include "QMQuickBar.generated.h"

/** The quick slots of the player with their keys. Items can be dropped onto it while the inventory is open. */
UCLASS(meta = (DisplayName = "Quartermaster Quick Bar"))
class QUARTERMASTERUI_API UQMQuickBar : public UQMItemView
{
	GENERATED_BODY()

public:
	/** Size of a slot. 0 uses the size of the theme. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster", meta = (ClampMin = "0"))
	float SlotSize = 0.f;

	virtual bool GetItemInCell(int32 Cell, FQMItemContext& Item) const override;
	virtual FText GetEmptyCellText(int32 Cell) const override;
	virtual bool PlaceCarried(int32 Cell) override;

protected:
	virtual int32 GetCellCount() const override { return CellCount; }
	virtual void PaintContent(FQMPainter& Painter) const override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual bool NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual void NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;

private:
	void RefreshSize();

	int32 CellCount = 0;
};
