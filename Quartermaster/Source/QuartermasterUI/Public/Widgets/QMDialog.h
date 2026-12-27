// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMWidget.h"
#include "QMDialog.generated.h"

class UBorder;
class UHorizontalBox;
class UQMButton;
class UQMSlider;
class UQMTextField;
class UTextBlock;
class UVerticalBox;

/** A small window in front of the inventory screen: a menu, a question or a message. Its content is put together by the code that opens it. */
UCLASS(meta = (DisplayName = "Quartermaster Dialog"))
class QUARTERMASTERUI_API UQMDialog : public UQMWidget
{
	GENERATED_BODY()

public:
	void SetTitle(const FText& Title, const FLinearColor& Color);
	UTextBlock* AddText(const FText& Text, EQMTextStyle Style, bool bMuted);
	void AddContent(UWidget* Content, const FMargin& Padding);

	/** A slider for a quantity. The text below it is updated with the value. */
	UQMSlider* AddAmount(int32 Maximum, int32 Initial, TFunction<FText(int32)> Describe);

	UQMTextField* AddTextField(const FString& Text, int32 MaxLength);

	/** A button at the bottom. The dialog closes before the action runs, so that it can open another one. */
	UQMButton* AddButton(const FText& Label, EQMUIIcon Icon, EQMButtonStyle Style, TFunction<void()> Action);

	/** A line of a menu. */
	UQMButton* AddEntry(const FText& Label, EQMUIIcon Icon, const FText& Hint, bool bEnabled, TFunction<void()> Action);
	void AddSeparator();

	/** Runs the action of the most important button. */
	void AcceptDefault();

	/** What is selected when the dialog opens. */
	UQMWidget* GetFirstChoice() const { return FirstChoice; }
	void SetFirstChoice(UQMWidget* Widget) { FirstChoice = Widget; }

	/** Menus open next to the item, everything else in the middle of the screen. */
	bool bIsMenu = false;

protected:
	virtual void BuildTree() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override { return FReply::Handled(); }

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> ContentBox;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> ButtonBox;

private:
	void AddAction(UQMButton* Button, TFunction<void()>&& Action);

	UPROPERTY(Transient)
	TObjectPtr<UQMWidget> FirstChoice;

	UPROPERTY(Transient)
	TObjectPtr<UQMButton> DefaultButton;
};
