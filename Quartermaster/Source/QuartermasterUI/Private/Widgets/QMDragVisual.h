// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMWidget.h"
#include "QMDragVisual.generated.h"

class USizeBox;

/** The item under the cursor while it is being dragged. */
UCLASS(NotBlueprintable)
class UQMDragVisual : public UQMWidget
{
	GENERATED_BODY()

protected:
	virtual void BuildTree() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	void UpdateSize();

	UPROPERTY(Transient)
	TObjectPtr<USizeBox> Frame;
};
