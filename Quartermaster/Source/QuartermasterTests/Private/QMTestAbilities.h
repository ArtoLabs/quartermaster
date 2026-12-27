// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Abilities/GameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "GameplayEffect.h"
#include "QMTestAbilities.generated.h"

/** Attributes of a test character. */
UCLASS()
class UQMTestAttributes : public UAttributeSet
{
	GENERATED_BODY()

public:
	UQMTestAttributes()
	{
		Health.SetBaseValue(50.f);
		Health.SetCurrentValue(50.f);
		Attack.SetBaseValue(10.f);
		Attack.SetCurrentValue(10.f);
		Strength.SetBaseValue(5.f);
		Strength.SetCurrentValue(5.f);
	}

	UPROPERTY()
	FGameplayAttributeData Health;
	UPROPERTY()
	FGameplayAttributeData Attack;
	UPROPERTY()
	FGameplayAttributeData Strength;

	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UQMTestAttributes, Health)
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UQMTestAttributes, Attack)
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UQMTestAttributes, Strength)
};

/** Turns the attack bonus of the equipment into the attack attribute. */
UCLASS(NotBlueprintable, HideDropdown)
class UQMTestEquipmentEffect : public UGameplayEffect
{
	GENERATED_BODY()
};

/** Restores health. */
UCLASS(NotBlueprintable, HideDropdown)
class UQMTestHealingEffect : public UGameplayEffect
{
	GENERATED_BODY()
};

/** Raises strength while something is worn. */
UCLASS(NotBlueprintable, HideDropdown)
class UQMTestStrengthEffect : public UGameplayEffect
{
	GENERATED_BODY()
};

/** Counts how often it was activated, and remembers which item it came from. */
UCLASS(NotBlueprintable, HideDropdown)
class UQMTestAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UQMTestAbility() { InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerExecution; }

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	static inline int32 ActivationCount = 0;
	static inline FGuid LastItem;
};
