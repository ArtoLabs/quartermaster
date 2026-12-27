// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMWidget.h"

#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Kismet/GameplayStatics.h"
#include "QMIconCache.h"
#include "QMUISubsystem.h"
#include "QMUITheme.h"
#include "Sound/SoundBase.h"
#include "Widgets/QMButton.h"
#include "Widgets/QMScreen.h"

const UQMUITheme* UQMWidget::GetTheme() const
{
	const UQMUISubsystem* UI = GetUI();
	return UI ? UI->GetTheme() : &UQMUITheme::GetDefaultTheme();
}

UQMUISubsystem* UQMWidget::GetUI() const
{
	const ULocalPlayer* Player = IsDesignTime() ? nullptr : GetOwningLocalPlayer();
	return Player ? Player->GetSubsystem<UQMUISubsystem>() : nullptr;
}

UQMScreen* UQMWidget::GetScreen() const
{
	const UQMUISubsystem* UI = GetUI();
	return UI ? UI->GetScreen() : nullptr;
}

UQMInventoryComponent* UQMWidget::GetPlayerInventory() const
{
	const UQMUISubsystem* UI = GetUI();
	return UI ? UI->GetInventory() : nullptr;
}

FSlateRect UQMWidget::GetActiveArea() const
{
	return GetCachedGeometry().GetLayoutBoundingRect();
}

void UQMWidget::EnsureTree()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
		HandleTreeReady();
	}
}

void UQMWidget::NativeOnInitialized()
{
	const bool bOwnTree = WidgetTree && !WidgetTree->RootWidget;
	EnsureTree();
	if (!bOwnTree)
	{
		HandleTreeReady();
	}
	Super::NativeOnInitialized();
}

TSharedRef<SWidget> UQMWidget::RebuildWidget()
{
	// Shows the content in the UMG designer as well.
	EnsureTree();
	return Super::RebuildWidget();
}

void UQMWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UQMScreen* Screen = GetScreen(); Screen && Screen != this)
	{
		Screen->RegisterWidget(this);
	}
}

void UQMWidget::NativeDestruct()
{
	if (UQMScreen* Screen = GetScreen(); Screen && Screen != this)
	{
		Screen->UnregisterWidget(this);
	}
	Super::NativeDestruct();
}

void UQMWidget::HandlePointer(bool bInside)
{
	UQMScreen* Screen = GetScreen();
	if (Screen == this || (bInside && !CanBeActive()))
	{
		return;
	}
	if (!Screen)
	{
		// Part of a UI of the project.
		SetActive(bInside);
	}
	else if (bInside)
	{
		Screen->HandlePointerOver(this);
	}
	else
	{
		Screen->HandlePointerLeft(this);
	}
}

void UQMWidget::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	HandlePointer(true);
}

void UQMWidget::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	HandlePointer(false);
}

FReply UQMWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// The mouse may have been here all the time while the player was using the keyboard.
	HandlePointer(true);
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

void UQMWidget::PlayThemeSound(const TSoftObjectPtr<USoundBase>& Sound) const
{
	if (!Sound.IsNull())
	{
		if (USoundBase* Loaded = Sound.LoadSynchronous())
		{
			UGameplayStatics::PlaySound2D(this, Loaded);
		}
	}
}

UTextBlock* UQMWidget::MakeText(const FText& Text, EQMTextStyle Style, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>();
	Block->SetText(Text);
	Block->SetFont(GetTheme()->GetFont(Style));
	Block->SetColorAndOpacity(Color);
	Block->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Block;
}

UTextBlock* UQMWidget::MakeText(const FText& Text, EQMTextStyle Style, bool bMuted)
{
	return MakeText(Text, Style, bMuted ? GetTheme()->MutedText : GetTheme()->Text);
}

UImage* UQMWidget::MakeIcon(EQMUIIcon Icon, float Size, const FLinearColor& Color)
{
	UImage* Image = WidgetTree->ConstructWidget<UImage>();
	const TSoftObjectPtr<UTexture2D>* Texture = GetTheme()->Icons.Find(Icon);
	if (const FSlateBrush* Brush = Texture ? UQMIconCache::FindNow(*Texture) : nullptr)
	{
		FSlateBrush Sized = *Brush;
		Sized.SetImageSize(FVector2D(Size, Size));
		Image->SetBrush(Sized);
		Image->SetColorAndOpacity(Color);
	}
	else
	{
		Image->SetColorAndOpacity(FLinearColor::Transparent);
		Image->SetDesiredSizeOverride(FVector2D(Size, Size));
	}
	Image->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Image;
}

UQMButton* UQMWidget::MakeButton(const FText& Label, EQMUIIcon Icon, const FSimpleDelegate& OnPressed, EQMButtonStyle Style)
{
	UQMButton* Button = WidgetTree->ConstructWidget<UQMButton>();
	Button->Setup(Label, Icon, Style);
	Button->OnPressed.Add(OnPressed);
	return Button;
}

UBorder* UQMWidget::MakePanel(UWidget* Content)
{
	UBorder* Border = WidgetTree->ConstructWidget<UBorder>();
	Border->SetBrush(GetTheme()->MakePanelBrush());
	Border->SetPadding(FMargin(GetTheme()->PanelPadding));
	if (Content)
	{
		Border->SetContent(Content);
	}
	return Border;
}

UBorder* UQMWidget::MakeLine()
{
	UBorder* Line = WidgetTree->ConstructWidget<UBorder>();
	Line->SetBrush(UQMUITheme::MakeRoundedBrush(GetTheme()->PanelOutline, 0.f));
	Line->SetPadding(FMargin(0.f, 0.5f));
	Line->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Line;
}

USizeBox* UQMWidget::MakeSized(UWidget* Content, float Width, float Height)
{
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
	if (Width > 0.f)
	{
		Box->SetWidthOverride(Width);
	}
	if (Height > 0.f)
	{
		Box->SetHeightOverride(Height);
	}
	if (Content)
	{
		Box->SetContent(Content);
	}
	return Box;
}

UScrollBox* UQMWidget::MakeScrollBox()
{
	const UQMUITheme& Theme = *GetTheme();
	constexpr float Thickness = 5.f;
	const auto MakeThumb = [](const FLinearColor& Color) { return UQMUITheme::MakeRoundedBrush(Color, Thickness * 0.5f); };
	UScrollBox* Box = WidgetTree->ConstructWidget<UScrollBox>();
	Box->SetScrollbarThickness(FVector2D(Thickness, Thickness));
	Box->SetScrollbarPadding(FMargin(Thickness, 0.f, 0.f, 0.f));
	Box->SetAllowOverscroll(false);
	FScrollBarStyle Style;
	Style.SetNormalThumbImage(MakeThumb(Theme.MutedText.CopyWithNewOpacity(0.35f)));
	Style.SetHoveredThumbImage(MakeThumb(Theme.MutedText.CopyWithNewOpacity(0.7f)));
	Style.SetDraggedThumbImage(MakeThumb(Theme.Accent));
	Box->SetWidgetBarStyle(Style);
	return Box;
}

UWidget* UQMWidget::MakeGap(float Width, float Height)
{
	USpacer* Spacer = WidgetTree->ConstructWidget<USpacer>();
	Spacer->SetSize(FVector2D(Width, Height));
	return Spacer;
}

void UQMWidget::Add(UHorizontalBox* Box, UWidget* Widget, float Fill, const FMargin& Padding, EVerticalAlignment Alignment, EHorizontalAlignment Horizontal)
{
	UHorizontalBoxSlot* BoxSlot = Box->AddChildToHorizontalBox(Widget);
	FSlateChildSize Size(Fill > 0.f ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic);
	Size.Value = Fill > 0.f ? Fill : 1.f;
	BoxSlot->SetSize(Size);
	BoxSlot->SetPadding(Padding);
	BoxSlot->SetVerticalAlignment(Alignment);
	BoxSlot->SetHorizontalAlignment(Horizontal);
}

void UQMWidget::Add(UVerticalBox* Box, UWidget* Widget, float Fill, const FMargin& Padding, EHorizontalAlignment Alignment, EVerticalAlignment Vertical)
{
	UVerticalBoxSlot* BoxSlot = Box->AddChildToVerticalBox(Widget);
	FSlateChildSize Size(Fill > 0.f ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic);
	Size.Value = Fill > 0.f ? Fill : 1.f;
	BoxSlot->SetSize(Size);
	BoxSlot->SetPadding(Padding);
	BoxSlot->SetHorizontalAlignment(Alignment);
	BoxSlot->SetVerticalAlignment(Vertical);
}

void UQMWidget::SetWrapWidth(UTextBlock* Block, float Width)
{
	// UMG has no setter for this. The value is read when the text is shown for the first time.
	static const FFloatProperty* Property = FindFProperty<FFloatProperty>(UTextBlock::StaticClass(), TEXT("WrapTextAt"));
	if (Property && Block)
	{
		Property->SetPropertyValue_InContainer(Block, Width);
	}
}

void UQMWidget::SetText(UTextBlock* Block, const FText& Text)
{
	if (Block && !Block->GetText().IdenticalTo(Text))
	{
		Block->SetText(Text);
	}
}

void UQMWidget::SetShown(UWidget* Widget, bool bShown, ESlateVisibility ShownVisibility)
{
	if (Widget)
	{
		Widget->SetVisibility(bShown ? ShownVisibility : ESlateVisibility::Collapsed);
	}
}
