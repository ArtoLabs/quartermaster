// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Items/QMItemInstance.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "QMAbilityStatics.generated.h"

class UAbilitySystemComponent;
class UGameplayAbility;
class UQMInventoryComponent;

/** Functions for gameplay abilities that come with items. */
UCLASS()
class QUARTERMASTERGAS_API UQMAbilityStatics : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * The item that has granted an ability, for example to wear it down with every shot or to read its damage. Works on the
	 * server and on the client that activates the ability. Returns false if the ability does not come from an item.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Abilities", meta = (DefaultToSelf = "Ability"))
	static bool GetItemOfAbility(const UGameplayAbility* Ability, FQMItemInstance& Item, UQMInventoryComponent*& Inventory);

	/** The ability system component of whoever uses an inventory. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Abilities")
	static UAbilitySystemComponent* GetAbilitySystem(const UQMInventoryComponent* Inventory);
};
