// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Layout/SlateRect.h"
#include "QMDragDropOperation.h"
#include "Widgets/QMWidget.h"
#include "QMScreen.generated.h"

class AQMTradeSession;
class UBorder;
class UCanvasPanel;
class UPanelWidget;
class UQMButton;
class UQMCharacterPanel;
class UQMCraftingComponent;
class UQMCraftingPanel;
class UQMDialog;
class UQMInventoryPanel;
class UQMKeyHints;
class UQMNotificationList;
class UQMQuickBar;
class UQMTooltip;
class UQMTradePanel;
class UQMVendorPanel;
struct FQMInventoryEntry;
struct FQMKeyBinding;

/** Something that can be done with an item, as an entry of its menu. */
USTRUCT(BlueprintType)
struct QUARTERMASTERUI_API FQMItemAction
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	EQMItemCommand Command = EQMItemCommand::Primary;

	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	FText Label;

	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	EQMUIIcon Icon = EQMUIIcon::None;

	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	bool bEnabled = true;

	/** Entries of the same group are listed together. */
	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	int32 Group = 0;

	/** Which entry of a Blueprint it is, if the command is Custom. */
	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	FName CustomName;
};

/**
 * The inventory screen. Shows the inventory of the player, and next to it whatever the player has opened: a container, a
 * vendor, a crafting station or a trade. It exists only while it is open.
 *
 * To change it, derive a Blueprint from this class and choose it in the project settings. It can use other classes for the
 * panels, add entries to the menu of the items, or arrange everything in a different way.
 */
UCLASS(meta = (DisplayName = "Quartermaster Screen"))
class QUARTERMASTERUI_API UQMScreen : public UQMWidget
{
	GENERATED_BODY()

public:
	UQMScreen();

	// --------------------------------------------------------------------------------------------------------- Setup

	/** Panels get wider if their content needs more space. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster", meta = (ClampMin = "200"))
	float PanelWidth = 480.f;

	/** Height of all panels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster", meta = (ClampMin = "200"))
	float PanelHeight = 760.f;

	/** The inventory of the player, and containers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster|Classes")
	TSubclassOf<UQMInventoryPanel> InventoryPanelClass;

	/** The character with its equipment. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster|Classes")
	TSubclassOf<UQMCharacterPanel> CharacterPanelClass;

	/** The goods of a vendor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster|Classes")
	TSubclassOf<UQMVendorPanel> VendorPanelClass;

	/** Recipes and orders. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster|Classes")
	TSubclassOf<UQMCraftingPanel> CraftingPanelClass;

	/** The offers of a trade between players. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster|Classes")
	TSubclassOf<UQMTradePanel> TradePanelClass;

	/** The quick slots. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster|Classes")
	TSubclassOf<UQMQuickBar> QuickBarClass;

	/** Questions, such as how much to drop. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster|Classes")
	TSubclassOf<UQMDialog> DialogClass;

	/** The description of an item. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster|Classes")
	TSubclassOf<UQMTooltip> TooltipClass;

	// -------------------------------------------------------------------------------------------------- What is shown

	/** Shows something next to the inventory. Null shows the inventory alone. */
	void SetSubject(UObject* NewSubject);

	/** What the current tab shows next to the inventory: an inventory, a vendor, a crafting component or a trade. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UObject* GetSubject() const { return ShownSubject; }

	/** What the player has opened. This is not the same as the subject if there are several tabs. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UObject* GetOpenedSubject() const { return OpenedSubject; }

	/** Messages that appear while the screen is open. Null if a Blueprint has left them out. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMNotificationList* GetNotifications() const { return Notifications; }

	/** Changes to another tab, counted from 0. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void ShowTab(int32 Index);

	/** The panel with the inventory of the player. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMInventoryPanel* GetInventoryPanel() const { return InventoryPanel; }

	/** The panel next to the inventory. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMWidget* GetSubjectPanel() const { return SubjectPanel; }

	/** Another tab was chosen, or something else was opened. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Quartermaster|UI")
	void OnSubjectShown(UObject* Subject);

	// -------------------------------------------------------------------------------------------------- Item commands

	/** Everything that can be done with an item here and now, in the order of the menu. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	TArray<FQMItemAction> GetCommands(const FQMItemContext& Item) const;

	/** What the primary key and a double click do with an item. Returns Primary if there is nothing useful to do. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	EQMItemCommand GetPrimaryCommand(const FQMItemContext& Item) const;

	/** Does something with an item. Asks for an amount or a confirmation first if the command needs it. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void ExecuteCommand(EQMItemCommand Command, const FQMItemContext& Item);

	/** Override this to add entries to the menu of an item. */
	UFUNCTION(BlueprintNativeEvent, Category = "Quartermaster|UI")
	void GetCustomCommands(const FQMItemContext& Item, TArray<FQMCustomCommand>& Commands) const;

	/** The player has chosen one of the custom entries. */
	UFUNCTION(BlueprintNativeEvent, Category = "Quartermaster|UI")
	void OnCustomCommand(FName Name, const FQMItemContext& Item);

	/** Lists everything that can be done with an item. */
	void OpenItemMenu(const FQMItemContext& Item, const FSlateRect& Anchor);

	// --------------------------------------------------------------------------------------------------- Moving items

	const FQMCarriedItem& GetCarried() const { return Carried; }

	/** Picks an item up. Quantity 0 takes the whole stack. */
	bool BeginCarry(const FQMItemContext& Item, int32 Quantity, bool bWithMouse);

	/** Stops moving. The item stays where it is unless it has been placed. */
	void EndCarry();

	/** True while an item is moved with the keyboard or a gamepad, so that it is shown at the cursor of the screen. */
	bool IsCarriedByCursor() const { return Carried.IsValid() && !bCarriedByMouse; }

	/** Quarter turns of the item that is being moved. */
	int32 GetCarriedTurns() const { return Carried.Rotation; }

	/** Size of the item that is being moved, in units of the viewport. */
	FVector2f GetCarriedSize() const;

	/** What would happen if the item was put down. */
	EQMResult PreviewPlacing(UQMInventoryComponent* Target, const FQMSlotRef& TargetSlot) const;

	/** Puts the item down in an inventory. */
	bool PlaceCarried(UQMInventoryComponent* Target, const FQMSlotRef& TargetSlot);

	/** Sells the item to the vendor or offers it in the trade. */
	bool PlaceCarriedOnSubject();

	/** The player has used an item on something else and is choosing the target. */
	bool IsChoosingTarget() const { return TargetingItem.IsValid(); }
	void ChooseTarget(const FQMItemContext& Target);

	// -------------------------------------------------------------------------------------------------------- Popups

	UQMDialog* CreateDialog();

	/** Shows a dialog. Menus appear next to the anchor, everything else in the middle. */
	void OpenPopup(UQMDialog* Dialog, const FSlateRect& Anchor);

	/** Closes the menu or the dialog that is open. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void ClosePopup();

	/** Closes the menu, puts the item back, or stops choosing a target. Returns false if there was nothing to cancel. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	bool CancelCurrentAction();

	// -------------------------------------------------------------------------------------------- Called by the widgets

	void RegisterWidget(UQMWidget* Widget);
	void UnregisterWidget(UQMWidget* Widget);

	/** The mouse has moved over a widget. Returns false if the widget must not react to it. */
	bool HandlePointerOver(UQMWidget* Widget);
	void HandlePointerLeft(UQMWidget* Widget);

	/** What a widget shows has changed. */
	void HandleContentChanged(UQMWidget* Widget);

	/** Receives the keyboard input again, for example after the player has typed something. */
	void TakeFocus();

	/** The player has switched between a gamepad and the mouse. */
	void HandleInputDeviceChanged(bool bGamepad);

	virtual UQMWidget* GetFirstView() const override;

protected:
	virtual void BuildTree() override;
	virtual void HandleTreeReady() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent) override;
	virtual FNavigationReply NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override { return FReply::Handled(); }
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override { return NativeOnMouseButtonDown(InGeometry, InMouseEvent); }
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override { return FReply::Handled(); }
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override { return FReply::Handled(); }
	virtual bool NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;

	/** Everything except menus and tooltips. Fades in when the screen opens. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Content;

	/** Filled with a button for every tab. Hidden if there is only one. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> TabBox;

	/** Receives the panel of what the player has opened. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> SubjectBox;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMCharacterPanel> CharacterPanel;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMInventoryPanel> InventoryPanel;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMQuickBar> QuickBar;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMKeyHints> KeyHints;

	/** Shows messages while the screen is open. Without it, they appear in the HUD as usual. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMNotificationList> Notifications;

	/** Darkens the screen behind a dialog. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UBorder> PopupBackground;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> PopupCanvas;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> TooltipCanvas;

private:
	struct FTab
	{
		FText Name;
		EQMUIIcon Icon = EQMUIIcon::None;
		TWeakObjectPtr<UObject> Subject;
	};

	/** How a command that needs an amount is presented. */
	struct FAmountQuestion
	{
		FText Title;
		FText Button;
		EQMUIIcon Icon = EQMUIIcon::None;
		EQMButtonStyle Style = EQMButtonStyle::Primary;
		int32 Maximum = 1;
		int32 Initial = 1;
		TFunction<FText(int32)> Describe;
		TFunction<void(int32)> Action;
	};

	// QMScreen.cpp
	void CreateTabs();
	void ShowNextTab();
	UQMWidget* CreateSubjectPanel(UObject* Subject);
	bool HasSpaceForCharacter() const;
	TArray<UQMWidget*> GetPanels() const;
	bool CheckSubject(float DeltaTime);

	bool IsReachable(const UQMWidget* Widget) const;
	void SetActiveWidget(UQMWidget* Widget);
	UQMWidget* FindNeighbor(const UQMWidget& From, EUINavigation Direction) const;
	UQMWidget* FindNearest(const FSlateRect& Area) const;
	void Navigate(EUINavigation Direction);
	void ShowNextPanel(bool bBackwards);
	bool GetActiveItem(FQMItemContext& Item) const;

	bool IsTyping() const;
	bool HandleKey(const FKeyEvent& Event);
	bool HandlePopupKey(const FKeyEvent& Event);
	bool HandleCarryKey(const FKeyEvent& Event);
	bool HandleItemKey(const FKeyEvent& Event);
	bool IsKey(const FQMKeyBinding& Binding, const FKeyEvent& Event) const;
	void UpdateFocus();
	void ApplyRightStick(float DeltaTime);

	FSlateRect GetCursorArea() const;
	bool IsOverPanel(const FVector2D& ScreenPosition) const;
	void PlacePopup();
	void UpdateTooltip(float DeltaTime);
	bool FillTooltip();
	void PlaceTooltips();
	FText GetCarryHint() const;
	const FQMInventoryEntry* FindComparison(const FQMItemContext& Item) const;
	void RefreshHints();

	// QMScreenCommands.cpp
	UQMInventoryComponent* GetOtherInventory() const;
	EQMItemCommand ResolveCommand(EQMItemCommand Command, const FQMItemContext& Item) const;
	/** Updates an item that was looked up earlier. Returns false if it is gone. */
	bool RefreshItem(FQMItemContext& Item) const;
	UQMInventoryPanel* FindPanelOf(const UQMInventoryComponent* Inventory) const;
	void AskForAmount(FAmountQuestion&& Question);
	void AskWhetherToDestroy(const FQMItemContext& Item);
	void AskWhetherToSalvage(const FQMItemContext& Item);
	void AskForName(const FQMItemContext& Item);
	void ShowPage(const FQMItemContext& Item, int32 Page);
	void Inspect(const FQMItemContext& Item);
	int32 GetMaxPurchase(const FQMItemContext& Item) const;
	void RotateCarried();
	void DropCarried();
	void CancelCarry();
	void AssignQuickSlot(int32 Index, const FQMItemContext& Item);

	UPROPERTY(Transient)
	TObjectPtr<UObject> OpenedSubject;

	UPROPERTY(Transient)
	TObjectPtr<UObject> ShownSubject;

	UPROPERTY(Transient)
	TObjectPtr<UQMWidget> SubjectPanel;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UQMButton>> TabButtons;

	UPROPERTY(Transient)
	TObjectPtr<UQMTooltip> Tooltip;

	/** Shows what the player wears instead of the item under the cursor. */
	UPROPERTY(Transient)
	TObjectPtr<UQMTooltip> ComparisonTooltip;

	UPROPERTY(Transient)
	TObjectPtr<UQMDialog> Popup;

	/** What the open menu or dialog is about. */
	UPROPERTY(Transient)
	FQMItemContext PopupItem;

	UPROPERTY(Transient)
	FQMCarriedItem Carried;

	/** The item that is about to be used on something else. */
	UPROPERTY(Transient)
	FQMItemContext TargetingItem;

	TArray<FTab> Tabs;
	int32 CurrentTab = 0;

	/** Everything that can be highlighted, as long as it exists. */
	TArray<TWeakObjectPtr<UQMWidget>> Widgets;
	TWeakObjectPtr<UQMWidget> ActiveWidget;
	TWeakObjectPtr<UQMWidget> ActiveBeforePopup;
	FSlateRect LastActiveArea;
	FSlateRect PopupAnchor;

	/** The highlight follows the mouse. Pressing a direction switches to the keyboard until the mouse moves again. */
	bool bPointerMode = true;
	FVector2D IgnoredCursorPosition = FVector2D::ZeroVector;

	bool bCarriedByMouse = false;
	bool bOverBackground = false;
	FVector2D RightStick = FVector2D::ZeroVector;

	bool bTooltipDirty = true;
	bool bTooltipWanted = false;
	float TooltipAge = 0.f;
	float TooltipRefreshAge = 0.f;
	bool bHintsDirty = true;
	float Age = 0.f;
	float SubjectCheckAge = 0.f;
};
