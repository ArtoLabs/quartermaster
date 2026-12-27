// Copyright 2026 ArtoLabs. All Rights Reserved.

// The part of the inventory component that does something with items: equip, use, drop, pick up, break, repair and salvage.

#include "Inventory/QMInventoryComponent.h"

#include "Crafting/QMRecipe.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Items/QMItemCondition.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemEffect.h"
#include "Items/QMItemFragments.h"
#include "Items/QMItemRegistry.h"
#include "Items/QMStatReceiver.h"
#include "Kismet/GameplayStatics.h"
#include "QMSettings.h"
#include "QuartermasterModule.h"
#include "Save/QMActorSnapshot.h"
#include "Sound/SoundBase.h"
#include "Trade/QMTradeSession.h"
#include "World/QMInteractable.h"
#include "World/QMItemActor.h"
#include "World/QMPickupComponent.h"
#include "World/QMWorldItem.h"
#include "World/QMWorldSubsystem.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

// -------------------------------------------------------------------------------------------------------------- Equipment

FQMOperationResult UQMInventoryComponent::EquipInto(UQMInventoryComponent& Target, const FGuid& ItemId, int32 SlotIndex)
{
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!Entry)
	{
		return FQMOperationResult(EQMResult::ItemNotFound);
	}
	const int32 Quantity = Entry->Item.Quantity;
	if (!Entry->Item.Definition->FindFragment<UQMFragment_Equippable>())
	{
		return FQMOperationResult(EQMResult::NotAccepted, Quantity);
	}
	if (&Target == this && SlotIndex < 0 && IsEquipped(ItemId))
	{
		return FQMOperationResult(EQMResult::NothingToDo, Quantity);
	}

	// A free slot is best, then one that holds more of the same, then any that fits.
	FQMSlotRef Best;
	int32 BestRank = 0;
	EQMResult Failure = EQMResult::NotAccepted;
	for (const FQMContainerConfig& Config : Target.GetLayout().Containers)
	{
		if (!Config.bIsEquipment)
		{
			continue;
		}
		for (int32 Index = 0; Index < Config.NamedSlots.Num(); ++Index)
		{
			if (SlotIndex >= 0 && Index != SlotIndex)
			{
				continue;
			}
			const FQMSlotRef Slot(Config.Tag, Index);
			const EQMResult Accepted = Target.CheckAccepted(Slot.Container, Entry->Item, Index);
			if (Accepted != EQMResult::Success)
			{
				Failure = Accepted == EQMResult::RequirementsNotMet ? Accepted : Failure;
				continue;
			}
			const FQMInventoryEntry* Occupant = Target.FindEntryAt(Slot);
			const int32 Rank = !Occupant ? 3 : (Occupant->Item.CanStackWith(Entry->Item) && Occupant->Item.Quantity < Target.GetMaxStackSize(Slot.Container, Entry->Item.Definition) ? 2 : 1);
			if (Rank > BestRank)
			{
				Best = Slot;
				BestRank = Rank;
			}
		}
	}
	if (BestRank == 0)
	{
		FQMOperationResult Result(Failure, Quantity);
		Target.ExplainRequirements(Result, *Entry->Item.Definition);
		return Result;
	}
	return MoveItem(ItemId, &Target, Best);
}

void UQMInventoryComponent::ExplainRequirements(FQMOperationResult& Result, const UQMItemDefinition& Item) const
{
	const UQMFragment_Equippable* Equippable = Item.FindFragment<UQMFragment_Equippable>();
	FText Unmet;
	if (Result.Code == EQMResult::RequirementsNotMet && Equippable && !UQMItemCondition::AreAllMet(Equippable->Requirements, GetAvatar(), const_cast<UQMInventoryComponent*>(this), &Unmet))
	{
		Result.Detail = FText::Format(LOCTEXT("EquipRequires", "Requires {0}"), Unmet);
	}
}

FQMOperationResult UQMInventoryComponent::EquipItem(FGuid ItemId, int32 SlotIndex)
{
	return EquipInto(*this, ItemId, SlotIndex);
}

FQMOperationResult UQMInventoryComponent::UnequipItem(FGuid ItemId)
{
	if (!FindEntry(ItemId))
	{
		return FQMOperationResult(EQMResult::ItemNotFound);
	}
	return IsEquipped(ItemId) ? TransferItem(ItemId, this) : FQMOperationResult(EQMResult::NothingToDo);
}

// ------------------------------------------------------------------------------------------------------------------ Using

FQMOperationResult UQMInventoryComponent::CheckUsable(const FQMInventoryEntry& Entry, const FGuid& TargetItem) const
{
	const FQMItemInstance& Item = Entry.Item;
	const UQMFragment_Usable* Usable = Item.Definition ? Item.Definition->FindFragment<UQMFragment_Usable>() : nullptr;
	if (!Usable)
	{
		return FQMOperationResult(EQMResult::NotAccepted);
	}
	if (Item.HasFlag(EQMItemFlags::Reserved))
	{
		return FQMOperationResult(EQMResult::ItemLocked);
	}
	if (Item.IsBroken())
	{
		return FQMOperationResult::Fail(EQMResult::RequirementsNotMet, LOCTEXT("UseBroken", "It is broken"));
	}
	float Duration = 0.f;
	if (GetCooldown(Item.Definition, Duration) > 0.f)
	{
		return FQMOperationResult(EQMResult::OnCooldown);
	}
	if (Usable->MaxCharges > 0 && Item.State.GetStat(QMTags::Stat_Charges, Usable->MaxCharges) < 1.f)
	{
		return FQMOperationResult::Fail(EQMResult::NotEnoughItems, LOCTEXT("UseNoCharges", "It has no charges left"));
	}
	if (Item.Quantity < Usable->ConsumeQuantity)
	{
		return FQMOperationResult(EQMResult::NotEnoughItems, Usable->ConsumeQuantity);
	}
	if (Usable->bRequiresTargetItem && !FindEntry(TargetItem))
	{
		return FQMOperationResult::Fail(EQMResult::InvalidRequest, LOCTEXT("UseNeedsTarget", "Use it on another item"));
	}

	AActor* User = GetAvatar();
	UQMInventoryComponent* MutableThis = const_cast<UQMInventoryComponent*>(this);
	FText Unmet;
	if (!UQMItemCondition::AreAllMet(Usable->Requirements, User, MutableThis, &Unmet))
	{
		return FQMOperationResult::Fail(EQMResult::RequirementsNotMet, FText::Format(LOCTEXT("UseRequires", "Requires {0}"), Unmet));
	}
	FQMUseContext Context;
	Context.User = User;
	Context.Inventory = MutableThis;
	Context.Item = Item;
	Context.TargetItem = TargetItem;
	for (const TObjectPtr<UQMItemEffect>& Effect : Usable->Effects)
	{
		if (Effect && !Effect->CanApply(Context))
		{
			return FQMOperationResult::Fail(EQMResult::RequirementsNotMet, LOCTEXT("UseNoEffect", "It would have no effect right now"));
		}
	}
	return FQMOperationResult(EQMResult::Success, 1, 1);
}

EQMResult UQMInventoryComponent::CanUseItem(FGuid ItemId) const
{
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	return Entry ? CheckUsable(*Entry, FGuid()).Code : EQMResult::ItemNotFound;
}

void UQMInventoryComponent::ApplyUse(const FQMItemInstance& Item, const FGuid& TargetItem)
{
	const UQMFragment_Usable* Usable = Item.Definition->FindFragment<UQMFragment_Usable>();
	FQMUseContext Context;
	Context.User = GetAvatar();
	Context.Inventory = this;
	Context.Item = Item;
	Context.TargetItem = TargetItem;

	const TWeakObjectPtr<UQMInventoryComponent> WeakThis(this);
	for (const TObjectPtr<UQMItemEffect>& Effect : Usable->Effects)
	{
		if (Effect && WeakThis.IsValid())
		{
			Effect->Apply(Context);
		}
	}
	if (!WeakThis.IsValid())
	{
		return;
	}
	OnItemUsed.Broadcast(this, Item, 1);
	if (WeakThis.IsValid() && BelongsToPlayer())
	{
		if (IsLocallyControlled())
		{
			PlaySoundOnAvatar(Usable->UseSound);
		}
		else
		{
			ClientNotifyUsed(Item.Definition);
		}
	}
}

FQMOperationResult UQMInventoryComponent::UseItem(FGuid ItemId, const FGuid& TargetItem)
{
	if (!HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority, 1);
	}
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!Entry)
	{
		return FQMOperationResult(EQMResult::ItemNotFound, 1);
	}
	const FQMOperationResult Check = CheckUsable(*Entry, TargetItem);
	if (!Check.Succeeded())
	{
		return Check;
	}
	const FQMItemInstance Item = Entry->Item;
	const UQMFragment_Usable* Usable = Item.Definition->FindFragment<UQMFragment_Usable>();
	const UQMFragment_Durability* Durability = Item.Definition->FindFragment<UQMFragment_Durability>();

	// Pay first: an item that gives other items may need the slot it occupies.
	BeginChanges();
	bool bUseUpUnits = Usable->ConsumeQuantity > 0;
	if (Usable->MaxCharges > 0)
	{
		const float Charges = Item.State.GetStat(QMTags::Stat_Charges, Usable->MaxCharges) - 1.f;
		bUseUpUnits = bUseUpUnits && Charges < 1.f;

		// The next unit of the stack starts with all of its charges.
		const bool bNextUnit = bUseUpUnits && Item.Quantity > Usable->ConsumeQuantity;
		EditEntry(ItemId)->Item.State.SetStat(QMTags::Stat_Charges, bNextUnit ? Usable->MaxCharges : Charges);
	}
	if (bUseUpUnits)
	{
		RemoveItem(ItemId, Usable->ConsumeQuantity);
	}
	StartCooldown(Item.Definition);
	ApplyUse(Item, TargetItem);
	if (Durability && Durability->WearPerUse > 0.f && FindEntry(ItemId))
	{
		ModifyDurability(ItemId, -Durability->WearPerUse);
	}
	EndChanges();

	FQMOperationResult Result(EQMResult::Success, 1, 1);
	Result.ItemId = ItemId;
	return Result;
}

void UQMInventoryComponent::StartCooldown(UQMItemDefinition* Item)
{
	const UQMFragment_Usable* Usable = Item->FindFragment<UQMFragment_Usable>();
	if (!Usable || Usable->Cooldown <= 0.f)
	{
		return;
	}
	const double Now = GetServerTime();
	Cooldowns.RemoveAll([Now, Usable, Item](const FQMCooldown& Cooldown)
	{
		const bool bReplaced = Usable->CooldownGroup.IsValid() ? Cooldown.Group == Usable->CooldownGroup : Cooldown.Definition == Item;
		return Cooldown.EndTime <= Now || bReplaced;
	});
	FQMCooldown& Cooldown = Cooldowns.AddDefaulted_GetRef();
	Cooldown.Group = Usable->CooldownGroup;
	Cooldown.Definition = Item;
	Cooldown.Duration = Usable->Cooldown;
	Cooldown.EndTime = Now + Usable->Cooldown;
}

float UQMInventoryComponent::GetCooldown(const UQMItemDefinition* Item, float& Duration) const
{
	Duration = 0.f;
	const UQMFragment_Usable* Usable = Item ? Item->FindFragment<UQMFragment_Usable>() : nullptr;
	if (!Usable)
	{
		return 0.f;
	}
	const FQMCooldown* Cooldown = Cooldowns.FindByPredicate([Usable, Item](const FQMCooldown& Candidate)
	{
		return Usable->CooldownGroup.IsValid() ? Candidate.Group == Usable->CooldownGroup : Candidate.Definition == Item;
	});
	const float Remaining = Cooldown ? static_cast<float>(FMath::Max(0.0, Cooldown->EndTime - GetServerTime())) : 0.f;
	Duration = Remaining > 0.f ? Cooldown->Duration : 0.f;
	return Remaining;
}

void UQMInventoryComponent::ClearCooldowns()
{
	if (HasInventoryAuthority())
	{
		Cooldowns.Reset();
	}
}

void UQMInventoryComponent::ApplyStatEffect(const FGameplayTag& Stat, float Amount)
{
	if (UObject* Receiver = QMInteraction::FindImplementer(GetAvatar(), UQMStatReceiver::StaticClass()))
	{
		IQMStatReceiver::Execute_ApplyItemStatChange(Receiver, Stat, Amount, this);
	}
	OnStatEffect.Broadcast(this, Stat, Amount);
}

// --------------------------------------------------------------------------------------------------------------- Dropping

FTransform UQMInventoryComponent::GetDropTransform() const
{
	const AActor* Avatar = GetAvatar();
	const UWorld* World = GetWorld();
	if (!Avatar || !World)
	{
		return FTransform::Identity;
	}

	const FRotator Facing(0.f, Avatar->GetActorRotation().Yaw, 0.f);
	const FVector Start = Avatar->GetActorLocation();
	const float Reach = Avatar->GetSimpleCollisionRadius() + UQMSettings::Get().DropDistance;

	// Spread the items a little, so that several of them do not end up in the same spot.
	const FVector Direction = FRotator(0.f, Facing.Yaw + FMath::FRandRange(-25.f, 25.f), 0.f).Vector();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(QMDrop), false, Avatar);
	Params.AddIgnoredActor(GetOwner());

	// Do not throw anything through walls, and put it on the floor.
	FHitResult Wall;
	FVector Location = Start + Direction * Reach * FMath::FRandRange(0.8f, 1.2f);
	if (World->LineTraceSingleByChannel(Wall, Start, Location, ECC_WorldStatic, Params))
	{
		Location = Wall.Location - Direction * FMath::Min(20.f, Wall.Distance);
	}
	FHitResult Floor;
	if (World->LineTraceSingleByChannel(Floor, Location + FVector(0.f, 0.f, 20.f), Location - FVector(0.f, 0.f, 5000.f), ECC_WorldStatic, Params))
	{
		Location = Floor.Location;
	}
	else
	{
		Location.Z = Start.Z - Avatar->GetSimpleCollisionHalfHeight();
	}
	return FTransform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Location);
}

bool UQMInventoryComponent::DropTree(const FGuid& ItemId, int32 Quantity, AActor*& OutActor)
{
	OutActor = nullptr;
	UWorld* World = GetWorld();
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!World || !Entry)
	{
		return false;
	}
	const FQMItemInstance Item = Entry->Item;
	const FTransform Ground = GetDropTransform();
	const FVector TossOrigin = GetAvatar()->GetActorLocation();

	// An item that was marked from an actor turns into that actor again.
	if (AActor* Actor = Quantity == 1 ? QMItemActor::Spawn(*World, Item, Ground, true) : nullptr)
	{
		UQMInventoryComponent* ActorInventory = FindOn(Actor);
		if (ActorInventory)
		{
			for (const FGuid& Content : GetItemIdsInside(ItemId))
			{
				TransferItem(Content, ActorInventory);
			}
		}
		if (HasContents(ItemId))
		{
			// There is not enough room in the actor. Nothing may get lost, so use a generic pickup instead.
			for (const FQMInventoryEntry& Returned : ActorInventory ? TArray<FQMInventoryEntry>(ActorInventory->GetEntries()) : TArray<FQMInventoryEntry>())
			{
				ActorInventory->TransferItem(Returned.Item.Id, this, 0, FQMContainerId(QMTags::Container_Contents, ItemId));
			}
			Actor->Destroy();
		}
		else
		{
			RemoveItem(ItemId, 1);
			OutActor = Actor;
			UQMWorldSubsystem::HandlePutDown(*Actor, *this);
			return true;
		}
	}

	AQMWorldItem* WorldItem = AQMWorldItem::Spawn(*World, Ground);
	if (!WorldItem)
	{
		return false;
	}
	EQMResult Limit = EQMResult::NoSpace;
	const TArray<FQMContainerId> Containers = { FQMContainerId(QMTags::Container_Main) };
	if (TransferUnits(*WorldItem->GetInventory(), ItemId, Quantity, Containers, Limit) < Quantity)
	{
		UE_LOG(LogQuartermaster, Error, TEXT("%s could not be dropped: %s."), *Item.Definition->GetName(), *UEnum::GetValueAsString(Limit));
	}
	WorldItem->AbsorbEqualItemsNearby();
	WorldItem->PlayToss(TossOrigin);
	OutActor = WorldItem;
	UQMWorldSubsystem::HandlePutDown(*WorldItem, *this);
	return true;
}

FQMOperationResult UQMInventoryComponent::DropItem(FGuid ItemId, int32 Quantity, AActor*& DroppedActor)
{
	DroppedActor = nullptr;
	if (!HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority, Quantity);
	}
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!Entry || Quantity < 0)
	{
		return FQMOperationResult(Entry ? EQMResult::InvalidRequest : EQMResult::ItemNotFound, Quantity);
	}
	const int32 Units = Quantity == 0 ? Entry->Item.Quantity : FMath::Min(Quantity, Entry->Item.Quantity);
	if (!Entry->Item.Definition->bCanDrop || Entry->Item.HasFlag(EQMItemFlags::Locked | EQMItemFlags::Reserved))
	{
		return FQMOperationResult(EQMResult::ItemLocked, Units);
	}
	if (ActingUser && CheckContainerAccess(Entry->Slot.Container, ActingUser, EQMAccess::Withdraw) != EQMResult::Success)
	{
		return FQMOperationResult(EQMResult::AccessDenied, Units);
	}

	BeginChanges();
	const bool bDropped = DropTree(ItemId, Units, DroppedActor);
	EndChanges();
	return FQMOperationResult(bDropped ? EQMResult::Success : EQMResult::InvalidRequest, Units, bDropped ? Units : 0);
}

FQMOperationResult UQMInventoryComponent::DropItem(FGuid ItemId, int32 Quantity)
{
	AActor* DroppedActor = nullptr;
	return DropItem(ItemId, Quantity, DroppedActor);
}

FQMOperationResult UQMInventoryComponent::DropEverything(bool bAsBag)
{
	UWorld* World = GetWorld();
	if (!HasInventoryAuthority() || !World)
	{
		return FQMOperationResult(EQMResult::NotAuthority);
	}
	RollStartingLoot();
	TArray<FGuid> Droppable;
	int32 Units = 0;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		// The contents of bags travel with their bag.
		if (!Entry.Slot.Container.IsNested() && Entry.Item.Definition && Entry.Item.Definition->bCanDrop)
		{
			Droppable.Add(Entry.Item.Id);
			Units += Entry.Item.Quantity;
		}
	}
	if (Droppable.Num() == 0)
	{
		return FQMOperationResult(EQMResult::NothingToDo);
	}

	BeginChanges();
	AQMWorldItem* Bag = bAsBag && Droppable.Num() > 1 ? AQMWorldItem::Spawn(*World, GetDropTransform()) : nullptr;
	int32 Dropped = 0;
	for (const FGuid& ItemId : Droppable)
	{
		const int32 Quantity = FindEntry(ItemId)->Item.Quantity;
		if (Bag)
		{
			EQMResult Limit = EQMResult::NoSpace;
			Dropped += TransferUnits(*Bag->GetInventory(), ItemId, Quantity, { FQMContainerId(QMTags::Container_Main) }, Limit);
		}
		else
		{
			AActor* Actor = nullptr;
			Dropped += DropTree(ItemId, Quantity, Actor) ? Quantity : 0;
		}
	}
	if (Bag)
	{
		Bag->PlayToss(GetAvatar()->GetActorLocation());
	}
	EndChanges();
	return FQMOperationResult::FromCounts(Units, Dropped, EQMResult::NoSpace);
}

// ------------------------------------------------------------------------------------------------------------- Picking up

FQMOperationResult UQMInventoryComponent::CollectFrom(UQMInventoryComponent& Pickup, EQMAcquireReason Reason)
{
	int32 Requested = 0;
	int32 Collected = 0;
	EQMResult Failure = EQMResult::NothingToDo;
	FQMInventoryTransaction Transaction({ this, &Pickup });
	TArray<FQMItemInstance> Received;
	for (const FQMInventoryEntry& Entry : TArray<FQMInventoryEntry>(Pickup.GetEntries()))
	{
		if (Entry.Slot.Container.IsNested())
		{
			continue;
		}
		const int32 Quantity = Entry.Item.Quantity;
		Requested += Quantity;
		FQMOperationResult Result;

		const UQMFragment_Usable* Usable = Entry.Item.Definition ? Entry.Item.Definition->FindFragment<UQMFragment_Usable>() : nullptr;
		if (Usable && Usable->bUseOnPickup)
		{
			// Consumed on the spot, never stored.
			const FQMOperationResult Check = CheckUsable(Entry, FGuid());
			Result = Check.Succeeded() ? Pickup.RemoveItem(Entry.Item.Id) : FQMOperationResult(Check.Code, Quantity);
			for (int32 Unit = 0; Unit < Result.Processed; ++Unit)
			{
				ApplyUse(Entry.Item, FGuid());
			}
		}
		else
		{
			Result = Pickup.TransferItem(Entry.Item.Id, this);
		}
		Collected += Result.Processed;
		if (Result.Processed > 0)
		{
			Received.Add_GetRef(Entry.Item).Quantity = Result.Processed;
		}
		if (Result.Code != EQMResult::Success)
		{
			Failure = Result.Code == EQMResult::Partial ? EQMResult::NoSpace : Result.Code;
		}
	}
	Transaction.Commit();
	for (const FQMItemInstance& Item : Received)
	{
		NotifyReceived(Item.Definition, Item.Quantity, Reason);
	}
	return FQMOperationResult::FromCounts(Requested, Collected, Failure);
}

FQMOperationResult UQMInventoryComponent::PickUpActor(AActor* Actor)
{
	if (!HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority);
	}
	if (!Actor || Actor->IsActorBeingDestroyed() || Actor == GetOwner() || Actor == GetAvatar())
	{
		return FQMOperationResult(EQMResult::InvalidRequest);
	}
	if (AQMWorldItem* WorldItem = Cast<AQMWorldItem>(Actor))
	{
		return WorldItem->CollectInto(*this, EQMAcquireReason::PickedUp);
	}

	UQMPickupComponent* Pickup = Actor->FindComponentByClass<UQMPickupComponent>();
	if (Pickup && !Pickup->IsAvailable())
	{
		return FQMOperationResult(EQMResult::NotAccepted);
	}
	FQMItemInstance Item;
	if (Pickup)
	{
		Item = Pickup->MakeInstance();
	}
	else if (UQMItemRegistry* Registry = UQMItemRegistry::Get())
	{
		if (const UQMItemDefinition* Definition = Registry->FindItemForActor(Actor))
		{
			FRandomStream Random(FMath::Rand());
			Item = Definition->CreateInstance(1, 0, Random);
		}
	}
	if (!Item.IsValid())
	{
		// Neither the actor nor its assets have been marked.
		return FQMOperationResult(EQMResult::IncompatibleAsset);
	}
	const auto TakeFromWorld = [this, Actor, Pickup, &Item](int32 Units)
	{
		NotifyReceived(Item.Definition, Units, EQMAcquireReason::PickedUp);
		if (Pickup)
		{
			Pickup->HandlePickedUp(this, Item, Units);
		}
		else
		{
			UQMWorldSubsystem::RemoveFromWorld(*Actor);
		}
	};

	const UQMFragment_Usable* Usable = Item.Definition->FindFragment<UQMFragment_Usable>();
	if (Usable && Usable->bUseOnPickup)
	{
		// Consumed on the spot, never stored.
		FQMInventoryEntry Entry;
		Entry.Item = Item;
		const FQMOperationResult Check = CheckUsable(Entry, FGuid());
		if (!Check.Succeeded())
		{
			return Check;
		}
		TakeFromWorld(Item.Quantity);
		for (int32 Unit = 0; Unit < Item.Quantity; ++Unit)
		{
			ApplyUse(Item, FGuid());
		}
		return FQMOperationResult(EQMResult::Success, Item.Quantity, Item.Quantity);
	}
	Item.State.ActorData = QMActorSnapshot::Capture(*Actor);

	FQMInventoryTransaction Transaction({ this });
	const FQMOperationResult Result = AddInternal(Item, FQMContainerId(), true);
	if (!Result.Succeeded())
	{
		return Result;
	}

	// A chest that is picked up keeps its contents if the item has room for them. Otherwise it has to be emptied first.
	UQMInventoryComponent* ActorInventory = FindOn(Actor);
	if (ActorInventory)
	{
		ActorInventory->RollStartingLoot(this);
	}
	if (ActorInventory && !ActorInventory->IsEmpty())
	{
		const FQMContainerId Inside(QMTags::Container_Contents, Result.ItemId);
		Transaction.Enlist(ActorInventory);
		if (FindContainer(Inside))
		{
			for (const FQMInventoryEntry& Content : TArray<FQMInventoryEntry>(ActorInventory->GetEntries()))
			{
				if (!Content.Slot.Container.IsNested())
				{
					ActorInventory->TransferItem(Content.Item.Id, this, 0, Inside);
				}
			}
		}
		if (!ActorInventory->IsEmpty())
		{
			return FQMOperationResult::Fail(EQMResult::NotAccepted, LOCTEXT("PickUpNotEmpty", "It has to be empty"));
		}
	}
	Transaction.Commit();
	TakeFromWorld(Result.Processed);
	return Result;
}

void UQMInventoryComponent::NotifyReceived(UQMItemDefinition* Item, int32 Quantity, EQMAcquireReason Reason)
{
	if (!Item || Quantity <= 0 || !BelongsToPlayer())
	{
		return;
	}
	if (IsLocallyControlled())
	{
		HandleReceivedLocally(Item, Quantity, Reason);
	}
	else
	{
		OnItemReceived.Broadcast(Item, Quantity, Reason);
		ClientNotifyReceived(Item, Quantity, Reason);
	}
}

void UQMInventoryComponent::HandleReceivedLocally(UQMItemDefinition* Item, int32 Quantity, EQMAcquireReason Reason)
{
	if (Item && Reason == EQMAcquireReason::PickedUp)
	{
		PlaySoundOnAvatar(Item->PickupSound.IsNull() ? UQMSettings::Get().DefaultPickupSound : Item->PickupSound);
	}
	OnItemReceived.Broadcast(Item, Quantity, Reason);
}

void UQMInventoryComponent::PlaySoundOnAvatar(const TSoftObjectPtr<USoundBase>& Sound) const
{
	if (!Sound.IsNull() && GetNetMode() != NM_DedicatedServer)
	{
		if (USoundBase* LoadedSound = Sound.LoadSynchronous())
		{
			UGameplayStatics::PlaySoundAtLocation(this, LoadedSound, GetAvatar()->GetActorLocation());
		}
	}
}

// ------------------------------------------------------------------------------------------------------------- Item state

bool UQMInventoryComponent::ModifyItemState(const FGuid& ItemId, TFunctionRef<void(FQMItemState&)> Modify)
{
	if (!HasInventoryAuthority() || !FindEntry(ItemId))
	{
		return false;
	}
	BeginChanges();
	Modify(EditEntry(ItemId)->Item.State);
	EndChanges();
	return true;
}

FQMOperationResult UQMInventoryComponent::ModifyDurability(FGuid ItemId, float Amount)
{
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!HasInventoryAuthority() || !Entry)
	{
		return FQMOperationResult(Entry ? EQMResult::NotAuthority : EQMResult::ItemNotFound);
	}
	if (!Entry->Item.State.HasStat(QMTags::Stat_MaxDurability))
	{
		return FQMOperationResult(EQMResult::NotAccepted);
	}
	const float Maximum = Entry->Item.State.GetStat(QMTags::Stat_MaxDurability);
	const float Before = Entry->Item.State.GetStat(QMTags::Stat_Durability, Maximum);
	const float After = FMath::Clamp(Before + Amount, 0.f, Maximum);
	if (After == Before)
	{
		return FQMOperationResult(EQMResult::NothingToDo);
	}

	BeginChanges();
	EditEntry(ItemId)->Item.State.SetStat(QMTags::Stat_Durability, After);
	if (After <= 0.f)
	{
		BreakItem(ItemId);
	}
	EndChanges();
	return FQMOperationResult(EQMResult::Success, 1, 1);
}

void UQMInventoryComponent::BreakItem(const FGuid& ItemId)
{
	const FQMInventoryEntry Broken = *FindEntry(ItemId);
	const UQMFragment_Durability* Durability = Broken.Item.Definition->FindFragment<UQMFragment_Durability>();
	const EQMBreakBehavior Behavior = Durability ? Durability->WhenBroken : EQMBreakBehavior::KeepBroken;
	if (Behavior != EQMBreakBehavior::KeepBroken)
	{
		// Whatever was mounted on the item or stored in it survives.
		for (const FGuid& Content : GetItemIdsInside(ItemId))
		{
			const FQMItemInstance Item = FindEntry(Content)->Item;
			EQMResult Limit = EQMResult::NoSpace;
			const int32 Moved = TransferUnits(*this, Content, Item.Quantity, GetAutoPlaceContainers(Item), Limit);
			if (Moved < Item.Quantity)
			{
				MoveToOverflow(Content);
			}
		}
		RemoveItem(ItemId);
		if (Behavior == EQMBreakBehavior::Replace && Durability->BrokenItem)
		{
			FRandomStream Random(FMath::Rand());
			AddInternal(Durability->BrokenItem->CreateInstance(Broken.Item.Quantity, Broken.Item.State.Level, Random), FQMContainerId(), true);
		}
	}
	NotifyLost(Broken.Item, false);
}

void UQMInventoryComponent::NotifyLost(const FQMItemInstance& Item, bool bSpoiled)
{
	const TWeakObjectPtr<UQMInventoryComponent> WeakThis(this);
	(bSpoiled ? OnItemSpoiled : OnItemBroken).Broadcast(this, Item, Item.Quantity);
	if (WeakThis.IsValid() && BelongsToPlayer() && !IsLocallyControlled())
	{
		ClientNotifyLost(Item.Definition, Item.Quantity, bSpoiled);
	}
}

void UQMInventoryComponent::DamageEquipment(float Amount)
{
	if (HasInventoryAuthority())
	{
		BeginChanges();
		for (const FQMInventoryEntry& Entry : GetEquippedItems())
		{
			if (!Entry.Item.IsBroken())
			{
				ModifyDurability(Entry.Item.Id, -FMath::Abs(Amount));
			}
		}
		EndChanges();
	}
}

TArray<FQMItemQuantity> UQMInventoryComponent::GetRepairCost(FGuid ItemId) const
{
	TArray<FQMItemQuantity> Cost;
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	const UQMFragment_Durability* Durability = Entry && Entry->Item.Definition ? Entry->Item.Definition->FindFragment<UQMFragment_Durability>() : nullptr;
	const float Missing = Entry ? 1.f - Entry->Item.GetDurabilityFraction() : 0.f;
	if (Durability && Missing > 0.f)
	{
		for (const FQMItemQuantity& Material : Durability->RepairCost)
		{
			if (Material.Item)
			{
				Cost.Emplace(Material.Item, FMath::Max(1, FMath::CeilToInt32(Material.Quantity * Missing - UE_KINDA_SMALL_NUMBER)));
			}
		}
	}
	return Cost;
}

FQMOperationResult UQMInventoryComponent::RepairItem(FGuid ItemId)
{
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!HasInventoryAuthority() || !Entry)
	{
		return FQMOperationResult(Entry ? EQMResult::NotAuthority : EQMResult::ItemNotFound, 1);
	}
	const UQMFragment_Durability* Durability = Entry->Item.Definition->FindFragment<UQMFragment_Durability>();
	if (!Durability || Durability->RepairCost.Num() == 0)
	{
		return FQMOperationResult(EQMResult::NotAccepted, 1);
	}
	const TArray<FQMItemQuantity> Cost = GetRepairCost(ItemId);
	if (Cost.Num() == 0)
	{
		return FQMOperationResult(EQMResult::NothingToDo, 1);
	}

	FQMInventoryTransaction Transaction({ this });
	for (const FQMItemQuantity& Material : Cost)
	{
		if (!ConsumeItem(Material.Item, Material.Quantity).Succeeded())
		{
			return FQMOperationResult(EQMResult::NotEnoughItems, 1);
		}
	}
	FQMInventoryEntry* Repaired = EditEntry(ItemId);
	if (!Repaired)
	{
		// The item itself was used up as material.
		return FQMOperationResult(EQMResult::NotEnoughItems, 1);
	}
	FQMItemState& State = Repaired->Item.State;
	const float Maximum = State.GetStat(QMTags::Stat_MaxDurability);
	const float Restored = Maximum - State.GetStat(QMTags::Stat_Durability);
	const float NewMaximum = FMath::Max(1.f, Maximum - Restored * Durability->MaxLossOnRepair);
	State.SetStat(QMTags::Stat_MaxDurability, NewMaximum);
	State.SetStat(QMTags::Stat_Durability, NewMaximum);
	Transaction.Commit();
	return FQMOperationResult(EQMResult::Success, 1, 1);
}

FQMOperationResult UQMInventoryComponent::SalvageItem(FGuid ItemId)
{
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!HasInventoryAuthority() || !Entry)
	{
		return FQMOperationResult(Entry ? EQMResult::NotAuthority : EQMResult::ItemNotFound, 1);
	}
	const UQMFragment_Salvage* Salvage = Entry->Item.Definition->FindFragment<UQMFragment_Salvage>();
	if (!Salvage)
	{
		return FQMOperationResult(EQMResult::NotAccepted, 1);
	}
	if (Entry->Item.HasFlag(EQMItemFlags::Locked | EQMItemFlags::Reserved | EQMItemFlags::Favorite))
	{
		return FQMOperationResult(EQMResult::ItemLocked, 1);
	}
	if (HasContents(ItemId))
	{
		return FQMOperationResult::Fail(EQMResult::NotAccepted, LOCTEXT("SalvageNotEmpty", "Take out what is inside first"));
	}

	const float Yield = Salvage->Yield * (Salvage->bScaleWithDurability ? Entry->Item.GetDurabilityFraction() : 1.f);
	FRandomStream Random(FMath::Rand());
	TArray<FQMItemQuantity> Materials;
	FQMInventoryTransaction Transaction({ this });
	RemoveItem(ItemId, 1);
	for (const FQMItemQuantity& Material : Salvage->Materials)
	{
		const int32 Quantity = FMath::RoundToInt32(Material.Quantity * Yield);
		if (Material.Item && Quantity > 0)
		{
			const FQMOperationResult Added = AddInternal(Material.Item->CreateInstance(Quantity, 0, Random), FQMContainerId(), true);
			if (Added.Code != EQMResult::Success)
			{
				return FQMOperationResult(Added.Code == EQMResult::Partial ? EQMResult::NoSpace : Added.Code, 1);
			}
			Materials.Emplace(Material.Item, Quantity);
		}
	}
	Transaction.Commit();
	for (const FQMItemQuantity& Material : Materials)
	{
		NotifyReceived(Material.Item, Material.Quantity, EQMAcquireReason::Crafted);
	}
	return FQMOperationResult(EQMResult::Success, 1, 1);
}

FQMOperationResult UQMInventoryComponent::DestroyItem(FGuid ItemId, int32 Quantity)
{
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!Entry)
	{
		return FQMOperationResult(EQMResult::ItemNotFound, Quantity);
	}
	TArray<FGuid> Tree;
	CollectTree(ItemId, Tree);
	for (const FGuid& Id : Tree)
	{
		const FQMItemInstance& Item = FindEntry(Id)->Item;
		if (!Item.Definition->bCanDestroy || Item.HasFlag(EQMItemFlags::Locked | EQMItemFlags::Reserved | EQMItemFlags::Favorite))
		{
			return FQMOperationResult(EQMResult::ItemLocked, Quantity);
		}
	}
	return RemoveItem(ItemId, Quantity);
}

FQMOperationResult UQMInventoryComponent::SetItemFlag(FGuid ItemId, EQMItemFlags Flag, bool bSet)
{
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!HasInventoryAuthority() || !Entry)
	{
		return FQMOperationResult(Entry ? EQMResult::NotAuthority : EQMResult::ItemNotFound);
	}
	FQMItemInstance Changed = Entry->Item;
	Changed.SetFlag(Flag, bSet);
	if (bSet && Flag == EQMItemFlags::Junk)
	{
		// Nobody wants to sell their favorites by accident.
		Changed.SetFlag(EQMItemFlags::Favorite | EQMItemFlags::Locked, false);
	}
	else if (bSet && EnumHasAnyFlags(Flag, EQMItemFlags::Favorite | EQMItemFlags::Locked))
	{
		Changed.SetFlag(EQMItemFlags::Junk, false);
	}
	if (Changed.Flags == Entry->Item.Flags)
	{
		return FQMOperationResult(EQMResult::NothingToDo);
	}
	BeginChanges();
	EditEntry(ItemId)->Item.Flags = Changed.Flags;
	EndChanges();
	return FQMOperationResult(EQMResult::Success, 1, 1);
}

bool UQMInventoryComponent::LearnRecipe(UQMRecipe* Recipe)
{
	if (!HasInventoryAuthority() || !Recipe || KnowsRecipe(Recipe))
	{
		return false;
	}
	LearnedRecipes.Add(Recipe);
	OnRecipeLearned.Broadcast(this, Recipe);
	OnInventoryChanged.Broadcast(this);
	if (BelongsToPlayer() && !IsLocallyControlled())
	{
		ClientNotifyRecipeLearned(Recipe);
		GetOwner()->ForceNetUpdate();
	}
	return true;
}

void UQMInventoryComponent::ClientNotifyRecipeLearned_Implementation(UQMRecipe* Recipe)
{
	if (Recipe)
	{
		OnRecipeLearned.Broadcast(this, Recipe);
	}
}

bool UQMInventoryComponent::KnowsRecipe(const UQMRecipe* Recipe) const
{
	return Recipe && (Recipe->bKnownFromStart || LearnedRecipes.Contains(Recipe));
}

TArray<UQMRecipe*> UQMInventoryComponent::GetLearnedRecipes() const
{
	TArray<UQMRecipe*> Result;
	for (const TObjectPtr<UQMRecipe>& Recipe : LearnedRecipes)
	{
		Result.Add(Recipe);
	}
	return Result;
}

FQMOperationResult UQMInventoryComponent::InviteToTrade(UQMInventoryComponent* OtherPlayer)
{
	return OtherPlayer ? AQMTradeSession::Invite(*this, *OtherPlayer) : FQMOperationResult(EQMResult::InvalidRequest);
}

AQMTradeSession* UQMInventoryComponent::GetActiveTrade() const
{
	return ActiveTrade.Get();
}

void UQMInventoryComponent::SetReserved(const FGuid& ItemId, bool bReserved)
{
	SetItemFlag(ItemId, EQMItemFlags::Reserved, bReserved);
}

FQMOperationResult UQMInventoryComponent::RenameItem(FGuid ItemId, const FString& NewName)
{
	FString CleanName;
	for (const TCHAR Character : NewName.TrimStartAndEnd().Left(32))
	{
		if (Character >= 32 && Character != 127)
		{
			CleanName.AppendChar(Character);
		}
	}
	const bool bRenamed = ModifyItemState(ItemId, [&CleanName](FQMItemState& State) { State.CustomName = CleanName; });
	return FQMOperationResult(bRenamed ? EQMResult::Success : (HasInventoryAuthority() ? EQMResult::ItemNotFound : EQMResult::NotAuthority), 1, bRenamed ? 1 : 0);
}

FQMOperationResult UQMInventoryComponent::SetItemStat(FGuid ItemId, FGameplayTag Stat, float Value)
{
	const bool bChanged = ModifyItemState(ItemId, [&Stat, Value](FQMItemState& State) { State.SetStat(Stat, Value); });
	return FQMOperationResult(bChanged ? EQMResult::Success : (HasInventoryAuthority() ? EQMResult::ItemNotFound : EQMResult::NotAuthority), 1, bChanged ? 1 : 0);
}

FQMOperationResult UQMInventoryComponent::SetItemCustomValue(FGuid ItemId, FName Key, const FString& Value)
{
	const bool bChanged = ModifyItemState(ItemId, [Key, &Value](FQMItemState& State) { State.SetCustomValue(Key, Value); });
	return FQMOperationResult(bChanged ? EQMResult::Success : (HasInventoryAuthority() ? EQMResult::ItemNotFound : EQMResult::NotAuthority), 1, bChanged ? 1 : 0);
}

// ------------------------------------------------------------------------------------------------------------ Quick slots

FQMOperationResult UQMInventoryComponent::AssignQuickSlot(int32 SlotIndex, FGuid ItemId)
{
	if (!HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority);
	}
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!QuickSlots.IsValidIndex(SlotIndex) || (ItemId.IsValid() && !Entry))
	{
		return FQMOperationResult(Entry || !ItemId.IsValid() ? EQMResult::InvalidSlot : EQMResult::ItemNotFound);
	}
	if (Entry && !Entry->Item.Definition->FindFragment<UQMFragment_Usable>() && !Entry->Item.Definition->FindFragment<UQMFragment_Equippable>())
	{
		return FQMOperationResult(EQMResult::NotAccepted);
	}
	if (Entry)
	{
		// One item, one slot. Assigning it again moves it.
		for (FQMQuickSlot& Slot : QuickSlots)
		{
			if (Slot.ItemId == ItemId)
			{
				Slot = FQMQuickSlot();
			}
		}
	}
	QuickSlots[SlotIndex].ItemId = Entry ? ItemId : FGuid();
	QuickSlots[SlotIndex].Definition = Entry ? Entry->Item.Definition : nullptr;
	OnQuickSlotsChanged.Broadcast(this);
	return FQMOperationResult(EQMResult::Success, 1, 1);
}

FQMOperationResult UQMInventoryComponent::UseQuickSlot(int32 SlotIndex)
{
	if (!QuickSlots.IsValidIndex(SlotIndex))
	{
		return FQMOperationResult(EQMResult::InvalidSlot);
	}
	const FGuid ItemId = QuickSlots[SlotIndex].ItemId;
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!Entry)
	{
		return FQMOperationResult(EQMResult::ItemNotFound);
	}
	if (Entry->Item.Definition->FindFragment<UQMFragment_Usable>())
	{
		return UseItem(ItemId);
	}
	return IsEquipped(ItemId) ? UnequipItem(ItemId) : EquipItem(ItemId);
}

#undef LOCTEXT_NAMESPACE
