// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMWidget.h"
#include "QMTextField.generated.h"

class UBorder;
class UEditableTextBox;

DECLARE_DELEGATE_OneParam(FQMTextDelegate, const FString& /*Text*/);

/** A line of text the player can type, for example a search. */
UCLASS(meta = (DisplayName = "Quartermaster Text Field"))
class QUARTERMASTERUI_API UQMTextField : public UQMWidget
{
	GENERATED_BODY()

public:
	/** The text has changed. */
	FQMTextDelegate OnEdited;

	/** Enter was pressed. */
	FQMTextDelegate OnEntered;

	void Setup(const FText& Hint, EQMUIIcon Icon, int32 NewMaxLength);

	FString GetValue() const;
	void SetValue(const FString& Value);

	virtual bool CanBeActive() const override { return GetIsEnabled(); }
	virtual void SetActive(bool bNewActive) override;
	/** Starts typing. */
	virtual void Accept() override;

protected:
	virtual void BuildTree() override;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UBorder> Background;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UEditableTextBox> TextBox;

private:
	UFUNCTION()
	void HandleTextChanged(const FText& Text);

	UFUNCTION()
	void HandleTextCommitted(const FText& Text, ETextCommit::Type Method);

	virtual void HandleTreeReady() override;
	void UpdateColors(bool bHighlighted);

	EQMUIIcon Symbol = EQMUIIcon::None;
	int32 MaxLength = 0;
};
