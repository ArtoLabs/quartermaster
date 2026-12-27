// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Inventory/QMContainerTypes.h"
#include "Items/QMItemFragment.h"
#include "QMItemFragments.generated.h"

class UQMItemCondition;
class UQMItemEffect;
class UQMItemSet;
class USoundBase;

/** Lets the item be worn or wielded. */
UCLASS(meta = (DisplayName = "Equippable"))
class QUARTERMASTER_API UQMFragment_Equippable : public UQMItemFragment
{
	GENERATED_BODY()

public:
	/** Slots the item can go into. One matching slot is enough. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equippable", meta = (Categories = "Quartermaster.Slot"))
	FGameplayTagContainer Slots;

	/** Slots that must stay empty while the item is equipped, for example the off hand for a two-handed sword. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equippable", meta = (Categories = "Quartermaster.Slot"))
	FGameplayTagContainer BlockedSlots;

	/** Conditions the wearer must meet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Instanced, Category = "Equippable")
	TArray<TObjectPtr<UQMItemCondition>> Requirements;

	/** Tags the wearer's inventory reports while the item is equipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equippable")
	FGameplayTagContainer GrantedTags;

	/** Mesh shown on the character. Uses the item's world mesh if empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visuals", meta = (AllowedClasses = "/Script/Engine.StaticMesh,/Script/Engine.SkeletalMesh"))
	TSoftObjectPtr<UObject> EquippedMesh;

	/** Spawn this actor instead of showing a mesh, for example a weapon with its own logic. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visuals")
	TSoftClassPtr<AActor> EquippedActorClass;

	/** Socket or bone to attach to. Uses the slot's socket if empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visuals")
	FName AttachSocket;

	/** Position, rotation and scale relative to the socket. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visuals")
	FTransform AttachTransform;

	/** Animate a skeletal mesh together with the character, as needed for clothing and armor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visuals")
	bool bFollowCharacterPose = true;

	/** Hide the item on the character, for example for rings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visuals")
	bool bHideWhenEquipped = false;

	/** Played when the item is put on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TSoftObjectPtr<USoundBase> EquipSound;

	virtual void AppendTooltip(const FQMItemInstance& Instance, TArray<FQMTooltipLine>& OutLines) const override;
#if WITH_EDITOR
	virtual void ValidateFragment(const UQMItemDefinition& Item, FDataValidationContext& Context) const override;
#endif
};

/** A modifier that may be rolled when an item is created. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMAffixRoll
{
	GENERATED_BODY()

	/** The stat that is changed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix", meta = (Categories = "Quartermaster.Stat"))
	FGameplayTag Stat;

	/** How the value is applied. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	EQMModifierOp Operation = EQMModifierOp::Add;

	/** Lowest value that can be rolled. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	float MinValue = 1.f;

	/** Highest value that can be rolled. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	float MaxValue = 5.f;

	/** Rolled values are rounded to a multiple of this. 0 disables rounding. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix", meta = (ClampMin = "0"))
	float RoundTo = 1.f;

	/** Chance relative to the other affixes of the item. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix", meta = (ClampMin = "0"))
	float Weight = 1.f;

	/** Only roll on items of at least this level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	int32 MinLevel = 0;
};

/** Stats granted while the item is equipped or socketed, both fixed and randomly rolled. */
UCLASS(meta = (DisplayName = "Stats"))
class QUARTERMASTER_API UQMFragment_Stats : public UQMItemFragment
{
	GENERATED_BODY()

public:
	/** Granted by every copy. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (TitleProperty = "Stat"))
	TArray<FQMStatModifier> Modifiers;

	/** Additive modifiers grow by this fraction per item level. 0.1 adds 10% per level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0"))
	float GrowthPerLevel = 0.f;

	/** Modifiers to choose from when a new copy is created. Each one is used at most once per copy. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Random Stats", meta = (TitleProperty = "Stat"))
	TArray<FQMAffixRoll> RandomModifiers;

	/** Every copy has at least this many random modifiers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Random Stats", meta = (ClampMin = "0"))
	int32 MinRandomModifiers = 0;

	/** Every copy has at most this many, plus those of its rarity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Random Stats", meta = (ClampMin = "0"))
	int32 MaxRandomModifiers = 0;

	virtual void InitializeInstance(FQMItemInstance& Instance, FRandomStream& Random) const override;
	virtual void GetStatModifiers(const FQMItemInstance& Instance, TArray<FQMStatModifier>& OutModifiers) const override;
	virtual void ModifyValue(const FQMItemInstance& Instance, float& InOutValue) const override;
};

/** Lets the item be used: eaten, drunk, read, activated or applied to another item. */
UCLASS(meta = (DisplayName = "Usable"))
class QUARTERMASTER_API UQMFragment_Usable : public UQMItemFragment
{
	GENERATED_BODY()

public:
	/** The word shown for the action, for example "Drink". Defaults to "Use". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Usable")
	FText Verb;

	/** What happens when the item is used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Instanced, Category = "Usable")
	TArray<TObjectPtr<UQMItemEffect>> Effects;

	/** Units consumed by each use. 0 makes the item reusable. Ignored while the item still has charges. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Usable", meta = (ClampMin = "0"))
	int32 ConsumeQuantity = 1;

	/** Number of uses before a unit is consumed. 0 disables charges. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Usable", meta = (ClampMin = "0"))
	int32 MaxCharges = 0;

	/** Seconds before the item can be used again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Usable", meta = (ClampMin = "0", Units = "s"))
	float Cooldown = 0.f;

	/** Items with the same group share their cooldown. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Usable", meta = (Categories = "Quartermaster.Cooldown"))
	FGameplayTag CooldownGroup;

	/** Conditions the user must meet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Instanced, Category = "Usable")
	TArray<TObjectPtr<UQMItemCondition>> Requirements;

	/** The item must be applied to another item, such as a whetstone to a sword. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Usable")
	bool bRequiresTargetItem = false;

	/** Use the item the moment it is picked up instead of storing it, for example a health orb. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Usable")
	bool bUseOnPickup = false;

	/** Played when the item is used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TSoftObjectPtr<USoundBase> UseSound;

	FText GetVerb() const;

	virtual void InitializeInstance(FQMItemInstance& Instance, FRandomStream& Random) const override;
	virtual void AppendTooltip(const FQMItemInstance& Instance, TArray<FQMTooltipLine>& OutLines) const override;
};

UENUM(BlueprintType)
enum class EQMBreakBehavior : uint8
{
	/** The item stays but grants nothing and cannot be used until it is repaired. */
	KeepBroken,
	/** The item is destroyed. */
	Destroy,
	/** The item turns into another one, such as a broken sword. */
	Replace
};

/** Gives the item durability that wears down. */
UCLASS(meta = (DisplayName = "Durability"))
class QUARTERMASTER_API UQMFragment_Durability : public UQMItemFragment
{
	GENERATED_BODY()

public:
	/** Durability of a copy in perfect condition. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability", meta = (ClampMin = "1"))
	float MaxDurability = 100.f;

	/** New copies start with a random share of the maximum in this range. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability", meta = (ClampMin = "0", ClampMax = "1"))
	FVector2D StartingFraction = FVector2D(1.0, 1.0);

	/** What happens when nothing is left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability")
	EQMBreakBehavior WhenBroken = EQMBreakBehavior::KeepBroken;

	/** What the item turns into. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability", meta = (EditCondition = "WhenBroken == EQMBreakBehavior::Replace"))
	TObjectPtr<UQMItemDefinition> BrokenItem;

	/** Durability lost each time the item is used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability", meta = (ClampMin = "0"))
	float WearPerUse = 0.f;

	/** Each repair lowers the maximum by this fraction of the repaired amount. 0 allows unlimited repairs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair", meta = (ClampMin = "0", ClampMax = "1"))
	float MaxLossOnRepair = 0.f;

	/** Materials needed to repair the item from zero to full. Partial repairs cost proportionally less. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair", meta = (TitleProperty = "Item"))
	TArray<FQMItemQuantity> RepairCost;

	/** How much durability affects the value of the item. 1 makes a broken item worthless. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability", meta = (ClampMin = "0", ClampMax = "1"))
	float ValueLoss = 0.75f;

	virtual void InitializeInstance(FQMItemInstance& Instance, FRandomStream& Random) const override;
	virtual void ModifyValue(const FQMItemInstance& Instance, float& InOutValue) const override;
	virtual void AppendTooltip(const FQMItemInstance& Instance, TArray<FQMTooltipLine>& OutLines) const override;
#if WITH_EDITOR
	virtual void ValidateFragment(const UQMItemDefinition& Item, FDataValidationContext& Context) const override;
#endif
};

/** Makes the item spoil over time. */
UCLASS(meta = (DisplayName = "Perishable"))
class QUARTERMASTER_API UQMFragment_Perishable : public UQMItemFragment
{
	GENERATED_BODY()

public:
	/** Seconds until a fresh copy is spoiled, at a decay rate of 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perishable", meta = (ClampMin = "1", Units = "s"))
	float ShelfLife = 1800.f;

	/** What the item turns into when it spoils. It disappears if nothing is set. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perishable")
	TObjectPtr<UQMItemDefinition> SpoilsInto;

	/** Stack copies of different age and average their remaining shelf life. If disabled, only equally fresh copies stack. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perishable")
	bool bStackDifferentAges = true;

	/** The item keeps aging while it lies in the world. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perishable")
	bool bDecaysInWorld = true;

	virtual void InitializeInstance(FQMItemInstance& Instance, FRandomStream& Random) const override;
	virtual bool CanStack(const FQMItemInstance& A, const FQMItemInstance& B) const override;
	virtual void OnStacked(FQMItemInstance& Into, int32 QuantityBefore, const FQMItemInstance& From, int32 MovedQuantity) const override;
};

/** Turns the item into a bag with its own space. The contents travel with the item. */
UCLASS(meta = (DisplayName = "Bag"))
class QUARTERMASTER_API UQMFragment_Bag : public UQMItemFragment
{
	GENERATED_BODY()

public:
	UQMFragment_Bag();

	/** The space inside. Its tag is always Quartermaster.Container.Contents. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bag", meta = (ShowOnlyInnerProperties))
	FQMContainerConfig Container;

	/** Allow bags inside this bag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bag")
	bool bAllowNestedBags = false;

	virtual bool PreventsStacking() const override { return true; }
	virtual void GetContainers(TArray<const FQMContainerConfig*>& OutContainers) const override;
	virtual void PostLoad() override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};

/** Lets other items, such as gems or attachments, be mounted on this one. Their stats add to the item's own. */
UCLASS(meta = (DisplayName = "Sockets"))
class QUARTERMASTER_API UQMFragment_Sockets : public UQMItemFragment
{
	GENERATED_BODY()

public:
	/** One entry per socket. Use the filter of each socket to decide what fits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sockets", meta = (TitleProperty = "DisplayName"))
	TArray<FQMSlotDefinition> Sockets;

	/** Mounted items cannot be taken out again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sockets")
	bool bPermanent = false;

	virtual bool PreventsStacking() const override { return true; }
	virtual void GetContainers(TArray<const FQMContainerConfig*>& OutContainers) const override;

private:
	/** Container settings derived from Sockets, built on first use. */
	mutable FQMContainerConfig SocketContainer;
	mutable bool bSocketContainerBuilt = false;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};

/** Enlarges the inventory while the item is equipped, or simply while it is carried. */
UCLASS(meta = (DisplayName = "Capacity Bonus"))
class QUARTERMASTER_API UQMFragment_CapacityBonus : public UQMItemFragment
{
	GENERATED_BODY()

public:
	/** One entry for each container that gets larger. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capacity Bonus", meta = (TitleProperty = "Container"))
	TArray<FQMCapacityModifier> Bonuses;

	/** Only grant the bonus while the item is equipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capacity Bonus")
	bool bOnlyWhenEquipped = true;

	virtual void AppendTooltip(const FQMItemInstance& Instance, TArray<FQMTooltipLine>& OutLines) const override;
};

/** Makes the item count as money. */
UCLASS(meta = (DisplayName = "Currency"))
class QUARTERMASTER_API UQMFragment_Currency : public UQMItemFragment
{
	GENERATED_BODY()

public:
	/** Coins of the same family convert into each other. Leave empty for the default currency. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Currency")
	FName CurrencyName;

	/** Worth of one unit in the smallest denomination. For example copper 1, silver 100, gold 10000. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Currency", meta = (ClampMin = "1"))
	int32 UnitValue = 1;

	/** Name of the coin in an amount, such as "Gold" in "12 Gold, 5 Silver". Leave empty to use the name of the item. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Currency")
	FText ShortName;
};

/** Opens locked containers. */
UCLASS(meta = (DisplayName = "Key"))
class QUARTERMASTER_API UQMFragment_Key : public UQMItemFragment
{
	GENERATED_BODY()

public:
	/** Locks this key opens. A parent tag opens every lock below it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Key", meta = (Categories = "Quartermaster.Lock"))
	FGameplayTagContainer Opens;

	/** The key is used up when it opens something. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Key")
	bool bConsumed = false;
};

/** Makes the item part of a set that grants bonuses when several pieces are equipped. */
UCLASS(meta = (DisplayName = "Set Piece"))
class QUARTERMASTER_API UQMFragment_SetPiece : public UQMItemFragment
{
	GENERATED_BODY()

public:
	/** The set the item belongs to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Set")
	TObjectPtr<UQMItemSet> Set;
};

/** Lets the item be dismantled into materials. */
UCLASS(meta = (DisplayName = "Salvageable"))
class QUARTERMASTER_API UQMFragment_Salvage : public UQMItemFragment
{
	GENERATED_BODY()

public:
	/** What the item consists of. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Salvage", meta = (TitleProperty = "Item"))
	TArray<FQMItemQuantity> Materials;

	/** Fraction of each material that is recovered from an item in perfect condition. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Salvage", meta = (ClampMin = "0", ClampMax = "1"))
	float Yield = 1.f;

	/** Worn items yield proportionally less. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Salvage")
	bool bScaleWithDurability = true;
};

/** Text that can be read from the inventory, such as a letter or a book. */
UCLASS(meta = (DisplayName = "Readable"))
class QUARTERMASTER_API UQMFragment_Readable : public UQMItemFragment
{
	GENERATED_BODY()

public:
	/** One entry per page. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Readable", meta = (MultiLine = "true"))
	TArray<FText> Pages;
};
