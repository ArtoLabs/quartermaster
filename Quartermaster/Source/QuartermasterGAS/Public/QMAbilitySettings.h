// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "QMAbilitySettings.generated.h"

class UGameplayEffect;

/**
 * How inventories work together with the Gameplay Ability System. Found in the project settings under Plugins. Projects
 * without the Gameplay Ability System can ignore all of this.
 */
UCLASS(Config = Quartermaster, DefaultConfig, meta = (DisplayName = "Quartermaster Abilities"))
class QUARTERMASTERGAS_API UQMAbilitySettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const UQMAbilitySettings& Get() { return *GetDefault<UQMAbilitySettings>(); }
	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

	/** Connects every character that has both an inventory and an ability system component. No setup is needed then. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Abilities")
	bool bLinkAutomatically = true;

	/**
	 * Turns the stat bonuses of the equipment into attributes. Create a Gameplay Effect with an infinite duration, add a
	 * modifier for each attribute, and use Set By Caller with these tags as magnitude:
	 *
	 * SetByCaller.Quartermaster.Stat.Attack for the sum of all flat bonuses, with the operation Add.
	 * SetByCaller.Quartermaster.Stat.Attack.Factor for all percentages and multipliers, with the operation Multiply. It is 1 without any.
	 *
	 * Stats of your own work the same way as soon as your project has tags with these names.
	 */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Abilities")
	TSoftClassPtr<UGameplayEffect> EquipmentEffect;

	/**
	 * Applied when an item changes a stat, for example Health when a potion is drunk. The amount is passed as Set By Caller
	 * with the tag SetByCaller.Quartermaster.Stat.Health.
	 */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Abilities", meta = (Categories = "Quartermaster.Stat"))
	TMap<FGameplayTag, TSoftClassPtr<UGameplayEffect>> StatChangeEffects;
};
