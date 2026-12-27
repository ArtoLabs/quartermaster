// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Equipment/QMEquipmentVisualsComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMStatReceiver.h"
#include "QMTestListener.generated.h"

/** Counts the events of an inventory. */
UCLASS()
class UQMTestListener : public UObject
{
	GENERATED_BODY()

public:
	static UQMTestListener* Create(UQMInventoryComponent& Inventory);

	void Reset();

	int32 ChangedCount = 0;
	int32 EquippedCount = 0;
	int32 UnequippedCount = 0;
	int32 UsedCount = 0;
	int32 BrokenCount = 0;
	int32 SpoiledCount = 0;
	int32 OpenStateCount = 0;
	int32 RequestCount = 0;
	int32 AddedUnits = 0;
	int32 RemovedUnits = 0;
	int32 ReceivedUnits = 0;
	float StatAmount = 0.f;
	FGameplayTag LastSlot;
	FQMOperationResult LastResult;

private:
	UFUNCTION()
	void HandleChanged(UQMInventoryComponent* Inventory) { ++ChangedCount; }
	UFUNCTION()
	void HandleAdded(UQMInventoryComponent* Inventory, const FQMItemInstance& Item, int32 Quantity) { AddedUnits += Quantity; }
	UFUNCTION()
	void HandleRemoved(UQMInventoryComponent* Inventory, const FQMItemInstance& Item, int32 Quantity) { RemovedUnits += Quantity; }
	UFUNCTION()
	void HandleEquipped(UQMInventoryComponent* Inventory, const FQMItemInstance& Item, FGameplayTag SlotTag) { ++EquippedCount; LastSlot = SlotTag; }
	UFUNCTION()
	void HandleUnequipped(UQMInventoryComponent* Inventory, const FQMItemInstance& Item, FGameplayTag SlotTag) { ++UnequippedCount; LastSlot = SlotTag; }
	UFUNCTION()
	void HandleUsed(UQMInventoryComponent* Inventory, const FQMItemInstance& Item, int32 Quantity) { ++UsedCount; }
	UFUNCTION()
	void HandleBroken(UQMInventoryComponent* Inventory, const FQMItemInstance& Item, int32 Quantity) { ++BrokenCount; }
	UFUNCTION()
	void HandleSpoiled(UQMInventoryComponent* Inventory, const FQMItemInstance& Item, int32 Quantity) { SpoiledCount += Quantity; }
	UFUNCTION()
	void HandleReceived(UQMItemDefinition* Item, int32 Quantity, EQMAcquireReason Reason) { ReceivedUnits += Quantity; }
	UFUNCTION()
	void HandleOpenState(UQMInventoryComponent* Inventory) { ++OpenStateCount; }
	UFUNCTION()
	void HandleStatEffect(UQMInventoryComponent* Inventory, FGameplayTag Stat, float Amount) { StatAmount += Amount; }
	UFUNCTION()
	void HandleRequest(int32 RequestId, const FQMOperationResult& Result) { ++RequestCount; LastResult = Result; }
};

/** An actor with a value that is saved, used to check that dropped items turn back into the same actor. */
UCLASS(NotPlaceable, Transient)
class AQMTestLantern : public AActor
{
	GENERATED_BODY()

public:
	AQMTestLantern()
	{
		RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	}

	UPROPERTY(SaveGame)
	int32 Oil = 10;
};

/** A weapon that is spawned when its item is equipped. */
UCLASS(NotPlaceable, Transient)
class AQMTestWeapon : public AActor, public IQMEquippedActor
{
	GENERATED_BODY()

public:
	AQMTestWeapon()
	{
		RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	}

	virtual void ItemEquipped_Implementation(UQMInventoryComponent* Inventory, const FQMItemInstance& Item, FGameplayTag SlotTag) override
	{
		ItemId = Item.Id;
		Slot = SlotTag;
	}
	virtual void ItemUnequipped_Implementation() override { ++UnequippedCount; }

	FGuid ItemId;
	FGameplayTag Slot;
	int32 UnequippedCount = 0;
};

/** Receives stat changes directly, like a health component would. */
UCLASS(NotPlaceable, Transient)
class AQMTestPatient : public AActor, public IQMStatReceiver
{
	GENERATED_BODY()

public:
	AQMTestPatient()
	{
		RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	}

	virtual bool ApplyItemStatChange_Implementation(FGameplayTag Stat, float Amount, UQMInventoryComponent* SourceInventory) override
	{
		Health += Amount;
		return true;
	}

	UFUNCTION()
	void Shout(float Volume) { LastShout = Volume; }

	float Health = 50.f;
	float LastShout = 0.f;
};

/** A player whose keys are pressed by a test. */
UCLASS(NotBlueprintable, HideDropdown)
class AQMTestController : public APlayerController
{
	GENERATED_BODY()

public:
	/** Handles a key the same way the engine does, with everything that listens to the player's input. */
	void SendKey(const FKey& Key, EInputEvent Event);

	/** How many of the listening input components care about a key. */
	int32 CountListeners(const FKey& Key);
};
