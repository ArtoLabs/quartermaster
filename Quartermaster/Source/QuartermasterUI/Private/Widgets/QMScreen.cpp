// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMScreen.h"

#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SafeZone.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Crafting/QMCraftingComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/InputSettings.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "QMUISettings.h"
#include "QMUISubsystem.h"
#include "QMUITheme.h"
#include "Trade/QMTradeSession.h"
#include "Trade/QMVendorComponent.h"
#include "Widgets/QMButton.h"
#include "Widgets/QMCharacterPanel.h"
#include "Widgets/QMContainerView.h"
#include "Widgets/QMCraftingPanel.h"
#include "Widgets/QMDialog.h"
#include "Widgets/QMInventoryPanel.h"
#include "Widgets/QMItemView.h"
#include "Widgets/QMKeyHints.h"
#include "Widgets/QMNotificationList.h"
#include "Widgets/QMPreviewView.h"
#include "Widgets/QMQuickBar.h"
#include "Widgets/QMTooltip.h"
#include "Widgets/QMTradePanel.h"
#include "Widgets/QMVendorPanel.h"
#include "Widgets/SViewport.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	constexpr float PanelGap = 14.f;
	constexpr float ScreenFadeTime = 0.12f;
	constexpr float TooltipDelay = 0.12f;
	constexpr double EdgeDistance = 10.0;

	UWidget* GetParentWidget(const UWidget* Widget)
	{
		UPanelWidget* Panel = Widget->GetParent();
		return Panel ? static_cast<UWidget*>(Panel) : Widget->GetTypedOuter<UUserWidget>();
	}

	bool IsInside(const UWidget* Widget, const UWidget* Ancestor)
	{
		for (const UWidget* Current = Widget; Current && Ancestor; Current = GetParentWidget(Current))
		{
			if (Current == Ancestor)
			{
				return true;
			}
		}
		return false;
	}

	bool IsShown(const UWidget* Widget)
	{
		return Widget && Widget->GetVisibility() != ESlateVisibility::Collapsed && Widget->GetVisibility() != ESlateVisibility::Hidden;
	}

	bool IsUnderLocation(const UWidget* Widget, const FVector2D& ScreenPosition)
	{
		return IsShown(Widget) && Widget->GetCachedGeometry().IsUnderLocation(ScreenPosition);
	}
}

UQMScreen::UQMScreen()
	: InventoryPanelClass(UQMInventoryPanel::StaticClass())
	, CharacterPanelClass(UQMCharacterPanel::StaticClass())
	, VendorPanelClass(UQMVendorPanel::StaticClass())
	, CraftingPanelClass(UQMCraftingPanel::StaticClass())
	, TradePanelClass(UQMTradePanel::StaticClass())
	, QuickBarClass(UQMQuickBar::StaticClass())
	, DialogClass(UQMDialog::StaticClass())
	, TooltipClass(UQMTooltip::StaticClass())
{
	SetIsFocusable(true);
}

// ----------------------------------------------------------------------------------------------------------------- Layout

void UQMScreen::BuildTree()
{
	const UQMUITheme& Theme = *GetTheme();
	const UQMUISettings& Settings = UQMUISettings::Get();

	UOverlay* Layers = Make<UOverlay>();
	const auto AddLayer = [Layers](UWidget* Widget, const FMargin& Padding)
	{
		UOverlaySlot* LayerSlot = Layers->AddChildToOverlay(Widget);
		LayerSlot->SetHorizontalAlignment(HAlign_Fill);
		LayerSlot->SetVerticalAlignment(VAlign_Fill);
		LayerSlot->SetPadding(Padding);
	};

	// The background catches every click that is not meant for a panel.
	if (Theme.BackdropBlur > 0.f && !Settings.bAllowMovement)
	{
		UBackgroundBlur* Blur = Make<UBackgroundBlur>();
		Blur->SetBlurStrength(Theme.BackdropBlur);
		Blur->SetVisibility(ESlateVisibility::HitTestInvisible);
		AddLayer(Blur, FMargin(0.f));
	}
	UBorder* Backdrop = Make<UBorder>();
	Backdrop->SetBrush(UQMUITheme::MakeRoundedBrush(Settings.bAllowMovement ? Theme.Backdrop.CopyWithNewOpacity(Theme.Backdrop.A * 0.4f) : Theme.Backdrop, 0.f));
	Backdrop->SetVisibility(ESlateVisibility::Visible);
	AddLayer(Backdrop, FMargin(0.f));

	UHorizontalBox* PanelRow = Make<UHorizontalBox>();
	const auto AddPanel = [this, PanelRow](UWidget* Panel)
	{
		USizeBox* Frame = Make<USizeBox>();
		Frame->SetMinDesiredWidth(PanelWidth + PanelGap);
		Frame->SetHeightOverride(PanelHeight);
		Frame->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		if (Panel)
		{
			CastChecked<USizeBoxSlot>(Frame->AddChild(Panel))->SetPadding(FMargin(PanelGap * 0.5f, 0.f));
		}
		Add(PanelRow, Frame);
		return Frame;
	};
	SubjectBox = AddPanel(nullptr);
	SubjectBox->SetVisibility(ESlateVisibility::Collapsed);
	CharacterPanel = Make<UQMCharacterPanel>(CharacterPanelClass);
	AddPanel(CharacterPanel);
	InventoryPanel = Make<UQMInventoryPanel>(InventoryPanelClass);
	AddPanel(InventoryPanel);

	UVerticalBox* Column = Make<UVerticalBox>();
	UHorizontalBox* TabRow = Make<UHorizontalBox>();
	TabBox = TabRow;
	Add(Column, TabRow, 0.f, FMargin(0.f, 0.f, 0.f, 12.f), HAlign_Center);
	Add(Column, PanelRow, 0.f, FMargin(0.f), HAlign_Center);
	QuickBar = Make<UQMQuickBar>(QuickBarClass);
	Add(Column, QuickBar, 0.f, FMargin(0.f, 14.f, 0.f, 0.f), HAlign_Center);
	KeyHints = Make<UQMKeyHints>();
	Add(Column, MakeSized(KeyHints, 0.f, 24.f), 0.f, FMargin(0.f, 16.f, 0.f, 0.f), HAlign_Center);

	// Makes everything smaller if the window is too narrow or the screen is split.
	UScaleBox* Fit = Make<UScaleBox>();
	Fit->SetStretch(EStretch::ScaleToFit);
	Fit->SetStretchDirection(EStretchDirection::DownOnly);
	Fit->AddChild(Column);
	USafeZone* SafeZone = Make<USafeZone>();
	SafeZone->AddChild(Fit);
	Content = SafeZone;
	AddLayer(SafeZone, FMargin(30.f, 24.f));

	Notifications = Make<UQMNotificationList>();
	Notifications->bFromTop = true;
	Notifications->MaxMessages = 2;
	UOverlaySlot* NotificationSlot = Layers->AddChildToOverlay(Notifications);
	NotificationSlot->SetHorizontalAlignment(HAlign_Center);
	NotificationSlot->SetVerticalAlignment(VAlign_Top);
	NotificationSlot->SetPadding(FMargin(0.f, 24.f, 0.f, 0.f));

	PopupBackground = Make<UBorder>();
	PopupBackground->SetVisibility(ESlateVisibility::Collapsed);
	AddLayer(PopupBackground, FMargin(0.f));
	PopupCanvas = Make<UCanvasPanel>();
	PopupCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	AddLayer(PopupCanvas, FMargin(0.f));
	TooltipCanvas = Make<UCanvasPanel>();
	TooltipCanvas->SetVisibility(ESlateVisibility::HitTestInvisible);
	AddLayer(TooltipCanvas, FMargin(0.f));

	if (FMath::IsNearlyEqual(Settings.Scale, 1.f))
	{
		WidgetTree->RootWidget = Layers;
	}
	else
	{
		UScaleBox* Scaled = Make<UScaleBox>();
		Scaled->SetStretch(EStretch::UserSpecified);
		Scaled->SetUserSpecifiedScale(Settings.Scale);
		Scaled->AddChild(Layers);
		WidgetTree->RootWidget = Scaled;
	}
}

void UQMScreen::HandleTreeReady()
{
	if (TooltipCanvas)
	{
		const auto AddTooltip = [this]()
		{
			UQMTooltip* NewTooltip = Make<UQMTooltip>(TooltipClass);
			TooltipCanvas->AddChildToCanvas(NewTooltip)->SetAutoSize(true);
			SetShown(NewTooltip, false);
			return NewTooltip;
		};
		Tooltip = AddTooltip();
		ComparisonTooltip = AddTooltip();
	}
	SetShown(KeyHints, UQMUISettings::Get().bShowKeyHints, ESlateVisibility::HitTestInvisible);
	SetVisibility(ESlateVisibility::Visible);
}

void UQMScreen::NativeConstruct()
{
	Super::NativeConstruct();
	Age = 0.f;
	if (Content)
	{
		Content->SetRenderOpacity(0.f);
	}
}

// ------------------------------------------------------------------------------------------------------------------- Tabs

void UQMScreen::SetSubject(UObject* NewSubject)
{
	EnsureTree();
	ClosePopup();
	CancelCarry();
	TargetingItem = FQMItemContext();
	OpenedSubject = NewSubject;
	CreateTabs();
	ShowTab(0);
}

void UQMScreen::CreateTabs()
{
	Tabs.Reset();
	const auto AddTab = [this](const FText& Name, EQMUIIcon Icon, UObject* Subject)
	{
		FTab& Tab = Tabs.AddDefaulted_GetRef();
		Tab.Name = Name;
		Tab.Icon = Icon;
		Tab.Subject = Subject;
	};
	const UQMInventoryComponent* Player = GetPlayerInventory();
	if (UQMCraftingComponent* Crafting = Cast<UQMCraftingComponent>(OpenedSubject))
	{
		AddTab(LOCTEXT("TabCrafting", "Crafting"), EQMUIIcon::Hammer, Crafting);
		UQMInventoryComponent* Storage = UQMInventoryComponent::FindOn(Crafting->GetOwner());
		if (Storage && Storage != Player && Storage->ScreenSubject == Crafting && Storage->IsUsedBy(Player))
		{
			AddTab(LOCTEXT("TabStorage", "Storage"), EQMUIIcon::Chest, Storage);
		}
	}
	else if (UQMVendorComponent* Vendor = Cast<UQMVendorComponent>(OpenedSubject))
	{
		AddTab(Vendor->GetVendorName(), EQMUIIcon::Cart, Vendor);
	}
	else if (AQMTradeSession* Trade = Cast<AQMTradeSession>(OpenedSubject))
	{
		AddTab(LOCTEXT("TabTrade", "Trade"), EQMUIIcon::Handshake, Trade);
	}
	else if (UQMInventoryComponent* Inventory = Cast<UQMInventoryComponent>(OpenedSubject))
	{
		AddTab(Inventory->GetInventoryName(), EQMUIIcon::Chest, Inventory);
	}
	else
	{
		AddTab(LOCTEXT("TabInventory", "Inventory"), EQMUIIcon::Backpack, nullptr);
		const AActor* Avatar = Player ? Player->GetAvatar() : nullptr;
		UQMCraftingComponent* HandCrafting = Avatar && UQMUISettings::Get().bShowHandCrafting ? Avatar->FindComponentByClass<UQMCraftingComponent>() : nullptr;
		if (HandCrafting)
		{
			AddTab(LOCTEXT("TabCrafting", "Crafting"), EQMUIIcon::Hammer, HandCrafting);
		}
	}

	TabButtons.Reset();
	if (TabBox)
	{
		TabBox->ClearChildren();
		for (int32 Index = 0; Index < Tabs.Num(); ++Index)
		{
			UQMButton* Button = MakeButton(Tabs[Index].Name, Tabs[Index].Icon, FSimpleDelegate::CreateWeakLambda(this, [this, Index]() { ShowTab(Index); }), EQMButtonStyle::Quiet);
			Button->SetContentPadding(FMargin(18.f, 7.f));
			if (UHorizontalBox* Row = Cast<UHorizontalBox>(TabBox))
			{
				Add(Row, Button, 0.f, FMargin(3.f, 0.f));
			}
			else
			{
				TabBox->AddChild(Button);
			}
			TabButtons.Add(Button);
		}
		SetShown(TabBox, Tabs.Num() > 1);
	}
}

void UQMScreen::ShowTab(int32 Index)
{
	if (!Tabs.IsValidIndex(Index))
	{
		return;
	}
	ClosePopup();
	CancelCarry();
	CurrentTab = Index;
	ShownSubject = Tabs[Index].Subject.Get();
	for (int32 ButtonIndex = 0; ButtonIndex < TabButtons.Num(); ++ButtonIndex)
	{
		TabButtons[ButtonIndex]->SetSelected(ButtonIndex == Index);
	}

	SubjectPanel = CreateSubjectPanel(ShownSubject);
	if (SubjectBox)
	{
		SubjectBox->ClearChildren();
		if (SubjectPanel)
		{
			UPanelSlot* PanelSlot = SubjectBox->AddChild(SubjectPanel);
			if (USizeBoxSlot* SizeBoxSlot = Cast<USizeBoxSlot>(PanelSlot))
			{
				SizeBoxSlot->SetPadding(FMargin(PanelGap * 0.5f, 0.f));
			}
		}
		SetShown(SubjectBox, SubjectPanel != nullptr);
	}

	const UQMInventoryComponent* Player = GetPlayerInventory();
	const bool bCharacter = CharacterPanel && UQMUISettings::Get().bShowCharacter && UQMCharacterPanel::HasEquipment(Player) && (!SubjectPanel || HasSpaceForCharacter());
	SetShown(CharacterPanel, bCharacter);
	if (InventoryPanel)
	{
		InventoryPanel->SetEquipmentHidden(bCharacter);
	}
	SetShown(QuickBar, Player && Player->GetQuickSlots().Num() > 0, ESlateVisibility::Visible);

	if (!bPointerMode)
	{
		SetActiveWidget(GetFirstView());
	}
	bTooltipDirty = true;
	bHintsDirty = true;
	OnSubjectShown(ShownSubject);
}

void UQMScreen::ShowNextTab()
{
	if (Tabs.Num() > 1)
	{
		ShowTab((CurrentTab + 1) % Tabs.Num());
		PlayThemeSound(GetTheme()->ClickSound);
	}
	else
	{
		ShowNextPanel(false);
	}
}

UQMWidget* UQMScreen::CreateSubjectPanel(UObject* Subject)
{
	if (UQMVendorComponent* Vendor = Cast<UQMVendorComponent>(Subject))
	{
		UQMVendorPanel* Panel = Make<UQMVendorPanel>(VendorPanelClass);
		Panel->SetVendor(Vendor);
		return Panel;
	}
	if (UQMCraftingComponent* Crafting = Cast<UQMCraftingComponent>(Subject))
	{
		UQMCraftingPanel* Panel = Make<UQMCraftingPanel>(CraftingPanelClass);
		Panel->SetCrafting(Crafting);
		return Panel;
	}
	if (AQMTradeSession* Trade = Cast<AQMTradeSession>(Subject))
	{
		UQMTradePanel* Panel = Make<UQMTradePanel>(TradePanelClass);
		Panel->SetTrade(Trade);
		return Panel;
	}
	if (UQMInventoryComponent* Inventory = Cast<UQMInventoryComponent>(Subject))
	{
		UQMInventoryPanel* Panel = Make<UQMInventoryPanel>(InventoryPanelClass);
		Panel->SetInventory(Inventory);
		return Panel;
	}
	return nullptr;
}

bool UQMScreen::HasSpaceForCharacter() const
{
	// Three panels next to each other need a wide window. Otherwise, all of them would have to become very small.
	const ULocalPlayer* Player = GetOwningLocalPlayer();
	FVector2D ViewportSize = FVector2D::ZeroVector;
	if (Player && Player->ViewportClient)
	{
		Player->ViewportClient->GetViewportSize(ViewportSize);
		ViewportSize *= Player->Size;
	}
	return ViewportSize.Y > 0.0 && ViewportSize.X / ViewportSize.Y > 1.55;
}

TArray<UQMWidget*> UQMScreen::GetPanels() const
{
	TArray<UQMWidget*> Panels;
	for (UQMWidget* Panel : { ToRawPtr(SubjectPanel), static_cast<UQMWidget*>(CharacterPanel), static_cast<UQMWidget*>(InventoryPanel), static_cast<UQMWidget*>(QuickBar) })
	{
		if (IsShown(Panel))
		{
			Panels.Add(Panel);
		}
	}
	return Panels;
}

UQMWidget* UQMScreen::GetFirstView() const
{
	for (const UQMWidget* Panel : GetPanels())
	{
		// Starting at the equipment would be a detour.
		UQMWidget* View = Panel != CharacterPanel ? Panel->GetFirstView() : nullptr;
		if (View && View->CanBeActive())
		{
			return View;
		}
	}
	return nullptr;
}

bool UQMScreen::CheckSubject(float DeltaTime)
{
	SubjectCheckAge += DeltaTime;
	if (!OpenedSubject || SubjectCheckAge < 0.3f)
	{
		return true;
	}
	SubjectCheckAge = 0.f;
	if (!IsValid(OpenedSubject))
	{
		return false;
	}
	// The inventory closes itself when somebody walks away. A station without one does not know who is using it.
	const UQMCraftingComponent* Crafting = Cast<UQMCraftingComponent>(OpenedSubject);
	const UQMInventoryComponent* Player = GetPlayerInventory();
	if (Crafting && Player && Crafting->GetOwner() && Crafting->GetOwner() != Player->GetAvatar())
	{
		return UQMInventoryComponent::GetDistanceBetween(Player->GetAvatar(), Crafting->GetOwner()) <= Player->GetAccessDistance();
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------- Cursor

void UQMScreen::RegisterWidget(UQMWidget* Widget)
{
	Widgets.RemoveAll([](const TWeakObjectPtr<UQMWidget>& Candidate) { return !Candidate.IsValid(); });
	Widgets.AddUnique(Widget);
}

void UQMScreen::UnregisterWidget(UQMWidget* Widget)
{
	Widgets.Remove(Widget);
	if (ActiveWidget == Widget)
	{
		// Something close to it is highlighted in the next frame.
		ActiveWidget = nullptr;
		bTooltipDirty = true;
		bHintsDirty = true;
	}
}

bool UQMScreen::IsReachable(const UQMWidget* Widget) const
{
	if (!IsValid(Widget) || !Widget->CanBeActive())
	{
		return false;
	}
	bool bAllowed = Popup == nullptr;
	for (const UWidget* Current = Widget; Current; Current = GetParentWidget(Current))
	{
		if (!IsShown(Current))
		{
			return false;
		}
		bAllowed |= Current == Popup;
		if (Current == this)
		{
			return bAllowed;
		}
	}
	return false;
}

void UQMScreen::SetActiveWidget(UQMWidget* Widget)
{
	if (ActiveWidget == Widget)
	{
		return;
	}
	if (UQMWidget* Previous = ActiveWidget.Get())
	{
		Previous->SetActive(false);
	}
	ActiveWidget = Widget;
	if (Widget)
	{
		Widget->SetActive(true);
	}
	bTooltipDirty = true;
	bHintsDirty = true;
}

bool UQMScreen::HandlePointerOver(UQMWidget* Widget)
{
	if (Popup && !IsInside(Widget, Popup))
	{
		return false;
	}
	if (!bPointerMode)
	{
		// Slate also reports the mouse if something has moved below it. That must not take the highlight away.
		if (FSlateApplication::Get().GetCursorPos().Equals(IgnoredCursorPosition, 2.0))
		{
			return false;
		}
		bPointerMode = true;
	}
	SetActiveWidget(Widget);
	return true;
}

void UQMScreen::HandlePointerLeft(UQMWidget* Widget)
{
	if (bPointerMode && ActiveWidget == Widget)
	{
		SetActiveWidget(nullptr);
	}
}

void UQMScreen::HandleContentChanged(UQMWidget* Widget)
{
	if (ActiveWidget == Widget)
	{
		bTooltipDirty = true;
		bHintsDirty = true;
	}
}

UQMWidget* UQMScreen::FindNeighbor(const UQMWidget& From, EUINavigation Direction) const
{
	const bool bVertical = Direction == EUINavigation::Up || Direction == EUINavigation::Down;
	const bool bForward = Direction == EUINavigation::Down || Direction == EUINavigation::Right;
	if (bVertical)
	{
		UQMWidget* Linked = (bForward ? From.NeighborBelow : From.NeighborAbove).Get();
		if (IsReachable(Linked))
		{
			return Linked;
		}
	}

	struct FSpan
	{
		double Begin = 0.0;
		double End = 0.0;
	};
	const auto GetAlong = [bVertical](const FSlateRect& Rect) { return bVertical ? FSpan{ Rect.Top, Rect.Bottom } : FSpan{ Rect.Left, Rect.Right }; };
	const auto GetAcross = [bVertical](const FSlateRect& Rect) { return bVertical ? FSpan{ Rect.Left, Rect.Right } : FSpan{ Rect.Top, Rect.Bottom }; };
	const FSlateRect Source = From.GetActiveArea();
	const FSpan SourceAlong = GetAlong(Source);
	const FSpan SourceAcross = GetAcross(Source);

	UQMWidget* Best = nullptr;
	double BestScore = MAX_dbl;
	for (const TWeakObjectPtr<UQMWidget>& Weak : Widgets)
	{
		UQMWidget* Candidate = Weak.Get();
		if (!Candidate || Candidate == &From || !IsReachable(Candidate))
		{
			continue;
		}
		const FSlateRect Area = Candidate->GetCachedGeometry().GetLayoutBoundingRect();
		if (Area.GetSize().X < 1.0 || Area.GetSize().Y < 1.0)
		{
			continue;
		}
		const FSpan Along = GetAlong(Area);
		const FSpan Across = GetAcross(Area);
		const double Distance = bForward ? Along.Begin - SourceAlong.End : SourceAlong.Begin - Along.End;
		if (Distance < -4.0)
		{
			continue;
		}
		// Something straight ahead is better than something that is closer, but far to the side.
		const double Sideways = FMath::Max3(0.0, Across.Begin - SourceAcross.End, SourceAcross.Begin - Across.End);
		const double Score = FMath::Max(0.0, Distance) + Sideways * 2.5;
		if (Score < BestScore)
		{
			Best = Candidate;
			BestScore = Score;
		}
	}
	return Best;
}

UQMWidget* UQMScreen::FindNearest(const FSlateRect& Area) const
{
	UQMWidget* Best = nullptr;
	double BestDistance = MAX_dbl;
	for (const TWeakObjectPtr<UQMWidget>& Weak : Widgets)
	{
		UQMWidget* Candidate = Weak.Get();
		if (!Candidate || !IsReachable(Candidate))
		{
			continue;
		}
		const FSlateRect Other = Candidate->GetCachedGeometry().GetLayoutBoundingRect();
		if (Other.GetSize().X < 1.0 || Other.GetSize().Y < 1.0)
		{
			continue;
		}
		const double X = FMath::Max3(0.0, static_cast<double>(Other.Left - Area.Right), static_cast<double>(Area.Left - Other.Right));
		const double Y = FMath::Max3(0.0, static_cast<double>(Other.Top - Area.Bottom), static_cast<double>(Area.Top - Other.Bottom));
		if (X + Y < BestDistance)
		{
			Best = Candidate;
			BestDistance = X + Y;
		}
	}
	return Best;
}

void UQMScreen::Navigate(EUINavigation Direction)
{
	if (bCarriedByMouse && Carried.IsValid())
	{
		return;
	}
	bPointerMode = false;
	IgnoredCursorPosition = FSlateApplication::Get().GetCursorPos();
	if (Direction == EUINavigation::Next || Direction == EUINavigation::Previous)
	{
		ShowNextPanel(Direction == EUINavigation::Previous);
		return;
	}
	UQMWidget* Current = ActiveWidget.Get();
	if (!IsReachable(Current))
	{
		SetActiveWidget(Popup ? Popup->GetFirstChoice() : GetFirstView());
		return;
	}
	if (Current->MoveActive(Direction))
	{
		return;
	}
	if (UQMWidget* Next = FindNeighbor(*Current, Direction))
	{
		const FSlateRect From = Current->GetActiveArea();
		SetActiveWidget(Next);
		Next->EnterFrom(From, Direction);
	}
}

void UQMScreen::ShowNextPanel(bool bBackwards)
{
	const TArray<UQMWidget*> Panels = GetPanels();
	if (Popup || Panels.Num() == 0)
	{
		return;
	}
	bPointerMode = false;
	IgnoredCursorPosition = FSlateApplication::Get().GetCursorPos();
	const int32 Current = Panels.IndexOfByPredicate([this](const UQMWidget* Panel) { return IsInside(ActiveWidget.Get(), Panel); });
	for (int32 Step = 1; Step <= Panels.Num(); ++Step)
	{
		const int32 Index = (FMath::Max(Current, 0) + (bBackwards ? Panels.Num() * 2 - Step : Step)) % Panels.Num();
		UQMWidget* View = Panels[Index]->GetFirstView();
		if (IsReachable(View))
		{
			SetActiveWidget(View);
			return;
		}
	}
}

bool UQMScreen::GetActiveItem(FQMItemContext& Item) const
{
	const UQMItemView* View = Cast<UQMItemView>(ActiveWidget.Get());
	return View && View->GetActiveCell() != INDEX_NONE && View->GetItemInCell(View->GetActiveCell(), Item);
}

// ------------------------------------------------------------------------------------------------------------------ Focus

void UQMScreen::TakeFocus()
{
	const ULocalPlayer* Player = GetOwningLocalPlayer();
	const TSharedPtr<const FSlateUser> User = Player ? Player->GetSlateUser() : nullptr;
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetUserFocus(User ? User->GetUserIndex() : 0, TakeWidget(), EFocusCause::SetDirectly);
	}
}

void UQMScreen::UpdateFocus()
{
	APlayerController* Player = GetOwningPlayer();
	if (!Player || HasUserFocus(Player) || HasUserFocusedDescendants(Player) || !FSlateApplication::Get().IsActive())
	{
		return;
	}
	// The game takes the focus when its window is activated, for example. Something else, such as the console or a menu of
	// the project, may keep it.
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const TSharedPtr<const FSlateUser> User = LocalPlayer ? LocalPlayer->GetSlateUser() : nullptr;
	const TSharedPtr<SWidget> Focused = User ? User->GetFocusedWidget() : nullptr;
	if (!Focused || Focused == LocalPlayer->ViewportClient->GetGameViewportWidget())
	{
		TakeFocus();
	}
}

bool UQMScreen::IsTyping() const
{
	APlayerController* Player = GetOwningPlayer();
	return Player && !HasUserFocus(Player) && HasUserFocusedDescendants(Player);
}

void UQMScreen::HandleInputDeviceChanged(bool bGamepad)
{
	if (bGamepad && bPointerMode && !(Carried.IsValid() && bCarriedByMouse))
	{
		bPointerMode = false;
		IgnoredCursorPosition = FSlateApplication::Get().GetCursorPos();
		if (!IsReachable(ActiveWidget.Get()))
		{
			SetActiveWidget(Popup ? Popup->GetFirstChoice() : GetFirstView());
		}
	}
	bHintsDirty = true;
}

// ------------------------------------------------------------------------------------------------------------------- Keys

bool UQMScreen::IsKey(const FQMKeyBinding& Binding, const FKeyEvent& Event) const
{
	const UQMUISubsystem* UI = GetUI();
	return UI && UI->IsKeyOf(Binding, Event.GetKey());
}

FReply UQMScreen::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	static const TSet<FKey> SystemKeys = { EKeys::F1, EKeys::F2, EKeys::F3, EKeys::F4, EKeys::F5, EKeys::F6, EKeys::F7, EKeys::F8, EKeys::F9, EKeys::F10, EKeys::F11, EKeys::F12 };
	if (SystemKeys.Contains(Key) || GetDefault<UInputSettings>()->ConsoleKeys.Contains(Key) || (Key == EKeys::Enter && InKeyEvent.IsAltDown()))
	{
		return FReply::Unhandled();
	}

	const EUINavigation Direction = FSlateApplication::Get().GetNavigationDirectionFromKey(InKeyEvent);
	if (IsTyping())
	{
		const bool bLeavesField = Key == EKeys::Escape || Key.IsGamepadKey() || Direction == EUINavigation::Up || Direction == EUINavigation::Down
			|| Direction == EUINavigation::Next || Direction == EUINavigation::Previous;
		if (!bLeavesField)
		{
			return FReply::Handled();
		}
		TakeFocus();
		if (Direction == EUINavigation::Invalid)
		{
			return FReply::Handled();
		}
	}
	if (HandleKey(InKeyEvent))
	{
		return FReply::Handled();
	}
	if (Direction != EUINavigation::Invalid)
	{
		Navigate(Direction);
		return FReply::Handled();
	}
	return UQMUISettings::Get().bAllowMovement ? FReply::Unhandled() : FReply::Handled();
}

FReply UQMScreen::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	return UQMUISettings::Get().bAllowMovement ? FReply::Unhandled() : FReply::Handled();
}

bool UQMScreen::HandleKey(const FKeyEvent& Event)
{
	const UQMUISettings& Settings = UQMUISettings::Get();
	const bool bInventoryKey = IsKey(UQMSettings::Get().InventoryKey, Event);
	if (bInventoryKey || IsKey(Settings.CloseKey, Event))
	{
		if (!Event.IsRepeat() && (bInventoryKey || !CancelCurrentAction()))
		{
			GetUI()->CloseInventory();
		}
		return true;
	}
	if (Popup)
	{
		return HandlePopupKey(Event);
	}
	if (Carried.IsValid())
	{
		return HandleCarryKey(Event);
	}
	if (IsKey(Settings.NextTabKey, Event) && !(Event.GetKey() == EKeys::Tab && Event.IsShiftDown()))
	{
		if (!Event.IsRepeat())
		{
			ShowNextTab();
		}
		return true;
	}
	return HandleItemKey(Event);
}

bool UQMScreen::HandlePopupKey(const FKeyEvent& Event)
{
	const UQMUISettings& Settings = UQMUISettings::Get();
	if (Event.GetKey() == EKeys::Enter || IsKey(Settings.PrimaryKey, Event))
	{
		if (Event.IsRepeat())
		{
			return true;
		}
		if (UQMWidget* Active = ActiveWidget.Get())
		{
			Active->Accept();
		}
		else
		{
			Popup->AcceptDefault();
		}
		return true;
	}
	if (Popup->bIsMenu && IsKey(Settings.MenuKey, Event))
	{
		ClosePopup();
		return true;
	}
	return false;
}

bool UQMScreen::HandleCarryKey(const FKeyEvent& Event)
{
	const UQMUISettings& Settings = UQMUISettings::Get();
	if (Event.IsRepeat())
	{
		return false;
	}
	if (IsKey(Settings.RotateKey, Event))
	{
		RotateCarried();
		return true;
	}
	if (bCarriedByMouse)
	{
		return false;
	}
	if (Event.GetKey() == EKeys::Enter || IsKey(Settings.MoveKey, Event) || IsKey(Settings.PrimaryKey, Event))
	{
		if (UQMItemView* View = Cast<UQMItemView>(ActiveWidget.Get()))
		{
			View->PlaceCarried(View->GetActiveCell());
		}
		return true;
	}
	if (IsKey(Settings.DropKey, Event))
	{
		DropCarried();
		return true;
	}
	return false;
}

bool UQMScreen::HandleItemKey(const FKeyEvent& Event)
{
	const UQMUISettings& Settings = UQMUISettings::Get();
	FQMItemContext Item;
	const bool bHasItem = GetActiveItem(Item);
	const bool bFirst = !Event.IsRepeat();

	if (Event.GetKey() == EKeys::Enter || IsKey(Settings.PrimaryKey, Event))
	{
		if (bFirst && IsChoosingTarget())
		{
			ChooseTarget(Item);
		}
		else if (UQMWidget* Active = bFirst ? ActiveWidget.Get() : nullptr)
		{
			Active->Accept();
		}
		return true;
	}
	if (IsKey(Settings.MenuKey, Event))
	{
		if (bFirst && bHasItem)
		{
			OpenItemMenu(Item, ActiveWidget->GetActiveArea());
		}
		return true;
	}

	const TPair<const FQMKeyBinding*, EQMItemCommand> Commands[] =
	{
		{ &Settings.TransferKey, EQMItemCommand::Transfer },
		{ &Settings.MoveKey, EQMItemCommand::Move },
		{ &Settings.SplitKey, EQMItemCommand::Split },
		{ &Settings.DropKey, EQMItemCommand::Drop },
		{ &Settings.FavoriteKey, EQMItemCommand::Favorite },
	};
	for (const TPair<const FQMKeyBinding*, EQMItemCommand>& Command : Commands)
	{
		if (IsKey(*Command.Key, Event))
		{
			if (bFirst && bHasItem)
			{
				ExecuteCommand(Command.Value, Item);
			}
			return true;
		}
	}
	if (IsKey(Settings.RotateKey, Event))
	{
		if (bFirst && bHasItem)
		{
			// Turns the item in its place.
			UQMInventoryComponent* Player = GetPlayerInventory();
			const FQMInventoryEntry* Entry = Player && Item.Inventory && !Item.Vendor && !Item.bOffered ? Item.Inventory->FindEntry(Item.Item.Id) : nullptr;
			const FQMContainerConfig* Config = Entry ? Item.Inventory->FindContainer(Entry->Slot.Container) : nullptr;
			const int32 Turns = Entry ? Item.Item.Definition->GetRotationCount() : 1;
			if (Config && Config->Layout == EQMContainerLayout::Grid && Turns > 1)
			{
				Player->RequestMove(Item.Inventory, Entry->Item.Id, Item.Inventory, Entry->Slot, 0, (Entry->Rotation + 1) % Turns);
			}
		}
		return true;
	}
	if (Event.GetKey() == EKeys::Delete)
	{
		if (bFirst && bHasItem)
		{
			ExecuteCommand(EQMItemCommand::Destroy, Item);
		}
		return true;
	}
	const int32 QuickSlot = UQMSettings::Get().QuickSlotKeys.IndexOfByKey(Event.GetKey());
	if (QuickSlot != INDEX_NONE)
	{
		if (bFirst && bHasItem)
		{
			AssignQuickSlot(QuickSlot, Item);
		}
		return true;
	}
	return false;
}

FReply UQMScreen::NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent)
{
	const FKey Key = InAnalogEvent.GetKey();
	if (Key == EKeys::Gamepad_RightX || Key == EKeys::Gamepad_RightY)
	{
		const float Value = FMath::Abs(InAnalogEvent.GetAnalogValue()) > 0.2f ? InAnalogEvent.GetAnalogValue() : 0.f;
		(Key == EKeys::Gamepad_RightX ? RightStick.X : RightStick.Y) = Value;
		return FReply::Handled();
	}
	const EUINavigation Direction = FSlateApplication::Get().GetNavigationDirectionFromAnalog(InAnalogEvent);
	if (Direction != EUINavigation::Invalid)
	{
		Navigate(Direction);
	}
	return FReply::Handled();
}

FNavigationReply UQMScreen::NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply)
{
	// Slate must not move the focus away. The screen has its own cursor.
	return FNavigationReply::Stop();
}

void UQMScreen::ApplyRightStick(float DeltaTime)
{
	if (RightStick.IsNearlyZero())
	{
		return;
	}
	// Turns the character, or whatever is being inspected.
	UQMPreviewView* Preview = CharacterPanel && !Popup ? CharacterPanel->GetPreview() : nullptr;
	for (const TWeakObjectPtr<UQMWidget>& Widget : Widgets)
	{
		if (Popup && IsInside(Widget.Get(), Popup) && Widget->IsA<UQMPreviewView>())
		{
			Preview = CastChecked<UQMPreviewView>(Widget.Get());
		}
	}
	if (Preview)
	{
		Preview->Rotate(FVector2D(-RightStick.X, -RightStick.Y) * 160.0 * DeltaTime);
	}
}

// ------------------------------------------------------------------------------------------------------------------ Mouse

FReply UQMScreen::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// Only clicks that nothing else has used arrive here.
	if (Popup)
	{
		ClosePopup();
	}
	else if (IsCarriedByCursor() && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton && !IsOverPanel(InMouseEvent.GetScreenSpacePosition()))
	{
		DropCarried();
	}
	else if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		CancelCurrentAction();
	}
	return FReply::Handled();
}

bool UQMScreen::IsOverPanel(const FVector2D& ScreenPosition) const
{
	return GetPanels().ContainsByPredicate([&ScreenPosition](const UQMWidget* Panel) { return IsUnderLocation(Panel, ScreenPosition); });
}

bool UQMScreen::NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	if (!Cast<UQMDragDropOperation>(InOperation))
	{
		return Super::NativeOnDragOver(InGeometry, InDragDropEvent, InOperation);
	}
	// The mouse is not over anything that accepts the item.
	const bool bNowOverBackground = !IsOverPanel(InDragDropEvent.GetScreenSpacePosition());
	if (bOverBackground != bNowOverBackground)
	{
		bOverBackground = bNowOverBackground;
		bTooltipDirty = true;
	}
	return true;
}

bool UQMScreen::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	if (!Cast<UQMDragDropOperation>(InOperation))
	{
		return Super::NativeOnDrop(InGeometry, InDragDropEvent, InOperation);
	}
	if (!IsOverPanel(InDragDropEvent.GetScreenSpacePosition()))
	{
		DropCarried();
	}
	EndCarry();
	return true;
}

// ----------------------------------------------------------------------------------------------------------------- Popups

UQMDialog* UQMScreen::CreateDialog()
{
	return Make<UQMDialog>(DialogClass);
}

void UQMScreen::OpenPopup(UQMDialog* Dialog, const FSlateRect& Anchor)
{
	if (!Dialog || !PopupCanvas)
	{
		return;
	}
	UQMWidget* Previous = Popup ? ActiveBeforePopup.Get() : ActiveWidget.Get();
	ClosePopup();
	CancelCarry();
	ActiveBeforePopup = Previous;
	Popup = Dialog;
	PopupAnchor = Anchor;

	UCanvasPanelSlot* PopupSlot = PopupCanvas->AddChildToCanvas(Dialog);
	PopupSlot->SetAutoSize(true);
	if (!Dialog->bIsMenu)
	{
		PopupSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PopupSlot->SetAlignment(FVector2D(0.5, 0.5));
	}
	if (PopupBackground)
	{
		const FLinearColor Color = GetTheme()->Backdrop.CopyWithNewOpacity(Dialog->bIsMenu ? 0.f : 0.6f);
		PopupBackground->SetBrush(UQMUITheme::MakeRoundedBrush(Color, 0.f));
		PopupBackground->SetVisibility(ESlateVisibility::Visible);
	}
	PlacePopup();
	SetActiveWidget(bPointerMode ? nullptr : Dialog->GetFirstChoice());
	bTooltipDirty = true;
	bHintsDirty = true;
}

void UQMScreen::PlacePopup()
{
	UCanvasPanelSlot* PopupSlot = Popup && Popup->bIsMenu ? Cast<UCanvasPanelSlot>(Popup->Slot) : nullptr;
	const FGeometry& Geometry = PopupCanvas ? PopupCanvas->GetCachedGeometry() : GetCachedGeometry();
	const FVector2D Room = Geometry.GetLocalSize();
	if (!PopupSlot || Room.X < 1.0)
	{
		return;
	}
	Popup->ForceLayoutPrepass();
	const FVector2D Size = Popup->GetDesiredSize();
	const FVector2D Min = Geometry.AbsoluteToLocal(FVector2D(PopupAnchor.Left, PopupAnchor.Top));
	const FVector2D Max = Geometry.AbsoluteToLocal(FVector2D(PopupAnchor.Right, PopupAnchor.Bottom));
	FVector2D Position(Max.X + 4.0, Min.Y);
	if (Position.X + Size.X > Room.X - EdgeDistance)
	{
		Position.X = Min.X - Size.X - 4.0;
	}
	Position.X = FMath::Clamp(Position.X, EdgeDistance, FMath::Max(EdgeDistance, Room.X - Size.X - EdgeDistance));
	Position.Y = FMath::Clamp(Position.Y, EdgeDistance, FMath::Max(EdgeDistance, Room.Y - Size.Y - EdgeDistance));
	PopupSlot->SetPosition(Position);
}

void UQMScreen::ClosePopup()
{
	if (!Popup)
	{
		return;
	}
	const bool bWasTyping = IsTyping();
	UQMDialog* Closed = Popup;
	Popup = nullptr;
	SetActiveWidget(nullptr);
	Closed->RemoveFromParent();
	SetShown(PopupBackground, false);
	if (bWasTyping)
	{
		TakeFocus();
	}
	if (!bPointerMode && IsReachable(ActiveBeforePopup.Get()))
	{
		SetActiveWidget(ActiveBeforePopup.Get());
	}
	ActiveBeforePopup = nullptr;
	bTooltipDirty = true;
	bHintsDirty = true;
}

bool UQMScreen::CancelCurrentAction()
{
	if (Popup)
	{
		ClosePopup();
		return true;
	}
	if (Carried.IsValid())
	{
		CancelCarry();
		return true;
	}
	if (IsChoosingTarget())
	{
		TargetingItem = FQMItemContext();
		bTooltipDirty = true;
		bHintsDirty = true;
		return true;
	}
	return false;
}

// --------------------------------------------------------------------------------------------------------------- Tooltips

FSlateRect UQMScreen::GetCursorArea() const
{
	const FVector2D Cursor = FSlateApplication::Get().GetCursorPos();
	return FSlateRect(Cursor.X, Cursor.Y, Cursor.X + 14.0, Cursor.Y + 14.0);
}

const FQMInventoryEntry* UQMScreen::FindComparison(const FQMItemContext& Item) const
{
	const UQMInventoryComponent* Player = GetPlayerInventory();
	const UQMFragment_Equippable* Equippable = Item.Item.Definition->FindFragment<UQMFragment_Equippable>();
	if (!Equippable || !Player || !UQMUISettings::Get().bCompareWithEquipment || Player->IsEquipped(Item.Item.Id))
	{
		return nullptr;
	}
	for (const FGameplayTag& SlotTag : Equippable->Slots)
	{
		const FQMInventoryEntry* Worn = Player->FindEquippedEntry(SlotTag);
		if (Worn && Worn->Item.Definition)
		{
			return Worn;
		}
	}
	return nullptr;
}

FText UQMScreen::GetCarryHint() const
{
	const UQMInventoryComponent* Player = GetPlayerInventory();
	const FQMItemContext& Source = Carried.Source;
	const UQMContainerView* View = Cast<UQMContainerView>(ActiveWidget.Get());
	if (View && View->GetActiveCell() != INDEX_NONE)
	{
		const EQMResult Result = View->GetDropResult();
		const bool bWorks = Result == EQMResult::Success || Result == EQMResult::Partial || Result == EQMResult::NothingToDo;
		return bWorks ? FText::GetEmpty() : QMText::GetResultText(Result);
	}
	if (ActiveWidget.IsValid() || !bCarriedByMouse || !bOverBackground || Source.Inventory != Player || Source.bOffered || Source.Vendor)
	{
		return FText::GetEmpty();
	}
	return Source.Item.Definition->bCanDrop ? LOCTEXT("DropHint", "Drop on the ground") : LOCTEXT("CannotDropHint", "This cannot be dropped");
}

bool UQMScreen::FillTooltip()
{
	if (!Tooltip || !ComparisonTooltip)
	{
		return false;
	}
	SetShown(ComparisonTooltip, false);
	FText Text;
	const UQMWidget* Active = ActiveWidget.Get();
	const UQMItemView* View = Cast<UQMItemView>(Active);
	if (Carried.IsValid())
	{
		Text = GetCarryHint();
	}
	else if (View && View->GetActiveCell() != INDEX_NONE)
	{
		FQMItemContext Item;
		if (View->GetItemInCell(View->GetActiveCell(), Item) && Item.Item.Definition)
		{
			const FQMInventoryEntry* Worn = FindComparison(Item);
			Tooltip->ShowItem(Item, FText::GetEmpty(), Worn ? &Worn->Item : nullptr);
			if (Worn)
			{
				FQMItemContext Comparison;
				Comparison.Item = Worn->Item;
				Comparison.Inventory = GetPlayerInventory();
				Comparison.Slot = Worn->Slot;
				ComparisonTooltip->ShowItem(Comparison, LOCTEXT("Equipped", "Equipped"), nullptr);
				SetShown(ComparisonTooltip, true, ESlateVisibility::HitTestInvisible);
			}
			return true;
		}
		Text = View->GetEmptyCellText(View->GetActiveCell());
	}
	else if (Active)
	{
		Text = Active->GetHelpText();
	}
	if (Text.IsEmpty())
	{
		return false;
	}
	Tooltip->ShowText(Text);
	return true;
}

void UQMScreen::UpdateTooltip(float DeltaTime)
{
	// Times and conditions change without anybody telling us.
	TooltipRefreshAge += DeltaTime;
	if (bTooltipDirty || (bTooltipWanted && TooltipRefreshAge > 1.f))
	{
		bTooltipDirty = false;
		TooltipRefreshAge = 0.f;
		bTooltipWanted = FillTooltip();
	}
	TooltipAge = bTooltipWanted ? TooltipAge + DeltaTime : 0.f;
	const bool bVisible = bTooltipWanted && (TooltipAge > TooltipDelay || Carried.IsValid());
	SetShown(TooltipCanvas, bVisible, ESlateVisibility::HitTestInvisible);
	SetShown(Tooltip, bVisible, ESlateVisibility::HitTestInvisible);
	if (bVisible)
	{
		PlaceTooltips();
	}
}

void UQMScreen::PlaceTooltips()
{
	const FGeometry& Geometry = TooltipCanvas->GetCachedGeometry();
	const FVector2D Room = Geometry.GetLocalSize();
	UCanvasPanelSlot* TooltipSlot = Cast<UCanvasPanelSlot>(Tooltip->Slot);
	UCanvasPanelSlot* ComparisonSlot = Cast<UCanvasPanelSlot>(ComparisonTooltip->Slot);
	if (!TooltipSlot || !ComparisonSlot || Room.X < 1.0)
	{
		return;
	}
	const UQMWidget* Active = ActiveWidget.Get();
	const bool bAtCursor = bPointerMode || !Active;
	const FSlateRect Area = bAtCursor ? GetCursorArea() : Active->GetActiveArea();
	const FVector2D Min = Geometry.AbsoluteToLocal(FVector2D(Area.Left, Area.Top));
	const FVector2D Max = Geometry.AbsoluteToLocal(FVector2D(Area.Right, Area.Bottom));

	const bool bCompare = IsShown(ComparisonTooltip);
	Tooltip->ForceLayoutPrepass();
	const FVector2D Size = Tooltip->GetDesiredSize();
	FVector2D OtherSize = FVector2D::ZeroVector;
	if (bCompare)
	{
		ComparisonTooltip->ForceLayoutPrepass();
		OtherSize = ComparisonTooltip->GetDesiredSize();
	}
	constexpr double Gap = 8.0;
	const double TotalWidth = Size.X + (bCompare ? OtherSize.X + Gap : 0.0);
	const double RightRoom = Room.X - EdgeDistance - Max.X - Gap;
	const double LeftRoom = Min.X - Gap - EdgeDistance;
	const bool bRight = RightRoom >= TotalWidth || RightRoom >= LeftRoom;

	// While an item is dragged, the text goes below it.
	const double Top = Carried.IsValid() && bAtCursor ? Max.Y + GetCarriedSize().Y * 0.5 : Min.Y;
	const double Y = FMath::Clamp(Top, EdgeDistance, FMath::Max(EdgeDistance, Room.Y - FMath::Max(Size.Y, OtherSize.Y) - EdgeDistance));
	const double X = FMath::Clamp(bRight ? Max.X + Gap : Min.X - Gap - Size.X, EdgeDistance, FMath::Max(EdgeDistance, Room.X - Size.X - EdgeDistance));
	TooltipSlot->SetPosition(FVector2D(X, Y));
	ComparisonSlot->SetPosition(FVector2D(bRight ? X + Size.X + Gap : X - Gap - OtherSize.X, Y));
}

// -------------------------------------------------------------------------------------------------------------- Key hints

void UQMScreen::RefreshHints()
{
	bHintsDirty = false;
	const UQMUISubsystem* UI = GetUI();
	if (!KeyHints || !UI || !UQMUISettings::Get().bShowKeyHints)
	{
		return;
	}
	const UQMUISettings& Settings = UQMUISettings::Get();
	TArray<FQMKeyHint> Hints;
	const auto AddHint = [&](const FQMKeyBinding& Binding, const FText& Text) { Hints.Emplace(UI->GetShownKey(Binding), Text); };
	const bool bMouse = bPointerMode && !UI->IsUsingGamepad();
	const FText Cancel = LOCTEXT("HintCancel", "Cancel");

	if (Popup)
	{
		AddHint(Settings.PrimaryKey, LOCTEXT("HintChoose", "Choose"));
		AddHint(Settings.CloseKey, LOCTEXT("HintBack", "Back"));
	}
	else if (Carried.IsValid())
	{
		if (!bCarriedByMouse)
		{
			AddHint(Settings.MoveKey, LOCTEXT("HintPlace", "Put down"));
		}
		if (Carried.Source.Item.Definition && Carried.Source.Item.Definition->GetRotationCount() > 1)
		{
			AddHint(Settings.RotateKey, LOCTEXT("HintRotate", "Turn"));
		}
		AddHint(Settings.CloseKey, Cancel);
	}
	else if (IsChoosingTarget())
	{
		AddHint(Settings.PrimaryKey, FText::Format(LOCTEXT("HintTarget", "Use {0} on this item"), TargetingItem.Item.GetDisplayName()));
		AddHint(Settings.CloseKey, Cancel);
	}
	else
	{
		FQMItemContext Item;
		if (GetActiveItem(Item))
		{
			const TArray<FQMItemAction> Actions = GetCommands(Item);
			const EQMItemCommand Primary = GetPrimaryCommand(Item);
			const auto AddCommand = [&](const FQMKeyBinding& Binding, EQMItemCommand Command)
			{
				if (const FQMItemAction* Action = Actions.FindByPredicate([Command](const FQMItemAction& Candidate) { return Candidate.Command == Command; }))
				{
					AddHint(Binding, Action->Label);
				}
			};
			AddCommand(Settings.PrimaryKey, Primary);
			if (Actions.Num() > 0)
			{
				Hints.Emplace(bMouse ? EKeys::RightMouseButton : UI->GetShownKey(Settings.MenuKey), LOCTEXT("HintMenu", "More"));
			}
			if (!bMouse)
			{
				AddCommand(Settings.MoveKey, EQMItemCommand::Move);
			}
			AddCommand(Settings.SplitKey, EQMItemCommand::Split);
			AddCommand(Settings.DropKey, EQMItemCommand::Drop);
		}
		else if (!bMouse && ActiveWidget.IsValid() && !ActiveWidget->IsA<UQMItemView>())
		{
			AddHint(Settings.PrimaryKey, LOCTEXT("HintChoose", "Choose"));
		}
		if (Tabs.Num() > 1)
		{
			AddHint(Settings.NextTabKey, Tabs[(CurrentTab + 1) % Tabs.Num()].Name);
		}
		AddHint(Settings.CloseKey, LOCTEXT("HintClose", "Close"));
	}
	KeyHints->SetHints(Hints);
}

// ------------------------------------------------------------------------------------------------------------------- Tick

void UQMScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	UQMUISubsystem* UI = GetUI();
	if (!UI || UI->GetScreen() != this)
	{
		return;
	}
	Age += InDeltaTime;
	if (Content)
	{
		Content->SetRenderOpacity(FMath::Min(1.f, Age / ScreenFadeTime));
	}
	if (!CheckSubject(InDeltaTime))
	{
		UI->CloseInventory();
		return;
	}

	// The item may have been taken away, for example because somebody else was faster.
	const FQMItemContext& Source = Carried.Source;
	if (Carried.IsValid() && Source.Inventory && !Source.Vendor && !Source.bOffered && !Source.Inventory->FindEntry(Source.Item.Id))
	{
		CancelCarry();
	}
	if (IsChoosingTarget() && !RefreshItem(TargetingItem))
	{
		CancelCurrentAction();
	}

	if (UQMWidget* Active = ActiveWidget.Get())
	{
		if (IsReachable(Active))
		{
			LastActiveArea = Active->GetActiveArea();
		}
		else
		{
			SetActiveWidget(nullptr);
		}
	}
	if (!bPointerMode && !ActiveWidget.IsValid())
	{
		// Whatever was highlighted is gone.
		SetActiveWidget(Popup ? Popup->GetFirstChoice() : FindNearest(LastActiveArea));
	}
	if (Carried.IsValid() && bCarriedByMouse)
	{
		const FVector2D Cursor = FSlateApplication::Get().GetCursorPos();
		for (UQMInventoryPanel* Panel : { ToRawPtr(InventoryPanel), Cast<UQMInventoryPanel>(SubjectPanel) })
		{
			if (Panel)
			{
				Panel->ScrollWhileDragging(Cursor, InDeltaTime);
			}
		}
	}

	ApplyRightStick(InDeltaTime);
	UpdateFocus();
	PlacePopup();
	UpdateTooltip(InDeltaTime);
	if (bHintsDirty)
	{
		RefreshHints();
	}
}

#undef LOCTEXT_NAMESPACE
