// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "World/QMWorldSubsystem.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/QMInventoryComponent.h"
#include "QMSettings.h"
#include "QuartermasterModule.h"
#include "Save/QMActorSnapshot.h"
#include "Save/QMSaveSubsystem.h"
#include "UObject/Package.h"
#include "UObject/UObjectIterator.h"
#include "World/QMInteractable.h"
#include "World/QMItemActor.h"
#include "World/QMPickupComponent.h"
#include "World/QMWorldItem.h"

namespace
{
	/** Seconds between two checks for auto-pickup and for players who walked away from an open container. */
	constexpr float UpdateInterval = 0.1f;
}

UQMWorldSubsystem* UQMWorldSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine && WorldContext ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UQMWorldSubsystem>() : nullptr;
}

bool UQMWorldSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UQMWorldSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LevelAddedHandle = FWorldDelegates::LevelAddedToWorld.AddUObject(this, &UQMWorldSubsystem::HandleLevelAdded);
	PlayerJoinedHandle = FGameModeEvents::GameModePostLoginEvent.AddUObject(this, &UQMWorldSubsystem::HandlePlayerJoined);
	PlayerLeftHandle = FGameModeEvents::GameModeLogoutEvent.AddUObject(this, &UQMWorldSubsystem::HandlePlayerLeft);
}

void UQMWorldSubsystem::Deinitialize()
{
	FWorldDelegates::LevelAddedToWorld.Remove(LevelAddedHandle);
	FGameModeEvents::GameModePostLoginEvent.Remove(PlayerJoinedHandle);
	FGameModeEvents::GameModeLogoutEvent.Remove(PlayerLeftHandle);
	Super::Deinitialize();
}

void UQMWorldSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (World.GetNetMode() == NM_Client)
	{
		return;
	}

	// Player controllers and player states can come along when a session changes the level. They are in the new world now.
	for (TObjectIterator<UQMInventoryComponent> It; It; ++It)
	{
		if (It->GetWorld() == &World && It->HasBegunPlay())
		{
			Inventories.AddUnique(*It);
		}
	}
	if (UQMSaveSubsystem* Saves = UQMSaveSubsystem::Get(&World))
	{
		Records = Saves->TakeCarriedData();
		UE_LOG(LogQuartermaster, Verbose, TEXT("%s begins with %d inventories from the level before."), *World.GetMapName(), Records.Inventories.Num());
	}
	for (const UQMInventoryComponent* Inventory : GetInventories())
	{
		Records.Inventories.Remove(Inventory->GetSaveId());
	}
	ApplyRemovedActors();
	SpawnDrops();
}

TStatId UQMWorldSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UQMWorldSubsystem, STATGROUP_Tickables);
}

void UQMWorldSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	TimeSinceUpdate += DeltaTime;
	if (TimeSinceUpdate >= UpdateInterval && GetWorld()->GetNetMode() != NM_Client)
	{
		TimeSinceUpdate = 0.f;
		FindNewPlayers();
		CollectNearbyItems();
		CloseDistantContainers();
	}
}

// ----------------------------------------------------------------------------------------------------------- Registration

void UQMWorldSubsystem::RegisterInventory(UQMInventoryComponent& Inventory)
{
	Inventories.AddUnique(&Inventory);
	if (Inventory.HasInventoryAuthority() && Inventory.bSaveContents)
	{
		RestoreInventory(Inventory);
	}
}

void UQMWorldSubsystem::UnregisterInventory(UQMInventoryComponent& Inventory)
{
	Inventories.RemoveAllSwap([&Inventory](const TWeakObjectPtr<UQMInventoryComponent>& Candidate) { return !Candidate.IsValid() || Candidate.Get() == &Inventory; });
}

void UQMWorldSubsystem::RegisterWorldItem(AQMWorldItem& WorldItem)
{
	WorldItems.AddUnique(&WorldItem);
}

void UQMWorldSubsystem::UnregisterWorldItem(AQMWorldItem& WorldItem)
{
	WorldItems.RemoveAllSwap([&WorldItem](const TWeakObjectPtr<AQMWorldItem>& Candidate) { return !Candidate.IsValid() || Candidate.Get() == &WorldItem; });
}

void UQMWorldSubsystem::RegisterDroppedActor(UQMPickupComponent& Pickup)
{
	DroppedActors.RemoveAllSwap([](const TWeakObjectPtr<UQMPickupComponent>& Candidate) { return !Candidate.IsValid(); });
	DroppedActors.AddUnique(&Pickup);
}

TArray<UQMInventoryComponent*> UQMWorldSubsystem::GetInventories() const
{
	TArray<UQMInventoryComponent*> Result;
	for (const TWeakObjectPtr<UQMInventoryComponent>& Inventory : Inventories)
	{
		if (Inventory.IsValid())
		{
			Result.Add(Inventory.Get());
		}
	}
	return Result;
}

TArray<AQMWorldItem*> UQMWorldSubsystem::GetWorldItems() const
{
	TArray<AQMWorldItem*> Result;
	for (const TWeakObjectPtr<AQMWorldItem>& WorldItem : WorldItems)
	{
		if (WorldItem.IsValid())
		{
			Result.Add(WorldItem.Get());
		}
	}
	return Result;
}

TArray<UQMInventoryComponent*> UQMWorldSubsystem::FindInventoriesNear(FVector Location, float Radius) const
{
	TArray<TPair<double, UQMInventoryComponent*>> Found;
	for (UQMInventoryComponent* Inventory : GetInventories())
	{
		const AActor* Avatar = Inventory->GetAvatar();
		const double Distance = Avatar ? FVector::DistSquared(Avatar->GetActorLocation(), Location) : UE_DOUBLE_BIG_NUMBER;
		if (Distance <= FMath::Square(static_cast<double>(Radius)))
		{
			Found.Emplace(Distance, Inventory);
		}
	}
	Found.Sort([](const TPair<double, UQMInventoryComponent*>& A, const TPair<double, UQMInventoryComponent*>& B) { return A.Key < B.Key; });

	TArray<UQMInventoryComponent*> Result;
	for (const TPair<double, UQMInventoryComponent*>& Entry : Found)
	{
		Result.Add(Entry.Value);
	}
	return Result;
}

TArray<UQMInventoryComponent*> UQMWorldSubsystem::FindUsableContainers(UQMInventoryComponent& User, float Radius, EQMAccess Access) const
{
	TArray<TPair<float, UQMInventoryComponent*>> Found;
	for (UQMInventoryComponent* Inventory : GetInventories())
	{
		if (Inventory == &User || Inventory->BelongsToPlayer() || Cast<AQMWorldItem>(Inventory->GetOwner()))
		{
			continue;
		}
		const float Distance = Inventory->GetDistanceTo(&User);
		if (Distance <= Radius && Inventory->CheckAccess(&User, Access) == EQMResult::Success)
		{
			Found.Emplace(Distance, Inventory);
		}
	}
	Found.Sort([](const TPair<float, UQMInventoryComponent*>& A, const TPair<float, UQMInventoryComponent*>& B) { return A.Key < B.Key; });

	TArray<UQMInventoryComponent*> Result;
	for (const TPair<float, UQMInventoryComponent*>& Entry : Found)
	{
		Result.Add(Entry.Value);
	}
	return Result;
}

UQMInventoryComponent* UQMWorldSubsystem::FindLocalPlayerInventory() const
{
	for (UQMInventoryComponent* Inventory : GetInventories())
	{
		if (Inventory->IsLocallyControlled())
		{
			return Inventory;
		}
	}
	return nullptr;
}

// --------------------------------------------------------------------------------------------------------- Regular updates

void UQMWorldSubsystem::FindNewPlayers()
{
	// Controllers and player states exist before anyone knows which player they are for, and not every way to join a session
	// announces it. Characters report it themselves when they are possessed.
	for (UQMInventoryComponent* Inventory : GetInventories())
	{
		if (Inventory->LastPlayerSaveId.IsNone() && !Inventory->GetOwner()->IsA<APawn>() && Inventory->BelongsToPlayer() && !Inventory->GetPlayerIdentity().IsEmpty())
		{
			Inventory->HandlePlayerReady();
		}
	}
}

void UQMWorldSubsystem::HandlePutDown(AActor& Actor, UQMInventoryComponent& Inventory)
{
	UQMWorldSubsystem* Subsystem = Inventory.bAutoPickup && Inventory.BelongsToPlayer() ? Get(&Inventory) : nullptr;
	if (Subsystem)
	{
		Subsystem->PutDown.Add({ &Actor, &Inventory });
	}
}

void UQMWorldSubsystem::CollectNearbyItems()
{
	const UQMSettings& Settings = UQMSettings::Get();
	PutDown.RemoveAllSwap([](const FPutDown& Entry) { return !Entry.Actor.IsValid() || !Entry.Inventory.IsValid(); });
	for (UQMInventoryComponent* Inventory : GetInventories())
	{
		const AActor* Avatar = Inventory->bAutoPickup && Inventory->BelongsToPlayer() ? Inventory->GetAvatar() : nullptr;
		if (!Avatar || !Avatar->IsA<APawn>())
		{
			continue;
		}
		const float Radius = Inventory->AutoPickupRadius > 0.f ? Inventory->AutoPickupRadius : Settings.AutoPickupRadius;
		const FVector Feet = Avatar->GetActorLocation() - FVector(0.f, 0.f, Avatar->GetSimpleCollisionHalfHeight());

		TArray<AActor*> Nearby;
		for (AQMWorldItem* WorldItem : GetWorldItems())
		{
			if (FVector::DistSquared(WorldItem->GetActorLocation(), Feet) <= FMath::Square(Radius))
			{
				Nearby.Add(WorldItem);
			}
		}

		// Actors of marked assets are not registered anywhere. They are found in the same way as by the interact key.
		TArray<FOverlapResult> Overlaps;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(QMAutoPickup), false, Avatar);
		GetWorld()->OverlapMultiByChannel(Overlaps, Feet, FQuat::Identity, Settings.InteractionChannel, FCollisionShape::MakeSphere(Radius), Params);
		for (const FOverlapResult& Overlap : Overlaps)
		{
			if (AActor* Actor = Overlap.GetActor())
			{
				Nearby.AddUnique(Actor);
			}
		}

		PutDown.RemoveAllSwap([Inventory, &Nearby](const FPutDown& Entry) { return Entry.Inventory == Inventory && !Nearby.Contains(Entry.Actor.Get()); });
		for (AActor* Actor : Nearby)
		{
			const bool bLeaveAlone = PutDown.ContainsByPredicate([Inventory, Actor](const FPutDown& Entry) { return Entry.Inventory == Inventory && Entry.Actor == Actor; });
			if (bLeaveAlone || !IsValid(Actor) || !IsValid(Inventory))
			{
				continue;
			}
			AQMWorldItem* WorldItem = Cast<AQMWorldItem>(Actor);
			const bool bLongEnough = IsPartOfLevel(*Actor) || Actor->GetGameTimeSinceCreation() >= Settings.AutoPickupDelay;
			if (WorldItem ? WorldItem->CanBeAutoCollected() : bLongEnough && QMInteraction::IsCollectedAutomatically(Actor, Inventory))
			{
				Inventory->PickUpActor(Actor);
			}
		}
	}
}

void UQMWorldSubsystem::CloseDistantContainers()
{
	for (UQMInventoryComponent* Inventory : GetInventories())
	{
		if (!Inventory->IsOpen())
		{
			continue;
		}
		bool bLostUser = false;
		for (const TWeakObjectPtr<UQMInventoryComponent>& User : TArray<TWeakObjectPtr<UQMInventoryComponent>>(Inventory->Users))
		{
			if (!User.IsValid())
			{
				bLostUser = true;
			}
			else if (Inventory->CheckAccess(User.Get(), EQMAccess::View) != EQMResult::Success)
			{
				Inventory->CloseFor(User.Get());
			}
		}
		if (bLostUser)
		{
			Inventory->Users.RemoveAll([](const TWeakObjectPtr<UQMInventoryComponent>& User) { return !User.IsValid(); });
			Inventory->UserCount = Inventory->Users.Num();
			Inventory->HandleUsersChanged();
		}
	}
}

// ------------------------------------------------------------------------------------------------------------ Persistence

bool UQMWorldSubsystem::IsPartOfLevel(const AActor& Actor)
{
	return Actor.IsNetStartupActor() || Actor.HasAnyFlags(RF_WasLoaded);
}

FName UQMWorldSubsystem::GetLevelName() const
{
	const UWorld* World = GetWorld();
	return World && World->PersistentLevel ? FName(*UWorld::RemovePIEPrefix(World->PersistentLevel->GetPackage()->GetName())) : NAME_None;
}

FName UQMWorldSubsystem::GetStableName(const AActor& Actor)
{
	const ULevel* Level = Actor.GetLevel();
	const UWorld* World = Actor.GetWorld();
	const UPackage* Package = nullptr;
	if (Level && !Level->IsWorldPartitionRuntimeCell())
	{
		// Actors in different sublevels may have the same name.
		Package = Level->GetPackage();
	}
	else if (World)
	{
		// The cells of a partitioned world change whenever it is built, but its actors have unique names.
		Package = World->PersistentLevel->GetPackage();
	}
	const FString PackageName = Package ? UWorld::RemovePIEPrefix(Package->GetName()) : FString();
	return FName(*(PackageName + TEXT(".") + Actor.GetName()));
}

void UQMWorldSubsystem::RemoveFromWorld(AActor& Actor)
{
	UQMWorldSubsystem* Subsystem = Get(&Actor);
	if (Subsystem && IsPartOfLevel(Actor))
	{
		Subsystem->Records.RemovedActors.Add(GetStableName(Actor));
	}
	if (Actor.GetNetMode() != NM_Standalone && !Actor.GetIsReplicated())
	{
		// Clients are only told about the destruction of actors that replicate.
		Actor.SetReplicates(true);
	}
	Actor.Destroy();
}

void UQMWorldSubsystem::ApplyRemovedActors(ULevel* Level)
{
	if (Records.RemovedActors.Num() == 0 || GetWorld()->GetNetMode() == NM_Client)
	{
		return;
	}
	for (ULevel* Candidate : GetWorld()->GetLevels())
	{
		if (!Candidate || (Level && Candidate != Level))
		{
			continue;
		}
		for (AActor* Actor : TArray<AActor*>(ObjectPtrDecay(Candidate->Actors)))
		{
			if (IsValid(Actor) && IsPartOfLevel(*Actor) && Records.RemovedActors.Contains(GetStableName(*Actor)))
			{
				RemoveFromWorld(*Actor);
			}
		}
	}
}

void UQMWorldSubsystem::HandlePlayerJoined(AGameModeBase* GameMode, APlayerController* Player)
{
	if (!GameMode || GameMode->GetWorld() != GetWorld())
	{
		return;
	}
	// Inventories of player controllers and player states exist before the player is known.
	for (UQMInventoryComponent* Inventory : GetInventories())
	{
		if (Inventory->GetPlayerController() == Player && !Inventory->GetOwner()->IsA<APawn>())
		{
			Inventory->HandlePlayerReady();
		}
	}
}

void UQMWorldSubsystem::HandlePlayerLeft(AGameModeBase* GameMode, AController* Player)
{
	if (!GameMode || GameMode->GetWorld() != GetWorld() || GetWorld()->bIsTearingDown)
	{
		return;
	}
	for (UQMInventoryComponent* Inventory : GetInventories())
	{
		if (Inventory->GetPlayerController() == Player && !Inventory->GetOwner()->IsA<APawn>())
		{
			Inventory->HandlePlayerLeft();
		}
	}
}

void UQMWorldSubsystem::HandleLevelAdded(ULevel* Level, UWorld* World)
{
	if (Level && World == GetWorld())
	{
		ApplyRemovedActors(Level);
	}
}

FQMWorldSaveData UQMWorldSubsystem::CaptureWorld() const
{
	FQMWorldSaveData Data = Records;
	Data.Version = QM_SAVE_VERSION;
	for (const UQMInventoryComponent* Inventory : GetInventories())
	{
		const FName SaveId = Inventory->GetSaveId();
		if (Inventory->bSaveContents && Inventory->HasInventoryAuthority() && !SaveId.IsNone())
		{
			Data.Inventories.Add(SaveId, Inventory->SaveToData());
		}
	}
	const FName Level = GetLevelName();
	for (const AQMWorldItem* WorldItem : GetWorldItems())
	{
		if (!WorldItem->GetInventory()->bSaveContents && !WorldItem->GetInventory()->IsEmpty() && !WorldItem->IsActorBeingDestroyed())
		{
			FQMSavedDrop& Drop = Data.Drops.AddDefaulted_GetRef();
			Drop.Level = Level;
			Drop.Transform = WorldItem->GetActorTransform();
			Drop.Contents = WorldItem->GetInventory()->SaveToData();
		}
	}
	for (const TWeakObjectPtr<UQMPickupComponent>& Pickup : DroppedActors)
	{
		AActor* Actor = Pickup.IsValid() ? Pickup->GetOwner() : nullptr;
		if (Actor && Pickup->GetStoredInstance().IsValid() && !Actor->IsActorBeingDestroyed())
		{
			FQMItemInstance Item = Pickup->GetStoredInstance();
			Item.State.ActorData = QMActorSnapshot::Capture(*Actor);
			const UQMInventoryComponent* Inventory = UQMInventoryComponent::FindOn(Actor);

			FQMSavedDrop& Drop = Data.Drops.AddDefaulted_GetRef();
			Drop.Level = Level;
			Drop.Transform = Actor->GetActorTransform();
			Drop.ActorItem.Capture(Item, GetWorld()->GetTimeSeconds());
			Drop.Contents = Inventory ? Inventory->SaveToData() : FQMInventorySaveData();
		}
	}
	return Data;
}

void UQMWorldSubsystem::RestoreWorld(const FQMWorldSaveData& Data)
{
	if (GetWorld()->GetNetMode() == NM_Client)
	{
		return;
	}
	const auto RemoveQuietly = [](AActor& Actor)
	{
		if (UQMInventoryComponent* Inventory = UQMInventoryComponent::FindOn(&Actor))
		{
			// Nothing may be left behind.
			Inventory->WhenOwnerDestroyed = EQMDestroyedPolicy::DestroyContents;
		}
		Actor.Destroy();
	};
	for (AQMWorldItem* WorldItem : GetWorldItems())
	{
		if (!WorldItem->GetInventory()->bSaveContents)
		{
			RemoveQuietly(*WorldItem);
		}
	}
	for (const TWeakObjectPtr<UQMPickupComponent>& Pickup : TArray<TWeakObjectPtr<UQMPickupComponent>>(DroppedActors))
	{
		if (Pickup.IsValid() && Pickup->GetOwner())
		{
			RemoveQuietly(*Pickup->GetOwner());
		}
	}
	DroppedActors.Reset();

	Records = Data;
	ApplyRemovedActors();
	for (UQMInventoryComponent* Inventory : GetInventories())
	{
		if (Inventory->bSaveContents && Inventory->HasInventoryAuthority())
		{
			RestoreInventory(*Inventory);
		}
	}
	SpawnDrops();
}

void UQMWorldSubsystem::SpawnDrops()
{
	UWorld* World = GetWorld();
	const FName Level = GetLevelName();
	TArray<FQMSavedDrop> Drops;
	for (int32 Index = Records.Drops.Num() - 1; Index >= 0; --Index)
	{
		if (Records.Drops[Index].Level == Level)
		{
			Drops.Add(MoveTemp(Records.Drops[Index]));
			Records.Drops.RemoveAt(Index);
		}
	}
	for (const FQMSavedDrop& Drop : Drops)
	{
		const FQMItemInstance Item = Drop.ActorItem.MakeInstance(World->GetTimeSeconds());
		if (AActor* Actor = Item.IsValid() ? QMItemActor::Spawn(*World, Item, Drop.Transform, false) : nullptr)
		{
			if (UQMInventoryComponent* Inventory = UQMInventoryComponent::FindOn(Actor))
			{
				Inventory->LoadFromData(Drop.Contents);
			}
			continue;
		}
		if (AQMWorldItem* WorldItem = AQMWorldItem::Spawn(*World, FTransform(Drop.Transform.GetRotation(), Drop.Transform.GetLocation())))
		{
			WorldItem->GetInventory()->LoadFromData(Drop.Contents);
			if (Item.IsValid())
			{
				// The actor class is gone, but the item still exists.
				WorldItem->GetInventory()->AddItemInstance(Item);
			}
		}
	}
}

void UQMWorldSubsystem::StashInventory(FName SaveId, const UQMInventoryComponent& Inventory)
{
	if (!SaveId.IsNone())
	{
		Records.Inventories.Add(SaveId, Inventory.SaveToData());
	}
}

bool UQMWorldSubsystem::RestoreInventory(UQMInventoryComponent& Inventory)
{
	FQMInventorySaveData Data;
	if (!Records.Inventories.RemoveAndCopyValue(Inventory.GetSaveId(), Data))
	{
		return false;
	}
	Inventory.LoadFromData(Data);
	UE_LOG(LogQuartermaster, Verbose, TEXT("Restored the contents of %s for '%s'."), *Inventory.GetFullName(), *Inventory.GetSaveId().ToString());
	return true;
}
