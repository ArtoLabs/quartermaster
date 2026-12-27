// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "World/QMPickupComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemRegistry.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "World/QMWorldSubsystem.h"

UQMPickupComponent::UQMPickupComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UQMPickupComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQMPickupComponent, Item);
	DOREPLIFETIME(UQMPickupComponent, Quantity);
	DOREPLIFETIME(UQMPickupComponent, bCanBePickedUp);
	DOREPLIFETIME(UQMPickupComponent, bTaken);
}

void UQMPickupComponent::BeginPlay()
{
	Super::BeginPlay();
	InitialQuantity = Quantity;
	AActor* Owner = GetOwner();
	if (Owner->HasAuthority() && GetNetMode() != NM_Standalone && GetNetMode() != NM_Client && !Owner->GetIsReplicated())
	{
		Owner->SetReplicates(true);
	}
}

void UQMPickupComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RespawnTimer);
	}
	Super::EndPlay(EndPlayReason);
}

UQMItemDefinition* UQMPickupComponent::GetItem() const
{
	if (Item)
	{
		return Item;
	}
	UQMItemRegistry* Registry = UQMItemRegistry::Get();
	return Registry ? Registry->FindItemForActor(GetOwner()) : nullptr;
}

FQMItemInstance UQMPickupComponent::MakeInstance() const
{
	if (StoredInstance.IsValid())
	{
		return StoredInstance;
	}
	const UQMItemDefinition* Definition = GetItem();
	FRandomStream Random(FMath::Rand());
	return Definition && Quantity > 0 ? Definition->CreateInstance(Quantity, ItemLevel, Random) : FQMItemInstance();
}

void UQMPickupComponent::SetInstance(const FQMItemInstance& Instance)
{
	StoredInstance = Instance;
	Item = Instance.Definition;
	Quantity = Instance.Quantity;
	InitialQuantity = Quantity;
	if (UQMWorldSubsystem* Subsystem = UQMWorldSubsystem::Get(this))
	{
		Subsystem->RegisterDroppedActor(*this);
	}
}

void UQMPickupComponent::HandlePickedUp(UQMInventoryComponent* Inventory, const FQMItemInstance& PickedItem, int32 PickedQuantity)
{
	Quantity = FMath::Max(0, Quantity - PickedQuantity);
	StoredInstance.Quantity = StoredInstance.Definition ? Quantity : 0;

	AActor* Owner = GetOwner();
	OnPickedUp.Broadcast(Inventory, PickedItem, PickedQuantity);
	if (Quantity > 0 || !IsValid(Owner) || Owner->IsActorBeingDestroyed())
	{
		return;
	}
	if (RespawnTime > 0.f)
	{
		bTaken = true;
		OnRep_Taken();
		GetWorld()->GetTimerManager().SetTimer(RespawnTimer, this, &UQMPickupComponent::Respawn, RespawnTime, false);
	}
	else
	{
		UQMWorldSubsystem::RemoveFromWorld(*Owner);
	}
}

void UQMPickupComponent::Respawn()
{
	Quantity = InitialQuantity;
	StoredInstance = FQMItemInstance();
	bTaken = false;
	OnRep_Taken();
}

void UQMPickupComponent::OnRep_Taken()
{
	if (AActor* Owner = GetOwner())
	{
		Owner->SetActorHiddenInGame(bTaken);
		Owner->SetActorEnableCollision(!bTaken);
	}
}
