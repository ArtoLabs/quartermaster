// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMDragVisual.h"

#include "Components/SizeBox.h"
#include "Items/QMItemDefinition.h"
#include "QMPainter.h"
#include "QMUITheme.h"
#include "Widgets/QMScreen.h"

void UQMDragVisual::BuildTree()
{
	Frame = Make<USizeBox>();
	WidgetTree->RootWidget = Frame;
	SetVisibility(ESlateVisibility::HitTestInvisible);
	UpdateSize();
}

void UQMDragVisual::UpdateSize()
{
	// As large as the item will be where it is put down: one slot, or all the cells it covers in a grid.
	const UQMScreen* Screen = GetScreen();
	const FVector2f Size = Screen ? Screen->GetCarriedSize() : FVector2f(GetTheme()->SlotSize, GetTheme()->SlotSize);
	Frame->SetWidthOverride(Size.X);
	Frame->SetHeightOverride(Size.Y);
}

void UQMDragVisual::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	UpdateSize();
}

int32 UQMDragVisual::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const UQMScreen* Screen = GetScreen();
	if (!Screen || !Screen->GetCarried().IsValid())
	{
		return LayerId;
	}
	const FQMCarriedItem& Carried = Screen->GetCarried();
	FQMPainter Painter(*GetTheme(), AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 1, InWidgetStyle, true);
	FQMItemPaint Paint;
	Paint.Item = &Carried.Source.Item;
	Paint.Area = FBox2f(FVector2f::ZeroVector, FVector2f(AllottedGeometry.GetLocalSize()));
	Paint.Quantity = Carried.GetUnits();
	Paint.QuarterTurns = Screen->GetCarriedTurns();
	Paint.bBackground = false;
	Paint.bMarkers = false;
	Painter.Item(Paint);
	return Painter.GetTopLayer();
}
