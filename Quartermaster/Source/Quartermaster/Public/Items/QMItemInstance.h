// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "QMTypes.h"
#include "QMItemInstance.generated.h"

class UQMItemDefinition;
class UQMItemFragment;

/** A free-form value attached to an item instance under a name of your choice. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMCustomValue
{
	GENERATED_BODY()

	/** Name of the value. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quartermaster")
	FName Key;

	/** The value itself. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quartermaster")
	FString Value;
};

/**
 * Remaining shelf life of a perishable item. Stored as "this much was left at that time" so it never needs to be updated
 * or replicated while it counts down.
 */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMShelfLife
{
	GENERATED_BODY()

	/** Seconds that were left at TimeStamp, measured at a decay rate of 1. Negative if the item does not perish. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	float Remaining = -1.f;

	/** How fast the item currently ages. 0 pauses it, 0.25 is a refrigerator. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	float Rate = 1.f;

	/** Server world time, in seconds, at which Remaining was measured. */
	UPROPERTY(SaveGame)
	double TimeStamp = 0.0;

	bool IsPerishable() const { return Remaining >= 0.f; }

	/** Seconds of shelf life left at the given server time, at a decay rate of 1. */
	float GetRemaining(double Now) const { return IsPerishable() ? FMath::Max(0.f, Remaining - static_cast<float>(FMath::Max(0.0, Now - TimeStamp)) * Rate) : -1.f; }

	/** Seconds of real time until the item spoils, or a negative value if it never does. */
	float GetTimeUntilSpoiled(double Now) const { return (IsPerishable() && Rate > UE_SMALL_NUMBER) ? GetRemaining(Now) / Rate : -1.f; }

	/** Continues aging at a new rate from now on. */
	void Rebase(double Now, float NewRate)
	{
		if (IsPerishable())
		{
			Remaining = GetRemaining(Now);
			TimeStamp = Now;
			Rate = NewRate;
		}
	}
};

/** Everything about an item that can differ between two copies of the same item type. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMItemState
{
	GENERATED_BODY()

	/** Numeric per-instance values such as durability and charges. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quartermaster")
	TArray<FQMStat> Stats;

	/** Modifiers that were rolled for this particular copy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quartermaster")
	TArray<FQMStatModifier> Affixes;

	/** Tags that apply to this copy only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quartermaster")
	FGameplayTagContainer Tags;

	/** Your own data. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quartermaster")
	TArray<FQMCustomValue> CustomData;

	/** A name given by the player. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quartermaster")
	FString CustomName;

	/** Identity of the player this copy is bound to. Empty if it is not bound. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FString BoundTo;

	/** Level of this copy. Decides about random stats and about their growth. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quartermaster")
	int32 Level = 0;

	/** How long the item stays fresh. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FQMShelfLife ShelfLife;

	/**
	 * Saved properties of the actor this item was picked up as, so that dropping it brings back the same actor.
	 * Only the server needs it, so it is never sent to clients.
	 */
	UPROPERTY(NotReplicated, SaveGame)
	TArray<uint8> ActorData;

	float GetStat(const FGameplayTag& Tag, float DefaultValue = 0.f) const;
	bool HasStat(const FGameplayTag& Tag) const;
	void SetStat(const FGameplayTag& Tag, float Value);
	void RemoveStat(const FGameplayTag& Tag);

	const FString* FindCustomValue(FName Key) const;
	/** An empty value removes the entry. */
	void SetCustomValue(FName Key, const FString& Value);

	/** True if two copies with these states are interchangeable. Shelf life is handled by the perishable fragment. */
	bool IsEquivalent(const FQMItemState& Other) const;
};

/** A stack of items: what it is, how many there are, and the state shared by every unit in the stack. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMItemInstance
{
	GENERATED_BODY()

	/** Identifies this stack for as long as it exists, including while it moves between inventories. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	FGuid Id;

	/** What kind of item it is. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	TObjectPtr<UQMItemDefinition> Definition;

	/** Units in the stack. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	int32 Quantity = 0;

	/** Markers such as Favorite. Use Has Item Flag to check them. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (Bitmask, BitmaskEnum = "/Script/Quartermaster.EQMItemFlags"))
	uint8 Flags = 0;

	/** Counts up with every item an inventory receives. Used to sort by newest. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	int32 AcquisitionOrder = 0;

	/** What distinguishes this stack from others of the same item. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	FQMItemState State;

	bool IsValid() const { return Definition != nullptr && Quantity > 0; }

	bool HasFlag(EQMItemFlags Flag) const { return EnumHasAnyFlags(static_cast<EQMItemFlags>(Flags), Flag); }
	void SetFlag(EQMItemFlags Flag, bool bSet) { Flags = static_cast<uint8>(bSet ? (static_cast<EQMItemFlags>(Flags) | Flag) : (static_cast<EQMItemFlags>(Flags) & ~Flag)); }

	/** Player-given name if there is one, otherwise the name of the item type. */
	FText GetDisplayName() const;

	/** Weight of the whole stack, without the contents of containers. */
	float GetStackWeight() const;
	float GetStackVolume() const;

	/** Value of a single unit, including the effect of rarity, durability and affixes. */
	float GetUnitValue() const;

	/** All tags that filters look at: the item type's tags, category and rarity plus the tags of this copy. */
	FGameplayTagContainer GetAllTags() const;

	/** True if units of Other can be added to this stack. Does not look at the maximum stack size. */
	bool CanStackWith(const FQMItemInstance& Other) const;

	/** Durability between 0 and 1. Items without durability return 1. */
	float GetDurabilityFraction() const;
	bool IsBroken() const;

	/** All modifiers this copy grants while equipped: from the item type and from its rolled affixes. */
	void GetStatModifiers(TArray<FQMStatModifier>& OutModifiers) const;
};
