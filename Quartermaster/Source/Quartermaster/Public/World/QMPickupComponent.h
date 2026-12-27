// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Components/ActorComponent.h"
#include "Items/QMItemInstance.h"
#include "QMPickupComponent.generated.h"

class UQMInventoryComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FQMPickedUpEvent, UQMInventoryComponent*, Inventory, const FQMItemInstance&, Item, int32, Quantity);

/**
 * Fine-tunes how an actor is picked up. This component is optional: actors made from marked assets can be picked up
 * without it. Add it to give a different item, a larger quantity, or to let the actor come back after a while.
 */
UCLASS(ClassGroup = (Quartermaster), HideCategories = (Activation, Cooking, AssetUserData, ComponentReplication, Navigation, Tags, Variable),
	meta = (BlueprintSpawnableComponent, DisplayName = "Quartermaster Pickup"))
class QUARTERMASTER_API UQMPickupComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQMPickupComponent();

	/** The item to give. Uses the item that belongs to the actor's class or mesh if empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Pickup")
	TObjectPtr<UQMItemDefinition> Item;

	/** Units to give. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Pickup", meta = (ClampMin = "1"))
	int32 Quantity = 1;

	/** Level of the item, which decides about random stats. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pickup", meta = (ClampMin = "0"))
	int32 ItemLevel = 0;

	/** Disable to prevent this particular actor from being picked up, even though its asset is marked. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Pickup")
	bool bCanBePickedUp = true;

	/** Seconds the interact key has to be held. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pickup", meta = (ClampMin = "0", Units = "s"))
	float HoldDuration = 0.f;

	/** Seconds until the actor can be picked up again. 0 removes the actor for good. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pickup", meta = (ClampMin = "0", Units = "s"))
	float RespawnTime = 0.f;

	/** Raised on the server after the item was picked up. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMPickedUpEvent OnPickedUp;

	/** The item this actor stands for, taking the marks of its assets into account. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|World")
	UQMItemDefinition* GetItem() const;

	/** False while the actor cannot be picked up, for example until it comes back. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|World")
	bool IsAvailable() const { return bCanBePickedUp && !bTaken; }

	/** Creates the stack that will be handed to the player. */
	FQMItemInstance MakeInstance() const;

	/** Ties the actor to one particular copy of an item, so that picking it up returns the same copy with its state. */
	void SetInstance(const FQMItemInstance& Instance);

	/** The copy of the item that turned into this actor. Not valid if the actor did not come out of an inventory. */
	const FQMItemInstance& GetStoredInstance() const { return StoredInstance; }

	/** Called on the server after some units were picked up. Hides or removes the actor once nothing is left. */
	void HandlePickedUp(UQMInventoryComponent* Inventory, const FQMItemInstance& PickedItem, int32 PickedQuantity);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_Taken();
	void Respawn();

	/** Hidden while waiting to respawn. */
	UPROPERTY(ReplicatedUsing = OnRep_Taken, Transient)
	bool bTaken = false;

	/** Set when the actor came out of an inventory. */
	UPROPERTY(Transient)
	FQMItemInstance StoredInstance;

	int32 InitialQuantity = 1;
	FTimerHandle RespawnTimer;
};
