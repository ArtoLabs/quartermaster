// Copyright 2026 ArtoLabs. All Rights Reserved.

// What a player can do with the items on the inventory screen: menus, questions, and moving things around.

#include "Components/HorizontalBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Framework/Application/SlateApplication.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemCondition.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "QMUISettings.h"
#include "QMUISubsystem.h"
#include "QMUITheme.h"
#include "Trade/QMCurrency.h"
#include "Trade/QMTradeSession.h"
#include "Trade/QMVendorComponent.h"
#include "Widgets/QMButton.h"
#include "Widgets/QMContainerView.h"
#include "Widgets/QMDialog.h"
#include "Widgets/QMInventoryPanel.h"
#include "Widgets/QMPreviewView.h"
#include "Widgets/QMScreen.h"
#include "Widgets/QMTextField.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	/** Every purchase is limited to this many units, so that the slider stays usable. */
	constexpr int32 MaxPurchase = 999;
	constexpr int32 MaxNameLength = 32;

	FText DescribeQuantities(const TArray<FQMItemQuantity>& Items)
	{
		TArray<FText> Parts;
		for (const FQMItemQuantity& Item : Items)
		{
			if (Item.Item && Item.Quantity > 0)
			{
				Parts.Add(FText::Format(LOCTEXT("QuantityOf", "{0} \u00d7 {1}"), QMUIText::GetQuantity(Item.Quantity), Item.Item->DisplayName));
			}
		}
		return FText::Join(LOCTEXT("ListSeparator", ", "), Parts);
	}

	bool IsAccepted(EQMResult Result)
	{
		return Result == EQMResult::Success || Result == EQMResult::Partial || Result == EQMResult::Pending;
	}
}

// ------------------------------------------------------------------------------------------------------------- Looking up

UQMInventoryComponent* UQMScreen::GetOtherInventory() const
{
	UQMInventoryComponent* Other = Cast<UQMInventoryComponent>(ShownSubject);
	return Other != GetPlayerInventory() ? Other : nullptr;
}

UQMInventoryPanel* UQMScreen::FindPanelOf(const UQMInventoryComponent* Inventory) const
{
	for (UQMInventoryPanel* Panel : { ToRawPtr(InventoryPanel), Cast<UQMInventoryPanel>(SubjectPanel) })
	{
		if (Panel && Inventory && Panel->GetInventory() == Inventory)
		{
			return Panel;
		}
	}
	return nullptr;
}

bool UQMScreen::RefreshItem(FQMItemContext& Item) const
{
	UQMInventoryComponent* Player = GetPlayerInventory();
	const FGuid Id = Item.Item.Id;
	if (!Player || !Item.Item.Definition)
	{
		return false;
	}
	if (Item.bBuyback)
	{
		const TArray<FQMBuybackItem> Sold = IsValid(Item.Vendor) ? Item.Vendor->GetBuybackItems(Player) : TArray<FQMBuybackItem>();
		const FQMBuybackItem* Found = Sold.FindByPredicate([&Id](const FQMBuybackItem& Candidate) { return Candidate.Item.Id == Id; });
		if (Found)
		{
			Item.Item = Found->Item;
			Item.Price = Found->Price;
		}
		return Found != nullptr;
	}
	if (Item.Vendor)
	{
		const TArray<FQMInventoryEntry> Goods = IsValid(Item.Vendor) ? Item.Vendor->GetItemsForSale() : TArray<FQMInventoryEntry>();
		const FQMInventoryEntry* Found = Goods.FindByPredicate([&Id](const FQMInventoryEntry& Candidate) { return Candidate.Item.Id == Id; });
		if (Found)
		{
			Item.Item = Found->Item;
			Item.Price = Item.Vendor->GetBuyPrice(Found->Item, Player);
		}
		return Found != nullptr;
	}
	if (Item.bOffered)
	{
		const AQMTradeSession* Trade = Cast<AQMTradeSession>(ShownSubject);
		const FQMTradeSide* Side = Trade ? Trade->FindSide(Player) : nullptr;
		return Side && Side->Offer.ContainsByPredicate([&Id](const FQMItemInstance& Candidate) { return Candidate.Id == Id; });
	}
	if (Item.Inventory)
	{
		const FQMInventoryEntry* Entry = IsValid(Item.Inventory) ? Item.Inventory->FindEntry(Id) : nullptr;
		if (Entry)
		{
			Item.Item = Entry->Item;
			Item.Slot = Entry->Slot;
		}
		return Entry != nullptr;
	}
	return true;
}

int32 UQMScreen::GetMaxPurchase(const FQMItemContext& Item) const
{
	const UQMInventoryComponent* Player = GetPlayerInventory();
	if (!Player || !Item.Vendor)
	{
		return 0;
	}
	int32 Units = Item.Vendor->HasUnlimitedStock(Item.Item.Definition) ? MaxPurchase : FMath::Min(Item.Item.Quantity, MaxPurchase);
	const int64 Money = QMCurrency::Count(*Player, Item.Vendor->Currency);
	const int64 UnitPrice = Item.Vendor->GetBuyPrice(Item.Item, Player, 1);
	if (UnitPrice > 0)
	{
		Units = static_cast<int32>(FMath::Min<int64>(Units, Money / UnitPrice + 1));
		while (Units > 0 && Item.Vendor->GetBuyPrice(Item.Item, Player, Units) > Money)
		{
			--Units;
		}
	}
	return Units > 0 ? FMath::Min(Units, Player->GetSpaceFor(Item.Item.Definition, Units)) : 0;
}

// --------------------------------------------------------------------------------------------------------------- Commands

EQMItemCommand UQMScreen::ResolveCommand(EQMItemCommand Command, const FQMItemContext& Item) const
{
	const UQMInventoryComponent* Player = GetPlayerInventory();
	if (Command == EQMItemCommand::Primary)
	{
		return GetPrimaryCommand(Item);
	}
	if (Command != EQMItemCommand::Transfer || !Player)
	{
		return Command;
	}
	if (Item.bOffered)
	{
		return EQMItemCommand::Withdraw;
	}
	if (Item.Vendor)
	{
		return Item.bBuyback ? EQMItemCommand::BuyBack : EQMItemCommand::Buy;
	}
	if (!Item.Inventory)
	{
		return EQMItemCommand::Primary;
	}
	if (Item.Inventory != Player || GetOtherInventory())
	{
		return EQMItemCommand::Transfer;
	}
	if (ShownSubject && ShownSubject->IsA<UQMVendorComponent>())
	{
		return EQMItemCommand::Sell;
	}
	if (ShownSubject && ShownSubject->IsA<AQMTradeSession>())
	{
		return EQMItemCommand::Offer;
	}
	if (Player->IsEquipped(Item.Item.Id))
	{
		return EQMItemCommand::Unequip;
	}
	if (Item.Slot.Container.IsNested())
	{
		return EQMItemCommand::Transfer;
	}
	return Item.Item.Definition->FindFragment<UQMFragment_Equippable>() ? EQMItemCommand::Equip : EQMItemCommand::Primary;
}

EQMItemCommand UQMScreen::GetPrimaryCommand(const FQMItemContext& Item) const
{
	const UQMInventoryComponent* Player = GetPlayerInventory();
	const UQMItemDefinition* Definition = Item.Item.Definition;
	if (!Player || !Definition)
	{
		return EQMItemCommand::Primary;
	}
	if (Item.Vendor || Item.bOffered || (Item.Inventory && Item.Inventory != Player))
	{
		return ResolveCommand(EQMItemCommand::Transfer, Item);
	}
	if (Item.Inventory)
	{
		if (Player->IsEquipped(Item.Item.Id))
		{
			return EQMItemCommand::Unequip;
		}
		if (GetOtherInventory() || (ShownSubject && (ShownSubject->IsA<UQMVendorComponent>() || ShownSubject->IsA<AQMTradeSession>())))
		{
			return ResolveCommand(EQMItemCommand::Transfer, Item);
		}
		if (Definition->FindFragment<UQMFragment_Equippable>())
		{
			return EQMItemCommand::Equip;
		}
		if (Definition->FindFragment<UQMFragment_Usable>())
		{
			return EQMItemCommand::Use;
		}
		if (Player->GetContainersOfItem(Item.Item.Id).Num() > 0)
		{
			return EQMItemCommand::OpenContainer;
		}
	}
	const UQMFragment_Readable* Readable = Definition->FindFragment<UQMFragment_Readable>();
	return Readable && Readable->Pages.Num() > 0 ? EQMItemCommand::Read : EQMItemCommand::Primary;
}

void UQMScreen::GetCustomCommands_Implementation(const FQMItemContext& Item, TArray<FQMCustomCommand>& Commands) const
{
}

void UQMScreen::OnCustomCommand_Implementation(FName Name, const FQMItemContext& Item)
{
}

TArray<FQMItemAction> UQMScreen::GetCommands(const FQMItemContext& Item) const
{
	TArray<FQMItemAction> Actions;
	UQMInventoryComponent* Player = GetPlayerInventory();
	const UQMItemDefinition* Definition = Item.Item.Definition;
	if (!Player || !Definition)
	{
		return Actions;
	}
	int32 Group = 0;
	const auto AddAction = [&Actions, &Group](EQMItemCommand Command, const FText& Label, EQMUIIcon Icon, bool bEnabled = true)
	{
		FQMItemAction& Action = Actions.AddDefaulted_GetRef();
		Action.Command = Command;
		Action.Label = Label;
		Action.Icon = Icon;
		Action.bEnabled = bEnabled;
		Action.Group = Group;
	};
	const FGuid Id = Item.Item.Id;
	const bool bInInventory = Item.Inventory && !Item.Vendor && !Item.bOffered;
	const bool bOwn = bInInventory && Item.Inventory == Player;
	const bool bStack = Item.Item.Quantity > 1;
	const bool bFree = !Item.Item.HasFlag(EQMItemFlags::Locked | EQMItemFlags::Reserved);

	// What the open vendor, container or trade is about comes first.
	if (Item.Vendor)
	{
		const FText Price = QMCurrency::Format(Item.Price, Item.Vendor->Currency);
		if (Item.bBuyback)
		{
			AddAction(EQMItemCommand::BuyBack, FText::Format(LOCTEXT("BuyBackFor", "Buy back for {0}"), Price), EQMUIIcon::Coins, QMCurrency::Count(*Player, Item.Vendor->Currency) >= Item.Price);
		}
		else
		{
			AddAction(EQMItemCommand::Buy, FText::Format(LOCTEXT("BuyFor", "Buy for {0}"), Price), EQMUIIcon::Coins, Item.Vendor->CanBuy(Player, Id).Succeeded());
			if (GetMaxPurchase(Item) > 1)
			{
				AddAction(EQMItemCommand::BuyAmount, LOCTEXT("BuyAmount", "Buy several..."), EQMUIIcon::Coins);
			}
		}
	}
	else if (Item.bOffered)
	{
		AddAction(EQMItemCommand::Withdraw, LOCTEXT("Withdraw", "Take back"), EQMUIIcon::TakeAll);
	}
	else if (bOwn)
	{
		if (const UQMVendorComponent* Vendor = Cast<UQMVendorComponent>(ShownSubject))
		{
			const bool bSellable = Vendor->CanSell(Player, Id).Succeeded();
			const int64 Price = Vendor->GetSellPrice(Item.Item, Player, Item.Item.Quantity);
			AddAction(EQMItemCommand::Sell, bSellable ? FText::Format(LOCTEXT("SellFor", "Sell for {0}"), QMCurrency::Format(Price, Vendor->Currency)) : LOCTEXT("Sell", "Sell"), EQMUIIcon::Coins, bSellable);
			if (bStack)
			{
				AddAction(EQMItemCommand::SellAmount, LOCTEXT("SellAmount", "Sell some..."), EQMUIIcon::Coins, bSellable);
			}
		}
		else if (ShownSubject && ShownSubject->IsA<AQMTradeSession>())
		{
			const bool bTradable = bFree && Definition->bCanTrade && Item.Item.State.BoundTo.IsEmpty();
			AddAction(EQMItemCommand::Offer, LOCTEXT("Offer", "Offer"), EQMUIIcon::Handshake, bTradable);
			if (bStack)
			{
				AddAction(EQMItemCommand::OfferAmount, LOCTEXT("OfferAmount", "Offer some..."), EQMUIIcon::Handshake, bTradable);
			}
		}
		else if (const UQMInventoryComponent* Other = GetOtherInventory())
		{
			AddAction(EQMItemCommand::Transfer, FText::Format(LOCTEXT("PutInto", "Put into {0}"), Other->GetInventoryName()), EQMUIIcon::StoreAll, bFree && Other->bAllowDeposit);
		}
		else if (Item.Slot.Container.IsNested())
		{
			AddAction(EQMItemCommand::Transfer, LOCTEXT("TakeOut", "Take out"), EQMUIIcon::TakeAll);
		}
	}
	else if (bInInventory)
	{
		AddAction(EQMItemCommand::Transfer, LOCTEXT("Take", "Take"), EQMUIIcon::TakeAll, bFree && Item.Inventory->bAllowWithdraw);
	}

	++Group;
	const UQMFragment_Usable* Usable = Definition->FindFragment<UQMFragment_Usable>();
	if (Usable && bOwn)
	{
		const EQMResult Check = Player->CanUseItem(Id);
		AddAction(EQMItemCommand::Use, Usable->GetVerb(), EQMUIIcon::Hand, Check == EQMResult::Success || (Usable->bRequiresTargetItem && Check == EQMResult::InvalidRequest));
	}
	const UQMFragment_Equippable* Equippable = Definition->FindFragment<UQMFragment_Equippable>();
	if (Equippable && bInInventory)
	{
		if (bOwn && Player->IsEquipped(Id))
		{
			AddAction(EQMItemCommand::Unequip, LOCTEXT("Unequip", "Take off"), EQMUIIcon::Shield, bFree);
		}
		else
		{
			AddAction(EQMItemCommand::Equip, LOCTEXT("Equip", "Equip"), EQMUIIcon::Shield, bFree && !Item.Item.IsBroken() && UQMItemCondition::AreAllMet(Equippable->Requirements, Player->GetAvatar(), Player));
		}
	}
	if (const UQMFragment_Readable* Readable = Definition->FindFragment<UQMFragment_Readable>())
	{
		if (Readable->Pages.Num() > 0)
		{
			AddAction(EQMItemCommand::Read, LOCTEXT("Read", "Read"), EQMUIIcon::Book);
		}
	}
	const UQMInventoryPanel* Panel = bInInventory ? FindPanelOf(Item.Inventory) : nullptr;
	if (Panel && Item.Inventory->GetContainersOfItem(Id).Num() > 0)
	{
		const bool bBag = Definition->FindFragment<UQMFragment_Bag>() != nullptr;
		const FText Open = bBag ? LOCTEXT("OpenBag", "Open") : LOCTEXT("OpenSockets", "Show sockets");
		const FText Close = bBag ? LOCTEXT("CloseBag", "Close") : LOCTEXT("CloseSockets", "Hide sockets");
		AddAction(EQMItemCommand::OpenContainer, Panel->IsItemOpen(Id) ? Close : Open, bBag ? EQMUIIcon::Bag : EQMUIIcon::Plus);
	}
	if (bOwn)
	{
		const TArray<FQMItemQuantity> RepairCost = Player->GetRepairCost(Id);
		if (RepairCost.Num() > 0)
		{
			const bool bAffordable = !RepairCost.ContainsByPredicate([Player](const FQMItemQuantity& Material) { return Player->CountItem(Material.Item) < Material.Quantity; });
			AddAction(EQMItemCommand::Repair, FText::Format(LOCTEXT("RepairFor", "Repair ({0})"), DescribeQuantities(RepairCost)), EQMUIIcon::Wrench, bAffordable && !Item.Item.HasFlag(EQMItemFlags::Reserved));
		}
		if (Definition->FindFragment<UQMFragment_Salvage>())
		{
			AddAction(EQMItemCommand::Salvage, LOCTEXT("Salvage", "Take apart..."), EQMUIIcon::Recycle, bFree && !Item.Item.HasFlag(EQMItemFlags::Favorite));
		}
	}

	++Group;
	if (bInInventory)
	{
		AddAction(EQMItemCommand::Move, LOCTEXT("Move", "Move"), EQMUIIcon::Move, bFree);
		if (bStack)
		{
			AddAction(EQMItemCommand::Split, LOCTEXT("Split", "Split..."), EQMUIIcon::Split, bFree);
		}
	}
	if (bOwn)
	{
		const auto AddFlag = [&](EQMItemCommand Command, EQMItemFlags Flag, const FText& Set, const FText& Remove, EQMUIIcon Icon)
		{
			AddAction(Command, Item.Item.HasFlag(Flag) ? Remove : Set, Icon);
		};
		AddFlag(EQMItemCommand::Favorite, EQMItemFlags::Favorite, LOCTEXT("SetFavorite", "Mark as favorite"), LOCTEXT("RemoveFavorite", "Not a favorite"), EQMUIIcon::Star);
		AddFlag(EQMItemCommand::Lock, EQMItemFlags::Locked, LOCTEXT("SetLocked", "Lock"), LOCTEXT("RemoveLocked", "Unlock"), EQMUIIcon::Lock);
		AddFlag(EQMItemCommand::Junk, EQMItemFlags::Junk, LOCTEXT("SetJunk", "Mark as junk"), LOCTEXT("RemoveJunk", "Not junk"), EQMUIIcon::Junk);
		if (Definition->GetMaxStackSize() == 1)
		{
			AddAction(EQMItemCommand::Rename, LOCTEXT("Rename", "Rename..."), EQMUIIcon::Pencil);
		}
	}

	++Group;
	if (!Definition->WorldMesh.IsNull())
	{
		AddAction(EQMItemCommand::Inspect, LOCTEXT("Inspect", "Inspect"), EQMUIIcon::Eye);
	}
	if (bOwn)
	{
		const bool bProtected = Item.Item.HasFlag(EQMItemFlags::Favorite);
		AddAction(EQMItemCommand::Drop, LOCTEXT("Drop", "Drop"), EQMUIIcon::Drop, bFree && Definition->bCanDrop);
		if (bStack)
		{
			AddAction(EQMItemCommand::DropAmount, LOCTEXT("DropAmount", "Drop some..."), EQMUIIcon::Drop, bFree && Definition->bCanDrop);
		}
		if (Definition->bCanDestroy)
		{
			AddAction(EQMItemCommand::Destroy, LOCTEXT("Destroy", "Destroy..."), EQMUIIcon::Trash, bFree && !bProtected);
		}
	}

	++Group;
	TArray<FQMCustomCommand> CustomCommands;
	GetCustomCommands(Item, CustomCommands);
	for (const FQMCustomCommand& Custom : CustomCommands)
	{
		AddAction(EQMItemCommand::Custom, Custom.Label, Custom.Icon, Custom.bEnabled);
		Actions.Last().CustomName = Custom.Name;
	}
	return Actions;
}

void UQMScreen::ExecuteCommand(EQMItemCommand Command, const FQMItemContext& InItem)
{
	// The original may belong to a widget that is about to change.
	FQMItemContext Item = InItem;
	UQMInventoryComponent* Player = GetPlayerInventory();
	if (!Player || !RefreshItem(Item))
	{
		return;
	}
	Command = ResolveCommand(Command, Item);

	const FGuid Id = Item.Item.Id;
	const int32 Quantity = Item.Item.Quantity;
	const bool bInInventory = Item.Inventory && !Item.Vendor && !Item.bOffered;
	const bool bOwn = bInInventory && Item.Inventory == Player;
	UQMVendorComponent* Vendor = Cast<UQMVendorComponent>(ShownSubject);
	AQMTradeSession* Trade = Cast<AQMTradeSession>(ShownSubject);

	switch (Command)
	{
	case EQMItemCommand::Use:
		if (bOwn)
		{
			const UQMFragment_Usable* Usable = Item.Item.Definition->FindFragment<UQMFragment_Usable>();
			if (Usable && Usable->bRequiresTargetItem)
			{
				TargetingItem = Item;
				bTooltipDirty = true;
				bHintsDirty = true;
			}
			else
			{
				Player->RequestUse(Id, FGuid());
			}
		}
		break;

	case EQMItemCommand::Equip:
		if (bInInventory)
		{
			Player->RequestEquip(Item.Inventory, Id);
		}
		break;

	case EQMItemCommand::Unequip:
		if (bOwn)
		{
			Player->RequestUnequip(Id);
		}
		break;

	case EQMItemCommand::Transfer:
		if (bOwn)
		{
			UQMInventoryComponent* Other = GetOtherInventory();
			Player->RequestTransfer(Player, Id, Other ? Other : Player);
		}
		else if (bInInventory)
		{
			Player->RequestTransfer(Item.Inventory, Id, Player);
		}
		break;

	case EQMItemCommand::Buy:
		if (Item.Vendor)
		{
			Player->RequestBuy(Item.Vendor, Id, 1, Item.Price);
		}
		break;

	case EQMItemCommand::BuyAmount:
		if (const int32 Maximum = GetMaxPurchase(Item); Maximum > 0)
		{
			PopupItem = Item;
			FAmountQuestion Question;
			Question.Title = FText::Format(LOCTEXT("BuyTitle", "Buy {0}"), Item.Item.GetDisplayName());
			Question.Button = LOCTEXT("Buy", "Buy");
			Question.Icon = EQMUIIcon::Coins;
			Question.Maximum = Maximum;
			Question.Describe = [this](int32 Amount)
			{
				const int64 Price = PopupItem.Vendor ? PopupItem.Vendor->GetBuyPrice(PopupItem.Item, GetPlayerInventory(), Amount) : 0;
				return FText::Format(LOCTEXT("AmountForPrice", "{0} for {1}"), FText::AsNumber(Amount), QMCurrency::Format(Price, PopupItem.Vendor ? PopupItem.Vendor->Currency : FName()));
			};
			Question.Action = [this](int32 Amount)
			{
				if (RefreshItem(PopupItem) && PopupItem.Vendor)
				{
					GetPlayerInventory()->RequestBuy(PopupItem.Vendor, PopupItem.Item.Id, Amount, PopupItem.Vendor->GetBuyPrice(PopupItem.Item, GetPlayerInventory(), Amount));
				}
			};
			AskForAmount(MoveTemp(Question));
		}
		else
		{
			// Lets the server explain why this is not possible.
			Player->RequestBuy(Item.Vendor, Id, 1, Item.Price);
		}
		break;

	case EQMItemCommand::BuyBack:
		if (Item.Vendor)
		{
			Player->RequestBuyBack(Item.Vendor, Id);
		}
		break;

	case EQMItemCommand::Sell:
		if (bOwn && Vendor)
		{
			Player->RequestSell(Vendor, Id, 0, Vendor->GetSellPrice(Item.Item, Player, Quantity));
		}
		break;

	case EQMItemCommand::SellAmount:
		if (bOwn && Vendor)
		{
			PopupItem = Item;
			FAmountQuestion Question;
			Question.Title = FText::Format(LOCTEXT("SellTitle", "Sell {0}"), Item.Item.GetDisplayName());
			Question.Button = LOCTEXT("Sell", "Sell");
			Question.Icon = EQMUIIcon::Coins;
			Question.Maximum = Quantity;
			Question.Initial = Quantity;
			Question.Describe = [this](int32 Amount)
			{
				const UQMVendorComponent* Buyer = Cast<UQMVendorComponent>(ShownSubject);
				const int64 Price = Buyer ? Buyer->GetSellPrice(PopupItem.Item, GetPlayerInventory(), Amount) : 0;
				return FText::Format(LOCTEXT("AmountForPrice", "{0} for {1}"), FText::AsNumber(Amount), QMCurrency::Format(Price, Buyer ? Buyer->Currency : FName()));
			};
			Question.Action = [this](int32 Amount)
			{
				UQMVendorComponent* Buyer = Cast<UQMVendorComponent>(ShownSubject);
				if (Buyer && RefreshItem(PopupItem))
				{
					GetPlayerInventory()->RequestSell(Buyer, PopupItem.Item.Id, Amount, Buyer->GetSellPrice(PopupItem.Item, GetPlayerInventory(), Amount));
				}
			};
			AskForAmount(MoveTemp(Question));
		}
		break;

	case EQMItemCommand::Offer:
		if (bOwn && Trade)
		{
			Player->RequestOfferItem(Trade, Id);
		}
		break;

	case EQMItemCommand::OfferAmount:
		if (bOwn && Trade)
		{
			PopupItem = Item;
			FAmountQuestion Question;
			Question.Title = FText::Format(LOCTEXT("OfferTitle", "Offer {0}"), Item.Item.GetDisplayName());
			Question.Button = LOCTEXT("Offer", "Offer");
			Question.Icon = EQMUIIcon::Handshake;
			Question.Maximum = Quantity;
			Question.Initial = Quantity;
			Question.Action = [this](int32 Amount)
			{
				AQMTradeSession* CurrentTrade = Cast<AQMTradeSession>(ShownSubject);
				if (CurrentTrade && RefreshItem(PopupItem))
				{
					GetPlayerInventory()->RequestOfferItem(CurrentTrade, PopupItem.Item.Id, Amount);
				}
			};
			AskForAmount(MoveTemp(Question));
		}
		break;

	case EQMItemCommand::Withdraw:
		if (Item.bOffered && Trade)
		{
			Player->RequestWithdrawOffer(Trade, Id);
		}
		break;

	case EQMItemCommand::OpenContainer:
		if (UQMInventoryPanel* Panel = bInInventory ? FindPanelOf(Item.Inventory) : nullptr)
		{
			Panel->IsItemOpen(Id) ? Panel->CloseItem(Id) : Panel->OpenItem(Id);
			bHintsDirty = true;
		}
		break;

	case EQMItemCommand::Move:
		if (bInInventory)
		{
			BeginCarry(Item, 0, false);
		}
		break;

	case EQMItemCommand::Split:
		if (bInInventory && Quantity > 1)
		{
			PopupItem = Item;
			FAmountQuestion Question;
			Question.Title = FText::Format(LOCTEXT("SplitTitle", "Split {0}"), Item.Item.GetDisplayName());
			Question.Button = LOCTEXT("SplitButton", "Split");
			Question.Icon = EQMUIIcon::Split;
			Question.Maximum = Quantity - 1;
			Question.Initial = Quantity / 2;
			Question.Describe = [this](int32 Amount)
			{
				return FText::Format(LOCTEXT("SplitResult", "{0} and {1}"), FText::AsNumber(PopupItem.Item.Quantity - Amount), FText::AsNumber(Amount));
			};
			Question.Action = [this](int32 Amount)
			{
				if (RefreshItem(PopupItem) && PopupItem.Inventory)
				{
					GetPlayerInventory()->RequestSplit(PopupItem.Inventory, PopupItem.Item.Id, Amount);
				}
			};
			AskForAmount(MoveTemp(Question));
		}
		break;

	case EQMItemCommand::Drop:
		if (bOwn)
		{
			Player->RequestDrop(Id);
		}
		break;

	case EQMItemCommand::DropAmount:
		if (bOwn)
		{
			PopupItem = Item;
			FAmountQuestion Question;
			Question.Title = FText::Format(LOCTEXT("DropTitle", "Drop {0}"), Item.Item.GetDisplayName());
			Question.Button = LOCTEXT("Drop", "Drop");
			Question.Icon = EQMUIIcon::Drop;
			Question.Maximum = Quantity;
			Question.Action = [this](int32 Amount)
			{
				if (RefreshItem(PopupItem))
				{
					GetPlayerInventory()->RequestDrop(PopupItem.Item.Id, Amount);
				}
			};
			AskForAmount(MoveTemp(Question));
		}
		break;

	case EQMItemCommand::Inspect:
		Inspect(Item);
		break;

	case EQMItemCommand::Read:
		ShowPage(Item, 0);
		break;

	case EQMItemCommand::Favorite:
	case EQMItemCommand::Lock:
	case EQMItemCommand::Junk:
		if (bOwn)
		{
			const EQMItemFlags Flag = Command == EQMItemCommand::Favorite ? EQMItemFlags::Favorite : Command == EQMItemCommand::Lock ? EQMItemFlags::Locked : EQMItemFlags::Junk;
			Player->RequestSetFlag(Id, Flag, !Item.Item.HasFlag(Flag));
		}
		break;

	case EQMItemCommand::Rename:
		if (bOwn)
		{
			AskForName(Item);
		}
		break;

	case EQMItemCommand::Repair:
		if (bOwn)
		{
			Player->RequestRepair(Id);
		}
		break;

	case EQMItemCommand::Salvage:
		if (bOwn)
		{
			AskWhetherToSalvage(Item);
		}
		break;

	case EQMItemCommand::Destroy:
		if (bOwn)
		{
			AskWhetherToDestroy(Item);
		}
		break;

	default:
		// There is nothing to do, or it is an entry of a Blueprint, which is called by the menu.
		break;
	}
}

void UQMScreen::AssignQuickSlot(int32 Index, const FQMItemContext& Item)
{
	UQMInventoryComponent* Player = GetPlayerInventory();
	if (!Player || Item.Inventory != Player || Item.Vendor || Item.bOffered || !Player->GetQuickSlots().IsValidIndex(Index))
	{
		return;
	}
	// Pressing the key again empties the slot.
	const bool bAssigned = Player->GetQuickSlots()[Index].ItemId == Item.Item.Id;
	Player->RequestAssignQuickSlot(Index, bAssigned ? FGuid() : Item.Item.Id);
	PlayThemeSound(GetTheme()->ClickSound);
}

void UQMScreen::ChooseTarget(const FQMItemContext& Target)
{
	UQMInventoryComponent* Player = GetPlayerInventory();
	if (!IsChoosingTarget() || !Player)
	{
		return;
	}
	if (!Target.IsValid() || Target.Inventory != Player || Target.Vendor || Target.bOffered || Target.Item.Id == TargetingItem.Item.Id)
	{
		PlayThemeSound(GetTheme()->ErrorSound);
		return;
	}
	const FGuid Used = TargetingItem.Item.Id;
	TargetingItem = FQMItemContext();
	bTooltipDirty = true;
	bHintsDirty = true;
	Player->RequestUse(Used, Target.Item.Id);
}

// ------------------------------------------------------------------------------------------------------- Menus and dialogs

void UQMScreen::OpenItemMenu(const FQMItemContext& Item, const FSlateRect& Anchor)
{
	const UQMUISubsystem* UI = GetUI();
	const TArray<FQMItemAction> Actions = GetCommands(Item);
	if (!UI || Actions.Num() == 0)
	{
		return;
	}
	PopupItem = Item;
	UQMDialog* Menu = CreateDialog();
	Menu->bIsMenu = true;
	Menu->SetTitle(Item.Item.GetDisplayName(), GetTheme()->GetNameColor(Item.Item.Definition));

	const UQMUISettings& Settings = UQMUISettings::Get();
	const EQMItemCommand Primary = GetPrimaryCommand(Item);
	const EQMItemCommand Transfer = ResolveCommand(EQMItemCommand::Transfer, Item);
	const auto GetKeyHint = [&](EQMItemCommand Command)
	{
		const FQMKeyBinding* Binding = Command == Primary ? &Settings.PrimaryKey
			: Command == Transfer ? &Settings.TransferKey
			: Command == EQMItemCommand::Move ? &Settings.MoveKey
			: Command == EQMItemCommand::Split ? &Settings.SplitKey
			: Command == EQMItemCommand::Drop ? &Settings.DropKey
			: Command == EQMItemCommand::Favorite ? &Settings.FavoriteKey
			: nullptr;
		if (!Binding || UI->IsUsingGamepad())
		{
			// With a gamepad, the menu is the easier way to reach everything.
			return FText::GetEmpty();
		}
		const FKey Key = UI->GetShownKey(*Binding);
		return Key.IsValid() ? QMUIText::GetKey(Key) : FText::GetEmpty();
	};

	int32 Group = Actions[0].Group;
	for (const FQMItemAction& Action : Actions)
	{
		if (Action.Group != Group)
		{
			Menu->AddSeparator();
			Group = Action.Group;
		}
		Menu->AddEntry(Action.Label, Action.Icon, GetKeyHint(Action.Command), Action.bEnabled, [this, Command = Action.Command, CustomName = Action.CustomName]()
		{
			if (Command != EQMItemCommand::Custom)
			{
				ExecuteCommand(Command, PopupItem);
			}
			else if (RefreshItem(PopupItem))
			{
				OnCustomCommand(CustomName, PopupItem);
			}
		});
	}
	OpenPopup(Menu, Anchor);
}

void UQMScreen::AskForAmount(FAmountQuestion&& Question)
{
	UQMDialog* Dialog = CreateDialog();
	Dialog->SetTitle(Question.Title, GetTheme()->Text);
	if (!Question.Describe)
	{
		Question.Describe = [](int32 Amount) { return FText::AsNumber(Amount); };
	}
	const TSharedRef<int32> Amount = MakeShared<int32>(FMath::Clamp(Question.Initial, 1, Question.Maximum));
	Dialog->AddAmount(Question.Maximum, *Amount, [Amount, Describe = MoveTemp(Question.Describe)](int32 Value)
	{
		*Amount = Value;
		return Describe(Value);
	});
	Dialog->AddButton(LOCTEXT("Cancel", "Cancel"), EQMUIIcon::None, EQMButtonStyle::Normal, nullptr);
	Dialog->AddButton(Question.Button, Question.Icon, Question.Style, [Amount, Action = MoveTemp(Question.Action)]() { Action(*Amount); });
	OpenPopup(Dialog, FSlateRect());
}

void UQMScreen::AskWhetherToDestroy(const FQMItemContext& Item)
{
	PopupItem = Item;
	const auto Destroy = [this](int32 Amount)
	{
		if (RefreshItem(PopupItem))
		{
			GetPlayerInventory()->RequestDestroy(PopupItem.Item.Id, Amount);
		}
	};
	const FText Title = FText::Format(LOCTEXT("DestroyTitle", "Destroy {0}?"), Item.Item.GetDisplayName());
	if (Item.Item.Quantity > 1)
	{
		FAmountQuestion Question;
		Question.Title = Title;
		Question.Button = LOCTEXT("DestroyButton", "Destroy");
		Question.Icon = EQMUIIcon::Trash;
		Question.Style = EQMButtonStyle::Danger;
		Question.Maximum = Item.Item.Quantity;
		Question.Initial = Item.Item.Quantity;
		Question.Action = Destroy;
		AskForAmount(MoveTemp(Question));
		return;
	}
	if (!UQMUISettings::Get().bConfirmDestroying)
	{
		Destroy(1);
		return;
	}
	const bool bFilled = Item.Inventory->GetContainersOfItem(Item.Item.Id).ContainsByPredicate([&Item](const FQMContainerId& Inside) { return Item.Inventory->GetItemsInContainer(Inside).Num() > 0; });
	UQMDialog* Dialog = CreateDialog();
	Dialog->SetTitle(Title, GetTheme()->Text);
	Dialog->AddText(bFilled ? LOCTEXT("DestroyFilled", "It will be gone forever, together with everything inside.") : LOCTEXT("DestroyText", "It will be gone forever."), EQMTextStyle::Body, true);
	UQMWidget* Cancel = Dialog->AddButton(LOCTEXT("Cancel", "Cancel"), EQMUIIcon::None, EQMButtonStyle::Normal, nullptr);
	Dialog->AddButton(LOCTEXT("DestroyButton", "Destroy"), EQMUIIcon::Trash, EQMButtonStyle::Danger, [Destroy]() { Destroy(1); });
	Dialog->SetFirstChoice(Cancel);
	OpenPopup(Dialog, FSlateRect());
}

void UQMScreen::AskWhetherToSalvage(const FQMItemContext& Item)
{
	const UQMFragment_Salvage* Salvage = Item.Item.Definition->FindFragment<UQMFragment_Salvage>();
	if (!Salvage)
	{
		return;
	}
	PopupItem = Item;
	const float Yield = Salvage->Yield * (Salvage->bScaleWithDurability ? Item.Item.GetDurabilityFraction() : 1.f);
	TArray<FQMItemQuantity> Materials = Salvage->Materials;
	for (FQMItemQuantity& Material : Materials)
	{
		Material.Quantity = FMath::RoundToInt32(Material.Quantity * Yield);
	}
	const FText Gain = DescribeQuantities(Materials);

	UQMDialog* Dialog = CreateDialog();
	Dialog->SetTitle(FText::Format(LOCTEXT("SalvageTitle", "Take {0} apart?"), Item.Item.GetDisplayName()), GetTheme()->Text);
	Dialog->AddText(Gain.IsEmpty() ? LOCTEXT("SalvageNothing", "There is nothing left to gain from it.") : FText::Format(LOCTEXT("SalvageGain", "You get {0}."), Gain), EQMTextStyle::Body, true);
	Dialog->AddButton(LOCTEXT("Cancel", "Cancel"), EQMUIIcon::None, EQMButtonStyle::Normal, nullptr);
	Dialog->AddButton(LOCTEXT("SalvageButton", "Take apart"), EQMUIIcon::Recycle, EQMButtonStyle::Danger, [this]()
	{
		if (RefreshItem(PopupItem))
		{
			GetPlayerInventory()->RequestSalvage(PopupItem.Item.Id);
		}
	});
	OpenPopup(Dialog, FSlateRect());
}

void UQMScreen::AskForName(const FQMItemContext& Item)
{
	PopupItem = Item;
	UQMDialog* Dialog = CreateDialog();
	Dialog->SetTitle(FText::Format(LOCTEXT("RenameTitle", "Rename {0}"), Item.Item.GetDisplayName()), GetTheme()->Text);
	UQMTextField* Field = Dialog->AddTextField(Item.Item.GetDisplayName().ToString(), MaxNameLength);
	const auto Rename = [this](const FString& Name)
	{
		if (RefreshItem(PopupItem))
		{
			GetPlayerInventory()->RequestRename(PopupItem.Item.Id, Name);
		}
	};
	Dialog->AddButton(LOCTEXT("Cancel", "Cancel"), EQMUIIcon::None, EQMButtonStyle::Normal, nullptr);
	if (!Item.Item.State.CustomName.IsEmpty())
	{
		Dialog->AddButton(LOCTEXT("RestoreName", "Original name"), EQMUIIcon::None, EQMButtonStyle::Normal, [Rename]() { Rename(FString()); });
	}
	const TWeakObjectPtr<UQMTextField> WeakField(Field);
	Dialog->AddButton(LOCTEXT("RenameButton", "Rename"), EQMUIIcon::Pencil, EQMButtonStyle::Primary, [Rename, WeakField]()
	{
		if (WeakField.IsValid())
		{
			Rename(WeakField->GetValue());
		}
	});
	OpenPopup(Dialog, FSlateRect());
	if (!GetUI()->IsUsingGamepad())
	{
		Field->Accept();
	}
}

void UQMScreen::ShowPage(const FQMItemContext& Item, int32 Page)
{
	const UQMFragment_Readable* Readable = Item.Item.Definition->FindFragment<UQMFragment_Readable>();
	if (!Readable || !Readable->Pages.IsValidIndex(Page))
	{
		return;
	}
	PopupItem = Item;
	const int32 PageCount = Readable->Pages.Num();
	UQMDialog* Dialog = CreateDialog();
	Dialog->SetTitle(Item.Item.GetDisplayName(), GetTheme()->GetNameColor(Item.Item.Definition));
	Dialog->AddText(Readable->Pages[Page], EQMTextStyle::Body, false);
	if (PageCount > 1)
	{
		Dialog->AddText(FText::Format(LOCTEXT("PageNumber", "Page {0} of {1}"), Page + 1, PageCount), EQMTextStyle::Small, true);
	}
	const auto AddTurn = [&](const FText& Label, EQMUIIcon Icon, int32 Target, EQMButtonStyle Style)
	{
		UQMWidget* Button = Dialog->AddButton(Label, Icon, Style, [this, Target]() { ShowPage(PopupItem, Target); });
		Button->SetIsEnabled(Target >= 0 && Target < PageCount);
		return Button;
	};
	UQMWidget* First = nullptr;
	if (PageCount > 1)
	{
		UQMWidget* Previous = AddTurn(LOCTEXT("PreviousPage", "Previous"), EQMUIIcon::ArrowLeft, Page - 1, EQMButtonStyle::Normal);
		UQMWidget* Next = AddTurn(LOCTEXT("NextPage", "Next"), EQMUIIcon::ArrowRight, Page + 1, Page + 1 < PageCount ? EQMButtonStyle::Primary : EQMButtonStyle::Normal);
		First = Page + 1 < PageCount ? Next : Previous;
	}
	UQMWidget* Close = Dialog->AddButton(LOCTEXT("CloseButton", "Close"), EQMUIIcon::None, Page + 1 < PageCount ? EQMButtonStyle::Normal : EQMButtonStyle::Primary, nullptr);
	Dialog->SetFirstChoice(First ? First : Close);
	OpenPopup(Dialog, FSlateRect());
}

void UQMScreen::Inspect(const FQMItemContext& Item)
{
	UQMPreviewView* Preview = Make<UQMPreviewView>();
	if (!Preview->ShowItem(Item.Item.Definition))
	{
		return;
	}
	PopupItem = Item;
	UQMDialog* Dialog = CreateDialog();
	Dialog->SetTitle(Item.Item.GetDisplayName(), GetTheme()->GetNameColor(Item.Item.Definition));
	Dialog->AddContent(MakeSized(Preview, 420.f, 420.f), FMargin(0.f, 6.f));
	if (!Item.Item.Definition->Description.IsEmpty())
	{
		Dialog->AddText(Item.Item.Definition->Description, EQMTextStyle::Body, true);
	}
	Dialog->AddButton(LOCTEXT("CloseButton", "Close"), EQMUIIcon::None, EQMButtonStyle::Primary, nullptr);
	OpenPopup(Dialog, FSlateRect());
}

// ----------------------------------------------------------------------------------------------------------- Moving items

bool UQMScreen::BeginCarry(const FQMItemContext& Item, int32 Quantity, bool bWithMouse)
{
	FQMItemContext Source = Item;
	if (!RefreshItem(Source) || !Source.Inventory || Popup)
	{
		return false;
	}
	CancelCarry();
	TargetingItem = FQMItemContext();
	Carried.Source = Source;
	// Vendors sell single units unless the player asks for more.
	Carried.Quantity = Source.Vendor && !Source.bBuyback ? 1 : (Quantity < Source.Item.Quantity ? Quantity : 0);
	const FQMInventoryEntry* Entry = !Source.Vendor && !Source.bOffered ? Source.Inventory->FindEntry(Source.Item.Id) : nullptr;
	Carried.Rotation = Entry ? Entry->Rotation : 0;
	bCarriedByMouse = bWithMouse;
	bOverBackground = false;
	bTooltipDirty = true;
	bHintsDirty = true;
	PlayThemeSound(GetTheme()->GrabSound);
	return true;
}

void UQMScreen::EndCarry()
{
	Carried = FQMCarriedItem();
	bCarriedByMouse = false;
	bOverBackground = false;
	bTooltipDirty = true;
	bHintsDirty = true;
}

void UQMScreen::CancelCarry()
{
	const bool bDragging = Carried.IsValid() && bCarriedByMouse;
	EndCarry();
	if (bDragging && FSlateApplication::Get().IsDragDropping())
	{
		FSlateApplication::Get().CancelDragDrop();
	}
}

FVector2f UQMScreen::GetCarriedSize() const
{
	const UQMUITheme& Theme = *GetTheme();
	const UQMItemDefinition* Definition = Carried.Source.Item.Definition;
	const UQMContainerView* View = Cast<UQMContainerView>(ActiveWidget.Get());
	const UQMInventoryComponent* Inventory = View ? View->GetInventory() : ToRawPtr(Carried.Source.Inventory);
	const FQMContainerConfig* Config = Inventory ? Inventory->FindContainer(View ? View->GetContainer() : Carried.Source.Slot.Container) : nullptr;
	FIntPoint Cells(1, 1);
	if (Config && Config->Layout == EQMContainerLayout::Grid && Definition)
	{
		Cells = Definition->GetFootprint(static_cast<uint8>(Carried.Rotation)).Size;
	}
	const FVector2f Size(Cells.X * (Theme.SlotSize + Theme.SlotSpacing) - Theme.SlotSpacing, Cells.Y * (Theme.SlotSize + Theme.SlotSpacing) - Theme.SlotSpacing);

	// The panels may be smaller than usual to fit into the window.
	const float PanelScale = InventoryPanel ? InventoryPanel->GetCachedGeometry().Scale : 0.f;
	const float ScreenScale = GetCachedGeometry().Scale;
	return PanelScale > 0.f && ScreenScale > 0.f ? Size * (PanelScale / ScreenScale) : Size;
}

EQMResult UQMScreen::PreviewPlacing(UQMInventoryComponent* Target, const FQMSlotRef& TargetSlot) const
{
	const FQMItemContext& Source = Carried.Source;
	UQMInventoryComponent* Player = GetPlayerInventory();
	if (!Carried.IsValid() || !Player || !Target)
	{
		return EQMResult::InvalidRequest;
	}
	if (Source.Vendor || Source.bOffered)
	{
		// Purchases go wherever there is space.
		if (Target != Player)
		{
			return EQMResult::NotAccepted;
		}
		if (Source.bOffered)
		{
			return EQMResult::Success;
		}
		if (Source.bBuyback)
		{
			return QMCurrency::Count(*Player, Source.Vendor->Currency) >= Source.Price ? EQMResult::Success : EQMResult::NotEnoughMoney;
		}
		return Source.Vendor->CanBuy(Player, Source.Item.Id, Carried.GetUnits()).Code;
	}
	return Target->PreviewMove(Source.Inventory, Source.Item.Id, TargetSlot, Carried.Quantity, Carried.Rotation, Player);
}

bool UQMScreen::PlaceCarried(UQMInventoryComponent* Target, const FQMSlotRef& TargetSlot)
{
	UQMInventoryComponent* Player = GetPlayerInventory();
	const EQMResult Result = PreviewPlacing(Target, TargetSlot);
	if (Result == EQMResult::NothingToDo)
	{
		EndCarry();
		return true;
	}
	if (!Player || !IsAccepted(Result))
	{
		PlayThemeSound(GetTheme()->ErrorSound);
		return false;
	}
	const FQMCarriedItem Item = Carried;
	EndCarry();
	if (Item.Source.Vendor && !Item.Source.bBuyback)
	{
		ExecuteCommand(GetMaxPurchase(Item.Source) > 1 ? EQMItemCommand::BuyAmount : EQMItemCommand::Buy, Item.Source);
	}
	else if (Item.Source.Vendor || Item.Source.bOffered)
	{
		ExecuteCommand(EQMItemCommand::Transfer, Item.Source);
	}
	else
	{
		PlayThemeSound(GetTheme()->PlaceSound);
		Player->RequestMove(Item.Source.Inventory, Item.Source.Item.Id, Target, TargetSlot, Item.Quantity, Item.Rotation);
	}
	return true;
}

bool UQMScreen::PlaceCarriedOnSubject()
{
	UQMInventoryComponent* Player = GetPlayerInventory();
	const FQMCarriedItem Item = Carried;
	if (!Item.IsValid() || !Player)
	{
		return false;
	}
	EndCarry();
	if (Item.Source.Vendor || Item.Source.bOffered || Item.Source.Inventory != Player)
	{
		// Goods were put back, or something was moved within the offer.
		return Item.Source.Vendor || Item.Source.bOffered;
	}
	if (UQMVendorComponent* Vendor = Cast<UQMVendorComponent>(ShownSubject))
	{
		Player->RequestSell(Vendor, Item.Source.Item.Id, Item.Quantity, Vendor->GetSellPrice(Item.Source.Item, Player, Item.GetUnits()));
		return true;
	}
	if (AQMTradeSession* Trade = Cast<AQMTradeSession>(ShownSubject))
	{
		PlayThemeSound(GetTheme()->PlaceSound);
		Player->RequestOfferItem(Trade, Item.Source.Item.Id, Item.Quantity);
		return true;
	}
	return false;
}

void UQMScreen::RotateCarried()
{
	const int32 Turns = Carried.Source.Item.Definition ? Carried.Source.Item.Definition->GetRotationCount() : 1;
	if (Turns > 1)
	{
		Carried.Rotation = (Carried.Rotation + 1) % Turns;
		bTooltipDirty = true;
		PlayThemeSound(GetTheme()->ClickSound);
	}
}

void UQMScreen::DropCarried()
{
	const FQMCarriedItem Item = Carried;
	EndCarry();
	UQMInventoryComponent* Player = GetPlayerInventory();
	if (Item.IsValid() && Player && Item.Source.Inventory == Player && !Item.Source.Vendor && !Item.Source.bOffered)
	{
		Player->RequestDrop(Item.Source.Item.Id, Item.Quantity);
	}
}

#undef LOCTEXT_NAMESPACE
