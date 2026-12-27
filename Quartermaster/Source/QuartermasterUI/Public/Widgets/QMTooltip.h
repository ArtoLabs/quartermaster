// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMWidget.h"
#include "QMTooltip.generated.h"

class UTextBlock;
class UVerticalBox;

/** Describes an item: stats, effects, sockets, set bonuses, value and so on. */
UCLASS(meta = (DisplayName = "Quartermaster Tooltip"))
class QUARTERMASTERUI_API UQMTooltip : public UQMWidget
{
	GENERATED_BODY()

public:
	/**
	 * Shows an item.
	 *
	 * @param Caption      Line above the name, for example "Equipped".
	 * @param CompareWith  Shows what changes if the item replaces this one.
	 */
	void ShowItem(const FQMItemContext& Item, const FText& Caption, const FQMItemInstance* CompareWith);

	/** Shows a short text instead of an item. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void ShowText(const FText& Text);

	/** Adds a line. Call this in On Item Shown to describe features of your own. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void AddLine(const FText& Label, const FText& Value, FLinearColor Color);

	/** Called after the content for an item has been created. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Quartermaster|UI")
	void OnItemShown(const FQMItemContext& Item);

protected:
	virtual void BuildTree() override;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> ContentBox;

private:
	UTextBlock* AddText(const FText& Text, EQMTextStyle Style, const FLinearColor& Color, float SpaceAbove = 0.f);
	void AddSeparator();
	void AddStats(const FQMItemInstance& Item, const FQMItemInstance* CompareWith);
	void AddSockets(const FQMItemContext& Context);
	void AddSetBonuses(const FQMItemContext& Context);
	void AddFooter(const FQMItemContext& Context);
	void AddNotes(const FQMItemContext& Context);
};
