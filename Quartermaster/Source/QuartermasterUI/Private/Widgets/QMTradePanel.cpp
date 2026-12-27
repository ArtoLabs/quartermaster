// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMTradePanel.h"

#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Inventory/QMInventoryComponent.h"
#include "QMUITheme.h"
#include "Trade/QMTradeSession.h"
#include "Widgets/QMButton.h"
#include "Widgets/QMItemList.h"
#include "Widgets/QMScreen.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	constexpr int32 OfferColumns = 6;
	constexpr float AcceptDelaySeconds = 1.5f;
}

void UQMTradePanel::BuildTree()
{
	UVerticalBox* Box = Make<UVerticalBox>();
	TitleText = MakeText(FText::GetEmpty(), EQMTextStyle::Title);
	Add(Box, TitleText);

	const auto AddSide = [this, Box](const FText& Name, TObjectPtr<UTextBlock>& Status, TObjectPtr<UQMItemList>& List)
	{
		UHorizontalBox* Header = Make<UHorizontalBox>();
		Add(Header, MakeText(Name, EQMTextStyle::Heading), 1.f);
		Status = MakeText(FText::GetEmpty(), EQMTextStyle::Body, true);
		Add(Header, Status);
		Add(Box, Header, 0.f, FMargin(0.f, 20.f, 0.f, 8.f));
		List = Make<UQMItemList>();
		Add(Box, List, 0.f, FMargin(0.f), HAlign_Left);
	};
	AddSide(LOCTEXT("TheirOffer", "You receive"), TheirStatusText, TheirOffer);
	AddSide(LOCTEXT("OwnOffer", "You give"), OwnStatusText, OwnOffer);

	HintText = MakeText(FText::GetEmpty(), EQMTextStyle::Small, true);
	SetWrapWidth(HintText, 430.f);
	HintText->SetAutoWrapText(true);
	Add(Box, HintText, 1.f, FMargin(0.f, 14.f));
	UHorizontalBox* Footer = Make<UHorizontalBox>();
	CancelButton = Make<UQMButton>();
	Add(Footer, CancelButton);
	Add(Footer, MakeGap(1.f, 1.f), 1.f);
	AcceptButton = Make<UQMButton>();
	Add(Footer, AcceptButton);
	Add(Box, Footer);
	WidgetTree->RootWidget = MakePanel(Box);
}

void UQMTradePanel::HandleTreeReady()
{
	if (TheirOffer)
	{
		TheirOffer->ShowAsSlots(OfferColumns, OfferColumns * 2);
	}
	if (OwnOffer)
	{
		OwnOffer->ShowAsSlots(OfferColumns, OfferColumns * 2);
		OwnOffer->OnDropped.BindWeakLambda(this, [this]()
		{
			UQMScreen* Screen = GetScreen();
			return Screen && Screen->PlaceCarriedOnSubject();
		});
	}
	if (AcceptButton)
	{
		AcceptButton->Setup(LOCTEXT("AcceptTrade", "Accept"), EQMUIIcon::Check, EQMButtonStyle::Primary);
		AcceptButton->OnPressed.AddWeakLambda(this, [this]()
		{
			UQMInventoryComponent* Player = GetPlayerInventory();
			const FQMTradeSide* Side = Player && IsValid(Trade) ? Trade->FindSide(Player) : nullptr;
			if (Side && Trade->IsWaitingFor(Player))
			{
				Player->RequestAnswerTrade(Trade, true);
			}
			else if (Side)
			{
				Player->RequestAcceptTrade(Trade, !Side->bAccepted);
			}
		});
	}
	if (CancelButton)
	{
		CancelButton->Setup(LOCTEXT("CancelTrade", "Cancel"), EQMUIIcon::Close);
		CancelButton->OnPressed.AddWeakLambda(this, [this]()
		{
			if (UQMInventoryComponent* Player = GetPlayerInventory(); Player && IsValid(Trade))
			{
				if (Trade->IsWaitingFor(Player))
				{
					Player->RequestAnswerTrade(Trade, false);
				}
				else
				{
					Player->RequestCancelTrade(Trade);
				}
			}
		});
	}
}

void UQMTradePanel::SetTrade(AQMTradeSession* NewTrade)
{
	EnsureTree();
	if (IsValid(Trade))
	{
		Trade->OnTradeChanged.RemoveDynamic(this, &UQMTradePanel::HandleTradeChanged);
	}
	Trade = NewTrade;
	ShownRevision = INDEX_NONE;
	AcceptDelay = 0.f;
	if (IsValid(Trade))
	{
		Trade->OnTradeChanged.AddDynamic(this, &UQMTradePanel::HandleTradeChanged);
	}
	Refresh();
}

void UQMTradePanel::NativeDestruct()
{
	if (IsValid(Trade))
	{
		Trade->OnTradeChanged.RemoveDynamic(this, &UQMTradePanel::HandleTradeChanged);
	}
	Super::NativeDestruct();
}

void UQMTradePanel::HandleTradeChanged(AQMTradeSession* ChangedTrade)
{
	bDirty = true;
}

void UQMTradePanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (AcceptDelay > 0.f)
	{
		AcceptDelay -= InDeltaTime;
		bDirty |= AcceptDelay <= 0.f;
	}
	if (bDirty)
	{
		Refresh();
	}
}

void UQMTradePanel::ShowOffer(UQMItemList* List, const FQMTradeSide& Side, bool bOwn)
{
	if (!List)
	{
		return;
	}
	TArray<FQMListItem> Items;
	for (const FQMItemInstance& Item : Side.Offer)
	{
		FQMListItem& ListItem = Items.AddDefaulted_GetRef();
		ListItem.Item.Item = Item;
		ListItem.Item.Inventory = bOwn ? Side.Inventory : nullptr;
		ListItem.Item.bOffered = bOwn;
	}
	List->SetItems(Items);
}

void UQMTradePanel::Refresh()
{
	bDirty = false;
	const UQMInventoryComponent* Player = GetPlayerInventory();
	const FQMTradeSide* Own = IsValid(Trade) ? Trade->FindSide(Player) : nullptr;
	const FQMTradeSide* Other = IsValid(Trade) ? Trade->FindOtherSide(Player) : nullptr;
	if (!Own || !Other)
	{
		return;
	}
	const UQMUITheme& Theme = *GetTheme();
	const FText OtherName = Other->Inventory ? Other->Inventory->GetInventoryName() : LOCTEXT("OtherPlayer", "Other player");
	const bool bActive = Trade->GetState() == EQMTradeState::Active;
	const bool bAnswerNeeded = Trade->IsWaitingFor(Player);
	SetText(TitleText, FText::Format(LOCTEXT("TradeWith", "Trade with {0}"), OtherName));
	ShowOffer(TheirOffer, *Other, false);
	ShowOffer(OwnOffer, *Own, true);

	if (ShownRevision != INDEX_NONE && ShownRevision != Trade->GetRevision() && bActive)
	{
		AcceptDelay = AcceptDelaySeconds;
	}
	ShownRevision = Trade->GetRevision();

	const auto ShowStatus = [&](UTextBlock* Block, bool bAccepted)
	{
		SetText(Block, !bActive ? FText::GetEmpty() : (bAccepted ? LOCTEXT("Agreed", "Agrees") : LOCTEXT("NotAgreed", "Not yet agreed")));
		if (Block)
		{
			Block->SetColorAndOpacity(bAccepted ? Theme.Positive : Theme.MutedText);
		}
	};
	ShowStatus(TheirStatusText, Other->bAccepted);
	ShowStatus(OwnStatusText, Own->bAccepted);

	FText Hint;
	if (bAnswerNeeded)
	{
		Hint = FText::Format(LOCTEXT("WantsToTrade", "{0} wants to trade with you."), OtherName);
	}
	else if (!bActive)
	{
		Hint = FText::Format(LOCTEXT("WaitingForAnswer", "Waiting for {0} to answer."), OtherName);
	}
	else if (Own->bAccepted)
	{
		Hint = FText::Format(LOCTEXT("WaitingForAgreement", "Waiting for {0} to agree."), OtherName);
	}
	else
	{
		Hint = LOCTEXT("TradeHelp", "Drag items here to offer them. The items change hands as soon as both agree. Changing an offer takes back both agreements.");
	}
	SetText(HintText, Hint);

	if (AcceptButton)
	{
		const bool bEmpty = Own->Offer.Num() == 0 && Other->Offer.Num() == 0;
		AcceptButton->SetLabel(bAnswerNeeded ? LOCTEXT("AcceptInvitation", "Accept invitation") : (Own->bAccepted ? LOCTEXT("TakeBack", "Take back") : LOCTEXT("AcceptTrade", "Accept")));
		AcceptButton->SetIsEnabled(bAnswerNeeded || (bActive && !bEmpty && (AcceptDelay <= 0.f || Own->bAccepted)));
	}
	if (CancelButton)
	{
		CancelButton->SetLabel(bAnswerNeeded ? LOCTEXT("Decline", "Decline") : LOCTEXT("CancelTrade", "Cancel"));
	}
}

UQMWidget* UQMTradePanel::GetFirstView() const
{
	const UQMInventoryComponent* Player = GetPlayerInventory();
	return IsValid(Trade) && Trade->IsWaitingFor(Player) ? static_cast<UQMWidget*>(AcceptButton) : OwnOffer;
}

#undef LOCTEXT_NAMESPACE
