// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "Items/QMItemRegistry.h"
#include "Misc/DataValidation.h"
#include "QMStatics.h"
#include "QMTestWorld.h"

QM_TEST(FQMAddingTest, "Inventory.Adding")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Arrow = World.MakeItem(TEXT("Arrow"), 20);
	UQMItemDefinition* Sword = World.MakeItem(TEXT("Sword"));
	UQMInventoryComponent* Chest = World.SpawnStorage(3);
	UQMTestListener* Events = UQMTestListener::Create(*Chest);

	TestEqual(TEXT("Space for arrows"), Chest->GetSpaceFor(Arrow), 60);
	World.Expect(TEXT("Adding 50 arrows"), Chest->AddItem(Arrow, 50), EQMResult::Success, 50);
	TestEqual(TEXT("Stacks"), Chest->GetEntries().Num(), 3);
	TestEqual(TEXT("One event for one operation"), Events->ChangedCount, 1);
	TestEqual(TEXT("Units reported"), Events->AddedUnits, 50);

	World.Expect(TEXT("Adding more than fits"), Chest->AddItem(Arrow, 25), EQMResult::Partial, 10);
	TestEqual(TEXT("Remainder"), Chest->AddItem(Arrow, 5).GetRemainder(), 5);
	World.Expect(TEXT("Adding to a full chest"), Chest->AddItem(Arrow, 1), EQMResult::NoSpace, 0);
	World.Expect(TEXT("Adding another item to a full chest"), Chest->AddItem(Sword, 1), EQMResult::NoSpace, 0);
	TestEqual(TEXT("Total"), Chest->CountItem(Arrow), 60);

	// Partial stacks are filled before new ones are started.
	const FGuid Middle = Chest->FindEntryAt(FQMTestWorld::Main(1))->Item.Id;
	World.Expect(TEXT("Removing a part"), Chest->RemoveItem(Middle, 5), EQMResult::Success, 5);
	const FQMOperationResult Added = Chest->AddItem(Arrow, 3);
	World.Expect(TEXT("Adding to a partial stack"), Added, EQMResult::Success, 3);
	TestEqual(TEXT("The partial stack was filled"), Chest->FindEntry(Middle)->Item.Quantity, 18);
	TestTrue(TEXT("The result names the stack"), Added.ItemId == Middle);

	TestFalse(TEXT("Nothing"), Chest->AddItem(nullptr, 1).Succeeded());
	TestFalse(TEXT("Zero units"), Chest->AddItem(Arrow, 0).Succeeded());
	TestFalse(TEXT("Negative units"), Chest->AddItem(Arrow, -5).Succeeded());
	TestEqual(TEXT("Invalid calls change nothing"), Chest->CountItem(Arrow), 58);
	World.Verify(*Chest);
	return true;
}

QM_TEST(FQMRemovingTest, "Inventory.Removing")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Arrow = World.MakeItem(TEXT("Arrow"), 20);
	UQMInventoryComponent* Chest = World.SpawnStorage(10);
	Chest->AddItem(Arrow, 50);

	World.Expect(TEXT("Consuming across stacks"), Chest->ConsumeItem(Arrow, 35), EQMResult::Success, 35);
	TestEqual(TEXT("Left"), Chest->CountItem(Arrow), 15);
	World.Expect(TEXT("Consuming too much"), Chest->ConsumeItem(Arrow, 16), EQMResult::NotEnoughItems, 0);
	TestEqual(TEXT("Consuming is all or nothing"), Chest->CountItem(Arrow), 15);
	World.Expect(TEXT("Consuming by tag"), Chest->ConsumeMatching(FQMItemQuery::ForAnyTag(QMTags::Category_Misc), 5), EQMResult::Success, 5);

	const FGuid Id = FQMTestWorld::FindId(*Chest, Arrow);
	World.Expect(TEXT("Removing the whole stack"), Chest->RemoveItem(Id), EQMResult::Success);
	TestTrue(TEXT("Empty"), Chest->IsEmpty());
	World.Expect(TEXT("Removing something that is gone"), Chest->RemoveItem(Id), EQMResult::ItemNotFound);
	World.Verify(*Chest);
	return true;
}

QM_TEST(FQMMarkingTest, "Items.Marking")
{
	FQMTestWorld World(*this);
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UQMItemDefinition* Box = World.MakeItem(TEXT("Box"), 5, [Cube](UQMItemDefinition& Item) { Item.SourceAssets.Add(Cube); });
	UQMInventoryComponent* Player = World.SpawnPlayer();

	TestTrue(TEXT("The marked mesh is an item"), UQMStatics::IsInventoryItem(Cube));
	TestFalse(TEXT("Another mesh is not"), UQMStatics::IsInventoryItem(Sphere));
	TestTrue(TEXT("The mark leads to the item"), UQMStatics::GetItemOfAsset(Cube) == Box);
	TestTrue(TEXT("Finding it by id"), UQMStatics::FindItem(Box->ItemId) == Box);

	// Two items must not share an id or an asset.
	UQMItemDefinition* Twin = NewObject<UQMItemDefinition>();
	Twin->ItemId = Box->ItemId;
	Twin->SourceAssets.Add(Cube);
	FDataValidationContext TwinContext;
	TestTrue(TEXT("Validation rejects a twin"), Twin->IsDataValid(TwinContext) == EDataValidationResult::Invalid && TwinContext.GetNumErrors() == 2);
	FDataValidationContext BoxContext;
	TestTrue(TEXT("Validation accepts the original"), Box->IsDataValid(BoxContext) != EDataValidationResult::Invalid);
	World.Expect(TEXT("Adding a marked asset"), Player->AddItemByAsset(Cube, 2), EQMResult::Success, 2);
	World.Expect(TEXT("Adding an unmarked asset"), Player->AddItemByAsset(Sphere, 1), EQMResult::IncompatibleAsset, 0);

	// Actors are judged by their meshes and classes.
	const auto SpawnMesh = [&World](UStaticMesh* Mesh)
	{
		AStaticMeshActor* Actor = World.GetWorld().SpawnActor<AStaticMeshActor>(FVector(100.0, 0.0, 0.0), FRotator::ZeroRotator);
		Actor->SetMobility(EComponentMobility::Movable);
		Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
		return Actor;
	};
	AActor* CubeActor = SpawnMesh(Cube);
	AActor* SphereActor = SpawnMesh(Sphere);
	World.Expect(TEXT("Picking up a marked actor"), Player->PickUpActor(CubeActor), EQMResult::Success, 1);
	TestFalse(TEXT("The marked actor is gone"), IsValid(CubeActor));
	TestEqual(TEXT("Boxes"), Player->CountItem(Box), 3);
	World.Expect(TEXT("Picking up an unmarked actor"), Player->PickUpActor(SphereActor), EQMResult::IncompatibleAsset, 0);
	TestTrue(TEXT("The unmarked actor stays"), IsValid(SphereActor));

	// A mark on a class covers the classes derived from it, unless this is switched off.
	UQMItemDefinition* Sign = World.MakeItem(TEXT("Sign"), 1, [](UQMItemDefinition& Item) { Item.SourceAssets.Add(TSoftObjectPtr<UObject>(FSoftObjectPath(ATargetPoint::StaticClass()))); });
	ATargetPoint* Point = World.GetWorld().SpawnActor<ATargetPoint>();
	TestTrue(TEXT("Marked class"), UQMStatics::GetItemOfActor(Point) == Sign);

	// Without a registered definition nothing gets in, even if somebody creates one by hand.
	UQMItemDefinition* Stranger = NewObject<UQMItemDefinition>();
	World.Expect(TEXT("Adding an unregistered item"), Player->AddItem(Stranger, 1), EQMResult::IncompatibleAsset, 0);
	FQMItemInstance Forged;
	Forged.Id = FGuid::NewGuid();
	Forged.Definition = Stranger;
	Forged.Quantity = 1;
	World.Expect(TEXT("Adding a forged copy"), Player->AddItemInstance(Forged), EQMResult::IncompatibleAsset, 0);

	// Switching the mark off has the same effect as removing it.
	Box->bInventoryCompatible = false;
	UQMItemRegistry::Get()->RefreshItem(Box);
	TestFalse(TEXT("Switched off"), UQMStatics::IsInventoryItem(Cube));
	World.Expect(TEXT("Adding a switched off item"), Player->AddItem(Box, 1), EQMResult::IncompatibleAsset, 0);
	AActor* SecondCube = SpawnMesh(Cube);
	World.Expect(TEXT("Picking up a switched off item"), Player->PickUpActor(SecondCube), EQMResult::IncompatibleAsset, 0);
	return true;
}

QM_TEST(FQMMovingTest, "Inventory.Moving")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Arrow = World.MakeItem(TEXT("Arrow"), 20);
	UQMItemDefinition* Sword = World.MakeItem(TEXT("Sword"));
	UQMInventoryComponent* Chest = World.SpawnStorage(4);
	UQMInventoryComponent* Crate = World.SpawnStorage(2);
	Chest->AddItem(Arrow, 15);
	Chest->AddItem(Sword, 1);
	const FGuid Arrows = FQMTestWorld::FindId(*Chest, Arrow);
	const FGuid SwordId = FQMTestWorld::FindId(*Chest, Sword);

	World.Expect(TEXT("To a free slot"), Chest->MoveItem(Arrows, Chest, FQMTestWorld::Main(3)), EQMResult::Success, 15);
	TestTrue(TEXT("The stack keeps its id"), Chest->FindEntryAt(FQMTestWorld::Main(3)) && Chest->FindEntryAt(FQMTestWorld::Main(3))->Item.Id == Arrows);
	World.Expect(TEXT("To where it already is"), Chest->MoveItem(Arrows, Chest, FQMTestWorld::Main(3)), EQMResult::NothingToDo);

	World.Expect(TEXT("A part of a stack"), Chest->MoveItem(Arrows, Chest, FQMTestWorld::Main(0), 5), EQMResult::Success, 5);
	TestEqual(TEXT("Units left behind"), Chest->FindEntry(Arrows)->Item.Quantity, 10);
	TestEqual(TEXT("Total stays the same"), Chest->CountItem(Arrow), 15);

	World.Expect(TEXT("A part onto a different item"), Chest->MoveItem(Arrows, Chest, FQMTestWorld::Main(1), 5), EQMResult::SlotOccupied, 0);
	World.Expect(TEXT("Swapping"), Chest->MoveItem(Arrows, Chest, FQMTestWorld::Main(1)), EQMResult::Success);
	TestEqual(TEXT("The sword took the place of the arrows"), Chest->FindEntry(SwordId)->Slot.Index, 3);

	World.Expect(TEXT("Merging"), Chest->MoveItem(Arrows, Chest, FQMTestWorld::Main(0)), EQMResult::Success, 10);
	TestNull(TEXT("The merged stack is gone"), Chest->FindEntry(Arrows));
	TestEqual(TEXT("Merged"), Chest->FindEntryAt(FQMTestWorld::Main(0))->Item.Quantity, 15);

	// Merging stops at the maximum stack size, and onto a full stack it becomes a swap.
	Chest->AddItem(Arrow, 12);
	TestEqual(TEXT("The first stack was filled up"), Chest->FindEntryAt(FQMTestWorld::Main(0))->Item.Quantity, 20);
	World.Expect(TEXT("Partial stack onto a full one"), Chest->MoveItem(Chest->FindEntryAt(FQMTestWorld::Main(1))->Item.Id, Chest, FQMTestWorld::Main(0)), EQMResult::Success);
	TestEqual(TEXT("They changed places"), Chest->FindEntryAt(FQMTestWorld::Main(0))->Item.Quantity, 7);
	World.Expect(TEXT("Full stack onto a partial one"), Chest->MoveItem(Chest->FindEntryAt(FQMTestWorld::Main(1))->Item.Id, Chest, FQMTestWorld::Main(0)), EQMResult::Partial, 13);
	TestEqual(TEXT("Total after merging"), Chest->CountItem(Arrow), 27);

	// Between inventories.
	const FGuid First = Chest->FindEntryAt(FQMTestWorld::Main(0))->Item.Id;
	World.Expect(TEXT("To another inventory"), Chest->MoveItem(First, Crate, FQMTestWorld::Main(1)), EQMResult::Success, 20);
	TestTrue(TEXT("The id travels along"), Crate->FindEntry(First) != nullptr);
	World.Expect(TEXT("Wherever it fits"), Chest->TransferItem(SwordId, Crate), EQMResult::Success, 1);
	World.Expect(TEXT("Nowhere left"), Chest->TransferItem(FQMTestWorld::FindId(*Chest, Arrow), Crate), EQMResult::NoSpace, 0);
	TestEqual(TEXT("Arrows left behind"), Chest->CountItem(Arrow), 7);

	// Two full inventories can still swap.
	Chest->AddItem(Arrow, 1000);
	const FGuid ChestStack = Chest->FindEntryAt(FQMTestWorld::Main(2))->Item.Id;
	World.Expect(TEXT("Swapping between full inventories"), Chest->SwapItems(ChestStack, Crate, SwordId), EQMResult::Success);
	TestTrue(TEXT("The sword is back"), Chest->FindEntry(SwordId) && Chest->FindEntry(SwordId)->Slot.Index == 2);
	TestTrue(TEXT("The arrows went the other way"), Crate->FindEntry(ChestStack) != nullptr);

	World.Expect(TEXT("Slot that does not exist"), Chest->MoveItem(SwordId, Chest, FQMTestWorld::Main(99)), EQMResult::InvalidSlot);
	World.Expect(TEXT("Container that does not exist"), Chest->MoveItem(SwordId, Chest, FQMTestWorld::Slot(QMTags::Container_Wallet, 0)), EQMResult::ContainerNotFound);
	World.Expect(TEXT("Item that does not exist"), Chest->MoveItem(FGuid::NewGuid(), Chest, FQMTestWorld::Main(0)), EQMResult::ItemNotFound);
	World.Verify(*Chest);
	World.Verify(*Crate);
	return true;
}

QM_TEST(FQMBulkTest, "Inventory.BulkTransfer")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Arrow = World.MakeItem(TEXT("Arrow"), 20);
	UQMItemDefinition* Herb = World.MakeItem(TEXT("Herb"), 20);
	UQMItemDefinition* Sword = World.MakeItem(TEXT("Sword"));
	UQMInventoryComponent* Bag = World.SpawnPlayer();
	UQMInventoryComponent* Chest = World.SpawnStorage(10);
	Bag->AddItem(Arrow, 30);
	Bag->AddItem(Herb, 5);
	Bag->AddItem(Sword, 1);
	Chest->AddItem(Arrow, 5);

	World.Expect(TEXT("Storing what the chest already has"), Bag->StoreMatchingItems(Chest), EQMResult::Success, 30);
	TestEqual(TEXT("Arrows in the chest"), Chest->CountItem(Arrow), 35);
	TestEqual(TEXT("Herbs stay"), Bag->CountItem(Herb), 5);

	const FGuid SwordId = FQMTestWorld::FindId(*Bag, Sword);
	Bag->SetItemFlag(SwordId, EQMItemFlags::Favorite, true);
	World.Expect(TEXT("Storing everything"), Bag->TransferAll(Chest), EQMResult::Success, 5);
	TestEqual(TEXT("Favorites stay"), Bag->GetEntries().Num(), 1);
	World.Expect(TEXT("Nothing left to store"), Bag->TransferAll(Chest), EQMResult::NothingToDo);

	// Favorites only protect a player's own inventory. Taking everything out of a chest really takes everything.
	Bag->TransferItem(SwordId, Chest);
	World.Expect(TEXT("Taking everything"), Chest->TransferAll(Bag), EQMResult::Success);
	TestTrue(TEXT("The chest is empty"), Chest->IsEmpty());
	Bag->TransferItem(FQMTestWorld::FindId(*Bag, Arrow), Chest);
	Bag->TransferItem(FQMTestWorld::FindId(*Bag, Herb), Chest);

	// An exchange happens completely or not at all.
	const FGuid Arrows = FQMTestWorld::FindId(*Chest, Arrow);
	const FGuid Herbs = FQMTestWorld::FindId(*Chest, Herb);
	Bag->SetItemFlag(SwordId, EQMItemFlags::Favorite, false);
	World.Expect(TEXT("Exchange"), UQMInventoryComponent::ExchangeItems(Bag, { FQMItemSelection(SwordId, 1) }, Chest, { FQMItemSelection(Arrows, 7), FQMItemSelection(Herbs, 0) }), EQMResult::Success);
	TestTrue(TEXT("Everything arrived"), Chest->HasItem(Sword) && Chest->CountItem(Arrow) == 13 && Bag->CountItem(Arrow) == 22 && Bag->CountItem(Herb) == 5);
	TestFalse(TEXT("Exchange with something that is not there"), UQMInventoryComponent::ExchangeItems(Bag, { FQMItemSelection(SwordId, 1) }, Chest, {}).Succeeded());
	World.Verify(*Bag);
	World.Verify(*Chest);
	return true;
}

QM_TEST(FQMSortingTest, "Inventory.Sorting")
{
	FQMTestWorld World(*this);
	const auto Make = [&World](const TCHAR* Name, int32 Stack, const FGameplayTag& Rarity, int32 Value, float Weight)
	{
		return World.MakeItem(Name, Stack, [&Rarity, Value, Weight](UQMItemDefinition& Item)
		{
			Item.Rarity = Rarity;
			Item.BaseValue = Value;
			Item.Weight = Weight;
		});
	};
	UQMItemDefinition* Apple = Make(TEXT("Apple"), 10, QMTags::Rarity_Common, 1, 0.1f);
	UQMItemDefinition* Bow = Make(TEXT("Bow"), 1, QMTags::Rarity_Rare, 100, 2.f);
	UQMItemDefinition* Crown = Make(TEXT("Crown"), 1, QMTags::Rarity_Legendary, 5000, 1.f);
	UQMInventoryComponent* Chest = World.SpawnStorage(12);
	Chest->AddItem(Crown, 1);
	Chest->AddItem(Apple, 10);
	Chest->AddItem(Bow, 1);
	Chest->SplitStack(FQMTestWorld::FindId(*Chest, Apple), 4);
	Chest->MoveItem(FQMTestWorld::FindId(*Chest, Bow), Chest, FQMTestWorld::Main(9));
	TestEqual(TEXT("Stacks before sorting"), Chest->GetEntries().Num(), 4);

	const FQMContainerId Main(QMTags::Container_Main);
	const auto GetOrder = [Chest, &Main]()
	{
		FString Order;
		int32 Expected = 0;
		for (const FQMInventoryEntry& Entry : Chest->GetItemsInContainer(Main))
		{
			Order += Entry.Item.Definition->DisplayName.ToString().Left(1);
			Order += Entry.Slot.Index == Expected++ ? TEXT("") : TEXT("!");
		}
		return Order;
	};
	World.Expect(TEXT("Sorting"), Chest->SortContainer(Main, EQMSortMode::Name), EQMResult::Success);
	TestEqual(TEXT("By name, with combined stacks and without gaps"), GetOrder(), FString(TEXT("ABC")));
	Chest->SortContainer(Main, EQMSortMode::Name, true);
	TestEqual(TEXT("By name, reversed"), GetOrder(), FString(TEXT("CBA")));
	Chest->SortContainer(Main, EQMSortMode::Rarity);
	TestEqual(TEXT("By rarity"), GetOrder(), FString(TEXT("CBA")));
	Chest->SortContainer(Main, EQMSortMode::Weight);
	TestEqual(TEXT("By weight"), GetOrder().Left(1), FString(TEXT("B")));
	Chest->SortContainer(Main, EQMSortMode::Newest);
	TestEqual(TEXT("By age"), GetOrder().Left(1), FString(TEXT("B")));

	// Protected items keep their place.
	const FGuid CrownId = FQMTestWorld::FindId(*Chest, Crown);
	Chest->MoveItem(CrownId, Chest, FQMTestWorld::Main(6));
	Chest->SetItemFlag(CrownId, EQMItemFlags::Locked, true);
	Chest->SortContainer(Main, EQMSortMode::Value);
	TestEqual(TEXT("The protected item did not move"), Chest->FindEntry(CrownId)->Slot.Index, 6);
	World.Verify(*Chest);
	return true;
}

QM_TEST(FQMSplittingTest, "Inventory.Splitting")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Arrow = World.MakeItem(TEXT("Arrow"), 20);
	UQMInventoryComponent* Chest = World.SpawnStorage(2);
	Chest->AddItem(Arrow, 20);
	const FGuid Id = FQMTestWorld::FindId(*Chest, Arrow);

	TestFalse(TEXT("Splitting off everything"), Chest->SplitStack(Id, 20).Succeeded());
	TestFalse(TEXT("Splitting off nothing"), Chest->SplitStack(Id, 0).Succeeded());
	const FQMOperationResult Split = Chest->SplitStack(Id, 8);
	World.Expect(TEXT("Splitting"), Split, EQMResult::Success, 8);
	TestEqual(TEXT("Old stack"), Chest->FindEntry(Id)->Item.Quantity, 12);
	TestTrue(TEXT("The result names the new stack"), Chest->FindEntry(Split.ItemId) && Chest->FindEntry(Split.ItemId)->Item.Quantity == 8);
	World.Expect(TEXT("Splitting without a free slot"), Chest->SplitStack(Id, 2), EQMResult::NoSpace, 0);
	World.Expect(TEXT("Combining"), Chest->ConsolidateStacks(FQMContainerId(QMTags::Container_Main)), EQMResult::Success);
	TestEqual(TEXT("One stack again"), Chest->GetEntries().Num(), 1);
	World.Verify(*Chest);
	return true;
}

QM_TEST(FQMLimitsTest, "Inventory.Limits")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Rock = World.MakeItem(TEXT("Rock"), 10, [](UQMItemDefinition& Item) { Item.Weight = 2.f; Item.Volume = 1.f; });
	UQMItemDefinition* Relic = World.MakeItem(TEXT("Relic"), 5, [](UQMItemDefinition& Item) { Item.MaxCarried = 2; Item.Category = QMTags::Category_Quest; });

	FQMInventoryLayout Layout = FQMInventoryLayout::MakeStorageDefault(10);
	Layout.Containers[0].MaxWeight = 25.f;
	UQMInventoryComponent* Shelf = World.SpawnInventory(Layout);
	World.Expect(TEXT("Up to the weight limit"), Shelf->AddItem(Rock, 20), EQMResult::Partial, 12);
	World.Expect(TEXT("Beyond the weight limit"), Shelf->AddItem(Rock, 1), EQMResult::TooHeavy, 0);
	TestEqual(TEXT("Weight"), Shelf->GetContainerWeight(FQMContainerId(QMTags::Container_Main)), 24.f);

	Layout.Containers[0].MaxWeight = 0.f;
	Layout.Containers[0].MaxVolume = 5.f;
	UQMInventoryComponent* Box = World.SpawnInventory(Layout);
	World.Expect(TEXT("Up to the volume limit"), Box->AddItem(Rock, 20), EQMResult::Partial, 5);
	World.Expect(TEXT("Beyond the volume limit"), Box->AddItem(Rock, 1), EQMResult::TooBulky, 0);

	Layout.Containers[0].MaxVolume = 0.f;
	Layout.MaxCarryWeight = 10.f;
	UQMInventoryComponent* Weakling = World.SpawnInventory(Layout);
	World.Expect(TEXT("Up to the carry limit"), Weakling->AddItem(Rock, 20), EQMResult::Partial, 5);
	World.Expect(TEXT("Beyond the carry limit"), Weakling->AddItem(Rock, 1), EQMResult::TooHeavy, 0);
	World.Expect(TEXT("Limited number per inventory"), Weakling->AddItem(Relic, 5), EQMResult::Partial, 2);
	World.Expect(TEXT("Limit reached"), Weakling->AddItem(Relic, 1), EQMResult::CarryLimit, 0);

	Layout.MaxCarryWeight = 0.f;
	Layout.Containers[0].Rejects.AddTag(QMTags::Category_Quest);
	Layout.Containers[0].StackSizeOverride = 100;
	UQMInventoryComponent* Silo = World.SpawnInventory(Layout);
	World.Expect(TEXT("Rejected category"), Silo->AddItem(Relic, 1), EQMResult::NotAccepted, 0);
	World.Expect(TEXT("Larger stacks"), Silo->AddItem(Rock, 90), EQMResult::Success, 90);
	TestEqual(TEXT("One large stack"), Silo->GetEntries().Num(), 1);

	// Moving out of a container with large stacks splits them up again.
	World.Expect(TEXT("Out of the silo"), Silo->TransferItem(FQMTestWorld::FindId(*Silo, Rock), World.SpawnStorage(20)), EQMResult::Success, 90);

	Layout.Containers[0].Accepts = FGameplayTagQuery::MakeQuery_MatchAnyTags(FGameplayTagContainer(QMTags::Category_Weapon));
	UQMInventoryComponent* Rack = World.SpawnInventory(Layout);
	World.Expect(TEXT("Only certain categories"), Rack->AddItem(Rock, 1), EQMResult::NotAccepted, 0);
	for (const UQMInventoryComponent* Inventory : { Shelf, Box, Weakling, Silo, Rack })
	{
		World.Verify(*Inventory);
	}
	return true;
}

QM_TEST(FQMTransactionTest, "Inventory.Transactions")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Arrow = World.MakeItem(TEXT("Arrow"), 20);
	UQMItemDefinition* Sword = World.MakeItem(TEXT("Sword"));
	UQMInventoryComponent* First = World.SpawnStorage(10);
	UQMInventoryComponent* Second = World.SpawnStorage(10);
	First->AddItem(Arrow, 30);
	First->AddItem(Sword, 1);
	Second->AddItem(Arrow, 5);
	const FGuid SwordId = FQMTestWorld::FindId(*First, Sword);
	UQMTestListener* Events = UQMTestListener::Create(*First);

	// Restored stacks also need their old replication ids, otherwise clients would see them disappear.
	const auto Describe = [](const UQMInventoryComponent& Inventory)
	{
		FString Text = FQMTestWorld::Describe(Inventory);
		TArray<int32> Ids;
		for (const FQMInventoryEntry& Entry : Inventory.GetEntries())
		{
			Ids.Add(Entry.ReplicationID);
		}
		Ids.Sort();
		return Text + FString::JoinBy(Ids, TEXT(","), [](int32 Id) { return FString::FromInt(Id); });
	};
	const FString Before = Describe(*First) + Describe(*Second);
	{
		FQMInventoryTransaction Transaction({ First, Second });
		First->TransferItem(SwordId, Second);
		First->ConsumeItem(Arrow, 25);
		Second->AddItem(Arrow, 50);
		Second->SortContainer(FQMContainerId(QMTags::Container_Main), EQMSortMode::Quantity);
		TestTrue(TEXT("The changes are visible inside"), Second->HasItem(Sword) && First->CountItem(Arrow) == 5);
	}
	TestEqual(TEXT("Everything is as before"), Describe(*First) + Describe(*Second), Before);
	TestEqual(TEXT("Nobody was told"), Events->ChangedCount, 0);

	{
		FQMInventoryTransaction Outer({ First, Second });
		First->TransferItem(SwordId, Second);
		{
			FQMInventoryTransaction Inner({ First });
			First->ClearInventory();
		}
		TestEqual(TEXT("Only the inner changes are gone"), First->CountItem(Arrow), 30);
		{
			FQMInventoryTransaction Inner({ First });
			First->ConsumeItem(Arrow, 10);
			Inner.Commit();
		}
		Outer.Commit();
	}
	TestTrue(TEXT("Committed"), Second->HasItem(Sword) && First->CountItem(Arrow) == 20);
	TestEqual(TEXT("One event for the whole transaction"), Events->ChangedCount, 1);
	TestEqual(TEXT("Units reported"), Events->RemovedUnits, 11);
	World.Verify(*First);
	World.Verify(*Second);
	return true;
}
