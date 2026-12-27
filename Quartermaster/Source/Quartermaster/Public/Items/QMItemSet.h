// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Engine/DataAsset.h"
#include "QMTypes.h"
#include "QMItemSet.generated.h"

/** The bonus for wearing a number of pieces of a set. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMSetBonus
{
	GENERATED_BODY()

	/** Number of pieces that have to be worn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Set", meta = (ClampMin = "1"))
	int32 RequiredPieces = 2;

	/** Additional text in the tooltip, for example what the granted tags do. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Set")
	FText Description;

	/** Bonuses to stats. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Set", meta = (TitleProperty = "Stat"))
	TArray<FQMStatModifier> Modifiers;

	/** Tags the wearer's inventory reports while the bonus is active. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Set")
	FGameplayTagContainer GrantedTags;
};

/** A set of items that belong together. Items join a set through their Set Piece fragment. */
UCLASS(BlueprintType, meta = (DisplayName = "Quartermaster Item Set"))
class QUARTERMASTER_API UQMItemSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Name shown to players. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Set")
	FText DisplayName;

	/** Total number of pieces, shown in the tooltip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Set", meta = (ClampMin = "1"))
	int32 PieceCount = 4;

	/** Bonuses add up: every entry whose piece count is reached is active. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Set", meta = (TitleProperty = "{RequiredPieces}: {Description}"))
	TArray<FQMSetBonus> Bonuses;
};
