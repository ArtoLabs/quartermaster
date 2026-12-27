// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMBar.h"

#include "Components/SizeBox.h"
#include "QMPainter.h"
#include "QMUITheme.h"

void UQMBar::BuildTree()
{
	WidgetTree->RootWidget = MakeSized(nullptr, 0.f, Height);
	SetVisibility(ESlateVisibility::HitTestInvisible);
	ForceVolatile(true); // Painted by code.
}

void UQMBar::SetFraction(float NewFraction, FLinearColor NewColor)
{
	Fraction = NewFraction;
	Color = NewColor;
}

int32 UQMBar::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	FQMPainter Painter(*GetTheme(), AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 1, InWidgetStyle, bParentEnabled);
	Painter.Bar(FQMPainter::Back, FBox2f(FVector2f::ZeroVector, FVector2f(AllottedGeometry.GetLocalSize())), Fraction, Color, GetTheme()->Slot);
	return Painter.GetTopLayer();
}
