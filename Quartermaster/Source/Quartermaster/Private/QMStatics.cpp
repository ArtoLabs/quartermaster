// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMStatics.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemRegistry.h"
#include "Kismet/GameplayStatics.h"
#include "Loot/QMLootTable.h"
#include "QMSettings.h"
#include "Trade/QMCurrency.h"
#include "World/QMItemActor.h"
#include "World/QMWorldItem.h"

UQMInventoryComponent* UQMStatics::GetInventory(const AActor* Actor)
{
	UQMInventoryComponent* Inventory = UQMInventoryComponent::FindOn(Actor);
	const APawn* Pawn = Cast<APawn>(Actor);
	if (!Inventory && Pawn)
	{
		Inventory = UQMInventoryComponent::FindOn(Pawn->GetController());
		Inventory = Inventory ? Inventory : UQMInventoryComponent::FindOn(Pawn->GetPlayerState());
	}
	return Inventory;
}

UQMInventoryComponent* UQMStatics::GetPlayerInventory(const UObject* WorldContext, int32 PlayerIndex)
{
	const APlayerController* Controller = UGameplayStatics::GetPlayerController(WorldContext, PlayerIndex);
	if (!Controller)
	{
		return nullptr;
	}
	UQMInventoryComponent* Inventory = UQMInventoryComponent::FindOn(Controller->GetPawn());
	Inventory = Inventory ? Inventory : UQMInventoryComponent::FindOn(Controller);
	return Inventory ? Inventory : UQMInventoryComponent::FindOn(Controller->PlayerState);
}

bool UQMStatics::IsInventoryItem(const UObject* Asset)
{
	const UQMItemRegistry* Registry = UQMItemRegistry::Get();
	return Registry && Registry->IsAssetCompatible(Asset);
}

UQMItemDefinition* UQMStatics::GetItemOfAsset(const UObject* Asset)
{
	UQMItemRegistry* Registry = UQMItemRegistry::Get();
	return Registry ? Registry->FindItemForAsset(Asset) : nullptr;
}

UQMItemDefinition* UQMStatics::GetItemOfActor(const AActor* Actor)
{
	UQMItemRegistry* Registry = UQMItemRegistry::Get();
	return Registry ? Registry->FindItemForActor(Actor) : nullptr;
}

UQMItemDefinition* UQMStatics::FindItem(FName ItemId)
{
	UQMItemRegistry* Registry = UQMItemRegistry::Get();
	return Registry ? Registry->FindItemById(ItemId) : nullptr;
}

FQMItemInstance UQMStatics::MakeItem(UQMItemDefinition* Item, int32 Quantity, int32 Level)
{
	const UQMItemRegistry* Registry = UQMItemRegistry::Get();
	if (!Item || Quantity <= 0 || !Registry || !Registry->IsRegistered(Item))
	{
		return FQMItemInstance();
	}
	FRandomStream Random(FMath::Rand());
	return Item->CreateInstance(Quantity, Level, Random);
}

FVector UQMStatics::FindGround(const UWorld& World, const FVector& Location, const AActor* Ignored)
{
	FHitResult Hit;
	const FCollisionQueryParams Parameters(SCENE_QUERY_STAT(QMFindGround), false, Ignored);
	const FVector Above = Location + FVector(0.0, 0.0, 50.0);
	const FVector Below = Location - FVector(0.0, 0.0, 1000.0);
	return World.LineTraceSingleByChannel(Hit, Above, Below, ECC_WorldStatic, Parameters) ? FVector(Hit.Location) : Location;
}

AActor* UQMStatics::SpawnItem(const UObject* WorldContext, const FQMItemInstance& Item, FVector Location)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	const UQMItemRegistry* Registry = UQMItemRegistry::Get();
	if (!World || World->GetNetMode() == NM_Client || !Item.IsValid() || !Registry || !Registry->IsRegistered(Item.Definition))
	{
		return nullptr;
	}
	FQMItemInstance Copy = Item;
	Copy.Id = Copy.Id.IsValid() ? Copy.Id : FGuid::NewGuid();
	const FTransform Transform(FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0), FindGround(*World, Location));
	if (Copy.Quantity == 1)
	{
		if (AActor* Actor = QMItemActor::Spawn(*World, Copy, Transform, true))
		{
			return Actor;
		}
	}
	AQMWorldItem* WorldItem = AQMWorldItem::Spawn(*World, Transform);
	if (WorldItem)
	{
		WorldItem->GetInventory()->AddItemInstance(Copy);
		WorldItem->PlayToss(Location);
	}
	return WorldItem;
}

TArray<AActor*> UQMStatics::SpawnLoot(const UObject* WorldContext, const UQMLootTable* LootTable, FVector Location, int32 Level, float Luck, UQMInventoryComponent* Looter, bool bAsBag)
{
	TArray<AActor*> Result;
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	if (!World || !LootTable || World->GetNetMode() == NM_Client)
	{
		return Result;
	}
	const TArray<FQMItemInstance> Loot = LootTable->Roll(Level, Luck, 0, Looter);
	if (bAsBag && Loot.Num() > 1)
	{
		if (AQMWorldItem* Bag = AQMWorldItem::Spawn(*World, FTransform(FindGround(*World, Location))))
		{
			for (const FQMItemInstance& Item : Loot)
			{
				Bag->GetInventory()->AddItemInstance(Item);
			}
			Bag->PlayToss(Location);
			Result.Add(Bag);
		}
		return Result;
	}
	for (int32 Index = 0; Index < Loot.Num(); ++Index)
	{
		// Spread evenly, so that nothing lies on top of each other.
		const float Angle = UE_TWO_PI * Index / Loot.Num();
		const float Distance = Loot.Num() > 1 ? 40.f + 12.f * Loot.Num() : 0.f;
		const FVector Offset(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0);
		AActor* Actor = SpawnItem(World, Loot[Index], Location + Offset);
		if (AQMWorldItem* WorldItem = Cast<AQMWorldItem>(Actor))
		{
			WorldItem->PlayToss(Location);
		}
		if (Actor)
		{
			Result.Add(Actor);
		}
	}
	return Result;
}

FText UQMStatics::GetItemName(const FQMItemInstance& Item)
{
	return Item.GetDisplayName();
}

float UQMStatics::GetItemStat(const FQMItemInstance& Item, FGameplayTag Stat, float DefaultValue)
{
	return Item.State.GetStat(Stat, DefaultValue);
}

bool UQMStatics::GetItemCustomValue(const FQMItemInstance& Item, FName Key, FString& Value)
{
	const FString* Found = Item.State.FindCustomValue(Key);
	Value = Found ? *Found : FString();
	return Found != nullptr;
}

float UQMStatics::GetItemDurability(const FQMItemInstance& Item)
{
	return Item.GetDurabilityFraction();
}

float UQMStatics::GetItemValue(const FQMItemInstance& Item)
{
	return Item.GetUnitValue() * Item.Quantity;
}

float UQMStatics::GetItemWeight(const FQMItemInstance& Item)
{
	return Item.GetStackWeight();
}

FGameplayTagContainer UQMStatics::GetItemTags(const FQMItemInstance& Item)
{
	return Item.GetAllTags();
}

bool UQMStatics::HasItemFlag(const FQMItemInstance& Item, EQMItemFlags Flag)
{
	return Item.HasFlag(Flag);
}

int64 UQMStatics::GetMoney(const UQMInventoryComponent* Inventory, FName Currency)
{
	return Inventory ? QMCurrency::Count(*Inventory, Currency) : 0;
}

FQMOperationResult UQMStatics::GiveMoney(UQMInventoryComponent* Inventory, int64 Amount, FName Currency)
{
	if (!Inventory || Amount < 0)
	{
		return FQMOperationResult(EQMResult::InvalidRequest);
	}
	return Inventory->HasInventoryAuthority() ? FQMOperationResult(QMCurrency::Give(*Inventory, Amount, Currency)) : FQMOperationResult(EQMResult::NotAuthority);
}

FQMOperationResult UQMStatics::TakeMoney(UQMInventoryComponent* Inventory, int64 Amount, FName Currency)
{
	if (!Inventory || Amount < 0)
	{
		return FQMOperationResult(EQMResult::InvalidRequest);
	}
	return Inventory->HasInventoryAuthority() ? FQMOperationResult(QMCurrency::Pay(*Inventory, Amount, Currency)) : FQMOperationResult(EQMResult::NotAuthority);
}

FText UQMStatics::FormatMoney(int64 Amount, FName Currency)
{
	return QMCurrency::Format(Amount, Currency);
}

FText UQMStatics::GetResultMessage(const FQMOperationResult& Result)
{
	return Result.Detail.IsEmpty() ? QMText::GetResultText(Result.Code) : Result.Detail;
}

FQMOperationResult UQMStatics::MakeResult(EQMResult Code, FText Detail)
{
	return Code == EQMResult::Success ? FQMOperationResult(EQMResult::Success, 1, 1) : FQMOperationResult::Fail(Code, Detail);
}
