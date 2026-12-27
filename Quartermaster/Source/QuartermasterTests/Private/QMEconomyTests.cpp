// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Crafting/QMCraftingComponent.h"
#include "Crafting/QMRecipe.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Items/QMItemCondition.h"
#include "Loot/QMLootTable.h"
#include "QMTestListener.h"
#include "QMTestWorld.h"
#include "Trade/QMCurrency.h"
#include "Trade/QMTradeSession.h"
#include "Trade/QMVendorComponent.h"
#include "UObject/Package.h"
#include "World/QMInteractable.h"
#include "World/QMWorldSubsystem.h"

namespace
{
	const FName TestCurrency = TEXT("QMTestMoney");

	UQMItemDefinition* MakeCoin(FQMTestWorld& World, const TCHAR* Name, int32 UnitValue)
	{
		return World.MakeItem(Name, 500, [UnitValue](UQMItemDefinition& Item)
		{
			UQMFragment_Currency& Currency = FQMTestWorld::AddFragment<UQMFragment_Currency>(Item);
			Currency.CurrencyName = TestCurrency;
			Currency.UnitValue = UnitValue;
			Item.Weight = 0.01f;
		});
	}

	int64 GetMoney(const UQMInventoryComponent* Inventory)
	{
		return QMCurrency::Count(*Inventory, TestCurrency);
	}
}

QM_TEST(FQMCurrencyTest, "Economy.Currency")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Copper = MakeCoin(World, TEXT("Copper"), 1);
	UQMItemDefinition* Silver = MakeCoin(World, TEXT("Silver"), 100);
	UQMItemDefinition* Gold = MakeCoin(World, TEXT("Gold"), 10000);
	UQMInventoryComponent* Player = World.SpawnPlayer();

	TestEqual(TEXT("Giving"), QMCurrency::Give(*Player, 12345, TestCurrency), EQMResult::Success);
	TestEqual(TEXT("Worth"), GetMoney(Player), static_cast<int64>(12345));
	TestTrue(TEXT("As few coins as possible"), Player->CountItem(Gold) == 1 && Player->CountItem(Silver) == 23 && Player->CountItem(Copper) == 45);
	TestEqual(TEXT("In the wallet"), Player->GetItemsInContainer(FQMContainerId(QMTags::Container_Wallet)).Num(), 3);
	TestEqual(TEXT("Paying with change"), QMCurrency::Pay(*Player, 9999, TestCurrency), EQMResult::Success);
	TestEqual(TEXT("Left"), GetMoney(Player), static_cast<int64>(2346));
	TestEqual(TEXT("Paying too much"), QMCurrency::Pay(*Player, 2347, TestCurrency), EQMResult::NotEnoughMoney);
	TestEqual(TEXT("Nothing was taken"), GetMoney(Player), static_cast<int64>(2346));
	TestEqual(TEXT("Paying everything"), QMCurrency::Pay(*Player, 2346, TestCurrency), EQMResult::Success);
	TestTrue(TEXT("Broke"), Player->IsEmpty());

	// Change needs space. If there is none, nothing happens.
	UQMInventoryComponent* Purse = World.SpawnStorage(1);
	Purse->AddItem(Gold, 2);
	TestEqual(TEXT("No room for the change"), QMCurrency::Pay(*Purse, 1, TestCurrency), EQMResult::NoSpace);
	TestEqual(TEXT("Still two gold"), Purse->CountItem(Gold), 2);

	// Any amount can be paid with any mixture of coins.
	FRandomStream Random(7);
	for (int32 Round = 0; Round < 300; ++Round)
	{
		const int64 Before = GetMoney(Player);
		const int64 Amount = Random.RandRange(0, 30000);
		if (Random.FRand() < 0.5f)
		{
			QMCurrency::Give(*Player, Amount, TestCurrency);
			TestEqual(TEXT("Random income"), GetMoney(Player), Before + Amount);
		}
		else
		{
			const bool bPaid = QMCurrency::Pay(*Player, Amount, TestCurrency) == EQMResult::Success;
			TestEqual(TEXT("Paid if there was enough"), bPaid, Before >= Amount);
			TestEqual(TEXT("Random expense"), GetMoney(Player), bPaid ? Before - Amount : Before);
		}
	}
	World.Verify(*Player);
	return true;
}

QM_TEST(FQMVendorTest, "Economy.Vendors")
{
	FQMTestWorld World(*this);
	MakeCoin(World, TEXT("Copper"), 1);
	MakeCoin(World, TEXT("Silver"), 100);
	UQMItemDefinition* Potion = World.MakeItem(TEXT("Potion"), 10, [](UQMItemDefinition& Item) { Item.BaseValue = 50; });
	UQMItemDefinition* Sword = World.MakeItem(TEXT("Sword"), 1, [](UQMItemDefinition& Item) { Item.BaseValue = 200; });
	UQMItemDefinition* Heirloom = World.MakeItem(TEXT("Heirloom"), 1, [](UQMItemDefinition& Item) { Item.BaseValue = 200; Item.bCanSell = false; });
	UQMInventoryComponent* Player = World.SpawnPlayer();
	UQMTestListener* Events = UQMTestListener::Create(*Player);

	AActor* Merchant = World.SpawnActor(FVector(100.0, 0.0, 0.0));
	UQMVendorComponent* Shop = NewObject<UQMVendorComponent>(Merchant);
	Shop->Currency = TestCurrency;
	Shop->DeliveryInterval = 60.f;
	Shop->BuybackSlots = 2;
	FQMVendorGood& PotionGood = Shop->Goods.AddDefaulted_GetRef();
	PotionGood.Item = Potion;
	PotionGood.bUnlimited = true;
	FQMVendorGood& SwordGood = Shop->Goods.AddDefaulted_GetRef();
	SwordGood.Item = Sword;
	SwordGood.Quantity = 2;
	SwordGood.FixedPrice = 300;
	Shop->RegisterComponent();
	QMCurrency::Give(*Player, 1000, TestCurrency);

	TestEqual(TEXT("Two things are for sale"), Shop->GetItemsForSale().Num(), 3);
	const auto FindForSale = [Shop](const UQMItemDefinition* Item)
	{
		for (const FQMInventoryEntry& Entry : Shop->GetItemsForSale())
		{
			if (Entry.Item.Definition == Item)
			{
				return Entry.Item;
			}
		}
		return FQMItemInstance();
	};

	const FGuid PotionId = FindForSale(Potion).Id;
	Player->RequestBuy(Shop, PotionId, 1);
	TestFalse(TEXT("Buying without talking to the merchant"), Events->LastResult.Succeeded());
	Player->RequestInteract(Merchant);
	World.Expect(TEXT("Talking to the merchant"), Events->LastResult, EQMResult::Success);
	Player->RequestBuy(Shop, PotionId, 3, 150);
	World.Expect(TEXT("Three potions"), Events->LastResult, EQMResult::Success, 3);
	TestEqual(TEXT("Paid"), GetMoney(Player), static_cast<int64>(850));
	TestTrue(TEXT("They never run out"), FindForSale(Potion).IsValid());

	Shop->Markup = 2.f;
	Player->RequestBuy(Shop, PotionId, 1, 50);
	TestFalse(TEXT("The price went up in the meantime"), Events->LastResult.Succeeded());
	TestEqual(TEXT("Not charged"), GetMoney(Player), static_cast<int64>(850));
	Shop->Markup = 1.f;

	Player->RequestBuy(Shop, FindForSale(Sword).Id);
	Player->RequestBuy(Shop, FindForSale(Sword).Id);
	TestEqual(TEXT("Two swords"), Player->CountItem(Sword), 2);
	TestFalse(TEXT("Sold out"), FindForSale(Sword).IsValid());
	TestEqual(TEXT("Fixed price"), GetMoney(Player), static_cast<int64>(250));

	// Selling, and changing one's mind.
	const FGuid SwordId = FQMTestWorld::FindId(*Player, Sword);
	Player->SetItemFlag(SwordId, EQMItemFlags::Favorite, true);
	TestEqual(TEXT("Offer"), Shop->GetSellPrice(Player->FindEntry(SwordId)->Item, Player), static_cast<int64>(50));
	Player->RequestSell(Shop, SwordId);
	World.Expect(TEXT("Selling"), Events->LastResult, EQMResult::Success, 1);
	TestEqual(TEXT("Earned"), GetMoney(Player), static_cast<int64>(300));
	TestEqual(TEXT("Can be bought back"), Shop->GetBuybackItems(Player).Num(), 1);
	Player->RequestBuyBack(Shop, SwordId);
	World.Expect(TEXT("Buying back"), Events->LastResult, EQMResult::Success);
	TestTrue(TEXT("The same sword for the same price"), Player->FindEntry(SwordId) && GetMoney(Player) == 250);

	Player->AddItem(Heirloom, 1);
	Player->RequestSell(Shop, FQMTestWorld::FindId(*Player, Heirloom));
	TestFalse(TEXT("Not for sale"), Events->LastResult.Succeeded());
	Player->SetItemFlag(SwordId, EQMItemFlags::Junk, true);
	Player->RequestSellJunk(Shop);
	World.Expect(TEXT("Selling junk"), Events->LastResult, EQMResult::Success, 1);
	TestTrue(TEXT("Only the junk was sold"), Player->CountItem(Sword) == 1 && Player->HasItem(Heirloom) && Player->CountItem(Potion) == 3);

	// Trading back and forth must never make money.
	FRandomStream Random(3);
	Shop->SupplyEffect = 0.5f;
	Player->ConsumeItem(Potion, 3);
	Shop->Restock();
	int64 Wealth = GetMoney(Player);
	for (int32 Round = 0; Round < 200; ++Round)
	{
		const int32 Amount = Random.RandRange(1, 4);
		if (Random.FRand() < 0.6f)
		{
			Shop->Buy(Player, FindForSale(Potion).Id, Amount);
		}
		else if (Player->HasItem(Potion))
		{
			Shop->Sell(Player, FQMTestWorld::FindId(*Player, Potion), Amount);
		}
		if (!Player->HasItem(Potion))
		{
			TestTrue(TEXT("No profit"), GetMoney(Player) <= Wealth);
			Wealth = GetMoney(Player);
		}
	}
	Shop->SupplyEffect = 0.f;

	World.Advance(61.f, 0.5f);
	TestTrue(TEXT("New delivery"), FindForSale(Sword).IsValid());
	TestEqual(TEXT("Nothing to buy back after a delivery"), Shop->GetBuybackItems(Player).Num() > 2, false);

	// A merchant with little money cannot buy everything.
	Shop->bLimitedMoney = true;
	Shop->StartingMoney = 30;
	Shop->Restock();
	TestEqual(TEXT("Till"), Shop->GetMoney(), static_cast<int64>(30));
	Player->RequestInteract(Merchant);
	Player->RequestSell(Shop, FQMTestWorld::FindId(*Player, Sword));
	World.Expect(TEXT("The merchant cannot afford it"), Events->LastResult, EQMResult::NotEnoughMoney);
	World.Verify(*Player);
	World.Verify(*Shop->GetStock());
	return true;
}

QM_TEST(FQMTradeTest, "Economy.Trading")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Sword = World.MakeItem(TEXT("Sword"));
	UQMItemDefinition* Gem = World.MakeItem(TEXT("Gem"), 20);
	UQMItemDefinition* Oath = World.MakeItem(TEXT("Oath"), 1, [](UQMItemDefinition& Item) { Item.bCanTrade = false; });
	UQMInventoryComponent* Anna = World.SpawnPlayer();
	UQMInventoryComponent* Ben = World.SpawnPlayer(FVector(150.0, 0.0, 0.0));
	UQMTestListener* AnnaEvents = UQMTestListener::Create(*Anna);
	UQMTestListener* BenEvents = UQMTestListener::Create(*Ben);
	Anna->AddItem(Sword, 1);
	Anna->AddItem(Oath, 1);
	Ben->AddItem(Gem, 15);
	const FGuid SwordId = FQMTestWorld::FindId(*Anna, Sword);
	const FGuid GemId = FQMTestWorld::FindId(*Ben, Gem);

	Anna->RequestTrade(Ben);
	World.Expect(TEXT("Inviting"), AnnaEvents->LastResult, EQMResult::Success);
	AQMTradeSession* Trade = Anna->GetActiveTrade();
	if (!TestNotNull(TEXT("There is a trade"), Trade))
	{
		return false;
	}
	TestTrue(TEXT("Ben has to answer"), Trade->IsWaitingFor(Ben) && !Trade->IsWaitingFor(Anna));
	Anna->RequestOfferItem(Trade, SwordId);
	TestFalse(TEXT("Nothing can be offered yet"), AnnaEvents->LastResult.Succeeded());
	Ben->RequestAnswerTrade(Trade, true);
	TestEqual(TEXT("Active"), Trade->GetState(), EQMTradeState::Active);

	Anna->RequestOfferItem(Trade, SwordId);
	World.Expect(TEXT("Offering the sword"), AnnaEvents->LastResult, EQMResult::Success);
	Anna->RequestOfferItem(Trade, FQMTestWorld::FindId(*Anna, Oath));
	TestFalse(TEXT("Untradable"), AnnaEvents->LastResult.Succeeded());
	Anna->RequestDrop(SwordId);
	World.Expect(TEXT("An offered item cannot be dropped"), AnnaEvents->LastResult, EQMResult::ItemLocked);
	Ben->RequestOfferItem(Trade, GemId, 5);
	Anna->RequestAcceptTrade(Trade);
	TestTrue(TEXT("Anna agrees"), Trade->FindSide(Anna)->bAccepted);

	// Ben quickly changes his offer. Anna has not agreed to that.
	Ben->RequestWithdrawOffer(Trade, GemId);
	TestFalse(TEXT("The agreement is void"), Trade->FindSide(Anna)->bAccepted);
	FQMRequest Stale(EQMRequestType::TradeAccept);
	Stale.Subject = Trade;
	Stale.Quantity = 1;
	Stale.Parameter = Trade->GetRevision() - 1;
	Anna->SubmitRequest(Stale);
	TestFalse(TEXT("Agreeing to an old offer does not count"), AnnaEvents->LastResult.Succeeded() && Trade->FindSide(Anna)->bAccepted);

	Ben->RequestOfferItem(Trade, GemId, 12);
	Ben->RequestAcceptTrade(Trade);
	Anna->RequestAcceptTrade(Trade);
	TestTrue(TEXT("Everything changed hands"), Ben->HasItem(Sword) && Anna->CountItem(Gem) == 12 && Ben->CountItem(Gem) == 3 && !Anna->HasItem(Sword));
	TestNull(TEXT("The trade is over"), Anna->GetActiveTrade());
	TestFalse(TEXT("Nothing stays reserved"), Ben->FindEntry(GemId)->Item.HasFlag(EQMItemFlags::Reserved) || Ben->FindEntry(SwordId)->Item.HasFlag(EQMItemFlags::Reserved));

	// Walking away cancels a trade and returns everything.
	Ben->RequestTrade(Anna);
	Trade = Ben->GetActiveTrade();
	Anna->RequestAnswerTrade(Trade, true);
	Ben->RequestOfferItem(Trade, SwordId);
	Ben->GetOwner()->SetActorLocation(FVector(5000.0, 0.0, 0.0));
	World.Advance(1.f);
	TestNull(TEXT("Cancelled"), Ben->GetActiveTrade());
	TestTrue(TEXT("The sword is free again"), Ben->FindEntry(SwordId) && !Ben->FindEntry(SwordId)->Item.HasFlag(EQMItemFlags::Reserved));
	Ben->RequestTrade(Anna);
	World.Expect(TEXT("Too far away"), BenEvents->LastResult, EQMResult::OutOfRange);

	// Declining.
	Ben->GetOwner()->SetActorLocation(FVector(150.0, 0.0, 0.0));
	Ben->RequestTrade(Anna);
	Anna->RequestAnswerTrade(Ben->GetActiveTrade(), false);
	TestTrue(TEXT("Declined"), !Ben->GetActiveTrade() && !Anna->GetActiveTrade());

	// If one side has no room, nothing happens at all.
	Anna->AddItem(Sword, 1000);
	Ben->RequestTrade(Anna);
	Trade = Ben->GetActiveTrade();
	Anna->RequestAnswerTrade(Trade, true);
	Ben->RequestOfferItem(Trade, SwordId);
	Ben->RequestAcceptTrade(Trade);
	Anna->RequestAcceptTrade(Trade);
	TestTrue(TEXT("Ben keeps his sword"), Ben->FindEntry(SwordId) != nullptr);
	World.Verify(*Anna);
	World.Verify(*Ben);
	return true;
}

QM_TEST(FQMCraftingTest, "Economy.Crafting")
{
	FQMTestWorld World(*this);
	const FGameplayTag WoodTag = QMTags::Category_Material;
	UQMItemDefinition* Oak = World.MakeItem(TEXT("Oak"), 20, [&WoodTag](UQMItemDefinition& Item) { Item.Tags.AddTag(WoodTag); });
	UQMItemDefinition* Pine = World.MakeItem(TEXT("Pine"), 20, [&WoodTag](UQMItemDefinition& Item) { Item.Tags.AddTag(WoodTag); });
	UQMItemDefinition* Hammer = World.MakeItem(TEXT("Hammer"), 1, [](UQMItemDefinition& Item) { FQMTestWorld::AddFragment<UQMFragment_Durability>(Item).MaxDurability = 10.f; });
	UQMItemDefinition* Table = World.MakeItem(TEXT("Table"));
	UQMItemDefinition* Sawdust = World.MakeItem(TEXT("Sawdust"), 100);
	UQMRecipe* Recipe = NewObject<UQMRecipe>(GetTransientPackage(), TEXT("QMTestTable"));
	Recipe->AddToRoot();
	Recipe->CraftTime = 2.f;
	FQMIngredient& Wood = Recipe->Ingredients.AddDefaulted_GetRef();
	Wood.AnyItemWithTag = WoodTag;
	Wood.Quantity = 4;
	FQMIngredient& Tool = Recipe->Ingredients.AddDefaulted_GetRef();
	Tool.Item = Hammer;
	Tool.bIsTool = true;
	Tool.ToolWear = 1.f;
	Recipe->Results.AddDefaulted_GetRef().Item = Table;
	FQMRecipeResult& Waste = Recipe->Results.AddDefaulted_GetRef();
	Waste.Item = Sawdust;
	Waste.Quantity = 3;
	FQMRecipeResult& Never = Recipe->Results.AddDefaulted_GetRef();
	Never.Item = Oak;
	Never.Chance = 0.f;

	UQMInventoryComponent* Player = World.SpawnPlayer();
	UQMTestListener* Events = UQMTestListener::Create(*Player);
	const auto AddCrafting = [&World, Recipe](AActor& Actor, const TFunction<void(UQMCraftingComponent&)>& Configure)
	{
		UQMCraftingComponent* Crafting = NewObject<UQMCraftingComponent>(&Actor);
		Crafting->OnlyRecipes.Add(Recipe);
		Configure(*Crafting);
		Crafting->RegisterComponent();
		return Crafting;
	};
	UQMCraftingComponent* Hands = AddCrafting(*Player->GetOwner(), [](UQMCraftingComponent&) {});
	Player->AddItem(Oak, 5);
	Player->AddItem(Pine, 6);
	World.Expect(TEXT("Without a hammer"), Hands->CanCraft(Recipe, Player), EQMResult::NotEnoughItems);
	Player->AddItem(Hammer, 1);
	TestEqual(TEXT("Possible"), Hands->GetMaxCraftable(Recipe, Player), 2);

	Player->RequestCraft(Hands, Recipe, 2);
	World.Expect(TEXT("Ordering two tables"), Events->LastResult, EQMResult::Success);
	TestEqual(TEXT("The wood is taken at once"), Player->CountItem(Oak) + Player->CountItem(Pine), 3);
	World.Advance(1.f);
	TestTrue(TEXT("In progress"), Hands->GetJobs().Num() == 1 && Hands->GetJobProgress(Hands->GetJobs()[0].JobId) > 0.3f && !Player->HasItem(Table));
	World.Advance(1.5f);
	TestEqual(TEXT("The first table is done"), Player->CountItem(Table), 1);
	TestEqual(TEXT("By-products"), Player->CountItem(Sawdust), 3);
	TestNearlyEqual(TEXT("The hammer wears down"), Player->FindEntry(FQMTestWorld::FindId(*Player, Hammer))->Item.GetDurabilityFraction(), 0.8f, 0.11f);

	// Cancelling returns what has not been used yet.
	Player->RequestCancelCraft(Hands, Hands->GetJobs()[0].JobId);
	World.Expect(TEXT("Cancelling"), Events->LastResult, EQMResult::Success);
	TestEqual(TEXT("The wood for the second table is back"), Player->CountItem(Oak) + Player->CountItem(Pine), 7);
	World.Advance(3.f);
	TestEqual(TEXT("No second table"), Player->CountItem(Table), 1);

	// Stations.
	Recipe->Station = QMTags::Station_Workbench;
	World.Expect(TEXT("Listed explicitly, so it is possible anyway"), Hands->CanCraft(Recipe, Player), EQMResult::Success);
	Hands->OnlyRecipes.Reset();
	TestFalse(TEXT("Not by hand"), Hands->CanCraft(Recipe, Player).Succeeded());
	AActor* Bench = World.SpawnActor(FVector(100.0, 0.0, 0.0));
	UQMCraftingComponent* Workbench = AddCrafting(*Bench, [](UQMCraftingComponent& Crafting)
	{
		Crafting.Stations.AddTag(QMTags::Station_Workbench);
		Crafting.SpeedMultiplier = 4.f;
		Crafting.bUseNearbyContainers = true;
	});
	Player->RequestInteract(Bench);
	World.Expect(TEXT("Using the workbench"), Events->LastResult, EQMResult::Success);
	UQMInventoryComponent* Chest = World.SpawnStorage(5, FVector(100.0, 100.0, 0.0));
	Chest->AddItem(Oak, 5);
	TestEqual(TEXT("Wood from the chest counts"), Workbench->GetMaxCraftable(Recipe, Player), 3);
	Player->RequestCraft(Workbench, Recipe, 3);
	World.Expect(TEXT("Three tables"), Events->LastResult, EQMResult::Success);
	TestEqual(TEXT("All the wood is gone"), Player->CountItem(Oak) + Player->CountItem(Pine) + Chest->CountItem(Oak), 0);
	World.Advance(1.7f);
	TestEqual(TEXT("Four times as fast"), Player->CountItem(Table), 4);

	// Recipes that have to be learned.
	Recipe->bKnownFromStart = false;
	Player->AddItem(Oak, 4);
	World.Expect(TEXT("Unknown"), Workbench->CanCraft(Recipe, Player), EQMResult::RequirementsNotMet);
	TestTrue(TEXT("Learning"), Player->LearnRecipe(Recipe) && !Player->LearnRecipe(Recipe));
	World.Expect(TEXT("Known"), Workbench->CanCraft(Recipe, Player), EQMResult::Success);
	Recipe->RemoveFromRoot();
	World.Verify(*Player);
	return true;
}

QM_TEST(FQMLootTest, "Economy.Loot")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Bone = World.MakeItem(TEXT("Bone"), 10);
	UQMItemDefinition* Coin = World.MakeItem(TEXT("Penny"), 100);
	UQMItemDefinition* Crown = World.MakeItem(TEXT("Crown"));
	UQMItemDefinition* Permit = World.MakeItem(TEXT("Permit"));
	UQMLootTable* Inner = NewObject<UQMLootTable>();
	Inner->AddToRoot();
	FQMLootEntry& Pennies = Inner->Pools.AddDefaulted_GetRef().Entries.AddDefaulted_GetRef();
	Pennies.Item = Coin;
	Pennies.MinQuantity = 5;
	Pennies.MaxQuantity = 10;

	UQMLootTable* Table = NewObject<UQMLootTable>();
	Table->AddToRoot();
	FQMLootPool& Always = Table->Pools.AddDefaulted_GetRef();
	Always.bGiveAll = true;
	Always.Entries.AddDefaulted_GetRef().Item = Bone;
	Always.Entries.AddDefaulted_GetRef().Table = Inner;
	FQMLootPool& Rare = Table->Pools.AddDefaulted_GetRef();
	Rare.NothingWeight = 9.f;
	FQMLootEntry& CrownEntry = Rare.Entries.AddDefaulted_GetRef();
	CrownEntry.Item = Crown;
	CrownEntry.Weight = 1.f;
	CrownEntry.WeightPerLuck = 1.f;
	CrownEntry.MinLevel = 5;

	const auto CountIn = [](const TArray<FQMItemInstance>& Items, const UQMItemDefinition* Item)
	{
		int32 Units = 0;
		for (const FQMItemInstance& Instance : Items)
		{
			Units += Instance.Definition == Item ? Instance.Quantity : 0;
		}
		return Units;
	};
	int32 Crowns = 0;
	int32 LuckyCrowns = 0;
	int32 EarlyCrowns = 0;
	constexpr int32 Rolls = 4000;
	for (int32 Seed = 1; Seed <= Rolls; ++Seed)
	{
		const TArray<FQMItemInstance> Loot = Table->Roll(10, 0.f, Seed);
		if (CountIn(Loot, Bone) != 1 || CountIn(Loot, Coin) < 5 || CountIn(Loot, Coin) > 10)
		{
			AddError(FString::Printf(TEXT("Seed %d gave %d bones and %d pennies"), Seed, CountIn(Loot, Bone), CountIn(Loot, Coin)));
			break;
		}
		Crowns += CountIn(Loot, Crown);
		LuckyCrowns += CountIn(Table->Roll(10, 2.f, Seed), Crown);
		EarlyCrowns += CountIn(Table->Roll(1, 0.f, Seed), Crown);
	}
	TestNearlyEqual(TEXT("One in ten"), static_cast<float>(Crowns) / Rolls, 0.1f, 0.02f);
	TestNearlyEqual(TEXT("Luck: three in twelve"), static_cast<float>(LuckyCrowns) / Rolls, 0.25f, 0.03f);
	TestEqual(TEXT("Not before level 5"), EarlyCrowns, 0);

	const TArray<FQMItemInstance> First = Table->Roll(10, 0.f, 42);
	const TArray<FQMItemInstance> Second = Table->Roll(10, 0.f, 42);
	TestTrue(TEXT("The same seed gives the same loot"), First.Num() == Second.Num() && CountIn(First, Coin) == CountIn(Second, Coin) && CountIn(First, Crown) == CountIn(Second, Crown));

	// Drawing without duplicates, and only what the player qualifies for.
	FQMLootPool& Unique = Table->Pools.AddDefaulted_GetRef();
	Unique.MinRolls = Unique.MaxRolls = 5;
	Unique.bAllowDuplicates = false;
	FQMLootEntry& PermitEntry = Unique.Entries.AddDefaulted_GetRef();
	PermitEntry.Item = Permit;
	UQMCondition_HasItem* Condition = NewObject<UQMCondition_HasItem>(Table);
	Condition->Item = Bone;
	PermitEntry.Conditions.Add(Condition);
	UQMInventoryComponent* Player = World.SpawnPlayer();
	TestEqual(TEXT("The condition is not met"), CountIn(Table->Roll(1, 0.f, 1, Player), Permit), 0);
	Player->AddItem(Bone, 1);
	TestEqual(TEXT("Only once"), CountIn(Table->Roll(1, 0.f, 1, Player), Permit), 1);

	// A table that contains itself must not hang.
	Inner->Pools[0].Entries.AddDefaulted_GetRef().Table = Inner;
	Inner->Pools[0].bGiveAll = true;
	AddExpectedError(TEXT("nested"), EAutomationExpectedErrorFlags::Contains, 0);
	TestTrue(TEXT("Recursion ends"), Inner->Roll(1, 0.f, 1).Num() > 0);

	// Chests fill themselves, and again some time after they were emptied.
	Inner->Pools[0].Entries.RemoveAt(1);
	UQMInventoryComponent* Chest = World.AddInventory(*World.SpawnActor(), [Inner, Bone](UQMInventoryComponent& Inventory)
	{
		Inventory.StartingItems.Add(FQMItemQuantity(Bone, 3));
		Inventory.StartingLoot = Inner;
		Inventory.RefillTime = 10.f;
	});
	TestTrue(TEXT("The loot waits for somebody who opens the chest"), Chest->CountItem(Bone) == 3 && Chest->CountItem(Coin) == 0 && Chest->IsLootPending());
	TestTrue(TEXT("Opened"), Chest->OpenFor(Player).Succeeded());
	TestTrue(TEXT("Filled"), Chest->CountItem(Bone) == 3 && Chest->CountItem(Coin) >= 5 && !Chest->IsLootPending());
	const int32 Coins = Chest->CountItem(Coin);
	Chest->CloseFor(Player);
	Chest->OpenFor(Player);
	TestEqual(TEXT("Only rolled once"), Chest->CountItem(Coin), Coins);
	Chest->CloseFor(Player);
	Chest->ClearInventory();
	World.Advance(9.f, 0.25f);
	TestTrue(TEXT("Not yet"), Chest->IsEmpty());
	World.Advance(2.f, 0.25f);
	TestTrue(TEXT("Refilled"), Chest->CountItem(Bone) == 3 && Chest->IsLootPending());
	Chest->OpenFor(Player);
	TestTrue(TEXT("The loot as well"), Chest->CountItem(Coin) >= 5);
	Chest->CloseFor(Player);

	// The conditions of the player who opens the chest first count.
	const auto AddVault = [&World, Table](const FVector& Location, bool bRollWhenOpened)
	{
		return World.AddInventory(*World.SpawnActor(Location), [Table, bRollWhenOpened](UQMInventoryComponent& Inventory)
		{
			Inventory.StartingLoot = Table;
			Inventory.bRollLootWhenOpened = bRollWhenOpened;
		});
	};
	UQMInventoryComponent* Vault = AddVault(FVector::ZeroVector, true);
	UQMInventoryComponent* Stranger = World.SpawnPlayer();
	Vault->OpenFor(Stranger);
	TestTrue(TEXT("The stranger does not meet the condition"), Vault->CountItem(Permit) == 0 && !Vault->IsEmpty());
	Vault = AddVault(FVector::ZeroVector, true);
	Vault->OpenFor(Player);
	TestEqual(TEXT("The player meets the condition"), Vault->CountItem(Permit), 1);
	Vault = AddVault(FVector::ZeroVector, false);
	TestTrue(TEXT("Filled from the beginning"), !Vault->IsLootPending() && !Vault->IsEmpty());

	// Whoever saves the game does not lose the loot, and a chest that is smashed drops it.
	const FQMInventorySaveData Unopened = AddVault(FVector::ZeroVector, true)->SaveToData();
	Vault->LoadFromData(Unopened);
	TestTrue(TEXT("Still waiting after loading"), Vault->IsEmpty() && Vault->IsLootPending());
	const UQMWorldSubsystem* Subsystem = UQMWorldSubsystem::Get(Player);
	const int32 WorldItems = Subsystem->GetWorldItems().Num();
	Vault->GetOwner()->Destroy();
	TestTrue(TEXT("The loot lies on the ground"), Subsystem->GetWorldItems().Num() > WorldItems);

	// Nobody opens the inventory of a player, so the loot is there as soon as somebody plays the character.
	APawn* Newcomer = World.GetWorld().SpawnActor<APawn>();
	UQMInventoryComponent* Pockets = World.AddInventory(*Newcomer, [Table](UQMInventoryComponent& Inventory) { Inventory.StartingLoot = Table; });
	TestTrue(TEXT("Nobody is there yet"), Pockets->IsLootPending());
	World.GetWorld().SpawnActor<AQMTestController>()->Possess(Newcomer);
	TestTrue(TEXT("The player has the loot at once"), !Pockets->IsLootPending() && !Pockets->IsEmpty());
	Table->RemoveFromRoot();
	Inner->RemoveFromRoot();
	return true;
}
