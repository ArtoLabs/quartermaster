// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMVendorPanel.h"

#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "QMUITheme.h"
#include "Trade/QMCurrency.h"
#include "Trade/QMVendorComponent.h"
#include "Widgets/QMButton.h"
#include "Widgets/QMItemList.h"
#include "Widgets/QMMoneyView.h"
#include "Widgets/QMScreen.h"
#include "Widgets/QMTextField.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

void UQMVendorPanel::BuildTree()
{
	UVerticalBox* Box = Make<UVerticalBox>();
	UHorizontalBox* Header = Make<UHorizontalBox>();
	TitleText = MakeText(FText::GetEmpty(), EQMTextStyle::Title);
	Add(Header, TitleText, 1.f);
	MoneyView = Make<UQMMoneyView>();
	Add(Header, MoneyView, 0.f, FMargin(10.f, 4.f, 0.f, 0.f));
	Add(Box, Header);

	UHorizontalBox* Tools = Make<UHorizontalBox>();
	GoodsTab = Make<UQMButton>();
	Add(Tools, GoodsTab);
	BuybackTab = Make<UQMButton>();
	Add(Tools, BuybackTab, 0.f, FMargin(4.f, 0.f, 10.f, 0.f));
	SearchField = Make<UQMTextField>();
	Add(Tools, SearchField, 1.f);
	Add(Box, Tools, 0.f, FMargin(0.f, 16.f, 0.f, 0.f));

	UScrollBox* ScrollBox = MakeScrollBox();
	GoodsList = Make<UQMItemList>();
	ScrollBox->AddChild(GoodsList);
	Add(Box, ScrollBox, 1.f, FMargin(0.f, 12.f, 0.f, 0.f));

	Add(Box, MakeLine(), 0.f, FMargin(0.f, 10.f));
	UHorizontalBox* Footer = Make<UHorizontalBox>();
	SellJunkButton = Make<UQMButton>();
	Add(Footer, SellJunkButton);
	Add(Footer, MakeText(LOCTEXT("DropToSell", "Drag items here to sell them"), EQMTextStyle::Small, true), 1.f, FMargin(12.f, 0.f, 0.f, 0.f));
	Add(Box, Footer);
	WidgetTree->RootWidget = MakePanel(Box);
}

void UQMVendorPanel::HandleTreeReady()
{
	const auto ShowBuyback = [this](bool bBuyback) { return FSimpleDelegate::CreateWeakLambda(this, [this, bBuyback]() { bShowsBuyback = bBuyback; bDirty = true; }); };
	if (GoodsTab)
	{
		GoodsTab->Setup(LOCTEXT("Goods", "Goods"), EQMUIIcon::Cart, EQMButtonStyle::Quiet);
		GoodsTab->OnPressed.Add(ShowBuyback(false));
	}
	if (BuybackTab)
	{
		BuybackTab->Setup(LOCTEXT("Buyback", "Buy back"), EQMUIIcon::Clock, EQMButtonStyle::Quiet);
		BuybackTab->OnPressed.Add(ShowBuyback(true));
	}
	if (SearchField)
	{
		SearchField->Setup(LOCTEXT("Search", "Search"), EQMUIIcon::Search, 60);
		SearchField->OnEdited.BindWeakLambda(this, [this](const FString& Text)
		{
			SearchText = Text;
			bDirty = true;
		});
	}
	if (SellJunkButton)
	{
		SellJunkButton->Setup(LOCTEXT("SellJunk", "Sell junk"), EQMUIIcon::Junk);
		SellJunkButton->HelpText = LOCTEXT("SellJunkHelp", "Sells everything you have marked as junk");
		SellJunkButton->OnPressed.AddWeakLambda(this, [this]()
		{
			if (IsValid(Vendor) && IsValid(Customer))
			{
				Customer->RequestSellJunk(Vendor);
			}
		});
	}
	if (GoodsList)
	{
		GoodsList->OnDropped.BindWeakLambda(this, [this]()
		{
			UQMScreen* Screen = GetScreen();
			return Screen && Screen->PlaceCarriedOnSubject();
		});
	}
}

void UQMVendorPanel::Bind(bool bBind)
{
	if (IsValid(Vendor))
	{
		Vendor->OnVendorChanged.RemoveDynamic(this, &UQMVendorPanel::HandleVendorChanged);
	}
	if (IsValid(Customer))
	{
		Customer->OnInventoryChanged.RemoveDynamic(this, &UQMVendorPanel::HandleCustomerChanged);
	}
	if (bBind)
	{
		Customer = GetPlayerInventory();
		if (IsValid(Vendor))
		{
			Vendor->OnVendorChanged.AddDynamic(this, &UQMVendorPanel::HandleVendorChanged);
		}
		if (IsValid(Customer))
		{
			Customer->OnInventoryChanged.AddDynamic(this, &UQMVendorPanel::HandleCustomerChanged);
		}
	}
}

void UQMVendorPanel::SetVendor(UQMVendorComponent* NewVendor)
{
	EnsureTree();
	Bind(false);
	Vendor = NewVendor;
	bShowsBuyback = false;
	Bind(true);
	Refresh();
}

void UQMVendorPanel::NativeDestruct()
{
	Bind(false);
	Super::NativeDestruct();
}

void UQMVendorPanel::HandleVendorChanged(UQMVendorComponent* ChangedVendor)
{
	bDirty = true;
}

void UQMVendorPanel::HandleCustomerChanged(UQMInventoryComponent* ChangedInventory)
{
	// Prices turn red when the money runs out.
	bDirty = true;
}

void UQMVendorPanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bDirty)
	{
		Refresh();
	}
}

void UQMVendorPanel::Refresh()
{
	bDirty = false;
	if (!IsValid(Vendor) || !IsValid(Customer) || !GoodsList)
	{
		return;
	}
	const UQMUITheme& Theme = *GetTheme();
	SetText(TitleText, Vendor->GetVendorName());
	if (MoneyView)
	{
		MoneyView->SetMoney(Vendor->GetMoney(), Vendor->Currency, Theme.Accent);
		SetShown(MoneyView, Vendor->bLimitedMoney, ESlateVisibility::HitTestInvisible);
	}
	const int64 Money = QMCurrency::Count(*Customer, Vendor->Currency);

	const TArray<FQMBuybackItem> Buyback = Vendor->GetBuybackItems(Customer);
	if (GoodsTab)
	{
		GoodsTab->SetSelected(!bShowsBuyback);
	}
	if (BuybackTab)
	{
		BuybackTab->SetSelected(bShowsBuyback);
		BuybackTab->SetLabel(Buyback.Num() > 0 ? FText::Format(LOCTEXT("BuybackCount", "Buy back ({0})"), Buyback.Num()) : LOCTEXT("Buyback", "Buy back"));
	}
	if (SellJunkButton)
	{
		const bool bHasJunk = Customer->GetEntries().ContainsByPredicate([](const FQMInventoryEntry& Entry) { return Entry.Item.HasFlag(EQMItemFlags::Junk); });
		SellJunkButton->SetIsEnabled(bHasJunk && Vendor->bBuysItems);
	}

	TArray<FQMListItem> Items;
	const auto AddItem = [&](const FQMItemInstance& Item, int64 Price, bool bAvailable) -> FQMListItem&
	{
		FQMListItem& ListItem = Items.AddDefaulted_GetRef();
		ListItem.Item.Item = Item;
		ListItem.Item.Inventory = Vendor->GetStock();
		ListItem.Item.Vendor = Vendor;
		ListItem.Item.Price = Price;
		ListItem.Price = Price;
		ListItem.Currency = Vendor->Currency;
		ListItem.DetailColor = Price > Money ? Theme.Negative : Theme.Accent;
		ListItem.bAvailable = bAvailable;
		return ListItem;
	};
	FQMItemFilter Filter;
	Filter.Text = SearchText;
	if (bShowsBuyback)
	{
		for (const FQMBuybackItem& Sold : Buyback)
		{
			if (Filter.Matches(Sold.Item))
			{
				AddItem(Sold.Item, Sold.Price, true).Item.bBuyback = true;
			}
		}
	}
	else
	{
		for (const FQMInventoryEntry& Entry : Vendor->GetItemsForSale())
		{
			if (!Filter.Matches(Entry.Item))
			{
				continue;
			}
			const EQMResult CanBuy = Vendor->CanBuy(Customer, Entry.Item.Id, 1).Code;
			FQMListItem& ListItem = AddItem(Entry.Item, Vendor->GetBuyPrice(Entry.Item, Customer, 1), CanBuy == EQMResult::Success || CanBuy == EQMResult::NotEnoughMoney);
			ListItem.Item.Slot = Entry.Slot;
			if (Vendor->HasUnlimitedStock(Entry.Item.Definition))
			{
				ListItem.Label = Entry.Item.GetDisplayName();
			}
		}
	}
	GoodsList->SetEmptyText(!SearchText.IsEmpty() ? LOCTEXT("NoMatches", "Nothing found") : (bShowsBuyback ? LOCTEXT("NothingToBuyBack", "You have not sold anything") : LOCTEXT("SoldOut", "Sold out")));
	GoodsList->SetItems(Items);
}

UQMWidget* UQMVendorPanel::GetFirstView() const
{
	return GoodsList;
}

#undef LOCTEXT_NAMESPACE
