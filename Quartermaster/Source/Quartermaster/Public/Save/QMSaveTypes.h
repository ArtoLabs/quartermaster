// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Inventory/QMContainerTypes.h"
#include "Items/QMItemInstance.h"
#include "QMVersion.h"
#include "UObject/SoftObjectPath.h"
#include "QMSaveTypes.generated.h"

/** An item stack as it is written to a save game. Refers to its definition by name, so saves survive moved assets. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMSavedItem
{
	GENERATED_BODY()

	/** Item Id of the definition. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FName Item;

	/** Asset path of the definition, used if no item with this id is registered. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FSoftObjectPath DefinitionPath;

	/** The id of the stack. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FGuid Id;

	/** Units in the stack. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	int32 Quantity = 0;

	UPROPERTY(SaveGame)
	uint8 Flags = 0;

	UPROPERTY(SaveGame)
	int32 AcquisitionOrder = 0;

	/** Where it was. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FQMSlotRef Slot;

	UPROPERTY(SaveGame)
	uint8 Rotation = 0;

	/** The shelf life in here is measured at the moment of saving. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FQMItemState State;

	/** Copies everything except the position. */
	void Capture(const FQMItemInstance& Instance, double ServerTime);

	/** Returns an instance without a definition if the item does not exist anymore. */
	FQMItemInstance MakeInstance(double ServerTime) const;
};

USTRUCT()
struct QUARTERMASTER_API FQMSavedQuickSlot
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	FGuid ItemId;

	UPROPERTY(SaveGame)
	FName Item;
};

/** Complete contents of one inventory. Can be stored in any save game object. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMInventorySaveData
{
	GENERATED_BODY()

	/** Format of the data. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	int32 Version = QM_SAVE_VERSION;

	/** Real time at which the data was captured, in UTC. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FDateTime SavedAt = FDateTime(0);

	/** Everything that was in the inventory. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	TArray<FQMSavedItem> Items;

	UPROPERTY(SaveGame)
	TArray<FQMSavedQuickSlot> QuickSlots;

	/** Permanent capacity bonuses. Bonuses from items are worked out again when the data is loaded. */
	UPROPERTY(SaveGame)
	TArray<FQMCapacityModifier> CapacityModifiers;

	/** Asset paths of the recipes the player has learned. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	TArray<FSoftObjectPath> LearnedRecipes;

	UPROPERTY(SaveGame)
	int32 AcquisitionCounter = 0;

	/** Whether the inventory was locked. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	bool bLocked = false;

	/** Nobody has opened the inventory yet, so its starting loot has not been rolled. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	bool bLootPending = false;

	/** False for data that was never filled in. */
	UPROPERTY(SaveGame)
	bool bIsValid = false;
};

/** Something that lies in the world because it was dropped there. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMSavedDrop
{
	GENERATED_BODY()

	/** Package name of the level. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FName Level;

	/** Where it lies. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FTransform Transform;

	/** Set if the item had turned back into the actor it was made from. World items store everything they contain below. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FQMSavedItem ActorItem;

	/** What it consists of. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FQMInventorySaveData Contents;
};

/**
 * Everything Quartermaster knows about a playthrough: the contents of all inventories, what was dropped, and what was picked
 * up, in every level that has been visited. Add a variable of this type to your own save game object, or let the save
 * subsystem handle the files for you.
 */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMWorldSaveData
{
	GENERATED_BODY()

	/** Format of the data. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	int32 Version = QM_SAVE_VERSION;

	/** Contents by save id. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	TMap<FName, FQMInventorySaveData> Inventories;

	/** Actors that were placed in a level and are gone now, because a player picked them up. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	TSet<FName> RemovedActors;

	/** Items lying in the world that do not belong to the level. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	TArray<FQMSavedDrop> Drops;

	bool IsEmpty() const { return Inventories.Num() == 0 && RemovedActors.Num() == 0 && Drops.Num() == 0; }
};
