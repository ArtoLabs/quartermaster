// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Items/QMItemEffect.h"
#include "QMTestWorld.h"

QM_TEST(FQMGridTest, "Containers.Grid")
{
	FQMTestWorld World(*this);
	const auto MakeShape = [&World](const TCHAR* Name, FIntPoint Size, const TArray<FString>& Shape = {}, bool bRotate = true)
	{
		return World.MakeItem(Name, 1, [Size, &Shape, bRotate](UQMItemDefinition& Item)
		{
			Item.GridSize = Size;
			Item.GridShape = Shape;
			Item.bCanRotate = bRotate;
		});
	};
	UQMItemDefinition* Spear = MakeShape(TEXT("Spear"), FIntPoint(1, 4));
	UQMItemDefinition* Shield = MakeShape(TEXT("Shield"), FIntPoint(2, 2));
	UQMItemDefinition* Corner = MakeShape(TEXT("Corner"), FIntPoint(2, 2), { TEXT("##"), TEXT("#.") });
	UQMItemDefinition* Ring = MakeShape(TEXT("Ring"), FIntPoint(1, 1));

	FQMInventoryLayout Layout;
	Layout.Containers.Add(FQMContainerConfig::MakeGrid(QMTags::Container_Main, FText::GetEmpty(), 4, 4));
	UQMInventoryComponent* Case = World.SpawnInventory(Layout);

	TestEqual(TEXT("Cells"), Case->GetSlotCount(FQMContainerId(QMTags::Container_Main)), 16);
	Case->AddItem(Spear, 1);
	const FGuid SpearId = FQMTestWorld::FindId(*Case, Spear);
	TestTrue(TEXT("Any covered cell finds the item"), Case->FindEntryAt(FQMTestWorld::Main(8)) == Case->FindEntry(SpearId));
	World.Expect(TEXT("Rotated along the bottom"), Case->MoveItem(SpearId, Case, FQMTestWorld::Main(12), 0, 1), EQMResult::Success);
	TestTrue(TEXT("Covers the last row"), Case->FindEntryAt(FQMTestWorld::Main(15)) == Case->FindEntry(SpearId));
	World.Expect(TEXT("Sticking out"), Case->MoveItem(SpearId, Case, FQMTestWorld::Main(13)), EQMResult::InvalidSlot);

	// Three rows of four cells are left. An L shape and a ring make up a square.
	World.Expect(TEXT("Shields"), Case->AddItem(Shield, 1), EQMResult::Success, 1);
	World.Expect(TEXT("Corner"), Case->AddItem(Corner, 1), EQMResult::Success, 1);
	TestEqual(TEXT("Free cells"), Case->GetFreeSlotCount(FQMContainerId(QMTags::Container_Main)), 5);
	const FQMInventoryEntry* CornerEntry = Case->FindEntry(FQMTestWorld::FindId(*Case, Corner));
	World.Expect(TEXT("The gap of the L shape is free"), Case->AddItem(Ring, 5), EQMResult::Success, 5);
	World.Expect(TEXT("Now it is full"), Case->AddItem(Ring, 1), EQMResult::NoSpace, 0);
	TestTrue(TEXT("The corner has not moved"), CornerEntry != nullptr);
	World.Verify(*Case, TEXT("Full case:"));

	// Dropping the shield where only small items lie swaps all of them.
	Case->ClearInventory();
	Case->AddItem(Shield, 1);
	const FGuid ShieldId = FQMTestWorld::FindId(*Case, Shield);
	Case->AddItem(Ring, 1);
	Case->AddItem(Ring, 1);
	TArray<FGuid> Rings;
	for (const FQMInventoryEntry& Entry : Case->GetEntries())
	{
		if (Entry.Item.Definition == Ring)
		{
			Rings.Add(Entry.Item.Id);
		}
	}
	Case->MoveItem(Rings[0], Case, FQMTestWorld::Main(10));
	Case->MoveItem(Rings[1], Case, FQMTestWorld::Main(15));
	World.Expect(TEXT("Swapping with several items"), Case->MoveItem(ShieldId, Case, FQMTestWorld::Main(10)), EQMResult::Success);
	TestEqual(TEXT("The shield is there"), Case->FindEntry(ShieldId)->Slot.Index, 10);
	TestEqual(TEXT("Nothing got lost"), Case->GetEntries().Num(), 3);
	World.Verify(*Case, TEXT("After swapping:"));

	// Sorting packs everything, and rotates items if this is the only way.
	Case->ClearInventory();
	Case->AddItem(Ring, 3);
	Case->AddItem(Corner, 1);
	Case->AddItem(Spear, 1);
	Case->AddItem(Shield, 1);
	World.Expect(TEXT("Sorting"), Case->SortContainer(FQMContainerId(QMTags::Container_Main), EQMSortMode::Name), EQMResult::Success);
	TestEqual(TEXT("Everything is still there"), Case->GetEntries().Num(), 6);
	World.Verify(*Case, TEXT("After sorting:"));
	return true;
}

QM_TEST(FQMBagTest, "Containers.Bags")
{
	FQMTestWorld World(*this);
	const auto MakeBag = [&World](const TCHAR* Name, int32 Slots, bool bNested, float WeightMultiplier)
	{
		return World.MakeItem(Name, 1, [Slots, bNested, WeightMultiplier](UQMItemDefinition& Item)
		{
			UQMFragment_Bag& Bag = FQMTestWorld::AddFragment<UQMFragment_Bag>(Item);
			Bag.Container.SlotCount = Slots;
			Bag.Container.WeightMultiplier = WeightMultiplier;
			Bag.bAllowNestedBags = bNested;
			Item.Weight = 1.f;
		});
	};
	UQMItemDefinition* Sack = MakeBag(TEXT("Sack"), 4, false, 0.5f);
	UQMItemDefinition* Trunk = MakeBag(TEXT("Trunk"), 2, true, 1.f);
	UQMItemDefinition* Rock = World.MakeItem(TEXT("Rock"), 10, [](UQMItemDefinition& Item) { Item.Weight = 2.f; });
	UQMInventoryComponent* Player = World.SpawnPlayer();
	UQMInventoryComponent* Chest = World.SpawnStorage(1);

	Player->AddItem(Sack, 2);
	Player->AddItem(Trunk, 1);
	Player->AddItem(Rock, 10);
	const FGuid SackId = FQMTestWorld::FindId(*Player, Sack);
	const FGuid TrunkId = FQMTestWorld::FindId(*Player, Trunk);
	const FGuid RockId = FQMTestWorld::FindId(*Player, Rock);
	const TArray<FQMContainerId> SackContainers = Player->GetContainersOfItem(SackId);
	if (!TestEqual(TEXT("The sack has one container"), SackContainers.Num(), 1))
	{
		return false;
	}

	// Dropping something onto a bag puts it inside.
	World.Expect(TEXT("Onto the sack"), Player->MoveItem(RockId, Player, Player->FindEntry(SackId)->Slot), EQMResult::Success, 10);
	TestTrue(TEXT("Inside"), Player->IsInside(RockId, SackId));
	TestEqual(TEXT("Weight of the sack"), Player->GetTotalItemWeight(SackId), 11.f);
	TestEqual(TEXT("Carried weight"), Player->GetCarriedWeight(), 13.f);

	World.Expect(TEXT("The sack into the trunk"), Player->MoveItem(SackId, Player, FQMSlotRef(Player->GetContainersOfItem(TrunkId)[0], 0)), EQMResult::Success);
	TestTrue(TEXT("The rock is inside both"), Player->IsInside(RockId, TrunkId));
	World.Expect(TEXT("The trunk into the sack inside it"), Player->MoveItem(TrunkId, Player, FQMSlotRef(SackContainers[0], 1)), EQMResult::NotAccepted);
	World.Expect(TEXT("The trunk into itself"), Player->MoveItem(TrunkId, Player, FQMSlotRef(Player->GetContainersOfItem(TrunkId)[0], 1)), EQMResult::NotAccepted);
	World.Verify(*Player, TEXT("Nested bags:"));

	// The contents travel along, through other inventories and back.
	World.Expect(TEXT("Into the chest"), Player->TransferItem(TrunkId, Chest), EQMResult::Success, 1);
	TestEqual(TEXT("The rocks went along"), Chest->CountItem(Rock), 10);
	TestEqual(TEXT("Nothing stays behind"), Player->CountItem(Rock), 0);
	World.Verify(*Chest, TEXT("Trunk in a chest:"));
	Player->TransferItem(FQMTestWorld::FindId(*Player, Sack), Chest);
	Chest->TransferItem(TrunkId, Player);
	TestEqual(TEXT("Back again"), Player->CountItem(Rock), 10);

	// Sorting a bag from outside.
	World.Expect(TEXT("Splitting inside the bag"), Player->SplitStack(RockId, 4), EQMResult::Success, 4);
	World.Expect(TEXT("Sorting inside the bag"), Player->SortContainer(SackContainers[0], EQMSortMode::Name), EQMResult::Success);
	TestEqual(TEXT("Combined"), Player->GetItemsInContainer(SackContainers[0]).Num(), 1);

	World.Expect(TEXT("Removing a bag"), Player->RemoveItem(TrunkId), EQMResult::Success);
	TestEqual(TEXT("The contents are gone too"), Player->CountItem(Rock), 0);
	World.Verify(*Player);
	return true;
}

QM_TEST(FQMSocketTest, "Containers.Sockets")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Ruby = World.MakeItem(TEXT("Ruby"), 5, [](UQMItemDefinition& Item)
	{
		Item.Category = QMTags::Category_Gem;
		FQMStatModifier& Modifier = FQMTestWorld::AddFragment<UQMFragment_Stats>(Item).Modifiers.AddDefaulted_GetRef();
		Modifier.Stat = QMTags::Stat_Attack;
		Modifier.Value = 5.f;
	});
	UQMItemDefinition* Apple = World.MakeItem(TEXT("Apple"), 5);
	const auto MakeSword = [&World](const TCHAR* Name, bool bPermanent)
	{
		return World.MakeItem(Name, 1, [bPermanent](UQMItemDefinition& Item)
		{
			FQMTestWorld::AddFragment<UQMFragment_Equippable>(Item).Slots.AddTag(QMTags::Slot_MainHand);
			UQMFragment_Sockets& Sockets = FQMTestWorld::AddFragment<UQMFragment_Sockets>(Item);
			Sockets.bPermanent = bPermanent;
			for (int32 Index = 0; Index < 2; ++Index)
			{
				Sockets.Sockets.AddDefaulted_GetRef().Accepts = FGameplayTagQuery::MakeQuery_MatchAnyTags(FGameplayTagContainer(QMTags::Category_Gem));
			}
			FQMStatModifier& Modifier = FQMTestWorld::AddFragment<UQMFragment_Stats>(Item).Modifiers.AddDefaulted_GetRef();
			Modifier.Stat = QMTags::Stat_Attack;
			Modifier.Value = 10.f;
		});
	};
	UQMItemDefinition* Sword = MakeSword(TEXT("Sword"), false);
	UQMItemDefinition* Rune = MakeSword(TEXT("RuneSword"), true);
	UQMInventoryComponent* Player = World.SpawnPlayer();
	Player->AddItem(Sword, 1);
	Player->AddItem(Ruby, 5);
	Player->AddItem(Apple, 1);
	const FGuid SwordId = FQMTestWorld::FindId(*Player, Sword);
	const FGuid RubyId = FQMTestWorld::FindId(*Player, Ruby);
	const FQMContainerId Sockets = Player->GetContainersOfItem(SwordId)[0];

	World.Expect(TEXT("Mounting a gem"), Player->MoveItem(RubyId, Player, FQMSlotRef(Sockets, 0)), EQMResult::Partial, 1);
	World.Expect(TEXT("Something else does not fit"), Player->MoveItem(FQMTestWorld::FindId(*Player, Apple), Player, FQMSlotRef(Sockets, 1)), EQMResult::NotAccepted);
	World.Expect(TEXT("Onto the sword"), Player->MoveItem(RubyId, Player, Player->FindEntry(SwordId)->Slot), EQMResult::Partial, 1);
	TestEqual(TEXT("Both sockets are used"), Player->GetFreeSlotCount(Sockets), 0);
	World.Expect(TEXT("Equipping"), Player->EquipItem(SwordId), EQMResult::Success);
	TestEqual(TEXT("Gems add to the sword"), Player->GetModifiedStat(QMTags::Stat_Attack), 20.f);
	World.Expect(TEXT("Taking a gem out"), Player->TransferItem(Player->GetItemsInContainer(Sockets)[0].Item.Id, Player), EQMResult::Success);
	TestEqual(TEXT("One gem less"), Player->GetModifiedStat(QMTags::Stat_Attack), 15.f);

	Player->AddItem(Rune, 1);
	const FGuid RuneId = FQMTestWorld::FindId(*Player, Rune);
	const FQMContainerId RuneSockets = Player->GetContainersOfItem(RuneId)[0];
	Player->MoveItem(RubyId, Player, FQMSlotRef(RuneSockets, 0));
	if (TestEqual(TEXT("Mounted for good"), Player->GetItemsInContainer(RuneSockets).Num(), 1))
	{
		TestFalse(TEXT("Cannot be taken out"), Player->TransferItem(Player->GetItemsInContainer(RuneSockets)[0].Item.Id, Player).Succeeded());
	}
	World.Verify(*Player);
	return true;
}

QM_TEST(FQMCapacityTest, "Containers.Capacity")
{
	FQMTestWorld World(*this);
	World.SpawnFloor();
	UQMItemDefinition* Rock = World.MakeItem(TEXT("Rock"));
	UQMItemDefinition* Backpack = World.MakeItem(TEXT("Backpack"), 1, [](UQMItemDefinition& Item)
	{
		FQMTestWorld::AddFragment<UQMFragment_Equippable>(Item).Slots.AddTag(QMTags::Slot_Back);
		FQMTestWorld::AddFragment<UQMFragment_CapacityBonus>(Item).Bonuses.AddDefaulted_GetRef().BonusSlots = 10;
	});
	UQMInventoryComponent* Player = World.SpawnPlayer();
	const FQMContainerId Main(QMTags::Container_Main);
	const int32 Normal = Player->GetSlotCount(Main);
	Player->AddItem(Backpack, 1);
	const FGuid BackpackId = FQMTestWorld::FindId(*Player, Backpack);
	TestEqual(TEXT("No bonus while it is only carried"), Player->GetSlotCount(Main), Normal);
	Player->EquipItem(BackpackId);
	TestEqual(TEXT("Bonus while it is worn"), Player->GetSlotCount(Main), Normal + 10);
	World.Expect(TEXT("Filling the new slots"), Player->AddItem(Rock, 100), EQMResult::Partial, Normal + 10);

	World.Expect(TEXT("Taking it off without room for it"), Player->UnequipItem(BackpackId), EQMResult::NoSpace);
	Player->RemoveItem(BackpackId);
	TestEqual(TEXT("The bonus is gone"), Player->GetSlotCount(Main), Normal);
	TestEqual(TEXT("Nothing got lost"), Player->CountItem(Rock), Normal + 10);
	TestEqual(TEXT("The rest is held in the overflow"), Player->GetItemsInContainer(FQMContainerId(QMTags::Container_Overflow)).Num(), 10);
	World.Verify(*Player, TEXT("Overflow:"));

	// Players can take things out of the overflow, but not use it as additional space.
	UQMTestListener* Events = UQMTestListener::Create(*Player);
	Player->RequestMove(Player, Player->FindEntryAt(FQMTestWorld::Main(0))->Item.Id, Player, FQMTestWorld::Slot(QMTags::Container_Overflow, 15));
	TestFalse(TEXT("Nothing can be put into the overflow"), Events->LastResult.Succeeded());
	Player->RemoveItem(Player->FindEntryAt(FQMTestWorld::Main(3))->Item.Id);
	Player->RequestTransfer(Player, Player->GetItemsInContainer(FQMContainerId(QMTags::Container_Overflow))[0].Item.Id, Player);
	World.Expect(TEXT("Taking something out"), Events->LastResult, EQMResult::Success, 1);
	TestEqual(TEXT("Left in the overflow"), Player->GetItemsInContainer(FQMContainerId(QMTags::Container_Overflow)).Num(), 9);
	TestEqual(TEXT("Main is full"), Player->GetFreeSlotCount(Main), 0);
	World.Verify(*Player, TEXT("After taking from the overflow:"));

	// The same again for an inventory that drops what does not fit.
	UQMInventoryComponent* Cart = World.SpawnStorage(10, FVector(500.0, 0.0, 0.0));
	Cart->OverflowPolicy = EQMOverflowPolicy::DropToWorld;
	Cart->AddItem(Rock, 10);
	FQMCapacityModifier Damage;
	Damage.Source = TEXT("Damage");
	Damage.BonusSlots = -6;
	Cart->SetCapacityModifier(Damage);
	TestEqual(TEXT("Smaller"), Cart->GetSlotCount(Main), 4);
	TestEqual(TEXT("What does not fit has been dropped"), Cart->CountItem(Rock), 4);
	Cart->RemoveCapacityModifiers(TEXT("Damage"));
	TestEqual(TEXT("Repaired"), Cart->GetSlotCount(Main), 10);

	// Permanent bonuses from items.
	UQMItemDefinition* Permit = World.MakeItem(TEXT("Permit"), 5, [](UQMItemDefinition& Item)
	{
		UQMFragment_Usable& Usable = FQMTestWorld::AddFragment<UQMFragment_Usable>(Item);
		UQMEffect_ExpandInventory* Effect = NewObject<UQMEffect_ExpandInventory>(&Usable);
		Effect->Bonus.BonusSlots = 2;
		Usable.Effects.Add(Effect);
	});
	Player->ClearInventory();
	Player->AddItem(Permit, 2);
	Player->UseItem(FQMTestWorld::FindId(*Player, Permit));
	Player->UseItem(FQMTestWorld::FindId(*Player, Permit));
	TestEqual(TEXT("Bonuses add up"), Player->GetSlotCount(Main), Normal + 4);
	World.Verify(*Player);
	World.Verify(*Cart);
	return true;
}
