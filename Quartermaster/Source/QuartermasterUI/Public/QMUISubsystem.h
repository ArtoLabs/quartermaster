// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Containers/Ticker.h"
#include "Engine/EngineBaseTypes.h"
#include "Inventory/QMInventoryList.h"
#include "Items/QMItemInstance.h"
#include "QMTypes.h"
#include "QMUITypes.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "QMUISubsystem.generated.h"

class APlayerController;
class AQMTradeSession;
class FQMInputDeviceWatcher;
class UQMHud;
class UQMInteractorComponent;
class UQMInventoryComponent;
class UQMItemDefinition;
class UQMRecipe;
class UQMScreen;
class UQMUITheme;
class USoundBase;
struct FStreamableHandle;
struct FQMKeyBinding;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQMScreenOpenedEvent, UObject*, Subject);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FQMScreenClosedEvent);

/**
 * The built-in user interface of one player. Creates the HUD, opens the inventory screen when the player presses the
 * inventory key or opens something, and reports what the player has received and why something was not possible.
 */
UCLASS(meta = (DisplayName = "Quartermaster UI"))
class QUARTERMASTERUI_API UQMUISubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	/** The interface of a local player. Null for players on other machines. */
	static UQMUISubsystem* Get(const APlayerController* Player);

	/** The screen was opened, or shows something else. The subject is what the player has opened, or null for the inventory alone. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|UI")
	FQMScreenOpenedEvent OnScreenOpened;

	/** The screen was closed. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|UI")
	FQMScreenClosedEvent OnScreenClosed;

	// -------------------------------------------------------------------------------------------------------- Screen

	/** Shows the inventory of the player. Same as pressing the inventory key. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void OpenInventory();

	/**
	 * Shows an inventory, a vendor, a crafting component or a trade next to the inventory of the player. This only opens the
	 * window. Whether the player may use it is decided by the server, so call Request Open to open a container.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void OpenSubject(UObject* Subject);

	/** Closes the window. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void CloseInventory();

	/** Opens the window, or closes it if it is open. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void ToggleInventory();

	/** Whether the window is open. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	bool IsInventoryOpen() const { return Screen != nullptr; }

	/** Null while the screen is closed. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMScreen* GetScreen() const { return Screen; }

	// ----------------------------------------------------------------------------------------------------------- HUD

	/** Null if the built-in UI is switched off. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMHud* GetHud() const { return Hud; }

	/** Hides quick slots, prompts and messages, for example during a cutscene. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetHudVisible(bool bVisible);

	/** Shows a message at the edge of the screen. Duration 0 uses the project setting. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI", meta = (AdvancedDisplay = "Duration"))
	void ShowNotification(const FText& Message, EQMUIIcon Icon = EQMUIIcon::Info, FLinearColor Color = FLinearColor::White, float Duration = 0.f);

	// ------------------------------------------------------------------------------------------------------ Appearance

	/** Changes colors, fonts, icons and sounds while the game is running. Null returns to the project setting. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetTheme(UQMUITheme* NewTheme);

	/** The theme that is used at the moment. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	const UQMUITheme* GetTheme() const;

	// ------------------------------------------------------------------------------------------------------ The player

	/** The inventory of the player. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMInventoryComponent* GetInventory() const { return Inventory.Get(); }

	/** The component that looks for targets. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMInteractorComponent* GetInteractor() const { return Interactor.Get(); }

	/** Whether the player has used a gamepad most recently. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	bool IsUsingGamepad() const { return bGamepad; }

	/** The key to show for a binding, depending on whether the player uses a gamepad. */
	FKey GetShownKey(const FQMKeyBinding& Binding) const;
	bool IsKeyOf(const FQMKeyBinding& Binding, const FKey& Key) const;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

private:
	friend FQMInputDeviceWatcher;

	/** How the game handled the mouse before the screen was opened. */
	struct FSavedInput
	{
		bool bValid = false;
		bool bCursorShown = false;
		bool bInputIgnored = false;
		bool bCursorHiddenDuringCapture = false;
		EMouseCaptureMode CaptureMode = EMouseCaptureMode::NoCapture;
		EMouseLockMode LockMode = EMouseLockMode::DoNotLock;
	};

	bool Tick(float DeltaTime);
	APlayerController* FindPlayer() const;
	void BindInventory(UQMInventoryComponent* NewInventory);
	void BindInteractor(UQMInteractorComponent* NewInteractor);
	void BindTrade(AQMTradeSession* NewTrade);
	void UpdateHud();
	void ReleaseAll();
	void HandleWorldGone(UWorld* World);
	void HandleInputDevice(bool bNewGamepad);

	/** Tells the server that the player is done with something. */
	void StopUsing(UObject* Subject) const;
	void RemoveScreen();
	void CaptureInput();
	void RestoreInput();
	bool OwnsMouse() const;
	void PlaySound(const TSoftObjectPtr<USoundBase>& Sound) const;
	void PreloadTheme();
	void SetInvitation(AQMTradeSession* Trade);

	void HandleScreenRequested(UQMInventoryComponent* Player, UObject* Subject);
	void HandleScreenClosed(UQMInventoryComponent* Player, UObject* Subject);

	UFUNCTION()
	void HandleInventoryKey(UQMInteractorComponent* Source);

	UFUNCTION()
	void HandleRequestCompleted(int32 RequestId, const FQMOperationResult& Result);

	UFUNCTION()
	void HandleItemReceived(UQMItemDefinition* Item, int32 Quantity, EQMAcquireReason Reason);

	UFUNCTION()
	void HandleItemBroken(UQMInventoryComponent* ChangedInventory, const FQMItemInstance& Item, int32 Quantity);

	UFUNCTION()
	void HandleItemSpoiled(UQMInventoryComponent* ChangedInventory, const FQMItemInstance& Item, int32 Quantity);

	UFUNCTION()
	void HandleItemEquipped(UQMInventoryComponent* ChangedInventory, const FQMItemInstance& Item, FGameplayTag SlotTag);

	UFUNCTION()
	void HandleInventoryChanged(UQMInventoryComponent* ChangedInventory);

	UFUNCTION()
	void HandleRecipeLearned(UQMInventoryComponent* ChangedInventory, UQMRecipe* Recipe);

	UFUNCTION()
	void HandleTradeChanged(AQMTradeSession* Trade);

	UPROPERTY(Transient)
	TObjectPtr<UQMScreen> Screen;

	UPROPERTY(Transient)
	TObjectPtr<UQMHud> Hud;

	UPROPERTY(Transient)
	TObjectPtr<UQMUITheme> Theme;

	// Only weak references, so that a level can be unloaded at any time.
	TWeakObjectPtr<UQMInventoryComponent> Inventory;
	TWeakObjectPtr<UQMInteractorComponent> Interactor;
	TWeakObjectPtr<AQMTradeSession> ObservedTrade;
	TWeakObjectPtr<AQMTradeSession> Invitation;

	TSharedPtr<FQMInputDeviceWatcher> DeviceWatcher;

	/** Keeps the sounds of the theme in memory. */
	TSharedPtr<FStreamableHandle> SoundHandle;

	FTSTicker::FDelegateHandle TickerHandle;
	FDelegateHandle TearDownHandle;
	FDelegateHandle CleanupHandle;

	FSavedInput SavedInput;
	int64 KnownMoney = 0;
	uint64 LastEquipFrame = 0;
	float TimeSinceSearch = 0.f;
	bool bHudVisible = true;
	bool bGamepad = false;
	bool bPausedGame = false;
};
