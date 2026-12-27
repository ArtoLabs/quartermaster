// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Inventory/QMContainerTypes.h"
#include "Items/QMItemInstance.h"
#include "UObject/Object.h"
#include "QMItemEffect.generated.h"

class AActor;
class UAnimMontage;
class UQMInventoryComponent;
class UQMLootTable;
class UQMRecipe;
class USoundBase;

/** Who uses an item, from where, and on what. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMUseContext
{
	GENERATED_BODY()

	/** The actor using the item, usually the player's pawn. */
	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	TObjectPtr<AActor> User;

	/** The inventory of the user. */
	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	TObjectPtr<UQMInventoryComponent> Inventory;

	/** A copy of the item as it was when it was used. */
	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	FQMItemInstance Item;

	/** Another item in the same inventory that this one is used on, for example the sword a whetstone is applied to. */
	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	FGuid TargetItem;
};

/** Something that happens on the server when an item is used. Create your own in Blueprint or C++. */
UCLASS(Abstract, Blueprintable, BlueprintType, DefaultToInstanced, EditInlineNew, CollapseCategories)
class QUARTERMASTER_API UQMItemEffect : public UObject
{
	GENERATED_BODY()

public:
	/** Checked before anything is consumed. If any effect returns false, the item is not used. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quartermaster")
	bool CanApply(const FQMUseContext& Context) const;

	/** What happens. Called on the server. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quartermaster")
	void Apply(const FQMUseContext& Context) const;

	/** Shown in the tooltip, for example "Restores 50 health". */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quartermaster")
	FText GetDescription() const;

	virtual UWorld* GetWorld() const override;
};

/**
 * Changes a stat such as health on the user. The change is offered to the user and its components through
 * IQMStatReceiver, and announced through the inventory's OnStatEffect event, so it works with any health system.
 */
UCLASS(meta = (DisplayName = "Modify Stat"))
class QUARTERMASTER_API UQMEffect_ModifyStat : public UQMItemEffect
{
	GENERATED_BODY()

public:
	/** The stat to change, for example Health. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (Categories = "Quartermaster.Stat"))
	FGameplayTag Stat = QMTags::Stat_Health.GetTag();

	/** How much it changes. Negative values take something away. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	float Amount = 25.f;

	/** Spread the amount over this many seconds. 0 applies it at once. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0", Units = "s"))
	float Duration = 0.f;

	virtual void Apply_Implementation(const FQMUseContext& Context) const override;
	virtual FText GetDescription_Implementation() const override;
};

/** Applies engine damage to the user, for poisons and cursed items. */
UCLASS(meta = (DisplayName = "Damage User"))
class QUARTERMASTER_API UQMEffect_Damage : public UQMItemEffect
{
	GENERATED_BODY()

public:
	/** Amount of damage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0"))
	float Damage = 10.f;

	virtual void Apply_Implementation(const FQMUseContext& Context) const override;
	virtual FText GetDescription_Implementation() const override;
};

/** Gives items or rolls a loot table. Turns an item into a loot box, a coin purse or a seed packet. */
UCLASS(meta = (DisplayName = "Give Items"))
class QUARTERMASTER_API UQMEffect_GiveItems : public UQMItemEffect
{
	GENERATED_BODY()

public:
	/** What the user always receives. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (TitleProperty = "Item"))
	TArray<FQMItemQuantity> Items;

	/** Random items in addition. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	TObjectPtr<UQMLootTable> LootTable;

	virtual void Apply_Implementation(const FQMUseContext& Context) const override;
	virtual FText GetDescription_Implementation() const override;
};

/** Spawns an actor in front of the user, for example a placed campfire or a thrown grenade. */
UCLASS(meta = (DisplayName = "Spawn Actor"))
class QUARTERMASTER_API UQMEffect_SpawnActor : public UQMItemEffect
{
	GENERATED_BODY()

public:
	/** The actor to spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	TSoftClassPtr<AActor> ActorClass;

	/** Where to spawn, relative to the user. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	FTransform RelativeTransform = FTransform(FVector(150.f, 0.f, 0.f));

	/** Move the spawn point down onto the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	bool bSnapToGround = true;

	virtual bool CanApply_Implementation(const FQMUseContext& Context) const override;
	virtual void Apply_Implementation(const FQMUseContext& Context) const override;
};

/** Restores durability, either of the item it is used on or of everything the user has equipped. */
UCLASS(meta = (DisplayName = "Repair"))
class QUARTERMASTER_API UQMEffect_Repair : public UQMItemEffect
{
	GENERATED_BODY()

public:
	/** Durability that is restored. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0"))
	float Amount = 25.f;

	/** Repair all equipped items instead of a single target. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	bool bAllEquipped = false;

	virtual bool CanApply_Implementation(const FQMUseContext& Context) const override;
	virtual void Apply_Implementation(const FQMUseContext& Context) const override;
	virtual FText GetDescription_Implementation() const override;
};

/** Permanently enlarges the user's inventory. */
UCLASS(meta = (DisplayName = "Expand Inventory"))
class QUARTERMASTER_API UQMEffect_ExpandInventory : public UQMItemEffect
{
	GENERATED_BODY()

public:
	/** Source is filled in automatically and adds up with each use. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	FQMCapacityModifier Bonus;

	virtual void Apply_Implementation(const FQMUseContext& Context) const override;
	virtual FText GetDescription_Implementation() const override;
};

/** Teaches the user crafting recipes. */
UCLASS(meta = (DisplayName = "Learn Recipes"))
class QUARTERMASTER_API UQMEffect_LearnRecipes : public UQMItemEffect
{
	GENERATED_BODY()

public:
	/** The recipes to learn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	TArray<TObjectPtr<UQMRecipe>> Recipes;

	virtual bool CanApply_Implementation(const FQMUseContext& Context) const override;
	virtual void Apply_Implementation(const FQMUseContext& Context) const override;
	virtual FText GetDescription_Implementation() const override;
};

/** Improves the item it is used on: raises its level, adds modifiers or rolls its random stats again. */
UCLASS(meta = (DisplayName = "Upgrade Item"))
class QUARTERMASTER_API UQMEffect_UpgradeItem : public UQMItemEffect
{
	GENERATED_BODY()

public:
	/** Levels to add to the item. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	int32 Levels = 1;

	/** Items at this level cannot be improved any further. 0 means there is no limit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0"))
	int32 MaxLevel = 0;

	/** Added to the item's own modifiers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (TitleProperty = "Stat"))
	TArray<FQMStatModifier> AddedModifiers;

	/** Throws away the item's random modifiers and rolls new ones. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	bool bRerollRandomStats = false;

	/** Only works on items with one of these tags. Leave empty to allow all items that can be equipped. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	FGameplayTagContainer ItemTags;

	virtual bool CanApply_Implementation(const FQMUseContext& Context) const override;
	virtual void Apply_Implementation(const FQMUseContext& Context) const override;
	virtual FText GetDescription_Implementation() const override;
};

/**
 * Calls a Blueprint or C++ function on the user or one of its components by name. The function may take no parameter,
 * or a single number that receives Magnitude. Connects items to existing code without writing a new effect.
 */
UCLASS(meta = (DisplayName = "Call Function"))
class QUARTERMASTER_API UQMEffect_CallFunction : public UQMItemEffect
{
	GENERATED_BODY()

public:
	/** Name of the function, as it appears in the Blueprint or in the code. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	FName FunctionName;

	/** Passed to the function if it has a number as its parameter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	float Magnitude = 0.f;

	/** Shown in the tooltip. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	FText Description;

	virtual bool CanApply_Implementation(const FQMUseContext& Context) const override;
	virtual void Apply_Implementation(const FQMUseContext& Context) const override;
	virtual FText GetDescription_Implementation() const override { return Description; }

private:
	/** Finds the function on the actor or its components and checks that its signature is supported. */
	UFunction* FindTargetFunction(AActor* Actor, UObject*& OutTarget) const;
};
