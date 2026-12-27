// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMDialog.h"

#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "QMUITheme.h"
#include "Widgets/QMButton.h"
#include "Widgets/QMScreen.h"
#include "Widgets/QMSlider.h"
#include "Widgets/QMTextField.h"

void UQMDialog::BuildTree()
{
	const UQMUITheme& Theme = *GetTheme();
	UVerticalBox* Box = Make<UVerticalBox>();
	TitleText = MakeText(FText::GetEmpty(), EQMTextStyle::Heading);
	SetShown(TitleText, false);
	Add(Box, TitleText, 0.f, FMargin(4.f, 0.f, 4.f, 8.f));
	ContentBox = Make<UVerticalBox>();
	Add(Box, ContentBox);
	ButtonBox = Make<UHorizontalBox>();
	SetShown(ButtonBox, false);
	Add(Box, ButtonBox, 0.f, FMargin(0.f, 14.f, 0.f, 0.f), HAlign_Right);

	UBorder* Panel = MakePanel(Box);
	Panel->SetPadding(FMargin(Theme.PanelPadding * 0.7f));
	WidgetTree->RootWidget = Panel;
	SetVisibility(ESlateVisibility::Visible);
}

void UQMDialog::SetTitle(const FText& Title, const FLinearColor& Color)
{
	EnsureTree();
	if (TitleText)
	{
		TitleText->SetText(Title);
		TitleText->SetColorAndOpacity(Color);
		SetShown(TitleText, true, ESlateVisibility::HitTestInvisible);
	}
}

void UQMDialog::AddContent(UWidget* Content, const FMargin& Padding)
{
	EnsureTree();
	if (ContentBox && Content)
	{
		Add(ContentBox, Content, 0.f, Padding);
	}
}

UTextBlock* UQMDialog::AddText(const FText& Text, EQMTextStyle Style, bool bMuted)
{
	EnsureTree();
	UTextBlock* Block = MakeText(Text, Style, bMuted);
	SetWrapWidth(Block, 420.f);
	AddContent(Block, FMargin(4.f, 2.f));
	return Block;
}

UQMSlider* UQMDialog::AddAmount(int32 Maximum, int32 Initial, TFunction<FText(int32)> Describe)
{
	EnsureTree();
	UTextBlock* Description = MakeText(FText::GetEmpty(), EQMTextStyle::Body);
	Description->SetJustification(ETextJustify::Center);
	UQMSlider* Slider = Make<UQMSlider>();
	Slider->OnValueChanged.BindWeakLambda(Description, [Description, Describe = MoveTemp(Describe)](int32 Value) { Description->SetText(Describe(Value)); });

	const auto Step = [Slider](int32 Amount) { return FSimpleDelegate::CreateWeakLambda(Slider, [Slider, Amount]() { Slider->SetValue(Slider->GetValue() + Amount); }); };
	UHorizontalBox* Row = Make<UHorizontalBox>();
	Add(Row, MakeButton(FText::GetEmpty(), EQMUIIcon::Minus, Step(-1), EQMButtonStyle::Quiet));
	Add(Row, Slider, 1.f, FMargin(6.f, 0.f));
	Add(Row, MakeButton(FText::GetEmpty(), EQMUIIcon::Plus, Step(1), EQMButtonStyle::Quiet));
	AddContent(Description, FMargin(4.f, 2.f, 4.f, 6.f));
	AddContent(Row, FMargin(0.f));
	Slider->OnAccepted.BindUObject(this, &UQMDialog::AcceptDefault);
	Slider->Setup(1, Maximum, Initial);
	FirstChoice = Slider;
	return Slider;
}

UQMTextField* UQMDialog::AddTextField(const FString& Text, int32 MaxLength)
{
	EnsureTree();
	UQMTextField* Field = Make<UQMTextField>();
	Field->Setup(FText::GetEmpty(), EQMUIIcon::None, MaxLength);
	Field->SetValue(Text);
	Field->OnEntered.BindWeakLambda(this, [this](const FString&) { AcceptDefault(); });
	AddContent(MakeSized(Field, 340.f, 0.f), FMargin(0.f, 4.f));
	FirstChoice = Field;
	return Field;
}

void UQMDialog::AddAction(UQMButton* Button, TFunction<void()>&& Action)
{
	Button->OnPressed.AddWeakLambda(this, [this, Action = MoveTemp(Action)]()
	{
		// Closing the dialog may destroy this function together with everything it has captured.
		const TFunction<void()> Copy = Action;
		if (UQMScreen* Screen = GetScreen())
		{
			Screen->ClosePopup();
		}
		if (Copy)
		{
			Copy();
		}
	});
}

UQMButton* UQMDialog::AddButton(const FText& Label, EQMUIIcon Icon, EQMButtonStyle Style, TFunction<void()> Action)
{
	EnsureTree();
	UQMButton* Button = MakeButton(Label, Icon, FSimpleDelegate(), Style);
	AddAction(Button, MoveTemp(Action));
	if (ButtonBox)
	{
		Add(ButtonBox, Button, 0.f, FMargin(ButtonBox->GetChildrenCount() > 0 ? 8.f : 0.f, 0.f, 0.f, 0.f));
		SetShown(ButtonBox, true);
	}
	if (Style != EQMButtonStyle::Normal || !DefaultButton)
	{
		DefaultButton = Button;
	}
	if (!FirstChoice)
	{
		FirstChoice = Button;
	}
	return Button;
}

UQMButton* UQMDialog::AddEntry(const FText& Label, EQMUIIcon Icon, const FText& Hint, bool bEnabled, TFunction<void()> Action)
{
	EnsureTree();
	UQMButton* Button = MakeButton(Label, Icon, FSimpleDelegate(), EQMButtonStyle::Quiet);
	Button->SetHint(Hint);
	Button->SetIsEnabled(bEnabled);
	AddAction(Button, MoveTemp(Action));
	AddContent(Button, FMargin(0.f, 1.f));
	if (!FirstChoice && bEnabled)
	{
		FirstChoice = Button;
	}
	return Button;
}

void UQMDialog::AddSeparator()
{
	AddContent(MakeLine(), FMargin(4.f, 5.f));
}

void UQMDialog::AcceptDefault()
{
	if (DefaultButton)
	{
		DefaultButton->Accept();
	}
}
