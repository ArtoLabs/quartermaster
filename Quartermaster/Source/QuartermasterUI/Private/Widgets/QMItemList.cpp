// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMItemList.h"

#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "QMPainter.h"
#include "QMUITheme.h"
#include "Widgets/QMScreen.h"

void UQMItemList::BuildTree()
{
	Super::BuildTree();
	UpdateCellSize();
}

void UQMItemList::UpdateCellSize()
{
	const UQMUITheme& Theme = *GetTheme();
	bRows = TileColumns <= 0;
	ColumnCount = FMath::Max(1, TileColumns);
	if (bRows)
	{
		CellSize = FVector2f(Theme.SlotSize * 3.f, FMath::RoundToFloat(Theme.SlotSize * 0.72f));
		CellSpacing = FMath::Max(1.f, FMath::RoundToFloat(Theme.SlotSpacing * 0.6f));
	}
	else
	{
		CellSize = FVector2f(Theme.SlotSize);
		CellSpacing = Theme.SlotSpacing;
	}
	UpdateSize();
}

void UQMItemList::ShowAsSlots(int32 NewSlotsPerRow, int32 MinimumSlots)
{
	EnsureTree();
	TileColumns = NewSlotsPerRow;
	MinimumCells = MinimumSlots;
	UpdateCellSize();
}

void UQMItemList::SetItems(const TArray<FQMListItem>& NewItems)
{
	EnsureTree();
	Items = NewItems;
	UpdateCellSize();
	NotifyContentChanged();
}

bool UQMItemList::GetItemInCell(int32 Cell, FQMItemContext& Item) const
{
	if (!Items.IsValidIndex(Cell) || !Items[Cell].Item.IsValid())
	{
		return false;
	}
	Item = Items[Cell].Item;
	return true;
}

void UQMItemList::PaintContent(FQMPainter& Painter) const
{
	const UQMUITheme& Theme = *GetTheme();
	const UQMScreen* Screen = GetScreen();
	const FQMCarriedItem* Carried = Screen && Screen->GetCarried().IsValid() ? &Screen->GetCarried() : nullptr;

	for (int32 Cell = 0; Cell < GetCellCount(); ++Cell)
	{
		const FBox2f Area = GetCellArea(Cell);
		if (!Painter.IsVisible(Area))
		{
			continue;
		}
		const bool bCellActive = !Carried && Cell == GetActiveCell();
		if (!Items.IsValidIndex(Cell))
		{
			Painter.Slot(Area, bCellActive, bRows ? 0.5f : 1.f);
			if (bRows)
			{
				Painter.Text(FQMPainter::Label, Area.ExpandBy(-10.f), EmptyText.ToString(), Theme.BodyFont, Theme.MutedText);
			}
			continue;
		}
		const FQMListItem& ListItem = Items[Cell];
		const bool bCarried = Carried && Carried->Source.Item.Id == ListItem.Item.Item.Id && Carried->Source.Inventory == ListItem.Item.Inventory;
		const float Opacity = bCarried ? 0.3f : (ListItem.bAvailable ? 1.f : 0.45f);
		if (bRows)
		{
			FQMRowPaint Paint;
			Paint.Item = &ListItem.Item.Item;
			Paint.CustomIcon = &ListItem.Icon;
			Paint.Area = Area;
			Paint.Label = ListItem.Label.ToString();
			Paint.Detail = ListItem.Detail.ToString();
			Paint.Price = ListItem.Price;
			Paint.Currency = ListItem.Currency;
			Paint.DetailColor = ListItem.DetailColor;
			Paint.Opacity = Opacity;
			Paint.bActive = bCellActive;
			Paint.bSelected = Cell == SelectedItem;
			Painter.Row(Paint);
		}
		else
		{
			Painter.Slot(Area, bCellActive);
			FQMItemPaint Paint;
			Paint.Item = &ListItem.Item.Item;
			Paint.CustomIcon = &ListItem.Icon;
			Paint.Area = Area;
			Paint.Quantity = ListItem.Item.Item.Quantity;
			Paint.Opacity = Opacity;
			Paint.bMarkers = false;
			Painter.Item(Paint);
		}
	}

	if (Carried && OnDropped.IsBound() && GetActiveCell() != INDEX_NONE)
	{
		const FBox2f Last = GetCellArea(GetCellCount() - 1);
		const FBox2f Whole(FVector2f::ZeroVector, FVector2f(FMath::Max(Last.Max.X, GetCellArea(FMath::Min(GetCellCount(), ColumnCount) - 1).Max.X), Last.Max.Y));
		Painter.Rounded(FQMPainter::Front, Whole, Theme.Positive.CopyWithNewOpacity(0.08f), Theme.SlotRadius, Theme.Positive, 2.f);
	}
}

bool UQMItemList::NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	UQMScreen* Screen = GetScreen();
	if (!Cast<UQMDragDropOperation>(InOperation) || !Screen || !OnDropped.IsBound())
	{
		return Super::NativeOnDragOver(InGeometry, InDragDropEvent, InOperation);
	}
	if (Screen->HandlePointerOver(this))
	{
		SetActiveCell(FMath::Max(0, FindCellAt(FVector2f(InGeometry.AbsoluteToLocal(InDragDropEvent.GetScreenSpacePosition())))));
	}
	return true;
}

void UQMItemList::NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	Super::NativeOnDragLeave(InDragDropEvent, InOperation);
	if (UQMScreen* Screen = GetScreen())
	{
		Screen->HandlePointerLeft(this);
	}
}

bool UQMItemList::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	UQMScreen* Screen = GetScreen();
	if (!Cast<UQMDragDropOperation>(InOperation) || !Screen || !OnDropped.IsBound())
	{
		return Super::NativeOnDrop(InGeometry, InDragDropEvent, InOperation);
	}
	OnDropped.Execute();
	Screen->EndCarry();
	return true;
}
