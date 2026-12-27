// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMInventoryPanel.h"

#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "QMSettings.h"
#include "QMUISettings.h"
#include "QMUITheme.h"
#include "Trade/QMCurrency.h"
#include "Widgets/QMBar.h"
#include "Widgets/QMButton.h"
#include "Widgets/QMContainerSection.h"
#include "Widgets/QMContainerView.h"
#include "Widgets/QMDialog.h"
#include "Widgets/QMMoneyView.h"
#include "Widgets/QMScreen.h"
#include "Widgets/QMTextField.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	FText GetSortModeName(EQMSortMode Mode)
	{
		switch (Mode)
		{
		case EQMSortMode::Name: return LOCTEXT("SortName", "Name");
		case EQMSortMode::Category: return LOCTEXT("SortCategory", "Category");
		case EQMSortMode::Rarity: return LOCTEXT("SortRarity", "Rarity");
		case EQMSortMode::Value: return LOCTEXT("SortValue", "Value");
		case EQMSortMode::Weight: return LOCTEXT("SortWeight", "Weight");
		case EQMSortMode::Quantity: return LOCTEXT("SortQuantity", "Quantity");
		case EQMSortMode::Newest: return LOCTEXT("SortNewest", "Newest");
		default: return LOCTEXT("SortDurability", "Durability");
		}
	}
}

void UQMInventoryPanel::BuildTree()
{
	const UQMUITheme& Theme = *GetTheme();
	UVerticalBox* Box = Make<UVerticalBox>();

	UHorizontalBox* Header = Make<UHorizontalBox>();
	TitleText = MakeText(FText::GetEmpty(), EQMTextStyle::Title);
	Add(Header, TitleText, 1.f);
	WeightText = MakeText(FText::GetEmpty(), EQMTextStyle::Small, true);
	Add(Header, WeightText, 0.f, FMargin(10.f, 4.f, 0.f, 0.f));
	Add(Box, Header);
	WeightBar = Make<UQMBar>();
	WeightBar->Height = 4.f;
	Add(Box, WeightBar, 0.f, FMargin(0.f, 6.f, 0.f, 0.f));

	UHorizontalBox* Tools = Make<UHorizontalBox>();
	SearchField = Make<UQMTextField>();
	Add(Tools, SearchField, 1.f);
	SortButton = Make<UQMButton>();
	Add(Tools, SortButton, 0.f, FMargin(8.f, 0.f, 0.f, 0.f));
	Add(Box, Tools, 0.f, FMargin(0.f, 12.f, 0.f, 0.f));
	CategoryBox = Make<UWrapBox>();
	CategoryBox->SetInnerSlotPadding(FVector2D(3.f, 3.f));
	Add(Box, CategoryBox, 0.f, FMargin(0.f, 8.f, 0.f, 0.f));

	ScrollBox = MakeScrollBox();
	SectionBox = Make<UVerticalBox>();
	ScrollBox->AddChild(SectionBox);
	Add(Box, ScrollBox, 1.f, FMargin(0.f, 12.f, 0.f, 0.f));

	Add(Box, MakeLine(), 0.f, FMargin(0.f, 10.f));
	UHorizontalBox* Footer = Make<UHorizontalBox>();
	ActionBox = Make<UWrapBox>();
	ActionBox->SetInnerSlotPadding(FVector2D(6.f, 6.f));
	Add(Footer, ActionBox, 1.f);
	MoneyView = Make<UQMMoneyView>();
	Add(Footer, MoneyView, 0.f, FMargin(10.f, 0.f, 0.f, 0.f));
	Add(Box, Footer);

	WidgetTree->RootWidget = MakePanel(Box);
}

void UQMInventoryPanel::HandleTreeReady()
{
	if (SearchField)
	{
		SearchField->Setup(LOCTEXT("Search", "Search"), EQMUIIcon::Search, 60);
		SearchField->OnEdited.BindWeakLambda(this, [this](const FString& Text)
		{
			Filter.Text = Text;
			ApplyFilter();
		});
	}
	if (SortButton)
	{
		SortButton->Setup(LOCTEXT("Sort", "Sort"), EQMUIIcon::Sort);
		SortButton->OnPressed.AddUObject(this, &UQMInventoryPanel::ChooseSorting);
	}
}

// -------------------------------------------------------------------------------------------------------------- Inventory

void UQMInventoryPanel::SetInventory(UQMInventoryComponent* NewInventory)
{
	EnsureTree();
	bChosenByCode = NewInventory != nullptr;
	if (Inventory != NewInventory)
	{
		BindInventory(false);
		Inventory = NewInventory;
		OpenItems.Reset();
		ShownContainers.Reset();
		ShownCategories.Reset();
		if (IsConstructed())
		{
			BindInventory(true);
		}
	}
	bDirty = true;
	Refresh();
}

void UQMInventoryPanel::BindInventory(bool bBind)
{
	if (IsValid(Inventory))
	{
		Inventory->OnInventoryChanged.RemoveDynamic(this, &UQMInventoryPanel::HandleInventoryChanged);
		Inventory->OnLayoutChanged.RemoveDynamic(this, &UQMInventoryPanel::HandleInventoryChanged);
		if (bBind)
		{
			Inventory->OnInventoryChanged.AddDynamic(this, &UQMInventoryPanel::HandleInventoryChanged);
			Inventory->OnLayoutChanged.AddDynamic(this, &UQMInventoryPanel::HandleInventoryChanged);
		}
	}
}

void UQMInventoryPanel::NativeConstruct()
{
	Super::NativeConstruct();
	if (!bChosenByCode)
	{
		Inventory = GetPlayerInventory();
	}
	BindInventory(true);
	Refresh();
}

void UQMInventoryPanel::NativeDestruct()
{
	BindInventory(false);
	Super::NativeDestruct();
}

void UQMInventoryPanel::HandleInventoryChanged(UQMInventoryComponent* ChangedInventory)
{
	bDirty = true;
}

void UQMInventoryPanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bChosenByCode && Inventory != GetPlayerInventory())
	{
		BindInventory(false);
		Inventory = GetPlayerInventory();
		BindInventory(true);
		bDirty = true;
	}
	if (bDirty)
	{
		Refresh();
	}
}

bool UQMInventoryPanel::IsPlayerInventory() const
{
	return Inventory && Inventory == GetPlayerInventory();
}

void UQMInventoryPanel::SetEquipmentHidden(bool bHidden)
{
	if (bEquipmentHidden != bHidden)
	{
		bEquipmentHidden = bHidden;
		bDirty = true;
	}
}

// ---------------------------------------------------------------------------------------------------------------- Content

void UQMInventoryPanel::Refresh()
{
	bDirty = false;
	if (!IsValid(Inventory))
	{
		return;
	}
	const UQMUITheme& Theme = *GetTheme();
	SetText(TitleText, IsPlayerInventory() ? LOCTEXT("OwnInventory", "Inventory") : Inventory->GetInventoryName());

	const float Weight = Inventory->GetCarriedWeight();
	const float MaxWeight = Inventory->GetMaxCarriedWeight();
	if (MaxWeight > 0.f)
	{
		const float Fraction = Weight / MaxWeight;
		const FLinearColor Color = Fraction > 1.f ? Theme.Negative : (Fraction > 0.85f ? Theme.Warning : Theme.Accent);
		SetText(WeightText, FText::Format(LOCTEXT("CarriedWeight", "{0} / {1}"), FText::AsNumber(FMath::RoundToFloat(Weight * 10.f) / 10.f), UQMSettings::Get().FormatWeight(MaxWeight)));
		if (WeightText)
		{
			WeightText->SetColorAndOpacity(Fraction > 0.85f ? Color : Theme.MutedText);
		}
		if (WeightBar)
		{
			WeightBar->SetFraction(Fraction, Color);
		}
	}
	SetShown(WeightText, MaxWeight > 0.f, ESlateVisibility::HitTestInvisible);
	SetShown(WeightBar, MaxWeight > 0.f, ESlateVisibility::HitTestInvisible);

	const int64 Money = QMCurrency::Count(*Inventory, FName());
	if (MoneyView)
	{
		MoneyView->SetMoney(Money, FName(), Theme.Accent);
		SetShown(MoneyView, (Money > 0 || IsPlayerInventory()) && QMCurrency::GetCoins(FName()).Num() > 0, ESlateVisibility::HitTestInvisible);
	}

	RefreshSections();
	RefreshCategories();
	RefreshActions();
}

void UQMInventoryPanel::RefreshSections()
{
	if (!SectionBox)
	{
		return;
	}
	OpenItems.RemoveAll([this](const FGuid& ItemId) { return !Inventory->FindEntry(ItemId); });

	TArray<FQMContainerId> Wanted;
	for (const FQMContainerConfig& Config : Inventory->GetLayout().Containers)
	{
		const FQMContainerId Container(Config.Tag);
		if (!Config.bHiddenInUI && !(Config.bIsEquipment && bEquipmentHidden) && Config.Tag != QMTags::Container_Overflow)
		{
			Wanted.Add(Container);
		}
	}
	const FQMContainerId Overflow(QMTags::Container_Overflow);
	if (Inventory->GetEntries().ContainsByPredicate([&Overflow](const FQMInventoryEntry& Entry) { return Entry.Slot.Container == Overflow; }))
	{
		// Nobody should miss that something is in the way.
		Wanted.Insert(Overflow, 0);
	}
	for (const FGuid& ItemId : OpenItems)
	{
		// Bags inside of an open bag come right after it.
		Wanted.Append(Inventory->GetContainersOfItem(ItemId));
	}

	if (Wanted != ShownContainers)
	{
		ShownContainers = Wanted;
		SectionBox->ClearChildren();
		Sections.Reset();
		UQMWidget* Previous = nullptr;
		for (const FQMContainerId& Container : Wanted)
		{
			UQMContainerSection* Section = Make<UQMContainerSection>();
			Section->Setup(Inventory, Container, Container.IsNested());
			Section->OnCloseRequested.BindWeakLambda(this, [this, ItemId = Container.OwnerItem]() { CloseItem(ItemId); });
			Add(SectionBox, Section, 0.f, FMargin(0.f, Sections.Num() > 0 ? 14.f : 0.f, 0.f, 0.f));
			Sections.Add(Section);
			if (UQMWidget* View = Section->GetView())
			{
				View->NeighborAbove = Previous;
				if (Previous)
				{
					Previous->NeighborBelow = View;
				}
				Previous = View;
			}
		}
		ApplyFilter();
	}
	for (UQMContainerSection* Section : Sections)
	{
		Section->RefreshHeader();
	}
}

void UQMInventoryPanel::RefreshCategories()
{
	if (!CategoryBox)
	{
		return;
	}
	TArray<FGameplayTag> Categories;
	static const FGameplayTag Root = QMTags::Category_Misc.GetTag().RequestDirectParent();
	for (const FQMInventoryEntry& Entry : Inventory->GetEntries())
	{
		FGameplayTag Category = Entry.Item.Definition && ShownContainers.Contains(Entry.Slot.Container) ? Entry.Item.Definition->Category : FGameplayTag();
		while (Category.IsValid() && Category.RequestDirectParent() != Root && Category.RequestDirectParent().IsValid())
		{
			Category = Category.RequestDirectParent();
		}
		if (Category.IsValid())
		{
			Categories.AddUnique(Category);
		}
	}
	if (Filter.Category.IsValid())
	{
		Categories.AddUnique(Filter.Category);
	}
	Categories.Sort([](const FGameplayTag& A, const FGameplayTag& B) { return A.GetTagName().LexicalLess(B.GetTagName()); });
	if (Categories != ShownCategories)
	{
		ShownCategories = Categories;
		CategoryBox->ClearChildren();
		CategoryButtons.Reset();
		for (const FGameplayTag& Category : Categories)
		{
			UQMButton* Button = MakeButton(FText::GetEmpty(), EQMUIIcon::None, FSimpleDelegate::CreateWeakLambda(this, [this, Category]()
			{
				Filter.Category = Filter.Category == Category ? FGameplayTag() : Category;
				ApplyFilter();
			}), EQMButtonStyle::Quiet);
			const TSoftObjectPtr<UTexture2D>* Icon = GetTheme()->CategoryIcons.Find(Category);
			if (Icon && !Icon->IsNull())
			{
				Button->SetIconTexture(*Icon);
			}
			else
			{
				Button->SetLabel(QMUIText::GetCategoryName(Category));
			}
			Button->HelpText = QMUIText::GetCategoryName(Category);
			Button->SetContentPadding(FMargin(6.f, 4.f));
			CategoryBox->AddChildToWrapBox(Button);
			CategoryButtons.Add(Button);
		}
		SetShown(CategoryBox, Categories.Num() > 1);
	}
	for (int32 Index = 0; Index < CategoryButtons.Num(); ++Index)
	{
		CategoryButtons[Index]->SetSelected(ShownCategories[Index] == Filter.Category);
	}
}

void UQMInventoryPanel::ApplyFilter()
{
	for (UQMContainerSection* Section : Sections)
	{
		if (UQMContainerView* View = Section->GetView())
		{
			View->SetFilter(Filter);
		}
	}
	for (int32 Index = 0; Index < CategoryButtons.Num(); ++Index)
	{
		CategoryButtons[Index]->SetSelected(ShownCategories[Index] == Filter.Category);
	}
}

void UQMInventoryPanel::RefreshActions()
{
	if (!ActionBox || !GetPlayerInventory() || ActionBox->GetChildrenCount() > 0)
	{
		return;
	}
	const auto AddAction = [this](const FText& Label, EQMUIIcon Icon, const FText& Help, TFunction<void(UQMInventoryComponent&)> Request)
	{
		UQMButton* Button = MakeButton(Label, Icon, FSimpleDelegate::CreateWeakLambda(this, [this, Request = MoveTemp(Request)]()
		{
			if (IsValid(Inventory) && GetPlayerInventory())
			{
				Request(*GetPlayerInventory());
			}
		}));
		Button->HelpText = Help;
		ActionBox->AddChildToWrapBox(Button);
	};
	if (IsPlayerInventory())
	{
		AddAction(LOCTEXT("StoreNearby", "Store nearby"), EQMUIIcon::StoreMatching, LOCTEXT("StoreNearbyHelp", "Puts items into containers nearby that already hold some of them"),
			[](UQMInventoryComponent& Player) { Player.RequestStoreNearby(); });
		return;
	}
	if (Inventory->bAllowWithdraw)
	{
		AddAction(LOCTEXT("TakeAll", "Take all"), EQMUIIcon::TakeAll, FText::GetEmpty(), [this](UQMInventoryComponent& Player) { Player.RequestTransferAll(Inventory, &Player); });
	}
	if (Inventory->bAllowDeposit)
	{
		AddAction(LOCTEXT("StoreAll", "Store all"), EQMUIIcon::StoreAll, LOCTEXT("StoreAllHelp", "Keeps favorites, locked items and equipment"), [this](UQMInventoryComponent& Player) { Player.RequestTransferAll(&Player, Inventory); });
		AddAction(LOCTEXT("StoreMatching", "Store matching"), EQMUIIcon::StoreMatching, LOCTEXT("StoreMatchingHelp", "Only items of which some are already in there"), [this](UQMInventoryComponent& Player) { Player.RequestStoreMatching(Inventory); });
	}
}

// ---------------------------------------------------------------------------------------------------------------- Actions

void UQMInventoryPanel::OpenItem(FGuid ItemId)
{
	if (IsValid(Inventory) && Inventory->GetContainersOfItem(ItemId).Num() > 0)
	{
		OpenItems.AddUnique(ItemId);
		Refresh();
		if (UQMContainerSection* Section = Sections.Num() > 0 ? Sections.Last() : nullptr; Section && ScrollBox)
		{
			ScrollBox->ScrollWidgetIntoView(Section, true);
		}
	}
}

void UQMInventoryPanel::CloseItem(FGuid ItemId)
{
	OpenItems.Remove(ItemId);
	bDirty = true;
}

void UQMInventoryPanel::Sort(EQMSortMode Mode)
{
	UQMInventoryComponent* Player = GetPlayerInventory();
	if (!IsValid(Inventory) || !Player)
	{
		return;
	}
	// Choosing the same order again reverses it.
	bLastSortReversed = LastSortMode == Mode && !bLastSortReversed;
	LastSortMode = Mode;
	for (const FQMContainerId& Container : ShownContainers)
	{
		const FQMContainerConfig* Config = Inventory->FindContainer(Container);
		if (Config && !Config->bIsEquipment && Container.Tag != QMTags::Container_Sockets && Container.Tag != QMTags::Container_Overflow)
		{
			Player->RequestSort(Inventory, Container, Mode, bLastSortReversed);
		}
	}
}

void UQMInventoryPanel::ChooseSorting()
{
	UQMScreen* Screen = GetScreen();
	if (!Screen)
	{
		return;
	}
	UQMDialog* Menu = Screen->CreateDialog();
	Menu->bIsMenu = true;
	Menu->SetTitle(LOCTEXT("SortBy", "Sort by"), GetTheme()->Text);
	for (const EQMSortMode Mode : { EQMSortMode::Category, EQMSortMode::Name, EQMSortMode::Rarity, EQMSortMode::Value, EQMSortMode::Weight, EQMSortMode::Quantity, EQMSortMode::Newest, EQMSortMode::Durability })
	{
		const bool bCurrent = LastSortMode.IsSet() && LastSortMode.GetValue() == Mode;
		UQMButton* Entry = Menu->AddEntry(GetSortModeName(Mode), bCurrent ? EQMUIIcon::Check : EQMUIIcon::None, FText::GetEmpty(), true, [WeakThis = TWeakObjectPtr<UQMInventoryPanel>(this), Mode]()
		{
			if (UQMInventoryPanel* Panel = WeakThis.Get())
			{
				Panel->Sort(Mode);
			}
		});
		if (bCurrent)
		{
			Menu->SetFirstChoice(Entry);
		}
	}
	Screen->OpenPopup(Menu, SortButton ? SortButton->GetActiveArea() : FSlateRect());
}

UQMWidget* UQMInventoryPanel::GetFirstView() const
{
	return Sections.Num() > 0 ? Sections[0]->GetView() : nullptr;
}

void UQMInventoryPanel::ScrollWhileDragging(const FVector2D& ScreenPosition, float DeltaTime)
{
	if (!ScrollBox || !ScrollBox->GetCachedGeometry().IsUnderLocation(ScreenPosition))
	{
		return;
	}
	const FVector2D Local = ScrollBox->GetCachedGeometry().AbsoluteToLocal(ScreenPosition);
	const float Height = static_cast<float>(ScrollBox->GetCachedGeometry().GetLocalSize().Y);
	constexpr float Zone = 50.f;
	const float Above = FMath::Clamp((Zone - static_cast<float>(Local.Y)) / Zone, 0.f, 1.f);
	const float Below = FMath::Clamp((static_cast<float>(Local.Y) - Height + Zone) / Zone, 0.f, 1.f);
	if (Above > 0.f || Below > 0.f)
	{
		ScrollBox->SetScrollOffset(FMath::Clamp(ScrollBox->GetScrollOffset() + (Below - Above) * 900.f * DeltaTime, 0.f, ScrollBox->GetScrollOffsetOfEnd()));
	}
}

#undef LOCTEXT_NAMESPACE
