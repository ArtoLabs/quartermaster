// Copyright 2026 ArtoLabs. All Rights Reserved.

// The part of the inventory component that keeps everything that depends on the contents up to date, controls who may use
// the inventory, and converts it to and from save data.

#include "Inventory/QMInventoryComponent.h"
#include "Inventory/QMSpaceMap.h"

#include "Crafting/QMRecipe.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/QMItemCondition.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "Items/QMItemRegistry.h"
#include "QMSettings.h"
#include "QuartermasterModule.h"
#include "TimerManager.h"
#include "World/QMWorldItem.h"

// ---------------------------------------------------------------------------------------------------------- Derived state

bool UQMInventoryComponent::RefreshItemCapacityBonuses()
{
	TArray<FQMCapacityModifier> Wanted;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		const UQMFragment_CapacityBonus* Fragment = Entry.Item.Definition ? Entry.Item.Definition->FindFragment<UQMFragment_CapacityBonus>() : nullptr;
		if (Fragment && !Entry.Item.IsBroken() && (!Fragment->bOnlyWhenEquipped || IsPubliclyVisible(Entry)))
		{
			for (const FQMCapacityModifier& Bonus : Fragment->Bonuses)
			{
				FQMCapacityModifier& Modifier = Wanted.Add_GetRef(Bonus);
				Modifier.SourceItem = Entry.Item.Id;
				Modifier.Source = Entry.Item.Definition->GetItemId();
			}
		}
	}

	const auto IsFromItem = [](const FQMCapacityModifier& Modifier) { return Modifier.SourceItem.IsValid(); };
	const TArray<FQMCapacityModifier> Current = CapacityModifiers.FilterByPredicate(IsFromItem);
	const auto Contains = [](const TArray<FQMCapacityModifier>& List, const FQMCapacityModifier& Modifier)
	{
		return List.ContainsByPredicate([&Modifier](const FQMCapacityModifier& Candidate) { return Candidate.SourceItem == Modifier.SourceItem && Candidate.HasSameEffect(Modifier); });
	};
	const bool bSame = Current.Num() == Wanted.Num()
		&& !Current.ContainsByPredicate([&](const FQMCapacityModifier& Modifier) { return !Contains(Wanted, Modifier); })
		&& !Wanted.ContainsByPredicate([&](const FQMCapacityModifier& Modifier) { return !Contains(Current, Modifier); });
	if (bSame)
	{
		return false;
	}
	CapacityModifiers.RemoveAll(IsFromItem);
	CapacityModifiers.Append(Wanted);
	bLayoutChangePending = true;
	return true;
}

void UQMInventoryComponent::MoveToOverflow(const FGuid& ItemId)
{
	const FQMContainerId Overflow(QMTags::Container_Overflow);
	const FQMContainerConfig& Config = *FindContainer(Overflow);
	const int32 Index = MakeSpaceMap(Overflow, Config, TArray<FGuid>()).FindFree(FQMFootprint());
	FQMInventoryEntry* Entry = EditEntry(ItemId);
	Entry->Slot = FQMSlotRef(Overflow, Index);
	Entry->Rotation = 0;
}

bool UQMInventoryComponent::RefreshOverflow()
{
	TArray<FGuid> Displaced;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		const FQMContainerConfig* Config = FindContainer(Entry.Slot.Container);
		const FQMFootprint Footprint = Config && Config->Layout == EQMContainerLayout::Grid && Entry.Item.Definition ? Entry.Item.Definition->GetFootprint(Entry.Rotation) : FQMFootprint();
		if (!Config || !IsPositionValid(Entry.Slot, *Config, Footprint))
		{
			Displaced.Add(Entry.Item.Id);
		}
	}
	for (const FGuid& ItemId : Displaced)
	{
		const FQMInventoryEntry* Entry = FindEntry(ItemId);
		if (!Entry || !Entry->Item.Definition)
		{
			continue;
		}
		const FQMItemInstance Item = Entry->Item;
		EQMResult Limit = EQMResult::NoSpace;
		const int32 Moved = TransferUnits(*this, ItemId, Item.Quantity, GetAutoPlaceContainers(Item), Limit);
		if (Moved >= Item.Quantity || !FindEntry(ItemId))
		{
			continue;
		}
		AActor* DroppedActor = nullptr;
		const AActor* Owner = GetOwner();
		const bool bCanDropNow = Owner && Owner->HasActorBegunPlay() && !Owner->IsActorBeingDestroyed() && !Owner->IsA<AQMWorldItem>();
		if (OverflowPolicy != EQMOverflowPolicy::DropToWorld || !bCanDropNow || !DropTree(ItemId, FindEntry(ItemId)->Item.Quantity, DroppedActor))
		{
			MoveToOverflow(ItemId);
		}
	}
	return Displaced.Num() > 0;
}

void UQMInventoryComponent::RefreshEquipment()
{
	TMap<FGuid, FQMInventoryEntry> Current;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (Entry.Item.Definition && IsPubliclyVisible(Entry))
		{
			Current.Add(Entry.Item.Id, Entry);
		}
	}
	if (Current.Num() == 0 && KnownEquipment.Num() == 0)
	{
		return;
	}

	TArray<FQMInventoryEntry> Unequipped;
	TArray<FQMInventoryEntry> Equipped;
	for (const TPair<FGuid, FQMInventoryEntry>& Known : KnownEquipment)
	{
		const FQMInventoryEntry* Now = Current.Find(Known.Key);
		if (!Now || Now->Slot != Known.Value.Slot)
		{
			Unequipped.Add(Known.Value);
		}
	}
	for (const TPair<FGuid, FQMInventoryEntry>& Now : Current)
	{
		const FQMInventoryEntry* Known = KnownEquipment.Find(Now.Key);
		if (!Known || Known->Slot != Now.Value.Slot)
		{
			Equipped.Add(Now.Value);
		}
	}
	KnownEquipment = MoveTemp(Current);

	const bool bAuthority = HasInventoryAuthority();
	const TWeakObjectPtr<UQMInventoryComponent> WeakThis(this);
	const auto Notify = [this, bAuthority, &WeakThis](const FQMInventoryEntry& Entry, bool bEquipped)
	{
		if (!WeakThis.IsValid())
		{
			return;
		}
		const FQMSlotDefinition* Slot = FindSlotDefinition(Entry.Slot);
		const FGameplayTag SlotTag = Slot ? Slot->SlotTag : FGameplayTag();
		if (bAuthority)
		{
			for (const TObjectPtr<UQMItemFragment>& Fragment : Entry.Item.Definition->Fragments)
			{
				if (Fragment && bEquipped)
				{
					Fragment->NotifyEquipped(this, Entry.Item, SlotTag);
				}
				else if (Fragment)
				{
					Fragment->NotifyUnequipped(this, Entry.Item, SlotTag);
				}
			}
		}
		(bEquipped ? OnItemEquipped : OnItemUnequipped).Broadcast(this, Entry.Item, SlotTag);
	};
	for (const FQMInventoryEntry& Entry : Unequipped)
	{
		Notify(Entry, false);
	}
	for (const FQMInventoryEntry& Entry : Equipped)
	{
		Notify(Entry, true);
	}

	// Not for what the character starts with, and only once if several things are put on together.
	if (Equipped.Num() > 0 && WeakThis.IsValid() && IsLocallyControlled() && GetOwner()->GetGameTimeSinceCreation() > 0.5f)
	{
		if (const UQMFragment_Equippable* Equippable = Equipped[0].Item.Definition->FindFragment<UQMFragment_Equippable>())
		{
			PlaySoundOnAvatar(Equippable->EquipSound);
		}
	}
}

void UQMInventoryComponent::RefreshQuickSlots()
{
	bool bChanged = false;
	for (FQMQuickSlot& Slot : QuickSlots)
	{
		if (!Slot.Definition || FindEntry(Slot.ItemId))
		{
			continue;
		}
		// The stack is used up or gone. Continue with another one of the same kind, or wait until the player finds one.
		const FQMInventoryEntry* Replacement = Items.Entries.FindByPredicate([this, &Slot](const FQMInventoryEntry& Entry)
		{
			return Entry.Item.Definition == Slot.Definition && !QuickSlots.ContainsByPredicate([&Entry](const FQMQuickSlot& Other) { return Other.ItemId == Entry.Item.Id; });
		});
		const FGuid NewItem = Replacement ? Replacement->Item.Id : FGuid();
		if (Slot.ItemId != NewItem)
		{
			Slot.ItemId = NewItem;
			bChanged = true;
		}
	}
	if (bChanged)
	{
		OnQuickSlotsChanged.Broadcast(this);
	}
}

float UQMInventoryComponent::GetDecayRate(const FQMInventoryEntry& Entry) const
{
	if (GetOwner() && GetOwner()->IsA<AQMWorldItem>())
	{
		const UQMFragment_Perishable* Perishable = Entry.Item.Definition ? Entry.Item.Definition->FindFragment<UQMFragment_Perishable>() : nullptr;
		if (Perishable && !Perishable->bDecaysInWorld)
		{
			return 0.f;
		}
	}
	// A cool box slows down decay no matter how deep inside it the item is.
	float Rate = 1.f;
	FQMContainerId Container = Entry.Slot.Container;
	for (int32 Depth = 0; Depth < 32; ++Depth)
	{
		if (const FQMContainerConfig* Config = FindContainer(Container))
		{
			Rate *= Config->DecayRate;
		}
		const FQMInventoryEntry* Holder = Container.IsNested() ? FindEntry(Container.OwnerItem) : nullptr;
		if (!Holder)
		{
			break;
		}
		Container = Holder->Slot.Container;
	}
	return Rate;
}

void UQMInventoryComponent::RefreshShelfLife()
{
	const double Now = GetServerTime();
	float NextSpoiling = -1.f;
	for (int32 Index = 0; Index < Items.Entries.Num(); ++Index)
	{
		if (!Items.Entries[Index].Item.State.ShelfLife.IsPerishable())
		{
			continue;
		}
		const float Rate = GetDecayRate(Items.Entries[Index]);
		if (!FMath::IsNearlyEqual(Items.Entries[Index].Item.State.ShelfLife.Rate, Rate))
		{
			EditEntry(Items.Entries[Index].Item.Id)->Item.State.ShelfLife.Rebase(Now, Rate);
		}
		const float Remaining = Items.Entries[Index].Item.State.ShelfLife.GetTimeUntilSpoiled(Now);
		if (Remaining >= 0.f && (NextSpoiling < 0.f || Remaining < NextSpoiling))
		{
			NextSpoiling = Remaining;
		}
	}
	if (UWorld* World = GetWorld())
	{
		if (NextSpoiling >= 0.f)
		{
			World->GetTimerManager().SetTimer(ShelfLifeTimer, this, &UQMInventoryComponent::SpoilExpiredItems, FMath::Max(0.1f, NextSpoiling + 0.05f), false);
		}
		else
		{
			World->GetTimerManager().ClearTimer(ShelfLifeTimer);
		}
	}
}

void UQMInventoryComponent::SpoilExpiredItems()
{
	const double Now = GetServerTime();
	TArray<FQMInventoryEntry> Spoiled = Items.Entries.FilterByPredicate([Now](const FQMInventoryEntry& Entry)
	{
		return Entry.Item.Definition && Entry.Item.State.ShelfLife.IsPerishable() && Entry.Item.State.ShelfLife.GetRemaining(Now) <= 0.f;
	});

	BeginChanges();
	for (const FQMInventoryEntry& Entry : Spoiled)
	{
		const UQMFragment_Perishable* Perishable = Entry.Item.Definition->FindFragment<UQMFragment_Perishable>();
		RemoveItem(Entry.Item.Id);
		if (Perishable && Perishable->SpoilsInto)
		{
			FRandomStream Random(FMath::Rand());
			const FQMItemInstance Remains = Perishable->SpoilsInto->CreateInstance(Entry.Item.Quantity, Entry.Item.State.Level, Random);

			// The remains stay where the item was. Its weight and size may differ, so the usual checks still apply.
			const FQMOperationResult Added = AddInternal(Remains, Entry.Slot.Container, true);
			if (Added.GetRemainder() > 0)
			{
				FQMItemInstance Rest = Remains;
				Rest.Quantity = Added.GetRemainder();
				Rest.Id = FGuid::NewGuid();
				AddInternal(Rest, FQMContainerId(), true);
			}
		}
		NotifyLost(Entry.Item, true);
	}
	EndChanges();
	if (Spoiled.Num() == 0)
	{
		// The timer was a little early.
		RefreshShelfLife();
	}
}

bool UQMInventoryComponent::GetEncumbranceLevel(FQMEncumbranceLevel& Level) const
{
	const float Limit = GetMaxCarriedWeight();
	const float Fraction = Limit > 0.f ? GetCarriedWeight() / Limit : 0.f;
	const FQMEncumbranceLevel* Reached = nullptr;
	for (const FQMEncumbranceLevel& Candidate : ActiveLayout.EncumbranceLevels)
	{
		if (Fraction > Candidate.WeightFraction && (!Reached || Candidate.WeightFraction > Reached->WeightFraction))
		{
			Reached = &Candidate;
		}
	}
	Level = Reached ? *Reached : FQMEncumbranceLevel();
	return Reached != nullptr;
}

void UQMInventoryComponent::RefreshEncumbrance()
{
	if (ActiveLayout.EncumbranceLevels.Num() == 0 && AppliedSpeedMultiplier == 1.f)
	{
		return;
	}
	const ACharacter* Character = Cast<ACharacter>(GetAvatar());
	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement || (!HasInventoryAuthority() && !IsLocallyControlled()))
	{
		return;
	}

	// The server and the owning client work this out from the same data, so movement prediction stays correct.
	FQMEncumbranceLevel Level;
	const float Multiplier = GetEncumbranceLevel(Level) ? FMath::Max(0.01f, Level.SpeedMultiplier) : 1.f;
	if (!FMath::IsNearlyEqual(Multiplier, AppliedSpeedMultiplier))
	{
		Movement->MaxWalkSpeed *= Multiplier / AppliedSpeedMultiplier;
		AppliedSpeedMultiplier = Multiplier;
	}
}

void UQMInventoryComponent::ScheduleRefill()
{
	UWorld* World = GetWorld();
	if (!World || RefillTime <= 0.f || !bContentsInitialized)
	{
		return;
	}
	FTimerManager& Timers = World->GetTimerManager();
	if (Items.Entries.Num() > 0 || bLootPending)
	{
		Timers.ClearTimer(RefillTimer);
	}
	else if (!Timers.IsTimerActive(RefillTimer))
	{
		Timers.SetTimer(RefillTimer, this, &UQMInventoryComponent::AddStartingContents, RefillTime, false);
	}
}

// ----------------------------------------------------------------------------------------------------------------- Access

EQMResult UQMInventoryComponent::CheckAccess_Implementation(UQMInventoryComponent* User, EQMAccess Access) const
{
	if (!User)
	{
		return EQMResult::AccessDenied;
	}
	if (User == this)
	{
		return EQMResult::Success;
	}
	const AQMWorldItem* WorldItem = Cast<AQMWorldItem>(GetOwner());
	const bool bOccupied = BelongsToPlayer() || (bOwnerControlled && !bCanBeOpenedWhileControlled);
	if (bOccupied || (!bCanBeOpened && !WorldItem) || (WorldItem && WorldItem->IsReservedForOther(User)))
	{
		return EQMResult::AccessDenied;
	}
	if (bLocked)
	{
		return EQMResult::ContainerLocked;
	}
	if (GetDistanceTo(User) > GetAccessDistance())
	{
		return EQMResult::OutOfRange;
	}
	if ((Access == EQMAccess::Deposit && !bAllowDeposit) || (Access == EQMAccess::Withdraw && !bAllowWithdraw))
	{
		return EQMResult::AccessDenied;
	}
	return UQMItemCondition::AreAllMet(AccessConditions, User->GetAvatar(), User) ? EQMResult::Success : EQMResult::RequirementsNotMet;
}

bool UQMInventoryComponent::IsUsedBy(const UQMInventoryComponent* User) const
{
	return HasInventoryAuthority() ? Users.Contains(User) : User && User->OpenedInventories.Contains(this);
}

FQMOperationResult UQMInventoryComponent::OpenFor(UQMInventoryComponent* User)
{
	if (!HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority);
	}
	if (!User || User == this)
	{
		return FQMOperationResult(EQMResult::InvalidRequest);
	}
	EQMResult Access = CheckAccess(User, EQMAccess::View);
	if (Access == EQMResult::ContainerLocked && TryUnlock(User).Succeeded())
	{
		Access = CheckAccess(User, EQMAccess::View);
	}
	if (Access != EQMResult::Success)
	{
		return FQMOperationResult(Access);
	}
	if (IsUsedBy(User))
	{
		// The player may have closed the screen a moment ago while the message about it is still on its way.
		User->OpenScreen(ScreenSubject ? ToRawPtr(ScreenSubject) : this);
		return FQMOperationResult(EQMResult::NothingToDo);
	}
	if (MaxUsers > 0 && Users.Num() >= MaxUsers)
	{
		return FQMOperationResult(EQMResult::InUse);
	}

	RollStartingLoot(User);
	Users.Add(User);
	User->SetUsing(*this, true);
	UserCount = Users.Num();
	Items.MarkArrayDirty();
	HandleUsersChanged();
	OnOpened.Broadcast(this, User->GetAvatar());
	User->OpenScreen(ScreenSubject ? ToRawPtr(ScreenSubject) : this);
	if (AActor* Owner = GetOwner(); GetNetMode() != NM_Standalone)
	{
		Owner->ForceNetUpdate();
	}
	return FQMOperationResult(EQMResult::Success, 1, 1);
}

void UQMInventoryComponent::CloseFor(UQMInventoryComponent* User)
{
	if (!HasInventoryAuthority() || !User || Users.Remove(User) == 0)
	{
		return;
	}
	User->SetUsing(*this, false);
	UserCount = Users.Num();
	Items.MarkArrayDirty();
	HandleUsersChanged();
	OnClosed.Broadcast(this, User->GetAvatar());
	User->CloseScreen(ScreenSubject ? ToRawPtr(ScreenSubject) : this);
}

void UQMInventoryComponent::CloseForAll()
{
	for (const TWeakObjectPtr<UQMInventoryComponent>& User : TArray<TWeakObjectPtr<UQMInventoryComponent>>(Users))
	{
		if (User.IsValid())
		{
			CloseFor(User.Get());
		}
	}
	if (HasInventoryAuthority() && Users.Num() > 0)
	{
		// Only users that no longer exist are left.
		Users.Reset();
		UserCount = 0;
		HandleUsersChanged();
	}
}

void UQMInventoryComponent::SetUsing(UQMInventoryComponent& Opened, bool bUsing)
{
	if (bUsing)
	{
		OpenedInventories.AddUnique(&Opened);
	}
	else
	{
		OpenedInventories.Remove(&Opened);
	}
	if (HasInventoryAuthority() && BelongsToPlayer() && !IsLocallyControlled())
	{
		ClientSetUsing(&Opened, bUsing);
	}
}

void UQMInventoryComponent::HandleUsersChanged()
{
	if ((LastUserCount > 0) != (UserCount > 0))
	{
		LastUserCount = UserCount;
		OnOpenStateChanged.Broadcast(this);
	}
	LastUserCount = UserCount;
}

void UQMInventoryComponent::SetLocked(bool bNewLocked)
{
	if (HasInventoryAuthority() && bLocked != bNewLocked)
	{
		bLocked = bNewLocked;
		OnLockStateChanged.Broadcast(this);
		if (bLocked)
		{
			CloseForAll();
		}
	}
}

FQMOperationResult UQMInventoryComponent::TryUnlock(UQMInventoryComponent* User)
{
	if (!HasInventoryAuthority() || !User)
	{
		return FQMOperationResult(User ? EQMResult::NotAuthority : EQMResult::InvalidRequest);
	}
	if (!bLocked)
	{
		return FQMOperationResult(EQMResult::NothingToDo);
	}
	for (const FQMInventoryEntry& Entry : User->GetEntries())
	{
		const UQMFragment_Key* Key = Entry.Item.Definition ? Entry.Item.Definition->FindFragment<UQMFragment_Key>() : nullptr;
		if (Key && LockTag.IsValid() && LockTag.MatchesAny(Key->Opens))
		{
			if (Key->bConsumed)
			{
				User->RemoveItem(FGuid(Entry.Item.Id), 1);
			}
			SetLocked(false);
			return FQMOperationResult(EQMResult::Success, 1, 1);
		}
	}
	return FQMOperationResult(EQMResult::ContainerLocked);
}

// --------------------------------------------------------------------------------------------------------------- Save data

FQMInventorySaveData UQMInventoryComponent::SaveToData() const
{
	FQMInventorySaveData Data;
	Data.bIsValid = true;
	// Milliseconds are as precise as it gets when the data is written as text.
	const int64 Ticks = FDateTime::UtcNow().GetTicks();
	Data.SavedAt = FDateTime(Ticks - Ticks % ETimespan::TicksPerMillisecond);
	Data.AcquisitionCounter = AcquisitionCounter;
	Data.bLocked = bLocked;
	Data.bLootPending = bLootPending;

	const double Now = GetServerTime();
	Data.Items.Reserve(Items.Entries.Num() + UnresolvedItems.Num());
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (!Entry.Item.Definition)
		{
			continue;
		}
		FQMSavedItem& Saved = Data.Items.AddDefaulted_GetRef();
		Saved.Capture(Entry.Item, Now);
		Saved.Slot = Entry.Slot;
		Saved.Rotation = Entry.Rotation;
	}
	Data.Items.Append(UnresolvedItems);

	for (const FQMQuickSlot& Slot : QuickSlots)
	{
		FQMSavedQuickSlot& Saved = Data.QuickSlots.AddDefaulted_GetRef();
		Saved.ItemId = Slot.ItemId;
		Saved.Item = Slot.Definition ? Slot.Definition->GetItemId() : NAME_None;
	}
	Data.CapacityModifiers = CapacityModifiers.FilterByPredicate([](const FQMCapacityModifier& Modifier) { return !Modifier.SourceItem.IsValid(); });
	for (const TObjectPtr<UQMRecipe>& Recipe : LearnedRecipes)
	{
		Data.LearnedRecipes.Emplace(Recipe);
	}
	return Data;
}

void UQMInventoryComponent::LoadFromData(const FQMInventorySaveData& Data)
{
	UQMItemRegistry* Registry = UQMItemRegistry::Get();
	if (!HasInventoryAuthority() || !Data.bIsValid || !Registry)
	{
		return;
	}
	if (Data.Version > QM_SAVE_VERSION)
	{
		UE_LOG(LogQuartermaster, Warning, TEXT("The save data of %s was written by a newer version of Quartermaster. Some of it may be ignored."), *GetPathName());
	}
	const FActingUserScope NoUser(nullptr);
	const double Now = GetServerTime();
	const float TimeAway = UQMSettings::Get().bDecayWhileNotPlaying ? static_cast<float>(FMath::Max(0.0, (FDateTime::UtcNow() - Data.SavedAt).GetTotalSeconds())) : 0.f;

	BeginChanges();
	ClearInventory();
	UnresolvedItems.Reset();
	bContentsInitialized = true;
	bLootPending = Data.bLootPending;
	AcquisitionCounter = Data.AcquisitionCounter;
	CapacityModifiers = Data.CapacityModifiers;
	LearnedRecipes.Reset();
	for (const FSoftObjectPath& RecipePath : Data.LearnedRecipes)
	{
		if (UQMRecipe* Recipe = Cast<UQMRecipe>(RecipePath.TryLoad()))
		{
			LearnedRecipes.AddUnique(Recipe);
		}
	}
	bLayoutChangePending = true;
	InvalidateCaches();
	if (bLocked != Data.bLocked)
	{
		bLocked = Data.bLocked;
		OnLockStateChanged.Broadcast(this);
	}

	for (const FQMSavedItem& Saved : Data.Items)
	{
		FQMInventoryEntry Entry;
		Entry.Item = Saved.MakeInstance(Now - TimeAway);
		if (!Entry.Item.Definition)
		{
			UE_LOG(LogQuartermaster, Warning, TEXT("%s contains the unknown item '%s'. It is kept in the save data."), *GetPathName(), *Saved.Item.ToString());
			UnresolvedItems.Add(Saved);
			continue;
		}
		if (Saved.Quantity <= 0 || !Saved.Id.IsValid() || FindEntry(Saved.Id))
		{
			continue;
		}
		Entry.Slot = Saved.Slot;
		Entry.Rotation = Saved.Rotation;
		AddEntry(MoveTemp(Entry));
	}

	// The container settings or the items may have changed since the data was saved. Items that overlap or are no longer
	// accepted lose their place here and are given a new one when the changes are completed.
	RefreshItemCapacityBonuses();
	TArray<FGuid> Misplaced;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		TArray<FGuid> Ignored = Misplaced;
		Ignored.Add(Entry.Item.Id);
		if (Entry.Slot.Container.Tag != QMTags::Container_Overflow && CanPlace(Entry.Item, Entry.Slot, Entry.Rotation, Ignored) != EQMResult::Success)
		{
			Misplaced.Add(Entry.Item.Id);
		}
	}
	for (const FGuid& ItemId : Misplaced)
	{
		EditEntry(ItemId)->Slot = FQMSlotRef();
	}

	QuickSlots.Reset();
	QuickSlots.SetNum(ActiveLayout.QuickSlotCount);
	for (int32 Index = 0; Index < FMath::Min(QuickSlots.Num(), Data.QuickSlots.Num()); ++Index)
	{
		QuickSlots[Index].ItemId = Data.QuickSlots[Index].ItemId;
		QuickSlots[Index].Definition = Data.QuickSlots[Index].Item.IsNone() ? nullptr : Registry->FindItemById(Data.QuickSlots[Index].Item);
	}
	EndChanges();
	OnQuickSlotsChanged.Broadcast(this);
}
