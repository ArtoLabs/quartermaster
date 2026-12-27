// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMTestWorld.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Items/QMItemRegistry.h"
#include "UObject/Package.h"
#include "UObject/UObjectIterator.h"

FQMTestWorld::FQMTestWorld(FAutomationTestBase& InTest)
	: Test(InTest)
{
	GameInstance = NewObject<UGameInstance>(GEngine);
	GameInstance->AddToRoot();
	GameInstance->InitializeStandalone(TEXT("QMTestWorld"));
	World = GameInstance->GetWorld();
	StartLevel();
	World->BeginPlay();
}

FQMTestWorld::~FQMTestWorld()
{
	EndLevel(EEndPlayReason::Quit);
	GameInstance->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	GameInstance->RemoveFromRoot();
	if (UQMItemRegistry* Registry = UQMItemRegistry::Get())
	{
		for (UQMItemDefinition* Definition : Definitions)
		{
			Registry->UnregisterRuntimeItem(Definition);
		}
	}
	for (TObjectIterator<UQMTestListener> Iterator; Iterator; ++Iterator)
	{
		Iterator->RemoveFromRoot();
	}
	CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
}

void FQMTestWorld::StartLevel()
{
	World->SetGameMode(FURL());
	World->InitializeActorsForPlay(FURL());
}

void FQMTestWorld::EndLevel(EEndPlayReason::Type Reason)
{
	World->BeginTearingDown();
	for (FActorIterator Iterator(World); Iterator; ++Iterator)
	{
		Iterator->RouteEndPlay(Reason);
	}
}

void FQMTestWorld::ReplaceLevel()
{
	EndLevel(EEndPlayReason::LevelTransition);
	World->DestroyWorld(true);
	World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("QMNextLevel"));
	World->SetGameInstance(GameInstance);
	GameInstance->GetWorldContext()->SetCurrentWorld(World);
}

UQMInventoryComponent* FQMTestWorld::OpenNextLevel(ETravel Travel)
{
	ReplaceLevel();
	if (Travel == ETravel::Seamless)
	{
		ReplaceLevel();
	}
	StartLevel();
	UQMInventoryComponent* Player = Travel == ETravel::LevelFirst ? nullptr : SpawnPlayer();
	World->BeginPlay();
	return Player ? Player : SpawnPlayer();
}

void FQMTestWorld::Advance(float Seconds, float Step)
{
	// The engine does not simulate more than 0.4 seconds per frame.
	Step = FMath::Min(Step, 0.25f);
	while (Seconds > UE_KINDA_SMALL_NUMBER)
	{
		// Timers only run once per frame.
		++GFrameCounter;
		World->Tick(LEVELTICK_All, FMath::Min(Seconds, Step));
		Seconds -= Step;
	}
}

UQMItemDefinition* FQMTestWorld::MakeItem(const TCHAR* Name, int32 MaxStackSize, const TFunction<void(UQMItemDefinition&)>& Configure)
{
	const FName UniqueName = MakeUniqueObjectName(GetTransientPackage(), UQMItemDefinition::StaticClass(), FName(*FString::Printf(TEXT("QMTest_%s"), Name)));
	UQMItemDefinition* Definition = NewObject<UQMItemDefinition>(GetTransientPackage(), UniqueName, RF_Transient);
	Definition->ItemId = UniqueName;
	Definition->DisplayName = FText::FromString(Name);
	Definition->Category = QMTags::Category_Misc;
	Definition->Rarity = QMTags::Rarity_Common;
	Definition->MaxStackSize = MaxStackSize;
	if (Configure)
	{
		Configure(*Definition);
	}
	Definition->InvalidateCaches();
	UQMItemRegistry::Get()->RegisterRuntimeItem(Definition);
	Definitions.Add(Definition);
	return Definition;
}

AActor* FQMTestWorld::SpawnActor(const FVector& Location)
{
	AActor* Actor = World->SpawnActor<AActor>();
	USceneComponent* Root = NewObject<USceneComponent>(Actor);
	Actor->SetRootComponent(Root);
	Root->RegisterComponent();
	Actor->SetActorLocation(Location);
	return Actor;
}

UQMInventoryComponent* FQMTestWorld::AddInventory(AActor& Actor, const TFunction<void(UQMInventoryComponent&)>& Configure)
{
	UQMInventoryComponent* Inventory = NewObject<UQMInventoryComponent>(&Actor);
	if (Configure)
	{
		Configure(*Inventory);
	}
	Actor.AddInstanceComponent(Inventory);
	Inventory->RegisterComponent();
	return Inventory;
}

UQMInventoryComponent* FQMTestWorld::SpawnStorage(int32 Slots, const FVector& Location)
{
	return AddInventory(*SpawnActor(Location), [Slots](UQMInventoryComponent& Inventory)
	{
		Inventory.Capacity = Slots;
	});
}

UQMInventoryComponent* FQMTestWorld::SpawnInventory(const FQMInventoryLayout& Layout, const FVector& Location)
{
	return AddInventory(*SpawnActor(Location), [&Layout](UQMInventoryComponent& Inventory)
	{
		Inventory.Setup = EQMInventorySetup::Custom;
		Inventory.CustomLayout = Layout;
	});
}

UQMInventoryComponent* FQMTestWorld::SpawnPlayer(const FVector& Location, const FQMInventoryLayout* Layout)
{
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACharacter* Character = World->SpawnActor<ACharacter>(Location, FRotator::ZeroRotator, Parameters);
	Character->GetCharacterMovement()->GravityScale = 0.f;
	UQMInventoryComponent* Inventory = AddInventory(*Character, [Layout](UQMInventoryComponent& NewInventory)
	{
		if (Layout)
		{
			NewInventory.Setup = EQMInventorySetup::Custom;
			NewInventory.CustomLayout = *Layout;
		}
	});
	APlayerController* Controller = World->SpawnActor<AQMTestController>();
	Controller->Possess(Character);
	return Inventory;
}

void FQMTestWorld::SpawnFloor()
{
	AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(0.0, 0.0, -50.0), FRotator::ZeroRotator);
	Floor->SetMobility(EComponentMobility::Movable);
	Floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Floor->SetActorScale3D(FVector(100.0, 100.0, 1.0));
}

bool FQMTestWorld::Expect(const TCHAR* What, const FQMOperationResult& Actual, EQMResult Expected, int32 ExpectedAmount) const
{
	if (Actual.Code == Expected && (ExpectedAmount < 0 || Actual.Processed == ExpectedAmount))
	{
		return true;
	}
	Test.AddError(FString::Printf(TEXT("%s: expected %s (%d), but got %s (%d of %d)"), What, *UEnum::GetValueAsString(Expected), ExpectedAmount,
		*UEnum::GetValueAsString(Actual.Code), Actual.Processed, Actual.Requested), 1);
	return false;
}

FGuid FQMTestWorld::FindId(const UQMInventoryComponent& Inventory, const UQMItemDefinition* Item)
{
	const FQMInventoryEntry* Best = nullptr;
	for (const FQMInventoryEntry& Entry : Inventory.GetEntries())
	{
		if (Entry.Item.Definition == Item && (!Best || Entry.Slot.Index < Best->Slot.Index))
		{
			Best = &Entry;
		}
	}
	return Best ? Best->Item.Id : FGuid();
}

FString FQMTestWorld::Describe(const UQMInventoryComponent& Inventory, bool bWithIds)
{
	TArray<FString> Lines;
	for (const FQMInventoryEntry& Entry : Inventory.GetEntries())
	{
		FString Line = FString::Printf(TEXT("%s x%d %s[%d] r%d f%d L%d '%s'"), *Entry.Item.Definition->GetItemId().ToString(), Entry.Item.Quantity, *Entry.Slot.Container.Tag.ToString(),
			Entry.Slot.Index, Entry.Rotation, Entry.Item.Flags, Entry.Item.State.Level, *Entry.Item.State.CustomName);
		TArray<FString> Details;
		for (const FQMStat& Stat : Entry.Item.State.Stats)
		{
			Details.Add(FString::Printf(TEXT("%s=%.3f"), *Stat.Tag.ToString(), Stat.Value));
		}
		for (const FQMStatModifier& Affix : Entry.Item.State.Affixes)
		{
			Details.Add(FString::Printf(TEXT("%s:%d:%.3f"), *Affix.Stat.ToString(), static_cast<int32>(Affix.Operation), Affix.Value));
		}
		for (const FQMCustomValue& Value : Entry.Item.State.CustomData)
		{
			Details.Add(Value.Key.ToString() + TEXT("=") + Value.Value);
		}
		Details.Sort();
		Line += FString::Join(Details, TEXT(","));
		if (bWithIds)
		{
			Line += TEXT(" ") + Entry.Item.Id.ToString() + TEXT(" in ") + Entry.Slot.Container.OwnerItem.ToString();
		}
		Lines.Add(Line);
	}
	Lines.Sort();
	return FString::Join(Lines, TEXT("\n"));
}

float FQMTestWorld::SumWeight(const UQMInventoryComponent& Inventory, const FQMContainerId& Container) const
{
	float Weight = 0.f;
	for (const FQMInventoryEntry& Entry : Inventory.GetEntries())
	{
		if (Entry.Slot.Container == Container)
		{
			Weight += Entry.Item.Definition->Weight * Entry.Item.Quantity;
			for (const FQMContainerId& Inner : Inventory.GetContainersOfItem(Entry.Item.Id))
			{
				Weight += SumWeight(Inventory, Inner) * Inventory.FindContainer(Inner)->WeightMultiplier;
			}
		}
	}
	return Weight;
}

bool FQMTestWorld::Verify(const UQMInventoryComponent& Inventory, const FString& When) const
{
	TArray<FString> Problems;
	TMap<FGuid, const FQMInventoryEntry*> ById;
	TMap<FQMSlotRef, FGuid> Covered;
	TSet<FQMContainerId> Containers;

	for (const FQMInventoryEntry& Entry : Inventory.GetEntries())
	{
		if (!Entry.Item.Id.IsValid() || ById.Contains(Entry.Item.Id))
		{
			Problems.Add(TEXT("a stack has no id of its own"));
		}
		ById.Add(Entry.Item.Id, &Entry);
	}
	for (const FQMInventoryEntry& Entry : Inventory.GetEntries())
	{
		const FQMItemInstance& Item = Entry.Item;
		const FQMContainerConfig* Config = Inventory.FindContainer(Entry.Slot.Container);
		if (!Item.Definition || !Config)
		{
			Problems.Add(FString::Printf(TEXT("%s is in a container that does not exist: %s"), *GetNameSafe(Item.Definition), *Entry.Slot.ToString()));
			continue;
		}
		const FString Name = FString::Printf(TEXT("%s at %s"), *Item.Definition->GetName(), *Entry.Slot.ToString());
		Containers.Add(Entry.Slot.Container);

		const bool bOverflow = Entry.Slot.Container.Tag == QMTags::Container_Overflow;
		const int32 MaxStack = Inventory.GetMaxStackSize(Entry.Slot.Container, Item.Definition);
		if (Item.Quantity < 1 || (Item.Quantity > MaxStack && !bOverflow))
		{
			Problems.Add(FString::Printf(TEXT("%s has %d units, but only %d are allowed"), *Name, Item.Quantity, MaxStack));
		}
		if (Entry.Slot.Container.IsNested())
		{
			// Walk outwards. The loop must end at a container that is not inside an item.
			FQMContainerId Outer = Entry.Slot.Container;
			int32 Depth = 0;
			while (Outer.IsNested() && ++Depth < 20)
			{
				const FQMInventoryEntry* const* Owner = ById.Find(Outer.OwnerItem);
				Outer = Owner ? (*Owner)->Slot.Container : FQMContainerId();
			}
			if (!Outer.IsValid() || Outer.IsNested())
			{
				Problems.Add(FString::Printf(TEXT("%s is not reachable"), *Name));
			}
		}
		if (!bOverflow && Inventory.CheckAccepted(Entry.Slot.Container, Item, Entry.Slot.Index) != EQMResult::Success)
		{
			Problems.Add(FString::Printf(TEXT("%s is not accepted there (%s)"), *Name, *UEnum::GetValueAsString(Inventory.CheckAccepted(Entry.Slot.Container, Item, Entry.Slot.Index))));
		}

		// Every covered cell must be inside the container and belong to one stack only.
		const bool bGrid = Config->Layout == EQMContainerLayout::Grid;
		const FIntPoint GridSize = bGrid ? Inventory.GetGridSize(Entry.Slot.Container) : FIntPoint(1, 1);
		const FQMFootprint Footprint = bGrid ? Item.Definition->GetFootprint(Entry.Rotation) : FQMFootprint();
		for (int32 Y = 0; Y < Footprint.Size.Y; ++Y)
		{
			for (int32 X = 0; X < Footprint.Size.X; ++X)
			{
				if (!Footprint.Covers(X, Y))
				{
					continue;
				}
				FQMSlotRef Cell = Entry.Slot;
				if (bGrid)
				{
					const FIntPoint Position(Entry.Slot.Index % GridSize.X + X, Entry.Slot.Index / GridSize.X + Y);
					if (Position.X >= GridSize.X || Position.Y >= GridSize.Y)
					{
						Problems.Add(FString::Printf(TEXT("%s sticks out of the grid"), *Name));
					}
					Cell.Index = Position.Y * GridSize.X + Position.X;
				}
				else if (Entry.Slot.Index < 0 || (!bOverflow && !Config->IsUnlimitedList() && Entry.Slot.Index >= Inventory.GetSlotCount(Entry.Slot.Container)))
				{
					Problems.Add(FString::Printf(TEXT("%s is outside of the container"), *Name));
				}
				if (Covered.Contains(Cell))
				{
					Problems.Add(FString::Printf(TEXT("%s overlaps another stack"), *Name));
				}
				Covered.Add(Cell, Item.Id);
			}
		}
	}
	float CarriedWeight = 0.f;
	for (const FQMContainerConfig& Config : Inventory.GetLayout().Containers)
	{
		Containers.Add(FQMContainerId(Config.Tag));
	}
	for (const FQMContainerId& Container : Containers)
	{
		const FQMContainerConfig* Config = Inventory.FindContainer(Container);
		const float Weight = SumWeight(Inventory, Container);
		const float MaxWeight = Inventory.GetMaxContainerWeight(Container);
		if (!FMath::IsNearlyEqual(Weight, Inventory.GetContainerWeight(Container), 0.01f))
		{
			Problems.Add(FString::Printf(TEXT("%s weighs %f, but reports %f"), *Container.ToString(), Weight, Inventory.GetContainerWeight(Container)));
		}
		if (MaxWeight > 0.f && Weight > MaxWeight + 0.01f)
		{
			Problems.Add(FString::Printf(TEXT("%s holds %f kg, but only %f are allowed"), *Container.ToString(), Weight, MaxWeight));
		}
		CarriedWeight += Container.IsNested() ? 0.f : Weight * Config->WeightMultiplier;
	}
	if (!FMath::IsNearlyEqual(CarriedWeight, Inventory.GetCarriedWeight(), 0.02f))
	{
		Problems.Add(FString::Printf(TEXT("the total weight is %f, but %f is reported"), CarriedWeight, Inventory.GetCarriedWeight()));
	}

	for (const FString& Problem : Problems)
	{
		Test.AddError(FString::Printf(TEXT("%s %s"), *When, *Problem), 1);
	}
	return Problems.Num() == 0;
}
