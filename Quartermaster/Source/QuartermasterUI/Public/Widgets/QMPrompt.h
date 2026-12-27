// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMWidget.h"
#include "QMPrompt.generated.h"

class UHorizontalBox;
class UQMKeyCap;
class UTextBlock;
class UVerticalBox;

/** Tells the player what the interact key does with the thing in front of the character. */
UCLASS(meta = (DisplayName = "Quartermaster Prompt"))
class QUARTERMASTERUI_API UQMPrompt : public UQMWidget
{
	GENERATED_BODY()

protected:
	virtual void BuildTree() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Hidden while there is nothing to interact with. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> ContentBox;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMKeyCap> ActionKey;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ActionText;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> AlternateBox;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMKeyCap> AlternateKey;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> AlternateText;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DetailText;
};
