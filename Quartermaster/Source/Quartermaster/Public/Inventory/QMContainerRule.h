// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Items/QMItemInstance.h"
#include "UObject/Object.h"
#include "QMContainerRule.generated.h"

class UQMInventoryComponent;
class UQMItemCondition;

/**
 * Decides what may enter or leave a container and who may use it. Attach rules to a container's settings.
 * Create your own in Blueprint or C++; every function that is not overridden allows everything.
 */
UCLASS(Abstract, Blueprintable, BlueprintType, DefaultToInstanced, EditInlineNew, CollapseCategories)
class QUARTERMASTER_API UQMContainerRule : public UObject
{
	GENERATED_BODY()

public:
	/** May this item be placed into the container? */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quartermaster")
	bool CanInsert(const UQMInventoryComponent* Inventory, const FQMItemInstance& Item, int32 SlotIndex) const;

	/** May this item be taken out of the container? */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quartermaster")
	bool CanRemove(const UQMInventoryComponent* Inventory, const FQMItemInstance& Item) const;

	/** May this actor use the container at all? */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quartermaster")
	bool CanAccess(const UQMInventoryComponent* Inventory, AActor* User, EQMAccess Access) const;

	virtual UWorld* GetWorld() const override;
};

/** Limits how many units of the same item type a container can hold. */
UCLASS(meta = (DisplayName = "Limit Per Item Type"))
class QUARTERMASTER_API UQMRule_LimitPerItem : public UQMContainerRule
{
	GENERATED_BODY()

public:
	/** How many stacks of the same item fit in. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rule", meta = (ClampMin = "1"))
	int32 MaxStacksPerItem = 1;

	virtual bool CanInsert_Implementation(const UQMInventoryComponent* Inventory, const FQMItemInstance& Item, int32 SlotIndex) const override;
};

/** Only lets actors use the container that meet a list of conditions. */
UCLASS(meta = (DisplayName = "Access Requires Conditions"))
class QUARTERMASTER_API UQMRule_AccessConditions : public UQMContainerRule
{
	GENERATED_BODY()

public:
	/** All of them have to be met. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Instanced, Category = "Rule")
	TArray<TObjectPtr<UQMItemCondition>> Conditions;

	/** If enabled, anyone may look inside, and the conditions only apply to moving items. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rule")
	bool bAllowViewing = false;

	virtual bool CanAccess_Implementation(const UQMInventoryComponent* Inventory, AActor* User, EQMAccess Access) const override;
};

/** Makes the container take-only or deposit-only, for example a donation box or a reward chest. */
UCLASS(meta = (DisplayName = "One Way"))
class QUARTERMASTER_API UQMRule_OneWay : public UQMContainerRule
{
	GENERATED_BODY()

public:
	/** Enabled: items can only be put in. Disabled: items can only be taken out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rule")
	bool bDepositOnly = false;

	virtual bool CanAccess_Implementation(const UQMInventoryComponent* Inventory, AActor* User, EQMAccess Access) const override;
};
