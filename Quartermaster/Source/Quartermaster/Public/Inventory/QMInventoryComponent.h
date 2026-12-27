// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Components/ActorComponent.h"
#include "Inventory/QMContainerTypes.h"
#include "Inventory/QMInventoryList.h"
#include "Inventory/QMInventoryRequest.h"
#include "Inventory/QMInventoryTransaction.h"
#include "Inventory/QMItemQuery.h"
#include "Save/QMSaveTypes.h"
#include "QMInventoryComponent.generated.h"

class APawn;
class APlayerController;
class AQMTradeSession;
class FQMSpaceMap;
class UQMCraftingComponent;
class UQMInventoryComponent;
class UQMInventoryProfile;
class UQMItemCondition;
class UQMLootTable;
class UQMRecipe;
class UQMVendorComponent;
struct FQMFootprint;

/** Where an inventory gets its containers from. */
UENUM(BlueprintType)
enum class EQMInventorySetup : uint8
{
	/** Pawns get a full character inventory with equipment and wallet, everything else gets simple storage. */
	Automatic,
	/** Uses the containers of a reusable inventory profile. */
	Profile,
	/** Uses the containers defined on this component. */
	Custom
};

/** What happens to the contents when the owning actor is destroyed during play. */
UENUM(BlueprintType)
enum class EQMDestroyedPolicy : uint8
{
	/** The contents are gone. */
	DestroyContents,
	/** Everything is left behind in a single bag that can be opened. */
	DropBag,
	/** Every stack is dropped as an item of its own. */
	DropItems,
	/** The player's next character starts with the same items. Characters without a player leave a bag. */
	KeepForPlayer
};

/** A stack, or a part of it, that changes hands. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMItemSelection
{
	GENERATED_BODY()

	FQMItemSelection() = default;
	FQMItemSelection(const FGuid& InItemId, int32 InQuantity) : ItemId(InItemId), Quantity(InQuantity) {}

	/** The stack. */
	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	FGuid ItemId;

	/** 0 means the whole stack. */
	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	int32 Quantity = 0;
};

/** Links a quick slot to an item. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMQuickSlot
{
	GENERATED_BODY()

	/** The stack the slot currently points to. Not set when the player has run out of the item. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	FGuid ItemId;

	/** Remembered so that the slot can pick another stack of the same item. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	TObjectPtr<UQMItemDefinition> Definition;
};

/** A running cooldown of an item or a group of items. */
USTRUCT()
struct QUARTERMASTER_API FQMCooldown
{
	GENERATED_BODY()

	UPROPERTY()
	FGameplayTag Group;

	UPROPERTY()
	TObjectPtr<UQMItemDefinition> Definition;

	UPROPERTY()
	double EndTime = 0.0;

	UPROPERTY()
	float Duration = 0.f;
};

/** A change to a single stack. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMItemChange
{
	GENERATED_BODY()

	/** What has happened to the stack. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	EQMItemEvent Event = EQMItemEvent::StateChanged;

	/** The stack after the change. For removed stacks, how it was before. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	FQMInventoryEntry Entry;

	/** How many units were gained or lost. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	int32 QuantityDelta = 0;

	/** Where the stack was before it moved. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	FQMSlotRef PreviousSlot;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQMInventoryEvent, UQMInventoryComponent*, Inventory);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQMItemChangeEvent, UQMInventoryComponent*, Inventory, const FQMItemChange&, Change);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FQMItemQuantityEvent, UQMInventoryComponent*, Inventory, const FQMItemInstance&, Item, int32, Quantity);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FQMEquipmentEvent, UQMInventoryComponent*, Inventory, const FQMItemInstance&, Item, FGameplayTag, SlotTag);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FQMItemReceivedEvent, UQMItemDefinition*, Item, int32, Quantity, EQMAcquireReason, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FQMWeightEvent, UQMInventoryComponent*, Inventory, float, Weight, float, MaxWeight);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQMUserEvent, UQMInventoryComponent*, Inventory, AActor*, User);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQMRequestCompletedEvent, int32, RequestId, const FQMOperationResult&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FQMStatEffectEvent, UQMInventoryComponent*, Inventory, FGameplayTag, Stat, float, Amount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQMRecipeEvent, UQMInventoryComponent*, Inventory, UQMRecipe*, Recipe);

/** Raised on the client that has to show a screen. The UI module listens to these. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FQMOpenScreenEvent, UQMInventoryComponent* /*Player*/, UObject* /*Subject*/);

/**
 * Gives any actor an inventory. Add it to a character and it becomes a backpack with equipment slots; add it to a crate,
 * a car or a tree stump and it becomes a container that players can open.
 *
 * Functions that change the inventory run on the server and return their result at once. Functions whose name starts with
 * "Request" can be called on the client of the player who owns the inventory. They are checked and executed by the server,
 * and the result arrives through On Request Completed.
 */
UCLASS(Blueprintable, BlueprintType, ClassGroup = (Quartermaster), HideCategories = (Activation, Cooking, AssetUserData, ComponentReplication, Navigation, Tags, Variable),
	meta = (BlueprintSpawnableComponent, DisplayName = "Quartermaster Inventory"))
class QUARTERMASTER_API UQMInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQMInventoryComponent();

	/** The inventory of an actor, or null if it has none. The stock of a vendor does not count, because it belongs to the shop. */
	static UQMInventoryComponent* FindOn(const AActor* Actor);

	// ------------------------------------------------------------------------------------------------------- Setup

	/** Where the containers come from. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	EQMInventorySetup Setup = EQMInventorySetup::Automatic;

	/** Number of slots in the main container. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (ClampMin = "1", ClampMax = "10000", EditCondition = "Setup == EQMInventorySetup::Automatic && !bCapacityFromActorSize", EditConditionHides))
	int32 Capacity = 24;

	/** Derive the number of slots from how big the actor is, so that a shipping crate holds more than a jewelry box. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (EditCondition = "Setup == EQMInventorySetup::Automatic", EditConditionHides))
	bool bCapacityFromActorSize = false;

	/** How many liters of the actor's bounding box make up one slot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (ClampMin = "0.1", EditCondition = "Setup == EQMInventorySetup::Automatic && bCapacityFromActorSize", EditConditionHides))
	float LitersPerSlot = 25.f;

	/** The profile to use. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (EditCondition = "Setup == EQMInventorySetup::Profile", EditConditionHides))
	TObjectPtr<UQMInventoryProfile> Profile;

	/** The containers of this inventory. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (EditCondition = "Setup == EQMInventorySetup::Custom", EditConditionHides, ShowOnlyInnerProperties))
	FQMInventoryLayout CustomLayout;

	/** Name shown to players, for example "Old Chest". Uses the actor's name if empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Inventory")
	FText DisplayName;

	/** What happens to items that no longer fit when the inventory gets smaller. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory")
	EQMOverflowPolicy OverflowPolicy = EQMOverflowPolicy::HoldInOverflow;

	/** What happens to the contents when the actor is destroyed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory")
	EQMDestroyedPolicy WhenOwnerDestroyed = EQMDestroyedPolicy::DropBag;

	/** Show equipped items on the owner's skeletal mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	bool bShowEquipment = true;

	/** Collect auto-pickup items by walking over them. Only used while a player controls the owner. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory")
	bool bAutoPickup = true;

	/** Overrides the project-wide auto-pickup distance if greater than 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory", meta = (ClampMin = "0", Units = "cm", EditCondition = "bAutoPickup"))
	float AutoPickupRadius = 0.f;

	// ---------------------------------------------------------------------------------------------------- Contents

	/** Items the inventory starts with. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contents", meta = (TitleProperty = "Item"))
	TArray<FQMItemQuantity> StartingItems;

	/** Random items the inventory starts with. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contents")
	TObjectPtr<UQMLootTable> StartingLoot;

	/**
	 * Rolls the starting loot at the moment in which a player opens the inventory for the first time, so that the luck and the
	 * conditions of this player count. Disable it if the contents have to be there from the beginning, for example for an enemy
	 * that wears what the loot table gives. Players always get their own starting loot at once.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contents", meta = (EditCondition = "StartingLoot != nullptr"))
	bool bRollLootWhenOpened = true;

	/** Level used for the starting items and loot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contents", meta = (ClampMin = "0"))
	int32 LootLevel = 0;

	/** Fill the inventory again with starting items and loot this many seconds after it was emptied. 0 never refills. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contents", meta = (ClampMin = "0", Units = "s"))
	float RefillTime = 0.f;

	// ------------------------------------------------------------------------------------------------------ Access

	/**
	 * Players can open the inventory by interacting with the actor. Characters can only be opened while nobody controls
	 * them, for example after they died.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Access")
	bool bCanBeOpened = true;

	/** Characters can also be opened while an AI controls them, for example companions and pack animals. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Access", meta = (EditCondition = "bCanBeOpened"))
	bool bCanBeOpenedWhileControlled = false;

	/** Players can put items in. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Access")
	bool bAllowDeposit = true;

	/** Players can take items out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Access")
	bool bAllowWithdraw = true;

	/** Needs a key before it can be opened. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Locked, Category = "Access")
	bool bLocked = false;

	/** Which keys fit. Compared with the locks listed on items that have a Key fragment. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Access", meta = (Categories = "Quartermaster.Lock"))
	FGameplayTag LockTag = QMTags::Lock_Chest.GetTag();

	/** How many players may have it open at the same time. 0 means unlimited. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Access", meta = (ClampMin = "0"))
	int32 MaxUsers = 0;

	/** Overrides the project-wide access distance if greater than 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Access", meta = (ClampMin = "0", Units = "cm"))
	float AccessDistance = 0.f;

	/** Conditions a player must meet to use the inventory. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Instanced, Category = "Access")
	TArray<TObjectPtr<UQMItemCondition>> AccessConditions;

	// ------------------------------------------------------------------------------------------ Multiplayer and saving

	/** Which players receive the contents. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Multiplayer and Saving")
	EQMReplicationMode ReplicationMode = EQMReplicationMode::Automatic;

	/** Include the contents in save games. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Multiplayer and Saving")
	bool bSaveContents = true;

	/**
	 * Identifies the inventory in save games. If empty, players are recognized by who they are, and actors that were placed in
	 * a level by their name. Actors that your game spawns need a unique name here in order to be saved. For players, their
	 * identity is added to it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Multiplayer and Saving", meta = (EditCondition = "bSaveContents"))
	FName SaveId;

	// ------------------------------------------------------------------------------------------------------ Events

	/** Something about the inventory changed. Raised once per operation, after all changes are complete. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMInventoryEvent OnInventoryChanged;

	/** Raised for every stack that changed. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMItemChangeEvent OnItemChanged;

	/** The total amount of an item went up. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMItemQuantityEvent OnItemAdded;

	/** The total amount of an item went down. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMItemQuantityEvent OnItemRemoved;

	/** An item was put on. Raised everywhere the inventory is known. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMEquipmentEvent OnItemEquipped;

	/** An item was taken off. Raised everywhere the inventory is known. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMEquipmentEvent OnItemUnequipped;

	/** An item was used. Raised on the server and on the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMItemQuantityEvent OnItemUsed;

	/** An item's durability reached zero. Raised on the server and on the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMItemQuantityEvent OnItemBroken;

	/** An item spoiled. Raised on the server and on the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMItemQuantityEvent OnItemSpoiled;

	/** The player received an item. Raised on the server and on the owning client. Meant for notifications. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMItemReceivedEvent OnItemReceived;

	/** An item changed a stat of the user, for example by healing. Raised on the server. Connect it to your health system. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMStatEffectEvent OnStatEffect;

	/** The carried weight or its limit has changed. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMWeightEvent OnWeightChanged;

	/** Containers were added, removed or resized. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMInventoryEvent OnLayoutChanged;

	/** The first user opened the container, or the last one closed it. Raised everywhere, so it can drive a lid animation. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMInventoryEvent OnOpenStateChanged;

	/** A user opened the container. Raised on the server. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMUserEvent OnOpened;

	/** A user closed the container. Raised on the server. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMUserEvent OnClosed;

	/** The inventory was locked or unlocked. Raised everywhere. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMInventoryEvent OnLockStateChanged;

	/** A quick slot points to something else. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMInventoryEvent OnQuickSlotsChanged;

	/** The player has learned a recipe. Raised on the server and on the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMRecipeEvent OnRecipeLearned;

	/** The server has answered one of the Request functions. Raised on the client that made the request. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMRequestCompletedEvent OnRequestCompleted;

	/** Raised on the owning client when the server lets the player open something. */
	FQMOpenScreenEvent OnScreenRequested;

	/** Raised on the owning client when something that was open has to be closed. */
	FQMOpenScreenEvent OnScreenClosed;

	// ----------------------------------------------------------------------------------------------- Reading the contents

	/** All stacks, including the contents of bags. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Inventory", meta = (DisplayName = "Get All Items"))
	TArray<FQMInventoryEntry> K2_GetAllItems() const { return Items.Entries; }
	const TArray<FQMInventoryEntry>& GetEntries() const { return Items.Entries; }

	/** Stacks in one container, ordered by slot. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Inventory")
	TArray<FQMInventoryEntry> GetItemsInContainer(const FQMContainerId& Container) const;

	/** Finds a stack by its id. Returns false if it is not in this inventory. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Inventory", meta = (DisplayName = "Find Item", ReturnDisplayName = "Found"))
	bool K2_FindItem(FGuid ItemId, FQMInventoryEntry& Entry) const;
	const FQMInventoryEntry* FindEntry(const FGuid& ItemId) const;

	/** The stack at a slot. For grids, any cell the item covers will do. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Inventory", meta = (DisplayName = "Get Item At Slot", ReturnDisplayName = "Found"))
	bool K2_GetItemAt(const FQMSlotRef& Slot, FQMInventoryEntry& Entry) const;
	const FQMInventoryEntry* FindEntryAt(const FQMSlotRef& Slot) const;

	/** All stacks that match a query. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Inventory")
	TArray<FQMInventoryEntry> FindItems(const FQMItemQuery& Query) const;

	/** Total number of units of an item, across all stacks and bags. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Inventory")
	int32 CountItem(const UQMItemDefinition* Item) const;

	/** Total number of units that match a query. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Inventory")
	int32 CountMatching(const FQMItemQuery& Query) const;

	/** Whether there are at least this many units of an item. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Inventory")
	bool HasItem(const UQMItemDefinition* Item, int32 Quantity = 1) const { return CountItem(Item) >= Quantity; }

	/** True if there is nothing in any container. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Inventory")
	bool IsEmpty() const { return Items.Entries.Num() == 0; }

	/** How many units of an item can be added right now. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Inventory")
	int32 GetSpaceFor(UQMItemDefinition* Item, int32 MaxQuantity = 1000) const;

	/** Name for display. Falls back to the marked item or the actor's name. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Inventory")
	FText GetInventoryName() const;

	// ----------------------------------------------------------------------------------------------------- Containers

	/** The settings of all containers. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Containers")
	const FQMInventoryLayout& GetLayout() const { return ActiveLayout; }

	/** Settings of a container, including the insides of bags and the sockets of items. Null if it does not exist. */
	const FQMContainerConfig* FindContainer(const FQMContainerId& Container) const;

	/** The settings of a container. Returns false if there is no such container. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Containers", meta = (DisplayName = "Get Container Settings", ReturnDisplayName = "Found"))
	bool K2_GetContainer(const FQMContainerId& Container, FQMContainerConfig& Settings) const;

	/** Containers that an item brings along, such as the inside of a bag or its sockets. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Containers")
	TArray<FQMContainerId> GetContainersOfItem(FGuid ItemId) const;

	/** Number of slots or grid cells, including bonuses. Lists return the number of entries they can show. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Containers")
	int32 GetSlotCount(const FQMContainerId& Container) const;

	/** Columns and rows of a grid container, including bonuses. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Containers")
	FIntPoint GetGridSize(const FQMContainerId& Container) const;

	/** Number of empty slots or grid cells. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Containers")
	int32 GetFreeSlotCount(const FQMContainerId& Container) const;

	/** Weight of everything in a container. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Containers")
	float GetContainerWeight(const FQMContainerId& Container) const;

	/** Weight limit of a container including bonuses. 0 means unlimited. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Containers")
	float GetMaxContainerWeight(const FQMContainerId& Container) const;

	/** Volume of everything in a container, in liters. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Containers")
	float GetContainerVolume(const FQMContainerId& Container) const;

	/** Total weight the owner has to carry. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Containers")
	float GetCarriedWeight() const;

	/** Carry limit including bonuses. 0 means unlimited. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Containers")
	float GetMaxCarriedWeight() const;

	/** The encumbrance level that applies to the current load. Returns false if the character is not slowed down. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Containers")
	bool GetEncumbranceLevel(FQMEncumbranceLevel& Level) const;

	/** Weight of a stack including everything inside it. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Containers")
	float GetTotalItemWeight(FGuid ItemId) const;

	/** Largest stack of an item that a container can hold. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Containers")
	int32 GetMaxStackSize(const FQMContainerId& Container, const UQMItemDefinition* Item) const;

	/** Checks whether an item could be placed at a position. Items listed in IgnoredItems are treated as if they were not there. */
	EQMResult CanPlace(const FQMItemInstance& Item, const FQMSlotRef& Slot, uint8 Rotation, const TArray<FGuid>& IgnoredItems = TArray<FGuid>()) const;

	/** Whether a container accepts an item at all, or at one particular slot. Does not look at the available space. */
	EQMResult CheckAccepted(const FQMContainerId& Container, const FQMItemInstance& Item, int32 SlotIndex = INDEX_NONE) const;

	/** Items that cover any cell the footprint would cover at a position. */
	TArray<FGuid> FindBlockers(const FQMSlotRef& Slot, const FQMFootprint& Footprint, const TArray<FGuid>& IgnoredItems = TArray<FGuid>()) const;

	/** Finds room for an item in a container. */
	bool FindFreePlace(const FQMContainerId& Container, const FQMItemInstance& Item, FQMSlotRef& OutSlot, uint8& OutRotation, const TArray<FGuid>& IgnoredItems = TArray<FGuid>()) const;

	/** Settings of the containers that every copy of an item brings along. */
	static const FQMContainerConfig* FindContainerOfDefinition(const UQMItemDefinition* Definition, const FGameplayTag& Tag);

	/**
	 * What would happen if a stack was dragged to a position. Works on clients as well. Used by the UI to color the target.
	 *
	 * @param User  The player who wants to do it. The rules of the containers for players are only checked if it is set.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Containers", meta = (AdvancedDisplay = "Quantity,Rotation,User"))
	EQMResult PreviewMove(UQMInventoryComponent* SourceInventory, FGuid ItemId, const FQMSlotRef& Slot, int32 Quantity = 0, int32 Rotation = -1, const UQMInventoryComponent* User = nullptr) const;

	/** Is the item in this container, or in a bag inside it? */
	bool IsInside(const FGuid& ItemId, const FGuid& PossibleBag) const;

	/** The slot definition for a slot, if the container names its slots. */
	const FQMSlotDefinition* FindSlotDefinition(const FQMSlotRef& Slot) const;

	// ------------------------------------------------------------------------------------------------------ Equipment

	/** Everything the character wears and wields. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Equipment")
	TArray<FQMInventoryEntry> GetEquippedItems() const;

	/** First item equipped in a slot of the given kind. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Equipment", meta = (DisplayName = "Get Equipped Item", ReturnDisplayName = "Found", Categories = "Quartermaster.Slot"))
	bool K2_GetEquippedItem(FGameplayTag SlotTag, FQMInventoryEntry& Entry) const;
	const FQMInventoryEntry* FindEquippedEntry(const FGameplayTag& SlotTag) const;

	/** Whether an item is worn at the moment. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Equipment")
	bool IsEquipped(FGuid ItemId) const;

	/** Applies the modifiers of all equipped items, their sockets and active set bonuses to a base value. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Equipment", meta = (Categories = "Quartermaster.Stat"))
	float GetModifiedStat(FGameplayTag Stat, float BaseValue = 0.f) const;

	/** All modifiers that are currently granted by equipment. */
	void GetEquipmentModifiers(TArray<FQMStatModifier>& OutModifiers) const;

	/** Tags granted by equipped items and set bonuses. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Equipment")
	FGameplayTagContainer GetEquipmentTags() const;

	/** Number of equipped pieces of a set. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Equipment")
	int32 CountSetPieces(const class UQMItemSet* Set) const;

	// ---------------------------------------------------------------------------------------- Changing the contents (server)

	/** Adds units of an item. Existing stacks are filled first. Container is optional. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory", meta = (AdvancedDisplay = "Container", AutoCreateRefTerm = "Container"))
	FQMOperationResult AddItem(UQMItemDefinition* Item, int32 Quantity, const FQMContainerId& Container);
	FQMOperationResult AddItem(UQMItemDefinition* Item, int32 Quantity = 1) { return AddItem(Item, Quantity, FQMContainerId()); }

	/** Adds units of the item that belongs to a marked asset, such as a mesh or a Blueprint class. Fails for assets that are not marked. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory")
	FQMOperationResult AddItemByAsset(UObject* Asset, int32 Quantity = 1);

	/** Adds a stack with a state of its own, for example one that was created by a loot table. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory", meta = (AdvancedDisplay = "Container", AutoCreateRefTerm = "Container"))
	FQMOperationResult AddItemInstance(const FQMItemInstance& Item, const FQMContainerId& Container);
	FQMOperationResult AddItemInstance(const FQMItemInstance& Item) { return AddItemInstance(Item, FQMContainerId()); }

	/**
	 * Hands a player a reward and tells them about it. Whatever does not fit goes to the overflow container or is dropped in
	 * front of the owner, depending on the overflow policy, so nothing is ever lost.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory")
	FQMOperationResult GiveItem(const FQMItemInstance& Item, EQMAcquireReason Reason = EQMAcquireReason::Granted);

	/** Adds a stack without telling the player. Meant for larger operations that report the result themselves. */
	FQMOperationResult AddItemQuietly(const FQMItemInstance& Item, const FQMContainerId& Container = FQMContainerId());

	/** Removes units from a stack. A quantity of 0 removes the whole stack together with its contents. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory")
	FQMOperationResult RemoveItem(FGuid ItemId, int32 Quantity = 0);

	/** Removes units of an item from any stacks. Either the full quantity is removed or nothing. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory")
	FQMOperationResult ConsumeItem(UQMItemDefinition* Item, int32 Quantity = 1);

	/** Like Consume Item, for anything that matches a query. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory")
	FQMOperationResult ConsumeMatching(const FQMItemQuery& Query, int32 Quantity);

	/**
	 * Moves a stack to a slot of this or another inventory. Depending on what is there, this places, merges, inserts into a
	 * bag or socket, or swaps.
	 *
	 * @param Quantity  Units to move, 0 for the whole stack.
	 * @param Rotation  Clockwise quarter turns in grids, or a negative value to keep the current rotation.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory", meta = (AdvancedDisplay = "Quantity,Rotation"))
	FQMOperationResult MoveItem(FGuid ItemId, UQMInventoryComponent* TargetInventory, const FQMSlotRef& TargetSlot, int32 Quantity = 0, int32 Rotation = -1);

	/** Moves a stack to wherever it fits in another inventory. Container is optional. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory", meta = (AdvancedDisplay = "Quantity,Container", AutoCreateRefTerm = "Container"))
	FQMOperationResult TransferItem(FGuid ItemId, UQMInventoryComponent* TargetInventory, int32 Quantity, const FQMContainerId& Container);
	FQMOperationResult TransferItem(FGuid ItemId, UQMInventoryComponent* TargetInventory, int32 Quantity = 0) { return TransferItem(ItemId, TargetInventory, Quantity, FQMContainerId()); }

	/** Moves everything that fits. Skips equipment and protected items, and the favorites of players. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory")
	FQMOperationResult TransferAll(UQMInventoryComponent* TargetInventory);

	/** Moves all items of which the target already holds some. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory")
	FQMOperationResult StoreMatchingItems(UQMInventoryComponent* TargetInventory);

	/** Exchanges two stacks, possibly of different inventories. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory")
	FQMOperationResult SwapItems(FGuid ItemId, UQMInventoryComponent* OtherInventory, FGuid OtherItemId);

	/** Two inventories give each other items at the same moment. Either everything changes hands or nothing. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory")
	static FQMOperationResult ExchangeItems(UQMInventoryComponent* First, const TArray<FQMItemSelection>& FromFirst, UQMInventoryComponent* Second, const TArray<FQMItemSelection>& FromSecond);

	/** Splits units off a stack and puts them into a free slot of the same container. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory")
	FQMOperationResult SplitStack(FGuid ItemId, int32 Quantity);

	/**
	 * Combines partial stacks and arranges the container. Protected items keep their place. Names and categories are sorted
	 * alphabetically; rarity, value, weight, quantity, age and durability start with the highest or most recent.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory")
	FQMOperationResult SortContainer(const FQMContainerId& Container, EQMSortMode Mode = EQMSortMode::Category, bool bReverse = false);

	/** Combines partial stacks without moving anything else. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory")
	FQMOperationResult ConsolidateStacks(const FQMContainerId& Container);

	/** Removes everything. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory")
	void ClearInventory();

	/** Adds the starting items again. The starting loot follows at once or when a player opens the inventory, see Roll Loot When Opened. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory")
	void AddStartingContents();

	/** Adds the starting loot now if it is still waiting for a player who opens the inventory. The luck and the conditions of Looter count. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Inventory")
	void RollStartingLoot(UQMInventoryComponent* Looter = nullptr);

	/** True if the starting loot has not been rolled yet, because nobody has opened the inventory. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Inventory")
	bool IsLootPending() const { return bLootPending; }

	// ---------------------------------------------------------------------------------------------- Item actions (server)

	/** Equips an item from this inventory. SlotIndex picks one of several matching slots, -1 chooses automatically. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Equipment")
	FQMOperationResult EquipItem(FGuid ItemId, int32 SlotIndex = -1);

	/** Puts an equipped item back into the inventory. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Equipment")
	FQMOperationResult UnequipItem(FGuid ItemId);

	/** Uses an item. TargetItem is only needed for items that are applied to other items. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Item Actions", meta = (AutoCreateRefTerm = "TargetItem", AdvancedDisplay = "TargetItem"))
	FQMOperationResult UseItem(FGuid ItemId, const FGuid& TargetItem);
	FQMOperationResult UseItem(FGuid ItemId) { return UseItem(ItemId, FGuid()); }

	/** Whether an item could be used right now, and if not, why. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Item Actions")
	EQMResult CanUseItem(FGuid ItemId) const;

	/** Drops units of a stack into the world in front of the owner. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|World", meta = (AdvancedDisplay = "Quantity"))
	FQMOperationResult DropItem(FGuid ItemId, int32 Quantity, AActor*& DroppedActor);
	FQMOperationResult DropItem(FGuid ItemId, int32 Quantity = 0);

	/** Drops everything that may be dropped, either in one bag or as separate items. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|World")
	FQMOperationResult DropEverything(bool bAsBag = true);

	/** Picks up a pickup, or any actor whose class or mesh has been marked as an item. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|World")
	FQMOperationResult PickUpActor(AActor* Actor);

	/** Deletes units of a stack because the player wants to get rid of them. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Item Actions", meta = (AdvancedDisplay = "Quantity"))
	FQMOperationResult DestroyItem(FGuid ItemId, int32 Quantity = 0);

	/** Dismantles one unit into materials. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Item Actions")
	FQMOperationResult SalvageItem(FGuid ItemId);

	/** Repairs an item with materials from this inventory. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Item Actions")
	FQMOperationResult RepairItem(FGuid ItemId);

	/** Materials needed to repair an item completely. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Item Actions")
	TArray<FQMItemQuantity> GetRepairCost(FGuid ItemId) const;

	/** Changes durability by an amount. Handles breaking. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Item State")
	FQMOperationResult ModifyDurability(FGuid ItemId, float Amount);

	/** Wears down every equipped item, for example when the character is hit. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Item State")
	void DamageEquipment(float Amount);

	/** Sets or removes a marker, such as Favorite. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Item State")
	FQMOperationResult SetItemFlag(FGuid ItemId, EQMItemFlags Flag, bool bSet);

	/** Gives an item a name of the player's choice. An empty name restores the original one. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Item State")
	FQMOperationResult RenameItem(FGuid ItemId, const FString& NewName);

	/** Sets a numeric value on an item. Applies to every unit of the stack. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Item State")
	FQMOperationResult SetItemStat(FGuid ItemId, FGameplayTag Stat, float Value);

	/** Stores your own data on an item. An empty value removes the entry. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Item State")
	FQMOperationResult SetItemCustomValue(FGuid ItemId, FName Key, const FString& Value);

	/** Changes the state of a stack in any way. Returns false if the stack does not exist. */
	bool ModifyItemState(const FGuid& ItemId, TFunctionRef<void(FQMItemState&)> Modify);

	// ------------------------------------------------------------------------------------------------- Recipes and trading

	/** Teaches the player a recipe that is not known from the start. Server only. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Crafting")
	bool LearnRecipe(UQMRecipe* Recipe);

	/** Whether the player has learned a recipe, or knows it from the start. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Crafting")
	bool KnowsRecipe(const UQMRecipe* Recipe) const;

	/** Recipes the player has learned. Those that are known from the start are not included. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Crafting")
	TArray<UQMRecipe*> GetLearnedRecipes() const;

	/** Asks another player to trade. Server only. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Trade")
	FQMOperationResult InviteToTrade(UQMInventoryComponent* OtherPlayer);

	/** The trade this player is currently taking part in. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Trade")
	AQMTradeSession* GetActiveTrade() const;

	// ------------------------------------------------------------------------------------------- Containers and limits (server)

	/** Replaces all containers. Items that no longer have a place are handled by the overflow policy. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Containers")
	void SetLayout(const FQMInventoryLayout& NewLayout);

	/** Adds a container, or changes the settings of an existing one with the same tag. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Containers")
	void SetContainer(const FQMContainerConfig& Container);

	/** Removes a container. Its contents are handled by the overflow policy. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Containers", meta = (Categories = "Quartermaster.Container"))
	void RemoveContainer(FGameplayTag ContainerTag);

	/** Adds a capacity bonus, or replaces the one with the same source and container. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Containers")
	void SetCapacityModifier(const FQMCapacityModifier& Modifier);

	/** Removes all bonuses that were set with this name. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Containers")
	void RemoveCapacityModifiers(FName Source);

	const TArray<FQMCapacityModifier>& GetCapacityModifiers() const { return CapacityModifiers; }

	// ---------------------------------------------------------------------------------------------------- Access and users

	/** Lets a user open this inventory. On success, that player's screen opens. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Access")
	FQMOperationResult OpenFor(UQMInventoryComponent* User);

	/** Closes the inventory for one user. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Access")
	void CloseFor(UQMInventoryComponent* User);

	/** Closes the inventory for everyone. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Access")
	void CloseForAll();

	/** True while at least one player has the container open. Known on all clients. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Access")
	bool IsOpen() const { return UserCount > 0; }

	/** True if this user currently has the container open. Clients only know it about their own player. */
	bool IsUsedBy(const UQMInventoryComponent* User) const;

	/** Locks or unlocks the inventory. Locking it closes it for everybody. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Access")
	void SetLocked(bool bNewLocked);

	/** Uses a matching key from the user's inventory. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Access")
	FQMOperationResult TryUnlock(UQMInventoryComponent* User);

	/** Checks distance, lock and all access rules. Override it in a Blueprint child to add your own, such as teams. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quartermaster|Access")
	EQMResult CheckAccess(UQMInventoryComponent* User, EQMAccess Access) const;

	/** Checks the rules of a single container, in addition to Check Access. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Access")
	EQMResult CheckContainerAccess(const FQMContainerId& Container, const UQMInventoryComponent* User, EQMAccess Access) const;

	/** True for inventories that belong to a player: player controllers, player states and pawns that a player controls. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Access")
	bool BelongsToPlayer() const;

	/** True while a player or an AI controls the character that has this inventory. Known on all clients. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Access")
	bool IsOwnerControlled() const { return bOwnerControlled; }

	/** The actor that is physically present: the owner, or its pawn if the owner is a controller or player state. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Access")
	AActor* GetAvatar() const;

	/** The controller of the player this inventory belongs to, or None. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Access")
	APlayerController* GetPlayerController() const;

	/** True on the machine of the player who owns this inventory. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Access")
	bool IsLocallyControlled() const;

	/** Identity that items are bound to. Empty for inventories that do not belong to a player. */
	FString GetPlayerIdentity() const;

	/** Distance from the avatar of a user to the closest point of this inventory's avatar. */
	float GetDistanceTo(const UQMInventoryComponent* User) const;
	static float GetDistanceBetween(const AActor* From, const AActor* To);
	float GetAccessDistance() const;

	// ---------------------------------------------------------------------------------------------- Quick slots and cooldowns

	/** What the quick slots point to. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Quick Slots")
	const TArray<FQMQuickSlot>& GetQuickSlots() const { return QuickSlots; }

	/** Points a quick slot at an item that can be used or equipped. An invalid id clears it. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Quick Slots")
	FQMOperationResult AssignQuickSlot(int32 SlotIndex, FGuid ItemId);

	/** Uses or equips the item a quick slot points to. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Quick Slots")
	FQMOperationResult UseQuickSlot(int32 SlotIndex);

	/** Remaining cooldown of an item in seconds. Duration receives the full length. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Item Actions")
	float GetCooldown(const UQMItemDefinition* Item, float& Duration) const;

	/** Everything can be used again at once. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Item Actions")
	void ClearCooldowns();

	// ---------------------------------------------------------------------------------------------- Requests (owning client)

	/** Moves a stack to a slot, for drag and drop. Source is the inventory that holds the item. Returns an id that identifies the answer. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests", meta = (AdvancedDisplay = "Quantity,Rotation"))
	int32 RequestMove(UQMInventoryComponent* Source, FGuid ItemId, UQMInventoryComponent* Target, const FQMSlotRef& Slot, int32 Quantity = 0, int32 Rotation = -1);

	/** Moves a stack to wherever it fits, for shift-clicking. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestTransfer(UQMInventoryComponent* Source, FGuid ItemId, UQMInventoryComponent* Target, int32 Quantity = 0);

	/** Moves everything that fits to another inventory. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestTransferAll(UQMInventoryComponent* Source, UQMInventoryComponent* Target);

	/** Moves everything the other inventory already contains some of. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestStoreMatching(UQMInventoryComponent* Target);

	/** Puts items into all containers nearby that already hold some of them. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestStoreNearby();

	/** Moves a part of a stack to a free slot. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestSplit(UQMInventoryComponent* Source, FGuid ItemId, int32 Quantity);

	/** Sorts a container. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestSort(UQMInventoryComponent* Target, const FQMContainerId& Container, EQMSortMode Mode, bool bReverse = false);

	/** Combines partial stacks. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestConsolidate(UQMInventoryComponent* Target, const FQMContainerId& Container);

	/** Uses an item, if necessary on another one. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests", meta = (AutoCreateRefTerm = "TargetItem", AdvancedDisplay = "TargetItem"))
	int32 RequestUse(FGuid ItemId, const FGuid& TargetItem);

	/** Equips an item, also directly from an opened container. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestEquip(UQMInventoryComponent* Source, FGuid ItemId, int32 SlotIndex = -1);

	/** Puts an equipped item back into the inventory. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestUnequip(FGuid ItemId);

	/** Drops an item into the world. A quantity of 0 drops the whole stack. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestDrop(FGuid ItemId, int32 Quantity = 0);

	/** Destroys an item. A quantity of 0 destroys the whole stack. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestDestroy(FGuid ItemId, int32 Quantity = 0);

	/** Picks up an actor. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestPickUp(AActor* Actor);

	/** Sets or removes a marker, such as Favorite. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestSetFlag(FGuid ItemId, EQMItemFlags Flag, bool bSet);

	/** Gives an item a name of the player's choice. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestRename(FGuid ItemId, const FString& NewName);

	/** Dismantles an item into materials. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestSalvage(FGuid ItemId);

	/** Repairs an item with materials from the inventory. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestRepair(FGuid ItemId);

	/** Points a quick slot at an item. An invalid id clears it. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestAssignQuickSlot(int32 SlotIndex, FGuid ItemId);

	/** Uses or equips the item a quick slot points to. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestUseQuickSlot(int32 SlotIndex);

	/** Opens a container, vendor or crafting station. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestOpen(UQMInventoryComponent* Target);

	/** Closes a container, vendor or crafting station. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestClose(UQMInventoryComponent* Target);

	/** Interacts with an actor: picks it up, opens it or calls its interactable interface. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestInteract(AActor* Actor, bool bAlternate = false);

	/** Orders something at a crafting station, or from the character's own crafting component. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestCraft(UQMCraftingComponent* Station, UQMRecipe* Recipe, int32 Quantity = 1);

	/** Cancels an order. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestCancelCraft(UQMCraftingComponent* Station, int32 JobId);

	/** Buys from a vendor. ExpectedPrice is the total the player was shown, or -1 to accept any price. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestBuy(UQMVendorComponent* Vendor, FGuid ItemId, int32 Quantity = 1, int64 ExpectedPrice = -1);

	/** Sells to a vendor. ExpectedPrice is the total the player was shown, or -1 to accept any price. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestSell(UQMVendorComponent* Vendor, FGuid ItemId, int32 Quantity = 0, int64 ExpectedPrice = -1);

	/** Sells everything that is marked as junk. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestSellJunk(UQMVendorComponent* Vendor);

	/** Gets back something that was sold a moment ago. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestBuyBack(UQMVendorComponent* Vendor, FGuid ItemId);

	/** Asks another player to trade. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestTrade(UQMInventoryComponent* OtherPlayer);

	/** Accepts or declines an invitation. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestAnswerTrade(AQMTradeSession* Trade, bool bAccept);

	/** Puts a stack, or a part of it, on the table. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestOfferItem(AQMTradeSession* Trade, FGuid ItemId, int32 Quantity = 0);

	/** Takes a stack off the table. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestWithdrawOffer(AQMTradeSession* Trade, FGuid ItemId);

	/** Agrees to the trade as it is shown at this moment, or takes the agreement back. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestAcceptTrade(AQMTradeSession* Trade, bool bAccept = true);

	/** Ends the trade without any exchange. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Requests")
	int32 RequestCancelTrade(AQMTradeSession* Trade);

	/** Sends any request. The functions above are shortcuts for this. */
	int32 SubmitRequest(FQMRequest Request);

	// ------------------------------------------------------------------------------------------------------ Save data

	/** Captures the complete contents. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Saving")
	FQMInventorySaveData SaveToData() const;

	/** Replaces the contents with saved ones. Items whose definition no longer exists are kept in the data and saved again. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Saving")
	void LoadFromData(const FQMInventorySaveData& Data);

	/** Stable name of this inventory in save games, or None if it is not saved. Only meaningful on the server. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Saving")
	FName GetSaveId() const;

	// ------------------------------------------------------------------------------------------- Used by other parts of the plugin

	/** True on the machine that decides about this inventory: the server, or the only machine in single player. */
	bool HasInventoryAuthority() const;

	/** Tells the owning player that something was received. */
	void NotifyReceived(UQMItemDefinition* Item, int32 Quantity, EQMAcquireReason Reason);

	/** Raises On Item Changed and the other change events once, no matter how many changes happen in between. */
	void BeginChanges();
	void EndChanges();

	double GetServerTime() const;

	/** Marks a stack as reserved, so that it cannot be moved while it is offered in a trade. */
	void SetReserved(const FGuid& ItemId, bool bReserved);

	/** Moves the contents of a pickup into this inventory. */
	FQMOperationResult CollectFrom(UQMInventoryComponent& Pickup, EQMAcquireReason Reason);

	/** What players see when they open this inventory: the vendor or crafting station it belongs to, or the inventory itself if not set. */
	UPROPERTY(Replicated, Transient)
	TObjectPtr<UObject> ScreenSubject;

	/** Opens a screen for a vendor, crafting station or trade on the owning client. */
	void OpenScreen(UObject* Subject);
	void CloseScreen(UObject* Subject);

	/** Sends a stat change to the owner. Used by item effects. */
	void ApplyStatEffect(const FGameplayTag& Stat, float Amount);

	/** Replication callbacks of the item list. */
	void HandleReplicatedChange(const FQMInventoryEntry& Entry);
	void HandleReplicatedRemove(const FQMInventoryEntry& Entry);
	void HandleReplicationFinished();
	EQMVisibility GetVisibilityFor(const class UNetConnection* Connection) const;
	bool IsPubliclyVisible(const FQMInventoryEntry& Entry) const;

	// ------------------------------------------------------------------------------------------------- UActorComponent

	virtual void OnRegister() override;
	virtual void InitializeComponent() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PreReplication(IRepChangedPropertyTracker& ChangedPropertyTracker) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION()
	void OnRep_ActiveLayout();
	UFUNCTION()
	void OnRep_CapacityModifiers();
	UFUNCTION()
	void OnRep_QuickSlots();
	UFUNCTION()
	void OnRep_UserCount();
	UFUNCTION()
	void OnRep_Locked();
	UFUNCTION()
	void OnRep_LearnedRecipes();

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerSubmitRequest(const FQMRequest& Request);
	UFUNCTION(Client, Reliable)
	void ClientRequestCompleted(int32 RequestId, const FQMOperationResult& Result);
	UFUNCTION(Client, Reliable)
	void ClientNotifyReceived(UQMItemDefinition* Item, int32 Quantity, EQMAcquireReason Reason);
	UFUNCTION(Client, Unreliable)
	void ClientNotifyUsed(UQMItemDefinition* Item);
	UFUNCTION(Client, Reliable)
	void ClientNotifyLost(UQMItemDefinition* Item, int32 Quantity, bool bSpoiled);
	UFUNCTION(Client, Reliable)
	void ClientNotifyRecipeLearned(UQMRecipe* Recipe);
	UFUNCTION(Client, Reliable)
	void ClientSetUsing(UQMInventoryComponent* Opened, bool bUsing);
	UFUNCTION(Client, Reliable)
	void ClientOpenScreen(UObject* Subject);
	UFUNCTION(Client, Reliable)
	void ClientCloseScreen(UObject* Subject);

	UFUNCTION()
	void HandleControllerChanged(APawn* Pawn, AController* OldController, AController* NewController);

private:
	friend class FQMInventoryTransaction;
	friend class AQMTradeSession;
	friend class AQMWorldItem;
	friend class UQMWorldSubsystem;

	/** A stack together with everything inside it, taken out of an inventory. The first entry is the stack itself. */
	using FItemTree = TArray<FQMInventoryEntry>;

	/** Marks everything that happens during its lifetime as done by a player, so that access rules are enforced. */
	struct FActingUserScope
	{
		explicit FActingUserScope(const UQMInventoryComponent* User) : Previous(ActingUser) { ActingUser = User; }
		~FActingUserScope() { ActingUser = Previous; }
		const UQMInventoryComponent* Previous;
	};

	/** Lets changes happen to a copy of the entries. Afterwards everything is as it was, down to the addresses of the entries. */
	struct FRehearsal
	{
		explicit FRehearsal(UQMInventoryComponent& InInventory);
		~FRehearsal();
		UQMInventoryComponent& Inventory;
		TArray<FQMInventoryEntry> Entries;
		TSet<FGuid> TouchedItems;
		TArray<FQMInventoryEntry> RemovedEntries;
		FQMInventoryTransaction* Transaction;
		int32 AcquisitionCounter;
		bool bWasRehearsing;
	};

	// Setup
	FQMInventoryLayout ResolveLayout() const;
	int32 GetAutomaticCapacity() const;
	bool CanClientsResolveLayout() const;
	void RelinkContainerRules();
	void HandleLayoutChanged();
	void SetUpPlayer();

	// Basic changes. Everything that alters the list goes through these, so that it can be undone and reported.
	FQMInventoryEntry& AddEntry(FQMInventoryEntry&& Entry);
	void RemoveEntry(const FGuid& ItemId);
	FQMInventoryEntry* EditEntry(const FGuid& ItemId);
	void UndoChange(FQMInventoryTransaction::FRecord& Record);
	void InvalidateCaches() const;
	void RebuildIndex() const;
	void RebuildWeights() const;

	// Space
	int32 GetSlotLimit(const FQMContainerId& Container, const FQMContainerConfig& Config) const;
	int32 GetSlotBonus(const FQMContainerId& Container, bool bRows) const;
	bool IsPositionValid(const FQMSlotRef& Slot, const FQMContainerConfig& Config, const FQMFootprint& Footprint) const;
	FQMSpaceMap MakeSpaceMap(const FQMContainerId& Container, const FQMContainerConfig& Config, const TArray<FGuid>& IgnoredItems) const;
	bool HasContents(const FGuid& ItemId) const;
	TArray<FGuid> GetItemIdsInside(const FGuid& ItemId) const;
	int32 GetQuantityWithinLimits(const FQMContainerId& Container, const FQMItemInstance& Item, float ExtraWeight, int32 Desired, EQMResult& OutLimit, const FQMContainerId* MovedFrom = nullptr) const;
	float GetWeightShare(const FQMContainerId& From, const FQMContainerId& Enclosing) const;
	float GetCarriedShare(const FQMContainerId& From) const;
	TArray<FQMContainerId> GetAutoPlaceContainers(const FQMItemInstance& Item) const;
	int32 GetCarryAllowance(const UQMItemDefinition& Item, int32 Desired) const;

	// Moving
	FQMOperationResult AddInternal(FQMItemInstance Item, const FQMContainerId& Container, bool bKeepId);
	void CollectTree(const FGuid& ItemId, TArray<FGuid>& OutItems) const;
	FItemTree TakeTree(const FGuid& ItemId);
	void PutTree(FItemTree&& Tree, const FQMSlotRef& Slot, uint8 Rotation);
	float GetContentsWeight(const FGuid& ItemId) const;
	EQMResult CanLeave(const FQMInventoryEntry& Entry, const UQMInventoryComponent& Target, const FQMContainerId& TargetContainer) const;
	EQMResult CanReceive(const FQMInventoryEntry& Entry, const UQMInventoryComponent& Source) const;
	int32 MergeUnits(UQMInventoryComponent& Target, const FGuid& ItemId, const FGuid& TargetItemId, int32 Quantity, EQMResult& OutLimit);
	int32 PlaceUnits(UQMInventoryComponent& Target, const FGuid& ItemId, const FQMSlotRef& Slot, uint8 Rotation, int32 Quantity, EQMResult& OutLimit, FGuid* OutPlacedItem = nullptr);
	int32 TransferUnits(UQMInventoryComponent& Target, const FGuid& ItemId, int32 Quantity, const TArray<FQMContainerId>& Containers, EQMResult& OutLimit, FGuid* OutPlacedItem = nullptr);
	FQMOperationResult MoveUnchecked(UQMInventoryComponent& Target, const FGuid& ItemId, const FQMSlotRef& Slot, int32 Quantity, int32 Rotation);
	FQMOperationResult TransferUnchecked(UQMInventoryComponent& Target, const FGuid& ItemId, int32 Quantity, const FQMContainerId& Container);
	FQMOperationResult MoveOnto(UQMInventoryComponent& Target, const FGuid& ItemId, const FQMSlotRef& Slot, uint8 Rotation, int32 Quantity);
	FQMOperationResult SwapWithBlockers(UQMInventoryComponent& Target, const FGuid& ItemId, const FQMSlotRef& Slot, uint8 Rotation, const TArray<FGuid>& Blockers);
	bool ResolveSlotConflicts(const FGuid& ItemId);
	FQMOperationResult EquipInto(UQMInventoryComponent& Target, const FGuid& ItemId, int32 SlotIndex);
	void ExplainRequirements(FQMOperationResult& Result, const UQMItemDefinition& Item) const;
	bool NeedsBinding(const FQMItemInstance& Item, bool bEquipped) const;
	void BindIfNeeded(FQMInventoryEntry& Entry, bool bEquipped) const;
	/** Returns how many units were moved. */
	int32 MergeStacksIn(const FQMContainerId& Container);
	/** Returns how many stacks were moved. */
	int32 ArrangeEntries(const FQMContainerId& Container, const TArray<FGuid>& Order);
	TArray<FGuid> GetBulkItems() const;
	bool DropTree(const FGuid& ItemId, int32 Quantity, AActor*& OutActor);

	// Derived state
	void FlushChanges();
	void BroadcastChanges(TSet<FGuid>&& Touched, TArray<FQMInventoryEntry>&& Removed);
	void RefreshEquipment();
	bool RefreshItemCapacityBonuses();
	bool RefreshOverflow();
	void MoveToOverflow(const FGuid& ItemId);
	void RefreshQuickSlots();
	void RefreshShelfLife();
	void RefreshEncumbrance();
	void ScheduleRefill();
	void SpoilExpiredItems();
	float GetDecayRate(const FQMInventoryEntry& Entry) const;

	// Item actions
	FQMOperationResult CheckUsable(const FQMInventoryEntry& Entry, const FGuid& TargetItem) const;
	void ApplyUse(const FQMItemInstance& Item, const FGuid& TargetItem);
	void StartCooldown(UQMItemDefinition* Item);
	void BreakItem(const FGuid& ItemId);
	void NotifyLost(const FQMItemInstance& Item, bool bSpoiled);
	void SetUsing(UQMInventoryComponent& Opened, bool bUsing);
	FTransform GetDropTransform() const;

	// Requests
	FQMOperationResult ExecuteRequest(const FQMRequest& Request);
	EQMResult CheckRequestAccess(UQMInventoryComponent* Inventory, EQMAccess Access);
	bool ConsumeRequestBudget();
	void PredictMove(const FQMRequest& Request);
	void ResolvePrediction(int32 RequestId, bool bSucceeded);
	void HandleUsersChanged();
	void PlaySoundOnAvatar(const TSoftObjectPtr<class USoundBase>& Sound) const;
	void RememberPlayer();
	void HandlePlayerReady();
	void HandlePlayerLeft();
	void HandleReceivedLocally(UQMItemDefinition* Item, int32 Quantity, EQMAcquireReason Reason);

	// ------------------------------------------------------------------------------------------------- Replicated state

	/** All stacks of all containers, including the contents of bags. */
	UPROPERTY(Replicated, Transient)
	FQMInventoryList Items;

	/** The containers in use. Resolved from the setup when the game starts and changed by gameplay from then on. */
	UPROPERTY(ReplicatedUsing = OnRep_ActiveLayout, Transient)
	FQMInventoryLayout ActiveLayout;

	UPROPERTY(ReplicatedUsing = OnRep_CapacityModifiers, Transient)
	TArray<FQMCapacityModifier> CapacityModifiers;

	UPROPERTY(ReplicatedUsing = OnRep_QuickSlots, Transient)
	TArray<FQMQuickSlot> QuickSlots;

	UPROPERTY(Replicated, Transient)
	TArray<FQMCooldown> Cooldowns;

	/** Recipes the player has learned, in addition to those that everybody knows. */
	UPROPERTY(ReplicatedUsing = OnRep_LearnedRecipes, Transient)
	TArray<TObjectPtr<UQMRecipe>> LearnedRecipes;

	UPROPERTY(ReplicatedUsing = OnRep_UserCount, Transient)
	int32 UserCount = 0;

	UPROPERTY(Replicated, Transient)
	bool bOwnerControlled = false;

	// ------------------------------------------------------------------------------------------------------ Local state

	/** The player on whose behalf the current operation runs, or null while game code acts on its own. */
	static const UQMInventoryComponent* ActingUser;

	/** Innermost transaction this inventory takes part in. */
	FQMInventoryTransaction* ActiveTransaction = nullptr;

	/** Players who have this inventory open. Only known on the server. */
	TArray<TWeakObjectPtr<UQMInventoryComponent>> Users;

	/** Inventories this player has open. Known on the server and on the machine of the player. */
	TArray<TWeakObjectPtr<UQMInventoryComponent>> OpenedInventories;

	/** Set by the trade itself, on the server and on both clients. */
	TWeakObjectPtr<AQMTradeSession> ActiveTrade;

	/** Save id of the player who controlled the character last. By the time a character is destroyed, its player is already gone. */
	FName LastPlayerSaveId;

	/** The player left the game while controlling this character. */
	bool bPlayerLeftGame = false;

	mutable TMap<FGuid, int32> IndexById;
	mutable TMap<FQMContainerId, float> WeightByContainer;
	mutable TMap<FQMContainerId, float> VolumeByContainer;
	mutable TMap<FGuid, float> WeightByItem;
	mutable float CachedCarriedWeight = 0.f;
	mutable bool bIndexDirty = true;
	mutable bool bWeightsDirty = true;

	/** Changes that listeners have not been told about yet. */
	TSet<FGuid> TouchedItems;
	TArray<FQMInventoryEntry> RemovedEntries;
	int32 ChangeDepth = 0;
	bool bLayoutChangePending = false;

	/** The entries are a copy at the moment, and nothing that happens to them is sent to clients. */
	bool bRehearsing = false;

	/** Equipped items and their slots, as last seen by RefreshEquipment. */
	TMap<FGuid, FQMInventoryEntry> KnownEquipment;

	/** Saved items whose definition could not be found. They are written back when saving. */
	TArray<FQMSavedItem> UnresolvedItems;

	/** Moves that are shown before the server has confirmed them. */
	struct FPredictedMove
	{
		int32 RequestId = 0;
		FGuid ItemId;
		FQMSlotRef OldSlot;
		FQMSlotRef NewSlot;
		uint8 OldRotation = 0;
	};
	TArray<FPredictedMove> PredictedMoves;

	FTimerHandle ShelfLifeTimer;
	FTimerHandle RefillTimer;
	float RequestBudget = 0.f;
	double LastRequestTime = 0.0;
	int32 NextRequestId = 1;
	int32 AcquisitionCounter = 0;
	float LastReportedWeight = -1.f;
	float LastReportedMaxWeight = -1.f;
	float AppliedSpeedMultiplier = 1.f;
	int32 LastUserCount = 0;
	bool bContentsInitialized = false;
	bool bLootPending = false;

	/** The layout differs from what clients would work out themselves and has to be sent to them. */
	bool bLayoutCustomized = false;
};
