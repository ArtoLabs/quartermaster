// Copyright 2026 ArtoLabs. All Rights Reserved.

// The part of the inventory component that adds, moves, stacks and sorts items.

#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Inventory/QMContainerRule.h"
#include "Inventory/QMInventoryComponent.h"
#include "Inventory/QMSpaceMap.h"
#include "Items/QMItemCondition.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "Items/QMItemRegistry.h"
#include "Loot/QMLootTable.h"
#include "QMSettings.h"
#include "QuartermasterModule.h"

namespace
{
	/** Bags cannot be nested deeper than this. Protects against endless loops should data ever be inconsistent. */
	constexpr int32 MaxNesting = 32;

	/** Adds units of one stack to another and lets the fragments combine their state. */
	void StackOnto(FQMItemInstance& Into, const FQMItemInstance& From, int32 Units)
	{
		for (const TObjectPtr<UQMItemFragment>& Fragment : Into.Definition->Fragments)
		{
			if (Fragment)
			{
				Fragment->OnStacked(Into, Into.Quantity, From, Units);
			}
		}
		Into.Quantity += Units;

		// Protection the player gave to one of the stacks must not get lost.
		Into.Flags |= From.Flags & static_cast<uint8>(EQMItemFlags::Favorite | EQMItemFlags::Locked);
	}

	bool DoFootprintsOverlap(const FIntPoint& PositionA, const FQMFootprint& A, const FIntPoint& PositionB, const FQMFootprint& B)
	{
		const int32 Left = FMath::Max(PositionA.X, PositionB.X);
		const int32 Top = FMath::Max(PositionA.Y, PositionB.Y);
		const int32 Right = FMath::Min(PositionA.X + A.Size.X, PositionB.X + B.Size.X);
		const int32 Bottom = FMath::Min(PositionA.Y + A.Size.Y, PositionB.Y + B.Size.Y);
		for (int32 Y = Top; Y < Bottom; ++Y)
		{
			for (int32 X = Left; X < Right; ++X)
			{
				if (A.Covers(X - PositionA.X, Y - PositionA.Y) && B.Covers(X - PositionB.X, Y - PositionB.Y))
				{
					return true;
				}
			}
		}
		return false;
	}

	FQMFootprint GetFootprintIn(const FQMContainerConfig& Config, const FQMItemInstance& Item, uint8 Rotation)
	{
		return Config.Layout == EQMContainerLayout::Grid && Item.Definition ? Item.Definition->GetFootprint(Rotation) : FQMFootprint();
	}
}

// ------------------------------------------------------------------------------------------------------------------ Space

bool UQMInventoryComponent::HasContents(const FGuid& ItemId) const
{
	return Items.Entries.ContainsByPredicate([&ItemId](const FQMInventoryEntry& Entry) { return Entry.Slot.Container.OwnerItem == ItemId; });
}

TArray<FGuid> UQMInventoryComponent::GetItemIdsInside(const FGuid& ItemId) const
{
	TArray<FGuid> Result;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (Entry.Slot.Container.OwnerItem == ItemId)
		{
			Result.Add(Entry.Item.Id);
		}
	}
	return Result;
}

EQMResult UQMInventoryComponent::CheckContainerAccess(const FQMContainerId& Container, const UQMInventoryComponent* User, EQMAccess Access) const
{
	const FQMContainerConfig* Config = FindContainer(Container);
	if (!Config)
	{
		return EQMResult::ContainerNotFound;
	}
	for (const TObjectPtr<UQMContainerRule>& Rule : Config->Rules)
	{
		if (Rule && !Rule->CanAccess(this, User ? User->GetAvatar() : nullptr, Access))
		{
			return EQMResult::AccessDenied;
		}
	}
	return EQMResult::Success;
}

EQMResult UQMInventoryComponent::CheckAccepted(const FQMContainerId& Container, const FQMItemInstance& Item, int32 SlotIndex) const
{
	const FQMContainerConfig* Config = FindContainer(Container);
	const UQMItemDefinition* Definition = Item.Definition;
	if (!Config || !Definition)
	{
		return Config ? EQMResult::InvalidRequest : EQMResult::ContainerNotFound;
	}

	const FGameplayTagContainer Tags = Item.GetAllTags();
	if ((!Config->Accepts.IsEmpty() && !Config->Accepts.Matches(Tags)) || Tags.HasAny(Config->Rejects))
	{
		return EQMResult::NotAccepted;
	}

	const UQMFragment_Equippable* Equippable = Config->bIsEquipment ? Definition->FindFragment<UQMFragment_Equippable>() : nullptr;
	if (Config->bIsEquipment && !Equippable)
	{
		return EQMResult::NotAccepted;
	}
	const auto DoesSlotAccept = [&Tags, Equippable](const FQMSlotDefinition& Slot)
	{
		return (Slot.Accepts.IsEmpty() || Slot.Accepts.Matches(Tags)) && (!Equippable || Slot.SlotTag.MatchesAny(Equippable->Slots));
	};
	if (Config->NamedSlots.IsValidIndex(SlotIndex))
	{
		if (!DoesSlotAccept(Config->NamedSlots[SlotIndex]))
		{
			return EQMResult::NotAccepted;
		}
	}
	else if (SlotIndex == INDEX_NONE)
	{
		// If every slot has a meaning of its own, at least one of them has to fit.
		const bool bOnlyNamedSlots = Config->bIsEquipment || (Config->NamedSlots.Num() > 0 && Config->NamedSlots.Num() >= GetSlotLimit(Container, *Config));
		if (bOnlyNamedSlots && !Config->NamedSlots.ContainsByPredicate(DoesSlotAccept))
		{
			return EQMResult::NotAccepted;
		}
	}
	else if (Config->bIsEquipment)
	{
		return EQMResult::NotAccepted;
	}

	if (Equippable && !UQMItemCondition::AreAllMet(Equippable->Requirements, GetAvatar(), const_cast<UQMInventoryComponent*>(this)))
	{
		return EQMResult::RequirementsNotMet;
	}

	if (Container.IsNested())
	{
		if (Container.OwnerItem == Item.Id || IsInside(Container.OwnerItem, Item.Id))
		{
			// A bag cannot be put into itself.
			return EQMResult::NotAccepted;
		}
		if (Container.Tag == QMTags::Container_Contents && Definition->FindFragment<UQMFragment_Bag>())
		{
			const FQMInventoryEntry* Holder = FindEntry(Container.OwnerItem);
			const UQMFragment_Bag* Bag = Holder && Holder->Item.Definition ? Holder->Item.Definition->FindFragment<UQMFragment_Bag>() : nullptr;
			if (Bag && !Bag->bAllowNestedBags)
			{
				return EQMResult::NotAccepted;
			}
		}
	}

	if (ActingUser)
	{
		// Arranging items inside a container is always fine, only putting something in needs permission.
		const FQMInventoryEntry* Current = FindEntry(Item.Id);
		if (!Current || Current->Slot.Container != Container)
		{
			if (!Config->bAllowInsert || CheckContainerAccess(Container, ActingUser, EQMAccess::Deposit) != EQMResult::Success)
			{
				return EQMResult::NotAccepted;
			}
		}
	}
	for (const TObjectPtr<UQMContainerRule>& Rule : Config->Rules)
	{
		if (Rule && !Rule->CanInsert(this, Item, SlotIndex))
		{
			return EQMResult::NotAccepted;
		}
	}
	return EQMResult::Success;
}

bool UQMInventoryComponent::IsPositionValid(const FQMSlotRef& Slot, const FQMContainerConfig& Config, const FQMFootprint& Footprint) const
{
	if (Slot.Index < 0 || Slot.Index >= GetSlotLimit(Slot.Container, Config))
	{
		return false;
	}
	if (Config.Layout != EQMContainerLayout::Grid)
	{
		return true;
	}
	const FIntPoint GridSize = GetGridSize(Slot.Container);
	return Slot.Index % GridSize.X + Footprint.Size.X <= GridSize.X && Slot.Index / GridSize.X + Footprint.Size.Y <= GridSize.Y;
}

TArray<FGuid> UQMInventoryComponent::FindBlockers(const FQMSlotRef& Slot, const FQMFootprint& Footprint, const TArray<FGuid>& IgnoredItems) const
{
	TArray<FGuid> Blockers;
	const FQMContainerConfig* Config = FindContainer(Slot.Container);
	if (!Config || Slot.Index < 0)
	{
		return Blockers;
	}
	const bool bGrid = Config->Layout == EQMContainerLayout::Grid;
	const int32 Columns = FMath::Max(1, Config->Columns);
	const FIntPoint Position(Slot.Index % Columns, Slot.Index / Columns);
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (Entry.Slot.Container != Slot.Container || Entry.Slot.Index < 0 || IgnoredItems.Contains(Entry.Item.Id))
		{
			continue;
		}
		const bool bBlocks = bGrid
			? DoFootprintsOverlap(Position, Footprint, FIntPoint(Entry.Slot.Index % Columns, Entry.Slot.Index / Columns), GetFootprintIn(*Config, Entry.Item, Entry.Rotation))
			: Entry.Slot.Index == Slot.Index;
		if (bBlocks)
		{
			Blockers.Add(Entry.Item.Id);
		}
	}
	return Blockers;
}

EQMResult UQMInventoryComponent::CanPlace(const FQMItemInstance& Item, const FQMSlotRef& Slot, uint8 Rotation, const TArray<FGuid>& IgnoredItems) const
{
	const FQMContainerConfig* Config = FindContainer(Slot.Container);
	if (!Config)
	{
		return EQMResult::ContainerNotFound;
	}
	const FQMFootprint Footprint = GetFootprintIn(*Config, Item, Rotation);
	if (!IsPositionValid(Slot, *Config, Footprint))
	{
		return EQMResult::InvalidSlot;
	}
	const EQMResult Accepted = CheckAccepted(Slot.Container, Item, Slot.Index);
	if (Accepted != EQMResult::Success)
	{
		return Accepted;
	}
	return FindBlockers(Slot, Footprint, IgnoredItems).Num() > 0 ? EQMResult::SlotOccupied : EQMResult::Success;
}

FQMSpaceMap UQMInventoryComponent::MakeSpaceMap(const FQMContainerId& Container, const FQMContainerConfig& Config, const TArray<FGuid>& IgnoredItems) const
{
	FQMSpaceMap Map = Config.Layout == EQMContainerLayout::Grid ? FQMSpaceMap(GetGridSize(Container)) : FQMSpaceMap(GetSlotLimit(Container, Config));
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (Entry.Slot.Container == Container && !IgnoredItems.Contains(Entry.Item.Id))
		{
			Map.Fill(Entry.Slot.Index, GetFootprintIn(Config, Entry.Item, Entry.Rotation));
		}
	}
	return Map;
}

bool UQMInventoryComponent::FindFreePlace(const FQMContainerId& Container, const FQMItemInstance& Item, FQMSlotRef& OutSlot, uint8& OutRotation, const TArray<FGuid>& IgnoredItems) const
{
	const FQMContainerConfig* Config = FindContainer(Container);
	if (!Config || CheckAccepted(Container, Item) != EQMResult::Success)
	{
		return false;
	}
	const FQMSpaceMap Map = MakeSpaceMap(Container, *Config, IgnoredItems);
	const int32 RotationCount = Config->Layout == EQMContainerLayout::Grid ? Item.Definition->GetRotationCount() : 1;
	const bool bCheckEachSlot = Config->NamedSlots.Num() > 0 || Config->Rules.Num() > 0;
	for (int32 Rotation = 0; Rotation < RotationCount; ++Rotation)
	{
		const FQMFootprint Footprint = GetFootprintIn(*Config, Item, static_cast<uint8>(Rotation));
		for (int32 Index = Map.FindFree(Footprint); Index != INDEX_NONE; Index = Map.FindFree(Footprint, Index + 1))
		{
			if (!bCheckEachSlot || CheckAccepted(Container, Item, Index) == EQMResult::Success)
			{
				OutSlot = FQMSlotRef(Container, Index);
				OutRotation = static_cast<uint8>(Rotation);
				return true;
			}
			if (Config->IsUnlimitedList())
			{
				// All positions of a list are alike, so there is no point in trying the next one.
				break;
			}
		}
	}
	return false;
}

float UQMInventoryComponent::GetWeightShare(const FQMContainerId& From, const FQMContainerId& Enclosing) const
{
	float Share = 1.f;
	FQMContainerId Current = From;
	for (int32 Depth = 0; Depth < MaxNesting; ++Depth)
	{
		if (Current == Enclosing)
		{
			return Share;
		}
		const FQMInventoryEntry* Holder = Current.IsNested() ? FindEntry(Current.OwnerItem) : nullptr;
		const FQMContainerConfig* Config = Holder ? FindContainer(Current) : nullptr;
		if (!Config)
		{
			break;
		}
		Share *= Config->WeightMultiplier;
		Current = Holder->Slot.Container;
	}
	return 0.f;
}

float UQMInventoryComponent::GetCarriedShare(const FQMContainerId& From) const
{
	float Share = 1.f;
	FQMContainerId Current = From;
	for (int32 Depth = 0; Depth < MaxNesting; ++Depth)
	{
		const FQMContainerConfig* Config = FindContainer(Current);
		if (!Config)
		{
			return 0.f;
		}
		Share *= Config->WeightMultiplier;
		if (!Current.IsNested())
		{
			return Share;
		}
		Current = FindEntry(Current.OwnerItem)->Slot.Container;
	}
	return 0.f;
}

int32 UQMInventoryComponent::GetQuantityWithinLimits(const FQMContainerId& Container, const FQMItemInstance& Item, float ExtraWeight, int32 Desired, EQMResult& OutLimit, const FQMContainerId* MovedFrom) const
{
	const FQMContainerConfig* Config = FindContainer(Container);
	if (Desired <= 0 || !Item.Definition || !Config)
	{
		return 0;
	}
	int32 Allowed = Desired;
	const double UnitWeight = Item.Definition->Weight + static_cast<double>(ExtraWeight) / Desired;
	const auto ApplyLimit = [&Allowed, &OutLimit](double Free, double PerUnit, EQMResult Reason)
	{
		if (PerUnit > UE_SMALL_NUMBER)
		{
			// Tolerates rounding errors: ten items of 0.1 kg do fit into a bag for 1 kg.
			const double Fitting = FMath::FloorToDouble((Free + 0.001) / PerUnit);
			if (Fitting < Allowed)
			{
				Allowed = FMath::Max(0, static_cast<int32>(Fitting));
				OutLimit = Reason;
			}
		}
	};

	// An item weighs on the container it is in, on the bag around that container, and so on. If it is only moved within
	// this inventory, part of that weight is already there.
	double Share = 1.0;
	FQMContainerId Current = Container;
	for (int32 Depth = 0; Depth < MaxNesting; ++Depth)
	{
		const FQMContainerConfig* CurrentConfig = FindContainer(Current);
		if (!CurrentConfig)
		{
			break;
		}
		if (const float MaxWeight = GetMaxContainerWeight(Current); MaxWeight > 0.f)
		{
			const double AlreadyThere = MovedFrom ? GetWeightShare(*MovedFrom, Current) : 0.0;
			ApplyLimit(MaxWeight - GetContainerWeight(Current), UnitWeight * (Share - AlreadyThere), EQMResult::TooHeavy);
		}
		Share *= CurrentConfig->WeightMultiplier;
		const FQMInventoryEntry* Holder = Current.IsNested() ? FindEntry(Current.OwnerItem) : nullptr;
		if (!Holder)
		{
			break;
		}
		Current = Holder->Slot.Container;
	}

	if (Config->MaxVolume > 0.f && (!MovedFrom || *MovedFrom != Container))
	{
		ApplyLimit(Config->MaxVolume - GetContainerVolume(Container), Item.Definition->Volume, EQMResult::TooBulky);
	}
	if (const float MaxCarried = GetMaxCarriedWeight(); MaxCarried > 0.f && !ActiveLayout.bAllowOverweight)
	{
		const double AlreadyCarried = MovedFrom ? GetCarriedShare(*MovedFrom) : 0.0;
		ApplyLimit(MaxCarried - GetCarriedWeight(), UnitWeight * (Share - AlreadyCarried), EQMResult::TooHeavy);
	}
	return Allowed;
}

int32 UQMInventoryComponent::GetCarryAllowance(const UQMItemDefinition& Item, int32 Desired) const
{
	return Item.MaxCarried > 0 ? FMath::Clamp(Item.MaxCarried - CountItem(&Item), 0, Desired) : Desired;
}

TArray<FQMContainerId> UQMInventoryComponent::GetAutoPlaceContainers(const FQMItemInstance& Item) const
{
	TArray<TPair<int32, FQMContainerId>> Candidates;
	for (const FQMContainerConfig& Config : ActiveLayout.Containers)
	{
		if (Config.AutoPlacePriority >= 0 && !Config.bIsEquipment)
		{
			Candidates.Emplace(Config.AutoPlacePriority, FQMContainerId(Config.Tag));
		}
	}
	// Bags take part as well if they are set up for it, for example a pouch that collects all herbs.
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		const UQMFragment_Bag* Bag = Entry.Item.Definition ? Entry.Item.Definition->FindFragment<UQMFragment_Bag>() : nullptr;
		if (Bag && Bag->Container.AutoPlacePriority >= 0 && Entry.Item.Id != Item.Id)
		{
			Candidates.Emplace(Bag->Container.AutoPlacePriority, FQMContainerId(QMTags::Container_Contents, Entry.Item.Id));
		}
	}
	Candidates.StableSort([](const TPair<int32, FQMContainerId>& A, const TPair<int32, FQMContainerId>& B) { return A.Key > B.Key; });

	TArray<FQMContainerId> Result;
	for (const TPair<int32, FQMContainerId>& Candidate : Candidates)
	{
		if (CheckAccepted(Candidate.Value, Item) == EQMResult::Success)
		{
			Result.Add(Candidate.Value);
		}
	}
	return Result;
}

int32 UQMInventoryComponent::GetSpaceFor(UQMItemDefinition* Item, int32 MaxQuantity) const
{
	if (!Item || MaxQuantity <= 0)
	{
		return 0;
	}
	FRandomStream Random(0);
	const FQMItemInstance Sample = Item->CreateInstance(1, 0, Random);
	const TArray<FGuid> Nothing;
	EQMResult Limit = EQMResult::NoSpace;
	int64 Space = 0;
	for (const FQMContainerId& Container : GetAutoPlaceContainers(Sample))
	{
		const FQMContainerConfig& Config = *FindContainer(Container);
		const int32 MaxStack = GetMaxStackSize(Container, Item);
		int64 ContainerSpace = 0;
		if (MaxStack > 1)
		{
			for (const FQMInventoryEntry& Entry : Items.Entries)
			{
				if (Entry.Slot.Container == Container && Entry.Item.CanStackWith(Sample))
				{
					ContainerSpace += FMath::Max(0, MaxStack - Entry.Item.Quantity);
				}
			}
		}
		FQMSpaceMap Map = MakeSpaceMap(Container, Config, Nothing);
		const int32 RotationCount = Config.Layout == EQMContainerLayout::Grid ? Item->GetRotationCount() : 1;
		for (int32 Rotation = 0; Rotation < RotationCount; ++Rotation)
		{
			const FQMFootprint Footprint = GetFootprintIn(Config, Sample, static_cast<uint8>(Rotation));
			for (int32 Index = Map.FindFree(Footprint); Index != INDEX_NONE && ContainerSpace < MaxQuantity; Index = Map.FindFree(Footprint, Index + 1))
			{
				if (CheckAccepted(Container, Sample, Index) == EQMResult::Success)
				{
					Map.Fill(Index, Footprint);
					ContainerSpace += MaxStack;
				}
				else if (Config.IsUnlimitedList())
				{
					break;
				}
			}
		}
		Space += GetQuantityWithinLimits(Container, Sample, 0.f, static_cast<int32>(FMath::Min<int64>(ContainerSpace, MaxQuantity)), Limit);
	}

	int32 Result = GetCarryAllowance(*Item, static_cast<int32>(FMath::Min<int64>(Space, MaxQuantity)));
	if (const float MaxCarried = GetMaxCarriedWeight(); MaxCarried > 0.f && !ActiveLayout.bAllowOverweight && Item->Weight > UE_SMALL_NUMBER)
	{
		// Every container was looked at on its own, but they all share the carry limit.
		const bool bAnyWeightless = GetAutoPlaceContainers(Sample).ContainsByPredicate([this](const FQMContainerId& Container) { return GetCarriedShare(Container) < 1.f; });
		if (!bAnyWeightless)
		{
			Result = FMath::Min(Result, FMath::Max(0, FMath::FloorToInt32((MaxCarried - GetCarriedWeight() + 0.001f) / Item->Weight)));
		}
	}
	return Result;
}

// ----------------------------------------------------------------------------------------------------------------- Adding

bool UQMInventoryComponent::NeedsBinding(const FQMItemInstance& Item, bool bEquipped) const
{
	return Item.Definition && Item.State.BoundTo.IsEmpty() && BelongsToPlayer()
		&& (Item.Definition->Binding == EQMBindRule::OnPickup || (bEquipped && Item.Definition->Binding == EQMBindRule::OnEquip));
}

void UQMInventoryComponent::BindIfNeeded(FQMInventoryEntry& Entry, bool bEquipped) const
{
	if (NeedsBinding(Entry.Item, bEquipped))
	{
		Entry.Item.State.BoundTo = GetPlayerIdentity();
	}
}

FQMOperationResult UQMInventoryComponent::AddInternal(FQMItemInstance Item, const FQMContainerId& Container, bool bKeepId)
{
	const int32 Requested = Item.Quantity;
	if (!Item.IsValid())
	{
		return FQMOperationResult(EQMResult::InvalidRequest);
	}
	if (!HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority, Requested);
	}
	const UQMItemRegistry* Registry = UQMItemRegistry::Get();
	if (Registry && !Registry->IsRegistered(Item.Definition))
	{
		return FQMOperationResult(EQMResult::IncompatibleAsset, Requested);
	}
	if (Container.IsValid() && !FindContainer(Container))
	{
		return FQMOperationResult(EQMResult::ContainerNotFound, Requested);
	}
	if (!Item.State.BoundTo.IsEmpty() && BelongsToPlayer() && Item.State.BoundTo != GetPlayerIdentity())
	{
		return FQMOperationResult(EQMResult::NotAccepted, Requested);
	}

	int32 Remaining = GetCarryAllowance(*Item.Definition, Requested);
	if (Remaining <= 0)
	{
		return FQMOperationResult(EQMResult::CarryLimit, Requested);
	}
	const int32 NotAllowed = Requested - Remaining;
	EQMResult Limit = NotAllowed > 0 ? EQMResult::CarryLimit : EQMResult::NoSpace;

	if (NeedsBinding(Item, false))
	{
		Item.State.BoundTo = GetPlayerIdentity();
	}
	Item.State.ShelfLife.Rebase(GetServerTime(), Item.State.ShelfLife.Rate);

	TArray<FQMContainerId> Containers;
	if (Container.IsValid())
	{
		const EQMResult Accepted = CheckAccepted(Container, Item);
		if (Accepted != EQMResult::Success)
		{
			return FQMOperationResult(Accepted, Requested);
		}
		Containers.Add(Container);
	}
	else
	{
		Containers = GetAutoPlaceContainers(Item);
		if (Containers.Num() == 0)
		{
			return FQMOperationResult(EQMResult::NotAccepted, Requested);
		}
	}

	BeginChanges();
	FGuid AffectedItem;

	// Existing stacks first.
	for (const FQMContainerId& Candidate : Containers)
	{
		const int32 MaxStack = GetMaxStackSize(Candidate, Item.Definition);
		if (Remaining <= 0 || MaxStack <= 1)
		{
			continue;
		}
		TArray<TPair<int32, FGuid>> Stacks;
		for (const FQMInventoryEntry& Entry : Items.Entries)
		{
			if (Entry.Slot.Container == Candidate && Entry.Item.Quantity < MaxStack && !Entry.Item.HasFlag(EQMItemFlags::Reserved) && Entry.Item.CanStackWith(Item))
			{
				Stacks.Emplace(Entry.Slot.Index, Entry.Item.Id);
			}
		}
		Stacks.Sort([](const TPair<int32, FGuid>& A, const TPair<int32, FGuid>& B) { return A.Key < B.Key; });
		for (const TPair<int32, FGuid>& Stack : Stacks)
		{
			int32 Units = FMath::Min(Remaining, MaxStack - FindEntry(Stack.Value)->Item.Quantity);
			Units = GetQuantityWithinLimits(Candidate, Item, 0.f, Units, Limit);
			if (Units <= 0)
			{
				break;
			}
			StackOnto(EditEntry(Stack.Value)->Item, Item, Units);
			AffectedItem = AffectedItem.IsValid() ? AffectedItem : Stack.Value;
			Remaining -= Units;
		}
	}

	// Then new ones.
	bool bIdAvailable = bKeepId && Item.Id.IsValid() && !FindEntry(Item.Id);
	for (const FQMContainerId& Candidate : Containers)
	{
		while (Remaining > 0)
		{
			FQMInventoryEntry NewEntry;
			if (!FindFreePlace(Candidate, Item, NewEntry.Slot, NewEntry.Rotation))
			{
				break;
			}
			const int32 Units = GetQuantityWithinLimits(Candidate, Item, 0.f, FMath::Min(Remaining, GetMaxStackSize(Candidate, Item.Definition)), Limit);
			if (Units <= 0)
			{
				break;
			}
			NewEntry.Item = Item;
			NewEntry.Item.Id = bIdAvailable ? Item.Id : FGuid::NewGuid();
			NewEntry.Item.Quantity = Units;
			NewEntry.Item.AcquisitionOrder = ++AcquisitionCounter;
			NewEntry.Item.SetFlag(EQMItemFlags::New, bContentsInitialized && BelongsToPlayer());
			bIdAvailable = false;
			AffectedItem = NewEntry.Item.Id;
			AddEntry(MoveTemp(NewEntry));
			Remaining -= Units;
		}
	}
	EndChanges();
	return FQMOperationResult::FromCounts(Requested, Requested - NotAllowed - Remaining, Limit, AffectedItem);
}

FQMOperationResult UQMInventoryComponent::AddItem(UQMItemDefinition* Item, int32 Quantity, const FQMContainerId& Container)
{
	if (!Item || Quantity <= 0)
	{
		return FQMOperationResult(EQMResult::InvalidRequest, Quantity);
	}
	FRandomStream Random(FMath::Rand());

	// Copies with individual data, such as random stats, must not all be the same.
	const int32 UnitsPerInstance = Item->GetMaxStackSize() > 1 ? Quantity : 1;
	int32 Processed = 0;
	EQMResult Failure = EQMResult::NoSpace;
	FGuid AffectedItem;

	BeginChanges();
	while (Processed < Quantity)
	{
		const FQMOperationResult Result = AddInternal(Item->CreateInstance(UnitsPerInstance, 0, Random), Container, true);
		Processed += Result.Processed;
		AffectedItem = Result.ItemId.IsValid() ? Result.ItemId : AffectedItem;
		if (Result.Code != EQMResult::Success)
		{
			Failure = Result.Code == EQMResult::Partial ? EQMResult::NoSpace : Result.Code;
			break;
		}
	}
	EndChanges();

	if (Processed > 0 && bContentsInitialized)
	{
		NotifyReceived(Item, Processed, EQMAcquireReason::Granted);
	}
	return FQMOperationResult::FromCounts(Quantity, Processed, Failure, AffectedItem);
}

FQMOperationResult UQMInventoryComponent::AddItemByAsset(UObject* Asset, int32 Quantity)
{
	UQMItemRegistry* Registry = UQMItemRegistry::Get();
	UQMItemDefinition* Item = Registry ? Registry->FindItemForAsset(Asset) : nullptr;
	return Item ? AddItem(Item, Quantity) : FQMOperationResult(EQMResult::IncompatibleAsset, Quantity);
}

FQMOperationResult UQMInventoryComponent::AddItemInstance(const FQMItemInstance& Item, const FQMContainerId& Container)
{
	const FQMOperationResult Result = AddInternal(Item, Container, true);
	if (Result.Succeeded() && bContentsInitialized)
	{
		NotifyReceived(Item.Definition, Result.Processed, EQMAcquireReason::Granted);
	}
	return Result;
}

FQMOperationResult UQMInventoryComponent::AddItemQuietly(const FQMItemInstance& Item, const FQMContainerId& Container)
{
	return AddInternal(Item, Container, true);
}

FQMOperationResult UQMInventoryComponent::GiveItem(const FQMItemInstance& Item, EQMAcquireReason Reason)
{
	const FQMOperationResult Added = AddInternal(Item, FQMContainerId(), true);
	int32 Received = Added.Processed;
	const bool bIsRefused = Added.Code == EQMResult::NotAuthority || Added.Code == EQMResult::InvalidRequest || Added.Code == EQMResult::IncompatibleAsset;
	if (!bIsRefused && Added.GetRemainder() > 0)
	{
		// The rest is put aside or placed at the player's feet.
		FQMInventoryEntry Rest;
		Rest.Item = Item;
		Rest.Item.Id = FGuid::NewGuid();
		Rest.Item.Quantity = Added.GetRemainder();
		Rest.Item.AcquisitionOrder = ++AcquisitionCounter;
		const int32 MaxStack = Item.Definition->GetMaxStackSize();
		BeginChanges();
		while (Rest.Item.Quantity > 0)
		{
			FQMInventoryEntry Part = Rest;
			Part.Item.Id = FGuid::NewGuid();
			Part.Item.Quantity = FMath::Min(Rest.Item.Quantity, MaxStack);
			Rest.Item.Quantity -= Part.Item.Quantity;
			const FGuid PartId = Part.Item.Id;
			const int32 PartQuantity = Part.Item.Quantity;
			AddEntry(MoveTemp(Part));

			AActor* Dropped = nullptr;
			const AActor* Avatar = GetAvatar();
			const bool bCanDrop = Avatar && Avatar->HasActorBegunPlay() && !Avatar->IsActorBeingDestroyed();
			if (OverflowPolicy == EQMOverflowPolicy::DropToWorld && bCanDrop && DropTree(PartId, PartQuantity, Dropped))
			{
				continue;
			}
			MoveToOverflow(PartId);
			Received += PartQuantity;
		}
		EndChanges();
	}
	if (Received > 0 && bContentsInitialized)
	{
		NotifyReceived(Item.Definition, Received, Reason);
	}
	return FQMOperationResult::FromCounts(Item.Quantity, bIsRefused ? 0 : Item.Quantity, Added.Code, Added.ItemId);
}

void UQMInventoryComponent::AddStartingContents()
{
	if (!HasInventoryAuthority())
	{
		return;
	}
	{
		// Nobody needs to be told about every single item an inventory starts with.
		const TGuardValue<bool> Initializing(bContentsInitialized, false);
		const FActingUserScope NoUser(nullptr);
		FRandomStream Random(FMath::Rand());

		BeginChanges();
		for (const FQMItemQuantity& Starting : StartingItems)
		{
			if (Starting.Item && Starting.Quantity > 0)
			{
				const int32 UnitsPerInstance = Starting.Item->GetMaxStackSize() > 1 ? Starting.Quantity : 1;
				for (int32 Added = 0; Added < Starting.Quantity; Added += UnitsPerInstance)
				{
					const FQMOperationResult Result = AddInternal(Starting.Item->CreateInstance(UnitsPerInstance, LootLevel, Random), FQMContainerId(), true);
					if (Result.Code != EQMResult::Success)
					{
						UE_LOG(LogQuartermaster, Warning, TEXT("Not all starting items fit into %s: %s (%s)."), *GetPathName(), *Starting.Item->GetName(), *UEnum::GetValueAsString(Result.Code));
						break;
					}
				}
			}
		}
		EndChanges();
	}

	bLootPending = StartingLoot != nullptr;
	if (BelongsToPlayer())
	{
		RollStartingLoot(this);
	}
	else if (!bRollLootWhenOpened || IsOpen())
	{
		RollStartingLoot(Users.Num() > 0 ? Users[0].Get() : nullptr);
	}
	ScheduleRefill();
}

void UQMInventoryComponent::RollStartingLoot(UQMInventoryComponent* Looter)
{
	if (!HasInventoryAuthority() || !bLootPending)
	{
		return;
	}
	bLootPending = false;
	if (StartingLoot)
	{
		const TGuardValue<bool> Initializing(bContentsInitialized, false);
		const FActingUserScope NoUser(nullptr);
		FRandomStream Random(FMath::Rand());
		TArray<FQMItemInstance> Loot;
		StartingLoot->RollInto(Random, LootLevel, 0.f, Looter, Loot);

		BeginChanges();
		for (const FQMItemInstance& Item : Loot)
		{
			AddInternal(Item, FQMContainerId(), true);
		}
		EndChanges();
	}
	// The table may have given nothing at all.
	ScheduleRefill();
}

// --------------------------------------------------------------------------------------------------------------- Removing

FQMOperationResult UQMInventoryComponent::RemoveItem(FGuid ItemId, int32 Quantity)
{
	if (!HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority, Quantity);
	}
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!Entry || Quantity < 0)
	{
		return FQMOperationResult(Entry ? EQMResult::InvalidRequest : EQMResult::ItemNotFound, Quantity);
	}

	const int32 Available = Entry->Item.Quantity;
	const int32 Requested = Quantity == 0 ? Available : Quantity;
	BeginChanges();
	if (Requested >= Available)
	{
		TArray<FGuid> Tree;
		CollectTree(ItemId, Tree);
		for (int32 Index = Tree.Num() - 1; Index >= 0; --Index)
		{
			RemoveEntry(Tree[Index]);
		}
	}
	else
	{
		EditEntry(ItemId)->Item.Quantity -= Requested;
	}
	EndChanges();
	return FQMOperationResult::FromCounts(Requested, FMath::Min(Requested, Available), EQMResult::NotEnoughItems, ItemId);
}

FQMOperationResult UQMInventoryComponent::ConsumeItem(UQMItemDefinition* Item, int32 Quantity)
{
	return Item ? ConsumeMatching(FQMItemQuery::ForItem(Item), Quantity) : FQMOperationResult(EQMResult::InvalidRequest, Quantity);
}

FQMOperationResult UQMInventoryComponent::ConsumeMatching(const FQMItemQuery& Query, int32 Quantity)
{
	if (!HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority, Quantity);
	}
	if (Quantity <= 0)
	{
		return FQMOperationResult(EQMResult::InvalidRequest, Quantity);
	}

	struct FCandidate
	{
		FGuid Id;
		int32 Quantity = 0;
		int32 Priority = 0;
	};
	TArray<FCandidate> Candidates;
	int64 Available = 0;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		// Nobody expects a filled bag to be used up together with its contents.
		if (Query.Matches(Entry.Item) && !Entry.Item.HasFlag(EQMItemFlags::Reserved) && !HasContents(Entry.Item.Id))
		{
			const int32 Priority = IsPubliclyVisible(Entry) ? 2 : (Entry.Item.HasFlag(EQMItemFlags::Locked | EQMItemFlags::Favorite) ? 1 : 0);
			Candidates.Add({ Entry.Item.Id, Entry.Item.Quantity, Priority });
			Available += Entry.Item.Quantity;
		}
	}
	if (Available < Quantity)
	{
		return FQMOperationResult(EQMResult::NotEnoughItems, Quantity);
	}

	// Equipped and protected items come last, and small stacks first, which frees slots.
	Candidates.Sort([](const FCandidate& A, const FCandidate& B)
	{
		return A.Priority != B.Priority ? A.Priority < B.Priority : (A.Quantity != B.Quantity ? A.Quantity < B.Quantity : A.Id < B.Id);
	});
	int32 Remaining = Quantity;
	BeginChanges();
	for (const FCandidate& Candidate : Candidates)
	{
		if (Remaining <= 0)
		{
			break;
		}
		Remaining -= RemoveItem(Candidate.Id, FMath::Min(Remaining, Candidate.Quantity)).Processed;
	}
	EndChanges();
	return FQMOperationResult(EQMResult::Success, Quantity, Quantity);
}

void UQMInventoryComponent::ClearInventory()
{
	if (HasInventoryAuthority())
	{
		bLootPending = false;
		BeginChanges();
		while (Items.Entries.Num() > 0)
		{
			RemoveEntry(FGuid(Items.Entries.Last().Item.Id));
		}
		EndChanges();
	}
}

// ----------------------------------------------------------------------------------------------------------------- Moving

void UQMInventoryComponent::CollectTree(const FGuid& ItemId, TArray<FGuid>& OutItems) const
{
	OutItems.Add(ItemId);
	for (int32 Index = 0; Index < OutItems.Num(); ++Index)
	{
		const FGuid Holder = OutItems[Index];
		const FQMInventoryEntry* Entry = FindEntry(Holder);
		if (!Entry || !Entry->Item.Definition || Entry->Item.Definition->GetMaxStackSize() > 1)
		{
			// Only items that do not stack can have contents.
			continue;
		}
		for (const FQMInventoryEntry& Candidate : Items.Entries)
		{
			if (Candidate.Slot.Container.OwnerItem == Holder)
			{
				OutItems.AddUnique(Candidate.Item.Id);
			}
		}
	}
}

UQMInventoryComponent::FItemTree UQMInventoryComponent::TakeTree(const FGuid& ItemId)
{
	TArray<FGuid> Ids;
	CollectTree(ItemId, Ids);
	FItemTree Tree;
	Tree.Reserve(Ids.Num());
	for (const FGuid& Id : Ids)
	{
		if (const FQMInventoryEntry* Entry = FindEntry(Id))
		{
			Tree.Add(*Entry);
		}
	}
	for (int32 Index = Ids.Num() - 1; Index >= 0; --Index)
	{
		RemoveEntry(Ids[Index]);
	}
	return Tree;
}

void UQMInventoryComponent::PutTree(FItemTree&& Tree, const FQMSlotRef& Slot, uint8 Rotation)
{
	if (Tree.Num() == 0)
	{
		return;
	}
	Tree[0].Slot = Slot;
	Tree[0].Rotation = Rotation;
	const bool bPlayer = BelongsToPlayer();
	for (int32 Index = 0; Index < Tree.Num(); ++Index)
	{
		if (FindEntry(Tree[Index].Item.Id))
		{
			// Two stacks with the same id can only come from copied save data. Keep both by giving one of them a new id.
			const FGuid OldId = Tree[Index].Item.Id;
			const FGuid NewId = FGuid::NewGuid();
			Tree[Index].Item.Id = NewId;
			for (FQMInventoryEntry& Entry : Tree)
			{
				if (Entry.Slot.Container.OwnerItem == OldId)
				{
					Entry.Slot.Container.OwnerItem = NewId;
				}
			}
		}
	}
	for (FQMInventoryEntry& Entry : Tree)
	{
		Entry.Item.SetFlag(EQMItemFlags::New, bPlayer);
		Entry.Item.SetFlag(EQMItemFlags::Reserved, false);
		Entry.Item.AcquisitionOrder = ++AcquisitionCounter;
		BindIfNeeded(Entry, false);
		AddEntry(MoveTemp(Entry));
	}
}

EQMResult UQMInventoryComponent::CanLeave(const FQMInventoryEntry& Entry, const UQMInventoryComponent& Target, const FQMContainerId& TargetContainer) const
{
	if (Entry.Item.HasFlag(EQMItemFlags::Reserved))
	{
		return EQMResult::ItemLocked;
	}
	const bool bLeavesInventory = &Target != this;
	if (bLeavesInventory)
	{
		TArray<FGuid> Tree;
		CollectTree(Entry.Item.Id, Tree);
		for (const FGuid& Id : Tree)
		{
			const FQMInventoryEntry* Part = FindEntry(Id);
			if (Part && Part->Item.HasFlag(EQMItemFlags::Reserved | EQMItemFlags::Locked))
			{
				return EQMResult::ItemLocked;
			}
		}
	}
	else if (Entry.Slot.Container == TargetContainer)
	{
		return EQMResult::Success;
	}

	const FQMContainerConfig* Config = FindContainer(Entry.Slot.Container);
	if (!Config)
	{
		return EQMResult::Success;
	}
	if (Entry.Slot.Container.Tag == QMTags::Container_Sockets)
	{
		const FQMInventoryEntry* Holder = FindEntry(Entry.Slot.Container.OwnerItem);
		const UQMFragment_Sockets* Sockets = Holder && Holder->Item.Definition ? Holder->Item.Definition->FindFragment<UQMFragment_Sockets>() : nullptr;
		if (Sockets && Sockets->bPermanent)
		{
			return EQMResult::ItemLocked;
		}
	}
	if (ActingUser && CheckContainerAccess(Entry.Slot.Container, ActingUser, EQMAccess::Withdraw) != EQMResult::Success)
	{
		return EQMResult::AccessDenied;
	}
	for (const TObjectPtr<UQMContainerRule>& Rule : Config->Rules)
	{
		if (Rule && !Rule->CanRemove(this, Entry.Item))
		{
			return EQMResult::NotAccepted;
		}
	}
	return EQMResult::Success;
}

EQMResult UQMInventoryComponent::CanReceive(const FQMInventoryEntry& Entry, const UQMInventoryComponent& Source) const
{
	if (&Source == this || !BelongsToPlayer())
	{
		return EQMResult::Success;
	}
	const FString Identity = GetPlayerIdentity();
	TArray<FGuid> Tree;
	Source.CollectTree(Entry.Item.Id, Tree);
	for (const FGuid& Id : Tree)
	{
		const FQMInventoryEntry* Part = Source.FindEntry(Id);
		if (Part && !Part->Item.State.BoundTo.IsEmpty() && Part->Item.State.BoundTo != Identity)
		{
			return EQMResult::NotAccepted;
		}
	}
	return EQMResult::Success;
}

int32 UQMInventoryComponent::MergeUnits(UQMInventoryComponent& Target, const FGuid& ItemId, const FGuid& TargetItemId, int32 Quantity, EQMResult& OutLimit)
{
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	const FQMInventoryEntry* Stack = Target.FindEntry(TargetItemId);
	if (!Entry || !Stack || Entry == Stack || Stack->Item.HasFlag(EQMItemFlags::Reserved) || !Stack->Item.CanStackWith(Entry->Item))
	{
		return 0;
	}
	const FQMContainerId From = Entry->Slot.Container;
	const FQMContainerId To = Stack->Slot.Container;
	const FQMItemInstance Source = Entry->Item;

	int32 Units = FMath::Min3(Quantity, Source.Quantity, Target.GetMaxStackSize(To, Source.Definition) - Stack->Item.Quantity);
	if (Units < Quantity)
	{
		OutLimit = EQMResult::NoSpace;
	}
	if (&Target != this)
	{
		const int32 Allowance = Target.GetCarryAllowance(*Source.Definition, FMath::Max(0, Units));
		if (Allowance < Units)
		{
			Units = Allowance;
			OutLimit = EQMResult::CarryLimit;
		}
	}
	Units = Target.GetQuantityWithinLimits(To, Source, 0.f, Units, OutLimit, &Target == this ? &From : nullptr);
	if (Units <= 0)
	{
		return 0;
	}

	StackOnto(Target.EditEntry(TargetItemId)->Item, Source, Units);
	if (Units == Source.Quantity)
	{
		RemoveEntry(ItemId);
	}
	else
	{
		EditEntry(ItemId)->Item.Quantity -= Units;
	}
	return Units;
}

int32 UQMInventoryComponent::PlaceUnits(UQMInventoryComponent& Target, const FGuid& ItemId, const FQMSlotRef& Slot, uint8 Rotation, int32 Quantity, EQMResult& OutLimit, FGuid* OutPlacedItem)
{
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!Entry)
	{
		return 0;
	}
	const bool bWithinInventory = &Target == this;
	const FQMContainerId From = Entry->Slot.Container;
	const int32 Available = Entry->Item.Quantity;

	int32 Units = FMath::Min3(Quantity, Available, Target.GetMaxStackSize(Slot.Container, Entry->Item.Definition));
	if (Units < Quantity)
	{
		OutLimit = EQMResult::NoSpace;
	}
	if (!bWithinInventory)
	{
		TArray<FGuid> Tree;
		CollectTree(ItemId, Tree);
		for (const FGuid& Id : Tree)
		{
			const FQMInventoryEntry* Part = FindEntry(Id);
			const int32 PartUnits = Id == ItemId ? Units : Part->Item.Quantity;
			const int32 Allowance = Target.GetCarryAllowance(*Part->Item.Definition, PartUnits);
			if (Allowance < PartUnits)
			{
				Units = Id == ItemId ? Allowance : 0;
				OutLimit = EQMResult::CarryLimit;
			}
		}
	}
	Units = Target.GetQuantityWithinLimits(Slot.Container, Entry->Item, GetContentsWeight(ItemId), Units, OutLimit, bWithinInventory ? &From : nullptr);
	if (Units <= 0)
	{
		return 0;
	}

	FGuid PlacedItem = ItemId;
	if (Units < Available)
	{
		FItemTree Part;
		Part.Add(*Entry);
		Part[0].Item.Quantity = Units;
		Part[0].Item.Id = FGuid::NewGuid();
		PlacedItem = Part[0].Item.Id;
		EditEntry(ItemId)->Item.Quantity -= Units;
		if (bWithinInventory)
		{
			Part[0].Slot = Slot;
			Part[0].Rotation = Rotation;
			AddEntry(MoveTemp(Part[0]));
		}
		else
		{
			Target.PutTree(MoveTemp(Part), Slot, Rotation);
		}
	}
	else if (bWithinInventory)
	{
		FQMInventoryEntry* Moved = EditEntry(ItemId);
		Moved->Slot = Slot;
		Moved->Rotation = Rotation;
	}
	else
	{
		Target.PutTree(TakeTree(ItemId), Slot, Rotation);
	}
	if (OutPlacedItem)
	{
		*OutPlacedItem = PlacedItem;
	}

	const FQMContainerConfig* Config = Target.FindContainer(Slot.Container);
	if (Config && Config->bIsEquipment)
	{
		if (Target.NeedsBinding(Target.FindEntry(PlacedItem)->Item, true))
		{
			Target.BindIfNeeded(*Target.EditEntry(PlacedItem), true);
		}
		if (!Target.ResolveSlotConflicts(PlacedItem))
		{
			// The caller undoes everything.
			OutLimit = EQMResult::NoSpace;
			return 0;
		}
	}
	return Units;
}

int32 UQMInventoryComponent::TransferUnits(UQMInventoryComponent& Target, const FGuid& ItemId, int32 Quantity, const TArray<FQMContainerId>& Containers, EQMResult& OutLimit, FGuid* OutPlacedItem)
{
	int32 Moved = 0;
	for (const FQMContainerId& Container : Containers)
	{
		const FQMInventoryEntry* Entry = FindEntry(ItemId);
		if (!Entry || Moved >= Quantity)
		{
			break;
		}
		const int32 MaxStack = Target.GetMaxStackSize(Container, Entry->Item.Definition);
		if (MaxStack <= 1 || Target.CheckAccepted(Container, Entry->Item) != EQMResult::Success)
		{
			continue;
		}
		TArray<TPair<int32, FGuid>> Stacks;
		for (const FQMInventoryEntry& Candidate : Target.Items.Entries)
		{
			if (Candidate.Slot.Container == Container && Candidate.Item.Id != ItemId && Candidate.Item.Quantity < MaxStack && Candidate.Item.CanStackWith(Entry->Item))
			{
				Stacks.Emplace(Candidate.Slot.Index, Candidate.Item.Id);
			}
		}
		Stacks.Sort([](const TPair<int32, FGuid>& A, const TPair<int32, FGuid>& B) { return A.Key < B.Key; });
		for (const TPair<int32, FGuid>& Stack : Stacks)
		{
			const int32 Units = Moved < Quantity ? MergeUnits(Target, ItemId, Stack.Value, Quantity - Moved, OutLimit) : 0;
			if (Units > 0)
			{
				Moved += Units;
				if (OutPlacedItem)
				{
					*OutPlacedItem = Stack.Value;
				}
			}
		}
	}

	for (const FQMContainerId& Container : Containers)
	{
		while (Moved < Quantity)
		{
			const FQMInventoryEntry* Entry = FindEntry(ItemId);
			FQMSlotRef Slot;
			uint8 Rotation = 0;
			if (!Entry || !Target.FindFreePlace(Container, Entry->Item, Slot, Rotation))
			{
				break;
			}
			const int32 Units = PlaceUnits(Target, ItemId, Slot, Rotation, Quantity - Moved, OutLimit, OutPlacedItem);
			if (Units <= 0)
			{
				break;
			}
			Moved += Units;
		}
	}
	return Moved;
}

bool UQMInventoryComponent::ResolveSlotConflicts(const FGuid& ItemId)
{
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	const FQMSlotDefinition* Slot = Entry ? FindSlotDefinition(Entry->Slot) : nullptr;
	const UQMFragment_Equippable* Equippable = Entry ? Entry->Item.Definition->FindFragment<UQMFragment_Equippable>() : nullptr;
	if (!Slot || !Equippable)
	{
		return true;
	}

	TArray<FGuid> Conflicts;
	for (const FQMInventoryEntry& Other : Items.Entries)
	{
		if (Other.Slot.Container == Entry->Slot.Container && Other.Item.Id != ItemId && Other.Item.Definition)
		{
			const FQMSlotDefinition* OtherSlot = FindSlotDefinition(Other.Slot);
			const UQMFragment_Equippable* OtherEquippable = Other.Item.Definition->FindFragment<UQMFragment_Equippable>();
			if ((OtherSlot && OtherSlot->SlotTag.MatchesAny(Equippable->BlockedSlots)) || (OtherEquippable && Slot->SlotTag.MatchesAny(OtherEquippable->BlockedSlots)))
			{
				Conflicts.Add(Other.Item.Id);
			}
		}
	}
	for (const FGuid& Conflict : Conflicts)
	{
		const FQMItemInstance Item = FindEntry(Conflict)->Item;
		EQMResult Limit = EQMResult::NoSpace;
		if (TransferUnits(*this, Conflict, Item.Quantity, GetAutoPlaceContainers(Item), Limit) < Item.Quantity)
		{
			return false;
		}
	}
	return true;
}

FQMOperationResult UQMInventoryComponent::MoveOnto(UQMInventoryComponent& Target, const FGuid& ItemId, const FQMSlotRef& Slot, uint8 Rotation, int32 Quantity)
{
	const FQMInventoryEntry Entry = *FindEntry(ItemId);
	const FQMContainerConfig* Config = Target.FindContainer(Slot.Container);
	if (!Config)
	{
		return FQMOperationResult(EQMResult::ContainerNotFound, Quantity);
	}
	const bool bWithinInventory = &Target == this;
	const bool bWholeStack = Quantity >= Entry.Item.Quantity;
	const FQMFootprint Footprint = GetFootprintIn(*Config, Entry.Item, Rotation);
	FQMSlotRef Destination = Slot;
	if (Config->IsUnlimitedList())
	{
		// Behind the last entry, all positions of a list mean the same.
		Destination.Index = FMath::Min(Destination.Index, Target.GetSlotCount(Slot.Container));
	}
	if (!Target.IsPositionValid(Destination, *Config, Footprint))
	{
		return FQMOperationResult(EQMResult::InvalidSlot, Quantity);
	}

	TArray<FGuid> IgnoredItems;
	if (bWithinInventory && bWholeStack)
	{
		if (Entry.Slot == Destination && Entry.Rotation == Rotation)
		{
			return FQMOperationResult(EQMResult::NothingToDo, Quantity);
		}
		IgnoredItems.Add(ItemId);
	}
	EQMResult Limit = EQMResult::NoSpace;
	FGuid PlacedItem;

	const TArray<FGuid> Blockers = Target.FindBlockers(Destination, Footprint, IgnoredItems);
	if (Blockers.Num() == 0)
	{
		const EQMResult Accepted = Target.CheckAccepted(Destination.Container, Entry.Item, Destination.Index);
		if (Accepted != EQMResult::Success)
		{
			return FQMOperationResult(Accepted, Quantity);
		}
		const int32 Units = PlaceUnits(Target, ItemId, Destination, Rotation, Quantity, Limit, &PlacedItem);
		return FQMOperationResult::FromCounts(Quantity, Units, Limit, PlacedItem);
	}

	// Something is there. The item right at the target position decides what happens.
	const FQMInventoryEntry* Hovered = Target.FindEntryAt(Destination);
	const FGuid HoveredItem = Hovered && Blockers.Contains(Hovered->Item.Id) ? Hovered->Item.Id : Blockers[0];
	if (HoveredItem == ItemId)
	{
		return FQMOperationResult(EQMResult::SlotOccupied, Quantity);
	}
	const FQMItemInstance HoveredCopy = Target.FindEntry(HoveredItem)->Item;
	if (HoveredCopy.CanStackWith(Entry.Item) && Target.CheckAccepted(Destination.Container, Entry.Item) == EQMResult::Success)
	{
		const int32 Units = MergeUnits(Target, ItemId, HoveredItem, Quantity, Limit);
		if (Units > 0 || Limit != EQMResult::NoSpace)
		{
			return FQMOperationResult::FromCounts(Quantity, Units, Limit, HoveredItem);
		}
	}
	const TArray<FQMContainerId> Insides = Target.GetContainersOfItem(HoveredItem);
	if (Insides.Num() > 0 && !Insides.Contains(Entry.Slot.Container))
	{
		// Put it into the bag, or mount it on the item.
		const int32 Units = TransferUnits(Target, ItemId, Quantity, Insides, Limit, &PlacedItem);
		if (Units > 0)
		{
			return FQMOperationResult::FromCounts(Quantity, Units, Limit, PlacedItem);
		}
	}
	if (!bWholeStack)
	{
		return FQMOperationResult(EQMResult::SlotOccupied, Quantity);
	}
	return SwapWithBlockers(Target, ItemId, Destination, Rotation, Blockers);
}

FQMOperationResult UQMInventoryComponent::SwapWithBlockers(UQMInventoryComponent& Target, const FGuid& ItemId, const FQMSlotRef& Slot, uint8 Rotation, const TArray<FGuid>& Blockers)
{
	const FQMInventoryEntry Entry = *FindEntry(ItemId);
	const int32 Quantity = Entry.Item.Quantity;

	TArray<FQMInventoryEntry> Displaced;
	for (const FGuid& Blocker : Blockers)
	{
		const FQMInventoryEntry& Other = *Target.FindEntry(Blocker);
		EQMResult Allowed = Target.CanLeave(Other, *this, Entry.Slot.Container);
		if (Allowed == EQMResult::Success)
		{
			Allowed = CanReceive(Other, Target);
		}
		if (Allowed != EQMResult::Success)
		{
			return FQMOperationResult(Allowed, Quantity);
		}
		Displaced.Add(Other);
	}

	// Take everything off the board first, so that the items do not get in each other's way.
	EditEntry(ItemId)->Slot = FQMSlotRef();
	for (const FQMInventoryEntry& Other : Displaced)
	{
		Target.EditEntry(Other.Item.Id)->Slot = FQMSlotRef();
	}

	EQMResult Limit = Target.CanPlace(Entry.Item, Slot, Rotation);
	if (Limit != EQMResult::Success || PlaceUnits(Target, ItemId, Slot, Rotation, Quantity, Limit) < Quantity)
	{
		return FQMOperationResult(Limit == EQMResult::Success ? EQMResult::SlotOccupied : Limit, Quantity);
	}

	for (const FQMInventoryEntry& Other : Displaced)
	{
		FQMSlotRef Place = Entry.Slot;
		uint8 PlaceRotation = Other.Rotation;
		bool bFound = false;
		if (Displaced.Num() == 1)
		{
			// Preferably exactly where the other item came from.
			for (int32 Turn = 0; Turn < 4 && !bFound; ++Turn)
			{
				PlaceRotation = static_cast<uint8>((Other.Rotation + Turn) % 4);
				bFound = (Turn == 0 || Other.Item.Definition->GetRotationCount() > 1) && CanPlace(Other.Item, Entry.Slot, PlaceRotation) == EQMResult::Success;
			}
		}
		bFound = bFound || FindFreePlace(Entry.Slot.Container, Other.Item, Place, PlaceRotation);
		if (!bFound)
		{
			for (const FQMContainerId& Container : GetAutoPlaceContainers(Other.Item))
			{
				bFound = bFound || FindFreePlace(Container, Other.Item, Place, PlaceRotation);
			}
		}
		Limit = EQMResult::SlotOccupied;
		if (!bFound || Target.PlaceUnits(*this, Other.Item.Id, Place, PlaceRotation, Other.Item.Quantity, Limit) < Other.Item.Quantity)
		{
			return FQMOperationResult(Limit, Quantity);
		}
	}
	FQMOperationResult Result(EQMResult::Success, Quantity, Quantity);
	Result.ItemId = ItemId;
	return Result;
}

FQMOperationResult UQMInventoryComponent::MoveItem(FGuid ItemId, UQMInventoryComponent* TargetInventory, const FQMSlotRef& TargetSlot, int32 Quantity, int32 Rotation)
{
	UQMInventoryComponent& Target = TargetInventory ? *TargetInventory : *this;
	if (!HasInventoryAuthority() || !Target.HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority, Quantity);
	}
	FQMInventoryTransaction Transaction({ this, &Target });
	const FQMOperationResult Result = MoveUnchecked(Target, ItemId, TargetSlot, Quantity, Rotation);
	if (Result.Succeeded())
	{
		Transaction.Commit();
	}
	return Result;
}

FQMOperationResult UQMInventoryComponent::MoveUnchecked(UQMInventoryComponent& Target, const FGuid& ItemId, const FQMSlotRef& Slot, int32 Quantity, int32 Rotation)
{
	if (Slot.Index < 0)
	{
		// Anywhere in the container.
		return TransferUnchecked(Target, ItemId, Quantity, Slot.Container);
	}
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!Entry || Quantity < 0)
	{
		return FQMOperationResult(Entry ? EQMResult::InvalidRequest : EQMResult::ItemNotFound, Quantity);
	}
	const int32 Units = Quantity == 0 ? Entry->Item.Quantity : FMath::Min(Quantity, Entry->Item.Quantity);
	EQMResult Allowed = CanLeave(*Entry, Target, Slot.Container);
	if (Allowed == EQMResult::Success)
	{
		Allowed = Target.CanReceive(*Entry, *this);
	}
	if (Allowed != EQMResult::Success)
	{
		return FQMOperationResult(Allowed, Units);
	}

	const FQMContainerConfig* Config = Target.FindContainer(Slot.Container);
	uint8 NewRotation = 0;
	if (Config && Config->Layout == EQMContainerLayout::Grid && Entry->Item.Definition->GetRotationCount() > 1)
	{
		NewRotation = Rotation < 0 ? Entry->Rotation : static_cast<uint8>(Rotation % 4);
	}
	const UQMItemDefinition& Definition = *Entry->Item.Definition;
	FQMOperationResult Result = MoveOnto(Target, ItemId, Slot, NewRotation, Units);
	Target.ExplainRequirements(Result, Definition);
	return Result;
}

FQMOperationResult UQMInventoryComponent::TransferItem(FGuid ItemId, UQMInventoryComponent* TargetInventory, int32 Quantity, const FQMContainerId& Container)
{
	UQMInventoryComponent& Target = TargetInventory ? *TargetInventory : *this;
	if (!HasInventoryAuthority() || !Target.HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority, Quantity);
	}
	FQMInventoryTransaction Transaction({ this, &Target });
	const FQMOperationResult Result = TransferUnchecked(Target, ItemId, Quantity, Container);
	if (Result.Succeeded())
	{
		Transaction.Commit();
	}
	return Result;
}

FQMOperationResult UQMInventoryComponent::TransferUnchecked(UQMInventoryComponent& Target, const FGuid& ItemId, int32 Quantity, const FQMContainerId& Container)
{
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!Entry || Quantity < 0)
	{
		return FQMOperationResult(Entry ? EQMResult::InvalidRequest : EQMResult::ItemNotFound, Quantity);
	}
	const int32 Units = Quantity == 0 ? Entry->Item.Quantity : FMath::Min(Quantity, Entry->Item.Quantity);

	TArray<FQMContainerId> Containers;
	if (Container.IsValid())
	{
		const EQMResult Accepted = Target.CheckAccepted(Container, Entry->Item);
		if (Accepted != EQMResult::Success)
		{
			return FQMOperationResult(Accepted, Units);
		}
		Containers.Add(Container);
	}
	else
	{
		Containers = Target.GetAutoPlaceContainers(Entry->Item);
	}
	if (&Target == this)
	{
		Containers.Remove(Entry->Slot.Container);
	}
	if (Containers.Num() == 0)
	{
		return FQMOperationResult(EQMResult::NotAccepted, Units);
	}
	EQMResult Limit = CanLeave(*Entry, Target, Containers[0]);
	if (Limit == EQMResult::Success)
	{
		Limit = Target.CanReceive(*Entry, *this);
	}
	if (Limit != EQMResult::Success)
	{
		return FQMOperationResult(Limit, Units);
	}

	Limit = EQMResult::NoSpace;
	FGuid PlacedItem;
	const int32 Moved = TransferUnits(Target, ItemId, Units, Containers, Limit, &PlacedItem);
	return FQMOperationResult::FromCounts(Units, Moved, Limit, PlacedItem);
}

TArray<FGuid> UQMInventoryComponent::GetBulkItems() const
{
	const bool bPlayer = BelongsToPlayer();

	// Everything a dead character carries is up for grabs.
	const bool bCorpse = GetOwner() && GetOwner()->IsA<APawn>() && !bOwnerControlled;

	TArray<const FQMInventoryEntry*> Entries;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		const FQMContainerConfig* Config = Entry.Slot.Container.IsNested() ? nullptr : FindContainer(Entry.Slot.Container);
		if (Config && (bCorpse || !Config->bExcludeFromBulkActions) && !Entry.Item.HasFlag(EQMItemFlags::Reserved | EQMItemFlags::Locked) && !(bPlayer && Entry.Item.HasFlag(EQMItemFlags::Favorite)))
		{
			Entries.Add(&Entry);
		}
	}
	Entries.StableSort([](const FQMInventoryEntry& A, const FQMInventoryEntry& B) { return A.Slot.Index < B.Slot.Index; });

	TArray<FGuid> Result;
	for (const FQMInventoryEntry* Entry : Entries)
	{
		Result.Add(Entry->Item.Id);
	}
	return Result;
}

FQMOperationResult UQMInventoryComponent::TransferAll(UQMInventoryComponent* TargetInventory)
{
	if (!TargetInventory || TargetInventory == this)
	{
		return FQMOperationResult(EQMResult::InvalidRequest);
	}
	RollStartingLoot(TargetInventory);
	int32 Requested = 0;
	int32 Moved = 0;
	EQMResult Failure = EQMResult::NothingToDo;
	FQMInventoryTransaction Transaction({ this, TargetInventory });
	for (const FGuid& ItemId : GetBulkItems())
	{
		const FQMOperationResult Result = TransferItem(ItemId, TargetInventory);
		Requested += Result.Requested;
		Moved += Result.Processed;
		Failure = Result.Code == EQMResult::Success ? Failure : (Result.Code == EQMResult::Partial ? EQMResult::NoSpace : Result.Code);
	}
	Transaction.Commit();
	return FQMOperationResult::FromCounts(Requested, Moved, Failure);
}

FQMOperationResult UQMInventoryComponent::StoreMatchingItems(UQMInventoryComponent* TargetInventory)
{
	if (!TargetInventory || TargetInventory == this)
	{
		return FQMOperationResult(EQMResult::InvalidRequest);
	}
	TSet<const UQMItemDefinition*> Stored;
	for (const FQMInventoryEntry& Entry : TargetInventory->GetEntries())
	{
		Stored.Add(Entry.Item.Definition);
	}

	int32 Requested = 0;
	int32 Moved = 0;
	EQMResult Failure = EQMResult::NothingToDo;
	FQMInventoryTransaction Transaction({ this, TargetInventory });
	for (const FGuid& ItemId : GetBulkItems())
	{
		if (Stored.Contains(FindEntry(ItemId)->Item.Definition))
		{
			const FQMOperationResult Result = TransferItem(ItemId, TargetInventory);
			Requested += Result.Requested;
			Moved += Result.Processed;
			Failure = Result.Code == EQMResult::Success ? Failure : (Result.Code == EQMResult::Partial ? EQMResult::NoSpace : Result.Code);
		}
	}
	Transaction.Commit();
	return FQMOperationResult::FromCounts(Requested, Moved, Failure);
}

FQMOperationResult UQMInventoryComponent::SwapItems(FGuid ItemId, UQMInventoryComponent* OtherInventory, FGuid OtherItemId)
{
	UQMInventoryComponent& Target = OtherInventory ? *OtherInventory : *this;
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	const FQMInventoryEntry* Other = Target.FindEntry(OtherItemId);
	if (!HasInventoryAuthority() || !Target.HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority);
	}
	if (!Entry || !Other || Entry == Other)
	{
		return FQMOperationResult(Entry == Other && Entry ? EQMResult::NothingToDo : EQMResult::ItemNotFound);
	}
	EQMResult Allowed = CanLeave(*Entry, Target, Other->Slot.Container);
	if (Allowed == EQMResult::Success)
	{
		Allowed = Target.CanReceive(*Entry, *this);
	}
	if (Allowed != EQMResult::Success)
	{
		return FQMOperationResult(Allowed, Entry->Item.Quantity);
	}

	const FQMSlotRef Slot = Other->Slot;
	const FQMContainerConfig* Config = Target.FindContainer(Slot.Container);
	const uint8 Rotation = Config && Config->Layout == EQMContainerLayout::Grid ? Entry->Rotation : 0;
	TArray<FGuid> IgnoredItems;
	IgnoredItems.Add(ItemId);
	TArray<FGuid> Blockers = Config ? Target.FindBlockers(Slot, GetFootprintIn(*Config, Entry->Item, Rotation), IgnoredItems) : TArray<FGuid>();
	Blockers.AddUnique(OtherItemId);

	FQMInventoryTransaction Transaction({ this, &Target });
	const FQMOperationResult Result = SwapWithBlockers(Target, ItemId, Slot, Rotation, Blockers);
	if (Result.Succeeded())
	{
		Transaction.Commit();
	}
	return Result;
}

FQMOperationResult UQMInventoryComponent::ExchangeItems(UQMInventoryComponent* First, const TArray<FQMItemSelection>& FromFirst, UQMInventoryComponent* Second, const TArray<FQMItemSelection>& FromSecond)
{
	if (!First || !Second || First == Second)
	{
		return FQMOperationResult(EQMResult::InvalidRequest);
	}
	if (!First->HasInventoryAuthority() || !Second->HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority);
	}
	FQMInventoryTransaction Transaction({ First, Second });

	// Lift everything off the shelves first. Otherwise two full inventories could never exchange anything.
	const auto Lift = [](UQMInventoryComponent& From, UQMInventoryComponent& To, const TArray<FQMItemSelection>& Selection, TArray<FGuid>& OutLifted)
	{
		for (const FQMItemSelection& Selected : Selection)
		{
			const FQMInventoryEntry* Entry = From.FindEntry(Selected.ItemId);
			if (!Entry || Selected.Quantity < 0 || Selected.Quantity > Entry->Item.Quantity || !Entry->Slot.IsValid())
			{
				return Entry ? EQMResult::NotEnoughItems : EQMResult::ItemNotFound;
			}
			EQMResult Allowed = From.CanLeave(*Entry, To, FQMContainerId());
			Allowed = Allowed == EQMResult::Success ? To.CanReceive(*Entry, From) : Allowed;
			if (Allowed != EQMResult::Success)
			{
				return Allowed;
			}
			if (Selected.Quantity == 0 || Selected.Quantity == Entry->Item.Quantity)
			{
				From.EditEntry(Selected.ItemId)->Slot = FQMSlotRef();
				OutLifted.Add(Selected.ItemId);
			}
			else
			{
				FQMInventoryEntry Part = *Entry;
				Part.Item.Id = FGuid::NewGuid();
				Part.Item.Quantity = Selected.Quantity;
				Part.Slot = FQMSlotRef();
				OutLifted.Add(Part.Item.Id);
				From.EditEntry(Selected.ItemId)->Item.Quantity -= Selected.Quantity;
				From.AddEntry(MoveTemp(Part));
			}
		}
		return EQMResult::Success;
	};
	const auto Deliver = [](UQMInventoryComponent& From, UQMInventoryComponent& To, const TArray<FGuid>& Lifted, TArray<FQMItemInstance>& OutDelivered)
	{
		for (const FGuid& ItemId : Lifted)
		{
			const FQMItemInstance Item = From.FindEntry(ItemId)->Item;
			EQMResult Limit = EQMResult::NoSpace;
			if (From.TransferUnits(To, ItemId, Item.Quantity, To.GetAutoPlaceContainers(Item), Limit) < Item.Quantity)
			{
				return Limit;
			}
			OutDelivered.Add(Item);
		}
		return EQMResult::Success;
	};

	TArray<FGuid> LiftedFromFirst;
	TArray<FGuid> LiftedFromSecond;
	TArray<FQMItemInstance> ForFirst;
	TArray<FQMItemInstance> ForSecond;
	EQMResult Result = Lift(*First, *Second, FromFirst, LiftedFromFirst);
	Result = Result == EQMResult::Success ? Lift(*Second, *First, FromSecond, LiftedFromSecond) : Result;
	Result = Result == EQMResult::Success ? Deliver(*First, *Second, LiftedFromFirst, ForSecond) : Result;
	Result = Result == EQMResult::Success ? Deliver(*Second, *First, LiftedFromSecond, ForFirst) : Result;
	if (Result != EQMResult::Success)
	{
		return FQMOperationResult(Result);
	}
	Transaction.Commit();
	for (const FQMItemInstance& Item : ForFirst)
	{
		First->NotifyReceived(Item.Definition, Item.Quantity, EQMAcquireReason::Traded);
	}
	for (const FQMItemInstance& Item : ForSecond)
	{
		Second->NotifyReceived(Item.Definition, Item.Quantity, EQMAcquireReason::Traded);
	}
	return FQMOperationResult(EQMResult::Success, ForFirst.Num() + ForSecond.Num(), ForFirst.Num() + ForSecond.Num());
}

EQMResult UQMInventoryComponent::PreviewMove(UQMInventoryComponent* SourceInventory, FGuid ItemId, const FQMSlotRef& Slot, int32 Quantity, int32 Rotation, const UQMInventoryComponent* User) const
{
	// Do it with a copy and see what happens. This way the preview can never promise anything else than what the move does.
	UQMInventoryComponent& Target = *const_cast<UQMInventoryComponent*>(this);
	UQMInventoryComponent& Source = SourceInventory ? *SourceInventory : Target;
	const FActingUserScope UserScope(User ? User : ActingUser);
	const FRehearsal TargetRehearsal(Target);
	TOptional<FRehearsal> SourceRehearsal;
	if (&Source != &Target)
	{
		SourceRehearsal.Emplace(Source);
	}
	return Source.MoveUnchecked(Target, ItemId, Slot, Quantity, Rotation).Code;
}

FQMOperationResult UQMInventoryComponent::SplitStack(FGuid ItemId, int32 Quantity)
{
	if (!HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority, Quantity);
	}
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!Entry || Quantity <= 0 || Quantity >= Entry->Item.Quantity)
	{
		return FQMOperationResult(Entry ? EQMResult::InvalidRequest : EQMResult::ItemNotFound, Quantity);
	}
	if (Entry->Item.HasFlag(EQMItemFlags::Reserved))
	{
		return FQMOperationResult(EQMResult::ItemLocked, Quantity);
	}

	TArray<FQMContainerId> Containers = GetAutoPlaceContainers(Entry->Item);
	Containers.Remove(Entry->Slot.Container);
	Containers.Insert(Entry->Slot.Container, 0);
	for (const FQMContainerId& Container : Containers)
	{
		FQMSlotRef Slot;
		uint8 Rotation = 0;
		if (FindFreePlace(Container, Entry->Item, Slot, Rotation))
		{
			EQMResult Limit = EQMResult::NoSpace;
			FGuid NewStack;
			FQMInventoryTransaction Transaction({ this });
			if (PlaceUnits(*this, ItemId, Slot, Rotation, Quantity, Limit, &NewStack) == Quantity)
			{
				Transaction.Commit();
				FQMOperationResult Result(EQMResult::Success, Quantity, Quantity);
				Result.ItemId = NewStack;
				return Result;
			}
		}
	}
	return FQMOperationResult(EQMResult::NoSpace, Quantity);
}

// ---------------------------------------------------------------------------------------------------------------- Sorting

int32 UQMInventoryComponent::MergeStacksIn(const FQMContainerId& Container)
{
	int32 Units = 0;
	TMap<UQMItemDefinition*, TArray<TPair<int32, FGuid>>> StacksByItem;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (Entry.Slot.Container == Container && Entry.Item.Definition && Entry.Item.Definition->GetMaxStackSize() > 1 && !Entry.Item.HasFlag(EQMItemFlags::Reserved | EQMItemFlags::Locked))
		{
			StacksByItem.FindOrAdd(Entry.Item.Definition).Emplace(Entry.Slot.Index, Entry.Item.Id);
		}
	}
	for (TPair<UQMItemDefinition*, TArray<TPair<int32, FGuid>>>& Item : StacksByItem)
	{
		TArray<TPair<int32, FGuid>>& Stacks = Item.Value;
		Stacks.Sort([](const TPair<int32, FGuid>& A, const TPair<int32, FGuid>& B) { return A.Key < B.Key; });
		const int32 MaxStack = GetMaxStackSize(Container, Item.Key);
		for (int32 Into = 0; Into < Stacks.Num(); ++Into)
		{
			for (int32 From = Stacks.Num() - 1; From > Into; --From)
			{
				const FQMInventoryEntry* Target = FindEntry(Stacks[Into].Value);
				if (!Target || Target->Item.Quantity >= MaxStack)
				{
					break;
				}
				EQMResult Limit = EQMResult::NoSpace;
				Units += MergeUnits(*this, Stacks[From].Value, Stacks[Into].Value, MAX_int32, Limit);
			}
		}
	}
	return Units;
}

FQMOperationResult UQMInventoryComponent::ConsolidateStacks(const FQMContainerId& Container)
{
	if (!HasInventoryAuthority() || !FindContainer(Container))
	{
		return FQMOperationResult(HasInventoryAuthority() ? EQMResult::ContainerNotFound : EQMResult::NotAuthority);
	}
	const int32 StacksBefore = Items.Entries.Num();
	BeginChanges();
	const int32 Units = MergeStacksIn(Container);
	const int32 Freed = StacksBefore - Items.Entries.Num();
	EndChanges();
	return FQMOperationResult(Units > 0 ? EQMResult::Success : EQMResult::NothingToDo, Freed, Freed);
}

int32 UQMInventoryComponent::ArrangeEntries(const FQMContainerId& Container, const TArray<FGuid>& Order)
{
	const FQMContainerConfig& Config = *FindContainer(Container);
	const bool bGrid = Config.Layout == EQMContainerLayout::Grid;

	struct FPlacement
	{
		FGuid Id;
		int32 Index = INDEX_NONE;
		uint8 Rotation = 0;
	};
	const auto TryArrange = [this, &Container, &Config, bGrid](const TArray<FGuid>& Sequence, TArray<FPlacement>& OutPlacements)
	{
		OutPlacements.Reset();
		FQMSpaceMap Map = MakeSpaceMap(Container, Config, Sequence);
		for (const FGuid& Id : Sequence)
		{
			const FQMItemInstance& Item = FindEntry(Id)->Item;
			FPlacement Best;
			Best.Id = Id;
			const int32 RotationCount = bGrid ? Item.Definition->GetRotationCount() : 1;
			for (int32 Rotation = 0; Rotation < RotationCount; ++Rotation)
			{
				const FQMFootprint Footprint = GetFootprintIn(Config, Item, static_cast<uint8>(Rotation));
				int32 Index = Map.FindFree(Footprint);
				while (Index != INDEX_NONE && Config.NamedSlots.IsValidIndex(Index) && CheckAccepted(Container, Item, Index) != EQMResult::Success)
				{
					Index = Map.FindFree(Footprint, Index + 1);
				}
				if (Index != INDEX_NONE && (Best.Index == INDEX_NONE || Index < Best.Index))
				{
					Best.Index = Index;
					Best.Rotation = static_cast<uint8>(Rotation);
				}
			}
			if (Best.Index == INDEX_NONE)
			{
				return false;
			}
			Map.Fill(Best.Index, GetFootprintIn(Config, Item, Best.Rotation));
			OutPlacements.Add(Best);
		}
		return true;
	};

	TArray<FPlacement> Placements;
	if (!TryArrange(Order, Placements))
	{
		// Large items first leaves the smallest gaps.
		TArray<FGuid> BySize = Order;
		BySize.StableSort([this](const FGuid& A, const FGuid& B)
		{
			return FindEntry(A)->Item.Definition->GetFootprint().GetCellCount() > FindEntry(B)->Item.Definition->GetFootprint().GetCellCount();
		});
		if (!bGrid || !TryArrange(BySize, Placements))
		{
			return 0;
		}
	}
	int32 Moves = 0;
	for (const FPlacement& Placement : Placements)
	{
		const FQMInventoryEntry* Entry = FindEntry(Placement.Id);
		if (Entry->Slot.Index != Placement.Index || Entry->Rotation != Placement.Rotation)
		{
			FQMInventoryEntry* Moved = EditEntry(Placement.Id);
			Moved->Slot.Index = Placement.Index;
			Moved->Rotation = Placement.Rotation;
			++Moves;
		}
	}
	return Moves;
}

FQMOperationResult UQMInventoryComponent::SortContainer(const FQMContainerId& Container, EQMSortMode Mode, bool bReverse)
{
	if (!HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority);
	}
	const FQMContainerConfig* Config = FindContainer(Container);
	if (!Config || Config->bIsEquipment)
	{
		return FQMOperationResult(Config ? EQMResult::NotAccepted : EQMResult::ContainerNotFound);
	}

	BeginChanges();
	const int32 MergedUnits = MergeStacksIn(Container);

	struct FSortKey
	{
		FGuid Id;
		FString Name;
		FString Category;
		double Number = 0.0;
		int32 Rarity = 0;
		int32 Quantity = 0;
	};
	TArray<FSortKey> Keys;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (Entry.Slot.Container != Container || !Entry.Item.Definition || Entry.Item.HasFlag(EQMItemFlags::Reserved | EQMItemFlags::Locked))
		{
			continue;
		}
		FSortKey& Key = Keys.AddDefaulted_GetRef();
		Key.Id = Entry.Item.Id;
		Key.Name = Entry.Item.Definition->DisplayName.ToString();
		Key.Category = Entry.Item.Definition->Category.ToString();
		Key.Rarity = UQMSettings::Get().GetRarityOrder(Entry.Item.Definition->Rarity);
		Key.Quantity = Entry.Item.Quantity;
		switch (Mode)
		{
		case EQMSortMode::Rarity: Key.Number = Key.Rarity; break;
		case EQMSortMode::Value: Key.Number = static_cast<double>(Entry.Item.GetUnitValue()) * Entry.Item.Quantity; break;
		case EQMSortMode::Weight: Key.Number = GetTotalItemWeight(Entry.Item.Id); break;
		case EQMSortMode::Quantity: Key.Number = Entry.Item.Quantity; break;
		case EQMSortMode::Newest: Key.Number = Entry.Item.AcquisitionOrder; break;
		case EQMSortMode::Durability: Key.Number = Entry.Item.GetDurabilityFraction(); break;
		default: break;
		}
	}
	Keys.Sort([Mode, bReverse](const FSortKey& A, const FSortKey& B)
	{
		int32 Order = 0;
		if (Mode == EQMSortMode::Name)
		{
			Order = A.Name.Compare(B.Name, ESearchCase::IgnoreCase);
		}
		else if (Mode == EQMSortMode::Category)
		{
			Order = A.Category.Compare(B.Category, ESearchCase::IgnoreCase);
		}
		else if (A.Number != B.Number)
		{
			Order = A.Number > B.Number ? -1 : 1;
		}
		if (Order != 0)
		{
			return bReverse ? Order > 0 : Order < 0;
		}
		// Equal items always end up in the same order, so that sorting twice changes nothing.
		if (A.Category != B.Category)
		{
			return A.Category < B.Category;
		}
		if (A.Rarity != B.Rarity)
		{
			return A.Rarity > B.Rarity;
		}
		if (const int32 NameOrder = A.Name.Compare(B.Name, ESearchCase::IgnoreCase); NameOrder != 0)
		{
			return NameOrder < 0;
		}
		return A.Quantity != B.Quantity ? A.Quantity > B.Quantity : A.Id < B.Id;
	});

	TArray<FGuid> Order;
	for (const FSortKey& Key : Keys)
	{
		Order.Add(Key.Id);
	}
	const int32 Moves = ArrangeEntries(Container, Order);
	EndChanges();
	return FQMOperationResult(MergedUnits > 0 || Moves > 0 ? EQMResult::Success : EQMResult::NothingToDo, Order.Num(), Order.Num());
}
