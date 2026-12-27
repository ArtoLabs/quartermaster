// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMTextField.h"

#include "Components/Border.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "QMUITheme.h"
#include "Styling/CoreStyle.h"
#include "Widgets/QMScreen.h"

void UQMTextField::BuildTree()
{
	const UQMUITheme& Theme = *GetTheme();
	Background = Make<UBorder>();
	Background->SetPadding(FMargin(8.f, 3.f));
	Background->SetVerticalAlignment(VAlign_Center);

	TextBox = Make<UEditableTextBox>();
	FEditableTextBoxStyle Style = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
	const FSlateBrush NoBrush = UQMUITheme::MakeRoundedBrush(FLinearColor::Transparent, 0.f);
	Style.SetBackgroundImageNormal(NoBrush).SetBackgroundImageHovered(NoBrush).SetBackgroundImageFocused(NoBrush).SetBackgroundImageReadOnly(NoBrush);
	Style.SetForegroundColor(Theme.Text).SetFocusedForegroundColor(Theme.Text).SetReadOnlyForegroundColor(Theme.MutedText);
	Style.SetPadding(FMargin(2.f, 3.f));
	Style.TextStyle.SetFont(Theme.BodyFont).SetColorAndOpacity(Theme.Text).SetSelectedBackgroundColor(Theme.Accent);
	TextBox->WidgetStyle = Style;

	UHorizontalBox* Row = Make<UHorizontalBox>();
	if (Symbol != EQMUIIcon::None)
	{
		Add(Row, MakeIcon(Symbol, 16.f, Theme.MutedText), 0.f, FMargin(0.f, 0.f, 4.f, 0.f));
	}
	Add(Row, TextBox, 1.f);
	Background->SetContent(Row);
	WidgetTree->RootWidget = Background;
}

void UQMTextField::HandleTreeReady()
{
	if (TextBox)
	{
		TextBox->OnTextChanged.AddUniqueDynamic(this, &UQMTextField::HandleTextChanged);
		TextBox->OnTextCommitted.AddUniqueDynamic(this, &UQMTextField::HandleTextCommitted);
	}
	UpdateColors(false);
}

void UQMTextField::Setup(const FText& Hint, EQMUIIcon Icon, int32 NewMaxLength)
{
	Symbol = Icon;
	MaxLength = NewMaxLength;
	EnsureTree();
	if (TextBox)
	{
		TextBox->SetHintText(Hint);
	}
}

FString UQMTextField::GetValue() const
{
	return TextBox ? TextBox->GetText().ToString() : FString();
}

void UQMTextField::SetValue(const FString& Value)
{
	EnsureTree();
	if (TextBox)
	{
		TextBox->SetText(FText::FromString(Value));
	}
}

void UQMTextField::UpdateColors(bool bHighlighted)
{
	if (Background)
	{
		const UQMUITheme& Theme = *GetTheme();
		Background->SetBrush(UQMUITheme::MakeRoundedBrush(Theme.Slot, Theme.ButtonRadius, bHighlighted ? Theme.Accent : Theme.SlotOutline, 1.f));
	}
}

void UQMTextField::SetActive(bool bNewActive)
{
	UpdateColors(bNewActive);
}

void UQMTextField::Accept()
{
	if (TextBox)
	{
		TextBox->SetKeyboardFocus();
	}
}

void UQMTextField::HandleTextChanged(const FText& Text)
{
	if (MaxLength > 0 && Text.ToString().Len() > MaxLength)
	{
		TextBox->SetText(FText::FromString(Text.ToString().Left(MaxLength)));
		return;
	}
	OnEdited.ExecuteIfBound(Text.ToString());
}

void UQMTextField::HandleTextCommitted(const FText& Text, ETextCommit::Type Method)
{
	if (Method == ETextCommit::OnEnter)
	{
		if (UQMScreen* Screen = GetScreen())
		{
			Screen->TakeFocus();
		}
		OnEntered.ExecuteIfBound(Text.ToString());
	}
}
