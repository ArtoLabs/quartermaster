// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Items/QMItemInstance.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "QMStatics.generated.h"

class AQMWorldItem;
class UQMInventoryComponent;
class UQMLootTable;

/** Blueprint functions for everything that does not belong to a particular component. */
UCLASS(meta = (DisplayName = "Quartermaster"))
class QUARTERMASTER_API UQMStatics : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// ------------------------------------------------------------------------------------------------- Finding inventories

	/** The inventory of an actor, or None. For player characters, inventories on their controller or player state are found as well. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster", meta = (DefaultToSelf = "Actor"))
	static UQMInventoryComponent* GetInventory(const AActor* Actor);

	/** The inventory of a player. Clients only know their own. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster", meta = (WorldContext = "WorldContext"))
	static UQMInventoryComponent* GetPlayerInventory(const UObject* WorldContext, int32 PlayerIndex = 0);

	// ------------------------------------------------------------------------------------------------------ Marked assets

	/** True if the asset has been marked as an inventory item. Only marked assets can be picked up and stored. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Items")
	static bool IsInventoryItem(const UObject* Asset);

	/** The item that belongs to a marked asset, or None. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Items")
	static UQMItemDefinition* GetItemOfAsset(const UObject* Asset);

	/** The item an actor can be picked up as, or None. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Items", meta = (DefaultToSelf = "Actor"))
	static UQMItemDefinition* GetItemOfActor(const AActor* Actor);

	/** Finds an item by its id. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Items")
	static UQMItemDefinition* FindItem(FName ItemId);

	// --------------------------------------------------------------------------------------------- Creating items (server)

	/** Creates a new copy of an item, with random stats if the item has any. Give it to a player with Give Item, or spawn it. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Items")
	static FQMItemInstance MakeItem(UQMItemDefinition* Item, int32 Quantity = 1, int32 Level = 0);

	/** Places an item in the world, as if somebody had dropped it there. It lands on the ground below the location. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|World", meta = (WorldContext = "WorldContext"))
	static AActor* SpawnItem(const UObject* WorldContext, const FQMItemInstance& Item, FVector Location);

	/**
	 * Rolls a loot table and places the result in the world, for example when an enemy dies.
	 *
	 * @param Location  Where the items come from. They land on the ground around it.
	 * @param Looter    Player who caused it. Conditions and the luck stat of this player are taken into account. Optional.
	 * @param bAsBag    Everything in one bag that can be opened, instead of separate items.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|World", meta = (WorldContext = "WorldContext", AdvancedDisplay = "Luck,Looter,bAsBag"))
	static TArray<AActor*> SpawnLoot(const UObject* WorldContext, const UQMLootTable* LootTable, FVector Location, int32 Level = 0, float Luck = 0.f, UQMInventoryComponent* Looter = nullptr, bool bAsBag = false);

	// --------------------------------------------------------------------------------------------------- Reading item copies

	/** The name the player has given to the item, or else its display name. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Items")
	static FText GetItemName(const FQMItemInstance& Item);

	/** A numeric value of an item copy, such as its durability or charges. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Items", meta = (Categories = "Quartermaster.Stat"))
	static float GetItemStat(const FQMItemInstance& Item, FGameplayTag Stat, float DefaultValue = 0.f);

	/** Your own data, stored with Set Item Custom Value. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Items", meta = (ReturnDisplayName = "Found"))
	static bool GetItemCustomValue(const FQMItemInstance& Item, FName Key, FString& Value);

	/** Durability between 0 and 1. Items without durability return 1. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Items")
	static float GetItemDurability(const FQMItemInstance& Item);

	/** Value of the whole stack. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Items")
	static float GetItemValue(const FQMItemInstance& Item);

	/** Weight of the whole stack, without the contents of bags. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Items")
	static float GetItemWeight(const FQMItemInstance& Item);

	/** The tags of the item type together with the tags of this copy. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Items")
	static FGameplayTagContainer GetItemTags(const FQMItemInstance& Item);

	/** Whether an item carries a marker, such as Favorite. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Items")
	static bool HasItemFlag(const FQMItemInstance& Item, EQMItemFlags Flag);

	/** False for empty slots and for items whose definition no longer exists. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Items")
	static bool IsItemValid(const FQMItemInstance& Item) { return Item.IsValid(); }

	// ------------------------------------------------------------------------------------------------------------- Money

	/** Worth of all coins in an inventory. Leave the currency empty for the default one. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Money", meta = (AdvancedDisplay = "Currency"))
	static int64 GetMoney(const UQMInventoryComponent* Inventory, FName Currency = NAME_None);

	/** Gives coins worth an amount. Server only. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Money", meta = (AdvancedDisplay = "Currency"))
	static FQMOperationResult GiveMoney(UQMInventoryComponent* Inventory, int64 Amount, FName Currency = NAME_None);

	/** Takes coins worth an amount and gives change. Takes nothing if there is not enough money. Server only. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Money", meta = (AdvancedDisplay = "Currency"))
	static FQMOperationResult TakeMoney(UQMInventoryComponent* Inventory, int64 Amount, FName Currency = NAME_None);

	/** For example "3 Gold, 25 Silver". */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Money", meta = (AdvancedDisplay = "Currency"))
	static FText FormatMoney(int64 Amount, FName Currency = NAME_None);

	// ----------------------------------------------------------------------------------------------------------- Results

	/** True if the operation did at least a part of what was asked. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster")
	static bool Succeeded(const FQMOperationResult& Result) { return Result.Succeeded(); }

	/** A short explanation that can be shown to players, for example "Not enough space". */
	UFUNCTION(BlueprintPure, Category = "Quartermaster")
	static FText GetResultMessage(const FQMOperationResult& Result);

	/**
	 * Creates the result of your own operation, for example for the function Interact of the interface QMInteractable.
	 * Detail replaces the general message for this result, for example "The door is stuck".
	 */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Results", meta = (AdvancedDisplay = "Detail"))
	static FQMOperationResult MakeResult(EQMResult Code, FText Detail);

	/** Refers to a container of an inventory, for example its main container. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Containers", meta = (Categories = "Quartermaster.Container"))
	static FQMContainerId MakeContainerId(FGameplayTag Container) { return FQMContainerId(Container); }

	/** Finds the ground below a point. Returns the point itself if there is none within a few meters. */
	static FVector FindGround(const UWorld& World, const FVector& Location, const AActor* Ignored = nullptr);
};
