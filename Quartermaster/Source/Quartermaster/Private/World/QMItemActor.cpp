// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "World/QMItemActor.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Save/QMActorSnapshot.h"
#include "World/QMInteractable.h"
#include "World/QMPickupComponent.h"

AActor* QMItemActor::Spawn(UWorld& World, const FQMItemInstance& Item, const FTransform& Transform, bool bPlaceOnGround)
{
	UClass* ActorClass = Item.Definition ? Item.Definition->GetDropActorClass().LoadSynchronous() : nullptr;
	if (!ActorClass)
	{
		return nullptr;
	}
	FTransform SpawnTransform = Transform;
	SpawnTransform.SetScale3D(Item.Definition->WorldScale);
	AActor* Actor = World.SpawnActorDeferred<AActor>(ActorClass, SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Actor)
	{
		return nullptr;
	}
	Actor->FinishSpawning(SpawnTransform);
	if (World.GetNetMode() != NM_Standalone)
	{
		Actor->SetReplicates(true);
	}

	UQMPickupComponent* Pickup = Actor->FindComponentByClass<UQMPickupComponent>();
	if (!Pickup)
	{
		Pickup = NewObject<UQMPickupComponent>(Actor, TEXT("QuartermasterPickup"));
		Actor->AddInstanceComponent(Pickup);
		Pickup->RegisterComponent();
	}
	FQMItemInstance Stored = Item;
	Stored.Quantity = 1;
	Pickup->SetInstance(Stored);
	QMActorSnapshot::Restore(*Actor, Item.State.ActorData);
	if (UQMInventoryComponent* Inventory = UQMInventoryComponent::FindOn(Actor))
	{
		// It gets what was inside the item, and not the starting items of its class all over again.
		Inventory->ClearInventory();
	}

	const FBox Bounds = bPlaceOnGround ? QMInteraction::GetBounds(Actor) : FBox(ForceInit);
	if (Bounds.IsValid)
	{
		const FVector Location = Transform.GetLocation() + FVector(0.0, 0.0, Actor->GetActorLocation().Z - Bounds.Min.Z + 1.0);
		Actor->SetActorLocation(Location, false, nullptr, ETeleportType::ResetPhysics);
	}
	return Actor;
}
