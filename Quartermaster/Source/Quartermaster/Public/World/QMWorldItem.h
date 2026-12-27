// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "GameFramework/Actor.h"
#include "Items/QMItemInstance.h"
#include "World/QMInteractable.h"
#include "World/QMPickupComponent.h"
#include "QMWorldItem.generated.h"

class APlayerState;
class UBoxComponent;
class UQMInventoryComponent;
class UQMLootTable;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/** How a dropped item travels from the character to the ground. Clients play the same arc without any movement replication. */
USTRUCT()
struct FQMToss
{
	GENERATED_BODY()

	UPROPERTY()
	FVector_NetQuantize Origin = FVector::ZeroVector;

	/** Server time at which the item was thrown. */
	UPROPERTY()
	double StartTime = 0.0;

	UPROPERTY()
	float Duration = 0.f;
};

/**
 * An item lying in the world. Created whenever something is dropped, and can be placed in levels: drag an item definition
 * from the Content Browser into the viewport. Holds one stack, or several of them as a loot bag.
 *
 * Derive a Blueprint from it to add effects, and select that Blueprint in the project settings.
 */
UCLASS(Blueprintable, HideCategories = (Replication, Input, Cooking, Rendering, Collision, HLOD, Physics, Networking))
class QUARTERMASTER_API AQMWorldItem : public AActor, public IQMInteractable
{
	GENERATED_BODY()

public:
	AQMWorldItem();

	/** The item to give when placed in a level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World Item", meta = (ExposeOnSpawn))
	TObjectPtr<UQMItemDefinition> Item;

	/** Units to give. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World Item", meta = (ClampMin = "1", ExposeOnSpawn))
	int32 Quantity = 1;

	/** Random items, in addition to the item above. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World Item", meta = (ExposeOnSpawn))
	TObjectPtr<UQMLootTable> Loot;

	/** Level of the item and of the loot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World Item", meta = (ClampMin = "0", ExposeOnSpawn))
	int32 ItemLevel = 0;

	/** Seconds until the item comes back after it was picked up. 0 removes it for good. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World Item", meta = (ClampMin = "0", Units = "s"))
	float RespawnTime = 0.f;

	/** Seconds the interact key has to be held. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World Item", meta = (ClampMin = "0", Units = "s"))
	float HoldDuration = 0.f;

	/** Raised on the server for every stack that a player picks up. Stacks that are taken out of an open loot bag do not count. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMPickedUpEvent OnPickedUp;

	/** What the pickup consists of. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|World")
	UQMInventoryComponent* GetInventory() const { return Inventory; }

	/** The stack inside, or the first of them. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|World")
	FQMItemInstance GetFirstItem() const;

	/** True if this is a loot bag that has to be opened, not a single item. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|World")
	bool IsLootBag() const;

	/** Only lets one player take the items for a while. Pass null to lift the reservation. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|World")
	void ReserveFor(APlayerState* Player, float Seconds = 60.f);

	/** Whether somebody else has the right to take it at the moment. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|World")
	bool IsReservedForOther(const UQMInventoryComponent* User) const;

	/** True once the item has landed and its auto-pickup delay is over. */
	bool CanBeAutoCollected() const;

	/** Lets the item fly from a point to where it is now. */
	void PlayToss(const FVector& From);

	/** Combines equal items lying nearby into this one, so that dropping ten arrows one by one does not leave ten actors. */
	void AbsorbEqualItemsNearby();

	/** Creates an empty world item. Put something into its inventory in the same frame, otherwise it removes itself. */
	static AQMWorldItem* Spawn(UWorld& World, const FTransform& Transform);

	/** Puts as much of the contents as possible into a player's inventory. The actor disappears once it is empty. Server only. */
	FQMOperationResult CollectInto(UQMInventoryComponent& User, EQMAcquireReason Reason);

	// IQMInteractable
	virtual bool GetInteraction_Implementation(UQMInventoryComponent* User, FQMInteractionInfo& Info) const override;
	virtual FQMOperationResult Interact_Implementation(UQMInventoryComponent* User, bool bAlternate) override;

	// AActor
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	bool WasPlaced() const { return bWasPlaced; }

protected:
	/** Shows the mesh that fits the contents. Override it to add effects, for example a light in the color of the rarity. */
	UFUNCTION(BlueprintNativeEvent, Category = "Quartermaster")
	void UpdateAppearance(UQMItemDefinition* ShownItem, bool bAsLootBag);

private:
	UFUNCTION()
	void HandleContentsChanged(UQMInventoryComponent* ChangedInventory);
	UFUNCTION()
	void OnRep_Toss();
	UFUNCTION()
	void OnRep_Taken();

	void RefreshAppearance();
	void ShowMesh(UObject* Mesh, const FVector& Scale);
	void HandleEmptied();
	void Respawn();
	void HandleDespawn();
	void RestartDespawnTimer();

	/** What the interaction trace hits. Fitted to the mesh, and never in the way of characters. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "World Item", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UBoxComponent> InteractionBox;

	/** Carries the meshes. Moves along the arc while the item is tossed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "World Item", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> Visual;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "World Item", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> StaticMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "World Item", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkeletalMeshComponent> SkeletalMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "World Item", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UQMInventoryComponent> Inventory;

	UPROPERTY(ReplicatedUsing = OnRep_Toss, Transient)
	FQMToss Toss;

	/** Hidden while waiting to respawn. */
	UPROPERTY(ReplicatedUsing = OnRep_Taken, Transient)
	bool bTaken = false;

	UPROPERTY(Replicated, Transient)
	TObjectPtr<APlayerState> ReservedPlayer;

	FTimerHandle RespawnTimer;
	FTimerHandle DespawnTimer;
	FTimerHandle ReservationTimer;
	double SpawnTime = 0.0;

	/** Belongs to the level or was given contents in its details, in contrast to something that was dropped. */
	bool bWasPlaced = false;

	/** The contents are being picked up right now, and what happens to the actor is decided afterwards. */
	bool bBeingCollected = false;
	bool bHadContents = false;
	bool bTossFinished = true;
};
