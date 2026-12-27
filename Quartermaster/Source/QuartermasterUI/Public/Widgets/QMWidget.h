// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "QMUITypes.h"
#include "QMWidget.generated.h"

class UBorder;
class UHorizontalBox;
class UImage;
class UQMButton;
class UQMInventoryComponent;
class UQMScreen;
class UQMUISubsystem;
class UQMUITheme;
class UScrollBox;
class USizeBox;
class USoundBase;
class UTextBlock;
class UVerticalBox;

/**
 * Base class of all built-in widgets. Every one of them creates its own content. To change the arrangement, derive a
 * Widget Blueprint from the class and design it: widgets with the names listed under "Bind Widget" are then filled by the
 * code, all of them are optional.
 */
UCLASS(Abstract)
class QUARTERMASTERUI_API UQMWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Colors, fonts, icons and sounds. Never null. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	const UQMUITheme* GetTheme() const;

	/** The user interface this widget belongs to. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMUISubsystem* GetUI() const;

	/** The open inventory screen, if there is one. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMScreen* GetScreen() const;

	/** The inventory of the player who sees this widget. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMInventoryComponent* GetPlayerInventory() const;

	// ------------------------------------------------------------------------------------- Keyboard and gamepad navigation

	/** Whether the widget can be reached with the arrow keys or a gamepad right now. */
	virtual bool CanBeActive() const { return false; }

	/** Called when the cursor arrives or leaves. */
	virtual void SetActive(bool bNewActive) {}

	/** The highlighted part of the widget on the screen. */
	virtual FSlateRect GetActiveArea() const;

	/** Moves within the widget. Returns false at its border, so that the screen looks for the next widget. */
	virtual bool MoveActive(EUINavigation Direction) { return false; }

	/** Chooses the part of the widget that is closest to where the cursor comes from. */
	virtual void EnterFrom(const FSlateRect& From, EUINavigation Direction) {}

	/** The primary key was pressed. */
	virtual void Accept() {}

	/** Where the cursor starts when the player gets here with the keyboard or a gamepad. Panels return one of their children. */
	virtual UQMWidget* GetFirstView() const { return CanBeActive() ? const_cast<UQMWidget*>(this) : nullptr; }

	/** Shown next to the cursor while the widget is highlighted, for example what a button without a label does. */
	virtual FText GetHelpText() const { return FText::GetEmpty(); }

	/** Where the cursor goes from here if that cannot be told from the positions on the screen, for example because it is scrolled out of view. */
	TWeakObjectPtr<UQMWidget> NeighborAbove;
	TWeakObjectPtr<UQMWidget> NeighborBelow;

protected:
	/** Creates the default content. Not called if a Blueprint has brought its own. */
	virtual void BuildTree() {}

	/** Called once the widgets exist, no matter who created them. */
	virtual void HandleTreeReady() {}

	virtual void NativeOnInitialized() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	/** Creates the content if that has not happened yet. */
	void EnsureTree();

	void PlayThemeSound(const TSoftObjectPtr<USoundBase>& Sound) const;

	// Helpers for building content in code
	template <typename WidgetType>
	WidgetType* Make(TSubclassOf<WidgetType> WidgetClass = WidgetType::StaticClass())
	{
		return WidgetTree->ConstructWidget<WidgetType>(WidgetClass);
	}
	UTextBlock* MakeText(const FText& Text, EQMTextStyle Style = EQMTextStyle::Body, bool bMuted = false);
	UTextBlock* MakeText(const FText& Text, EQMTextStyle Style, const FLinearColor& Color);
	UImage* MakeIcon(EQMUIIcon Icon, float Size, const FLinearColor& Color);
	UQMButton* MakeButton(const FText& Label, EQMUIIcon Icon, const FSimpleDelegate& OnPressed, EQMButtonStyle Style = EQMButtonStyle::Normal);
	UBorder* MakePanel(UWidget* Content);
	UBorder* MakeLine();
	USizeBox* MakeSized(UWidget* Content, float Width, float Height);
	UScrollBox* MakeScrollBox();
	UWidget* MakeGap(float Width, float Height);

	/** Adds a widget to a box. With a fill of 0 it gets the size it needs, otherwise a share of the remaining space. */
	static void Add(UHorizontalBox* Box, UWidget* Widget, float Fill = 0.f, const FMargin& Padding = FMargin(0.f), EVerticalAlignment Alignment = VAlign_Center, EHorizontalAlignment Horizontal = HAlign_Fill);
	static void Add(UVerticalBox* Box, UWidget* Widget, float Fill = 0.f, const FMargin& Padding = FMargin(0.f), EHorizontalAlignment Alignment = HAlign_Fill, EVerticalAlignment Vertical = VAlign_Fill);

	static void SetText(UTextBlock* Block, const FText& Text);

	/** Starts a new line wherever a text would get wider than this. Has to be called before the text is shown. */
	static void SetWrapWidth(UTextBlock* Block, float Width);
	static void SetShown(UWidget* Widget, bool bShown, ESlateVisibility ShownVisibility = ESlateVisibility::SelfHitTestInvisible);

private:
	void HandlePointer(bool bInside);
};
