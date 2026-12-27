// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "QMTags.h"
#include "QMTypes.h"
#include "QMContainerTypes.generated.h"

class UQMContainerRule;
class UTexture2D;

/** Describes one particular slot of a container, for example the helmet slot. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMSlotDefinition
{
	GENERATED_BODY()

	/** For equipment: what kind of slot this is. Items go into slots whose tag they list. Several slots may share a tag, for example two rings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slot", meta = (Categories = "Quartermaster.Slot"))
	FGameplayTag SlotTag;

	/** Name shown to players. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slot")
	FText DisplayName;

	/** Only items that match this query may be placed here. Leave empty to accept everything the container accepts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slot")
	FGameplayTagQuery Accepts;

	/** Shown while the slot is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slot")
	TSoftObjectPtr<UTexture2D> EmptyIcon;

	/** Socket or bone that items worn in this slot attach to, unless the item names one itself. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slot")
	FName AttachSocket;
};

/** Settings of one container. An inventory can have any number of them. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMContainerConfig
{
	GENERATED_BODY()

	/** Identifies the container within its inventory. Must be unique there. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Container", meta = (Categories = "Quartermaster.Container"))
	FGameplayTag Tag = QMTags::Container_Main.GetTag();

	/** Name shown to players. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Container")
	FText DisplayName;

	/** How the items are arranged. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Container")
	EQMContainerLayout Layout = EQMContainerLayout::Slots;

	/** Number of slots. For lists this is the maximum number of stacks, where 0 means unlimited. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Container", meta = (ClampMin = "0", ClampMax = "10000", EditCondition = "Layout != EQMContainerLayout::Grid", EditConditionHides))
	int32 SlotCount = 24;

	/** Width of the grid. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Container", meta = (ClampMin = "1", ClampMax = "100", EditCondition = "Layout == EQMContainerLayout::Grid", EditConditionHides))
	int32 Columns = 10;

	/** Height of the grid. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Container", meta = (ClampMin = "1", ClampMax = "100", EditCondition = "Layout == EQMContainerLayout::Grid", EditConditionHides))
	int32 Rows = 6;

	/** Gives the first slots a meaning of their own, such as Head or Main Hand. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Container", meta = (TitleProperty = "SlotTag"))
	TArray<FQMSlotDefinition> NamedSlots;

	/** Items in this container count as equipped: they show up on the character and grant their stats. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Container")
	bool bIsEquipment = false;

	/** Maximum total weight of the contents. 0 means unlimited. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Limits", meta = (ClampMin = "0", Units = "kg"))
	float MaxWeight = 0.f;

	/** Maximum total volume of the contents, in liters. 0 means unlimited. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Limits", meta = (ClampMin = "0"))
	float MaxVolume = 0.f;

	/** How much of the contents' weight is passed on to whoever carries this container. 0 makes it weightless, like a bag of holding. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Limits", meta = (ClampMin = "0"))
	float WeightMultiplier = 1.f;

	/** Makes stacks in this container larger or smaller than the item type allows elsewhere. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Limits", meta = (ClampMin = "0.01"))
	float StackSizeMultiplier = 1.f;

	/** Fixed maximum stack size for everything in this container. 0 uses the item type's own size. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Limits", meta = (ClampMin = "0"))
	int32 StackSizeOverride = 0;

	/** Only items that match this query are accepted. Leave empty to accept everything. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Filter")
	FGameplayTagQuery Accepts;

	/** Items with any of these tags are refused. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Filter")
	FGameplayTagContainer Rejects;

	/** Additional checks, including your own. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Instanced, NotReplicated, Category = "Filter")
	TArray<TObjectPtr<UQMContainerRule>> Rules;

	/** How fast perishable items age in here. 1 is normal, 0.25 is a refrigerator, 0 stops time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior", meta = (ClampMin = "0"))
	float DecayRate = 1.f;

	/** When items are added without naming a container, containers with a higher priority are tried first. Negative values are never used automatically. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior")
	int32 AutoPlacePriority = 0;

	/** If disabled, items can be taken out but not put in by players. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior")
	bool bAllowInsert = true;

	/** Leaves this container out of "take all", "store all" and similar bulk actions. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior")
	bool bExcludeFromBulkActions = false;

	/** Does not show the container in the built-in UI. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior")
	bool bHiddenInUI = false;

	bool IsUnlimitedList() const { return Layout == EQMContainerLayout::List && SlotCount <= 0; }

	/** Convenience constructors for the common cases. */
	static FQMContainerConfig MakeSlots(const FGameplayTag& InTag, const FText& InName, int32 InSlotCount);
	static FQMContainerConfig MakeGrid(const FGameplayTag& InTag, const FText& InName, int32 InColumns, int32 InRows);
	static FQMContainerConfig MakeList(const FGameplayTag& InTag, const FText& InName, int32 MaxEntries = 0);
};

/** What carrying too much does to a character. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMEncumbranceLevel
{
	GENERATED_BODY()

	/** Applies once the carried weight exceeds this fraction of the carry limit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Encumbrance", meta = (ClampMin = "0"))
	float WeightFraction = 1.f;

	/** Multiplies the walking speed of characters. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Encumbrance", meta = (ClampMin = "0", ClampMax = "2"))
	float SpeedMultiplier = 0.5f;

	/** Shown to players, for example "Overloaded". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Encumbrance")
	FText DisplayName;
};

/** The complete shape of an inventory: its containers and the limits that apply to all of them together. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMInventoryLayout
{
	GENERATED_BODY()

	/** The containers of the inventory, in the order in which they are shown. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (TitleProperty = "Tag"))
	TArray<FQMContainerConfig> Containers;

	/** Maximum weight that can be carried in total. 0 means unlimited. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "0", Units = "kg"))
	float MaxCarryWeight = 0.f;

	/** If enabled, items can still be added beyond the carry limit, and the encumbrance levels take effect. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout")
	bool bAllowOverweight = false;

	/** Penalties for carrying a lot. The highest level that is reached applies. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (TitleProperty = "DisplayName"))
	TArray<FQMEncumbranceLevel> EncumbranceLevels;

	/** Number of quick slots. A quick slot points to an item and lets the player use it with one key. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "0", ClampMax = "10"))
	int32 QuickSlotCount = 0;

	const FQMContainerConfig* FindContainer(const FGameplayTag& Tag) const;
	FQMContainerConfig* FindContainer(const FGameplayTag& Tag);

	/** Containers, equipment slots, wallet and quick slots suitable for a player character. */
	static FQMInventoryLayout MakePlayerDefault(int32 MainSlots);

	/** A single container, suitable for chests and other world objects. */
	static FQMInventoryLayout MakeStorageDefault(int32 MainSlots);
};

/** A temporary or permanent change to the size of a container, for example from wearing a backpack. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMCapacityModifier
{
	GENERATED_BODY()

	/** The item that grants this bonus. Not set for bonuses that were added by code. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Capacity")
	FGuid SourceItem;

	/** Identifies the modifier so it can be replaced or removed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Capacity")
	FName Source;

	/** The container that gets larger. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Capacity", meta = (Categories = "Quartermaster.Container"))
	FGameplayTag Container = QMTags::Container_Main.GetTag();

	/** Additional slots. Not used by grids. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Capacity")
	int32 BonusSlots = 0;

	/** Extra rows for grid containers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Capacity")
	int32 BonusRows = 0;

	/** Extra weight limit of the container. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Capacity", meta = (Units = "kg"))
	float BonusContainerWeight = 0.f;

	/** Extra weight the whole inventory can carry. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Capacity", meta = (Units = "kg"))
	float BonusCarryWeight = 0.f;

	bool HasSameEffect(const FQMCapacityModifier& Other) const
	{
		return Container == Other.Container && BonusSlots == Other.BonusSlots && BonusRows == Other.BonusRows
			&& BonusContainerWeight == Other.BonusContainerWeight && BonusCarryWeight == Other.BonusCarryWeight;
	}
};
