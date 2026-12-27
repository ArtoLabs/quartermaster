// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Components/ActorComponent.h"
#include "Items/QMItemInstance.h"
#include "UObject/Interface.h"
#include "QMEquipmentVisualsComponent.generated.h"

class UQMFragment_Equippable;
class UQMInventoryComponent;
class USkeletalMeshComponent;
struct FStreamableHandle;

UINTERFACE(BlueprintType, Blueprintable)
class QUARTERMASTER_API UQMEquippedActor : public UInterface
{
	GENERATED_BODY()
};

/** Implement this on actors that are spawned for equipped items, such as weapons, to learn which copy of the item they represent. */
class QUARTERMASTER_API IQMEquippedActor
{
	GENERATED_BODY()

public:
	/** Called after the actor was attached to the character. Actors that replicate receive it on the server only. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quartermaster")
	void ItemEquipped(UQMInventoryComponent* Inventory, const FQMItemInstance& Item, FGameplayTag SlotTag);
	virtual void ItemEquipped_Implementation(UQMInventoryComponent* Inventory, const FQMItemInstance& Item, FGameplayTag SlotTag) {}

	/** Called right before the actor is destroyed. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quartermaster")
	void ItemUnequipped();
	virtual void ItemUnequipped_Implementation() {}
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FQMEquipmentVisualEvent, const FQMItemInstance&, Item, FGameplayTag, SlotTag, USceneComponent*, Visual);

/** What is shown on a character for one equipped item. */
USTRUCT()
struct FQMEquipmentVisual
{
	GENERATED_BODY()

	UPROPERTY()
	FQMItemInstance Item;

	UPROPERTY()
	FGameplayTag SlotTag;

	/** The mesh, or the root of the actor. */
	UPROPERTY()
	TObjectPtr<USceneComponent> Component;

	UPROPERTY()
	TObjectPtr<AActor> Actor;

	/** Keeps the assets in memory, and tells whether they are still being loaded. */
	TSharedPtr<FStreamableHandle> Loading;
};

/**
 * Shows equipped items on a character. Added automatically next to an inventory that has equipment slots. Add it yourself
 * to pick a different mesh or to react to the created visuals.
 */
UCLASS(ClassGroup = (Quartermaster), HideCategories = (Activation, Cooking, AssetUserData, ComponentReplication, Navigation, Tags, Variable),
	meta = (BlueprintSpawnableComponent, DisplayName = "Quartermaster Equipment Visuals"))
class QUARTERMASTER_API UQMEquipmentVisualsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQMEquipmentVisualsComponent();

	/** Name of the skeletal mesh component that equipment is attached to. Uses the character's mesh, or the first one that is found, if empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment")
	FName MeshComponentName;

	/** Raised when an item appears on the character. Use it to change materials or to add effects. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMEquipmentVisualEvent OnVisualCreated;

	/** The mesh or the root component of the actor that shows an equipped item. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Equipment")
	USceneComponent* GetVisual(FGuid ItemId) const;

	/** The actor that was spawned for the item in a slot, for example the weapon in the main hand. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Equipment", meta = (Categories = "Quartermaster.Slot"))
	AActor* GetEquippedActor(FGameplayTag SlotTag) const;

	/** Attaches all equipment to another mesh, for example after the character has changed its body. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Equipment")
	void SetTargetMesh(USkeletalMeshComponent* NewMesh);

	/** Hides all equipment on this machine, for example in first person view. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Equipment")
	void SetEquipmentHidden(bool bNewHidden);

	/** Removes all visuals and creates them again. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Equipment")
	void RefreshVisuals();

	/** Chooses the inventory to show. Not needed if the actor has only one. */
	void SetInventory(UQMInventoryComponent* NewInventory);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleEquipped(UQMInventoryComponent* ChangedInventory, const FQMItemInstance& Item, FGameplayTag SlotTag);
	UFUNCTION()
	void HandleUnequipped(UQMInventoryComponent* ChangedInventory, const FQMItemInstance& Item, FGameplayTag SlotTag);

	USkeletalMeshComponent* FindTargetMesh() const;
	void Show(const FQMItemInstance& Item, const FGameplayTag& SlotTag);
	void CreateVisual(FGuid ItemId);
	FQMEquipmentVisual* FindVisual(const FGuid& ItemId);
	AActor* SpawnEquippedActor(const FQMItemInstance& Item, UClass* ActorClass, USceneComponent& Parent, FName Socket, const FTransform& Offset) const;
	static USceneComponent* CreateMesh(UObject* Mesh, USkeletalMeshComponent* Target, USceneComponent& Parent, FName Socket, const FTransform& Offset, bool bFollowPose);
	void RemoveVisual(FQMEquipmentVisual& Visual);
	void RemoveAll();

	UPROPERTY(Transient)
	TObjectPtr<UQMInventoryComponent> Inventory;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> TargetMesh;

	UPROPERTY(Transient)
	TArray<FQMEquipmentVisual> Visuals;

	bool bEquipmentHidden = false;
};
