// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMHud.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/SafeZone.h"
#include "Components/ScaleBox.h"
#include "Components/TextBlock.h"
#include "Inventory/QMInventoryComponent.h"
#include "QMSettings.h"
#include "QMTags.h"
#include "QMUISettings.h"
#include "QMUISubsystem.h"
#include "QMUITheme.h"
#include "Widgets/QMKeyHints.h"
#include "Widgets/QMNotificationList.h"
#include "Widgets/QMPrompt.h"
#include "Widgets/QMQuickBar.h"
#include "Widgets/QMScreen.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

void UQMHud::BuildTree()
{
	const UQMUITheme& Theme = *GetTheme();
	UCanvasPanel* Canvas = Make<UCanvasPanel>();
	const auto Place = [Canvas](UWidget* Widget, const FVector2D& Anchor, const FVector2D& Alignment, const FVector2D& Position)
	{
		UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(Widget);
		CanvasSlot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
		CanvasSlot->SetAlignment(Alignment);
		CanvasSlot->SetPosition(Position);
		CanvasSlot->SetAutoSize(true);
	};

	QuickBar = Make<UQMQuickBar>();
	Place(QuickBar, FVector2D(0.5, 1.0), FVector2D(0.5, 1.0), FVector2D(0.0, -26.0));
	StatusText = MakeText(FText::GetEmpty(), EQMTextStyle::Body, UQMUITheme::GetReadableOnGame(Theme.Warning));
	StatusText->SetShadowOffset(FVector2D(1.0, 1.0));
	StatusText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	Place(StatusText, FVector2D(0.5, 1.0), FVector2D(0.5, 1.0), FVector2D(0.0, -Theme.SlotSize - 40.0));
	Prompt = Make<UQMPrompt>();
	Place(Prompt, FVector2D(0.5, 0.6), FVector2D(0.5, 0.0), FVector2D::ZeroVector);
	Notifications = Make<UQMNotificationList>();
	Place(Notifications, FVector2D(1.0, 1.0), FVector2D(1.0, 1.0), FVector2D(-26.0, -120.0));

	UHorizontalBox* Row = Make<UHorizontalBox>();
	Add(Row, MakeIcon(EQMUIIcon::Handshake, 24.f, Theme.Accent), 0.f, FMargin(0.f, 0.f, 12.f, 0.f));
	InvitationText = MakeText(FText::GetEmpty(), EQMTextStyle::Body);
	Add(Row, InvitationText, 0.f, FMargin(0.f, 0.f, 16.f, 0.f));
	InvitationKey = Make<UQMKeyCap>();
	Add(Row, InvitationKey, 0.f, FMargin(0.f, 0.f, 8.f, 0.f));
	Add(Row, MakeText(LOCTEXT("ShowInvitation", "Answer"), EQMTextStyle::Body));
	UBorder* Panel = MakePanel(Row);
	Panel->SetPadding(FMargin(16.f, 10.f));
	InvitationBox = Panel;
	Place(InvitationBox, FVector2D(0.5, 0.0), FVector2D(0.5, 0.0), FVector2D(0.0, 40.0));

	USafeZone* SafeZone = Make<USafeZone>();
	SafeZone->AddChild(Canvas);
	const float Scale = UQMUISettings::Get().Scale;
	if (FMath::IsNearlyEqual(Scale, 1.f))
	{
		WidgetTree->RootWidget = SafeZone;
	}
	else
	{
		UScaleBox* Scaled = Make<UScaleBox>();
		Scaled->SetStretch(EStretch::UserSpecified);
		Scaled->SetUserSpecifiedScale(Scale);
		Scaled->AddChild(SafeZone);
		WidgetTree->RootWidget = Scaled;
	}
}

void UQMHud::HandleTreeReady()
{
	SetText(StatusText, FText::GetEmpty());
	UpdateParts();
}

void UQMHud::SetScreenOpen(bool bOpen)
{
	bScreenOpen = bOpen;
	UpdateParts();
}

void UQMHud::SetInvitation(const FText& Text)
{
	bInvited = !Text.IsEmpty();
	SetText(InvitationText, Text);
	UpdateParts();
}

void UQMHud::UpdateParts()
{
	const UQMUISettings& Settings = UQMUISettings::Get();
	const UQMInventoryComponent* Player = GetPlayerInventory();
	SetShown(QuickBar, Settings.bShowQuickSlots && !bScreenOpen && Player && Player->GetQuickSlots().Num() > 0, ESlateVisibility::Visible);
	SetShown(Prompt, Settings.bShowPrompt && !bScreenOpen, ESlateVisibility::HitTestInvisible);
	// The open screen usually has a place for messages of its own.
	const UQMScreen* Screen = bScreenOpen ? GetScreen() : nullptr;
	SetShown(Notifications, Settings.bShowNotifications && !(Screen && Screen->GetNotifications()), ESlateVisibility::HitTestInvisible);
	SetShown(StatusText, !bScreenOpen, ESlateVisibility::HitTestInvisible);
	SetShown(InvitationBox, bInvited && !bScreenOpen, ESlateVisibility::HitTestInvisible);
}

FText UQMHud::GetStatus() const
{
	const UQMInventoryComponent* Player = GetPlayerInventory();
	if (!Player)
	{
		return FText::GetEmpty();
	}
	if (Player->GetItemsInContainer(FQMContainerId(QMTags::Container_Overflow)).Num() > 0)
	{
		return LOCTEXT("StatusOverflow", "Not everything fits into your inventory");
	}
	FQMEncumbranceLevel Level;
	return Player->GetEncumbranceLevel(Level) ? Level.DisplayName : FText::GetEmpty();
}

void UQMHud::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	TimeSinceStatus += InDeltaTime;
	if (TimeSinceStatus > 0.25f)
	{
		TimeSinceStatus = 0.f;
		SetText(StatusText, GetStatus());
		UpdateParts();
		const UQMUISubsystem* UI = GetUI();
		if (InvitationKey && UI && bInvited)
		{
			InvitationKey->SetKey(UI->GetShownKey(UQMSettings::Get().InventoryKey));
		}
	}
}

#undef LOCTEXT_NAMESPACE
