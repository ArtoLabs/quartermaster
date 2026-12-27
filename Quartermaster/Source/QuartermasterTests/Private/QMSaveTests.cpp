// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Items/QMItemRegistry.h"
#include "QMStatics.h"
#include "QMTestWorld.h"
#include "Save/QMSaveSubsystem.h"
#include "UObject/Package.h"
#include "World/QMWorldItem.h"
#include "World/QMWorldSubsystem.h"

namespace
{
	struct FQMSaveItems
	{
		explicit FQMSaveItems(FQMTestWorld& World)
		{
			Arrow = World.MakeItem(TEXT("Arrow"), 20);
			Sack = World.MakeItem(TEXT("Sack"), 1, [](UQMItemDefinition& Item) { FQMTestWorld::AddFragment<UQMFragment_Bag>(Item).Container.SlotCount = 6; });
			Sword = World.MakeItem(TEXT("Sword"), 1, [](UQMItemDefinition& Item)
			{
				FQMTestWorld::AddFragment<UQMFragment_Equippable>(Item).Slots.AddTag(QMTags::Slot_MainHand);
				FQMTestWorld::AddFragment<UQMFragment_Durability>(Item);
				UQMFragment_Stats& Stats = FQMTestWorld::AddFragment<UQMFragment_Stats>(Item);
				Stats.MinRandomModifiers = Stats.MaxRandomModifiers = 2;
				Stats.RandomModifiers.AddDefaulted_GetRef().Stat = QMTags::Stat_Attack;
				Stats.RandomModifiers.AddDefaulted_GetRef().Stat = QMTags::Stat_Luck;
			});
			Fish = World.MakeItem(TEXT("Fish"), 5, [](UQMItemDefinition& Item) { FQMTestWorld::AddFragment<UQMFragment_Perishable>(Item).ShelfLife = 100.f; });
		}

		void Fill(UQMInventoryComponent& Inventory) const
		{
			Inventory.AddItem(Arrow, 33);
			Inventory.AddItem(Sack, 1);
			Inventory.AddItem(Sword, 2);
			Inventory.AddItem(Fish, 3);
			Inventory.MoveItem(FQMTestWorld::FindId(Inventory, Arrow), &Inventory, Inventory.FindEntry(FQMTestWorld::FindId(Inventory, Sack))->Slot, 7);
			const FGuid SwordId = FQMTestWorld::FindId(Inventory, Sword);
			Inventory.RenameItem(SwordId, TEXT("Sting \"the\" \\ Blade / \u00e4\u00f6\u00fc \u5263"));
			Inventory.ModifyDurability(SwordId, -12.5f);
			Inventory.SetItemFlag(SwordId, EQMItemFlags::Favorite, true);
			Inventory.SetItemCustomValue(SwordId, TEXT("Kills"), TEXT("42"));
			Inventory.EquipItem(SwordId);
			Inventory.AssignQuickSlot(2, SwordId);
			FQMCapacityModifier Bonus;
			Bonus.Source = TEXT("Quest");
			Bonus.BonusSlots = 5;
			Inventory.SetCapacityModifier(Bonus);
		}

		UQMItemDefinition* Arrow = nullptr;
		UQMItemDefinition* Sack = nullptr;
		UQMItemDefinition* Sword = nullptr;
		UQMItemDefinition* Fish = nullptr;
	};
}

QM_TEST(FQMSaveRoundTripTest, "Saving.Inventories")
{
	FQMTestWorld World(*this);
	const FQMSaveItems Items(World);
	UQMInventoryComponent* Player = World.SpawnPlayer();
	Items.Fill(*Player);
	World.Advance(10.f, 0.5f);
	const FQMInventorySaveData Data = Player->SaveToData();
	const FString Before = FQMTestWorld::Describe(*Player);
	const float Attack = Player->GetModifiedStat(QMTags::Stat_Attack);

	Player->ClearInventory();
	Player->RemoveCapacityModifiers(TEXT("Quest"));
	Player->AddItem(Items.Arrow, 3);
	World.Advance(5.f, 0.5f);
	Player->LoadFromData(Data);
	TestEqual(TEXT("Everything is back"), FQMTestWorld::Describe(*Player), Before);
	TestEqual(TEXT("Equipment works again"), Player->GetModifiedStat(QMTags::Stat_Attack), Attack);
	TestTrue(TEXT("Quick slots"), Player->GetQuickSlots()[2].ItemId == FQMTestWorld::FindId(*Player, Items.Sword) || Player->FindEntry(Player->GetQuickSlots()[2].ItemId));
	TestEqual(TEXT("Capacity"), Player->GetSlotCount(FQMContainerId(QMTags::Container_Main)), Player->Capacity + 5);
	TestNearlyEqual(TEXT("Time does not pass while the game is not running"), Player->FindEntry(FQMTestWorld::FindId(*Player, Items.Fish))->Item.State.ShelfLife.GetRemaining(Player->GetServerTime()), 90.f, 1.f);
	World.Verify(*Player);

	// Loading into another inventory with less space loses nothing.
	UQMInventoryComponent* Box = World.SpawnStorage(1);
	Box->LoadFromData(Data);
	TestEqual(TEXT("All arrows"), Box->CountItem(Items.Arrow), 33);
	TestEqual(TEXT("Both swords"), Box->CountItem(Items.Sword), 2);
	World.Verify(*Box, TEXT("Loaded into a small box:"));

	// Items that are missing from this version of the game are kept until they are available again.
	UQMItemRegistry::Get()->UnregisterRuntimeItem(Items.Sack);
	AddExpectedError(TEXT("QMTest_Sack"), EAutomationExpectedErrorFlags::Contains, 0);
	Player->LoadFromData(Data);
	TestEqual(TEXT("The unknown item is not there"), Player->CountItem(Items.Sack), 0);
	const FQMInventorySaveData WithUnknown = Player->SaveToData();
	UQMItemRegistry::Get()->RegisterRuntimeItem(Items.Sack);
	Player->LoadFromData(WithUnknown);
	TestEqual(TEXT("It came back"), Player->CountItem(Items.Sack), 1);
	TestEqual(TEXT("With everything inside"), Player->CountItem(Items.Arrow), 33);
	World.Verify(*Player, TEXT("After an item was missing:"));
	return true;
}

QM_TEST(FQMSaveWorldTest, "Saving.Worlds")
{
	FQMTestWorld First(*this);
	const FQMSaveItems Items(First);
	First.SpawnFloor();
	const auto SpawnChest = [](FQMTestWorld& World)
	{
		return World.AddInventory(*World.SpawnActor(FVector(300.0, 0.0, 0.0)), [](UQMInventoryComponent& Inventory) { Inventory.SaveId = TEXT("TreasureChest"); });
	};
	UQMInventoryComponent* Player = First.SpawnPlayer(FVector(0.0, 0.0, 100.0));
	UQMInventoryComponent* Chest = SpawnChest(First);
	Items.Fill(*Player);
	Items.Fill(*Chest);
	Chest->SetLocked(true);
	UQMStatics::SpawnItem(&First.GetWorld(), UQMStatics::MakeItem(Items.Arrow, 11), FVector(700.0, 0.0, 0.0));
	Player->DropItem(FQMTestWorld::FindId(*Player, Items.Sack));
	First.Advance(1.f);
	const FString PlayerBefore = FQMTestWorld::Describe(*Player);
	const FString ChestBefore = FQMTestWorld::Describe(*Chest);

	const FQMWorldSaveData Captured = UQMWorldSubsystem::Get(&First.GetWorld())->CaptureWorld();
	TestEqual(TEXT("Dropped items"), Captured.Drops.Num(), 2);
	const FString Json = UQMSaveSubsystem::ExportToJson(Captured);
	FQMWorldSaveData Data;
	TestTrue(TEXT("Reading the text"), UQMSaveSubsystem::ImportFromJson(Json, Data));
	const auto ToText = [](const FQMWorldSaveData& Value)
	{
		FString Text;
		FQMWorldSaveData::StaticStruct()->ExportText(Text, &Value, nullptr, nullptr, PPF_None, nullptr);
		return Text;
	};
	const FString Expected = ToText(Captured);
	const FString Actual = ToText(Data);
	int32 Difference = 0;
	while (Difference < FMath::Min(Expected.Len(), Actual.Len()) && Expected[Difference] == Actual[Difference])
	{
		++Difference;
	}
	TestEqual(TEXT("The text contains everything"), Actual.Mid(Difference - 60, 160), Expected.Mid(Difference - 60, 160));
	TestEqual(TEXT("Writing it again gives the same text"), UQMSaveSubsystem::ExportToJson(Data), Json);
	FQMWorldSaveData Broken;
	TestFalse(TEXT("Broken text"), UQMSaveSubsystem::ImportFromJson(Json.Left(Json.Len() / 2), Broken));

	FQMTestWorld Second(*this);
	Second.SpawnFloor();
	UQMInventoryComponent* NewPlayer = Second.SpawnPlayer(FVector(0.0, 0.0, 100.0));
	UQMInventoryComponent* NewChest = SpawnChest(Second);
	Second.Advance(0.3f);
	for (FQMSavedDrop& Drop : Data.Drops)
	{
		// Both worlds stand for the same level.
		Drop.Level = Second.GetWorld().GetPackage()->GetFName();
	}
	UQMWorldSubsystem::Get(&Second.GetWorld())->RestoreWorld(Data);
	TestEqual(TEXT("The player"), FQMTestWorld::Describe(*NewPlayer), PlayerBefore);
	TestEqual(TEXT("The chest"), FQMTestWorld::Describe(*NewChest), ChestBefore);
	TestTrue(TEXT("Still locked"), NewChest->bLocked);
	int32 Arrows = 0;
	const TArray<AQMWorldItem*> WorldItems = UQMWorldSubsystem::Get(&Second.GetWorld())->GetWorldItems();
	for (const AQMWorldItem* WorldItem : WorldItems)
	{
		Arrows += WorldItem->GetInventory()->CountItem(Items.Arrow);
	}
	TestEqual(TEXT("Items on the ground"), WorldItems.Num(), 2);
	TestEqual(TEXT("Arrows on the ground, some of them in the sack"), Arrows, 18);

	// Restoring a second time must not duplicate anything.
	UQMWorldSubsystem::Get(&Second.GetWorld())->RestoreWorld(Data);
	Second.Advance(0.2f);
	TestEqual(TEXT("Still two items on the ground"), UQMWorldSubsystem::Get(&Second.GetWorld())->GetWorldItems().Num(), 2);
	TestEqual(TEXT("The player still has the same"), FQMTestWorld::Describe(*NewPlayer), PlayerBefore);
	return true;
}

QM_TEST(FQMSaveSlotTest, "Saving.Slots")
{
	FQMTestWorld World(*this);
	const FQMSaveItems Items(World);
	UQMInventoryComponent* Player = World.SpawnPlayer();
	Items.Fill(*Player);
	World.Advance(0.3f);
	const FString Before = FQMTestWorld::Describe(*Player);
	UQMSaveSubsystem* Saves = World.GetGameInstance().GetSubsystem<UQMSaveSubsystem>();
	const FString Slot = TEXT("QMAutomationTest");
	Saves->DeleteSave(Slot);
	TestFalse(TEXT("Loading what does not exist"), Saves->LoadGame(Slot, false));
	TestTrue(TEXT("Saving"), Saves->SaveGame(Slot, TEXT("Before the dragon")));
	TestTrue(TEXT("The save exists"), Saves->DoesSaveExist(Slot));
	const FQMSaveInfo* Info = nullptr;
	const TArray<FQMSaveInfo> List = Saves->GetSaves();
	for (const FQMSaveInfo& Candidate : List)
	{
		Info = Candidate.SlotName == Slot ? &Candidate : Info;
	}
	TestTrue(TEXT("It is listed"), Info && Info->Description == TEXT("Before the dragon"));
	Player->ClearInventory();
	TestTrue(TEXT("Loading"), Saves->LoadGame(Slot, false));
	TestEqual(TEXT("Everything is back"), FQMTestWorld::Describe(*Player), Before);
	TestTrue(TEXT("Deleting"), Saves->DeleteSave(Slot) && !Saves->DoesSaveExist(Slot));
	return true;
}

QM_TEST(FQMNewCharacterTest, "Saving.NewCharacter")
{
	FQMTestWorld World(*this);
	World.SpawnFloor();
	const FQMSaveItems Items(World);
	UQMInventoryComponent* Player = World.SpawnPlayer(FVector(0.0, 0.0, 100.0));
	Player->WhenOwnerDestroyed = EQMDestroyedPolicy::KeepForPlayer;
	Items.Fill(*Player);
	World.Advance(0.3f);
	const FString Before = FQMTestWorld::Describe(*Player);

	// The character dies, and the player gets a new one.
	Player->GetOwner()->Destroy();
	World.Advance(0.2f);
	TestEqual(TEXT("Nothing is left behind"), UQMWorldSubsystem::Get(&World.GetWorld())->GetWorldItems().Num(), 0);
	UQMInventoryComponent* Successor = World.SpawnPlayer(FVector(0.0, 0.0, 100.0));
	World.Advance(0.3f);
	TestEqual(TEXT("The new character has the same items"), FQMTestWorld::Describe(*Successor), Before);
	return true;
}

QM_TEST(FQMNextLevelTest, "Saving.NextLevel")
{
	FQMTestWorld World(*this);
	const FQMSaveItems Items(World);
	UQMInventoryComponent* Player = World.SpawnPlayer();
	Items.Fill(*Player);
	World.Advance(1.f);
	const FString Before = FQMTestWorld::Describe(*Player);

	using ETravel = FQMTestWorld::ETravel;
	for (const ETravel Travel : { ETravel::PlayerFirst, ETravel::LevelFirst, ETravel::Seamless })
	{
		Player = World.OpenNextLevel(Travel);
		World.Advance(1.f);
		TestEqual(*FString::Printf(TEXT("The player keeps everything, way %d"), static_cast<int32>(Travel)), FQMTestWorld::Describe(*Player), Before);
		World.Verify(*Player);
	}

	UQMSaveSubsystem::Get(&World.GetWorld())->StartNewGame();
	Player = World.OpenNextLevel(ETravel::PlayerFirst);
	World.Advance(1.f);
	TestTrue(TEXT("A new game starts without the items of the last one"), Player->IsEmpty());
	return true;
}
