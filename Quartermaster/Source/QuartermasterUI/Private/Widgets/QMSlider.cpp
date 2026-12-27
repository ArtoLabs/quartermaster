// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMSlider.h"

#include "Components/SizeBox.h"
#include "QMPainter.h"
#include "QMUITheme.h"

void UQMSlider::BuildTree()
{
	USizeBox* Frame = MakeSized(nullptr, 0.f, 26.f);
	Frame->SetMinDesiredWidth(280.f);
	Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = Frame;
	SetVisibility(ESlateVisibility::Visible);
	ForceVolatile(true); // Painted by code.
}

void UQMSlider::Setup(int32 NewMinimum, int32 NewMaximum, int32 NewValue)
{
	EnsureTree();
	Minimum = NewMinimum;
	Maximum = FMath::Max(NewMinimum, NewMaximum);
	Value = FMath::Clamp(NewValue, Minimum, Maximum);
	OnValueChanged.ExecuteIfBound(Value);
}

void UQMSlider::SetValue(int32 NewValue)
{
	NewValue = FMath::Clamp(NewValue, Minimum, Maximum);
	if (Value != NewValue)
	{
		Value = NewValue;
		OnValueChanged.ExecuteIfBound(Value);
	}
}

bool UQMSlider::MoveActive(EUINavigation Direction)
{
	if (Direction != EUINavigation::Left && Direction != EUINavigation::Right)
	{
		return false;
	}
	const double Now = FPlatformTime::Seconds();
	RepeatedSteps = Now - LastStepTime < 0.2 ? RepeatedSteps + 1 : 0;
	LastStepTime = Now;
	const int32 Step = RepeatedSteps < 10 ? 1 : FMath::Max(1, (Maximum - Minimum) / 40);
	SetValue(Value + (Direction == EUINavigation::Right ? Step : -Step));
	return true;
}

int32 UQMSlider::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 TopLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const UQMUITheme& Theme = *GetTheme();
	FQMPainter Painter(Theme, AllottedGeometry, MyCullingRect, OutDrawElements, TopLayer + 1, InWidgetStyle, bParentEnabled && GetIsEnabled());

	const FVector2f Size = FVector2f(AllottedGeometry.GetLocalSize());
	const float Fraction = Maximum > Minimum ? static_cast<float>(Value - Minimum) / (Maximum - Minimum) : 1.f;
	const float KnobX = FMath::Lerp(9.f, Size.X - 9.f, Fraction);
	Painter.Rounded(FQMPainter::Back, FBox2f(FVector2f(0.f, Size.Y * 0.5f - 3.f), FVector2f(Size.X, Size.Y * 0.5f + 3.f)), Theme.Slot, 3.f, Theme.SlotOutline, 1.f);
	Painter.Rounded(FQMPainter::Glow, FBox2f(FVector2f(0.f, Size.Y * 0.5f - 3.f), FVector2f(KnobX, Size.Y * 0.5f + 3.f)), Theme.Accent, 3.f);
	const FVector2f Knob(KnobX, Size.Y * 0.5f);
	Painter.Rounded(FQMPainter::Overlay, FBox2f(Knob - FVector2f(9.f, 9.f), Knob + FVector2f(9.f, 9.f)), Theme.Text, 9.f, bActive ? Theme.Accent : Theme.GetPlainPanel(), 3.f);
	return Painter.GetTopLayer();
}

void UQMSlider::SetFromPointer(const FGeometry& Geometry, const FPointerEvent& MouseEvent)
{
	const float Width = FMath::Max(1.f, static_cast<float>(Geometry.GetLocalSize().X) - 18.f);
	const float Fraction = (static_cast<float>(Geometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()).X) - 9.f) / Width;
	SetValue(Minimum + FMath::RoundToInt(FMath::Clamp(Fraction, 0.f, 1.f) * (Maximum - Minimum)));
}

FReply UQMSlider::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Unhandled();
	}
	SetFromPointer(InGeometry, InMouseEvent);
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UQMSlider::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return HasMouseCapture() ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
}

FReply UQMSlider::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (HasMouseCapture())
	{
		SetFromPointer(InGeometry, InMouseEvent);
	}
	Super::NativeOnMouseMove(InGeometry, InMouseEvent);
	return FReply::Handled();
}

FReply UQMSlider::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	SetValue(Value + (InMouseEvent.GetWheelDelta() > 0.f ? 1 : -1));
	return FReply::Handled();
}
