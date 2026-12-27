// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMContainerSection.h"

#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Inventory/QMInventoryComponent.h"
#include "QMSettings.h"
#include "QMUITheme.h"
#include "Widgets/QMButton.h"
#include "Widgets/QMContainerView.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

void UQMContainerSection::BuildTree()
{
	UVerticalBox* Box = Make<UVerticalBox>();
	UHorizontalBox* Header = Make<UHorizontalBox>();
	NameText = MakeText(FText::GetEmpty(), EQMTextStyle::Body);
	Add(Header, NameText, 1.f);
	FillText = MakeText(FText::GetEmpty(), EQMTextStyle::Small, true);
	Add(Header, FillText);
	CloseButton = Make<UQMButton>();
	CloseButton->SetContentPadding(FMargin(4.f, 1.f));
	Add(Header, CloseButton, 0.f, FMargin(6.f, 0.f, 0.f, 0.f));
	Add(Box, Header, 0.f, FMargin(1.f, 0.f, 1.f, 5.f));
	ContainerView = Make<UQMContainerView>();
	Add(Box, ContainerView, 0.f, FMargin(0.f), HAlign_Fill);
	WidgetTree->RootWidget = Box;
}

void UQMContainerSection::HandleTreeReady()
{
	if (CloseButton)
	{
		CloseButton->Setup(FText::GetEmpty(), EQMUIIcon::Close, EQMButtonStyle::Quiet);
		CloseButton->HelpText = LOCTEXT("CloseBag", "Close");
		CloseButton->OnPressed.AddWeakLambda(this, [this]() { OnCloseRequested.ExecuteIfBound(); });
	}
}

void UQMContainerSection::Setup(UQMInventoryComponent* NewInventory, const FQMContainerId& NewContainer, bool bCanClose)
{
	EnsureTree();
	if (ContainerView)
	{
		ContainerView->SetContainer(NewInventory, NewContainer);
	}
	SetShown(CloseButton, bCanClose, ESlateVisibility::Visible);
	RefreshHeader();
}

void UQMContainerSection::RefreshHeader()
{
	const UQMInventoryComponent* Inventory = ContainerView ? ContainerView->GetInventory() : nullptr;
	const FQMContainerId Container = ContainerView ? ContainerView->GetContainer() : FQMContainerId();
	const FQMContainerConfig* Config = IsValid(Inventory) ? Inventory->FindContainer(Container) : nullptr;
	if (!Config)
	{
		return;
	}
	const UQMUITheme& Theme = *GetTheme();
	const bool bOverflow = Container.Tag == QMTags::Container_Overflow;
	FText Name = Config->DisplayName;
	if (const FQMInventoryEntry* Owner = Container.IsNested() ? Inventory->FindEntry(Container.OwnerItem) : nullptr)
	{
		Name = Container.Tag == QMTags::Container_Sockets ? FText::Format(LOCTEXT("SocketsOf", "Sockets of {0}"), Owner->Item.GetDisplayName()) : Owner->Item.GetDisplayName();
	}
	SetText(NameText, bOverflow ? LOCTEXT("Overflow", "No room for these. Please take them out.") : Name);
	if (NameText)
	{
		NameText->SetColorAndOpacity(bOverflow ? Theme.Warning : Theme.Text);
	}

	TArray<FText> Parts;
	const float MaxWeight = Inventory->GetMaxContainerWeight(Container);
	if (MaxWeight > 0.f)
	{
		Parts.Add(FText::Format(LOCTEXT("ContainerWeight", "{0} / {1}"), FText::AsNumber(FMath::RoundToFloat(Inventory->GetContainerWeight(Container) * 10.f) / 10.f), UQMSettings::Get().FormatWeight(MaxWeight)));
	}
	if (!Config->IsUnlimitedList() && !bOverflow)
	{
		const int32 Slots = Inventory->GetSlotCount(Container);
		Parts.Add(FText::Format(LOCTEXT("SlotsFilled", "{0} / {1}"), Slots - Inventory->GetFreeSlotCount(Container), Slots));
	}
	SetText(FillText, FText::Join(INVTEXT("   "), Parts));
}

#undef LOCTEXT_NAMESPACE
