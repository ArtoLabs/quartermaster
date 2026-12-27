// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMWidget.h"
#include "QMButton.generated.h"

class UBorder;
class UImage;
class UQMButton;
class UTextBlock;
class UTexture2D;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQMButtonEvent, UQMButton*, Button);

/** A button with an icon and a label that works with mouse, keyboard and gamepad. */
UCLASS(meta = (DisplayName = "Quartermaster Button"))
class QUARTERMASTERUI_API UQMButton : public UQMWidget
{
	GENERATED_BODY()

public:
	/** Text on the button. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster")
	FText Label;

	/** Symbol in front of the text. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster")
	EQMUIIcon Icon = EQMUIIcon::None;

	/** How much the button stands out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster")
	EQMButtonStyle Style = EQMButtonStyle::Normal;

	/** The button was pressed. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMButtonEvent OnClicked;

	/** Same as On Clicked, for C++. */
	FSimpleMulticastDelegate OnPressed;

	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void Setup(const FText& NewLabel, EQMUIIcon NewIcon = EQMUIIcon::None, EQMButtonStyle NewStyle = EQMButtonStyle::Normal);

	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetLabel(const FText& NewLabel);

	/** Explains the button while the cursor is over it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	FText HelpText;

	/** Text at the right end, such as a key or a price. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetHint(const FText& NewHint);

	/** Highlights the button permanently, for example the current tab. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetSelected(bool bNewSelected);

	/** Shows any symbol instead of one of the theme. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetIconTexture(const TSoftObjectPtr<UTexture2D>& Texture);

	/** Space between the border and the content. */
	void SetContentPadding(const FMargin& NewPadding);

	virtual bool CanBeActive() const override { return GetIsEnabled(); }
	virtual void SetActive(bool bNewActive) override;
	virtual void Accept() override;
	virtual FText GetHelpText() const override { return HelpText; }

protected:
	virtual void BuildTree() override;
	virtual void HandleTreeReady() override { UpdateContent(); }
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override { return NativeOnMouseButtonDown(InGeometry, InMouseEvent); }
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UBorder> Background;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UImage> IconImage;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LabelText;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> HintText;

private:
	void UpdateContent();
	void UpdateColors();

	const FSlateBrush* FindIconBrush() const;

	FText Hint;
	TSoftObjectPtr<UTexture2D> IconTexture;
	/** The icon was still being loaded when the button was created. */
	bool bIconMissing = false;
	bool bSelected = false;
	bool bActive = false;
	bool bHeld = false;
	bool bShownEnabled = true;
};
