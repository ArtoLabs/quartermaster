// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMPrompt.h"

#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Items/QMItemDefinition.h"
#include "QMSettings.h"
#include "QMUISubsystem.h"
#include "QMUITheme.h"
#include "Widgets/QMKeyHints.h"
#include "World/QMInteractorComponent.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

void UQMPrompt::BuildTree()
{
	ContentBox = Make<UVerticalBox>();
	NameText = MakeText(FText::GetEmpty(), EQMTextStyle::Heading);
	NameText->SetShadowOffset(FVector2D(1.0, 1.0));
	NameText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	Add(ContentBox, NameText, 0.f, FMargin(0.f, 0.f, 0.f, 6.f), HAlign_Center);

	UHorizontalBox* Row = Make<UHorizontalBox>();
	ActionKey = Make<UQMKeyCap>();
	Add(Row, ActionKey, 0.f, FMargin(0.f, 0.f, 8.f, 0.f));
	ActionText = MakeText(FText::GetEmpty(), EQMTextStyle::Body);
	Add(Row, ActionText);
	AlternateBox = Make<UHorizontalBox>();
	AlternateKey = Make<UQMKeyCap>();
	Add(AlternateBox, AlternateKey, 0.f, FMargin(18.f, 0.f, 8.f, 0.f));
	AlternateText = MakeText(FText::GetEmpty(), EQMTextStyle::Body);
	Add(AlternateBox, AlternateText);
	Add(Row, AlternateBox);
	UBorder* Background = MakePanel(Row);
	Background->SetPadding(FMargin(12.f, 7.f));
	Add(ContentBox, Background, 0.f, FMargin(0.f), HAlign_Center);

	DetailText = MakeText(FText::GetEmpty(), EQMTextStyle::Small);
	DetailText->SetShadowOffset(FVector2D(1.0, 1.0));
	DetailText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	Add(ContentBox, DetailText, 0.f, FMargin(0.f, 6.f, 0.f, 0.f), HAlign_Center);
	SetShown(ContentBox, false);
	WidgetTree->RootWidget = ContentBox;
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UQMPrompt::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const UQMUISubsystem* UI = GetUI();
	const UQMInteractorComponent* Interactor = UI ? UI->GetInteractor() : nullptr;
	FQMInteractionInfo Info;
	const bool bVisible = Interactor && Interactor->GetTargetInfo(Info);
	SetShown(ContentBox, bVisible);
	if (!bVisible)
	{
		return;
	}
	const UQMUITheme& Theme = *GetTheme();
	const UQMSettings& Settings = UQMSettings::Get();
	SetText(NameText, Info.Quantity > 1 ? FText::Format(LOCTEXT("PromptName", "{0}  \u00d7{1}"), Info.Name, Info.Quantity) : Info.Name);
	if (NameText)
	{
		NameText->SetColorAndOpacity(Info.Item && Info.Item->Rarity.IsValid() ? UQMUITheme::GetReadableOnGame(Info.Item->GetRarityColor()) : Theme.OverlayText);
	}

	// While the alternate key is held, the interact key does something else.
	const bool bAlternate = Interactor->IsAlternateHeld() && !Info.AlternateAction.IsEmpty();
	const FLinearColor Color = Info.bAvailable ? Theme.Text : Theme.MutedText;
	const FKey InteractKey = UI->GetShownKey(Settings.InteractKey);
	if (ActionKey)
	{
		ActionKey->SetKey(InteractKey);
		ActionKey->SetProgress(Interactor->GetHoldProgress());
	}
	const FText Action = bAlternate ? Info.AlternateAction : Info.Action;
	SetText(ActionText, Info.HoldDuration > 0.f ? FText::Format(LOCTEXT("HoldAction", "{0} (hold)"), Action) : Action);
	if (ActionText)
	{
		ActionText->SetColorAndOpacity(Color);
	}
	SetShown(AlternateBox, !Info.AlternateAction.IsEmpty() && !bAlternate, ESlateVisibility::HitTestInvisible);
	if (AlternateKey)
	{
		AlternateKey->SetKey(UI->GetShownKey(Settings.AlternateKey));
	}
	SetText(AlternateText, FText::Format(LOCTEXT("AlternateAction", "+ {0}  {1}"), QMUIText::GetKey(InteractKey), Info.AlternateAction));
	SetText(DetailText, Info.Detail);
	if (DetailText)
	{
		DetailText->SetColorAndOpacity(Info.bAvailable ? Theme.OverlayText : UQMUITheme::GetReadableOnGame(Theme.Warning));
	}
	SetShown(DetailText, !Info.Detail.IsEmpty(), ESlateVisibility::HitTestInvisible);
}

#undef LOCTEXT_NAMESPACE
