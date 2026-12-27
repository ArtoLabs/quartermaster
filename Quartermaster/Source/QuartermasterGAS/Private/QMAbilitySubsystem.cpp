// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMAbilitySubsystem.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Inventory/QMInventoryComponent.h"
#include "QMAbilityLinkComponent.h"
#include "QMAbilitySettings.h"
#include "TimerManager.h"
#include "World/QMWorldSubsystem.h"

bool UQMAbilitySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UQMAbilitySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (UQMWorldSubsystem* Inventories = Collection.InitializeDependency<UQMWorldSubsystem>())
	{
		Inventories->OnInventoryRegistered.AddUObject(this, &UQMAbilitySubsystem::HandleInventoryRegistered);
	}
}

void UQMAbilitySubsystem::Deinitialize()
{
	if (UQMWorldSubsystem* Inventories = GetWorld() ? GetWorld()->GetSubsystem<UQMWorldSubsystem>() : nullptr)
	{
		Inventories->OnInventoryRegistered.RemoveAll(this);
	}
	Super::Deinitialize();
}

void UQMAbilitySubsystem::HandleInventoryRegistered(UQMInventoryComponent* Inventory)
{
	const AActor* Owner = Inventory ? Inventory->GetOwner() : nullptr;
	if (!Owner || !Inventory->HasInventoryAuthority() || !UQMAbilitySettings::Get().bLinkAutomatically || !(Owner->IsA<APawn>() || Owner->IsA<AController>() || Owner->IsA<APlayerState>()))
	{
		return;
	}
	Candidates.AddUnique(Inventory);
	LinkInventories();
	if (Candidates.Num() > 0 && !GetWorld()->GetTimerManager().IsTimerActive(Timer))
	{
		GetWorld()->GetTimerManager().SetTimer(Timer, this, &UQMAbilitySubsystem::LinkInventories, 0.5f, true);
	}
}

void UQMAbilitySubsystem::LinkInventories()
{
	for (int32 Index = Candidates.Num() - 1; Index >= 0; --Index)
	{
		UQMInventoryComponent* Inventory = Candidates[Index].Get();
		AActor* Owner = Inventory ? Inventory->GetOwner() : nullptr;
		if (!Owner || Owner->FindComponentByClass<UQMAbilityLinkComponent>())
		{
			Candidates.RemoveAtSwap(Index);
		}
		else if (UQMAbilityLinkComponent::FindAbilitySystem(Inventory))
		{
			UQMAbilityLinkComponent* Link = NewObject<UQMAbilityLinkComponent>(Owner, TEXT("QuartermasterAbilities"), RF_Transient);
			Link->RegisterComponent();
			Candidates.RemoveAtSwap(Index);
		}
	}
	if (Candidates.Num() == 0 && GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(Timer);
	}
}
