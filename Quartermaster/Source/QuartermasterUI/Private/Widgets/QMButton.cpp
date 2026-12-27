// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMButton.h"

#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "QMIconCache.h"
#include "QMUITheme.h"
#include "UObject/StrongObjectPtr.h"

void UQMButton::BuildTree()
{
	Background = Make<UBorder>();
	Background->SetPadding(FMargin(10.f, 6.f));
	Background->SetVerticalAlignment(VAlign_Center);
	UHorizontalBox* Row = Make<UHorizontalBox>();
	Background->SetContent(Row);
	IconImage = MakeIcon(EQMUIIcon::None, 18.f, GetTheme()->Text);
	Add(Row, IconImage);
	LabelText = MakeText(FText::GetEmpty(), EQMTextStyle::Body);
	Add(Row, LabelText, 1.f, FMargin(7.f, 0.f, 2.f, 0.f));
	HintText = MakeText(FText::GetEmpty(), EQMTextStyle::Small, true);
	Add(Row, HintText, 0.f, FMargin(12.f, 0.f, 0.f, 0.f));
	WidgetTree->RootWidget = Background;
}

void UQMButton::Setup(const FText& NewLabel, EQMUIIcon NewIcon, EQMButtonStyle NewStyle)
{
	EnsureTree();
	Label = NewLabel;
	Icon = NewIcon;
	Style = NewStyle;
	UpdateContent();
}

void UQMButton::SetLabel(const FText& NewLabel)
{
	EnsureTree();
	if (!Label.IdenticalTo(NewLabel))
	{
		Label = NewLabel;
		UpdateContent();
	}
}

void UQMButton::SetHint(const FText& NewHint)
{
	EnsureTree();
	Hint = NewHint;
	UpdateContent();
}

void UQMButton::SetSelected(bool bNewSelected)
{
	if (bSelected != bNewSelected)
	{
		bSelected = bNewSelected;
		UpdateColors();
	}
}

void UQMButton::SetContentPadding(const FMargin& NewPadding)
{
	EnsureTree();
	if (Background)
	{
		Background->SetPadding(NewPadding);
	}
}

void UQMButton::SetIconTexture(const TSoftObjectPtr<UTexture2D>& Texture)
{
	EnsureTree();
	IconTexture = Texture;
	UpdateContent();
}

const FSlateBrush* UQMButton::FindIconBrush() const
{
	return IconTexture.IsNull() ? GetTheme()->FindIcon(Icon) : UQMIconCache::Find(IconTexture);
}

void UQMButton::UpdateContent()
{
	if (IconImage)
	{
		const bool bHasIcon = Icon != EQMUIIcon::None || !IconTexture.IsNull();
		const FSlateBrush* Brush = FindIconBrush();
		bIconMissing = bHasIcon && !Brush;
		if (Brush)
		{
			FSlateBrush Sized = *Brush;
			Sized.SetImageSize(FVector2D(18.f, 18.f));
			IconImage->SetBrush(Sized);
		}
		SetShown(IconImage, bHasIcon, ESlateVisibility::HitTestInvisible);
	}
	SetText(LabelText, Label);
	SetShown(LabelText, !Label.IsEmpty(), ESlateVisibility::HitTestInvisible);
	SetText(HintText, Hint);
	SetShown(HintText, !Hint.IsEmpty(), ESlateVisibility::HitTestInvisible);
	UpdateColors();
}

void UQMButton::UpdateColors()
{
	const UQMUITheme& Theme = *GetTheme();
	bShownEnabled = GetIsEnabled();
	FLinearColor Fill = Theme.Button;
	FLinearColor Outline = Theme.SlotOutline;
	FLinearColor Text = Theme.Text;
	if (Style == EQMButtonStyle::Primary || bSelected)
	{
		Fill = Theme.Accent;
		Outline = Theme.Accent;
		Text = Theme.AccentText;
	}
	else if (Style == EQMButtonStyle::Danger)
	{
		Fill = Theme.Negative;
		Outline = Theme.Negative;
		Text = FLinearColor::White;
	}
	else if (Style == EQMButtonStyle::Quiet)
	{
		Fill = bActive ? Theme.Button : FLinearColor::Transparent;
		Outline = FLinearColor::Transparent;
	}
	if (!bShownEnabled)
	{
		Fill = Style == EQMButtonStyle::Quiet ? FLinearColor::Transparent : Theme.Slot;
		Outline = FLinearColor::Transparent;
		Text = Theme.MutedText;
	}
	else if (bHeld)
	{
		Fill = UQMUITheme::Lighten(Fill, -0.25f);
	}
	else if (bActive)
	{
		Fill = UQMUITheme::Lighten(Fill, 0.06f);
		Outline = Style == EQMButtonStyle::Primary || bSelected || Style == EQMButtonStyle::Danger ? Theme.Text : Theme.Accent;
	}
	if (Background)
	{
		Background->SetBrush(UQMUITheme::MakeRoundedBrush(Fill, Theme.ButtonRadius, Outline, 1.f));
	}
	if (LabelText)
	{
		LabelText->SetColorAndOpacity(Text);
	}
	if (IconImage)
	{
		IconImage->SetColorAndOpacity(bIconMissing ? FLinearColor::Transparent : Text);
	}
	if (HintText)
	{
		HintText->SetColorAndOpacity(Style == EQMButtonStyle::Primary || bSelected ? Theme.AccentText : Theme.MutedText);
	}
}

void UQMButton::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bIconMissing && FindIconBrush())
	{
		UpdateContent();
	}
	if (bShownEnabled != GetIsEnabled())
	{
		UpdateColors();
	}
}

void UQMButton::SetActive(bool bNewActive)
{
	if (bActive != bNewActive)
	{
		bActive = bNewActive;
		bHeld = false;
		UpdateColors();
	}
}

void UQMButton::Accept()
{
	if (!GetIsEnabled())
	{
		return;
	}
	PlayThemeSound(GetTheme()->ClickSound);

	// The reaction may remove this button.
	TStrongObjectPtr<UQMButton> KeepAlive(this);
	OnPressed.Broadcast();
	OnClicked.Broadcast(this);
}

FReply UQMButton::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Unhandled();
	}
	bHeld = GetIsEnabled();
	UpdateColors();
	return FReply::Handled();
}

FReply UQMButton::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Unhandled();
	}
	if (bHeld)
	{
		bHeld = false;
		UpdateColors();
		Accept();
	}
	return FReply::Handled();
}
