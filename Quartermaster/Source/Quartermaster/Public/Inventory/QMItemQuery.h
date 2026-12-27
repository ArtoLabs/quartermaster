// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "QMTypes.h"
#include "QMItemQuery.generated.h"

class UQMItemDefinition;
struct FQMItemInstance;

/** Describes a set of items. Every field that is set narrows the result; an empty query matches everything. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMItemQuery
{
	GENERATED_BODY()

	/** A particular item. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Query")
	TObjectPtr<UQMItemDefinition> Item;

	/** Matches the item's tags, category and rarity as well as the tags of the individual copy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Query")
	FGameplayTagQuery Tags;

	/** The item must have at least one of these tags. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Query")
	FGameplayTagContainer AnyTags;

	/** Only items of this rarity or a higher one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Query", meta = (Categories = "Quartermaster.Rarity"))
	FGameplayTag MinRarity;

	/** Matches parts of the item's name, ignoring case. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Query")
	FString NameContains;

	/** Only items that have all of these markers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Query", meta = (Bitmask, BitmaskEnum = "/Script/Quartermaster.EQMItemFlags"))
	int32 RequiredFlags = 0;

	/** Only items that have none of these markers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Query", meta = (Bitmask, BitmaskEnum = "/Script/Quartermaster.EQMItemFlags"))
	int32 ExcludedFlags = 0;

	bool Matches(const FQMItemInstance& Instance) const;

	static FQMItemQuery ForItem(UQMItemDefinition* Item);
	static FQMItemQuery ForAnyTag(const FGameplayTag& Tag);
};
