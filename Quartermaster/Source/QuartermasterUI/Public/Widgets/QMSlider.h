// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMWidget.h"
#include "QMSlider.generated.h"

DECLARE_DELEGATE_OneParam(FQMValueDelegate, int32 /*Value*/);

/** Chooses a whole number. */
UCLASS(meta = (DisplayName = "Quartermaster Slider"))
class QUARTERMASTERUI_API UQMSlider : public UQMWidget
{
	GENERATED_BODY()

public:
	FQMValueDelegate OnValueChanged;

	/** The primary key was pressed while the slider was highlighted. */
	FSimpleDelegate OnAccepted;

	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void Setup(int32 NewMinimum, int32 NewMaximum, int32 NewValue);

	/** The current value. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	int32 GetValue() const { return Value; }

	/** Changes the value. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetValue(int32 NewValue);

	virtual bool CanBeActive() const override { return GetIsEnabled() && Maximum > Minimum; }
	virtual void SetActive(bool bNewActive) override { bActive = bNewActive; }
	virtual bool MoveActive(EUINavigation Direction) override;
	virtual void Accept() override { OnAccepted.ExecuteIfBound(); }

protected:
	virtual void BuildTree() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	void SetFromPointer(const FGeometry& Geometry, const FPointerEvent& MouseEvent);

	int32 Minimum = 0;
	int32 Maximum = 1;
	int32 Value = 0;
	bool bActive = false;

	/** Holding a direction moves faster and faster. */
	double LastStepTime = 0.0;
	int32 RepeatedSteps = 0;
};
