// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "QMTestWorld.h"
#include "World/QMWorldItem.h"
#include "World/QMWorldSubsystem.h"

namespace
{
	/** A little of everything: large stacks, odd shapes, bags, sockets, equipment, perishables and money. */
	struct FQMAssortment
	{
		explicit FQMAssortment(FQMTestWorld& World)
		{
			const auto Add = [this, &World](const TCHAR* Name, int32 Stack, float Weight, FIntPoint Size, const TFunction<void(UQMItemDefinition&)>& Configure = nullptr)
			{
				All.Add(World.MakeItem(Name, Stack, [&](UQMItemDefinition& Item)
				{
					Item.Weight = Weight;
					Item.Volume = Weight;
					Item.GridSize = Size;
					if (Configure)
					{
						Configure(Item);
					}
				}));
			};
			const auto Equippable = [](UQMItemDefinition& Item, const FGameplayTag& Slot) -> UQMFragment_Equippable&
			{
				UQMFragment_Equippable& Fragment = FQMTestWorld::AddFragment<UQMFragment_Equippable>(Item);
				Fragment.Slots.AddTag(Slot);
				return Fragment;
			};
			Add(TEXT("Arrow"), 50, 0.05f, FIntPoint(1, 1));
			Add(TEXT("Ore"), 20, 2.f, FIntPoint(1, 1));
			Add(TEXT("Potion"), 10, 0.3f, FIntPoint(1, 2));
			Add(TEXT("Relic"), 3, 0.5f, FIntPoint(1, 1), [](UQMItemDefinition& Item) { Item.MaxCarried = 5; });
			Add(TEXT("Sword"), 1, 3.f, FIntPoint(1, 3), [&](UQMItemDefinition& Item)
			{
				Equippable(Item, QMTags::Slot_MainHand);
				UQMFragment_Sockets& Sockets = FQMTestWorld::AddFragment<UQMFragment_Sockets>(Item);
				Sockets.Sockets.AddDefaulted_GetRef().Accepts = FGameplayTagQuery::MakeQuery_MatchAnyTags(FGameplayTagContainer(QMTags::Category_Gem));
				Sockets.Sockets.AddDefaulted();
			});
			Add(TEXT("Halberd"), 1, 5.f, FIntPoint(2, 4), [&](UQMItemDefinition& Item)
			{
				Equippable(Item, QMTags::Slot_MainHand).BlockedSlots.AddTag(QMTags::Slot_OffHand);
				Item.GridShape = { TEXT("##"), TEXT("#."), TEXT("#."), TEXT("#.") };
			});
			Add(TEXT("Shield"), 1, 4.f, FIntPoint(2, 2), [&](UQMItemDefinition& Item) { Equippable(Item, QMTags::Slot_OffHand); });
			Add(TEXT("Gem"), 5, 0.1f, FIntPoint(1, 1), [](UQMItemDefinition& Item) { Item.Category = QMTags::Category_Gem; });
			Add(TEXT("Pouch"), 1, 0.5f, FIntPoint(2, 2), [](UQMItemDefinition& Item)
			{
				UQMFragment_Bag& Bag = FQMTestWorld::AddFragment<UQMFragment_Bag>(Item);
				Bag.Container.SlotCount = 5;
				Bag.Container.WeightMultiplier = 0.5f;
				Bag.Container.MaxWeight = 15.f;
			});
			Add(TEXT("Case"), 1, 1.f, FIntPoint(3, 2), [](UQMItemDefinition& Item)
			{
				UQMFragment_Bag& Bag = FQMTestWorld::AddFragment<UQMFragment_Bag>(Item);
				Bag.Container.Layout = EQMContainerLayout::Grid;
				Bag.Container.Columns = 4;
				Bag.Container.Rows = 4;
				Bag.bAllowNestedBags = true;
			});
			Add(TEXT("Backpack"), 1, 1.f, FIntPoint(2, 3), [&](UQMItemDefinition& Item)
			{
				Equippable(Item, QMTags::Slot_Back);
				FQMCapacityModifier& Bonus = FQMTestWorld::AddFragment<UQMFragment_CapacityBonus>(Item).Bonuses.AddDefaulted_GetRef();
				Bonus.BonusSlots = 6;
				Bonus.BonusCarryWeight = 20.f;
			});
			Add(TEXT("Fish"), 5, 0.4f, FIntPoint(2, 1), [](UQMItemDefinition& Item) { FQMTestWorld::AddFragment<UQMFragment_Perishable>(Item).ShelfLife = 100000.f; });
			Add(TEXT("Ducat"), 200, 0.01f, FIntPoint(1, 1), [](UQMItemDefinition& Item) { FQMTestWorld::AddFragment<UQMFragment_Currency>(Item).CurrencyName = TEXT("QMFuzz"); });
		}

		TArray<UQMItemDefinition*> All;
	};

	struct FQMFuzzer
	{
		FQMFuzzer(FAutomationTestBase& InTest, FQMTestWorld& InWorld, const FQMAssortment& InItems, int32 InSeed)
			: Test(InTest), World(InWorld), Items(InItems), Random(InSeed), Seed(InSeed)
		{
			FQMInventoryLayout Player = FQMInventoryLayout::MakePlayerDefault(20);
			Player.MaxCarryWeight = 80.f;
			Inventories.Add(World.SpawnPlayer(FVector::ZeroVector, &Player));

			FQMInventoryLayout Grid;
			Grid.Containers.Add(FQMContainerConfig::MakeGrid(QMTags::Container_Main, FText::GetEmpty(), 8, 6));
			Grid.Containers[0].MaxWeight = 60.f;
			Inventories.Add(World.SpawnInventory(Grid, FVector(100.0, 0.0, 0.0)));

			FQMInventoryLayout List;
			List.Containers.Add(FQMContainerConfig::MakeList(QMTags::Container_Main, FText::GetEmpty(), 12));
			List.Containers[0].MaxVolume = 50.f;
			Inventories.Add(World.SpawnInventory(List, FVector(0.0, 100.0, 0.0)));
			Inventories.Add(World.SpawnStorage(5, FVector(100.0, 100.0, 0.0)));
			for (UQMInventoryComponent* Inventory : Inventories)
			{
				Listeners.Add(UQMTestListener::Create(*Inventory));
			}
		}

		UQMInventoryComponent& PickInventory() { return *Inventories[Random.RandHelper(Inventories.Num())]; }
		UQMItemDefinition* PickItem() { return Items.All[Random.RandHelper(Items.All.Num())]; }

		FGuid PickEntry(const UQMInventoryComponent& Inventory)
		{
			return Inventory.IsEmpty() ? FGuid() : Inventory.GetEntries()[Random.RandHelper(Inventory.GetEntries().Num())].Item.Id;
		}

		FQMContainerId PickContainer(const UQMInventoryComponent& Inventory)
		{
			TArray<FQMContainerId> Containers;
			for (const FQMContainerConfig& Config : Inventory.GetLayout().Containers)
			{
				Containers.Add(FQMContainerId(Config.Tag));
			}
			for (const FQMInventoryEntry& Entry : Inventory.GetEntries())
			{
				Containers.Append(Inventory.GetContainersOfItem(Entry.Item.Id));
			}
			return Containers[Random.RandHelper(Containers.Num())];
		}

		FQMSlotRef PickSlot(const UQMInventoryComponent& Inventory)
		{
			const FQMContainerId Container = PickContainer(Inventory);
			return FQMSlotRef(Container, Random.RandRange(-1, FMath::Clamp(Inventory.GetSlotCount(Container), 1, 60)));
		}

		TMap<const UQMItemDefinition*, int32> CountEverything() const
		{
			TMap<const UQMItemDefinition*, int32> Result;
			for (const UQMInventoryComponent* Inventory : Inventories)
			{
				for (const FQMInventoryEntry& Entry : Inventory->GetEntries())
				{
					Result.FindOrAdd(Entry.Item.Definition) += Entry.Item.Quantity;
				}
			}
			return Result;
		}

		FString DescribeEverything() const
		{
			FString Result;
			for (const UQMInventoryComponent* Inventory : Inventories)
			{
				Result += FQMTestWorld::Describe(*Inventory) + TEXT("\n--\n");
			}
			return Result;
		}

		/** One random operation that must not change the total amount of anything. */
		FQMOperationResult Rearrange(FString& OutName, bool bAllowCapacityChanges = true)
		{
			UQMInventoryComponent& Source = PickInventory();
			UQMInventoryComponent& Target = PickInventory();
			const FGuid Item = PickEntry(Source);
			const FQMInventoryEntry* Entry = Source.FindEntry(Item);
			const int32 Quantity = Entry && Random.FRand() < 0.4f ? Random.RandRange(1, Entry->Item.Quantity + 1) : 0;
			switch (Random.RandHelper(bAllowCapacityChanges ? 14 : 13))
			{
			case 0:
			case 1:
			case 2:
			case 3:
			{
				OutName = TEXT("Move");
				const FQMSlotRef Slot = PickSlot(Target);
				const int32 Rotation = Random.RandRange(-1, 3);
				const EQMResult Preview = Target.PreviewMove(&Source, Item, Slot, Quantity, Rotation);
				const FQMOperationResult Result = Source.MoveItem(Item, &Target, Slot, Quantity, Rotation);
				const bool bExpected = Preview == EQMResult::Success || Preview == EQMResult::Partial;
				if (bExpected != Result.Succeeded())
				{
					Test.AddError(FString::Printf(TEXT("The preview promised %s, but the move returned %s for %s to %s"), *UEnum::GetValueAsString(Preview), *UEnum::GetValueAsString(Result.Code),
						*GetNameSafe(Entry ? Entry->Item.Definition : nullptr), *Slot.ToString()));
				}
				return Result;
			}
			case 4:
				OutName = TEXT("Transfer");
				return Source.TransferItem(Item, &Target, Quantity);
			case 5:
				OutName = TEXT("Transfer into container");
				return Source.TransferItem(Item, &Target, Quantity, PickContainer(Target));
			case 6:
				OutName = TEXT("Swap");
				return Source.SwapItems(Item, &Target, PickEntry(Target));
			case 7:
				OutName = TEXT("Split");
				return Source.SplitStack(Item, Quantity);
			case 8:
				OutName = TEXT("Sort");
				return Source.SortContainer(PickContainer(Source), static_cast<EQMSortMode>(Random.RandHelper(8)), Random.FRand() < 0.5f);
			case 9:
				OutName = TEXT("Consolidate");
				return Source.ConsolidateStacks(PickContainer(Source));
			case 10:
				OutName = TEXT("Equip");
				return Random.FRand() < 0.5f ? Source.EquipItem(Item) : Source.UnequipItem(Item);
			case 11:
				OutName = TEXT("Exchange");
				return UQMInventoryComponent::ExchangeItems(&Source, { FQMItemSelection(Item, Quantity) }, &Target, { FQMItemSelection(PickEntry(Target), 0) });
			case 12:
				OutName = TEXT("Store matching");
				return Source.StoreMatchingItems(&Target);
			default:
				OutName = TEXT("Capacity");
				if (Random.FRand() < 0.5f)
				{
					FQMCapacityModifier Modifier;
					Modifier.Source = TEXT("Fuzz");
					Modifier.BonusSlots = Random.RandRange(-4, 4);
					Modifier.BonusRows = Random.RandRange(-2, 2);
					Source.SetCapacityModifier(Modifier);
				}
				else
				{
					Source.RemoveCapacityModifiers(TEXT("Fuzz"));
				}
				return FQMOperationResult(EQMResult::Success);
			}
		}

		void Run(int32 Steps)
		{
			TMap<const UQMItemDefinition*, int32> Totals;
			for (int32 Step = 0; Step < Steps && !Test.HasAnyErrors(); ++Step)
			{
				FString Name;
				const float Choice = Random.FRand();
				if (Choice < 0.12f)
				{
					Name = TEXT("Add");
					UQMInventoryComponent& Inventory = PickInventory();
					UQMItemDefinition* Item = PickItem();
					const int32 Quantity = Random.RandRange(1, 60);
					const int32 Space = Inventory.GetSpaceFor(Item, Quantity);
					const FQMOperationResult Result = Inventory.AddItem(Item, Quantity);
					Totals.FindOrAdd(Item) += Result.Processed;
					if (Space != Result.Processed)
					{
						Test.AddError(FString::Printf(TEXT("There was said to be space for %d of %d %s, but %d were added"), Space, Quantity, *Item->GetName(), Result.Processed));
					}
				}
				else if (Choice < 0.2f)
				{
					Name = TEXT("Remove");
					UQMInventoryComponent& Inventory = PickInventory();
					const FGuid Item = PickEntry(Inventory);
					const TMap<const UQMItemDefinition*, int32> Before = CountEverything();
					Inventory.RemoveItem(Item, Random.FRand() < 0.5f ? 0 : Random.RandRange(1, 10));
					// Removing a bag removes its contents, so the new totals are taken over as they are.
					Totals = CountEverything();
					for (const TPair<const UQMItemDefinition*, int32>& Pair : Totals)
					{
						if (Pair.Value > Before.FindRef(Pair.Key))
						{
							Test.AddError(FString::Printf(TEXT("Removing something created %s"), *Pair.Key->GetName()));
						}
					}
				}
				else if (Choice < 0.25f)
				{
					Name = TEXT("Rollback");
					const FString Before = DescribeEverything();
					{
						FQMInventoryTransaction Transaction({ Inventories[0], Inventories[1], Inventories[2], Inventories[3] });
						for (int32 Inner = Random.RandRange(1, 6); Inner > 0; --Inner)
						{
							// Transactions are about items. They do not cover the settings of an inventory.
							FString InnerName;
							Rearrange(InnerName, false);
							PickInventory().AddItem(PickItem(), Random.RandRange(1, 30));
							UQMInventoryComponent& Inventory = PickInventory();
							Inventory.RemoveItem(PickEntry(Inventory));
						}
					}
					if (DescribeEverything() != Before)
					{
						Test.AddError(TEXT("The rollback did not restore everything"));
					}
				}
				else if (Choice < 0.28f)
				{
					Name = TEXT("Save and load");
					UQMInventoryComponent& Inventory = PickInventory();
					const FString Before = FQMTestWorld::Describe(Inventory);
					const FQMInventorySaveData Data = Inventory.SaveToData();
					Inventory.LoadFromData(Data);
					if (FQMTestWorld::Describe(Inventory) != Before)
					{
						Test.AddError(TEXT("Loading did not restore everything"));
					}
				}
				else
				{
					const FString Before = DescribeEverything();
					const FQMOperationResult Result = Rearrange(Name);
					if (!Result.Succeeded() && DescribeEverything() != Before)
					{
						Test.AddError(FString::Printf(TEXT("%s changed something although it returned %s"), *Name, *UEnum::GetValueAsString(Result.Code)));
					}
				}

				const TMap<const UQMItemDefinition*, int32> Counted = CountEverything();
				for (const UQMItemDefinition* Item : Items.All)
				{
					if (Counted.FindRef(Item) != Totals.FindRef(Item))
					{
						Test.AddError(FString::Printf(TEXT("%s changed the amount of %s from %d to %d"), *Name, *Item->GetName(), Totals.FindRef(Item), Counted.FindRef(Item)));
					}
				}
				for (int32 Index = 0; Index < Inventories.Num(); ++Index)
				{
					World.Verify(*Inventories[Index], FString::Printf(TEXT("Seed %d, step %d, %s, inventory %d:"), Seed, Step, *Name, Index));
				}
				Succeeded.FindOrAdd(Name)++;
			}
		}

		FAutomationTestBase& Test;
		FQMTestWorld& World;
		const FQMAssortment& Items;
		FRandomStream Random;
		int32 Seed;
		TArray<UQMInventoryComponent*> Inventories;
		TArray<UQMTestListener*> Listeners;
		TMap<FString, int32> Succeeded;
	};
}

QM_TEST(FQMRandomOperationsTest, "Robustness.RandomOperations")
{
	// Random but repeatable. Every step is followed by a complete check of all inventories.
	// More can be tried with the command line arguments -QMFirstSeed= and -QMSeeds=.
	int32 FirstSeed = 1;
	int32 Seeds = 12;
	FParse::Value(FCommandLine::Get(), TEXT("QMFirstSeed="), FirstSeed);
	FParse::Value(FCommandLine::Get(), TEXT("QMSeeds="), Seeds);
	for (int32 Seed = FirstSeed; Seed < FirstSeed + Seeds && !HasAnyErrors(); ++Seed)
	{
		FQMTestWorld World(*this);
		const FQMAssortment Items(World);
		FQMFuzzer Fuzzer(*this, World, Items, Seed);
		Fuzzer.Run(1500);
		if (Seed == 1)
		{
			TestTrue(TEXT("Every kind of operation was tried"), Fuzzer.Succeeded.Num() >= 14);
		}
	}
	return true;
}

QM_TEST(FQMHostileRequestTest, "Robustness.HostileRequests")
{
	FQMTestWorld World(*this);
	const FQMAssortment Items(World);
	UQMInventoryComponent* Hacker = World.SpawnPlayer(FVector::ZeroVector);
	UQMInventoryComponent* Victim = World.SpawnPlayer(FVector(100.0, 0.0, 0.0));
	UQMInventoryComponent* Chest = World.SpawnStorage(10, FVector(100.0, 100.0, 0.0));
	UQMInventoryComponent* Remote = World.SpawnStorage(10, FVector(90000.0, 0.0, 0.0));
	for (UQMItemDefinition* Item : Items.All)
	{
		for (UQMInventoryComponent* Inventory : { Victim, Remote })
		{
			Inventory->AddItem(Item, 3);
		}
		Hacker->AddItem(Item, 2);
	}
	Chest->bLocked = true;
	Chest->AddItem(Items.All[0], 40);
	const FString VictimBefore = FQMTestWorld::Describe(*Victim);
	const FString ChestBefore = FQMTestWorld::Describe(*Chest);
	const FString RemoteBefore = FQMTestWorld::Describe(*Remote);

	const auto CountOwned = [&World, Hacker](const UQMItemDefinition* Item)
	{
		int32 Units = Hacker->CountItem(Item);
		for (const AQMWorldItem* WorldItem : UQMWorldSubsystem::Get(&World.GetWorld())->GetWorldItems())
		{
			Units += IsValid(WorldItem) ? WorldItem->GetInventory()->CountItem(Item) : 0;
		}
		return Units;
	};
	TMap<const UQMItemDefinition*, int32> Owned;
	for (const UQMItemDefinition* Item : Items.All)
	{
		Owned.Add(Item, CountOwned(Item));
	}

	FRandomStream Random(99);
	UQMInventoryComponent* const Inventories[] = { nullptr, Hacker, Victim, Chest, Remote };
	const int32 Numbers[] = { 0, 1, 2, 5, -1, -100, MAX_int32, MIN_int32, 10000 };
	const auto PickNumber = [&Random, &Numbers]() { return Numbers[Random.RandHelper(UE_ARRAY_COUNT(Numbers))]; };
	const auto PickId = [&Random, &Inventories]()
	{
		const UQMInventoryComponent* Inventory = Inventories[Random.RandRange(1, 4)];
		return Random.FRand() < 0.1f || Inventory->IsEmpty() ? FGuid::NewGuid() : Inventory->GetEntries()[Random.RandHelper(Inventory->GetEntries().Num())].Item.Id;
	};
	const FGameplayTag Tags[] = { QMTags::Container_Main, QMTags::Container_Equipment, QMTags::Container_Overflow, QMTags::Container_Wallet, FGameplayTag() };
	for (int32 Round = 0; Round < 6000; ++Round)
	{
		FQMRequest Request(static_cast<EQMRequestType>(Random.RandHelper(static_cast<int32>(EQMRequestType::TradeCancel) + 1)));
		Request.Source = Inventories[Random.RandHelper(5)];
		Request.Target = Inventories[Random.RandHelper(5)];
		UObject* const Subjects[] = { nullptr, Victim, Victim->GetOwner(), Chest->GetOwner(), Remote->GetOwner(), Remote, Items.All[0], &World.GetWorld() };
		Request.Subject = Subjects[Random.RandHelper(UE_ARRAY_COUNT(Subjects))];
		Request.Asset = Random.FRand() < 0.5f ? Items.All[Random.RandHelper(Items.All.Num())] : nullptr;
		Request.ItemId = PickId();
		Request.OtherItemId = PickId();
		Request.Slot = FQMSlotRef(FQMContainerId(Tags[Random.RandHelper(UE_ARRAY_COUNT(Tags))], Random.FRand() < 0.2f ? PickId() : FGuid()), PickNumber());
		Request.Quantity = PickNumber();
		Request.Parameter = PickNumber();
		Request.Rotation = static_cast<int8>(PickNumber());
		Request.Price = PickNumber();
		Request.Text = Random.FRand() < 0.1f ? FString::ChrN(5000, TEXT('x')) : TEXT("Name");
		Hacker->SubmitRequest(Request);
		if (Round % 20 == 0)
		{
			// Lets the request limit recover.
			World.Advance(1.f, 0.5f);
		}
		if (!World.Verify(*Hacker, FString::Printf(TEXT("Round %d, request %d:"), Round, static_cast<int32>(Request.Type))))
		{
			break;
		}
		for (const UQMItemDefinition* Item : Items.All)
		{
			const int32 Now = CountOwned(Item);
			if (Now > Owned[Item])
			{
				AddError(FString::Printf(TEXT("Round %d: request %d created %s"), Round, static_cast<int32>(Request.Type), *Item->GetName()));
			}
			Owned[Item] = Now;
		}
		if (HasAnyErrors())
		{
			break;
		}
	}
	TestEqual(TEXT("The other player still has everything"), FQMTestWorld::Describe(*Victim), VictimBefore);
	TestEqual(TEXT("The locked chest is untouched"), FQMTestWorld::Describe(*Chest), ChestBefore);
	TestEqual(TEXT("So is the one far away"), FQMTestWorld::Describe(*Remote), RemoteBefore);
	return true;
}
