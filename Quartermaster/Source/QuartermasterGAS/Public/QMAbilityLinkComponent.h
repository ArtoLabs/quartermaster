// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "ActiveGameplayEffectHandle.h"
#include "Components/ActorComponent.h"
#include "GameplayAbilitySpecHandle.h"
#include "Items/QMItemInstance.h"
#include "Templates/SubclassOf.h"
#include "QMAbilityLinkComponent.generated.h"

class UAbilitySystemComponent;
class UGameplayEffect;
class UQMInventoryComponent;

/**
 * Connects an inventory with the Gameplay Ability System: equipped items grant their abilities, effects and tags, stat
 * bonuses become attributes, and stat changes caused by items become gameplay effects.
 *
 * Works on the server and is created automatically for characters with an inventory and an ability system component. Add it
 * next to the inventory yourself only if a character needs other effects than the ones in the project settings.
 */
UCLASS(ClassGroup = (Quartermaster), HideCategories = (Activation, Cooking, AssetUserData, ComponentReplication, Navigation, Tags, Variable),
	meta = (BlueprintSpawnableComponent, DisplayName = "Quartermaster Abilities"))
class QUARTERMASTERGAS_API UQMAbilityLinkComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQMAbilityLinkComponent();

	/** Turns stat bonuses into attributes. Uses the effect of the project settings if this is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	TSubclassOf<UGameplayEffect> EquipmentEffect;

	/** Applied when an item changes a stat. Stats that are not listed use the project settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster", meta = (Categories = "Quartermaster.Stat"))
	TMap<FGameplayTag, TSubclassOf<UGameplayEffect>> StatChangeEffects;

	/** The inventory that is connected. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Abilities")
	UQMInventoryComponent* GetInventory() const { return Inventory.Get(); }

	/** The ability system component that currently receives everything. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Abilities")
	UAbilitySystemComponent* GetAbilitySystem() const { return AbilitySystem.Get(); }

	/** The item that has granted an ability. */
	bool FindItemOfAbility(const FGameplayAbilitySpecHandle& Ability, FGuid& ItemId) const;

	/** Finds the ability system component of whoever uses an inventory: on the character, its player state or its controller. */
	static UAbilitySystemComponent* FindAbilitySystem(const UQMInventoryComponent* ForInventory);

	/** Set By Caller tag for the flat bonuses of a stat. Invalid if there is no such tag. */
	static FGameplayTag GetMagnitudeTag(const FGameplayTag& Stat);

	/** Set By Caller tag for the percentages and multipliers of a stat. Invalid if there is no such tag. */
	static FGameplayTag GetFactorTag(const FGameplayTag& Stat);

	/** Sums up modifiers in the form that gameplay effects expect. Contains every stat that has a tag, even if nothing changes it. */
	static TMap<FGameplayTag, float> MakeMagnitudes(const TArray<FQMStatModifier>& Modifiers);

	/** Brings the ability system up to date with the equipment right now. */
	void Refresh();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Everything an item has brought along. */
	struct FGrant
	{
		int32 Level = 0;
		TArray<FGameplayAbilitySpecHandle> Abilities;
		TArray<FActiveGameplayEffectHandle> Effects;
	};

	UFUNCTION()
	void HandleInventoryChanged(UQMInventoryComponent* ChangedInventory);

	UFUNCTION()
	void HandleStatEffect(UQMInventoryComponent* SourceInventory, FGameplayTag Stat, float Amount);

	void GrantItem(const FQMItemInstance& Item);
	void RevokeItem(const FGrant& Grant);
	void RevokeAll();
	void RefreshStats();
	void RefreshTags();

	TWeakObjectPtr<UQMInventoryComponent> Inventory;
	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;
	TMap<FGuid, FGrant> Grants;
	FActiveGameplayEffectHandle StatsEffect;
	TMap<FGameplayTag, float> StatMagnitudes;
	FGameplayTagContainer GrantedTags;
};
