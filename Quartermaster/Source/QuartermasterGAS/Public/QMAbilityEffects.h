// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "AttributeSet.h"
#include "Items/QMItemCondition.h"
#include "Items/QMItemEffect.h"
#include "Templates/SubclassOf.h"
#include "QMAbilityEffects.generated.h"

class UGameplayAbility;
class UGameplayEffect;

/** Applies a gameplay effect to whoever uses the item. */
UCLASS(meta = (DisplayName = "Apply Gameplay Effect"))
class QUARTERMASTERGAS_API UQMEffect_ApplyGameplayEffect : public UQMItemEffect
{
	GENERATED_BODY()

public:
	/** The effect to apply. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	TSubclassOf<UGameplayEffect> Effect;

	/** 0 uses the level of the item. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0"))
	float Level = 0.f;

	/** Values for modifiers of the effect that use Set By Caller. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	TMap<FGameplayTag, float> Magnitudes;

	/** Shown in the tooltip. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	FText Description;

	virtual bool CanApply_Implementation(const FQMUseContext& Context) const override;
	virtual void Apply_Implementation(const FQMUseContext& Context) const override;
	virtual FText GetDescription_Implementation() const override { return Description; }
};

/** Activates an ability. It is granted for a single use if the character does not have it. */
UCLASS(meta = (DisplayName = "Activate Ability"))
class QUARTERMASTERGAS_API UQMEffect_ActivateAbility : public UQMItemEffect
{
	GENERATED_BODY()

public:
	/** The ability to activate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	TSubclassOf<UGameplayAbility> Ability;

	/** 0 uses the level of the item. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0"))
	int32 Level = 0;

	/** Shown in the tooltip. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	FText Description;

	virtual bool CanApply_Implementation(const FQMUseContext& Context) const override;
	virtual void Apply_Implementation(const FQMUseContext& Context) const override;
	virtual FText GetDescription_Implementation() const override { return Description; }
};

/** Sends a gameplay event to the character. The item definition is its optional object. */
UCLASS(meta = (DisplayName = "Send Gameplay Event"))
class QUARTERMASTERGAS_API UQMEffect_SendGameplayEvent : public UQMItemEffect
{
	GENERATED_BODY()

public:
	/** Identifies the event. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	FGameplayTag EventTag;

	/** Passed along with the event. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	float Magnitude = 0.f;

	/** Shown in the tooltip. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	FText Description;

	virtual void Apply_Implementation(const FQMUseContext& Context) const override;
	virtual FText GetDescription_Implementation() const override { return Description; }
};

/** Requires an attribute to have at least a certain value, for example a strength of 12. */
UCLASS(meta = (DisplayName = "Attribute At Least"))
class QUARTERMASTERGAS_API UQMCondition_AttributeAtLeast : public UQMItemCondition
{
	GENERATED_BODY()

public:
	/** The attribute to check. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition")
	FGameplayAttribute Attribute;

	/** The lowest value that is sufficient. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition")
	float Minimum = 1.f;

	/** Ignores temporary bonuses, so that equipment cannot meet its own requirements. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition")
	bool bUseBaseValue = true;

	/** Name of the attribute in messages. Uses the name of the attribute itself if this is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition")
	FText DisplayName;

	virtual bool IsMet_Implementation(AActor* Actor, UQMInventoryComponent* Inventory) const override;
	virtual FText GetRequirementText_Implementation() const override;
};

/** Checks the tags of the ability system component, including those granted by active effects. */
UCLASS(meta = (DisplayName = "Has Ability System Tags"))
class QUARTERMASTERGAS_API UQMCondition_AbilitySystemTags : public UQMItemCondition
{
	GENERATED_BODY()

public:
	/** All of these are needed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition")
	FGameplayTagContainer RequiredTags;

	/** None of these may be there. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition")
	FGameplayTagContainer BlockedTags;

	/** Shown to the player, for example "Requires the class Mage". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition")
	FText Description;

	virtual bool IsMet_Implementation(AActor* Actor, UQMInventoryComponent* Inventory) const override;
	virtual FText GetRequirementText_Implementation() const override { return Description; }
};
