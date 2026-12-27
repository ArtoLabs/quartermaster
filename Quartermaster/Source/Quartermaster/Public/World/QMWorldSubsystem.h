// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Save/QMSaveTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "QMWorldSubsystem.generated.h"

class AController;
class AGameModeBase;
class APlayerController;
class AQMWorldItem;
class UQMInventoryComponent;
class UQMPickupComponent;

DECLARE_MULTICAST_DELEGATE_OneParam(FQMInventoryRegistered, UQMInventoryComponent*);

/**
 * Keeps track of all inventories and world items of a level. Runs auto-pickup, closes containers when players walk away,
 * and remembers the contents of containers that are streamed out, so that nothing resets or duplicates in large worlds.
 */
UCLASS()
class QUARTERMASTER_API UQMWorldSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UQMWorldSubsystem* Get(const UObject* WorldContext);

	/** All inventories that currently exist in the world. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|World")
	TArray<UQMInventoryComponent*> GetInventories() const;

	/** Inventories whose actors are within a radius, closest first. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|World")
	TArray<UQMInventoryComponent*> FindInventoriesNear(FVector Location, float Radius) const;

	/** All items lying in the world. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|World")
	TArray<AQMWorldItem*> GetWorldItems() const;

	/** Containers near a player that the player may use, not counting other players. */
	TArray<UQMInventoryComponent*> FindUsableContainers(UQMInventoryComponent& User, float Radius, EQMAccess Access) const;

	/** The inventory of the first local player. */
	UQMInventoryComponent* FindLocalPlayerInventory() const;

	void RegisterInventory(UQMInventoryComponent& Inventory);
	void UnregisterInventory(UQMInventoryComponent& Inventory);
	void RegisterWorldItem(AQMWorldItem& WorldItem);
	void UnregisterWorldItem(AQMWorldItem& WorldItem);
	void RegisterDroppedActor(UQMPickupComponent& Pickup);

	/**
	 * The state of this world: the contents of all inventories, everything that was dropped, and which actors were picked up.
	 * Includes what is known about levels that were visited before. Only available on the server.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Saving")
	FQMWorldSaveData CaptureWorld() const;

	/**
	 * Brings this world into a saved state. Actors that have been picked up since then do not come back, unless the level is
	 * loaded again. To load a save game while playing, use the save subsystem, which takes care of that.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Saving")
	void RestoreWorld(const FQMWorldSaveData& Data);

	/** Remembers the contents of an inventory whose actor is about to disappear. */
	void StashInventory(FName SaveId, const UQMInventoryComponent& Inventory);

	/** Gives an inventory the contents it had when it was last unloaded or saved. Returns false if nothing is known about it. */
	bool RestoreInventory(UQMInventoryComponent& Inventory);

	/** Keeps something that a player has put down from being collected again right away. It is left alone until this player has walked away from it. */
	static void HandlePutDown(AActor& Actor, UQMInventoryComponent& Inventory);

	/** Destroys an actor that was picked up. If it belongs to the level, it stays gone when the level is loaded again. */
	static void RemoveFromWorld(AActor& Actor);

	/** True for actors that were placed in a level, as opposed to those that were spawned during the game. */
	static bool IsPartOfLevel(const AActor& Actor);

	/** Name of a level actor that stays the same between sessions, in the editor and in packaged games. */
	static FName GetStableName(const AActor& Actor);

	/** Raised after an inventory has begun play and received its contents. */
	FQMInventoryRegistered OnInventoryRegistered;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void HandleLevelAdded(ULevel* Level, UWorld* World);
	void HandlePlayerJoined(AGameModeBase* GameMode, APlayerController* Player);
	void HandlePlayerLeft(AGameModeBase* GameMode, AController* Player);
	void FindNewPlayers();
	void CollectNearbyItems();
	void CloseDistantContainers();

	/** Package name of the level that is being played. */
	FName GetLevelName() const;

	/** Destroys all level actors that are listed as removed. */
	void ApplyRemovedActors(ULevel* Level = nullptr);

	/** Brings back everything that was dropped in this level. */
	void SpawnDrops();

	/** Something a player has put down and is still standing next to. */
	struct FPutDown
	{
		TWeakObjectPtr<AActor> Actor;
		TWeakObjectPtr<UQMInventoryComponent> Inventory;
	};

	TArray<FPutDown> PutDown;
	TArray<TWeakObjectPtr<UQMInventoryComponent>> Inventories;
	TArray<TWeakObjectPtr<AQMWorldItem>> WorldItems;
	TArray<TWeakObjectPtr<UQMPickupComponent>> DroppedActors;

	/** What is known about actors and levels that are not loaded at the moment. */
	FQMWorldSaveData Records;

	FDelegateHandle LevelAddedHandle;
	FDelegateHandle PlayerJoinedHandle;
	FDelegateHandle PlayerLeftHandle;
	float TimeSinceUpdate = 0.f;
};
