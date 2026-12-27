// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMNotificationList.h"

#include "Components/SizeBox.h"
#include "Items/QMItemDefinition.h"
#include "QMPainter.h"
#include "QMTags.h"
#include "QMUISettings.h"
#include "QMUITheme.h"

namespace
{
	constexpr float MessageWidth = 300.f;
	constexpr float MessageHeight = 44.f;
	constexpr float MessageSpacing = 5.f;
	constexpr float MessageFadeTime = 0.35f;
}

void UQMNotificationList::BuildTree()
{
	WidgetTree->RootWidget = MakeSized(nullptr, MessageWidth, MaxMessages * (MessageHeight + MessageSpacing));
	SetVisibility(ESlateVisibility::HitTestInvisible);
	ForceVolatile(true); // Painted by code.
}

UQMNotificationList::FMessage& UQMNotificationList::AddMessage()
{
	// The newest message is at the bottom, and the oldest one makes room for it.
	if (Messages.Num() >= MaxMessages)
	{
		Messages.RemoveAt(0);
	}
	return Messages.AddDefaulted_GetRef();
}

void UQMNotificationList::ShowItem(UQMItemDefinition* Item, int32 Quantity)
{
	if (!Item || Quantity <= 0)
	{
		return;
	}
	FMessage* Message = Messages.FindByPredicate([Item](const FMessage& Candidate) { return Candidate.Item.Get() == Item && Candidate.Remaining > 0.f; });
	if (!Message)
	{
		Message = &AddMessage();
		Message->Item.Reset(Item);
	}
	Message->Quantity += Quantity;
	Message->Remaining = UQMUISettings::Get().NotificationDuration;
}

void UQMNotificationList::ShowMessage(const FText& Text, EQMUIIcon Icon, FLinearColor Color, float Duration)
{
	FMessage* Message = Messages.FindByPredicate([&Text](const FMessage& Candidate) { return !Candidate.Item && Candidate.Text.EqualTo(Text); });
	if (!Message)
	{
		Message = &AddMessage();
		Message->Text = Text;
	}
	Message->Icon = Icon;
	Message->Color = Color;
	Message->Remaining = Duration > 0.f ? Duration : UQMUISettings::Get().NotificationDuration;
}

void UQMNotificationList::RemoveMessage(const FText& Text)
{
	for (FMessage& Message : Messages)
	{
		if (!Message.Item && Message.Text.EqualTo(Text))
		{
			Message.Remaining = FMath::Min(Message.Remaining, 0.f);
		}
	}
}

void UQMNotificationList::TakeMessages(UQMNotificationList& Other)
{
	for (FMessage& Message : Other.Messages)
	{
		if (!Message.Item && Message.Remaining > 0.f)
		{
			AddMessage() = MoveTemp(Message);
		}
	}
	Other.Messages.Reset();
}

void UQMNotificationList::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	for (FMessage& Message : Messages)
	{
		Message.Remaining -= InDeltaTime;
		Message.Appearance = FMath::Min(1.f, Message.Appearance + InDeltaTime / 0.18f);
	}
	Messages.RemoveAll([](const FMessage& Message) { return Message.Remaining < -MessageFadeTime; });
}

int32 UQMNotificationList::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const UQMUITheme& Theme = *GetTheme();
	FQMPainter Painter(Theme, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 1, InWidgetStyle, bParentEnabled);
	const auto GetFade = [](const FMessage& Message) { return Message.Remaining >= 0.f ? 1.f : FMath::Max(0.f, 1.f + Message.Remaining / MessageFadeTime); };
	const auto GetHeight = [&GetFade](const FMessage& Message) { return (MessageHeight + MessageSpacing) * FMath::Min(1.f, GetFade(Message) * 2.f); };
	float Y = 0.f;
	if (!bFromTop)
	{
		Y = static_cast<float>(AllottedGeometry.GetLocalSize().Y);
		for (const FMessage& Message : Messages)
		{
			Y -= GetHeight(Message);
		}
	}
	for (const FMessage& Message : Messages)
	{
		// Messages slide in and close the gap when they disappear.
		const float Fade = GetFade(Message);
		const float Distance = FMath::InterpEaseOut(1.f, 0.f, Message.Appearance, 3.f);
		const FVector2f Slide = bFromTop ? FVector2f(0.f, -20.f * Distance) : FVector2f(60.f * Distance, 0.f);
		const float Opacity = FMath::Min(Fade, Message.Appearance);
		const FBox2f Area(FVector2f(0.f, Y) + Slide, FVector2f(MessageWidth, Y + MessageHeight) + Slide);
		Painter.Rounded(FQMPainter::Back, Area, Theme.GetPlainPanel().CopyWithNewOpacity(Theme.Panel.A * Opacity), Theme.SlotRadius, Theme.PanelOutline.CopyWithNewOpacity(Opacity), 1.f);
		const FBox2f IconArea(Area.Min + FVector2f(5.f, 5.f), Area.Min + FVector2f(MessageHeight - 5.f, MessageHeight - 5.f));
		const FBox2f TextArea(FVector2f(IconArea.Max.X + 9.f, Area.Min.Y), FVector2f(Area.Max.X - 10.f, Area.Max.Y));
		if (const UQMItemDefinition* Item = Message.Item.Get())
		{
			FQMItemPaint Paint;
			Paint.Definition = Item;
			Paint.Area = IconArea;
			Paint.Opacity = Opacity;
			Painter.Item(Paint);
			const FString Quantity = FString::Printf(TEXT("+%s"), *QMUIText::GetQuantity(Message.Quantity).ToString());
			const float QuantityWidth = FQMPainter::MeasureText(Quantity, Theme.HeadingFont).X;
			Painter.Text(FQMPainter::Label, TextArea, Quantity, Theme.HeadingFont, Theme.Text.CopyWithNewOpacity(Opacity), HAlign_Right);
			Painter.Text(FQMPainter::Label, FBox2f(TextArea.Min, FVector2f(TextArea.Max.X - QuantityWidth - 8.f, TextArea.Max.Y)), Item->DisplayName.ToString(), Theme.BodyFont, Theme.GetNameColor(Item).CopyWithNewOpacity(Opacity));
		}
		else
		{
			Painter.Symbol(FQMPainter::Icon, IconArea.ExpandBy(-7.f), Theme.FindIcon(Message.Icon), Message.Color.CopyWithNewOpacity(Opacity));
			Painter.Text(FQMPainter::Label, TextArea, Message.Text.ToString(), Theme.BodyFont, Theme.Text.CopyWithNewOpacity(Opacity));
		}
		Y += GetHeight(Message);
	}
	return Painter.GetTopLayer();
}
