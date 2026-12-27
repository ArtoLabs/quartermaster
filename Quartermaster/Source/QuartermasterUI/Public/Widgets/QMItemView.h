// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "QMDragDropOperation.h"
#include "Widgets/QMWidget.h"
#include "QMItemView.generated.h"

class FQMPainter;
class USizeBox;

/** Return true if the click has been dealt with, or false to do what is usual for an item. */
DECLARE_DELEGATE_RetVal_OneParam(bool, FQMCellDelegate, int32 /*Cell*/);

/**
 * Base class of everything that shows items in cells or rows. Draws all of them itself and takes care of the mouse, the
 * keyboard, and dragging. Derived classes decide what is in the cells.
 */
UCLASS(Abstract)
class QUARTERMASTERUI_API UQMItemView : public UQMWidget
{
	GENERATED_BODY()

public:
	UQMItemView();

	/** Handles a click on a cell. */
	FQMCellDelegate OnCellClicked;

	/** Handles a double click, or the primary key. */
	FQMCellDelegate OnCellAccepted;

	/** The cell under the cursor, or -1. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	int32 GetActiveCell() const { return ActiveCell; }

	/** The item in a cell. Returns false if the cell is empty. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI", meta = (ReturnDisplayName = "Found"))
	virtual bool GetItemInCell(int32 Cell, FQMItemContext& Item) const { return false; }

	/** Shown next to the cursor if a cell has no item, for example the name of an equipment slot. */
	virtual FText GetEmptyCellText(int32 Cell) const { return FText::GetEmpty(); }

	/** Puts the item that is being moved into a cell. Returns false if that is not possible here. */
	virtual bool PlaceCarried(int32 Cell) { return false; }

	/** Selects a cell without a mouse. */
	void SetActiveCell(int32 Cell);

	// UQMWidget
	virtual bool CanBeActive() const override { return GetIsEnabled() && IsVisible() && GetCellCount() > 0; }
	virtual void SetActive(bool bNewActive) override;
	virtual FSlateRect GetActiveArea() const override;
	virtual bool MoveActive(EUINavigation Direction) override;
	virtual void EnterFrom(const FSlateRect& From, EUINavigation Direction) override;
	virtual void Accept() override;

protected:
	virtual int32 GetCellCount() const { return 0; }
	virtual void PaintContent(FQMPainter& Painter) const {}

	/** The space an item takes up, which can be more than one cell. */
	virtual FBox2f GetOccupiedArea(int32 Cell) const { return GetCellArea(Cell); }
	virtual bool CanDrag(int32 Cell) const { return true; }

	virtual void BuildTree() override;
	virtual void HandleTreeReady() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation) override;
	virtual void NativeOnDragCancelled(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;

	/** Applies changed cell sizes or counts to the size of the widget. */
	void UpdateSize();

	/** The content has changed, so the tooltip may have to change as well. */
	void NotifyContentChanged();

	FBox2f GetCellArea(int32 Cell) const;
	int32 FindCellAt(const FVector2f& Position) const;
	void ScrollToActiveCell() const;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<USizeBox> Frame;

	int32 ColumnCount = 6;
	FVector2f CellSize = FVector2f(64.f, 64.f);
	float CellSpacing = 4.f;
	/** Every cell is as wide as the widget. */
	bool bRows = false;

private:
	int32 ActiveCell = INDEX_NONE;
	int32 LastActiveCell = 0;
	int32 PressedCell = INDEX_NONE;
};
