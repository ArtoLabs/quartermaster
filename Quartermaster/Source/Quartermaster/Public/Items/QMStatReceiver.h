// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "GameplayTagContainer.h"
#include "UObject/Interface.h"
#include "QMStatReceiver.generated.h"

class UQMInventoryComponent;

UINTERFACE(BlueprintType, Blueprintable)
class QUARTERMASTER_API UQMStatReceiver : public UInterface
{
	GENERATED_BODY()
};

/**
 * Implement this on your character or on your health component to receive stat changes from items, such as healing potions.
 * Characters that use the Gameplay Ability System do not need it; the Quartermaster GAS module covers them.
 */
class QUARTERMASTER_API IQMStatReceiver
{
	GENERATED_BODY()

public:
	/** Called on the server. Return true if the change was applied. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quartermaster")
	bool ApplyItemStatChange(FGameplayTag Stat, float Amount, UQMInventoryComponent* SourceInventory);
};
