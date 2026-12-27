// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMItemView.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "QMPainter.h"
#include "QMUITheme.h"
#include "Widgets/QMDragVisual.h"
#include "Widgets/QMScreen.h"

UQMItemView::UQMItemView()
{
	SetVisibility(ESlateVisibility::Visible);
}

void UQMItemView::HandleTreeReady()
{
	ForceVolatile(true); // Painted by code.
	UpdateSize();
}

void UQMItemView::BuildTree()
{
	Frame = Make<USizeBox>();
	Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = Frame;
}

// ----------------------------------------------------------------------------------------------------------------- Layout

void UQMItemView::UpdateSize()
{
	if (!Frame)
	{
		return;
	}
	const int32 Columns = bRows ? 1 : FMath::Max(1, ColumnCount);
	const int32 Lines = FMath::Max(1, FMath::DivideAndRoundUp(GetCellCount(), Columns));
	Frame->SetHeightOverride(Lines * (CellSize.Y + CellSpacing) - CellSpacing);
	if (bRows)
	{
		Frame->ClearWidthOverride();
		Frame->SetMinDesiredWidth(CellSize.X);
	}
	else
	{
		Frame->SetWidthOverride(Columns * (CellSize.X + CellSpacing) - CellSpacing);
	}
	if (ActiveCell >= GetCellCount())
	{
		ActiveCell = GetCellCount() - 1;
	}
}

FBox2f UQMItemView::GetCellArea(int32 Cell) const
{
	const int32 Columns = bRows ? 1 : FMath::Max(1, ColumnCount);
	FVector2f Size = CellSize;
	if (bRows)
	{
		Size.X = FMath::Max(Size.X, static_cast<float>(GetCachedGeometry().GetLocalSize().X));
	}
	const FVector2f Position((Cell % Columns) * (Size.X + CellSpacing), (Cell / Columns) * (Size.Y + CellSpacing));
	return FBox2f(Position, Position + Size);
}

int32 UQMItemView::FindCellAt(const FVector2f& Position) const
{
	const int32 Columns = bRows ? 1 : FMath::Max(1, ColumnCount);
	if (Position.X < 0.f || Position.Y < 0.f)
	{
		return INDEX_NONE;
	}
	// The gaps between the cells belong to the cell before them, so that the cursor never points at nothing.
	const int32 Column = bRows ? 0 : FMath::FloorToInt(Position.X / (CellSize.X + CellSpacing));
	const int32 Line = FMath::FloorToInt(Position.Y / (CellSize.Y + CellSpacing));
	const int32 Cell = Line * Columns + Column;
	return Column < Columns && Cell < GetCellCount() ? Cell : INDEX_NONE;
}

FSlateRect UQMItemView::GetActiveArea() const
{
	const FGeometry& Geometry = GetCachedGeometry();
	const int32 Cell = ActiveCell != INDEX_NONE ? ActiveCell : FMath::Clamp(LastActiveCell, 0, FMath::Max(0, GetCellCount() - 1));
	const FBox2f Area = GetOccupiedArea(Cell);
	const FVector2D Min = Geometry.LocalToAbsolute(FVector2D(Area.Min));
	const FVector2D Max = Geometry.LocalToAbsolute(FVector2D(Area.Max));
	return FSlateRect(Min.X, Min.Y, Max.X, Max.Y);
}

// --------------------------------------------------------------------------------------------------------------- Painting

int32 UQMItemView::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 TopLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	FQMPainter Painter(*GetTheme(), AllottedGeometry, MyCullingRect, OutDrawElements, TopLayer + 1, InWidgetStyle, bParentEnabled && GetIsEnabled());
	PaintContent(Painter);
	return Painter.GetTopLayer();
}

// ----------------------------------------------------------------------------------------------------------------- Cursor

void UQMItemView::NotifyContentChanged()
{
	if (UQMScreen* Screen = GetScreen())
	{
		Screen->HandleContentChanged(this);
	}
}

void UQMItemView::SetActiveCell(int32 Cell)
{
	if (ActiveCell == Cell)
	{
		return;
	}
	ActiveCell = Cell;
	if (Cell != INDEX_NONE)
	{
		LastActiveCell = Cell;
	}
	NotifyContentChanged();
}

void UQMItemView::SetActive(bool bNewActive)
{
	SetActiveCell(bNewActive ? FMath::Clamp(ActiveCell != INDEX_NONE ? ActiveCell : LastActiveCell, 0, FMath::Max(0, GetCellCount() - 1)) : INDEX_NONE);
}

bool UQMItemView::MoveActive(EUINavigation Direction)
{
	const int32 Columns = bRows ? 1 : FMath::Max(1, ColumnCount);
	const int32 Current = FMath::Max(0, ActiveCell);

	// Leave a large item at its border, not in its middle.
	const FBox2f Occupied = GetOccupiedArea(Current);
	const FBox2f Own = GetCellArea(Current);
	FVector2f Position = Own.GetCenter();
	switch (Direction)
	{
	case EUINavigation::Left: Position.X = Occupied.Min.X - CellSpacing - CellSize.X * 0.5f; break;
	case EUINavigation::Right: Position.X = Occupied.Max.X + CellSpacing + CellSize.X * 0.5f; break;
	case EUINavigation::Up: Position.Y = Occupied.Min.Y - CellSpacing - CellSize.Y * 0.5f; break;
	case EUINavigation::Down: Position.Y = Occupied.Max.Y + CellSpacing + CellSize.Y * 0.5f; break;
	default: return false;
	}
	if (bRows && (Direction == EUINavigation::Left || Direction == EUINavigation::Right))
	{
		return false;
	}
	int32 Next = FindCellAt(Position);
	if (Next == INDEX_NONE && Direction == EUINavigation::Down && Current / Columns < (GetCellCount() - 1) / Columns)
	{
		// The last line is shorter than the others.
		Next = GetCellCount() - 1;
	}
	if (Next == INDEX_NONE)
	{
		return false;
	}
	SetActiveCell(Next);
	ScrollToActiveCell();
	return true;
}

void UQMItemView::EnterFrom(const FSlateRect& From, EUINavigation Direction)
{
	const FGeometry& Geometry = GetCachedGeometry();
	const FVector2f Source = FVector2f(Geometry.AbsoluteToLocal(From.GetCenter()));
	int32 Best = INDEX_NONE;
	float BestDistance = MAX_flt;
	for (int32 Cell = 0; Cell < GetCellCount(); ++Cell)
	{
		const float Distance = FVector2f::DistSquared(GetCellArea(Cell).GetCenter(), Source);
		if (Distance < BestDistance)
		{
			Best = Cell;
			BestDistance = Distance;
		}
	}
	SetActiveCell(Best);
	ScrollToActiveCell();
}

void UQMItemView::ScrollToActiveCell() const
{
	for (UPanelWidget* Parent = GetParent(); Parent; Parent = Parent->GetParent())
	{
		if (UScrollBox* ScrollBox = Cast<UScrollBox>(Parent))
		{
			const FSlateRect Area = GetActiveArea();
			const FSlateRect Visible = ScrollBox->GetCachedGeometry().GetLayoutBoundingRect();
			const float Scale = FMath::Max(ScrollBox->GetCachedGeometry().Scale, 0.01f);
			const float Above = Visible.Top - Area.Top;
			const float Below = Area.Bottom - Visible.Bottom;
			if (Above > 0.f || Below > 0.f)
			{
				ScrollBox->SetScrollOffset(ScrollBox->GetScrollOffset() + (Above > 0.f ? -Above : Below) / Scale);
			}
			return;
		}
	}
}

void UQMItemView::Accept()
{
	if (OnCellAccepted.IsBound() && OnCellAccepted.Execute(ActiveCell))
	{
		return;
	}
	FQMItemContext Context;
	UQMScreen* Screen = GetScreen();
	if (Screen && GetItemInCell(ActiveCell, Context))
	{
		Screen->ExecuteCommand(EQMItemCommand::Primary, Context);
	}
}

// ------------------------------------------------------------------------------------------------------------------ Mouse

FReply UQMItemView::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	UQMScreen* Screen = GetScreen();
	if (!Screen || Screen->HandlePointerOver(this))
	{
		SetActiveCell(FindCellAt(FVector2f(InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition()))));
	}
	return FReply::Handled();
}

void UQMItemView::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	PressedCell = INDEX_NONE;
}

FReply UQMItemView::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	UQMScreen* Screen = GetScreen();
	if (!Screen)
	{
		return FReply::Unhandled();
	}
	Screen->HandlePointerOver(this);
	SetActiveCell(FindCellAt(FVector2f(InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition()))));

	FQMItemContext Context;
	const bool bHasItem = GetItemInCell(ActiveCell, Context);
	if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		if (!Screen->CancelCurrentAction() && bHasItem)
		{
			Screen->OpenItemMenu(Context, GetActiveArea());
		}
		return FReply::Handled();
	}
	if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Unhandled();
	}
	if (Screen->GetCarried().IsValid())
	{
		PlaceCarried(ActiveCell);
		return FReply::Handled();
	}
	PressedCell = ActiveCell;
	if (bHasItem && CanDrag(ActiveCell) && !Screen->IsChoosingTarget())
	{
		return UWidgetBlueprintLibrary::DetectDragIfPressed(InMouseEvent, this, EKeys::LeftMouseButton).NativeReply;
	}
	return FReply::Handled();
}

FReply UQMItemView::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	UQMScreen* Screen = GetScreen();
	if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton || !Screen)
	{
		return FReply::Unhandled();
	}
	const int32 Cell = PressedCell;
	PressedCell = INDEX_NONE;
	if (Cell == INDEX_NONE || Cell != ActiveCell)
	{
		return FReply::Handled();
	}
	FQMItemContext Context;
	const bool bHasItem = GetItemInCell(Cell, Context);
	if (bHasItem && Screen->IsChoosingTarget())
	{
		Screen->ChooseTarget(Context);
	}
	else if (bHasItem && InMouseEvent.IsControlDown())
	{
		Screen->ExecuteCommand(EQMItemCommand::Transfer, Context);
	}
	else if (bHasItem && InMouseEvent.IsShiftDown())
	{
		Screen->ExecuteCommand(EQMItemCommand::Split, Context);
	}
	else if (bHasItem && InMouseEvent.IsAltDown())
	{
		Screen->ExecuteCommand(EQMItemCommand::Favorite, Context);
	}
	else if (OnCellClicked.IsBound())
	{
		OnCellClicked.Execute(Cell);
	}
	return FReply::Handled();
}

FReply UQMItemView::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// Fast clicking with a modifier still means single clicks.
	const bool bModified = InMouseEvent.IsControlDown() || InMouseEvent.IsShiftDown() || InMouseEvent.IsAltDown();
	const UQMScreen* Screen = GetScreen();
	if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton || bModified || (Screen && (Screen->GetCarried().IsValid() || Screen->IsChoosingTarget())))
	{
		return NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	PressedCell = INDEX_NONE;
	Accept();
	return FReply::Handled();
}

void UQMItemView::NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation)
{
	const int32 Cell = PressedCell;
	PressedCell = INDEX_NONE;
	UQMScreen* Screen = GetScreen();
	FQMItemContext Context;
	if (!Screen || !GetItemInCell(Cell, Context))
	{
		return;
	}
	// Holding Shift takes half of the stack, holding Alt a single unit.
	int32 Quantity = 0;
	if (Context.Item.Quantity > 1 && (InMouseEvent.IsShiftDown() || InMouseEvent.IsAltDown()))
	{
		Quantity = InMouseEvent.IsAltDown() ? 1 : Context.Item.Quantity / 2;
	}
	if (!Screen->BeginCarry(Context, Quantity, true))
	{
		return;
	}
	UQMDragDropOperation* Operation = NewObject<UQMDragDropOperation>(this);
	Operation->Carried = Screen->GetCarried();
	Operation->Pivot = EDragPivot::CenterCenter;
	Operation->DefaultDragVisual = CreateWidget<UQMDragVisual>(GetOwningPlayer());
	OutOperation = Operation;
}

void UQMItemView::NativeOnDragCancelled(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	Super::NativeOnDragCancelled(InDragDropEvent, InOperation);
	if (UQMScreen* Screen = GetScreen())
	{
		Screen->EndCarry();
	}
}
