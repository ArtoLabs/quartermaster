// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Engine/World.h"
#include "Items/QMItemEffect.h"
#include "QMTestWorld.h"

QM_TEST(FQMUsingTest, "Items.Using")
{
	FQMTestWorld World(*this);
	const auto MakeHealing = [](UQMFragment_Usable& Usable, float Amount)
	{
		UQMEffect_ModifyStat* Effect = NewObject<UQMEffect_ModifyStat>(&Usable);
		Effect->Amount = Amount;
		Usable.Effects.Add(Effect);
	};
	UQMItemDefinition* Potion = World.MakeItem(TEXT("Potion"), 10, [&MakeHealing](UQMItemDefinition& Item)
	{
		UQMFragment_Usable& Usable = FQMTestWorld::AddFragment<UQMFragment_Usable>(Item);
		Usable.Cooldown = 5.f;
		Usable.CooldownGroup = QMTags::Cooldown_Potion;
		MakeHealing(Usable, 25.f);
	});
	UQMItemDefinition* Elixir = World.MakeItem(TEXT("Elixir"), 10, [&MakeHealing](UQMItemDefinition& Item)
	{
		UQMFragment_Usable& Usable = FQMTestWorld::AddFragment<UQMFragment_Usable>(Item);
		Usable.CooldownGroup = QMTags::Cooldown_Potion;
		MakeHealing(Usable, 100.f);
	});
	UQMItemDefinition* Wand = World.MakeItem(TEXT("Wand"), 1, [&MakeHealing](UQMItemDefinition& Item)
	{
		UQMFragment_Usable& Usable = FQMTestWorld::AddFragment<UQMFragment_Usable>(Item);
		Usable.MaxCharges = 3;
		MakeHealing(Usable, 1.f);
	});
	UQMItemDefinition* Rock = World.MakeItem(TEXT("Rock"));
	UQMInventoryComponent* Player = World.SpawnPlayer();
	UQMTestListener* Events = UQMTestListener::Create(*Player);
	Player->AddItem(Potion, 3);
	Player->AddItem(Elixir, 1);
	Player->AddItem(Wand, 1);
	Player->AddItem(Rock, 1);
	const FGuid PotionId = FQMTestWorld::FindId(*Player, Potion);

	World.Expect(TEXT("Drinking"), Player->UseItem(PotionId), EQMResult::Success);
	TestEqual(TEXT("One potion less"), Player->CountItem(Potion), 2);
	TestEqual(TEXT("Healed"), Events->StatAmount, 25.f);
	World.Expect(TEXT("Again at once"), Player->UseItem(PotionId), EQMResult::OnCooldown);
	World.Expect(TEXT("The group shares the cooldown"), Player->UseItem(FQMTestWorld::FindId(*Player, Elixir)), EQMResult::OnCooldown);
	float Duration = 0.f;
	World.Advance(2.f);
	TestNearlyEqual(TEXT("Time left"), Player->GetCooldown(Potion, Duration), 3.f, 0.1f);
	TestEqual(TEXT("Full length"), Duration, 5.f);
	World.Advance(3.2f);
	World.Expect(TEXT("After the cooldown"), Player->UseItem(PotionId), EQMResult::Success);

	const FGuid WandId = FQMTestWorld::FindId(*Player, Wand);
	Player->UseItem(WandId);
	Player->UseItem(WandId);
	TestEqual(TEXT("Charges left"), Player->FindEntry(WandId) ? Player->FindEntry(WandId)->Item.State.GetStat(QMTags::Stat_Charges) : -1.f, 1.f);
	Player->UseItem(WandId);
	TestNull(TEXT("Used up"), Player->FindEntry(WandId));
	World.Expect(TEXT("Something without a use"), Player->UseItem(FQMTestWorld::FindId(*Player, Rock)), EQMResult::NotAccepted);

	// Effects that take a while.
	UQMItemDefinition* Bandage = World.MakeItem(TEXT("Bandage"), 5, [](UQMItemDefinition& Item)
	{
		UQMFragment_Usable& Usable = FQMTestWorld::AddFragment<UQMFragment_Usable>(Item);
		UQMEffect_ModifyStat* Effect = NewObject<UQMEffect_ModifyStat>(&Usable);
		Effect->Amount = 40.f;
		Effect->Duration = 4.f;
		Usable.Effects.Add(Effect);
	});
	Player->AddItem(Bandage, 1);
	Events->Reset();
	Player->UseItem(FQMTestWorld::FindId(*Player, Bandage));
	World.Advance(2.f);
	TestTrue(TEXT("Halfway there"), Events->StatAmount > 10.f && Events->StatAmount < 30.f);
	World.Advance(3.f);
	TestNearlyEqual(TEXT("The full amount in the end"), Events->StatAmount, 40.f, 0.01f);
	return true;
}

QM_TEST(FQMEffectTest, "Items.Effects")
{
	FQMTestWorld World(*this);
	AQMTestPatient* Patient = World.GetWorld().SpawnActor<AQMTestPatient>();
	UQMInventoryComponent* Inventory = World.AddInventory(*Patient);
	UQMItemDefinition* Coin = World.MakeItem(TEXT("Token"), 10);
	UQMItemDefinition* Sword = World.MakeItem(TEXT("Sword"), 1, [](UQMItemDefinition& Item)
	{
		FQMTestWorld::AddFragment<UQMFragment_Equippable>(Item).Slots.AddTag(QMTags::Slot_MainHand);
		FQMTestWorld::AddFragment<UQMFragment_Durability>(Item);
	});
	const auto MakeTool = [&World](const TCHAR* Name, UClass* EffectClass, bool bTarget, const TFunction<void(UQMItemEffect&)>& Configure)
	{
		return World.MakeItem(Name, 5, [EffectClass, bTarget, &Configure](UQMItemDefinition& Item)
		{
			UQMFragment_Usable& Usable = FQMTestWorld::AddFragment<UQMFragment_Usable>(Item);
			Usable.bRequiresTargetItem = bTarget;
			UQMItemEffect* Effect = NewObject<UQMItemEffect>(&Usable, EffectClass);
			Configure(*Effect);
			Usable.Effects.Add(Effect);
		});
	};
	UQMItemDefinition* Potion = MakeTool(TEXT("Potion"), UQMEffect_ModifyStat::StaticClass(), false, [](UQMItemEffect& Effect) { CastChecked<UQMEffect_ModifyStat>(&Effect)->Amount = 30.f; });
	UQMItemDefinition* Purse = MakeTool(TEXT("Purse"), UQMEffect_GiveItems::StaticClass(), false, [Coin](UQMItemEffect& Effect) { CastChecked<UQMEffect_GiveItems>(&Effect)->Items.Add(FQMItemQuantity(Coin, 7)); });
	UQMItemDefinition* Whetstone = MakeTool(TEXT("Whetstone"), UQMEffect_Repair::StaticClass(), true, [](UQMItemEffect& Effect) { CastChecked<UQMEffect_Repair>(&Effect)->Amount = 30.f; });
	UQMItemDefinition* Scroll = MakeTool(TEXT("Scroll"), UQMEffect_UpgradeItem::StaticClass(), true, [](UQMItemEffect& Effect) { CastChecked<UQMEffect_UpgradeItem>(&Effect)->MaxLevel = 1; });
	UQMItemDefinition* Horn = MakeTool(TEXT("Horn"), UQMEffect_CallFunction::StaticClass(), false, [](UQMItemEffect& Effect)
	{
		CastChecked<UQMEffect_CallFunction>(&Effect)->FunctionName = TEXT("Shout");
		CastChecked<UQMEffect_CallFunction>(&Effect)->Magnitude = 11.f;
	});
	for (UQMItemDefinition* Item : { Potion, Purse, Whetstone, Scroll, Horn, Sword })
	{
		Inventory->AddItem(Item, Item == Sword ? 1 : 3);
	}
	const auto Id = [Inventory](const UQMItemDefinition* Item) { return FQMTestWorld::FindId(*Inventory, Item); };

	World.Expect(TEXT("Potion"), Inventory->UseItem(Id(Potion)), EQMResult::Success);
	TestEqual(TEXT("The health of the actor went up"), Patient->Health, 80.f);
	World.Expect(TEXT("Purse"), Inventory->UseItem(Id(Purse)), EQMResult::Success);
	TestEqual(TEXT("Contents of the purse"), Inventory->CountItem(Coin), 7);
	World.Expect(TEXT("Horn"), Inventory->UseItem(Id(Horn)), EQMResult::Success);
	TestEqual(TEXT("The function was called"), Patient->LastShout, 11.f);

	World.Expect(TEXT("Whetstone without a target"), Inventory->UseItem(Id(Whetstone)), EQMResult::InvalidRequest);
	World.Expect(TEXT("Nothing to repair"), Inventory->UseItem(Id(Whetstone), Id(Sword)), EQMResult::RequirementsNotMet);
	Inventory->ModifyDurability(Id(Sword), -50.f);
	World.Expect(TEXT("Whetstone"), Inventory->UseItem(Id(Whetstone), Id(Sword)), EQMResult::Success);
	TestNearlyEqual(TEXT("Durability"), Inventory->FindEntry(Id(Sword))->Item.GetDurabilityFraction(), 0.8f, 0.001f);
	TestEqual(TEXT("Whetstones left"), Inventory->CountItem(Whetstone), 2);

	World.Expect(TEXT("Scroll"), Inventory->UseItem(Id(Scroll), Id(Sword)), EQMResult::Success);
	TestEqual(TEXT("Level"), Inventory->FindEntry(Id(Sword))->Item.State.Level, 1);
	TestFalse(TEXT("No further than the maximum"), Inventory->UseItem(Id(Scroll), Id(Sword)).Succeeded());
	TestFalse(TEXT("Not on a potion"), Inventory->UseItem(Id(Scroll), Id(Potion)).Succeeded());
	return true;
}

QM_TEST(FQMDurabilityTest, "Items.Durability")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Iron = World.MakeItem(TEXT("Iron"), 20);
	UQMItemDefinition* Shards = World.MakeItem(TEXT("Shards"), 20);
	const auto MakeBlade = [&World, Iron, Shards](const TCHAR* Name, EQMBreakBehavior WhenBroken)
	{
		return World.MakeItem(Name, 1, [Iron, Shards, WhenBroken](UQMItemDefinition& Item)
		{
			UQMFragment_Durability& Durability = FQMTestWorld::AddFragment<UQMFragment_Durability>(Item);
			Durability.WhenBroken = WhenBroken;
			Durability.BrokenItem = Shards;
			Durability.RepairCost.Add(FQMItemQuantity(Iron, 10));
			Durability.MaxLossOnRepair = 0.1f;
			FQMTestWorld::AddFragment<UQMFragment_Salvage>(Item).Materials.Add(FQMItemQuantity(Iron, 6));
			Item.BaseValue = 100;
		});
	};
	UQMItemDefinition* Sword = MakeBlade(TEXT("Sword"), EQMBreakBehavior::KeepBroken);
	UQMItemDefinition* Knife = MakeBlade(TEXT("Knife"), EQMBreakBehavior::Replace);
	UQMItemDefinition* Icicle = MakeBlade(TEXT("Icicle"), EQMBreakBehavior::Destroy);
	UQMInventoryComponent* Player = World.SpawnPlayer();
	UQMTestListener* Events = UQMTestListener::Create(*Player);
	for (UQMItemDefinition* Item : { Sword, Knife, Icicle })
	{
		Player->AddItem(Item, 1);
	}
	const FGuid SwordId = FQMTestWorld::FindId(*Player, Sword);
	TestEqual(TEXT("Value when new"), Player->FindEntry(SwordId)->Item.GetUnitValue(), 100.f);
	Player->ModifyDurability(SwordId, -50.f);
	TestTrue(TEXT("Worn items are worth less"), Player->FindEntry(SwordId)->Item.GetUnitValue() < 100.f);

	World.Expect(TEXT("Repairing without materials"), Player->RepairItem(SwordId), EQMResult::NotEnoughItems);
	Player->AddItem(Iron, 7);
	const TArray<FQMItemQuantity> Cost = Player->GetRepairCost(SwordId);
	TestTrue(TEXT("Half the damage costs half the material"), Cost.Num() == 1 && Cost[0].Quantity == 5);
	World.Expect(TEXT("Repairing"), Player->RepairItem(SwordId), EQMResult::Success);
	TestEqual(TEXT("Material left"), Player->CountItem(Iron), 2);
	TestEqual(TEXT("The maximum went down a little"), Player->FindEntry(SwordId)->Item.State.GetStat(QMTags::Stat_MaxDurability), 95.f);
	World.Expect(TEXT("Nothing left to repair"), Player->RepairItem(SwordId), EQMResult::NothingToDo);

	Player->ModifyDurability(FQMTestWorld::FindId(*Player, Knife), -1000.f);
	Player->ModifyDurability(FQMTestWorld::FindId(*Player, Icicle), -1000.f);
	Player->ModifyDurability(SwordId, -1000.f);
	TestEqual(TEXT("Broken"), Events->BrokenCount, 3);
	TestTrue(TEXT("Replaced"), !Player->HasItem(Knife) && Player->CountItem(Shards) == 1);
	TestFalse(TEXT("Destroyed"), Player->HasItem(Icicle));
	TestTrue(TEXT("Kept"), Player->FindEntry(SwordId) && Player->FindEntry(SwordId)->Item.IsBroken());

	Player->ModifyDurability(SwordId, 1000.f);
	World.Expect(TEXT("Dismantling"), Player->SalvageItem(SwordId), EQMResult::Success);
	TestEqual(TEXT("Recovered material"), Player->CountItem(Iron), 8);
	TestFalse(TEXT("The sword is gone"), Player->HasItem(Sword));
	World.Verify(*Player);
	return true;
}

QM_TEST(FQMSpoilingTest, "Items.Spoiling")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Compost = World.MakeItem(TEXT("Compost"), 50);
	UQMItemDefinition* Fish = World.MakeItem(TEXT("Fish"), 10, [Compost](UQMItemDefinition& Item)
	{
		UQMFragment_Perishable& Perishable = FQMTestWorld::AddFragment<UQMFragment_Perishable>(Item);
		Perishable.ShelfLife = 20.f;
		Perishable.SpoilsInto = Compost;
	});
	UQMInventoryComponent* Player = World.SpawnPlayer();
	UQMTestListener* Events = UQMTestListener::Create(*Player);
	FQMInventoryLayout FridgeLayout = FQMInventoryLayout::MakeStorageDefault(5);
	FridgeLayout.Containers[0].DecayRate = 0.25f;
	UQMInventoryComponent* Fridge = World.SpawnInventory(FridgeLayout);
	Player->AddItem(Fish, 4);
	Fridge->AddItem(Fish, 4);

	World.Advance(10.f, 0.25f);
	const auto GetFreshness = [](const UQMInventoryComponent& Inventory, const UQMItemDefinition* Item)
	{
		return Inventory.FindEntry(FQMTestWorld::FindId(Inventory, Item))->Item.State.ShelfLife.GetRemaining(Inventory.GetServerTime());
	};
	TestNearlyEqual(TEXT("Half as fresh"), GetFreshness(*Player, Fish), 10.f, 0.6f);
	TestNearlyEqual(TEXT("Hardly aged in the fridge"), GetFreshness(*Fridge, Fish), 17.5f, 0.6f);

	// Stacking averages the age: four with ten seconds and four with twenty.
	Player->AddItem(Fish, 4);
	TestEqual(TEXT("One stack"), Player->GetEntries().Num(), 1);
	TestNearlyEqual(TEXT("Average"), GetFreshness(*Player, Fish), 15.f, 0.6f);

	World.Advance(16.f, 0.25f);
	TestEqual(TEXT("Everything spoiled"), Player->CountItem(Fish), 0);
	TestEqual(TEXT("Compost"), Player->CountItem(Compost), 8);
	TestEqual(TEXT("Reported"), Events->SpoiledCount, 8);
	TestEqual(TEXT("The fridge still keeps it fresh"), Fridge->CountItem(Fish), 4);

	// Out of the fridge it ages at normal speed again.
	const float Left = GetFreshness(*Fridge, Fish);
	Fridge->TransferAll(Player);
	World.Advance(Left - 1.f, 0.25f);
	TestEqual(TEXT("Just before"), Player->CountItem(Fish), 4);
	World.Advance(2.f, 0.25f);
	TestEqual(TEXT("Just after"), Player->CountItem(Fish), 0);
	return true;
}

QM_TEST(FQMQuickSlotTest, "Items.QuickSlots")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Potion = World.MakeItem(TEXT("Potion"), 2, [](UQMItemDefinition& Item)
	{
		FQMTestWorld::AddFragment<UQMFragment_Usable>(Item);
	});
	UQMItemDefinition* Sword = World.MakeItem(TEXT("Sword"), 1, [](UQMItemDefinition& Item)
	{
		FQMTestWorld::AddFragment<UQMFragment_Equippable>(Item).Slots.AddTag(QMTags::Slot_MainHand);
	});
	UQMItemDefinition* Rock = World.MakeItem(TEXT("Rock"));
	UQMInventoryComponent* Player = World.SpawnPlayer();
	Player->AddItem(Potion, 3);
	Player->AddItem(Sword, 1);
	Player->AddItem(Rock, 1);
	TestEqual(TEXT("Number of quick slots"), Player->GetQuickSlots().Num(), 8);
	const FGuid SwordId = FQMTestWorld::FindId(*Player, Sword);
	World.Expect(TEXT("Assigning"), Player->AssignQuickSlot(0, FQMTestWorld::FindId(*Player, Potion)), EQMResult::Success);
	World.Expect(TEXT("Assigning equipment"), Player->AssignQuickSlot(1, SwordId), EQMResult::Success);
	TestFalse(TEXT("Something that cannot be used"), Player->AssignQuickSlot(2, FQMTestWorld::FindId(*Player, Rock)).Succeeded());
	World.Expect(TEXT("A slot that does not exist"), Player->AssignQuickSlot(20, SwordId), EQMResult::InvalidSlot);

	for (int32 Use = 0; Use < 3; ++Use)
	{
		World.Expect(TEXT("Using, and moving on to the next stack"), Player->UseQuickSlot(0), EQMResult::Success);
	}
	TestEqual(TEXT("All used"), Player->CountItem(Potion), 0);
	TestFalse(TEXT("Nothing left"), Player->UseQuickSlot(0).Succeeded());
	Player->AddItem(Potion, 1);
	World.Expect(TEXT("The slot remembers the item"), Player->UseQuickSlot(0), EQMResult::Success);

	World.Expect(TEXT("Drawing the sword"), Player->UseQuickSlot(1), EQMResult::Success);
	TestTrue(TEXT("Drawn"), Player->IsEquipped(SwordId));
	World.Expect(TEXT("Putting it away"), Player->UseQuickSlot(1), EQMResult::Success);
	TestFalse(TEXT("Away"), Player->IsEquipped(SwordId));
	Player->AssignQuickSlot(3, SwordId);
	TestFalse(TEXT("An item is only in one slot at a time"), Player->GetQuickSlots()[1].ItemId.IsValid());
	Player->AssignQuickSlot(3, FGuid());
	TestFalse(TEXT("Cleared"), Player->GetQuickSlots()[3].ItemId.IsValid());
	return true;
}

QM_TEST(FQMItemStateTest, "Items.State")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Arrow = World.MakeItem(TEXT("Arrow"), 20);
	UQMItemDefinition* Badge = World.MakeItem(TEXT("Badge"), 1, [](UQMItemDefinition& Item)
	{
		Item.bCanDrop = false;
		Item.bCanDestroy = false;
	});
	UQMInventoryComponent* Player = World.SpawnPlayer();
	Player->AddItem(Arrow, 10);
	Player->AddItem(Badge, 1);
	const FGuid Id = FQMTestWorld::FindId(*Player, Arrow);

	// Stacks with different data do not mix.
	Player->SetItemCustomValue(Id, TEXT("Owner"), TEXT("Robin"));
	Player->AddItem(Arrow, 5);
	TestEqual(TEXT("A stack of its own"), Player->FindItems(FQMItemQuery::ForItem(Arrow)).Num(), 2);
	Player->SetItemCustomValue(Id, TEXT("Owner"), FString());
	Player->ConsolidateStacks(FQMContainerId(QMTags::Container_Main));
	TestEqual(TEXT("Equal again"), Player->FindItems(FQMItemQuery::ForItem(Arrow)).Num(), 1);

	const FGuid Stack = FQMTestWorld::FindId(*Player, Arrow);
	World.Expect(TEXT("Renaming"), Player->RenameItem(Stack, TEXT("  Trusty Arrows  ")), EQMResult::Success);
	TestEqual(TEXT("Name"), Player->FindEntry(Stack)->Item.GetDisplayName().ToString(), FString(TEXT("Trusty Arrows")));
	Player->RenameItem(Stack, FString());
	TestEqual(TEXT("Original name"), Player->FindEntry(Stack)->Item.GetDisplayName().ToString(), FString(TEXT("Arrow")));

	Player->SetItemFlag(Stack, EQMItemFlags::Locked, true);
	World.Expect(TEXT("Destroying a protected item"), Player->DestroyItem(Stack), EQMResult::ItemLocked);
	World.Expect(TEXT("Dropping a protected item"), Player->DropItem(Stack), EQMResult::ItemLocked);
	Player->SetItemFlag(Stack, EQMItemFlags::Locked, false);
	World.Expect(TEXT("Destroying a part"), Player->DestroyItem(Stack, 5), EQMResult::Success, 5);
	TestFalse(TEXT("Cannot be dropped"), Player->DropItem(FQMTestWorld::FindId(*Player, Badge)).Succeeded());
	TestFalse(TEXT("Cannot be destroyed"), Player->DestroyItem(FQMTestWorld::FindId(*Player, Badge)).Succeeded());
	World.Verify(*Player);
	return true;
}
