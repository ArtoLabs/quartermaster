// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Trade/QMVendorComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemCondition.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "Loot/QMLootTable.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Trade/QMCurrency.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	/** Most units of an unlimited good that can be bought at once. */
	constexpr int32 MaxUnitsPerPurchase = 999;

	bool IsFilled(const UQMInventoryComponent& Inventory, const FGuid& ItemId)
	{
		return Inventory.GetEntries().ContainsByPredicate([&ItemId](const FQMInventoryEntry& Entry) { return Entry.Slot.Container.OwnerItem == ItemId; });
	}
}

UQMVendorComponent::UQMVendorComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UQMVendorComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQMVendorComponent, DisplayName);
	DOREPLIFETIME(UQMVendorComponent, bOpenForBusiness);
	DOREPLIFETIME(UQMVendorComponent, Goods);
	DOREPLIFETIME(UQMVendorComponent, Markup);
	DOREPLIFETIME(UQMVendorComponent, BuyRatio);
	DOREPLIFETIME(UQMVendorComponent, SupplyEffect);
	DOREPLIFETIME(UQMVendorComponent, bLimitedMoney);
	DOREPLIFETIME(UQMVendorComponent, bBuysItems);
	DOREPLIFETIME(UQMVendorComponent, BuysOnly);
	DOREPLIFETIME(UQMVendorComponent, Stock);
	DOREPLIFETIME(UQMVendorComponent, SoldItems);
}

void UQMVendorComponent::BeginPlay()
{
	Super::BeginPlay();
	AActor* Owner = GetOwner();
	if (!Owner->HasAuthority() || GetNetMode() == NM_Client)
	{
		OnRep_Vendor();
		return;
	}

	Stock = NewObject<UQMInventoryComponent>(Owner, FName(*(GetName() + TEXT("_Stock"))));
	Stock->Setup = EQMInventorySetup::Custom;

	FQMContainerConfig Shelf = FQMContainerConfig::MakeList(QMTags::Container_Main, LOCTEXT("ContainerShelf", "Goods"));
	Shelf.StackSizeMultiplier = 1000.f;
	Shelf.DecayRate = 0.f;
	FQMContainerConfig Till = FQMContainerConfig::MakeList(QMTags::Container_Wallet, LOCTEXT("ContainerTill", "Money"));
	Till.Accepts = FGameplayTagQuery::MakeQuery_MatchAnyTags(FGameplayTagContainer(QMTags::Category_Currency));
	Till.StackSizeOverride = MAX_int32;
	Till.AutoPlacePriority = 10;
	Till.bHiddenInUI = true;
	Stock->CustomLayout.Containers = { Shelf, Till };

	Stock->DisplayName = GetVendorName();
	Stock->bAllowDeposit = false;
	Stock->bAllowWithdraw = false;
	Stock->bCanBeOpenedWhileControlled = true;
	Stock->bAutoPickup = false;
	Stock->bShowEquipment = false;
	Stock->WhenOwnerDestroyed = EQMDestroyedPolicy::DestroyContents;
	Stock->ScreenSubject = this;
	Stock->RegisterComponent();
	Stock->OnInventoryChanged.AddUniqueDynamic(this, &UQMVendorComponent::HandleStockChanged);
	if (Stock->IsEmpty())
	{
		// Not restored from a save game.
		Restock();
	}
	if (DeliveryInterval > 0.f)
	{
		GetWorld()->GetTimerManager().SetTimer(DeliveryTimer, this, &UQMVendorComponent::Restock, DeliveryInterval, true);
	}
}

void UQMVendorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DeliveryTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void UQMVendorComponent::OnRep_Vendor()
{
	if (Stock)
	{
		Stock->OnInventoryChanged.AddUniqueDynamic(this, &UQMVendorComponent::HandleStockChanged);
	}
	OnVendorChanged.Broadcast(this);
}

void UQMVendorComponent::HandleStockChanged(UQMInventoryComponent* Inventory)
{
	OnVendorChanged.Broadcast(this);
}

void UQMVendorComponent::NotifyChanged()
{
	OnVendorChanged.Broadcast(this);
	if (GetNetMode() != NM_Standalone)
	{
		GetOwner()->ForceNetUpdate();
	}
}

// ------------------------------------------------------------------------------------------------------------------ Goods

void UQMVendorComponent::SetGoods(const TArray<FQMVendorGood>& NewGoods)
{
	Goods = NewGoods;
	if (Stock && Stock->HasInventoryAuthority())
	{
		Restock();
	}
}

void UQMVendorComponent::Restock()
{
	if (!Stock || !Stock->HasInventoryAuthority())
	{
		return;
	}
	const FQMContainerId Shelf(QMTags::Container_Main);
	FRandomStream Random(FMath::Rand());
	Stock->BeginChanges();

	// Clear out whatever does not belong to the regular goods, and too much of those that do.
	TMap<const UQMItemDefinition*, int32> InStock;
	for (const FQMInventoryEntry& Entry : Stock->GetItemsInContainer(Shelf))
	{
		const FQMVendorGood* Good = FindGood(Entry.Item.Definition);
		int32& Units = InStock.FindOrAdd(Entry.Item.Definition);
		const int32 Kept = Good && !Good->bUnlimited ? FMath::Clamp(Good->Quantity - Units, 0, Entry.Item.Quantity) : 0;
		Units += Kept;
		if (Kept < Entry.Item.Quantity)
		{
			Stock->RemoveItem(Entry.Item.Id, Entry.Item.Quantity - Kept);
		}
	}
	const auto Deliver = [this, &Shelf, &Random](const UQMItemDefinition& Item, int32 Quantity)
	{
		const int32 UnitsPerInstance = Item.GetMaxStackSize() > 1 ? Quantity : 1;
		for (int32 Delivered = 0; Delivered < Quantity; Delivered += UnitsPerInstance)
		{
			Stock->AddItemQuietly(Item.CreateInstance(UnitsPerInstance, GoodsLevel, Random), Shelf);
		}
	};
	for (const FQMVendorGood& Good : Goods)
	{
		if (Good.Item)
		{
			// Only one copy of an unlimited good is on display.
			const int32 Wanted = Good.bUnlimited ? 1 : Good.Quantity;
			Deliver(*Good.Item, Wanted - InStock.FindRef(Good.Item));
		}
	}
	if (RandomGoods)
	{
		TArray<FQMItemInstance> Rolled;
		RandomGoods->RollInto(Random, GoodsLevel, 0.f, nullptr, Rolled);
		for (const FQMItemInstance& Item : Rolled)
		{
			if (!FindGood(Item.Definition))
			{
				Stock->AddItemQuietly(Item, Shelf);
			}
		}
	}
	if (bLimitedMoney)
	{
		const int64 Missing = StartingMoney - GetMoney();
		if (Missing > 0)
		{
			QMCurrency::Give(*Stock, Missing, Currency);
		}
	}
	Stock->EndChanges();
	SoldItems.RemoveAll([](const FQMBuybackItem& Item) { return !IsValid(Item.Customer); });
	NotifyChanged();
}

const FQMVendorGood* UQMVendorComponent::FindGood(const UQMItemDefinition* Item) const
{
	return Item ? Goods.FindByPredicate([Item](const FQMVendorGood& Good) { return Good.Item == Item; }) : nullptr;
}

bool UQMVendorComponent::HasUnlimitedStock(const UQMItemDefinition* Item) const
{
	const FQMVendorGood* Good = FindGood(Item);
	return Good && Good->bUnlimited;
}

FText UQMVendorComponent::GetVendorName() const
{
	if (!DisplayName.IsEmpty() || !GetOwner())
	{
		return DisplayName;
	}
	return FText::FromString(FName::NameToDisplayString(GetOwner()->GetActorNameOrLabel(), false));
}

TArray<FQMInventoryEntry> UQMVendorComponent::GetItemsForSale() const
{
	return Stock ? Stock->GetItemsInContainer(FQMContainerId(QMTags::Container_Main)) : TArray<FQMInventoryEntry>();
}

TArray<FQMBuybackItem> UQMVendorComponent::GetBuybackItems(const UQMInventoryComponent* Customer) const
{
	return SoldItems.FilterByPredicate([Customer](const FQMBuybackItem& Item) { return Customer && Item.Customer == Customer; });
}

int64 UQMVendorComponent::GetMoney() const
{
	return Stock ? QMCurrency::Count(*Stock, Currency) : 0;
}

// ----------------------------------------------------------------------------------------------------------------- Prices

float UQMVendorComponent::GetPriceMultiplier_Implementation(const FQMItemInstance& Item, const UQMInventoryComponent* Customer, bool bCustomerBuys) const
{
	return 1.f;
}

double UQMVendorComponent::GetUnitPrice(const FQMItemInstance& Item, const UQMInventoryComponent* Customer) const
{
	const FQMVendorGood* Good = FindGood(Item.Definition);
	double Price = Good && Good->FixedPrice > 0 ? Good->FixedPrice : static_cast<double>(Item.GetUnitValue()) * Markup;
	if (Good && !Good->bUnlimited && SupplyEffect > 0.f && Stock)
	{
		const double Supply = static_cast<double>(Stock->CountItem(Item.Definition)) / FMath::Max(1, Good->Quantity);
		Price *= 1.0 + SupplyEffect * FMath::Clamp(1.0 - Supply, -1.0, 1.0);
	}
	return FMath::Max(0.0, Price * GetPriceMultiplier(Item, Customer, true));
}

int64 UQMVendorComponent::GetBuyPrice(const FQMItemInstance& Item, const UQMInventoryComponent* Customer, int32 Quantity) const
{
	if (!Item.Definition || Quantity <= 0)
	{
		return 0;
	}
	// Nothing is free.
	return FMath::Max<int64>(Quantity, FMath::CeilToInt64(GetUnitPrice(Item, Customer) * Quantity - UE_DOUBLE_KINDA_SMALL_NUMBER));
}

int64 UQMVendorComponent::GetSellPrice(const FQMItemInstance& Item, const UQMInventoryComponent* Customer, int32 Quantity) const
{
	if (!Item.Definition || !bBuysItems || Quantity <= 0)
	{
		return 0;
	}
	const double Offer = static_cast<double>(Item.GetUnitValue()) * BuyRatio * FMath::Max(0.f, GetPriceMultiplier(Item, Customer, false));

	// Otherwise players could get rich by carrying the same item back and forth.
	return FMath::Max<int64>(0, FMath::FloorToInt64(FMath::Min(Offer, GetUnitPrice(Item, Customer)) * Quantity + UE_DOUBLE_KINDA_SMALL_NUMBER));
}

// ----------------------------------------------------------------------------------------------------------------- Checks

EQMResult UQMVendorComponent::CheckCustomer(const UQMInventoryComponent* Customer) const
{
	if (!Customer || !Stock || Customer == Stock)
	{
		return EQMResult::InvalidRequest;
	}
	return bOpenForBusiness ? EQMResult::Success : EQMResult::AccessDenied;
}

FQMOperationResult UQMVendorComponent::CanBuy(UQMInventoryComponent* Customer, FGuid ItemId, int32 Quantity) const
{
	if (const EQMResult Check = CheckCustomer(Customer); Check != EQMResult::Success)
	{
		return FQMOperationResult(Check, Quantity);
	}
	const FQMInventoryEntry* Entry = Stock->FindEntry(ItemId);
	if (!Entry || !Entry->Item.Definition || Entry->Slot.Container.Tag != QMTags::Container_Main || Quantity <= 0)
	{
		return FQMOperationResult(Entry ? EQMResult::InvalidRequest : EQMResult::ItemNotFound, Quantity);
	}
	const FQMVendorGood* Good = FindGood(Entry->Item.Definition);
	if (Quantity > (Good && Good->bUnlimited ? MaxUnitsPerPurchase : Entry->Item.Quantity))
	{
		return FQMOperationResult(EQMResult::NotEnoughItems, Quantity);
	}
	FText Unmet;
	if (Good && !UQMItemCondition::AreAllMet(Good->Conditions, Customer->GetAvatar(), Customer, &Unmet))
	{
		return FQMOperationResult::Fail(EQMResult::RequirementsNotMet, FText::Format(LOCTEXT("GoodRequires", "Requires {0}"), Unmet));
	}
	if (QMCurrency::Count(*Customer, Currency) < GetBuyPrice(Entry->Item, Customer, Quantity))
	{
		return FQMOperationResult(EQMResult::NotEnoughMoney, Quantity);
	}
	return FQMOperationResult(EQMResult::Success, Quantity, Quantity);
}

FQMOperationResult UQMVendorComponent::CanSell(UQMInventoryComponent* Customer, FGuid ItemId) const
{
	if (const EQMResult Check = CheckCustomer(Customer); Check != EQMResult::Success)
	{
		return FQMOperationResult(Check);
	}
	const FQMInventoryEntry* Entry = Customer->FindEntry(ItemId);
	if (!Entry || !Entry->Item.Definition)
	{
		return FQMOperationResult(EQMResult::ItemNotFound);
	}
	const FQMItemInstance& Item = Entry->Item;
	if (Item.HasFlag(EQMItemFlags::Locked | EQMItemFlags::Reserved))
	{
		return FQMOperationResult(EQMResult::ItemLocked);
	}
	const bool bWanted = bBuysItems && (BuysOnly.IsEmpty() || BuysOnly.Matches(Item.GetAllTags()));
	if (!bWanted || !Item.Definition->bCanSell || !Item.State.BoundTo.IsEmpty() || Item.Definition->FindFragment<UQMFragment_Currency>())
	{
		return FQMOperationResult::Fail(EQMResult::NotAccepted, LOCTEXT("VendorNotInterested", "The vendor is not interested"));
	}
	if (IsFilled(*Customer, ItemId))
	{
		return FQMOperationResult::Fail(EQMResult::NotAccepted, LOCTEXT("SellNotEmpty", "It has to be empty"));
	}
	const int64 Price = GetSellPrice(Item, Customer, Item.Quantity);
	if (Price <= 0)
	{
		return FQMOperationResult::Fail(EQMResult::NotAccepted, LOCTEXT("SellWorthless", "This is not worth anything"));
	}
	if (bLimitedMoney && GetMoney() < GetSellPrice(Item, Customer, 1))
	{
		return FQMOperationResult::Fail(EQMResult::NotEnoughMoney, LOCTEXT("VendorBroke", "The vendor cannot afford it"));
	}
	return FQMOperationResult(EQMResult::Success, Item.Quantity, Item.Quantity);
}

// ---------------------------------------------------------------------------------------------------------------- Trading

FQMOperationResult UQMVendorComponent::Buy(UQMInventoryComponent* Customer, FGuid ItemId, int32 Quantity, int64 ExpectedPrice)
{
	const FQMOperationResult Check = CanBuy(Customer, ItemId, Quantity);
	if (!Check.Succeeded())
	{
		return Check;
	}
	if (!Stock->HasInventoryAuthority() || !Customer->HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority, Quantity);
	}
	FQMItemInstance Item = Stock->FindEntry(ItemId)->Item;
	const bool bUnlimited = HasUnlimitedStock(Item.Definition);
	const int64 Price = GetBuyPrice(Item, Customer, Quantity);
	if (ExpectedPrice >= 0 && Price > ExpectedPrice)
	{
		return FQMOperationResult::Fail(EQMResult::Cancelled, LOCTEXT("PriceChanged", "The price has changed"));
	}

	{
		FQMInventoryTransaction Transaction({ Customer, Stock });
		if (const EQMResult Paid = QMCurrency::Pay(*Customer, Price, Currency); Paid != EQMResult::Success)
		{
			return FQMOperationResult(Paid, Quantity);
		}
		const bool bWholeStack = !bUnlimited && Quantity == Item.Quantity;
		if (!bUnlimited)
		{
			Stock->RemoveItem(ItemId, Quantity);
		}
		Item.Id = bWholeStack ? ItemId : FGuid::NewGuid();
		Item.Quantity = Quantity;
		const FQMOperationResult Added = Customer->AddItemQuietly(Item);
		if (Added.Processed < Quantity)
		{
			return FQMOperationResult(Added.Code == EQMResult::Partial ? EQMResult::NoSpace : Added.Code, Quantity);
		}
		if (bLimitedMoney)
		{
			QMCurrency::Give(*Stock, Price, Currency);
		}
		Transaction.Commit();
	}
	Customer->NotifyReceived(Item.Definition, Quantity, EQMAcquireReason::Bought);
	OnTraded.Broadcast(this, Customer, Item.Definition, Quantity, Price, true);
	NotifyChanged();
	return FQMOperationResult(EQMResult::Success, Quantity, Quantity);
}

FQMOperationResult UQMVendorComponent::Sell(UQMInventoryComponent* Customer, FGuid ItemId, int32 Quantity, int64 ExpectedPrice)
{
	const FQMOperationResult Check = CanSell(Customer, ItemId);
	if (!Check.Succeeded())
	{
		return Check;
	}
	if (!Stock->HasInventoryAuthority() || !Customer->HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority, Quantity);
	}
	FQMItemInstance Item = Customer->FindEntry(ItemId)->Item;
	const int32 Units = Quantity <= 0 ? Item.Quantity : FMath::Min(Quantity, Item.Quantity);
	const int64 Price = GetSellPrice(Item, Customer, Units);
	if (Price <= 0)
	{
		return FQMOperationResult::Fail(EQMResult::NotAccepted, LOCTEXT("SellTooLittle", "The vendor pays nothing for so little"));
	}
	if (ExpectedPrice >= 0 && Price < ExpectedPrice)
	{
		return FQMOperationResult::Fail(EQMResult::Cancelled, LOCTEXT("PriceChanged", "The price has changed"));
	}
	if (bLimitedMoney && GetMoney() < Price)
	{
		return FQMOperationResult::Fail(EQMResult::NotEnoughMoney, LOCTEXT("VendorBroke", "The vendor cannot afford it"));
	}

	{
		FQMInventoryTransaction Transaction({ Customer, Stock });
		Item.Id = Units == Item.Quantity ? ItemId : FGuid::NewGuid();
		Item.Quantity = Units;
		Item.Flags = 0;
		Customer->RemoveItem(ItemId, Units);
		if (bLimitedMoney)
		{
			if (const EQMResult Paid = QMCurrency::Pay(*Stock, Price, Currency); Paid != EQMResult::Success)
			{
				return FQMOperationResult(Paid, Units);
			}
		}
		if (const EQMResult Received = QMCurrency::Give(*Customer, Price, Currency); Received != EQMResult::Success)
		{
			return FQMOperationResult(Received, Units);
		}
		Transaction.Commit();
	}
	AddToBuyback(*Customer, Item, Price);
	OnTraded.Broadcast(this, Customer, Item.Definition, Units, Price, false);
	NotifyChanged();
	return FQMOperationResult(EQMResult::Success, Units, Units);
}

FQMOperationResult UQMVendorComponent::SellJunk(UQMInventoryComponent* Customer)
{
	if (const EQMResult Check = CheckCustomer(Customer); Check != EQMResult::Success)
	{
		return FQMOperationResult(Check);
	}
	TArray<FGuid> Junk;
	for (const FQMInventoryEntry& Entry : Customer->GetEntries())
	{
		if (Entry.Item.HasFlag(EQMItemFlags::Junk) && !Customer->IsEquipped(Entry.Item.Id))
		{
			Junk.Add(Entry.Item.Id);
		}
	}
	int32 Requested = 0;
	int32 Sold = 0;
	EQMResult Failure = EQMResult::NothingToDo;
	Customer->BeginChanges();
	for (const FGuid& ItemId : Junk)
	{
		const FQMInventoryEntry* Entry = Customer->FindEntry(ItemId);
		Requested += Entry ? Entry->Item.Quantity : 0;
		const FQMOperationResult Result = Sell(Customer, ItemId);
		Sold += Result.Processed;
		Failure = Result.Succeeded() ? Failure : Result.Code;
	}
	Customer->EndChanges();
	return FQMOperationResult::FromCounts(Requested, Sold, Failure);
}

FQMOperationResult UQMVendorComponent::BuyBack(UQMInventoryComponent* Customer, FGuid ItemId)
{
	if (const EQMResult Check = CheckCustomer(Customer); Check != EQMResult::Success)
	{
		return FQMOperationResult(Check);
	}
	if (!Stock->HasInventoryAuthority() || !Customer->HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority);
	}
	const int32 Index = SoldItems.IndexOfByPredicate([Customer, &ItemId](const FQMBuybackItem& Candidate) { return Candidate.Customer == Customer && Candidate.Item.Id == ItemId; });
	if (Index == INDEX_NONE)
	{
		return FQMOperationResult(EQMResult::ItemNotFound);
	}
	const FQMBuybackItem Item = SoldItems[Index];
	{
		FQMInventoryTransaction Transaction({ Customer, Stock });
		if (const EQMResult Paid = QMCurrency::Pay(*Customer, Item.Price, Currency); Paid != EQMResult::Success)
		{
			return FQMOperationResult(Paid, Item.Item.Quantity);
		}
		if (Customer->AddItemQuietly(Item.Item).Processed < Item.Item.Quantity)
		{
			return FQMOperationResult(EQMResult::NoSpace, Item.Item.Quantity);
		}
		if (bLimitedMoney)
		{
			QMCurrency::Give(*Stock, Item.Price, Currency);
		}
		Transaction.Commit();
	}
	SoldItems.RemoveAt(Index);
	Customer->NotifyReceived(Item.Item.Definition, Item.Item.Quantity, EQMAcquireReason::Bought);
	OnTraded.Broadcast(this, Customer, Item.Item.Definition, Item.Item.Quantity, Item.Price, true);
	NotifyChanged();
	return FQMOperationResult(EQMResult::Success, Item.Item.Quantity, Item.Item.Quantity);
}

void UQMVendorComponent::PutOnShelf(const FQMItemInstance& Item)
{
	if (bResellsItems && !HasUnlimitedStock(Item.Definition))
	{
		Stock->AddItemQuietly(Item, FQMContainerId(QMTags::Container_Main));
	}
}

void UQMVendorComponent::AddToBuyback(UQMInventoryComponent& Customer, const FQMItemInstance& Item, int64 Price)
{
	FQMBuybackItem Sold;
	Sold.Customer = &Customer;
	Sold.Item = Item;
	Sold.Price = Price;
	SoldItems.Insert(Sold, 0);

	// Whatever drops off the end of the list goes on sale for everybody.
	int32 Kept = 0;
	for (int32 Index = 0; Index < SoldItems.Num(); ++Index)
	{
		const bool bGone = !IsValid(SoldItems[Index].Customer);
		if (bGone || (SoldItems[Index].Customer == &Customer && ++Kept > BuybackSlots))
		{
			PutOnShelf(SoldItems[Index].Item);
			SoldItems.RemoveAt(Index--);
		}
	}
}

// ------------------------------------------------------------------------------------------------ Interaction and requests

bool UQMVendorComponent::GetInteraction_Implementation(UQMInventoryComponent* User, FQMInteractionInfo& Info) const
{
	if (!bOpenForBusiness || !Stock)
	{
		return false;
	}
	Info.Action = LOCTEXT("ActionShop", "Trade");
	Info.Name = GetVendorName();
	return true;
}

FQMOperationResult UQMVendorComponent::Interact_Implementation(UQMInventoryComponent* User, bool bAlternate)
{
	const EQMResult Check = CheckCustomer(User);
	return Check == EQMResult::Success ? Stock->OpenFor(User) : FQMOperationResult(Check);
}

FQMOperationResult UQMVendorComponent::HandleRequest(UQMInventoryComponent& Requester, const FQMRequest& Request)
{
	// Only customers who are in the shop can buy something.
	if (!Stock || !Stock->IsUsedBy(&Requester))
	{
		return FQMOperationResult(EQMResult::AccessDenied);
	}
	if (const EQMResult Access = Stock->CheckAccess(&Requester, EQMAccess::View); Access != EQMResult::Success)
	{
		return FQMOperationResult(Access);
	}
	switch (Request.Type)
	{
	case EQMRequestType::Buy: return Buy(&Requester, Request.ItemId, FMath::Max(1, Request.Quantity), Request.Price);
	case EQMRequestType::Sell: return Sell(&Requester, Request.ItemId, Request.Quantity, Request.Price);
	case EQMRequestType::SellJunk: return SellJunk(&Requester);
	case EQMRequestType::BuyBack: return BuyBack(&Requester, Request.ItemId);
	default: return FQMOperationResult(EQMResult::InvalidRequest);
	}
}

#undef LOCTEXT_NAMESPACE
