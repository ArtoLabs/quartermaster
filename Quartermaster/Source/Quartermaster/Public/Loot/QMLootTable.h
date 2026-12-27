// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Engine/DataAsset.h"
#include "Items/QMItemInstance.h"
#include "QMLootTable.generated.h"

class AActor;
class UQMInventoryComponent;
class UQMItemCondition;
class UQMLootTable;

/** One possible result of a roll. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMLootEntry
{
	GENERATED_BODY()

	/** The item to give. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
	TObjectPtr<UQMItemDefinition> Item;

	/** Rolls another table instead of giving an item. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
	TObjectPtr<UQMLootTable> Table;

	/** Chance relative to the other entries of the pool. An entry with weight 2 is twice as likely as one with weight 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0"))
	float Weight = 1.f;

	/** Least number of units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0"))
	int32 MinQuantity = 1;

	/** Largest number of units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "1"))
	int32 MaxQuantity = 1;

	/** Each point of luck adds this fraction to the weight. Use it for rare entries, so that luck shifts the odds towards them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AdvancedDisplay, Category = "Loot")
	float WeightPerLuck = 0.f;

	/** Only available from this level on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AdvancedDisplay, Category = "Loot", meta = (ClampMin = "0"))
	int32 MinLevel = 0;

	/** Not available above this level. 0 means no limit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AdvancedDisplay, Category = "Loot", meta = (ClampMin = "0"))
	int32 MaxLevel = 0;

	/** Conditions the looting player must meet. Ignored if the loot is rolled without a player. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Instanced, AdvancedDisplay, Category = "Loot")
	TArray<TObjectPtr<UQMItemCondition>> Conditions;
};

/** A group of entries that is rolled independently of the other groups. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMLootPool
{
	GENERATED_BODY()

	/** Only for your own orientation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
	FName Name;

	/** Chance that this pool gives anything at all. 1 is always. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0", ClampMax = "1"))
	float Chance = 1.f;

	/** How many entries are drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0"))
	int32 MinRolls = 1;

	/** Upper limit if the number of draws is random. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0"))
	int32 MaxRolls = 1;

	/** Weight of drawing nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0"))
	float NothingWeight = 0.f;

	/** Allows the same entry to be drawn more than once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
	bool bAllowDuplicates = true;

	/** Gives every entry once instead of drawing. Use it for guaranteed loot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
	bool bGiveAll = false;

	/** What can be drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (TitleProperty = "{Item}{Table} x{MinQuantity}-{MaxQuantity} ({Weight})"))
	TArray<FQMLootEntry> Entries;
};

/** Random items for chests, enemies and loot boxes. */
UCLASS(BlueprintType, meta = (DisplayName = "Quartermaster Loot Table"))
class QUARTERMASTER_API UQMLootTable : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Every pool is rolled on its own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (TitleProperty = "Name"))
	TArray<FQMLootPool> Pools;

	/**
	 * Rolls the table.
	 *
	 * @param Level   Unlocks entries and scales items.
	 * @param Luck    Shifts the odds towards entries that react to luck.
	 * @param Seed    The same seed always gives the same loot. 0 uses a random seed.
	 * @param Looter  Player whose conditions are checked and whose luck stat is added. Optional.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Loot", meta = (AdvancedDisplay = "Seed,Looter"))
	TArray<FQMItemInstance> Roll(int32 Level = 0, float Luck = 0.f, int32 Seed = 0, UQMInventoryComponent* Looter = nullptr) const;

	/** Same as above, with a random stream of your own. Results are added to OutItems. */
	void RollInto(FRandomStream& Random, int32 Level, float Luck, UQMInventoryComponent* Looter, TArray<FQMItemInstance>& OutItems) const;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
	/** Rolls the table 1000 times and lists what came out in the message log. */
	UFUNCTION(CallInEditor, Category = "Loot", meta = (DisplayName = "Simulate 1000 Rolls"))
	void Simulate();

	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

private:
	void RollRecursive(FRandomStream& Random, int32 Level, float Luck, UQMInventoryComponent* Looter, TArray<FQMItemInstance>& OutItems, int32 Depth) const;
};
