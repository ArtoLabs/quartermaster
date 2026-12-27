// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMQuickBar.h"

#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "QMPainter.h"
#include "QMSettings.h"
#include "QMUISubsystem.h"
#include "QMUITheme.h"
#include "Widgets/QMScreen.h"
#include "World/QMInteractorComponent.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

void UQMQuickBar::RefreshSize()
{
	const UQMInventoryComponent* Inventory = GetPlayerInventory();
	const UQMUITheme& Theme = *GetTheme();
	const int32 NewCount = IsDesignTime() ? 8 : (Inventory ? Inventory->GetQuickSlots().Num() : 0);
	const float NewSize = SlotSize > 0.f ? SlotSize : Theme.SlotSize;
	if (CellCount != NewCount || CellSize.X != NewSize)
	{
		CellCount = NewCount;
		ColumnCount = FMath::Max(1, NewCount);
		CellSize = FVector2f(NewSize);
		CellSpacing = Theme.SlotSpacing;
		UpdateSize();
	}
}

void UQMQuickBar::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshSize();
}

void UQMQuickBar::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshSize();
}

bool UQMQuickBar::GetItemInCell(int32 Cell, FQMItemContext& Item) const
{
	UQMInventoryComponent* Inventory = GetPlayerInventory();
	const FQMInventoryEntry* Entry = Inventory && Inventory->GetQuickSlots().IsValidIndex(Cell) ? Inventory->FindEntry(Inventory->GetQuickSlots()[Cell].ItemId) : nullptr;
	if (!Entry)
	{
		return false;
	}
	Item = FQMItemContext();
	Item.Item = Entry->Item;
	Item.Inventory = Inventory;
	Item.Slot = Entry->Slot;
	return true;
}

FText UQMQuickBar::GetEmptyCellText(int32 Cell) const
{
	return Cell != INDEX_NONE ? FText::Format(LOCTEXT("QuickSlot", "Quick slot {0}"), Cell + 1) : FText::GetEmpty();
}

bool UQMQuickBar::PlaceCarried(int32 Cell)
{
	UQMInventoryComponent* Inventory = GetPlayerInventory();
	UQMScreen* Screen = GetScreen();
	if (!Inventory || !Screen || Cell == INDEX_NONE || Screen->GetCarried().Source.Inventory != Inventory)
	{
		return false;
	}
	Inventory->RequestAssignQuickSlot(Cell, Screen->GetCarried().Source.Item.Id);
	Screen->EndCarry();
	PlayThemeSound(GetTheme()->PlaceSound);
	return true;
}

FReply UQMQuickBar::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	UQMInventoryComponent* Inventory = GetPlayerInventory();
	UQMScreen* Screen = GetScreen();
	if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton && Inventory && Screen && !Screen->GetCarried().IsValid())
	{
		// Clears the slot. The item itself is not affected.
		const int32 Cell = FindCellAt(FVector2f(InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition())));
		if (Inventory->GetQuickSlots().IsValidIndex(Cell) && Inventory->GetQuickSlots()[Cell].Definition)
		{
			Inventory->RequestAssignQuickSlot(Cell, FGuid());
		}
		return FReply::Handled();
	}
	if (!Screen && Inventory && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		// During the game, in projects that show the mouse or use touch.
		const int32 Cell = FindCellAt(FVector2f(InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition())));
		if (Inventory->GetQuickSlots().IsValidIndex(Cell) && Inventory->GetQuickSlots()[Cell].Definition)
		{
			Inventory->RequestUseQuickSlot(Cell);
			return FReply::Handled();
		}
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

bool UQMQuickBar::NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	UQMScreen* Screen = GetScreen();
	if (!Cast<UQMDragDropOperation>(InOperation) || !Screen)
	{
		return Super::NativeOnDragOver(InGeometry, InDragDropEvent, InOperation);
	}
	if (Screen->HandlePointerOver(this))
	{
		SetActiveCell(FindCellAt(FVector2f(InGeometry.AbsoluteToLocal(InDragDropEvent.GetScreenSpacePosition()))));
	}
	return true;
}

void UQMQuickBar::NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	Super::NativeOnDragLeave(InDragDropEvent, InOperation);
	if (UQMScreen* Screen = GetScreen())
	{
		Screen->HandlePointerLeft(this);
	}
}

bool UQMQuickBar::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	UQMScreen* Screen = GetScreen();
	if (!Cast<UQMDragDropOperation>(InOperation) || !Screen)
	{
		return Super::NativeOnDrop(InGeometry, InDragDropEvent, InOperation);
	}
	PlaceCarried(FindCellAt(FVector2f(InGeometry.AbsoluteToLocal(InDragDropEvent.GetScreenSpacePosition()))));
	Screen->EndCarry();
	return true;
}

void UQMQuickBar::PaintContent(FQMPainter& Painter) const
{
	const UQMInventoryComponent* Inventory = GetPlayerInventory();
	const UQMUITheme& Theme = *GetTheme();
	const UQMScreen* Screen = GetScreen();
	const TArray<FKey>& Keys = UQMSettings::Get().QuickSlotKeys;
	const bool bCanPlace = Screen && Screen->GetCarried().IsValid() && Screen->GetCarried().Source.Inventory == Inventory;

	// Players with a gamepad select a slot first. The number keys mean nothing to them.
	const UQMUISubsystem* UI = GetUI();
	const UQMInteractorComponent* Interactor = UI && !Screen ? UI->GetInteractor() : nullptr;
	const int32 Selected = Interactor ? Interactor->GetSelectedQuickSlot() : INDEX_NONE;
	const bool bShowKeys = !UI || !UI->IsUsingGamepad();
	for (int32 Cell = 0; Cell < CellCount; ++Cell)
	{
		const FBox2f Area = GetCellArea(Cell);
		const bool bCellActive = Cell == GetActiveCell();
		Painter.Slot(Area, bCellActive || Cell == Selected);
		if (Inventory && Inventory->GetQuickSlots().IsValidIndex(Cell) && Inventory->GetQuickSlots()[Cell].Definition)
		{
			const FQMQuickSlot& QuickSlot = Inventory->GetQuickSlots()[Cell];
			const FQMInventoryEntry* Entry = Inventory->FindEntry(QuickSlot.ItemId);
			FQMItemPaint Paint;
			Paint.Item = Entry ? &Entry->Item : nullptr;
			Paint.Definition = QuickSlot.Definition;
			Paint.Area = Area;
			Paint.Quantity = Entry && QuickSlot.Definition->GetMaxStackSize() > 1 ? Inventory->CountItem(QuickSlot.Definition) : 0;
			Paint.Opacity = Entry ? 1.f : 0.3f;
			Paint.bMarkers = false;
			float Duration = 0.f;
			const float Remaining = Inventory->GetCooldown(QuickSlot.Definition, Duration);
			Paint.Cooldown = Duration > 0.f ? Remaining / Duration : 0.f;
			Painter.Item(Paint);
			if (Entry && Inventory->IsEquipped(QuickSlot.ItemId))
			{
				Painter.Rounded(FQMPainter::Front, Area, FLinearColor::Transparent, Theme.SlotRadius, Theme.Accent, 1.5f);
			}
			if (Remaining > 0.95f)
			{
				Painter.Text(FQMPainter::FrontLabel, Area, FText::AsNumber(FMath::CeilToInt(Remaining)).ToString(), Theme.HeadingFont, Theme.OverlayText, HAlign_Center, VAlign_Center, true);
			}
		}
		if (bShowKeys && Keys.IsValidIndex(Cell) && Keys[Cell].IsValid())
		{
			Painter.Text(FQMPainter::FrontLabel, FBox2f(Area.Min + FVector2f(5.f, 2.f), Area.Max), QMUIText::GetKey(Keys[Cell]).ToString(), Theme.SmallFont, Theme.OverlayText.CopyWithNewOpacity(0.7f), HAlign_Left, VAlign_Top, true);
		}
		if (bCanPlace && bCellActive)
		{
			Painter.Rounded(FQMPainter::Front, Area, Theme.Positive.CopyWithNewOpacity(0.2f), Theme.SlotRadius, Theme.Positive, 2.f);
		}
	}
}

#undef LOCTEXT_NAMESPACE
