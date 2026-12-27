// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Items/QMItemFragments.h"
#include "QMStatics.h"
#include "QMTestListener.h"
#include "QMTestWorld.h"
#include "World/QMInteractable.h"
#include "World/QMLidComponent.h"
#include "World/QMPickupComponent.h"
#include "World/QMWorldItem.h"
#include "World/QMWorldSubsystem.h"

namespace
{
	TArray<AQMWorldItem*> FindWorldItems(const FQMTestWorld& World)
	{
		return UQMWorldSubsystem::Get(&World.GetWorld())->GetWorldItems().FilterByPredicate([](const AQMWorldItem* Item) { return IsValid(Item) && !Item->IsActorBeingDestroyed(); });
	}
}

QM_TEST(FQMDroppingTest, "World.Dropping")
{
	FQMTestWorld World(*this);
	World.SpawnFloor();
	UQMItemDefinition* Arrow = World.MakeItem(TEXT("Arrow"), 20);
	UQMItemDefinition* Sword = World.MakeItem(TEXT("Sword"));
	UQMInventoryComponent* Player = World.SpawnPlayer(FVector(0.0, 0.0, 100.0));
	Player->AddItem(Arrow, 15);
	Player->AddItem(Sword, 1);
	Player->SetItemCustomValue(FQMTestWorld::FindId(*Player, Sword), TEXT("Engraving"), TEXT("Excalibur"));
	const FGuid SwordId = FQMTestWorld::FindId(*Player, Sword);

	AActor* Dropped = nullptr;
	World.Expect(TEXT("Dropping a part"), Player->DropItem(FQMTestWorld::FindId(*Player, Arrow), 5, Dropped), EQMResult::Success, 5);
	AQMWorldItem* Arrows = Cast<AQMWorldItem>(Dropped);
	if (!TestNotNull(TEXT("Something lies on the ground"), Arrows))
	{
		return false;
	}
	TestEqual(TEXT("Five arrows"), Arrows->GetInventory()->CountItem(Arrow), 5);
	TestTrue(TEXT("It lies on the floor"), FMath::IsNearlyZero(Arrows->GetActorLocation().Z, 5.0));
	TestTrue(TEXT("It lies nearby"), FVector::Dist2D(Arrows->GetActorLocation(), Player->GetOwner()->GetActorLocation()) < 250.0);
	TestEqual(TEXT("Left in the inventory"), Player->CountItem(Arrow), 10);

	// Equal items dropped nearby become one pile.
	Player->DropItem(FQMTestWorld::FindId(*Player, Arrow), 3);
	World.Advance(1.f);
	const TArray<AQMWorldItem*> Piles = FindWorldItems(World);
	TestEqual(TEXT("One pile"), Piles.Num(), 1);
	TestEqual(TEXT("Eight arrows"), Piles[0]->GetInventory()->CountItem(Arrow), 8);

	World.Expect(TEXT("Picking up"), Player->PickUpActor(Piles[0]), EQMResult::Success, 8);
	World.Advance(0.1f);
	TestEqual(TEXT("Nothing left on the ground"), FindWorldItems(World).Num(), 0);
	TestEqual(TEXT("All arrows are back"), Player->CountItem(Arrow), 15);

	// The state of an item survives the trip.
	Player->DropItem(SwordId, 0, Dropped);
	World.Expect(TEXT("Picking up the sword"), Player->PickUpActor(Dropped), EQMResult::Success, 1);
	FString Engraving;
	TestTrue(TEXT("Same sword"), Player->FindEntry(SwordId) && UQMStatics::GetItemCustomValue(Player->FindEntry(SwordId)->Item, TEXT("Engraving"), Engraving) && Engraving == TEXT("Excalibur"));

	// Not everything fits: the rest stays on the ground.
	UQMInventoryComponent* Mouse = World.SpawnPlayer(FVector(50.0, 0.0, 100.0));
	FQMInventoryLayout Tiny = FQMInventoryLayout::MakeStorageDefault(1);
	Mouse->SetLayout(Tiny);
	Player->DropItem(FQMTestWorld::FindId(*Player, Arrow), 0, Dropped);
	Mouse->AddItem(Arrow, 12);
	World.Expect(TEXT("Picking up a part"), Mouse->PickUpActor(Dropped), EQMResult::Partial, 8);
	TestTrue(TEXT("The pile is still there"), IsValid(Dropped) && CastChecked<AQMWorldItem>(Dropped)->GetInventory()->CountItem(Arrow) == 7);
	World.Verify(*Player);
	World.Verify(*Mouse);
	return true;
}

QM_TEST(FQMLootBagTest, "World.LootBags")
{
	FQMTestWorld World(*this);
	World.SpawnFloor();
	UQMItemDefinition* Arrow = World.MakeItem(TEXT("Arrow"), 20);
	UQMItemDefinition* Sword = World.MakeItem(TEXT("Sword"));
	UQMInventoryComponent* Player = World.SpawnPlayer(FVector(0.0, 0.0, 100.0));
	UQMInventoryComponent* Goblin = World.SpawnStorage(10, FVector(150.0, 0.0, 0.0));
	Goblin->AddItem(Arrow, 30);
	Goblin->AddItem(Sword, 1);

	// Destroying the owner leaves everything behind in a bag.
	Goblin->GetOwner()->Destroy();
	TArray<AQMWorldItem*> Bags = FindWorldItems(World);
	if (!TestEqual(TEXT("One bag"), Bags.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("It has to be opened"), Bags[0]->IsLootBag());
	TestTrue(TEXT("Everything is inside"), Bags[0]->GetInventory()->CountItem(Arrow) == 30 && Bags[0]->GetInventory()->HasItem(Sword));

	UQMTestListener* Events = UQMTestListener::Create(*Player);
	Player->RequestInteract(Bags[0]);
	World.Expect(TEXT("Opening the bag"), Events->LastResult, EQMResult::Success);
	TestTrue(TEXT("Open"), Bags[0]->GetInventory()->IsUsedBy(Player));
	Player->RequestTransferAll(Bags[0]->GetInventory(), Player);
	World.Expect(TEXT("Taking everything"), Events->LastResult, EQMResult::Success, 31);
	World.Advance(0.2f);
	TestEqual(TEXT("The empty bag disappears"), FindWorldItems(World).Num(), 0);

	// Dropping everything as separate items.
	Player->DropEverything(false);
	TestTrue(TEXT("The player has nothing left"), Player->IsEmpty());
	int32 Units = 0;
	for (const AQMWorldItem* Item : FindWorldItems(World))
	{
		Units += Item->GetFirstItem().Quantity;
	}
	TestEqual(TEXT("Everything is on the ground"), Units, 31);
	return true;
}

QM_TEST(FQMOriginalActorTest, "World.OriginalActors")
{
	FQMTestWorld World(*this);
	World.SpawnFloor();
	UQMItemDefinition* Lantern = World.MakeItem(TEXT("Lantern"), 1, [](UQMItemDefinition& Item)
	{
		Item.SourceAssets.Add(TSoftObjectPtr<UObject>(FSoftObjectPath(AQMTestLantern::StaticClass())));
		Item.WorldActorClass = AQMTestLantern::StaticClass();
	});
	UQMInventoryComponent* Player = World.SpawnPlayer(FVector(0.0, 0.0, 100.0));
	AQMTestLantern* Original = World.GetWorld().SpawnActor<AQMTestLantern>(FVector(100.0, 0.0, 0.0), FRotator::ZeroRotator);
	Original->Oil = 3;

	World.Expect(TEXT("Picking up"), Player->PickUpActor(Original), EQMResult::Success, 1);
	TestFalse(TEXT("The actor is gone"), IsValid(Original));
	AActor* Dropped = nullptr;
	World.Expect(TEXT("Dropping"), Player->DropItem(FQMTestWorld::FindId(*Player, Lantern), 0, Dropped), EQMResult::Success);
	const AQMTestLantern* Again = Cast<AQMTestLantern>(Dropped);
	if (TestNotNull(TEXT("It is the same kind of actor again"), Again))
	{
		TestEqual(TEXT("With the oil it had left"), Again->Oil, 3);
	}
	World.Expect(TEXT("Picking it up once more"), Player->PickUpActor(Dropped), EQMResult::Success, 1);
	TestEqual(TEXT("Exactly one"), Player->CountItem(Lantern), 1);
	return true;
}

QM_TEST(FQMAutoPickupTest, "World.AutoPickup")
{
	FQMTestWorld World(*this);
	World.SpawnFloor();
	UQMItemDefinition* Orb = World.MakeItem(TEXT("Orb"), 10, [](UQMItemDefinition& Item) { Item.bAutoPickup = true; });
	UQMItemDefinition* Rock = World.MakeItem(TEXT("Rock"), 10);
	UQMInventoryComponent* Player = World.SpawnPlayer(FVector(0.0, 0.0, 100.0));
	UQMTestListener* Events = UQMTestListener::Create(*Player);
	UQMStatics::SpawnItem(&World.GetWorld(), UQMStatics::MakeItem(Orb, 3), FVector(60.0, 0.0, 0.0));
	UQMStatics::SpawnItem(&World.GetWorld(), UQMStatics::MakeItem(Rock, 3), FVector(60.0, 30.0, 0.0));
	UQMStatics::SpawnItem(&World.GetWorld(), UQMStatics::MakeItem(Orb, 4), FVector(3000.0, 0.0, 0.0));
	World.Advance(3.f);
	TestEqual(TEXT("Collected by walking over it"), Player->CountItem(Orb), 3);
	TestEqual(TEXT("The player is told"), Events->ReceivedUnits, 3);
	TestEqual(TEXT("Other items stay"), Player->CountItem(Rock), 0);
	TestEqual(TEXT("Two items are left in the world"), FindWorldItems(World).Num(), 2);

	// Whoever drops something does not want it back while they are still standing there.
	AActor* Avatar = Player->GetAvatar();
	Player->DropItem(FQMTestWorld::FindId(*Player, Orb));
	World.Advance(4.f);
	TestEqual(TEXT("What was dropped stays on the ground"), Player->CountItem(Orb), 0);
	Avatar->SetActorLocation(FVector(1000.0, 0.0, 100.0));
	World.Advance(0.5f);
	Avatar->SetActorLocation(FVector(0.0, 0.0, 100.0));
	World.Advance(0.5f);
	TestEqual(TEXT("It is collected after coming back"), Player->CountItem(Orb), 3);
	World.Verify(*Player);
	return true;
}

QM_TEST(FQMAutoPickupActorTest, "World.AutoPickupOfActors")
{
	FQMTestWorld World(*this);
	World.SpawnFloor();
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UQMItemDefinition* Pearl = World.MakeItem(TEXT("Pearl"), 10, [Sphere](UQMItemDefinition& Item)
	{
		Item.SourceAssets.Add(Sphere);
		Item.bAutoPickup = true;
	});
	UQMItemDefinition* Rock = World.MakeItem(TEXT("Rock"), 10, [Cone](UQMItemDefinition& Item) { Item.SourceAssets.Add(Cone); });
	UQMItemDefinition* Orb = World.MakeItem(TEXT("Orb"), 10, [Cylinder](UQMItemDefinition& Item)
	{
		Item.SourceAssets.Add(Cylinder);
		Item.bAutoPickup = true;
		UQMFragment_Usable* Usable = NewObject<UQMFragment_Usable>(&Item);
		Usable->bUseOnPickup = true;
		Item.Fragments.Add(Usable);
	});
	const auto Place = [&World](UStaticMesh* Mesh, const FVector& Location)
	{
		AStaticMeshActor* Actor = World.GetWorld().SpawnActor<AStaticMeshActor>(Location, FRotator::ZeroRotator);
		Actor->SetMobility(EComponentMobility::Movable);
		Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
		Actor->SetActorScale3D(FVector(0.2));
		return Actor;
	};
	UQMInventoryComponent* Player = World.SpawnPlayer(FVector(0.0, 0.0, 100.0));
	UQMTestListener* Events = UQMTestListener::Create(*Player);
	const AActor* Near = Place(Sphere, FVector(80.0, 0.0, 10.0));
	const AActor* Far = Place(Sphere, FVector(600.0, 0.0, 10.0));
	const AActor* Marked = Place(Cone, FVector(0.0, 80.0, 10.0));
	const AActor* Health = Place(Cylinder, FVector(0.0, -80.0, 10.0));
	AActor* Slow = Place(Sphere, FVector(-80.0, 0.0, 10.0));
	UQMPickupComponent* Pickup = NewObject<UQMPickupComponent>(Slow);
	Pickup->HoldDuration = 1.f;
	Pickup->RegisterComponent();

	World.Advance(0.5f);
	TestTrue(TEXT("Things that have just appeared are left alone for a moment"), IsValid(Near));
	World.Advance(3.f);
	TestFalse(TEXT("A marked mesh is collected by walking near it"), IsValid(Near));
	TestEqual(TEXT("One pearl"), Player->CountItem(Pearl), 1);
	TestTrue(TEXT("Not from afar"), IsValid(Far));
	TestTrue(TEXT("Not without Auto Pickup"), IsValid(Marked) && Player->CountItem(Rock) == 0);
	TestTrue(TEXT("Not if the key has to be held"), IsValid(Slow));
	TestFalse(TEXT("The orb is gone"), IsValid(Health));
	TestEqual(TEXT("It was used, not stored"), Player->CountItem(Orb), 0);
	TestEqual(TEXT("The player is told about both"), Events->ReceivedUnits, 2);
	World.Verify(*Player);
	return true;
}

QM_TEST(FQMRespawnTest, "World.Respawning")
{
	FQMTestWorld World(*this);
	World.SpawnFloor();
	UQMItemDefinition* Herb = World.MakeItem(TEXT("Herb"), 10);
	UQMInventoryComponent* Player = World.SpawnPlayer(FVector(0.0, 0.0, 100.0));

	AQMWorldItem* Plant = World.GetWorld().SpawnActorDeferred<AQMWorldItem>(AQMWorldItem::StaticClass(), FTransform(FVector(100.0, 0.0, 0.0)));
	Plant->Item = Herb;
	Plant->Quantity = 2;
	Plant->RespawnTime = 5.f;
	Plant->FinishSpawning(FTransform(FVector(100.0, 0.0, 0.0)));
	World.Expect(TEXT("Harvesting"), Player->PickUpActor(Plant), EQMResult::Success, 2);
	TestTrue(TEXT("The plant is hidden, not gone"), IsValid(Plant) && Plant->IsHidden());
	TestFalse(TEXT("Nothing to harvest"), Player->PickUpActor(Plant).Succeeded());
	World.Advance(6.f);
	TestFalse(TEXT("It has grown back"), Plant->IsHidden());
	World.Expect(TEXT("Harvesting again"), Player->PickUpActor(Plant), EQMResult::Success, 2);

	// Any other actor can do the same with a pickup component.
	AActor* Rock = World.SpawnActor(FVector(100.0, 50.0, 0.0));
	UQMPickupComponent* Pickup = NewObject<UQMPickupComponent>(Rock);
	Pickup->Item = Herb;
	Pickup->Quantity = 5;
	Pickup->RespawnTime = 5.f;
	Pickup->RegisterComponent();
	World.Expect(TEXT("Pickup component"), Player->PickUpActor(Rock), EQMResult::Success, 5);
	TestFalse(TEXT("Not available"), Pickup->IsAvailable());
	World.Advance(6.f);
	TestTrue(TEXT("Available again"), Pickup->IsAvailable());

	// Items that nobody wants disappear after a while.
	UQMItemDefinition* Trash = World.MakeItem(TEXT("Trash"), 1, [](UQMItemDefinition& Item) { Item.DespawnTime = 3.f; });
	AActor* Litter = UQMStatics::SpawnItem(&World.GetWorld(), UQMStatics::MakeItem(Trash), FVector(2000.0, 0.0, 0.0));
	World.Advance(2.f);
	TestTrue(TEXT("Still there"), IsValid(Litter));
	World.Advance(2.f);
	TestFalse(TEXT("Gone"), IsValid(Litter));
	return true;
}

QM_TEST(FQMLidTest, "World.Lids")
{
	FQMTestWorld World(*this);
	UQMInventoryComponent* Player = World.SpawnPlayer();
	UQMInventoryComponent* Chest = World.SpawnStorage(10, FVector(150.0, 0.0, 0.0));
	UQMLidComponent* Lid = NewObject<UQMLidComponent>(Chest->GetOwner());
	Lid->SetupAttachment(Chest->GetOwner()->GetRootComponent());
	Lid->SetRelativeRotation(FRotator(0.0, 90.0, 0.0));
	Lid->RegisterComponent();
	const FQuat Closed = Lid->GetRelativeRotation().Quaternion();
	const auto GetAngle = [Lid, &Closed]() { return static_cast<float>(FMath::RadiansToDegrees(Closed.AngularDistance(Lid->GetRelativeRotation().Quaternion()))); };
	World.Advance(0.5f);
	TestTrue(TEXT("Closed at first"), !Lid->IsOpen() && GetAngle() < 0.1f);

	Player->RequestOpen(Chest);
	World.Advance(0.2f);
	TestTrue(TEXT("On its way"), Lid->IsOpen() && GetAngle() > 1.f && GetAngle() < 104.f);
	World.Advance(1.f);
	TestNearlyEqual(TEXT("Wide open"), GetAngle(), 105.f, 0.1f);

	// The chest closes on its own when the player walks away.
	Player->GetOwner()->SetActorLocation(FVector(3000.0, 0.0, 0.0));
	World.Advance(3.f);
	TestTrue(TEXT("Closed again"), !Lid->IsOpen() && GetAngle() < 0.1f);
	return true;
}

QM_TEST(FQMAccessTest, "World.Access")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Gold = World.MakeItem(TEXT("Gold"), 100);
	UQMItemDefinition* Key = World.MakeItem(TEXT("Key"), 1, [](UQMItemDefinition& Item)
	{
		UQMFragment_Key& Fragment = FQMTestWorld::AddFragment<UQMFragment_Key>(Item);
		Fragment.Opens.AddTag(QMTags::Lock_Chest);
		Fragment.bConsumed = true;
	});
	UQMInventoryComponent* Player = World.SpawnPlayer();
	UQMInventoryComponent* Chest = World.SpawnStorage(10, FVector(150.0, 0.0, 0.0));
	Chest->AddItem(Gold, 50);
	Player->AddItem(Gold, 5);
	UQMTestListener* Events = UQMTestListener::Create(*Player);
	UQMTestListener* ChestEvents = UQMTestListener::Create(*Chest);
	const FGuid ChestGold = FQMTestWorld::FindId(*Chest, Gold);
	int32 Screens = 0;
	Player->OnScreenRequested.AddLambda([&Screens, Chest](UQMInventoryComponent*, UObject* Subject) { Screens += Subject == Chest ? 1 : 0; });

	Player->RequestTransfer(Chest, ChestGold, Player);
	World.Expect(TEXT("Taking from a closed chest"), Events->LastResult, EQMResult::AccessDenied);
	TestEqual(TEXT("Nothing was taken"), Player->CountItem(Gold), 5);

	Player->RequestOpen(Chest);
	World.Expect(TEXT("Opening"), Events->LastResult, EQMResult::Success);
	TestTrue(TEXT("The screen opens"), Screens == 1 && Chest->IsOpen() && ChestEvents->OpenStateCount == 1);
	Player->RequestTransfer(Chest, ChestGold, Player, 20);
	World.Expect(TEXT("Taking from an open chest"), Events->LastResult, EQMResult::Success, 20);

	// A display case can be looked at, but nothing can be taken.
	Chest->bAllowWithdraw = false;
	Player->RequestTransfer(Chest, ChestGold, Player);
	World.Expect(TEXT("Taking from a display case"), Events->LastResult, EQMResult::AccessDenied);
	Player->RequestTransfer(Player, FQMTestWorld::FindId(*Player, Gold), Chest, 5);
	World.Expect(TEXT("Putting something in"), Events->LastResult, EQMResult::Success, 5);
	Chest->bAllowWithdraw = true;
	Chest->bAllowDeposit = false;
	Player->RequestTransfer(Player, FQMTestWorld::FindId(*Player, Gold), Chest, 5);
	World.Expect(TEXT("Putting something into a chest that only gives"), Events->LastResult, EQMResult::AccessDenied);
	Chest->bAllowDeposit = true;

	// Walking away closes the chest.
	Player->GetOwner()->SetActorLocation(FVector(-3000.0, 0.0, 0.0));
	World.Advance(1.f);
	TestFalse(TEXT("Closed by walking away"), Chest->IsOpen());
	Player->RequestOpen(Chest);
	World.Expect(TEXT("Opening from far away"), Events->LastResult, EQMResult::OutOfRange);
	Player->GetOwner()->SetActorLocation(FVector::ZeroVector);

	// Locks and keys.
	Chest->SetLocked(true);
	Player->RequestOpen(Chest);
	World.Expect(TEXT("Locked"), Events->LastResult, EQMResult::ContainerLocked);
	Player->AddItem(Key, 1);
	Player->RequestOpen(Chest);
	World.Expect(TEXT("With a key"), Events->LastResult, EQMResult::Success);
	TestTrue(TEXT("Unlocked, and the key is used up"), !Chest->bLocked && !Player->HasItem(Key));

	// Only one user at a time.
	Chest->MaxUsers = 1;
	UQMInventoryComponent* Friend = World.SpawnPlayer(FVector(100.0, 100.0, 0.0));
	UQMTestListener* FriendEvents = UQMTestListener::Create(*Friend);
	Friend->RequestOpen(Chest);
	World.Expect(TEXT("Occupied"), FriendEvents->LastResult, EQMResult::InUse);
	Player->RequestClose(Chest);
	Friend->RequestOpen(Chest);
	World.Expect(TEXT("Free again"), FriendEvents->LastResult, EQMResult::Success);

	// Nobody can reach into the pockets of another player.
	Player->RequestOpen(Friend);
	World.Expect(TEXT("Opening another player"), Events->LastResult, EQMResult::AccessDenied);
	Player->RequestTransfer(Player, FQMTestWorld::FindId(*Player, Gold), Friend);
	World.Expect(TEXT("Stuffing something into another player"), Events->LastResult, EQMResult::AccessDenied);
	Friend->AddItem(Gold, 1);
	Player->RequestTransfer(Friend, FQMTestWorld::FindId(*Friend, Gold), Player);
	World.Expect(TEXT("Stealing from another player"), Events->LastResult, EQMResult::AccessDenied);

	// Storing without opening anything.
	Friend->RequestClose(Chest);
	Player->RequestStoreNearby();
	World.Expect(TEXT("Storing nearby"), Events->LastResult, EQMResult::Success);
	TestEqual(TEXT("All the gold is in the chest"), Player->CountItem(Gold), 0);

	// The chest closes when it is destroyed.
	Player->RequestOpen(Chest);
	bool bClosed = false;
	Player->OnScreenClosed.AddLambda([&bClosed](UQMInventoryComponent*, UObject*) { bClosed = true; });
	Chest->GetOwner()->Destroy();
	TestTrue(TEXT("The screen closes with the chest"), bClosed);
	return true;
}

QM_TEST(FQMInteractionTest, "World.Interaction")
{
	FQMTestWorld World(*this);
	World.SpawnFloor();
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UQMItemDefinition* Crate = World.MakeItem(TEXT("Crate"), 1, [Cube](UQMItemDefinition& Item)
	{
		Item.SourceAssets.Add(Cube);
	});
	UQMInventoryComponent* Player = World.SpawnPlayer(FVector(0.0, 0.0, 100.0));
	const auto SpawnCrate = [&World, Cube](const FVector& Location)
	{
		AStaticMeshActor* Actor = World.GetWorld().SpawnActor<AStaticMeshActor>(Location, FRotator::ZeroRotator);
		Actor->SetMobility(EComponentMobility::Movable);
		Actor->GetStaticMeshComponent()->SetStaticMesh(Cube);
		return Actor;
	};

	FQMInteractionInfo Info;
	AActor* Plain = SpawnCrate(FVector(200.0, 0.0, 50.0));
	TestTrue(TEXT("A marked actor can be picked up"), QMInteraction::Describe(Plain, Player, Info));
	TestTrue(TEXT("The prompt shows the item"), Info.Item == Crate && !Info.Action.IsEmpty() && Info.AlternateAction.IsEmpty());

	// A marked actor with an inventory opens, and can be picked up with the alternate key.
	AActor* Chest = SpawnCrate(FVector(200.0, 200.0, 50.0));
	UQMInventoryComponent* Storage = World.AddInventory(*Chest);
	Info = FQMInteractionInfo();
	TestTrue(TEXT("Container"), QMInteraction::Describe(Chest, Player, Info));
	TestFalse(TEXT("There is a second action"), Info.AlternateAction.IsEmpty());
	World.Expect(TEXT("Opening"), QMInteraction::Execute(Chest, Player, false), EQMResult::Success);
	TestTrue(TEXT("Open"), Storage->IsUsedBy(Player));
	World.Expect(TEXT("Picking the chest up"), QMInteraction::Execute(Chest, Player, true), EQMResult::Success);
	TestTrue(TEXT("The chest is in the backpack"), Player->HasItem(Crate));

	AActor* Nothing = World.SpawnActor(FVector(100.0, 0.0, 0.0));
	TestFalse(TEXT("An ordinary actor"), QMInteraction::Describe(Nothing, Player, Info));
	TestFalse(TEXT("Nothing happens"), QMInteraction::Execute(Nothing, Player, false).Succeeded());

	// A character can be searched once nobody controls it any more.
	UQMInventoryComponent* Bandit = World.SpawnPlayer(FVector(200.0, -200.0, 100.0));
	Bandit->AddItem(Crate, 1);
	TestFalse(TEXT("Alive"), QMInteraction::Describe(Bandit->GetOwner(), Player, Info) && QMInteraction::Execute(Bandit->GetOwner(), Player, false).Succeeded() && Bandit->IsUsedBy(Player));
	CastChecked<APawn>(Bandit->GetOwner())->GetController()->UnPossess();
	World.Expect(TEXT("Defeated"), QMInteraction::Execute(Bandit->GetOwner(), Player, false), EQMResult::Success);
	World.Expect(TEXT("Taking everything"), Bandit->TransferAll(Player), EQMResult::Success, 1);
	return true;
}
