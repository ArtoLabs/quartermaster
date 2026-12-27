// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMWidget.h"
#include "QMTradePanel.generated.h"

class AQMTradeSession;
class UQMButton;
class UQMItemList;
class UTextBlock;
struct FQMTradeSide;

/** A trade between two players: what each of them offers, and whether they agree. */
UCLASS(meta = (DisplayName = "Quartermaster Trade Panel"))
class QUARTERMASTERUI_API UQMTradePanel : public UQMWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetTrade(AQMTradeSession* NewTrade);

	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	AQMTradeSession* GetTrade() const { return Trade; }

	virtual UQMWidget* GetFirstView() const override;

protected:
	virtual void BuildTree() override;
	virtual void HandleTreeReady() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TheirStatusText;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMItemList> TheirOffer;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> OwnStatusText;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMItemList> OwnOffer;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> HintText;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMButton> AcceptButton;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMButton> CancelButton;

private:
	UFUNCTION()
	void HandleTradeChanged(AQMTradeSession* ChangedTrade);

	void Refresh();
	void ShowOffer(UQMItemList* List, const FQMTradeSide& Side, bool bOwn);

	UPROPERTY(Transient)
	TObjectPtr<AQMTradeSession> Trade;

	bool bDirty = true;
	int32 ShownRevision = INDEX_NONE;
	/** After an offer has changed, the button waits a moment. Otherwise a last-second swap could trick the player. */
	float AcceptDelay = 0.f;
};
