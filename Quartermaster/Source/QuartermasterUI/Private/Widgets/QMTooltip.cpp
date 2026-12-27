// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMTooltip.h"

#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "Items/QMItemSet.h"
#include "QMSettings.h"
#include "QMUITheme.h"
#include "Trade/QMCurrency.h"
#include "Trade/QMVendorComponent.h"
#include "Widgets/QMMoneyView.h"
#include "Widgets/QMScreen.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	constexpr float TooltipWidth = 290.f;

	using FQMModifierKey = TPair<FGameplayTag, EQMModifierOp>;

	/** All modifiers of an item, with those for the same stat added up. */
	TMap<FQMModifierKey, float> GetCombinedModifiers(const FQMItemInstance& Item)
	{
		TArray<FQMStatModifier> Modifiers;
		Item.GetStatModifiers(Modifiers);
		TMap<FQMModifierKey, float> Result;
		for (const FQMStatModifier& Modifier : Modifiers)
		{
			float* Value = Result.Find(FQMModifierKey(Modifier.Stat, Modifier.Operation));
			if (!Value)
			{
				Result.Add(FQMModifierKey(Modifier.Stat, Modifier.Operation), Modifier.Value);
			}
			else if (Modifier.Operation == EQMModifierOp::Multiply)
			{
				*Value *= Modifier.Value;
			}
			else
			{
				*Value += Modifier.Value;
			}
		}
		return Result;
	}

	FQMStatModifier MakeModifier(const FQMModifierKey& Key, float Value)
	{
		FQMStatModifier Modifier;
		Modifier.Stat = Key.Key;
		Modifier.Operation = Key.Value;
		Modifier.Value = Value;
		return Modifier;
	}
}

void UQMTooltip::BuildTree()
{
	const UQMUITheme& Theme = *GetTheme();
	ContentBox = Make<UVerticalBox>();
	USizeBox* Frame = Make<USizeBox>();
	Frame->SetMaxDesiredWidth(TooltipWidth);
	Frame->SetContent(ContentBox);
	UBorder* Panel = MakePanel(Frame);
	Panel->SetPadding(FMargin(Theme.PanelPadding * 0.75f));
	FSlateBrush Background = Theme.MakePanelBrush();
	Background.TintColor = Background.TintColor.GetSpecifiedColor().CopyWithNewOpacity(FMath::Max(Theme.Panel.A, 0.98f));
	Panel->SetBrush(Background);
	WidgetTree->RootWidget = Panel;
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

UTextBlock* UQMTooltip::AddText(const FText& Text, EQMTextStyle Style, const FLinearColor& Color, float SpaceAbove)
{
	UTextBlock* Block = MakeText(Text, Style, Color);
	SetWrapWidth(Block, TooltipWidth - 4.f);
	Add(ContentBox, Block, 0.f, FMargin(0.f, SpaceAbove, 0.f, 1.f));
	return Block;
}

void UQMTooltip::AddLine(const FText& Label, const FText& Value, FLinearColor Color)
{
	if (!ContentBox)
	{
		return;
	}
	if (Label.IsEmpty() || Value.IsEmpty())
	{
		AddText(Label.IsEmpty() ? Value : Label, EQMTextStyle::Body, Color);
		return;
	}
	UHorizontalBox* Row = Make<UHorizontalBox>();
	Add(Row, MakeText(Label, EQMTextStyle::Body, true), 0.f, FMargin(0.f, 0.f, 14.f, 0.f), VAlign_Top);
	UTextBlock* ValueText = MakeText(Value, EQMTextStyle::Body, Color);
	ValueText->SetJustification(ETextJustify::Right);
	ValueText->SetAutoWrapText(true);
	Add(Row, ValueText, 1.f, FMargin(0.f), VAlign_Top);
	Add(ContentBox, MakeSized(Row, TooltipWidth, 0.f), 0.f, FMargin(0.f, 1.f));
}

void UQMTooltip::AddSeparator()
{
	Add(ContentBox, MakeSized(MakeLine(), TooltipWidth, 0.f), 0.f, FMargin(0.f, 7.f));
}

void UQMTooltip::ShowText(const FText& Text)
{
	EnsureTree();
	if (ContentBox)
	{
		ContentBox->ClearChildren();
		AddText(Text, EQMTextStyle::Body, GetTheme()->Text);
	}
}

void UQMTooltip::ShowItem(const FQMItemContext& Context, const FText& Caption, const FQMItemInstance* CompareWith)
{
	EnsureTree();
	const FQMItemInstance& Item = Context.Item;
	if (!ContentBox || !Item.Definition)
	{
		return;
	}
	ContentBox->ClearChildren();
	const UQMUITheme& Theme = *GetTheme();
	const UQMItemDefinition& Definition = *Item.Definition;
	const FQMRarity& Rarity = UQMSettings::Get().GetRarity(Definition.Rarity);

	if (!Caption.IsEmpty())
	{
		AddText(Caption, EQMTextStyle::Small, Theme.Accent);
	}
	const FText Name = Item.Quantity > 1 ? FText::Format(LOCTEXT("NameAndQuantity", "{0}  \u00d7{1}"), Item.GetDisplayName(), Item.Quantity) : Item.GetDisplayName();
	AddText(Name, EQMTextStyle::Heading, Theme.GetNameColor(&Definition));

	TArray<FText> Kind;
	if (!Item.State.CustomName.IsEmpty())
	{
		Kind.Add(Definition.DisplayName);
	}
	if (Definition.Rarity.IsValid())
	{
		Kind.Add(Rarity.DisplayName);
	}
	if (Definition.Category.IsValid())
	{
		Kind.Add(QMUIText::GetCategoryName(Definition.Category));
	}
	if (Item.State.Level > 0)
	{
		Kind.Add(FText::Format(LOCTEXT("ItemLevel", "Level {0}"), Item.State.Level));
	}
	if (Kind.Num() > 0)
	{
		AddText(FText::Join(INVTEXT("  \u00b7  "), Kind), EQMTextStyle::Small, Theme.MutedText, 1.f);
	}

	const int32 HeaderCount = ContentBox->GetChildrenCount();
	AddSeparator();
	const int32 BodyStart = ContentBox->GetChildrenCount();
	AddStats(Item, CompareWith);
	TArray<FQMTooltipLine> Lines;
	for (const UQMItemFragment* Fragment : Definition.Fragments)
	{
		if (Fragment)
		{
			Fragment->AppendTooltip(Item, Lines);
		}
	}
	for (const FQMTooltipLine& Line : Lines)
	{
		AddLine(Line.Label, Line.Value, Line.Color == FLinearColor::White ? Theme.Text : Line.Color);
	}
	if (Item.State.ShelfLife.IsPerishable() && Context.Inventory)
	{
		const float Seconds = Item.State.ShelfLife.GetTimeUntilSpoiled(Context.Inventory->GetServerTime());
		const UQMFragment_Perishable* Perishable = Definition.FindFragment<UQMFragment_Perishable>();
		const bool bSoon = Perishable && Item.State.ShelfLife.GetRemaining(Context.Inventory->GetServerTime()) < Perishable->ShelfLife * 0.25f;
		AddLine(LOCTEXT("SpoilsIn", "Spoils in"), Seconds < 0.f ? LOCTEXT("NeverSpoilsHere", "Never in here") : QMUIText::GetDuration(Seconds), bSoon ? Theme.Warning : Theme.Text);
	}
	if (Definition.FindFragment<UQMFragment_Bag>() && Context.Inventory)
	{
		for (const FQMContainerId& Inside : Context.Inventory->GetContainersOfItem(Item.Id))
		{
			const int32 Slots = Context.Inventory->GetSlotCount(Inside);
			if (Slots > 0 && Inside.Tag != QMTags::Container_Sockets)
			{
				AddLine(LOCTEXT("BagContents", "Contents"), FText::Format(LOCTEXT("SlotsUsed", "{0} of {1} slots"), Slots - Context.Inventory->GetFreeSlotCount(Inside), Slots), Theme.Text);
			}
		}
	}
	AddSockets(Context);
	AddSetBonuses(Context);
	if (ContentBox->GetChildrenCount() == BodyStart)
	{
		// Nothing to separate.
		ContentBox->RemoveChildAt(HeaderCount);
	}
	if (!Definition.Description.IsEmpty())
	{
		AddText(Definition.Description, EQMTextStyle::Body, Theme.MutedText, 8.f);
	}
	AddNotes(Context);
	AddFooter(Context);
	OnItemShown(Context);
}

void UQMTooltip::AddStats(const FQMItemInstance& Item, const FQMItemInstance* CompareWith)
{
	const UQMUITheme& Theme = *GetTheme();
	const UQMSettings& Settings = UQMSettings::Get();
	const TMap<FQMModifierKey, float> Own = GetCombinedModifiers(Item);
	const TMap<FQMModifierKey, float> Other = CompareWith ? GetCombinedModifiers(*CompareWith) : TMap<FQMModifierKey, float>();

	const auto AddStat = [&](const FQMModifierKey& Key, const FText& Text, const FLinearColor& Color, float Difference)
	{
		UHorizontalBox* Row = Make<UHorizontalBox>();
		Add(Row, MakeText(Text, EQMTextStyle::Body, Color), 1.f);
		if (CompareWith && Key.Value != EQMModifierOp::Multiply && !FMath::IsNearlyZero(Difference, 0.001f))
		{
			const FQMStatDisplay* Display = Settings.FindStatDisplay(Key.Key);
			const bool bBetter = (Difference > 0.f) == (!Display || Display->bHigherIsBetter);
			Add(Row, MakeText(Settings.FormatModifierValue(MakeModifier(Key, Difference)), EQMTextStyle::Body, bBetter ? Theme.Positive : Theme.Negative));
		}
		Add(ContentBox, MakeSized(Row, TooltipWidth, 0.f), 0.f, FMargin(0.f, 1.f));
	};
	for (const TPair<FQMModifierKey, float>& Pair : Own)
	{
		AddStat(Pair.Key, Settings.FormatModifier(MakeModifier(Pair.Key, Pair.Value)), Theme.Text, Pair.Value - Other.FindRef(Pair.Key));
	}
	for (const TPair<FQMModifierKey, float>& Pair : Other)
	{
		if (!Own.Contains(Pair.Key))
		{
			AddStat(Pair.Key, Settings.GetStatName(Pair.Key.Key), Theme.MutedText, -Pair.Value);
		}
	}
}

void UQMTooltip::AddSockets(const FQMItemContext& Context)
{
	const UQMFragment_Sockets* Sockets = Context.Item.Definition->FindFragment<UQMFragment_Sockets>();
	if (!Sockets || Sockets->Sockets.Num() == 0)
	{
		return;
	}
	const UQMUITheme& Theme = *GetTheme();
	const FQMContainerId Container(QMTags::Container_Sockets, Context.Item.Id);
	AddText(LOCTEXT("Sockets", "Sockets"), EQMTextStyle::Small, Theme.MutedText, 6.f);
	for (int32 Index = 0; Index < Sockets->Sockets.Num(); ++Index)
	{
		const FQMInventoryEntry* Entry = Context.Inventory ? Context.Inventory->FindEntryAt(FQMSlotRef(Container, Index)) : nullptr;
		if (Entry && Entry->Item.Definition)
		{
			AddText(FText::Format(LOCTEXT("FilledSocket", "\u25c6 {0}"), Entry->Item.GetDisplayName()), EQMTextStyle::Body, Theme.GetNameColor(Entry->Item.Definition));
		}
		else
		{
			const FText& Name = Sockets->Sockets[Index].DisplayName;
			AddText(FText::Format(LOCTEXT("EmptySocket", "\u25c7 {0}"), Name.IsEmpty() ? LOCTEXT("EmptySocketName", "Empty socket") : Name), EQMTextStyle::Body, Theme.MutedText);
		}
	}
}

void UQMTooltip::AddSetBonuses(const FQMItemContext& Context)
{
	const UQMFragment_SetPiece* Piece = Context.Item.Definition->FindFragment<UQMFragment_SetPiece>();
	if (!Piece || !Piece->Set)
	{
		return;
	}
	const UQMUITheme& Theme = *GetTheme();
	const UQMInventoryComponent* Player = GetPlayerInventory();
	const int32 Worn = Player ? Player->CountSetPieces(Piece->Set) : 0;
	AddText(FText::Format(LOCTEXT("SetTitle", "{0} ({1}/{2})"), Piece->Set->DisplayName, Worn, Piece->Set->PieceCount), EQMTextStyle::Body, Theme.Accent, 6.f);
	for (const FQMSetBonus& Bonus : Piece->Set->Bonuses)
	{
		TArray<FText> Effects;
		if (!Bonus.Description.IsEmpty())
		{
			Effects.Add(Bonus.Description);
		}
		for (const FQMStatModifier& Modifier : Bonus.Modifiers)
		{
			Effects.Add(UQMSettings::Get().FormatModifier(Modifier));
		}
		AddText(FText::Format(LOCTEXT("SetBonus", "({0}) {1}"), Bonus.RequiredPieces, FText::Join(INVTEXT(", "), Effects)), EQMTextStyle::Body, Worn >= Bonus.RequiredPieces ? Theme.Positive : Theme.MutedText);
	}
}

void UQMTooltip::AddNotes(const FQMItemContext& Context)
{
	const UQMUITheme& Theme = *GetTheme();
	const FQMItemInstance& Item = Context.Item;
	const UQMItemDefinition& Definition = *Item.Definition;
	const UQMInventoryComponent* Player = GetPlayerInventory();

	TArray<FText> Notes;
	if (!Item.State.BoundTo.IsEmpty())
	{
		Notes.Add(Player && Item.State.BoundTo == Player->GetPlayerIdentity() ? LOCTEXT("BoundToYou", "Bound to you") : LOCTEXT("BoundToOther", "Bound to another player"));
	}
	else if (Definition.Binding != EQMBindRule::Never)
	{
		Notes.Add(Definition.Binding == EQMBindRule::OnEquip ? LOCTEXT("BindsOnEquip", "Binds when equipped") : LOCTEXT("BindsOnPickup", "Binds when picked up"));
	}
	if (!Definition.bCanDrop && !Definition.bCanTrade && !Definition.bCanSell)
	{
		Notes.Add(LOCTEXT("CannotBeGivenAway", "Cannot be given away"));
	}
	if (Item.HasFlag(EQMItemFlags::Reserved))
	{
		Notes.Add(LOCTEXT("OfferedInTrade", "Offered in a trade"));
	}
	if (Definition.MaxCarried > 0)
	{
		Notes.Add(FText::Format(LOCTEXT("CarryLimit", "Limited to {0}"), Definition.MaxCarried));
	}
	const int32 QuickSlot = Player && Context.Inventory == Player ? Player->GetQuickSlots().IndexOfByPredicate([&Item](const FQMQuickSlot& Candidate) { return Candidate.ItemId == Item.Id; }) : INDEX_NONE;
	if (QuickSlot != INDEX_NONE)
	{
		Notes.Add(FText::Format(LOCTEXT("InQuickSlot", "Quick slot {0}"), QuickSlot + 1));
	}
	if (Notes.Num() > 0)
	{
		AddText(FText::Join(INVTEXT("  \u00b7  "), Notes), EQMTextStyle::Small, Theme.MutedText, 8.f);
	}
}

void UQMTooltip::AddFooter(const FQMItemContext& Context)
{
	const UQMUITheme& Theme = *GetTheme();
	const FQMItemInstance& Item = Context.Item;
	const UQMInventoryComponent* Player = GetPlayerInventory();
	const UQMScreen* Screen = GetScreen();
	const UQMVendorComponent* Vendor = Screen ? Cast<UQMVendorComponent>(Screen->GetSubject()) : nullptr;

	FText PriceLabel;
	int64 Price = -1;
	FName Currency;
	FLinearColor PriceColor = Theme.Text;
	if (Context.Vendor && Player)
	{
		const bool bAffordable = QMCurrency::Count(*Player, Context.Vendor->Currency) >= Context.Price;
		PriceLabel = Context.bBuyback ? LOCTEXT("BuybackPrice", "Buy back for") : LOCTEXT("BuyPrice", "Price");
		Price = Context.Price;
		Currency = Context.Vendor->Currency;
		PriceColor = bAffordable ? Theme.Accent : Theme.Negative;
	}
	else if (Vendor && Player && Context.Inventory == Player)
	{
		const int64 SellPrice = Vendor->GetSellPrice(Item, Player, Item.Quantity);
		PriceLabel = SellPrice > 0 ? LOCTEXT("SellPrice", "Sells for") : LOCTEXT("NotWanted", "The merchant does not want this");
		Price = SellPrice > 0 ? SellPrice : -1;
		Currency = Vendor->Currency;
		PriceColor = Theme.Accent;
	}
	else if (const int64 Value = FMath::RoundToInt64(static_cast<double>(Item.GetUnitValue()) * Item.Quantity); Value > 0 && !Item.Definition->FindFragment<UQMFragment_Currency>())
	{
		// Without coins, a value is just a number for the designers.
		if (QMCurrency::GetCoins(Currency).Num() > 0)
		{
			PriceLabel = LOCTEXT("Value", "Value");
			Price = Value;
		}
	}

	const float Weight = Context.Inventory && Context.Inventory->FindEntry(Item.Id) ? Context.Inventory->GetTotalItemWeight(Item.Id) : Item.GetStackWeight();
	if (Weight <= 0.f && PriceLabel.IsEmpty())
	{
		return;
	}
	AddSeparator();
	UHorizontalBox* Row = Make<UHorizontalBox>();
	if (Weight > 0.f)
	{
		Add(Row, MakeIcon(EQMUIIcon::Weight, 14.f, Theme.MutedText), 0.f, FMargin(0.f, 0.f, 5.f, 0.f));
		Add(Row, MakeText(UQMSettings::Get().FormatWeight(Weight), EQMTextStyle::Small, true));
	}
	Add(Row, MakeGap(12.f, 1.f), 1.f);
	Add(Row, MakeText(PriceLabel, EQMTextStyle::Small, true));
	if (Price >= 0)
	{
		UQMMoneyView* Money = Make<UQMMoneyView>();
		Money->SetMoney(Price, Currency, PriceColor);
		Add(Row, Money, 0.f, FMargin(8.f, 0.f, 0.f, 0.f));
	}
	Add(ContentBox, MakeSized(Row, TooltipWidth, 0.f));
}

#undef LOCTEXT_NAMESPACE
