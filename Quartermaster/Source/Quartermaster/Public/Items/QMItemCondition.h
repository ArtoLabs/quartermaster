// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "QMTypes.h"
#include "UObject/Object.h"
#include "QMItemCondition.generated.h"

class AActor;
class UQMInventoryComponent;
class UQMItemDefinition;

/**
 * A yes/no check that can be attached to equipment, usable items, recipes, loot and containers.
 * Create your own in Blueprint or C++ by overriding IsMet.
 */
UCLASS(Abstract, Blueprintable, BlueprintType, DefaultToInstanced, EditInlineNew, CollapseCategories)
class QUARTERMASTER_API UQMItemCondition : public UObject
{
	GENERATED_BODY()

public:
	/**
	 * @param Actor      The actor the check is about, usually the player's pawn. Can be null.
	 * @param Inventory  That actor's inventory. Can be null.
	 */
	/** Return whether the actor fulfills the condition. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quartermaster")
	bool IsMet(AActor* Actor, UQMInventoryComponent* Inventory) const;

	/** Shown to the player when the check fails, for example "Requires level 10". */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quartermaster")
	FText GetRequirementText() const;

	virtual UWorld* GetWorld() const override;

	/** Checks a list of conditions. OutUnmet receives the text of the first one that fails. */
	static bool AreAllMet(const TArray<TObjectPtr<UQMItemCondition>>& Conditions, AActor* Actor, UQMInventoryComponent* Inventory, FText* OutUnmet = nullptr);
};

/** Requires a number of items to be in the inventory. */
UCLASS(meta = (DisplayName = "Has Item"))
class QUARTERMASTER_API UQMCondition_HasItem : public UQMItemCondition
{
	GENERATED_BODY()

public:
	/** The item that has to be in the inventory. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition")
	TObjectPtr<UQMItemDefinition> Item;

	/** How many units are needed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition", meta = (ClampMin = "1"))
	int32 Quantity = 1;

	virtual bool IsMet_Implementation(AActor* Actor, UQMInventoryComponent* Inventory) const override;
	virtual FText GetRequirementText_Implementation() const override;
};

/** Requires the actor to own gameplay tags. Works with every actor that implements the gameplay tag asset interface. */
UCLASS(meta = (DisplayName = "Has Gameplay Tags"))
class QUARTERMASTER_API UQMCondition_HasTags : public UQMItemCondition
{
	GENERATED_BODY()

public:
	/** All of these are needed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition")
	FGameplayTagContainer RequiredTags;

	/** None of these may be there. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition")
	FGameplayTagContainer BlockedTags;

	/** Overrides the automatically generated text. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition")
	FText RequirementText;

	virtual bool IsMet_Implementation(AActor* Actor, UQMInventoryComponent* Inventory) const override;
	virtual FText GetRequirementText_Implementation() const override;
};

/** Requires the total of a stat from all equipped items to reach a value. */
UCLASS(meta = (DisplayName = "Equipment Stat At Least"))
class QUARTERMASTER_API UQMCondition_StatAtLeast : public UQMItemCondition
{
	GENERATED_BODY()

public:
	/** The stat to check, including all bonuses of the equipment. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition", meta = (Categories = "Quartermaster.Stat"))
	FGameplayTag Stat;

	/** The lowest value that is sufficient. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition")
	float MinValue = 1.f;

	virtual bool IsMet_Implementation(AActor* Actor, UQMInventoryComponent* Inventory) const override;
	virtual FText GetRequirementText_Implementation() const override;
};

/** Combines other conditions. */
UCLASS(meta = (DisplayName = "Any Of / None Of"))
class QUARTERMASTER_API UQMCondition_Group : public UQMItemCondition
{
	GENERATED_BODY()

public:
	/** If set, the group passes only when none of the conditions is met. Otherwise one of them is enough. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition")
	bool bNoneOf = false;

	/** The conditions to combine. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Instanced, Category = "Condition")
	TArray<TObjectPtr<UQMItemCondition>> Conditions;

	virtual bool IsMet_Implementation(AActor* Actor, UQMInventoryComponent* Inventory) const override;
	virtual FText GetRequirementText_Implementation() const override;
};
