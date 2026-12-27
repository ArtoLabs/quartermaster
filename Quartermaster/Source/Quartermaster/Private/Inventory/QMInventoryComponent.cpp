// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Inventory/QMInventoryComponent.h"

#include "Crafting/QMRecipe.h"
#include "Engine/ChildConnection.h"
#include "Engine/LocalPlayer.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "Equipment/QMEquipmentVisualsComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Inventory/QMContainerRule.h"
#include "Inventory/QMInventoryProfile.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "Items/QMItemRegistry.h"
#include "Items/QMItemSet.h"
#include "Net/UnrealNetwork.h"
#include "QMSettings.h"
#include "QuartermasterModule.h"
#include "TimerManager.h"
#include "Trade/QMTradeSession.h"
#include "Trade/QMVendorComponent.h"
#include "World/QMInteractable.h"
#include "World/QMInteractorComponent.h"
#include "World/QMWorldItem.h"
#include "World/QMWorldSubsystem.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

const UQMInventoryComponent* UQMInventoryComponent::ActingUser = nullptr;

namespace
{
	/** Items that no longer fit are kept here. Players can take them out but not put anything in. */
	const FQMContainerConfig& GetOverflowConfig()
	{
		static const FQMContainerConfig Config = []
		{
			FQMContainerConfig Overflow = FQMContainerConfig::MakeList(QMTags::Container_Overflow, LOCTEXT("ContainerOverflow", "Overflow"));
			Overflow.bAllowInsert = false;
			Overflow.AutoPlacePriority = -1;
			return Overflow;
		}();
		return Config;
	}

	const UNetConnection* GetRootConnection(const UNetConnection* Connection)
	{
		const UChildConnection* Child = Cast<UChildConnection>(Connection);
		return Child ? Child->Parent.Get() : Connection;
	}
}

UQMInventoryComponent::UQMInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	bWantsInitializeComponent = true;
	SetIsReplicatedByDefault(true);
}

UQMInventoryComponent* UQMInventoryComponent::FindOn(const AActor* Actor)
{
	TInlineComponentArray<UQMInventoryComponent*> Candidates;
	if (Actor)
	{
		Actor->GetComponents(Candidates);
	}
	UQMInventoryComponent** Found = Candidates.FindByPredicate([](const UQMInventoryComponent* Candidate) { return !Cast<UQMVendorComponent>(Candidate->ScreenSubject); });
	return Found ? *Found : nullptr;
}

// -------------------------------------------------------------------------------------------------------------- Lifecycle

void UQMInventoryComponent::OnRegister()
{
	Super::OnRegister();
	Items.Owner = this;
}

void UQMInventoryComponent::InitializeComponent()
{
	Super::InitializeComponent();

	// Done before BeginPlay, so that other actors can already add items in their own BeginPlay.
	ActiveLayout = ResolveLayout();
	QuickSlots.SetNum(ActiveLayout.QuickSlotCount);
	InvalidateCaches();
}

void UQMInventoryComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (HasInventoryAuthority())
	{
		if (GetNetMode() != NM_Standalone && !Owner->GetIsReplicated())
		{
			// Clients could not see the contents otherwise.
			Owner->SetReplicates(true);
		}
		if (const APawn* Pawn = Cast<APawn>(Owner))
		{
			// When a level starts, players usually control their characters before anything begins play.
			bOwnerControlled = Pawn->GetController() != nullptr;
			RememberPlayer();
		}
	}
	if (APawn* Pawn = Cast<APawn>(Owner))
	{
		Pawn->ReceiveControllerChangedDelegate.AddUniqueDynamic(this, &UQMInventoryComponent::HandleControllerChanged);
	}

	if (UQMWorldSubsystem* Subsystem = UQMWorldSubsystem::Get(this))
	{
		Subsystem->RegisterInventory(*this);
	}
	if (HasInventoryAuthority() && !bContentsInitialized)
	{
		bContentsInitialized = true;
		AddStartingContents();
	}
	if (UQMWorldSubsystem* Subsystem = UQMWorldSubsystem::Get(this))
	{
		Subsystem->OnInventoryRegistered.Broadcast(this);
	}
	SetUpPlayer();
}

void UQMInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	AActor* Owner = GetOwner();
	if (APawn* Pawn = Cast<APawn>(Owner))
	{
		Pawn->ReceiveControllerChangedDelegate.RemoveDynamic(this, &UQMInventoryComponent::HandleControllerChanged);
	}

	UQMWorldSubsystem* Subsystem = UQMWorldSubsystem::Get(this);
	if (HasInventoryAuthority())
	{
		if (ActiveTrade.IsValid())
		{
			ActiveTrade->Cancel();
		}
		CloseForAll();
		for (const TWeakObjectPtr<UQMInventoryComponent>& Opened : TArray<TWeakObjectPtr<UQMInventoryComponent>>(OpenedInventories))
		{
			if (Opened.IsValid())
			{
				Opened->CloseFor(this);
			}
		}

		const UWorld* World = GetWorld();
		if (EndPlayReason == EEndPlayReason::RemovedFromWorld && bSaveContents && Subsystem)
		{
			// The level is being unloaded. The contents are given back when it is loaded again.
			Subsystem->StashInventory(GetSaveId(), *this);
		}
		else if (EndPlayReason == EEndPlayReason::Destroyed && Owner->IsActorBeingDestroyed() && World && !World->bIsTearingDown)
		{
			const bool bWasPlayer = !LastPlayerSaveId.IsNone();
			const bool bHasBody = !Owner->IsA<AController>() && !Owner->IsA<APlayerState>();
			if (bWasPlayer && Subsystem && (bPlayerLeftGame || !bHasBody || WhenOwnerDestroyed == EQMDestroyedPolicy::KeepForPlayer))
			{
				// Waits for the player's next character, or for the player to come back.
				Subsystem->StashInventory(LastPlayerSaveId, *this);
			}
			else if (WhenOwnerDestroyed != EQMDestroyedPolicy::DestroyContents && bHasBody)
			{
				DropEverything(WhenOwnerDestroyed != EQMDestroyedPolicy::DropItems);
			}
		}
	}
	if (Subsystem)
	{
		Subsystem->UnregisterInventory(*this);
	}
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ShelfLifeTimer);
		World->GetTimerManager().ClearTimer(RefillTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void UQMInventoryComponent::RememberPlayer()
{
	const FString Identity = GetPlayerIdentity();
	if (!BelongsToPlayer() || Identity.IsEmpty())
	{
		return;
	}
	bPlayerLeftGame = false;

	FString PlayerSaveId = TEXT("Player.") + Identity;
	if (!SaveId.IsNone())
	{
		PlayerSaveId += TEXT(".") + SaveId.ToString();
	}
	else if (FindOn(GetOwner()) != this)
	{
		PlayerSaveId += TEXT(".") + GetName();
	}
	const FName NewSaveId(*PlayerSaveId);
	if (const UQMWorldSubsystem* Subsystem = UQMWorldSubsystem::Get(this))
	{
		for (UQMInventoryComponent* Other : Subsystem->GetInventories())
		{
			if (Other == this || Other->LastPlayerSaveId != NewSaveId)
			{
				continue;
			}
			if (Other->GetOwner()->GetClass() != GetOwner()->GetClass())
			{
				// The player has boarded a vehicle or took over another creature. Their belongings are still with their character.
				return;
			}
			// A new character has replaced the previous one, whose remains may still be lying around.
			Other->LastPlayerSaveId = NAME_None;
		}
	}
	LastPlayerSaveId = NewSaveId;
}

void UQMInventoryComponent::HandlePlayerReady()
{
	RememberPlayer();
	UQMWorldSubsystem* Subsystem = UQMWorldSubsystem::Get(this);
	if (Subsystem && bSaveContents && BelongsToPlayer())
	{
		// Characters are created before anyone knows who will play them. This is the moment to give the player's belongings back.
		Subsystem->RestoreInventory(*this);
	}
	if (BelongsToPlayer())
	{
		// Nobody ever opens the inventory of a player.
		RollStartingLoot(this);
	}
}

void UQMInventoryComponent::HandlePlayerLeft()
{
	UQMWorldSubsystem* Subsystem = UQMWorldSubsystem::Get(this);
	if (Subsystem && !LastPlayerSaveId.IsNone())
	{
		Subsystem->StashInventory(LastPlayerSaveId, *this);
		LastPlayerSaveId = NAME_None;
		ClearInventory();
	}
}

void UQMInventoryComponent::SetUpPlayer()
{
	AActor* Owner = GetOwner();
	const bool bHasEquipment = ActiveLayout.Containers.ContainsByPredicate([](const FQMContainerConfig& Config) { return Config.bIsEquipment; });
	if (bShowEquipment && bHasEquipment && !Owner->FindComponentByClass<UQMEquipmentVisualsComponent>())
	{
		UQMEquipmentVisualsComponent* Visuals = NewObject<UQMEquipmentVisualsComponent>(Owner, NAME_None, RF_Transient);
		Visuals->SetInventory(this);
		Visuals->RegisterComponent();
	}
	if (!UQMSettings::Get().bSetUpPlayersAutomatically || !IsLocallyControlled())
	{
		return;
	}
	if (!Owner->FindComponentByClass<UQMInteractorComponent>())
	{
		UQMInteractorComponent* Interactor = NewObject<UQMInteractorComponent>(Owner, NAME_None, RF_Transient);
		Interactor->RegisterComponent();
	}
}

void UQMInventoryComponent::HandleControllerChanged(APawn* Pawn, AController* OldController, AController* NewController)
{
	if (HasInventoryAuthority())
	{
		bOwnerControlled = NewController != nullptr;
		if (!NewController && OldController && OldController->IsActorBeingDestroyed())
		{
			bPlayerLeftGame = !LastPlayerSaveId.IsNone();
		}
		if (NewController)
		{
			// Nobody may keep looking into the pockets of a character that somebody controls again.
			CloseForAll();
		}
		else
		{
			for (const TWeakObjectPtr<UQMInventoryComponent>& Opened : TArray<TWeakObjectPtr<UQMInventoryComponent>>(OpenedInventories))
			{
				if (Opened.IsValid())
				{
					Opened->CloseFor(this);
				}
			}
		}
		// Whatever the character already carried now belongs to the player.
		BeginChanges();
		for (int32 Index = 0; Index < Items.Entries.Num(); ++Index)
		{
			if (NeedsBinding(Items.Entries[Index].Item, false))
			{
				BindIfNeeded(*EditEntry(Items.Entries[Index].Item.Id), false);
			}
		}
		EndChanges();

		// The list of clients that may see the contents depends on the owner.
		Items.MarkArrayDirty();
		HandlePlayerReady();
		if (UQMWorldSubsystem* Subsystem = UQMWorldSubsystem::Get(this))
		{
			Subsystem->OnInventoryRegistered.Broadcast(this);
		}
	}
	SetUpPlayer();
	OnInventoryChanged.Broadcast(this);
}

// ------------------------------------------------------------------------------------------------------------------ Setup

FQMInventoryLayout UQMInventoryComponent::ResolveLayout() const
{
	switch (Setup)
	{
	case EQMInventorySetup::Profile:
		if (Profile)
		{
			return Profile->Layout;
		}
		UE_LOG(LogQuartermaster, Warning, TEXT("%s is set to use an inventory profile, but none is selected. Using simple storage instead."), *GetPathName());
		return FQMInventoryLayout::MakeStorageDefault(Capacity);

	case EQMInventorySetup::Custom:
		return CustomLayout;

	default:
		break;
	}

	const AActor* Owner = GetOwner();
	const bool bCharacter = Owner && (Owner->IsA<APawn>() || Owner->IsA<AController>() || Owner->IsA<APlayerState>());
	const UQMSettings& Settings = UQMSettings::Get();
	const TSoftObjectPtr<UQMInventoryProfile>& ProjectProfile = bCharacter ? Settings.PlayerProfile : Settings.StorageProfile;
	if (const UQMInventoryProfile* LoadedProfile = ProjectProfile.LoadSynchronous())
	{
		return LoadedProfile->Layout;
	}
	return bCharacter ? FQMInventoryLayout::MakePlayerDefault(GetAutomaticCapacity()) : FQMInventoryLayout::MakeStorageDefault(GetAutomaticCapacity());
}

int32 UQMInventoryComponent::GetAutomaticCapacity() const
{
	if (!bCapacityFromActorSize || !GetOwner())
	{
		return FMath::Max(1, Capacity);
	}
	const FVector Size = QMInteraction::GetBounds(GetOwner()).GetSize();
	const double Liters = Size.X * Size.Y * Size.Z / 1000.0;
	return FMath::Clamp(FMath::RoundToInt32(Liters / FMath::Max(0.1f, LitersPerSlot)), 1, 1000);
}

bool UQMInventoryComponent::CanClientsResolveLayout() const
{
	const AActor* Owner = GetOwner();
	if (Owner && Owner->IsNetStartupActor() && IsNetStartupComponent())
	{
		// Clients load the level with the same values.
		return true;
	}
	// Everything else starts out on clients with the values of its class.
	const UQMInventoryComponent* Archetype = Cast<UQMInventoryComponent>(GetArchetype());
	return Archetype && Setup == Archetype->Setup && Capacity == Archetype->Capacity && !bCapacityFromActorSize && Profile == Archetype->Profile
		&& (Setup != EQMInventorySetup::Custom || FQMInventoryLayout::StaticStruct()->CompareScriptStruct(&CustomLayout, &Archetype->CustomLayout, PPF_None));
}

void UQMInventoryComponent::RelinkContainerRules()
{
	// Rules are objects and are not sent over the network. Clients take them from their own copy of the settings.
	const FQMInventoryLayout LocalLayout = ResolveLayout();
	for (FQMContainerConfig& Config : ActiveLayout.Containers)
	{
		if (const FQMContainerConfig* LocalConfig = LocalLayout.FindContainer(Config.Tag))
		{
			Config.Rules = LocalConfig->Rules;
		}
	}
}

void UQMInventoryComponent::HandleLayoutChanged()
{
	BeginChanges();
	QuickSlots.SetNum(ActiveLayout.QuickSlotCount);
	bLayoutChangePending = true;
	InvalidateCaches();
	EndChanges();
}

void UQMInventoryComponent::SetLayout(const FQMInventoryLayout& NewLayout)
{
	if (HasInventoryAuthority())
	{
		ActiveLayout = NewLayout;
		bLayoutCustomized = true;
		HandleLayoutChanged();
	}
}

void UQMInventoryComponent::SetContainer(const FQMContainerConfig& Container)
{
	if (!HasInventoryAuthority() || !Container.Tag.IsValid())
	{
		return;
	}
	if (FQMContainerConfig* Existing = ActiveLayout.FindContainer(Container.Tag))
	{
		*Existing = Container;
	}
	else
	{
		ActiveLayout.Containers.Add(Container);
	}
	bLayoutCustomized = true;
	HandleLayoutChanged();
}

void UQMInventoryComponent::RemoveContainer(FGameplayTag ContainerTag)
{
	if (HasInventoryAuthority() && ActiveLayout.Containers.RemoveAll([&ContainerTag](const FQMContainerConfig& Config) { return Config.Tag == ContainerTag; }) > 0)
	{
		bLayoutCustomized = true;
		HandleLayoutChanged();
	}
}

void UQMInventoryComponent::SetCapacityModifier(const FQMCapacityModifier& Modifier)
{
	if (!HasInventoryAuthority())
	{
		return;
	}
	FQMCapacityModifier* Existing = CapacityModifiers.FindByPredicate([&Modifier](const FQMCapacityModifier& Candidate)
	{
		return !Candidate.SourceItem.IsValid() && Candidate.Source == Modifier.Source && Candidate.Container == Modifier.Container;
	});
	if (Existing)
	{
		*Existing = Modifier;
	}
	else
	{
		Existing = &CapacityModifiers.Add_GetRef(Modifier);
	}
	// Bonuses with a source item are managed by the inventory itself.
	Existing->SourceItem.Invalidate();
	HandleLayoutChanged();
}

void UQMInventoryComponent::RemoveCapacityModifiers(FName Source)
{
	if (HasInventoryAuthority() && CapacityModifiers.RemoveAll([Source](const FQMCapacityModifier& Modifier) { return !Modifier.SourceItem.IsValid() && Modifier.Source == Source; }) > 0)
	{
		HandleLayoutChanged();
	}
}

// ------------------------------------------------------------------------------------------------------------ Replication

void UQMInventoryComponent::PreReplication(IRepChangedPropertyTracker& ChangedPropertyTracker)
{
	Super::PreReplication(ChangedPropertyTracker);
	DOREPLIFETIME_ACTIVE_OVERRIDE_FAST(UQMInventoryComponent, ActiveLayout, bLayoutCustomized || !CanClientsResolveLayout());
}

void UQMInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UQMInventoryComponent, Items);
	DOREPLIFETIME_CONDITION(UQMInventoryComponent, ActiveLayout, COND_Custom);
	DOREPLIFETIME(UQMInventoryComponent, CapacityModifiers);
	DOREPLIFETIME_CONDITION(UQMInventoryComponent, QuickSlots, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UQMInventoryComponent, Cooldowns, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UQMInventoryComponent, LearnedRecipes, COND_OwnerOnly);
	DOREPLIFETIME(UQMInventoryComponent, UserCount);
	DOREPLIFETIME(UQMInventoryComponent, bOwnerControlled);
	DOREPLIFETIME(UQMInventoryComponent, bLocked);
	DOREPLIFETIME(UQMInventoryComponent, DisplayName);
	DOREPLIFETIME(UQMInventoryComponent, ScreenSubject);
}

EQMVisibility UQMInventoryComponent::GetVisibilityFor(const UNetConnection* Connection) const
{
	EQMReplicationMode Mode = ReplicationMode;
	if (Mode == EQMReplicationMode::Automatic)
	{
		Mode = BelongsToPlayer() ? EQMReplicationMode::OwnerOnly : EQMReplicationMode::ViewersOnly;
	}
	if (Mode == EQMReplicationMode::Everyone || !Connection || Connection->IsReplay())
	{
		return EQMVisibility::Everything;
	}

	const UNetConnection* Root = GetRootConnection(Connection);
	const AActor* Owner = GetOwner();
	if (Owner && GetRootConnection(Owner->GetNetConnection()) == Root)
	{
		return EQMVisibility::Everything;
	}
	for (const TWeakObjectPtr<UQMInventoryComponent>& User : Users)
	{
		const AActor* UserActor = User.IsValid() ? User->GetOwner() : nullptr;
		if (UserActor && GetRootConnection(UserActor->GetNetConnection()) == Root)
		{
			return EQMVisibility::Everything;
		}
	}
	return ActiveLayout.Containers.ContainsByPredicate([](const FQMContainerConfig& Config) { return Config.bIsEquipment; }) ? EQMVisibility::Equipment : EQMVisibility::Nothing;
}

bool UQMInventoryComponent::IsPubliclyVisible(const FQMInventoryEntry& Entry) const
{
	if (Entry.Slot.Container.IsNested())
	{
		return false;
	}
	const FQMContainerConfig* Config = ActiveLayout.FindContainer(Entry.Slot.Container.Tag);
	return Config && Config->bIsEquipment;
}

void UQMInventoryComponent::HandleReplicatedChange(const FQMInventoryEntry& Entry)
{
	TouchedItems.Add(Entry.Item.Id);
	InvalidateCaches();
}

void UQMInventoryComponent::HandleReplicatedRemove(const FQMInventoryEntry& Entry)
{
	RemovedEntries.Add(Entry);
	TouchedItems.Remove(Entry.Item.Id);
	InvalidateCaches();
}

void UQMInventoryComponent::HandleReplicationFinished()
{
	InvalidateCaches();
	if (ChangeDepth == 0)
	{
		FlushChanges();
	}
}

void UQMInventoryComponent::OnRep_ActiveLayout()
{
	RelinkContainerRules();
	InvalidateCaches();
	if (HasBegunPlay())
	{
		SetUpPlayer();
	}
	OnLayoutChanged.Broadcast(this);
	OnInventoryChanged.Broadcast(this);
}

void UQMInventoryComponent::OnRep_CapacityModifiers()
{
	InvalidateCaches();
	OnLayoutChanged.Broadcast(this);
	OnInventoryChanged.Broadcast(this);
}

void UQMInventoryComponent::OnRep_QuickSlots()
{
	OnQuickSlotsChanged.Broadcast(this);
}

void UQMInventoryComponent::OnRep_UserCount()
{
	HandleUsersChanged();
}

void UQMInventoryComponent::OnRep_Locked()
{
	OnLockStateChanged.Broadcast(this);
}

void UQMInventoryComponent::OnRep_LearnedRecipes()
{
	OnInventoryChanged.Broadcast(this);
}

// ---------------------------------------------------------------------------------------------------------- Basic changes

void UQMInventoryComponent::InvalidateCaches() const
{
	bIndexDirty = true;
	bWeightsDirty = true;
}

void UQMInventoryComponent::RebuildIndex() const
{
	IndexById.Reset();
	for (int32 Index = 0; Index < Items.Entries.Num(); ++Index)
	{
		IndexById.Add(Items.Entries[Index].Item.Id, Index);
	}
	bIndexDirty = false;
}

const FQMInventoryEntry* UQMInventoryComponent::FindEntry(const FGuid& ItemId) const
{
	if (bIndexDirty)
	{
		RebuildIndex();
	}
	const int32* Index = ItemId.IsValid() ? IndexById.Find(ItemId) : nullptr;
	return Index ? &Items.Entries[*Index] : nullptr;
}

FQMInventoryEntry& UQMInventoryComponent::AddEntry(FQMInventoryEntry&& Entry)
{
	if (bIndexDirty)
	{
		RebuildIndex();
	}
	check(Entry.Item.Id.IsValid() && !IndexById.Contains(Entry.Item.Id));

	const int32 Index = Items.Entries.Add(MoveTemp(Entry));
	FQMInventoryEntry& Added = Items.Entries[Index];
	Added.bReported = false;
	Added.ReportedQuantity = 0;
	Added.ReportedSlot = FQMSlotRef();
	IndexById.Add(Added.Item.Id, Index);

	// A stack that left and came back within the same operation has only moved, as far as listeners are concerned.
	const int32 RemovedIndex = RemovedEntries.IndexOfByPredicate([&Added](const FQMInventoryEntry& Candidate) { return Candidate.Item.Id == Added.Item.Id; });
	if (RemovedIndex != INDEX_NONE)
	{
		Added.bReported = RemovedEntries[RemovedIndex].bReported;
		Added.ReportedQuantity = RemovedEntries[RemovedIndex].ReportedQuantity;
		Added.ReportedSlot = RemovedEntries[RemovedIndex].ReportedSlot;
		RemovedEntries.RemoveAtSwap(RemovedIndex);
	}

	if (ActiveTransaction)
	{
		ActiveTransaction->Record(*this, FQMInventoryTransaction::EChange::Added, Added);
	}
	if (!bRehearsing)
	{
		Items.MarkItemDirty(Added);
	}
	TouchedItems.Add(Added.Item.Id);
	bWeightsDirty = true;
	return Added;
}

void UQMInventoryComponent::RemoveEntry(const FGuid& ItemId)
{
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (!Entry)
	{
		return;
	}
	if (ActiveTransaction)
	{
		ActiveTransaction->Record(*this, FQMInventoryTransaction::EChange::Removed, *Entry);
	}
	if (Entry->bReported)
	{
		RemovedEntries.Add(*Entry);
	}
	TouchedItems.Remove(ItemId);

	const int32 Index = IndexById.FindAndRemoveChecked(ItemId);
	Items.Entries.RemoveAtSwap(Index);
	if (Items.Entries.IsValidIndex(Index))
	{
		IndexById[Items.Entries[Index].Item.Id] = Index;
	}
	if (!bRehearsing)
	{
		Items.MarkArrayDirty();
	}
	bWeightsDirty = true;
}

FQMInventoryEntry* UQMInventoryComponent::EditEntry(const FGuid& ItemId)
{
	FQMInventoryEntry* Entry = const_cast<FQMInventoryEntry*>(FindEntry(ItemId));
	if (Entry)
	{
		if (ActiveTransaction)
		{
			ActiveTransaction->Record(*this, FQMInventoryTransaction::EChange::Edited, *Entry);
		}
		if (!bRehearsing)
		{
			Items.MarkItemDirty(*Entry);
		}
		TouchedItems.Add(ItemId);
		bWeightsDirty = true;
	}
	return Entry;
}

UQMInventoryComponent::FRehearsal::FRehearsal(UQMInventoryComponent& InInventory)
	: Inventory(InInventory)
	, Entries(MoveTemp(InInventory.Items.Entries))
	, TouchedItems(InInventory.TouchedItems)
	, RemovedEntries(InInventory.RemovedEntries)
	, Transaction(InInventory.ActiveTransaction)
	, AcquisitionCounter(InInventory.AcquisitionCounter)
	, bWasRehearsing(InInventory.bRehearsing)
{
	Inventory.Items.Entries = Entries;
	Inventory.ActiveTransaction = nullptr;
	Inventory.bRehearsing = true;
	Inventory.InvalidateCaches();

	// Nobody is told about anything that happens from here on.
	++Inventory.ChangeDepth;
}

UQMInventoryComponent::FRehearsal::~FRehearsal()
{
	Inventory.Items.Entries = MoveTemp(Entries);
	Inventory.TouchedItems = MoveTemp(TouchedItems);
	Inventory.RemovedEntries = MoveTemp(RemovedEntries);
	Inventory.ActiveTransaction = Transaction;
	Inventory.AcquisitionCounter = AcquisitionCounter;
	Inventory.bRehearsing = bWasRehearsing;
	Inventory.InvalidateCaches();
	--Inventory.ChangeDepth;
}

void UQMInventoryComponent::UndoChange(FQMInventoryTransaction::FRecord& Record)
{
	const FGuid ItemId = Record.Before.Item.Id;
	const auto RestoreIds = [&Record](FQMInventoryEntry& Entry)
	{
		Entry.ReplicationID = Record.ReplicationId;
		Entry.ReplicationKey = Record.ReplicationKey;
		Entry.MostRecentArrayReplicationKey = Record.ArrayReplicationKey;
	};

	switch (Record.Change)
	{
	case FQMInventoryTransaction::EChange::Added:
		if (const FQMInventoryEntry* Entry = FindEntry(ItemId))
		{
			const int32 Index = IndexById.FindAndRemoveChecked(ItemId);
			Items.Entries.RemoveAtSwap(Index);
			if (Items.Entries.IsValidIndex(Index))
			{
				IndexById[Items.Entries[Index].Item.Id] = Index;
			}
		}
		break;

	case FQMInventoryTransaction::EChange::Removed:
	{
		if (bIndexDirty)
		{
			RebuildIndex();
		}
		const int32 Index = Items.Entries.Add(MoveTemp(Record.Before));
		RestoreIds(Items.Entries[Index]);
		IndexById.Add(ItemId, Index);
		break;
	}

	case FQMInventoryTransaction::EChange::Edited:
		if (FQMInventoryEntry* Entry = const_cast<FQMInventoryEntry*>(FindEntry(ItemId)))
		{
			*Entry = MoveTemp(Record.Before);
			RestoreIds(*Entry);
		}
		break;
	}
	Items.MarkArrayDirty();
	bWeightsDirty = true;
}

void UQMInventoryComponent::BeginChanges()
{
	++ChangeDepth;
}

void UQMInventoryComponent::EndChanges()
{
	check(ChangeDepth > 0);
	if (--ChangeDepth == 0)
	{
		FlushChanges();
	}
}

void UQMInventoryComponent::FlushChanges()
{
	if (TouchedItems.Num() == 0 && RemovedEntries.Num() == 0 && !bLayoutChangePending)
	{
		return;
	}

	if (HasInventoryAuthority())
	{
		// Everything done here still belongs to the same operation. No player is asking for it, so access rules do not apply.
		++ChangeDepth;
		const FActingUserScope NoUser(nullptr);
		for (int32 Pass = 0; Pass < 4; ++Pass)
		{
			// A bonus can disappear together with an item, and items without a place can take further bonuses with them.
			const bool bBonusesChanged = RefreshItemCapacityBonuses();
			const bool bItemsDisplaced = RefreshOverflow();
			if (!bBonusesChanged && !bItemsDisplaced)
			{
				break;
			}
		}
		RefreshShelfLife();
		--ChangeDepth;

		if (AActor* Owner = GetOwner(); Owner && Owner->HasActorBegunPlay() && GetNetMode() != NM_Standalone)
		{
			Owner->ForceNetUpdate();
		}
	}

	const bool bLayoutChanged = bLayoutChangePending;
	bLayoutChangePending = false;
	TSet<FGuid> Touched = MoveTemp(TouchedItems);
	TArray<FQMInventoryEntry> Removed = MoveTemp(RemovedEntries);
	TouchedItems.Reset();
	RemovedEntries.Reset();

	if (HasInventoryAuthority())
	{
		RefreshQuickSlots();
		ScheduleRefill();
	}
	RefreshEquipment();
	RefreshEncumbrance();
	if (bLayoutChanged)
	{
		OnLayoutChanged.Broadcast(this);
	}
	BroadcastChanges(MoveTemp(Touched), MoveTemp(Removed));
}

void UQMInventoryComponent::BroadcastChanges(TSet<FGuid>&& Touched, TArray<FQMInventoryEntry>&& Removed)
{
	TArray<FQMItemChange> Changes;
	TMap<UQMItemDefinition*, int32> TotalChange;

	for (const FQMInventoryEntry& Entry : Removed)
	{
		if (!Entry.bReported || !Entry.Item.Definition || FindEntry(Entry.Item.Id))
		{
			// Either nobody knew about it, or it is a stack that a client received again under a new replication id.
			if (const FQMInventoryEntry* Current = FindEntry(Entry.Item.Id); Current && Entry.bReported && !Current->bReported)
			{
				FQMInventoryEntry* Mutable = const_cast<FQMInventoryEntry*>(Current);
				Mutable->bReported = true;
				Mutable->ReportedQuantity = Entry.ReportedQuantity;
				Mutable->ReportedSlot = Entry.ReportedSlot;
			}
			continue;
		}
		FQMItemChange& Change = Changes.AddDefaulted_GetRef();
		Change.Event = EQMItemEvent::Removed;
		Change.Entry = Entry;
		Change.QuantityDelta = -Entry.ReportedQuantity;
		Change.PreviousSlot = Entry.ReportedSlot;
		TotalChange.FindOrAdd(Entry.Item.Definition) -= Entry.ReportedQuantity;
	}

	for (const FGuid& ItemId : Touched)
	{
		FQMInventoryEntry* Entry = const_cast<FQMInventoryEntry*>(FindEntry(ItemId));
		if (!Entry || !Entry->Item.Definition)
		{
			continue;
		}
		FQMItemChange& Change = Changes.AddDefaulted_GetRef();
		Change.QuantityDelta = Entry->Item.Quantity - Entry->ReportedQuantity;
		Change.PreviousSlot = Entry->ReportedSlot;
		if (!Entry->bReported)
		{
			Change.Event = EQMItemEvent::Added;
		}
		else if (Change.QuantityDelta != 0)
		{
			Change.Event = EQMItemEvent::QuantityChanged;
		}
		else if (Entry->Slot != Entry->ReportedSlot)
		{
			Change.Event = EQMItemEvent::Moved;
		}
		else
		{
			Change.Event = EQMItemEvent::StateChanged;
		}
		TotalChange.FindOrAdd(Entry->Item.Definition) += Change.QuantityDelta;

		Entry->bReported = true;
		Entry->ReportedQuantity = Entry->Item.Quantity;
		Entry->ReportedSlot = Entry->Slot;
		Change.Entry = *Entry;
	}

	// Listeners may destroy the owner of this inventory.
	const TWeakObjectPtr<UQMInventoryComponent> WeakThis(this);
	if (OnItemChanged.IsBound())
	{
		for (const FQMItemChange& Change : Changes)
		{
			OnItemChanged.Broadcast(this, Change);
		}
	}
	for (const TPair<UQMItemDefinition*, int32>& Total : TotalChange)
	{
		if (Total.Value == 0 || !WeakThis.IsValid())
		{
			continue;
		}
		const FQMItemChange* Example = Changes.FindByPredicate([&Total](const FQMItemChange& Change) { return Change.Entry.Item.Definition == Total.Key && (Change.QuantityDelta > 0) == (Total.Value > 0); });
		if (Example)
		{
			(Total.Value > 0 ? OnItemAdded : OnItemRemoved).Broadcast(this, Example->Entry.Item, FMath::Abs(Total.Value));
		}
	}
	if (!WeakThis.IsValid())
	{
		return;
	}

	const float Weight = GetCarriedWeight();
	const float MaxWeight = GetMaxCarriedWeight();
	if (!FMath::IsNearlyEqual(Weight, LastReportedWeight) || !FMath::IsNearlyEqual(MaxWeight, LastReportedMaxWeight))
	{
		LastReportedWeight = Weight;
		LastReportedMaxWeight = MaxWeight;
		OnWeightChanged.Broadcast(this, Weight, MaxWeight);
	}
	OnInventoryChanged.Broadcast(this);
}

// ---------------------------------------------------------------------------------------------------------------- Queries

TArray<FQMInventoryEntry> UQMInventoryComponent::GetItemsInContainer(const FQMContainerId& Container) const
{
	TArray<FQMInventoryEntry> Result;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (Entry.Slot.Container == Container)
		{
			Result.Add(Entry);
		}
	}
	Result.Sort([](const FQMInventoryEntry& A, const FQMInventoryEntry& B) { return A.Slot.Index < B.Slot.Index; });
	return Result;
}

bool UQMInventoryComponent::K2_FindItem(FGuid ItemId, FQMInventoryEntry& Entry) const
{
	const FQMInventoryEntry* Found = FindEntry(ItemId);
	Entry = Found ? *Found : FQMInventoryEntry();
	return Found != nullptr;
}

const FQMInventoryEntry* UQMInventoryComponent::FindEntryAt(const FQMSlotRef& Slot) const
{
	const FQMContainerConfig* Config = FindContainer(Slot.Container);
	if (!Config || Slot.Index < 0)
	{
		return nullptr;
	}
	if (Config->Layout != EQMContainerLayout::Grid)
	{
		return Items.Entries.FindByPredicate([&Slot](const FQMInventoryEntry& Entry) { return Entry.Slot == Slot; });
	}
	const int32 Columns = FMath::Max(1, Config->Columns);
	const FIntPoint Cell(Slot.Index % Columns, Slot.Index / Columns);
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (Entry.Slot.Container == Slot.Container && Entry.Slot.Index >= 0 && Entry.Item.Definition)
		{
			const FQMFootprint Footprint = Entry.Item.Definition->GetFootprint(Entry.Rotation);
			const FIntPoint Offset = Cell - FIntPoint(Entry.Slot.Index % Columns, Entry.Slot.Index / Columns);
			if (Offset.X >= 0 && Offset.Y >= 0 && Offset.X < Footprint.Size.X && Offset.Y < Footprint.Size.Y && Footprint.Covers(Offset.X, Offset.Y))
			{
				return &Entry;
			}
		}
	}
	return nullptr;
}

bool UQMInventoryComponent::K2_GetItemAt(const FQMSlotRef& Slot, FQMInventoryEntry& Entry) const
{
	const FQMInventoryEntry* Found = FindEntryAt(Slot);
	Entry = Found ? *Found : FQMInventoryEntry();
	return Found != nullptr;
}

TArray<FQMInventoryEntry> UQMInventoryComponent::FindItems(const FQMItemQuery& Query) const
{
	return Items.Entries.FilterByPredicate([&Query](const FQMInventoryEntry& Entry) { return Query.Matches(Entry.Item); });
}

int32 UQMInventoryComponent::CountItem(const UQMItemDefinition* Item) const
{
	int64 Count = 0;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		Count += Entry.Item.Definition == Item ? Entry.Item.Quantity : 0;
	}
	return Item ? static_cast<int32>(FMath::Min<int64>(Count, MAX_int32)) : 0;
}

int32 UQMInventoryComponent::CountMatching(const FQMItemQuery& Query) const
{
	int64 Count = 0;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		Count += Query.Matches(Entry.Item) ? Entry.Item.Quantity : 0;
	}
	return static_cast<int32>(FMath::Min<int64>(Count, MAX_int32));
}

FText UQMInventoryComponent::GetInventoryName() const
{
	if (!DisplayName.IsEmpty())
	{
		return DisplayName;
	}
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FText::GetEmpty();
	}
	if (const APawn* Pawn = Cast<APawn>(GetAvatar()); Pawn && Pawn->GetPlayerState())
	{
		const FString PlayerName = Pawn->GetPlayerState()->GetPlayerName();
		return PlayerName.IsEmpty() ? LOCTEXT("GenericPlayerName", "Player") : FText::AsCultureInvariant(PlayerName);
	}
	if (UQMItemRegistry* Registry = UQMItemRegistry::Get())
	{
		if (const UQMItemDefinition* Definition = Registry->FindItemForActor(Owner); Definition && !Definition->DisplayName.IsEmpty())
		{
			return Definition->DisplayName;
		}
	}

	// Turns BP_OldChest_C into "Old Chest".
	FString Name = Owner->GetClass()->GetName();
	Name.RemoveFromEnd(TEXT("_C"));
	Name.RemoveFromStart(TEXT("BP_"));
	Name.RemoveFromStart(TEXT("B_"));
	if (Owner->GetClass()->HasAnyClassFlags(CLASS_Native))
	{
		return LOCTEXT("GenericContainerName", "Container");
	}
	return FText::FromString(FName::NameToDisplayString(Name, false));
}

// ------------------------------------------------------------------------------------------------------------- Containers

const FQMContainerConfig* UQMInventoryComponent::FindContainerOfDefinition(const UQMItemDefinition* Definition, const FGameplayTag& Tag)
{
	if (Definition)
	{
		TArray<const FQMContainerConfig*> Configs;
		for (const TObjectPtr<UQMItemFragment>& Fragment : Definition->Fragments)
		{
			if (Fragment)
			{
				Fragment->GetContainers(Configs);
			}
		}
		for (const FQMContainerConfig* Config : Configs)
		{
			if (Config->Tag == Tag)
			{
				return Config;
			}
		}
	}
	return nullptr;
}

const FQMContainerConfig* UQMInventoryComponent::FindContainer(const FQMContainerId& Container) const
{
	if (Container.IsNested())
	{
		const FQMInventoryEntry* Holder = FindEntry(Container.OwnerItem);
		return Holder ? FindContainerOfDefinition(Holder->Item.Definition, Container.Tag) : nullptr;
	}
	if (const FQMContainerConfig* Config = ActiveLayout.FindContainer(Container.Tag))
	{
		return Config;
	}
	return Container.Tag == QMTags::Container_Overflow ? &GetOverflowConfig() : nullptr;
}

bool UQMInventoryComponent::K2_GetContainer(const FQMContainerId& Container, FQMContainerConfig& Settings) const
{
	const FQMContainerConfig* Config = FindContainer(Container);
	Settings = Config ? *Config : FQMContainerConfig();
	return Config != nullptr;
}

TArray<FQMContainerId> UQMInventoryComponent::GetContainersOfItem(FGuid ItemId) const
{
	TArray<FQMContainerId> Result;
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	if (Entry && Entry->Item.Definition)
	{
		TArray<const FQMContainerConfig*> Configs;
		for (const TObjectPtr<UQMItemFragment>& Fragment : Entry->Item.Definition->Fragments)
		{
			if (Fragment)
			{
				Fragment->GetContainers(Configs);
			}
		}
		for (const FQMContainerConfig* Config : Configs)
		{
			Result.Emplace(Config->Tag, ItemId);
		}
	}
	return Result;
}

int32 UQMInventoryComponent::GetSlotBonus(const FQMContainerId& Container, bool bRows) const
{
	int32 Bonus = 0;
	if (!Container.IsNested())
	{
		for (const FQMCapacityModifier& Modifier : CapacityModifiers)
		{
			if (Modifier.Container == Container.Tag)
			{
				Bonus += bRows ? Modifier.BonusRows : Modifier.BonusSlots;
			}
		}
	}
	return Bonus;
}

int32 UQMInventoryComponent::GetSlotLimit(const FQMContainerId& Container, const FQMContainerConfig& Config) const
{
	if (Config.IsUnlimitedList())
	{
		return MAX_int32;
	}
	if (Config.Layout == EQMContainerLayout::Grid)
	{
		return FMath::Max(1, Config.Columns) * FMath::Max(0, Config.Rows + GetSlotBonus(Container, true));
	}
	return FMath::Max(0, FMath::Max(Config.SlotCount, Config.NamedSlots.Num()) + GetSlotBonus(Container, false));
}

int32 UQMInventoryComponent::GetSlotCount(const FQMContainerId& Container) const
{
	const FQMContainerConfig* Config = FindContainer(Container);
	if (!Config)
	{
		return 0;
	}
	if (!Config->IsUnlimitedList())
	{
		return GetSlotLimit(Container, *Config);
	}
	int32 Highest = INDEX_NONE;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (Entry.Slot.Container == Container)
		{
			Highest = FMath::Max(Highest, Entry.Slot.Index);
		}
	}
	return Highest + 1;
}

FIntPoint UQMInventoryComponent::GetGridSize(const FQMContainerId& Container) const
{
	const FQMContainerConfig* Config = FindContainer(Container);
	if (!Config || Config->Layout != EQMContainerLayout::Grid)
	{
		return FIntPoint::ZeroValue;
	}
	return FIntPoint(FMath::Max(1, Config->Columns), FMath::Max(0, Config->Rows + GetSlotBonus(Container, true)));
}

int32 UQMInventoryComponent::GetFreeSlotCount(const FQMContainerId& Container) const
{
	const FQMContainerConfig* Config = FindContainer(Container);
	if (!Config)
	{
		return 0;
	}
	const int32 Limit = GetSlotLimit(Container, *Config);
	int32 Used = 0;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (Entry.Slot.Container == Container)
		{
			Used += Config->Layout == EQMContainerLayout::Grid && Entry.Item.Definition ? Entry.Item.Definition->GetFootprint(Entry.Rotation).GetCellCount() : 1;
		}
	}
	return FMath::Max(0, Limit - Used);
}

void UQMInventoryComponent::RebuildWeights() const
{
	WeightByContainer.Reset();
	VolumeByContainer.Reset();
	WeightByItem.Reset();
	CachedCarriedWeight = 0.f;
	bWeightsDirty = false;

	// Contents of bags have to be added up before the bags themselves.
	TMultiMap<FGuid, const FQMInventoryEntry*> Contents;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (Entry.Slot.Container.IsNested())
		{
			Contents.Add(Entry.Slot.Container.OwnerItem, &Entry);
		}
	}
	const TFunction<float(const FQMInventoryEntry&, int32)> AddUp = [this, &Contents, &AddUp](const FQMInventoryEntry& Entry, int32 Depth) -> float
	{
		float Weight = Entry.Item.GetStackWeight();
		if (Depth < 32 && Contents.Contains(Entry.Item.Id))
		{
			TArray<const FQMInventoryEntry*> Children;
			Contents.MultiFind(Entry.Item.Id, Children);
			for (const FQMInventoryEntry* Child : Children)
			{
				const FQMContainerConfig* Config = FindContainerOfDefinition(Entry.Item.Definition, Child->Slot.Container.Tag);
				Weight += AddUp(*Child, Depth + 1) * (Config ? Config->WeightMultiplier : 1.f);
			}
		}
		WeightByItem.Add(Entry.Item.Id, Weight);
		WeightByContainer.FindOrAdd(Entry.Slot.Container) += Weight;
		VolumeByContainer.FindOrAdd(Entry.Slot.Container) += Entry.Item.GetStackVolume();
		return Weight;
	};
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (Entry.Slot.Container.IsNested())
		{
			continue;
		}
		const float Weight = AddUp(Entry, 0);

		// While items are being swapped, some of them are in no container for a moment.
		if (const FQMContainerConfig* Config = FindContainer(Entry.Slot.Container))
		{
			CachedCarriedWeight += Weight * Config->WeightMultiplier;
		}
	}
}

float UQMInventoryComponent::GetContainerWeight(const FQMContainerId& Container) const
{
	if (bWeightsDirty)
	{
		RebuildWeights();
	}
	return WeightByContainer.FindRef(Container);
}

float UQMInventoryComponent::GetContainerVolume(const FQMContainerId& Container) const
{
	if (bWeightsDirty)
	{
		RebuildWeights();
	}
	return VolumeByContainer.FindRef(Container);
}

float UQMInventoryComponent::GetTotalItemWeight(FGuid ItemId) const
{
	if (bWeightsDirty)
	{
		RebuildWeights();
	}
	return WeightByItem.FindRef(ItemId);
}

float UQMInventoryComponent::GetContentsWeight(const FGuid& ItemId) const
{
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	return Entry ? FMath::Max(0.f, GetTotalItemWeight(ItemId) - Entry->Item.GetStackWeight()) : 0.f;
}

float UQMInventoryComponent::GetCarriedWeight() const
{
	if (bWeightsDirty)
	{
		RebuildWeights();
	}
	return CachedCarriedWeight;
}

float UQMInventoryComponent::GetMaxContainerWeight(const FQMContainerId& Container) const
{
	const FQMContainerConfig* Config = FindContainer(Container);
	if (!Config || Config->MaxWeight <= 0.f)
	{
		return 0.f;
	}
	float Limit = Config->MaxWeight;
	if (!Container.IsNested())
	{
		for (const FQMCapacityModifier& Modifier : CapacityModifiers)
		{
			Limit += Modifier.Container == Container.Tag ? Modifier.BonusContainerWeight : 0.f;
		}
	}
	return FMath::Max(0.01f, Limit);
}

float UQMInventoryComponent::GetMaxCarriedWeight() const
{
	if (ActiveLayout.MaxCarryWeight <= 0.f)
	{
		return 0.f;
	}
	float Limit = ActiveLayout.MaxCarryWeight;
	for (const FQMCapacityModifier& Modifier : CapacityModifiers)
	{
		Limit += Modifier.BonusCarryWeight;
	}
	return FMath::Max(0.01f, Limit);
}

int32 UQMInventoryComponent::GetMaxStackSize(const FQMContainerId& Container, const UQMItemDefinition* Item) const
{
	const int32 ItemMaximum = Item ? Item->GetMaxStackSize() : 1;
	const FQMContainerConfig* Config = FindContainer(Container);
	if (ItemMaximum <= 1 || !Config)
	{
		// Items with individual data never stack, whatever the container says.
		return ItemMaximum;
	}
	if (Config->StackSizeOverride > 0)
	{
		return Config->StackSizeOverride;
	}
	return static_cast<int32>(FMath::Clamp(FMath::CeilToDouble(static_cast<double>(ItemMaximum) * Config->StackSizeMultiplier), 1.0, static_cast<double>(MAX_int32)));
}

const FQMSlotDefinition* UQMInventoryComponent::FindSlotDefinition(const FQMSlotRef& Slot) const
{
	const FQMContainerConfig* Config = FindContainer(Slot.Container);
	return Config && Config->NamedSlots.IsValidIndex(Slot.Index) ? &Config->NamedSlots[Slot.Index] : nullptr;
}

bool UQMInventoryComponent::IsInside(const FGuid& ItemId, const FGuid& PossibleBag) const
{
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	for (int32 Depth = 0; Entry && Entry->Slot.Container.IsNested() && Depth < 32; ++Depth)
	{
		if (Entry->Slot.Container.OwnerItem == PossibleBag)
		{
			return true;
		}
		Entry = FindEntry(Entry->Slot.Container.OwnerItem);
	}
	return false;
}

// -------------------------------------------------------------------------------------------------------------- Equipment

TArray<FQMInventoryEntry> UQMInventoryComponent::GetEquippedItems() const
{
	return Items.Entries.FilterByPredicate([this](const FQMInventoryEntry& Entry) { return IsPubliclyVisible(Entry); });
}

const FQMInventoryEntry* UQMInventoryComponent::FindEquippedEntry(const FGameplayTag& SlotTag) const
{
	const FQMInventoryEntry* Result = nullptr;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (IsPubliclyVisible(Entry) && (!Result || Entry.Slot.Index < Result->Slot.Index))
		{
			const FQMSlotDefinition* Slot = FindSlotDefinition(Entry.Slot);
			if (Slot && Slot->SlotTag.MatchesTag(SlotTag))
			{
				Result = &Entry;
			}
		}
	}
	return Result;
}

bool UQMInventoryComponent::K2_GetEquippedItem(FGameplayTag SlotTag, FQMInventoryEntry& Entry) const
{
	const FQMInventoryEntry* Found = FindEquippedEntry(SlotTag);
	Entry = Found ? *Found : FQMInventoryEntry();
	return Found != nullptr;
}

bool UQMInventoryComponent::IsEquipped(FGuid ItemId) const
{
	const FQMInventoryEntry* Entry = FindEntry(ItemId);
	return Entry && IsPubliclyVisible(*Entry);
}

int32 UQMInventoryComponent::CountSetPieces(const UQMItemSet* Set) const
{
	// Two copies of the same ring count as one piece.
	TSet<const UQMItemDefinition*> Pieces;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (Set && IsPubliclyVisible(Entry) && Entry.Item.Definition && !Entry.Item.IsBroken())
		{
			const UQMFragment_SetPiece* Piece = Entry.Item.Definition->FindFragment<UQMFragment_SetPiece>();
			if (Piece && Piece->Set == Set)
			{
				Pieces.Add(Entry.Item.Definition);
			}
		}
	}
	return Pieces.Num();
}

void UQMInventoryComponent::GetEquipmentModifiers(TArray<FQMStatModifier>& OutModifiers) const
{
	TSet<const UQMItemSet*> Sets;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (!Entry.Item.Definition)
		{
			continue;
		}
		if (IsPubliclyVisible(Entry))
		{
			Entry.Item.GetStatModifiers(OutModifiers);
			if (const UQMFragment_SetPiece* Piece = Entry.Item.Definition->FindFragment<UQMFragment_SetPiece>(); Piece && Piece->Set)
			{
				Sets.Add(Piece->Set);
			}
		}
		else if (Entry.Slot.Container.Tag == QMTags::Container_Sockets)
		{
			// Mounted items work as long as everything they are mounted on is equipped and intact.
			const FQMInventoryEntry* Holder = FindEntry(Entry.Slot.Container.OwnerItem);
			while (Holder && !Holder->Item.IsBroken() && Holder->Slot.Container.Tag == QMTags::Container_Sockets)
			{
				Holder = FindEntry(Holder->Slot.Container.OwnerItem);
			}
			if (Holder && !Holder->Item.IsBroken() && IsPubliclyVisible(*Holder))
			{
				Entry.Item.GetStatModifiers(OutModifiers);
			}
		}
	}
	for (const UQMItemSet* Set : Sets)
	{
		const int32 Pieces = CountSetPieces(Set);
		for (const FQMSetBonus& Bonus : Set->Bonuses)
		{
			if (Pieces >= Bonus.RequiredPieces)
			{
				OutModifiers.Append(Bonus.Modifiers);
			}
		}
	}
}

float UQMInventoryComponent::GetModifiedStat(FGameplayTag Stat, float BaseValue) const
{
	TArray<FQMStatModifier> Modifiers;
	GetEquipmentModifiers(Modifiers);

	float Added = 0.f;
	float Percent = 0.f;
	float Factor = 1.f;
	for (const FQMStatModifier& Modifier : Modifiers)
	{
		if (Modifier.Stat == Stat)
		{
			switch (Modifier.Operation)
			{
			case EQMModifierOp::Add: Added += Modifier.Value; break;
			case EQMModifierOp::Percent: Percent += Modifier.Value; break;
			case EQMModifierOp::Multiply: Factor *= Modifier.Value; break;
			}
		}
	}
	return (BaseValue + Added) * (1.f + Percent) * Factor;
}

FGameplayTagContainer UQMInventoryComponent::GetEquipmentTags() const
{
	FGameplayTagContainer Result;
	TSet<const UQMItemSet*> Sets;
	for (const FQMInventoryEntry& Entry : Items.Entries)
	{
		if (IsPubliclyVisible(Entry) && Entry.Item.Definition && !Entry.Item.IsBroken())
		{
			if (const UQMFragment_Equippable* Equippable = Entry.Item.Definition->FindFragment<UQMFragment_Equippable>())
			{
				Result.AppendTags(Equippable->GrantedTags);
			}
			if (const UQMFragment_SetPiece* Piece = Entry.Item.Definition->FindFragment<UQMFragment_SetPiece>(); Piece && Piece->Set)
			{
				Sets.Add(Piece->Set);
			}
		}
	}
	for (const UQMItemSet* Set : Sets)
	{
		const int32 Pieces = CountSetPieces(Set);
		for (const FQMSetBonus& Bonus : Set->Bonuses)
		{
			if (Pieces >= Bonus.RequiredPieces)
			{
				Result.AppendTags(Bonus.GrantedTags);
			}
		}
	}
	return Result;
}

// ------------------------------------------------------------------------------------------------------ Owner and identity

bool UQMInventoryComponent::HasInventoryAuthority() const
{
	// Actors that do not replicate have authority on every machine, so the net mode has to be checked as well.
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority() && GetNetMode() != NM_Client;
}

bool UQMInventoryComponent::BelongsToPlayer() const
{
	const AActor* Owner = GetOwner();
	if (const APawn* Pawn = Cast<APawn>(Owner))
	{
		return Pawn->IsPlayerControlled() || Cast<APlayerController>(Pawn->GetController()) != nullptr;
	}
	if (const APlayerState* PlayerState = Cast<APlayerState>(Owner))
	{
		return !PlayerState->IsABot();
	}
	return Owner && Owner->IsA<APlayerController>();
}

AActor* UQMInventoryComponent::GetAvatar() const
{
	AActor* Owner = GetOwner();
	APawn* Pawn = nullptr;
	if (const AController* Controller = Cast<AController>(Owner))
	{
		Pawn = Controller->GetPawn();
	}
	else if (const APlayerState* PlayerState = Cast<APlayerState>(Owner))
	{
		Pawn = PlayerState->GetPawn();
	}
	return Pawn ? Pawn : Owner;
}

APlayerController* UQMInventoryComponent::GetPlayerController() const
{
	AActor* Owner = GetOwner();
	if (APlayerController* Controller = Cast<APlayerController>(Owner))
	{
		return Controller;
	}
	if (const APlayerState* PlayerState = Cast<APlayerState>(Owner))
	{
		return PlayerState->GetPlayerController();
	}
	const APawn* Pawn = Cast<APawn>(Owner);
	return Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
}

bool UQMInventoryComponent::IsLocallyControlled() const
{
	// Since UE 5.8, the engine does not call a controller local before its player has been attached, which happens after BeginPlay.
	// Without a network there is nobody else it could belong to. Messages to the "client" would arrive right here.
	const APlayerController* Controller = GetPlayerController();
	return Controller && (Controller->IsLocalController() || Controller->GetNetMode() == NM_Standalone);
}

FString UQMInventoryComponent::GetPlayerIdentity() const
{
	const APlayerController* Controller = GetPlayerController();
	if (IsLocallyControlled())
	{
		// The same name whether the game runs in single player or hosts a session.
		const ULocalPlayer* LocalPlayer = Controller->GetLocalPlayer();
		return FString::Printf(TEXT("LocalPlayer%d"), LocalPlayer ? FMath::Max(0, LocalPlayer->GetIndexInGameInstance()) : 0);
	}
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerState* PlayerState = Controller ? ToRawPtr(Controller->PlayerState) : (Pawn ? Pawn->GetPlayerState() : Cast<APlayerState>(GetOwner()));
	if (!PlayerState || PlayerState->IsABot())
	{
		return FString();
	}
	return PlayerState->GetUniqueId().IsValid() ? PlayerState->GetUniqueId().ToString() : PlayerState->GetPlayerName();
}

FName UQMInventoryComponent::GetSaveId() const
{
	if (!LastPlayerSaveId.IsNone())
	{
		return LastPlayerSaveId;
	}
	if (!SaveId.IsNone())
	{
		return SaveId;
	}
	// Actors that were spawned during the game have arbitrary names, so nobody could tell which one the contents belong to.
	const AActor* Owner = GetOwner();
	return Owner && UQMWorldSubsystem::IsPartOfLevel(*Owner) ? FName(*(UQMWorldSubsystem::GetStableName(*Owner).ToString() + TEXT(".") + GetName())) : NAME_None;
}

double UQMInventoryComponent::GetServerTime() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

float UQMInventoryComponent::GetAccessDistance() const
{
	return AccessDistance > 0.f ? AccessDistance : UQMSettings::Get().AccessDistance;
}

float UQMInventoryComponent::GetDistanceBetween(const AActor* From, const AActor* To)
{
	if (!From || !To)
	{
		return UE_BIG_NUMBER;
	}
	const FBox Target = QMInteraction::GetBounds(To);
	const FVector Location = From->GetActorLocation();
	return static_cast<float>(Target.IsValid ? FMath::Sqrt(Target.ComputeSquaredDistanceToPoint(Location)) : FVector::Dist(Location, To->GetActorLocation()));
}

float UQMInventoryComponent::GetDistanceTo(const UQMInventoryComponent* User) const
{
	return User ? GetDistanceBetween(User->GetAvatar(), GetAvatar()) : UE_BIG_NUMBER;
}

#undef LOCTEXT_NAMESPACE
