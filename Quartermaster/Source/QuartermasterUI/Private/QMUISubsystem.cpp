// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMUISubsystem.h"

#include "Crafting/QMCraftingComponent.h"
#include "Crafting/QMRecipe.h"
#include "Engine/AssetManager.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "Kismet/GameplayStatics.h"
#include "QMIconCache.h"
#include "QMInputDeviceWatcher.h"
#include "QMUISettings.h"
#include "QMUITheme.h"
#include "Sound/SoundBase.h"
#include "Trade/QMCurrency.h"
#include "Trade/QMTradeSession.h"
#include "Trade/QMVendorComponent.h"
#include "Widgets/QMHud.h"
#include "Widgets/QMNotificationList.h"
#include "Widgets/QMScreen.h"
#include "World/QMInteractorComponent.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	bool IsRunning(const AQMTradeSession& Trade)
	{
		return Trade.GetState() == EQMTradeState::Invited || Trade.GetState() == EQMTradeState::Active;
	}
}

UQMUISubsystem* UQMUISubsystem::Get(const APlayerController* Player)
{
	const ULocalPlayer* LocalPlayer = Player ? Player->GetLocalPlayer() : nullptr;
	return LocalPlayer ? LocalPlayer->GetSubsystem<UQMUISubsystem>() : nullptr;
}

void UQMUISubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Theme = UQMUISettings::Get().Theme.LoadSynchronous();
	TickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UQMUISubsystem::Tick));
	TearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UQMUISubsystem::HandleWorldGone);
	CleanupHandle = FWorldDelegates::OnWorldCleanup.AddWeakLambda(this, [this](UWorld* World, bool, bool) { HandleWorldGone(World); });
	if (FSlateApplication::IsInitialized())
	{
		DeviceWatcher = MakeShared<FQMInputDeviceWatcher>(*this);
		FSlateApplication::Get().RegisterInputPreProcessor(DeviceWatcher);
	}
}

void UQMUISubsystem::Deinitialize()
{
	ReleaseAll();
	FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
	FWorldDelegates::OnWorldBeginTearDown.Remove(TearDownHandle);
	FWorldDelegates::OnWorldCleanup.Remove(CleanupHandle);
	if (DeviceWatcher && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(DeviceWatcher);
	}
	DeviceWatcher.Reset();
	SoundHandle.Reset();
	Super::Deinitialize();
}

// ------------------------------------------------------------------------------------------------------------- The player

APlayerController* UQMUISubsystem::FindPlayer() const
{
	const ULocalPlayer* Player = GetLocalPlayer();
	return Player ? ToRawPtr(Player->PlayerController) : nullptr;
}

void UQMUISubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);
	ReleaseAll();
}

void UQMUISubsystem::HandleWorldGone(UWorld* World)
{
	// Widgets refer to things in the level and would keep all of it in memory.
	const UObject* Used = Inventory.IsValid() ? static_cast<UObject*>(Inventory.Get()) : Hud;
	if (World && World->IsGameWorld() && Used && Used->GetWorld() == World)
	{
		ReleaseAll();
	}
}

void UQMUISubsystem::ReleaseAll()
{
	if (Screen)
	{
		RemoveScreen();
	}
	if (Hud)
	{
		Hud->RemoveFromParent();
		Hud = nullptr;
	}
	Invitation.Reset();
	BindTrade(nullptr);
	BindInteractor(nullptr);
	BindInventory(nullptr);
}

bool UQMUISubsystem::Tick(float DeltaTime)
{
	const APlayerController* Player = FindPlayer();
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;

	// The inventory may be on the character, the controller or the player state, and it may be added or replaced at any time.
	TimeSinceSearch += DeltaTime;
	if (TimeSinceSearch > 0.1f || !Inventory.IsValid())
	{
		TimeSinceSearch = 0.f;
		UQMInventoryComponent* Found = nullptr;
		if (Player && Player->HasActorBegunPlay())
		{
			for (const AActor* Candidate : { static_cast<const AActor*>(Pawn), static_cast<const AActor*>(Player), static_cast<const AActor*>(ToRawPtr(Player->PlayerState)) })
			{
				Found = Candidate ? UQMInventoryComponent::FindOn(Candidate) : nullptr;
				if (Found)
				{
					break;
				}
			}
		}
		if (Found != Inventory.Get())
		{
			CloseInventory();
			BindInventory(Found);
		}
		UQMInteractorComponent* FoundInteractor = Found && Found->GetOwner() ? Found->GetOwner()->FindComponentByClass<UQMInteractorComponent>() : nullptr;
		if (FoundInteractor != Interactor.Get())
		{
			BindInteractor(FoundInteractor);
		}
		UpdateHud();
	}
	if (Screen && !Inventory.IsValid())
	{
		CloseInventory();
	}
	if (Invitation.IsValid() && !Invitation->IsWaitingFor(Inventory.Get()))
	{
		SetInvitation(nullptr);
	}
	return true;
}

void UQMUISubsystem::BindInventory(UQMInventoryComponent* NewInventory)
{
	if (UQMInventoryComponent* Previous = Inventory.Get())
	{
		Previous->OnRequestCompleted.RemoveAll(this);
		Previous->OnItemReceived.RemoveAll(this);
		Previous->OnItemBroken.RemoveAll(this);
		Previous->OnItemSpoiled.RemoveAll(this);
		Previous->OnItemEquipped.RemoveAll(this);
		Previous->OnInventoryChanged.RemoveAll(this);
		Previous->OnRecipeLearned.RemoveAll(this);
		Previous->OnScreenRequested.RemoveAll(this);
		Previous->OnScreenClosed.RemoveAll(this);
	}
	Inventory = NewInventory;
	if (NewInventory)
	{
		NewInventory->OnRequestCompleted.AddDynamic(this, &UQMUISubsystem::HandleRequestCompleted);
		NewInventory->OnItemReceived.AddDynamic(this, &UQMUISubsystem::HandleItemReceived);
		NewInventory->OnItemBroken.AddDynamic(this, &UQMUISubsystem::HandleItemBroken);
		NewInventory->OnItemSpoiled.AddDynamic(this, &UQMUISubsystem::HandleItemSpoiled);
		NewInventory->OnItemEquipped.AddDynamic(this, &UQMUISubsystem::HandleItemEquipped);
		NewInventory->OnInventoryChanged.AddDynamic(this, &UQMUISubsystem::HandleInventoryChanged);
		NewInventory->OnRecipeLearned.AddDynamic(this, &UQMUISubsystem::HandleRecipeLearned);
		NewInventory->OnScreenRequested.AddUObject(this, &UQMUISubsystem::HandleScreenRequested);
		NewInventory->OnScreenClosed.AddUObject(this, &UQMUISubsystem::HandleScreenClosed);
		HandleInventoryChanged(NewInventory);

		PreloadTheme();
	}
}

void UQMUISubsystem::BindInteractor(UQMInteractorComponent* NewInteractor)
{
	if (UQMInteractorComponent* Previous = Interactor.Get())
	{
		Previous->OnInventoryKey.RemoveAll(this);
	}
	Interactor = NewInteractor;
	if (NewInteractor)
	{
		NewInteractor->OnInventoryKey.AddDynamic(this, &UQMUISubsystem::HandleInventoryKey);
		if (Screen)
		{
			NewInteractor->SetPaused(true);
		}
	}
}

// -------------------------------------------------------------------------------------------------------------------- HUD

void UQMUISubsystem::UpdateHud()
{
	const bool bWanted = UQMUISettings::Get().bEnabled && bHudVisible && Inventory.IsValid();
	APlayerController* Player = FindPlayer();
	if (Hud && (!bWanted || Hud->GetOwningPlayer() != Player || !Hud->IsInViewport()))
	{
		Hud->RemoveFromParent();
		Hud = nullptr;
	}
	if (!Hud && bWanted && Player && Player->IsLocalController())
	{
		UClass* HudClass = UQMUISettings::Get().HudClass.LoadSynchronous();
		Hud = CreateWidget<UQMHud>(Player, HudClass ? HudClass : UQMHud::StaticClass());
		if (Hud)
		{
			// Messages stay visible in front of the screen.
			Hud->AddToPlayerScreen(UQMUISettings::Get().ZOrder + 1);
			Hud->SetScreenOpen(Screen != nullptr);
			SetInvitation(Invitation.Get());
		}
	}
}

void UQMUISubsystem::SetHudVisible(bool bVisible)
{
	bHudVisible = bVisible;
	UpdateHud();
}

void UQMUISubsystem::ShowNotification(const FText& Message, EQMUIIcon Icon, FLinearColor Color, float Duration)
{
	UQMNotificationList* List = Screen && Screen->GetNotifications() ? Screen->GetNotifications() : Hud ? Hud->GetNotifications() : nullptr;
	if (List && !Message.IsEmpty() && UQMUISettings::Get().bShowNotifications)
	{
		List->ShowMessage(Message, Icon, Color, Duration);
	}
}

const UQMUITheme* UQMUISubsystem::GetTheme() const
{
	return Theme ? ToRawPtr(Theme) : &UQMUITheme::GetDefaultTheme();
}

void UQMUISubsystem::SetTheme(UQMUITheme* NewTheme)
{
	Theme = NewTheme ? NewTheme : UQMUISettings::Get().Theme.LoadSynchronous();
	PreloadTheme();

	// Colors and fonts are applied when the widgets are created.
	if (Hud)
	{
		Hud->RemoveFromParent();
		Hud = nullptr;
	}
	UpdateHud();
	if (Screen)
	{
		UObject* Subject = Screen->GetOpenedSubject();
		RemoveScreen();
		OpenSubject(Subject);
	}
}

void UQMUISubsystem::PreloadTheme()
{
	// Symbols and sounds are ready when the screen is opened for the first time.
	const UQMUITheme* Current = GetTheme();
	for (const TPair<EQMUIIcon, TSoftObjectPtr<UTexture2D>>& Icon : Current->Icons)
	{
		UQMIconCache::Find(Icon.Value);
	}
	TArray<FSoftObjectPath> Sounds;
	for (const TSoftObjectPtr<USoundBase>* Sound : { &Current->OpenSound, &Current->CloseSound, &Current->ClickSound, &Current->GrabSound, &Current->PlaceSound, &Current->EquipSound, &Current->MoneySound, &Current->ErrorSound })
	{
		if (!Sound->IsNull())
		{
			Sounds.Add(Sound->ToSoftObjectPath());
		}
	}
	SoundHandle.Reset();
	if (Sounds.Num() > 0)
	{
		SoundHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Sounds);
	}
}

void UQMUISubsystem::PlaySound(const TSoftObjectPtr<USoundBase>& Sound) const
{
	const APlayerController* Player = FindPlayer();
	USoundBase* Loaded = Sound.IsNull() || !UQMUISettings::Get().bEnabled ? nullptr : Sound.LoadSynchronous();
	if (Loaded && Player)
	{
		UGameplayStatics::PlaySound2D(Player, Loaded);
	}
}

// ------------------------------------------------------------------------------------------------------------------ Screen

void UQMUISubsystem::OpenInventory()
{
	if (!Screen)
	{
		OpenSubject(nullptr);
	}
}

void UQMUISubsystem::ToggleInventory()
{
	if (Screen)
	{
		CloseInventory();
	}
	else
	{
		OpenInventory();
	}
}

void UQMUISubsystem::OpenSubject(UObject* Subject)
{
	APlayerController* Player = FindPlayer();
	if (!Player || !Inventory.IsValid() || !FSlateApplication::IsInitialized())
	{
		return;
	}
	Subject = Subject == Inventory.Get() || !IsValid(Subject) ? nullptr : Subject;
	if (AQMTradeSession* Trade = Cast<AQMTradeSession>(Subject))
	{
		BindTrade(Trade);
	}
	if (Subject && Subject == Invitation.Get())
	{
		SetInvitation(nullptr);
	}
	if (Screen)
	{
		UObject* Previous = Screen->GetOpenedSubject();
		if (Previous != Subject)
		{
			Screen->SetSubject(Subject);
			StopUsing(Previous);
			OnScreenOpened.Broadcast(Subject);
		}
		return;
	}

	const UQMUISettings& Settings = UQMUISettings::Get();
	UClass* ScreenClass = Settings.ScreenClass.LoadSynchronous();
	Screen = CreateWidget<UQMScreen>(Player, ScreenClass ? ScreenClass : UQMScreen::StaticClass());
	if (!Screen)
	{
		return;
	}
	Screen->SetSubject(Subject);
	Screen->AddToPlayerScreen(Settings.ZOrder);
	Screen->HandleInputDeviceChanged(bGamepad);
	if (Interactor.IsValid())
	{
		Interactor->SetPaused(true);
	}
	if (Hud)
	{
		Hud->SetScreenOpen(true);
		if (Hud->GetNotifications() && Screen->GetNotifications())
		{
			Screen->GetNotifications()->TakeMessages(*Hud->GetNotifications());
		}
	}
	CaptureInput();
	if (Settings.bPauseGame && Player->GetNetMode() == NM_Standalone && !UGameplayStatics::IsGamePaused(Player))
	{
		bPausedGame = UGameplayStatics::SetGamePaused(Player, true);
	}
	PlaySound(GetTheme()->OpenSound);
	OnScreenOpened.Broadcast(Subject);
}

void UQMUISubsystem::RemoveScreen()
{
	UQMScreen* Closed = Screen;
	while (Closed->CancelCurrentAction())
	{
	}
	Closed->RemoveFromParent();
	Screen = nullptr;
	RestoreInput();
	if (Interactor.IsValid())
	{
		Interactor->SetPaused(false);
	}
	if (Hud)
	{
		Hud->SetScreenOpen(false);
		if (Hud->GetNotifications() && Closed->GetNotifications())
		{
			Hud->GetNotifications()->TakeMessages(*Closed->GetNotifications());
		}
	}
	if (bPausedGame)
	{
		bPausedGame = false;
		if (const APlayerController* Player = FindPlayer())
		{
			UGameplayStatics::SetGamePaused(Player, false);
		}
	}
}

void UQMUISubsystem::CloseInventory()
{
	if (!Screen)
	{
		return;
	}
	UObject* Subject = Screen->GetOpenedSubject();
	RemoveScreen();
	PlaySound(GetTheme()->CloseSound);
	OnScreenClosed.Broadcast();

	// The answer to this must not find an open screen, or it would be closed twice.
	StopUsing(Subject);
}

void UQMUISubsystem::StopUsing(UObject* Subject) const
{
	UQMInventoryComponent* Player = Inventory.Get();
	if (!Player || !IsValid(Subject))
	{
		return;
	}
	if (AQMTradeSession* Trade = Cast<AQMTradeSession>(Subject))
	{
		if (IsRunning(*Trade))
		{
			Player->RequestCancelTrade(Trade);
		}
		return;
	}
	UQMInventoryComponent* Opened = Cast<UQMInventoryComponent>(Subject);
	if (const UQMVendorComponent* Vendor = Cast<UQMVendorComponent>(Subject))
	{
		Opened = Vendor->GetStock();
	}
	else if (const UQMCraftingComponent* Crafting = Cast<UQMCraftingComponent>(Subject))
	{
		Opened = UQMInventoryComponent::FindOn(Crafting->GetOwner());
	}
	if (Opened && Opened != Player && Opened->IsUsedBy(Player))
	{
		Player->RequestClose(Opened);
	}
}

void UQMUISubsystem::HandleInventoryKey(UQMInteractorComponent* Source)
{
	if (!UQMUISettings::Get().bEnabled)
	{
		return;
	}
	if (Invitation.IsValid() && !Screen)
	{
		OpenSubject(Invitation.Get());
	}
	else
	{
		ToggleInventory();
	}
}

void UQMUISubsystem::HandleScreenRequested(UQMInventoryComponent* Player, UObject* Subject)
{
	if (!UQMUISettings::Get().bEnabled)
	{
		return;
	}
	AQMTradeSession* Trade = Cast<AQMTradeSession>(Subject);
	if (Trade && Trade->IsWaitingFor(Player))
	{
		// Another player must not be able to interrupt this one. The invitation waits until it is answered.
		BindTrade(Trade);
		SetInvitation(Trade);
		PlaySound(GetTheme()->OpenSound);
		return;
	}
	OpenSubject(Subject);
}

void UQMUISubsystem::HandleScreenClosed(UQMInventoryComponent* Player, UObject* Subject)
{
	if (Subject && Subject == Invitation.Get())
	{
		SetInvitation(nullptr);
	}
	if (Screen && Screen->GetOpenedSubject() == Subject)
	{
		CloseInventory();
	}
}

// ------------------------------------------------------------------------------------------------------------------ Trades

void UQMUISubsystem::SetInvitation(AQMTradeSession* Trade)
{
	Invitation = Trade;
	const UQMInventoryComponent* Other = Trade ? ToRawPtr(Trade->GetOtherSide(Inventory.Get()).Inventory) : nullptr;
	const FText Text = Trade ? FText::Format(LOCTEXT("TradeInvitation", "{0} wants to trade with you"), Other ? Other->GetInventoryName() : LOCTEXT("UnknownPlayer", "Another player")) : FText::GetEmpty();
	if (Hud)
	{
		Hud->SetInvitation(Text);
	}
	if (Trade && Screen)
	{
		ShowNotification(Text, EQMUIIcon::Handshake, GetTheme()->Accent, 8.f);
	}
}

void UQMUISubsystem::BindTrade(AQMTradeSession* NewTrade)
{
	if (ObservedTrade.Get() == NewTrade)
	{
		return;
	}
	if (AQMTradeSession* Previous = ObservedTrade.Get())
	{
		Previous->OnTradeChanged.RemoveAll(this);
	}
	ObservedTrade = NewTrade;
	if (NewTrade)
	{
		NewTrade->OnTradeChanged.AddDynamic(this, &UQMUISubsystem::HandleTradeChanged);
	}
}

void UQMUISubsystem::HandleTradeChanged(AQMTradeSession* Trade)
{
	if (!Trade)
	{
		return;
	}
	if (IsRunning(*Trade))
	{
		// The project may answer invitations in its own way instead of on the screen.
		if (Trade == Invitation.Get() && !Trade->IsWaitingFor(Inventory.Get()))
		{
			OpenSubject(Trade);
		}
		return;
	}
	const bool bCompleted = Trade->GetState() == EQMTradeState::Completed;
	ShowNotification(bCompleted ? LOCTEXT("TradeCompleted", "The trade is complete") : LOCTEXT("TradeCancelled", "The trade was called off"), EQMUIIcon::Handshake, bCompleted ? GetTheme()->Positive : GetTheme()->Warning);
	if (bCompleted)
	{
		PlaySound(GetTheme()->MoneySound);
	}
	BindTrade(nullptr);
}

// ---------------------------------------------------------------------------------------------------------------- Messages

void UQMUISubsystem::HandleRequestCompleted(int32 RequestId, const FQMOperationResult& Result)
{
	switch (Result.Code)
	{
	case EQMResult::Success:
	case EQMResult::Pending:
	case EQMResult::NothingToDo:
	case EQMResult::Cancelled:
		return;
	default:
		ShowNotification(Result.Detail.IsEmpty() ? QMText::GetResultText(Result.Code) : Result.Detail, EQMUIIcon::Warning, GetTheme()->Warning);
		if (Result.Code != EQMResult::Partial)
		{
			PlaySound(GetTheme()->ErrorSound);
		}
	}
}

void UQMUISubsystem::HandleItemReceived(UQMItemDefinition* Item, int32 Quantity, EQMAcquireReason Reason)
{
	// While the screen is open, the player can see it anyway.
	if (Hud && Hud->GetNotifications() && !Screen)
	{
		Hud->GetNotifications()->ShowItem(Item, Quantity);
	}
}

void UQMUISubsystem::HandleItemBroken(UQMInventoryComponent* ChangedInventory, const FQMItemInstance& Item, int32 Quantity)
{
	ShowNotification(FText::Format(LOCTEXT("ItemBroken", "{0} broke"), Item.GetDisplayName()), EQMUIIcon::Broken, GetTheme()->Negative);
	PlaySound(GetTheme()->ErrorSound);
}

void UQMUISubsystem::HandleItemSpoiled(UQMInventoryComponent* ChangedInventory, const FQMItemInstance& Item, int32 Quantity)
{
	const FText Name = Quantity > 1 ? FText::Format(LOCTEXT("SeveralItems", "{0} \u00d7{1}"), Item.GetDisplayName(), Quantity) : Item.GetDisplayName();
	ShowNotification(FText::Format(LOCTEXT("ItemSpoiled", "{0} spoiled"), Name), EQMUIIcon::Clock, GetTheme()->Warning);
}

void UQMUISubsystem::HandleItemEquipped(UQMInventoryComponent* ChangedInventory, const FQMItemInstance& Item, FGameplayTag SlotTag)
{
	const UQMFragment_Equippable* Equippable = Item.Definition ? Item.Definition->FindFragment<UQMFragment_Equippable>() : nullptr;
	const AActor* Owner = ChangedInventory ? ChangedInventory->GetOwner() : nullptr;

	// Not for what the character already wears when the game starts, and only once if several things change together.
	if (Equippable && Equippable->EquipSound.IsNull() && Owner && Owner->GetGameTimeSinceCreation() > 0.5f && LastEquipFrame != GFrameCounter)
	{
		LastEquipFrame = GFrameCounter;
		PlaySound(GetTheme()->EquipSound);
	}
}

void UQMUISubsystem::HandleInventoryChanged(UQMInventoryComponent* ChangedInventory)
{
	const UQMVendorComponent* Vendor = Screen ? Cast<UQMVendorComponent>(Screen->GetOpenedSubject()) : nullptr;
	const int64 Money = ChangedInventory ? QMCurrency::Count(*ChangedInventory, Vendor ? Vendor->Currency : UQMSettings::Get().DefaultCurrency) : 0;
	if (Vendor && Money != KnownMoney)
	{
		PlaySound(GetTheme()->MoneySound);
	}
	KnownMoney = Money;
}

void UQMUISubsystem::HandleRecipeLearned(UQMInventoryComponent* ChangedInventory, UQMRecipe* Recipe)
{
	if (Recipe)
	{
		ShowNotification(FText::Format(LOCTEXT("RecipeLearned", "New recipe: {0}"), Recipe->GetRecipeName()), EQMUIIcon::Book, GetTheme()->Positive);
	}
}

// ------------------------------------------------------------------------------------------------------------------- Input

FKey UQMUISubsystem::GetShownKey(const FQMKeyBinding& Binding) const
{
	const TArray<FKey> Keys = UQMInteractorComponent::GetKeys(Binding, FindPlayer());
	const FKey* Fitting = Keys.FindByPredicate([this](const FKey& Key) { return Key.IsGamepadKey() == bGamepad; });
	return Fitting ? *Fitting : Keys.Num() > 0 ? Keys[0] : FKey();
}

bool UQMUISubsystem::IsKeyOf(const FQMKeyBinding& Binding, const FKey& Key) const
{
	return UQMInteractorComponent::GetKeys(Binding, FindPlayer()).Contains(Key);
}

bool UQMUISubsystem::OwnsMouse() const
{
	// There is only one mouse. With a split screen, it belongs to the first player.
	const ULocalPlayer* Player = GetLocalPlayer();
	return Player && Player->GetIndexInGameInstance() == 0;
}

void UQMUISubsystem::HandleInputDevice(bool bNewGamepad)
{
	if (bGamepad == bNewGamepad)
	{
		return;
	}
	bGamepad = bNewGamepad;
	if (Screen)
	{
		Screen->HandleInputDeviceChanged(bGamepad);
		APlayerController* Player = FindPlayer();
		if (Player && OwnsMouse())
		{
			Player->SetShowMouseCursor(!bGamepad);
		}
	}
}

void UQMUISubsystem::CaptureInput()
{
	APlayerController* Player = FindPlayer();
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UGameViewportClient* Viewport = LocalPlayer ? LocalPlayer->ViewportClient : nullptr;
	if (!Player || !Viewport || !Screen)
	{
		return;
	}
	if (OwnsMouse())
	{
		SavedInput.bValid = true;
		SavedInput.bCursorShown = Player->ShouldShowMouseCursor();
		SavedInput.bInputIgnored = Viewport->IgnoreInput();
		SavedInput.bCursorHiddenDuringCapture = Viewport->HideCursorDuringCapture();
		SavedInput.CaptureMode = Viewport->GetMouseCaptureMode();
		SavedInput.LockMode = Viewport->GetMouseLockMode();

		FInputModeGameAndUI InputMode;
		InputMode.SetWidgetToFocus(Screen->TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		Player->SetInputMode(InputMode);
		Player->SetShowMouseCursor(!bGamepad);
	}
	Screen->TakeFocus();

	// The keys that are held right now will be released while the game is not listening.
	Player->FlushPressedKeys();
}

void UQMUISubsystem::RestoreInput()
{
	APlayerController* Player = FindPlayer();
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UGameViewportClient* Viewport = LocalPlayer ? LocalPlayer->ViewportClient : nullptr;
	const FSavedInput Saved = SavedInput;
	SavedInput = FSavedInput();
	if (!Player || !Viewport || !FSlateApplication::IsInitialized())
	{
		return;
	}
	if (Saved.bValid)
	{
		if (Saved.bCursorShown)
		{
			Player->SetInputMode(FInputModeGameAndUI());
		}
		else
		{
			Player->SetInputMode(FInputModeGameOnly());
		}
		Viewport->SetIgnoreInput(Saved.bInputIgnored);
		Viewport->SetHideCursorDuringCapture(Saved.bCursorHiddenDuringCapture);
		Viewport->SetMouseCaptureMode(Saved.CaptureMode);
		Viewport->SetMouseLockMode(Saved.LockMode);
		Player->SetShowMouseCursor(Saved.bCursorShown);
	}
	if (const TSharedPtr<const FSlateUser> User = LocalPlayer->GetSlateUser())
	{
		FSlateApplication::Get().SetUserFocusToGameViewport(User->GetUserIndex());
	}
}

#undef LOCTEXT_NAMESPACE
