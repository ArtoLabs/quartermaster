// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMKeyHints.h"

#include "Components/HorizontalBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "QMPainter.h"
#include "QMUITheme.h"

namespace
{
	constexpr float KeyHeight = 24.f;
}

void UQMKeyCap::BuildTree()
{
	Frame = MakeSized(nullptr, KeyHeight, KeyHeight);
	WidgetTree->RootWidget = Frame;
	SetVisibility(ESlateVisibility::HitTestInvisible);
	ForceVolatile(true); // Painted by code.
}

void UQMKeyCap::SetKey(const FKey& NewKey)
{
	EnsureTree();
	if (Key == NewKey && !Name.IsEmpty())
	{
		return;
	}
	Key = NewKey;
	Name = QMUIText::GetKey(Key).ToString();
	if (Frame)
	{
		Frame->SetWidthOverride(FMath::Max(KeyHeight, FQMPainter::MeasureText(Name, GetTheme()->BodyFont).X + 14.f));
	}
}

int32 UQMKeyCap::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const UQMUITheme& Theme = *GetTheme();
	FQMPainter Painter(Theme, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 1, InWidgetStyle, bParentEnabled);
	const FBox2f Area(FVector2f::ZeroVector, FVector2f(AllottedGeometry.GetLocalSize()));
	// Buttons of a gamepad are round.
	const float Radius = Key.IsGamepadKey() ? Area.GetSize().Y * 0.5f : 5.f;
	Painter.Rounded(FQMPainter::Back, Area, Theme.GetPlainPanel().CopyWithNewOpacity(0.95f), Radius, Theme.Text.CopyWithNewOpacity(0.75f), 1.5f);
	if (Progress > 0.f)
	{
		Painter.Sweep(FQMPainter::Glow, Area.ExpandBy(-2.f), FMath::Min(1.f, Progress), Theme.Accent.CopyWithNewOpacity(0.75f));
	}
	Painter.Text(FQMPainter::Label, Area, Name, Theme.BodyFont, Theme.Text, HAlign_Center);
	return Painter.GetTopLayer();
}

void UQMKeyHints::BuildTree()
{
	HintBox = Make<UHorizontalBox>();
	WidgetTree->RootWidget = HintBox;
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UQMKeyHints::SetHints(const TArray<FQMKeyHint>& NewHints)
{
	EnsureTree();
	bool bSame = Hints.Num() == NewHints.Num();
	for (int32 Index = 0; bSame && Index < Hints.Num(); ++Index)
	{
		bSame = Hints[Index].Key == NewHints[Index].Key && Hints[Index].Text.EqualTo(NewHints[Index].Text);
	}
	if (bSame || !HintBox)
	{
		return;
	}
	Hints = NewHints;
	HintBox->ClearChildren();
	for (const FQMKeyHint& Hint : Hints)
	{
		UQMKeyCap* Cap = Make<UQMKeyCap>();
		Cap->SetKey(Hint.Key);
		Add(HintBox, Cap, 0.f, FMargin(HintBox->GetChildrenCount() > 0 ? 18.f : 0.f, 0.f, 7.f, 0.f));
		Add(HintBox, MakeText(Hint.Text, EQMTextStyle::Body, GetTheme()->OverlayText));
	}
}
