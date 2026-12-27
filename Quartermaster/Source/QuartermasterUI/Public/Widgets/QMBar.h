// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMWidget.h"
#include "QMBar.generated.h"

/** A bar that shows how full something is. */
UCLASS(meta = (DisplayName = "Quartermaster Bar"))
class QUARTERMASTERUI_API UQMBar : public UQMWidget
{
	GENERATED_BODY()

public:
	/** Height of the bar. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster", meta = (ClampMin = "1"))
	float Height = 6.f;

	/** How much of the bar is filled, from 0 to 1. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetFraction(float NewFraction, FLinearColor NewColor);

protected:
	virtual void BuildTree() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	float Fraction = 0.f;
	FLinearColor Color = FLinearColor::White;
};
