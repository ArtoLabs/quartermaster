// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMWidget.h"
#include "QMMoneyView.generated.h"

class USizeBox;

/** An amount of money, shown with the icons of the coins. */
UCLASS(meta = (DisplayName = "Quartermaster Money"))
class QUARTERMASTERUI_API UQMMoneyView : public UQMWidget
{
	GENERATED_BODY()

public:
	/** Counted in the smallest coin. An empty currency stands for the default currency of the project. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetMoney(int64 NewAmount, FName NewCurrency, FLinearColor NewColor);

protected:
	virtual void BuildTree() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<USizeBox> Frame;

	int64 Amount = 0;
	FName Currency;
	FLinearColor Color = FLinearColor::White;
};
