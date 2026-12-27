// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMContainerView.h"

#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemCondition.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "QMIconCache.h"
#include "QMPainter.h"
#include "QMUISettings.h"
#include "QMUITheme.h"
#include "Widgets/QMScreen.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

UQMContainerView::UQMContainerView()
	: ContainerTag(QMTags::Container_Main.GetTag())
{
}

// ---------------------------------------------------------------------------------------------------------------- Content

void UQMContainerView::SetContainer(UQMInventoryComponent* NewInventory, const FQMContainerId& NewContainer)
{
	bChosenByCode = true;
	if (Inventory != NewInventory || Container != NewContainer)
	{
		BindInventory(false);
		Inventory = NewInventory;
		Container = NewContainer;
		BindInventory(true);
		SetActiveCell(INDEX_NONE);
	}
	Refresh();
}

void UQMContainerView::SetSlots(const TArray<int32>& Slots, int32 NewSlotsPerRow)
{
	OnlySlots = Slots;
	SlotsPerRow = NewSlotsPerRow;
	Refresh();
}

void UQMContainerView::SetFilter(const FQMItemFilter& NewFilter)
{
	if (Filter != NewFilter)
	{
		Filter = NewFilter;
		bDirty = true;
	}
}

void UQMContainerView::BindInventory(bool bBind)
{
	if (IsValid(Inventory))
	{
		Inventory->OnInventoryChanged.RemoveDynamic(this, &UQMContainerView::HandleInventoryChanged);
		Inventory->OnLayoutChanged.RemoveDynamic(this, &UQMContainerView::HandleInventoryChanged);
		if (bBind)
		{
			Inventory->OnInventoryChanged.AddDynamic(this, &UQMContainerView::HandleInventoryChanged);
			Inventory->OnLayoutChanged.AddDynamic(this, &UQMContainerView::HandleInventoryChanged);
		}
	}
}

void UQMContainerView::NativePreConstruct()
{
	Super::NativePreConstruct();
	Refresh();
}

void UQMContainerView::NativeConstruct()
{
	Super::NativeConstruct();
	if (!bChosenByCode)
	{
		Inventory = GetPlayerInventory();
		Container = FQMContainerId(ContainerTag);
	}
	BindInventory(true);
	Refresh();
}

void UQMContainerView::NativeDestruct()
{
	BindInventory(false);
	Super::NativeDestruct();
}

void UQMContainerView::HandleInventoryChanged(UQMInventoryComponent* ChangedInventory)
{
	bDirty = true;
	bPreviewValid = false;
}

void UQMContainerView::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bChosenByCode && Inventory != GetPlayerInventory())
	{
		// The player controls another character now.
		BindInventory(false);
		Inventory = GetPlayerInventory();
		BindInventory(true);
		bDirty = true;
	}
	if (bDirty)
	{
		Refresh();
	}
	TimeSinceUsability += InDeltaTime;
	if (bAnyRequirements && TimeSinceUsability > 0.5f)
	{
		UpdateUsability();
	}
}

const FQMContainerConfig* UQMContainerView::FindConfig() const
{
	return IsValid(Inventory) ? Inventory->FindContainer(Container) : nullptr;
}

void UQMContainerView::Refresh()
{
	bDirty = false;
	bPreviewValid = false;
	Shown.Reset();
	ShownObjects.Reset();
	CellItems.Reset();
	Blockers.Reset();

	const UQMUITheme& Theme = *GetTheme();
	CellSpacing = Theme.SlotSpacing;
	CellSize = FVector2f(SlotSize > 0.f ? SlotSize : Theme.SlotSize);
	ColumnCount = SlotsPerRow > 0 ? SlotsPerRow : UQMUISettings::Get().SlotsPerRow;
	bRows = false;

	const FQMContainerConfig* Config = FindConfig();
	if (!Config)
	{
		// The UMG designer shows an example.
		ContainerLayout = EQMContainerLayout::Slots;
		CellCount = IsDesignTime() ? (OnlySlots.Num() > 0 ? OnlySlots.Num() : ColumnCount * 4) : 0;
		UpdateSize();
		return;
	}
	ContainerLayout = Config->Layout;

	const auto FindCellOfSlot = [this](int32 SlotIndex) { return OnlySlots.Num() > 0 ? OnlySlots.IndexOfByKey(SlotIndex) : SlotIndex; };
	const FIntPoint GridSize = Inventory->GetGridSize(Container);
	if (ContainerLayout == EQMContainerLayout::Grid)
	{
		ColumnCount = FMath::Max(1, GridSize.X);
		CellCount = GridSize.X * GridSize.Y;
	}
	else if (ContainerLayout == EQMContainerLayout::Slots)
	{
		CellCount = OnlySlots.Num() > 0 ? OnlySlots.Num() : Inventory->GetSlotCount(Container);
		ColumnCount = FMath::Clamp(ColumnCount, 1, FMath::Max(1, CellCount));
	}
	else
	{
		bRows = true;
		CellSize = FVector2f(Theme.SlotSize * 3.f, FMath::RoundToFloat(Theme.SlotSize * 0.62f));
		CellSpacing = FMath::Max(1.f, FMath::RoundToFloat(Theme.SlotSpacing * 0.6f));
	}

	for (const FQMInventoryEntry& Entry : Inventory->GetItemsInContainer(Container))
	{
		if (!Entry.Item.Definition || Entry.Slot.Index < 0)
		{
			continue;
		}
		FShownItem Item;
		Item.Entry = Entry;
		Item.bMatches = !Filter.IsActive() || Filter.Matches(Entry.Item);
		Item.bUsable = Entry.Item.Definition->FindFragment<UQMFragment_Usable>() != nullptr;
		if (Entry.Item.Definition->FindFragment<UQMFragment_Bag>())
		{
			int32 Used = 0;
			int32 Slots = 0;
			for (const FQMContainerId& Inside : Inventory->GetContainersOfItem(Entry.Item.Id))
			{
				const int32 Count = Inventory->GetSlotCount(Inside);
				Slots += Count;
				Used += Count - Inventory->GetFreeSlotCount(Inside);
			}
			Item.Note = Slots > 0 ? FString::Printf(TEXT("%d/%d"), Used, Slots) : FString();
		}

		if (ContainerLayout == EQMContainerLayout::List)
		{
			if (Item.bMatches)
			{
				Item.Cell = Shown.Num();
				CellItems.Add(Shown.Num());
				Shown.Add(MoveTemp(Item));
			}
			continue;
		}
		Item.Cell = FindCellOfSlot(Entry.Slot.Index);
		if (ContainerLayout == EQMContainerLayout::Slots && Config->bIsEquipment)
		{
			if (const UQMFragment_Equippable* Equippable = Entry.Item.Definition->FindFragment<UQMFragment_Equippable>())
			{
				for (int32 SlotIndex = 0; SlotIndex < Config->NamedSlots.Num(); ++SlotIndex)
				{
					const int32 Cell = FindCellOfSlot(SlotIndex);
					if (Cell != INDEX_NONE && SlotIndex != Entry.Slot.Index && Equippable->BlockedSlots.HasTag(Config->NamedSlots[SlotIndex].SlotTag))
					{
						Blockers.Add(Cell, Shown.Num());
					}
				}
			}
		}
		Shown.Add(MoveTemp(Item));
	}

	if (ContainerLayout == EQMContainerLayout::List)
	{
		// An empty list still needs a row that items can be dropped into.
		CellCount = FMath::Max(1, Shown.Num());
	}
	else
	{
		CellItems.Init(INDEX_NONE, CellCount);
		for (int32 Index = 0; Index < Shown.Num(); ++Index)
		{
			const FQMFootprint Footprint = ContainerLayout == EQMContainerLayout::Grid ? Shown[Index].Entry.Item.Definition->GetFootprint(Shown[Index].Entry.Rotation) : FQMFootprint();
			for (int32 Y = 0; Y < Footprint.Size.Y; ++Y)
			{
				for (int32 X = 0; X < Footprint.Size.X; ++X)
				{
					const int32 Cell = Shown[Index].Cell == INDEX_NONE ? INDEX_NONE : Shown[Index].Cell + Y * ColumnCount + X;
					if (Footprint.Covers(X, Y) && CellItems.IsValidIndex(Cell))
					{
						CellItems[Cell] = Index;
					}
				}
			}
		}
	}
	for (const FShownItem& Item : Shown)
	{
		ShownObjects.AddUnique(Item.Entry.Item.Definition);
	}
	UpdateUsability();
	UpdateSize();
	NotifyContentChanged();
}

void UQMContainerView::UpdateUsability()
{
	TimeSinceUsability = 0.f;
	bAnyRequirements = false;
	UQMInventoryComponent* Player = GetPlayerInventory();
	if (!Player)
	{
		return;
	}
	for (FShownItem& Item : Shown)
	{
		const UQMFragment_Equippable* Equippable = Item.Entry.Item.Definition->FindFragment<UQMFragment_Equippable>();
		const UQMFragment_Usable* Usable = Item.Entry.Item.Definition->FindFragment<UQMFragment_Usable>();
		Item.bUnusable = false;
		if (Equippable && Equippable->Requirements.Num() > 0)
		{
			bAnyRequirements = true;
			Item.bUnusable = !UQMItemCondition::AreAllMet(Equippable->Requirements, Player->GetAvatar(), Player);
		}
		if (Usable && Usable->Requirements.Num() > 0)
		{
			bAnyRequirements = true;
			Item.bUnusable |= !UQMItemCondition::AreAllMet(Usable->Requirements, Player->GetAvatar(), Player);
		}
	}
}

FQMSlotRef UQMContainerView::GetSlotOfCell(int32 Cell) const
{
	int32 Index = Cell;
	if (ContainerLayout == EQMContainerLayout::List)
	{
		const FShownItem* Item = FindShownItem(Cell);
		Index = Item ? Item->Entry.Slot.Index : 0;
	}
	else if (OnlySlots.Num() > 0)
	{
		Index = OnlySlots.IsValidIndex(Cell) ? OnlySlots[Cell] : INDEX_NONE;
	}
	return FQMSlotRef(Container, Index);
}

bool UQMContainerView::GetItemInCell(int32 Cell, FQMItemContext& Item) const
{
	const FShownItem* Found = FindShownItem(Cell);
	if (!Found || !IsValid(Inventory))
	{
		return false;
	}
	Item = FQMItemContext();
	Item.Item = Found->Entry.Item;
	Item.Inventory = Inventory;
	Item.Slot = Found->Entry.Slot;
	return true;
}

FText UQMContainerView::GetEmptyCellText(int32 Cell) const
{
	if (const FQMSlotDefinition* Definition = IsValid(Inventory) && ContainerLayout == EQMContainerLayout::Slots ? Inventory->FindSlotDefinition(GetSlotOfCell(Cell)) : nullptr)
	{
		return Definition->DisplayName;
	}
	return FText::GetEmpty();
}

// ------------------------------------------------------------------------------------------------------------ Moving items

void UQMContainerView::SetPointer(const FGeometry& Geometry, const FVector2D& ScreenPosition)
{
	Pointer = FVector2f(Geometry.AbsoluteToLocal(ScreenPosition));
}

FQMFootprint UQMContainerView::GetCarriedFootprint() const
{
	const UQMScreen* Screen = GetScreen();
	const UQMItemDefinition* Definition = Screen ? ToRawPtr(Screen->GetCarried().Source.Item.Definition) : nullptr;
	return Definition && ContainerLayout == EQMContainerLayout::Grid ? Definition->GetFootprint(static_cast<uint8>(Screen->GetCarriedTurns())) : FQMFootprint();
}

FQMSlotRef UQMContainerView::GetDropSlot(int32 Cell) const
{
	if (ContainerLayout != EQMContainerLayout::Grid)
	{
		return GetSlotOfCell(Cell);
	}
	const FQMFootprint Footprint = GetCarriedFootprint();
	const int32 Rows = CellCount / FMath::Max(1, ColumnCount);
	const FVector2f Middle = Pointer.IsSet() ? Pointer.GetValue() : GetCellArea(Cell).GetCenter();
	const FVector2f Pitch = CellSize + FVector2f(CellSpacing);
	const int32 X = FMath::Clamp(FMath::RoundToInt(Middle.X / Pitch.X - Footprint.Size.X * 0.5f), 0, FMath::Max(0, ColumnCount - Footprint.Size.X));
	const int32 Y = FMath::Clamp(FMath::RoundToInt(Middle.Y / Pitch.Y - Footprint.Size.Y * 0.5f), 0, FMath::Max(0, Rows - Footprint.Size.Y));
	return FQMSlotRef(Container, Y * ColumnCount + X);
}

EQMResult UQMContainerView::PreviewDrop(const FQMSlotRef& TargetSlot) const
{
	const UQMScreen* Screen = GetScreen();
	if (!Screen || !Screen->GetCarried().IsValid() || !IsValid(Inventory))
	{
		return EQMResult::InvalidRequest;
	}
	const FQMCarriedItem& Carried = Screen->GetCarried();
	if (!bPreviewValid || DropPreview.ItemId != Carried.Source.Item.Id || DropPreview.Slot != TargetSlot || DropPreview.Quantity != Carried.Quantity || DropPreview.Rotation != Screen->GetCarriedTurns())
	{
		DropPreview.ItemId = Carried.Source.Item.Id;
		DropPreview.Slot = TargetSlot;
		DropPreview.Quantity = Carried.Quantity;
		DropPreview.Rotation = Screen->GetCarriedTurns();
		DropPreview.Result = Screen->PreviewPlacing(Inventory, TargetSlot);
		bPreviewValid = true;
	}
	return DropPreview.Result;
}

EQMResult UQMContainerView::GetDropResult() const
{
	return GetActiveCell() != INDEX_NONE ? PreviewDrop(GetDropSlot(GetActiveCell())) : EQMResult::InvalidRequest;
}

bool UQMContainerView::PlaceCarried(int32 Cell)
{
	UQMScreen* Screen = GetScreen();
	return Screen && Cell != INDEX_NONE && IsValid(Inventory) && Screen->PlaceCarried(Inventory, GetDropSlot(Cell));
}

FReply UQMContainerView::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	SetPointer(InGeometry, InMouseEvent.GetScreenSpacePosition());
	const FReply Reply = Super::NativeOnMouseMove(InGeometry, InMouseEvent);

	// Items lose their "new" mark as soon as the player has looked at them.
	const FShownItem* Item = FindShownItem(GetActiveCell());
	UQMInventoryComponent* Player = GetPlayerInventory();
	if (Item && Inventory == Player && Player && Item->Entry.Item.HasFlag(EQMItemFlags::New))
	{
		Player->RequestSetFlag(Item->Entry.Item.Id, EQMItemFlags::New, false);
	}
	return Reply;
}

bool UQMContainerView::NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	UQMScreen* Screen = GetScreen();
	if (!Cast<UQMDragDropOperation>(InOperation) || !Screen)
	{
		return Super::NativeOnDragOver(InGeometry, InDragDropEvent, InOperation);
	}
	SetPointer(InGeometry, InDragDropEvent.GetScreenSpacePosition());
	if (Screen->HandlePointerOver(this))
	{
		SetActiveCell(FindCellAt(Pointer.GetValue()));
	}
	return true;
}

void UQMContainerView::NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	Super::NativeOnDragLeave(InDragDropEvent, InOperation);
	if (UQMScreen* Screen = GetScreen())
	{
		Screen->HandlePointerLeft(this);
	}
}

bool UQMContainerView::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	if (!Cast<UQMDragDropOperation>(InOperation))
	{
		return Super::NativeOnDrop(InGeometry, InDragDropEvent, InOperation);
	}
	SetPointer(InGeometry, InDragDropEvent.GetScreenSpacePosition());
	PlaceCarried(FindCellAt(Pointer.GetValue()));
	if (UQMScreen* Screen = GetScreen())
	{
		Screen->EndCarry();
	}
	return true;
}

// --------------------------------------------------------------------------------------------------------------- Painting

FBox2f UQMContainerView::GetOccupiedArea(int32 Cell) const
{
	const FShownItem* Item = ContainerLayout == EQMContainerLayout::Grid ? FindShownItem(Cell) : nullptr;
	if (!Item || !Item->Entry.Item.Definition)
	{
		return GetCellArea(Cell);
	}
	const FIntPoint Size = Item->Entry.Item.Definition->GetFootprint(Item->Entry.Rotation).Size;
	return FBox2f(GetCellArea(Item->Cell).Min, GetCellArea(Item->Cell + (Size.Y - 1) * ColumnCount + Size.X - 1).Max);
}

void UQMContainerView::PaintContent(FQMPainter& Painter) const
{
	const FQMContainerConfig* Config = FindConfig();
	if (!Config)
	{
		for (int32 Cell = 0; IsDesignTime() && Cell < CellCount; ++Cell)
		{
			Painter.Slot(GetCellArea(Cell), false);
		}
		return;
	}
	if (ContainerLayout == EQMContainerLayout::List)
	{
		PaintList(Painter);
	}
	else
	{
		PaintSlots(Painter, *Config);
	}
	PaintDropPreview(Painter, *Config);
}

void UQMContainerView::PaintSlots(FQMPainter& Painter, const FQMContainerConfig& Config) const
{
	const UQMUITheme& Theme = *GetTheme();
	const UQMScreen* Screen = GetScreen();
	const FQMCarriedItem* Carried = Screen && Screen->GetCarried().IsValid() ? &Screen->GetCarried() : nullptr;

	for (int32 Cell = 0; Cell < CellCount; ++Cell)
	{
		const FBox2f Area = GetCellArea(Cell);
		if (!Painter.IsVisible(Area))
		{
			continue;
		}
		Painter.Slot(Area, false);
		if (CellItems[Cell] != INDEX_NONE)
		{
			continue;
		}
		if (const int32* Blocker = Blockers.Find(Cell))
		{
			// The second hand is needed for the weapon in the first one.
			FQMItemPaint Paint;
			Paint.Item = &Shown[*Blocker].Entry.Item;
			Paint.Area = Area;
			Paint.Opacity = 0.22f;
			Paint.bBackground = false;
			Paint.bMarkers = false;
			Painter.Item(Paint);
			continue;
		}
		const int32 SlotIndex = OnlySlots.IsValidIndex(Cell) ? OnlySlots[Cell] : Cell;
		if (ContainerLayout == EQMContainerLayout::Slots && Config.NamedSlots.IsValidIndex(SlotIndex))
		{
			Painter.Symbol(FQMPainter::Icon, Area.ExpandBy(-CellSize.X * 0.17f), UQMIconCache::Find(Config.NamedSlots[SlotIndex].EmptyIcon), Theme.MutedText.CopyWithNewOpacity(0.32f));
		}
	}

	for (const FShownItem& Item : Shown)
	{
		if (Item.Cell == INDEX_NONE || Item.Cell >= CellCount)
		{
			continue;
		}
		const FBox2f Area = GetOccupiedArea(Item.Cell);
		if (!Painter.IsVisible(Area))
		{
			continue;
		}
		const bool bCarried = Carried && Carried->Source.Item.Id == Item.Entry.Item.Id;
		const FQMFootprint Footprint = ContainerLayout == EQMContainerLayout::Grid ? Item.Entry.Item.Definition->GetFootprint(Item.Entry.Rotation) : FQMFootprint();

		FQMItemPaint Paint;
		Paint.Item = &Item.Entry.Item;
		Paint.Area = Area;
		Paint.Quantity = Item.Entry.Item.Quantity - (bCarried && Carried->Quantity > 0 ? Carried->Quantity : 0);
		Paint.QuarterTurns = Item.Entry.Rotation;
		Paint.Opacity = bCarried && Carried->Quantity == 0 ? 0.3f : (Item.bMatches ? 1.f : 0.18f);
		Paint.bUnusable = Item.bUnusable;
		Paint.Note = Item.Note;
		Paint.Footprint = Footprint.Cells.Num() > 0 ? &Footprint : nullptr;
		Paint.CellSize = CellSize.X;
		Paint.CellSpacing = CellSpacing;
		if (Item.bUsable)
		{
			float Duration = 0.f;
			const float Remaining = Inventory->GetCooldown(Item.Entry.Item.Definition, Duration);
			Paint.Cooldown = Duration > 0.f ? Remaining / Duration : 0.f;
		}
		Painter.Item(Paint);
	}

	if (!Carried && GetActiveCell() != INDEX_NONE)
	{
		Painter.Rounded(FQMPainter::Front, GetOccupiedArea(GetActiveCell()), FLinearColor(1.f, 1.f, 1.f, 0.045f), Theme.SlotRadius, Theme.Accent, 2.f);
	}
}

void UQMContainerView::PaintList(FQMPainter& Painter) const
{
	const UQMUITheme& Theme = *GetTheme();
	const UQMScreen* Screen = GetScreen();
	const FQMCarriedItem* Carried = Screen && Screen->GetCarried().IsValid() ? &Screen->GetCarried() : nullptr;
	if (Shown.Num() == 0)
	{
		Painter.Slot(GetCellArea(0), false, 0.6f);
		Painter.Text(FQMPainter::Label, GetCellArea(0).ExpandBy(-10.f), (Filter.IsActive() ? LOCTEXT("NoMatches", "Nothing found") : LOCTEXT("EmptyList", "Empty")).ToString(), Theme.BodyFont, Theme.MutedText);
		return;
	}
	for (const FShownItem& Item : Shown)
	{
		const FBox2f Area = GetCellArea(Item.Cell);
		if (Painter.IsVisible(Area))
		{
			const bool bCarried = Carried && Carried->Source.Item.Id == Item.Entry.Item.Id && Carried->Quantity == 0;
			const float Weight = Item.Entry.Item.GetStackWeight();
			FQMRowPaint Paint;
			Paint.Item = &Item.Entry.Item;
			Paint.Area = Area;
			Paint.Detail = Weight > 0.f ? UQMSettings::Get().FormatWeight(Weight).ToString() : FString();
			Paint.DetailColor = Theme.MutedText;
			Paint.Opacity = bCarried ? 0.3f : 1.f;
			Paint.bActive = !Carried && Item.Cell == GetActiveCell();
			Painter.Row(Paint);
		}
	}
}

void UQMContainerView::PaintDropPreview(FQMPainter& Painter, const FQMContainerConfig& Config) const
{
	const UQMScreen* Screen = GetScreen();
	if (!Screen || !Screen->GetCarried().IsValid() || GetActiveCell() == INDEX_NONE)
	{
		return;
	}
	const UQMUITheme& Theme = *GetTheme();
	const FQMSlotRef TargetSlot = GetDropSlot(GetActiveCell());
	const EQMResult Result = PreviewDrop(TargetSlot);
	const bool bPossible = Result == EQMResult::Success || Result == EQMResult::Partial;
	const FLinearColor Color = Result == EQMResult::NothingToDo ? Theme.MutedText : (bPossible ? Theme.Positive : Theme.Negative);
	if (ContainerLayout == EQMContainerLayout::List)
	{
		const FBox2f Whole(FVector2f::ZeroVector, FVector2f(GetCellArea(0).Max.X, GetCellArea(CellCount - 1).Max.Y));
		Painter.Rounded(FQMPainter::Front, Whole, Color.CopyWithNewOpacity(0.08f), Theme.SlotRadius, Color, 2.f);
		return;
	}
	const FQMFootprint Footprint = GetCarriedFootprint();
	const int32 First = ContainerLayout == EQMContainerLayout::Grid ? TargetSlot.Index : GetActiveCell();
	for (int32 Y = 0; Y < Footprint.Size.Y; ++Y)
	{
		for (int32 X = 0; X < Footprint.Size.X; ++X)
		{
			const int32 Cell = First + Y * ColumnCount + X;
			if (Footprint.Covers(X, Y) && Cell < CellCount)
			{
				Painter.Rounded(FQMPainter::Front, GetCellArea(Cell), Color.CopyWithNewOpacity(0.22f), Theme.SlotRadius, Color, 2.f);
			}
		}
	}

	// Without a mouse, the item is shown above the slot it would go to.
	if (Screen->IsCarriedByCursor())
	{
		FQMItemPaint Paint;
		Paint.Item = &Screen->GetCarried().Source.Item;
		Paint.Area = FBox2f(GetCellArea(First).Min, GetCellArea(FMath::Min(CellCount - 1, First + (Footprint.Size.Y - 1) * ColumnCount + Footprint.Size.X - 1)).Max).ShiftBy(FVector2f(-5.f, -7.f));
		Paint.Quantity = Screen->GetCarried().GetUnits();
		Paint.QuarterTurns = ContainerLayout == EQMContainerLayout::Grid ? Screen->GetCarriedTurns() : 0;
		Paint.bBackground = false;
		Paint.bMarkers = false;
		Painter.Lifted(Paint);
	}
}

#undef LOCTEXT_NAMESPACE
