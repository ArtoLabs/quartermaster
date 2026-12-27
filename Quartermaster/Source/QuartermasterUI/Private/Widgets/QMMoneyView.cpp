// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMMoneyView.h"

#include "Components/SizeBox.h"
#include "QMPainter.h"
#include "QMUITheme.h"

namespace
{
	constexpr float MoneyHeight = 22.f;
}

void UQMMoneyView::BuildTree()
{
	Frame = MakeSized(nullptr, 1.f, MoneyHeight);
	WidgetTree->RootWidget = Frame;
	SetVisibility(ESlateVisibility::HitTestInvisible);
	ForceVolatile(true); // Painted by code.
}

void UQMMoneyView::SetMoney(int64 NewAmount, FName NewCurrency, FLinearColor NewColor)
{
	EnsureTree();
	Amount = NewAmount;
	Currency = NewCurrency;
	Color = NewColor;
	if (Frame)
	{
		Frame->SetWidthOverride(FMath::CeilToFloat(FQMPainter::MeasureMoney(Amount, Currency, GetTheme()->BodyFont)));
	}
}

int32 UQMMoneyView::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	FQMPainter Painter(*GetTheme(), AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 1, InWidgetStyle, bParentEnabled);
	Painter.Money(FBox2f(FVector2f::ZeroVector, FVector2f(AllottedGeometry.GetLocalSize())), Amount, Currency, GetTheme()->BodyFont, Color);
	return Painter.GetTopLayer();
}
