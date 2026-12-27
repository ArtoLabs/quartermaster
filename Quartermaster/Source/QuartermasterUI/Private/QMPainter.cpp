// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMPainter.h"

#include "Components/TextBlock.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "QMIconCache.h"
#include "QMSettings.h"
#include "QMTags.h"
#include "QMUITheme.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Styling/WidgetStyle.h"
#include "Trade/QMCurrency.h"

namespace
{
	constexpr float CoinGap = 3.f;
	constexpr float CoinSpacing = 9.f;

	/** The coins for an amount. Nothing at all is written as zero of the smallest coin. */
	TArray<FQMItemQuantity> GetShownCoins(int64 Amount, FName Currency)
	{
		TArray<FQMItemQuantity> Coins;
		if (Amount > 0)
		{
			QMCurrency::MakeCoins(Amount, Currency, Coins);
		}
		if (Coins.Num() == 0)
		{
			const TArray<UQMItemDefinition*> Known = QMCurrency::GetCoins(Currency);
			if (Known.Num() > 0)
			{
				Coins.Emplace(Known.Last(), 0);
			}
		}
		return Coins;
	}

	float GetCoinSize(const FSlateFontInfo& Font)
	{
		return FMath::RoundToFloat(FQMPainter::MeasureText(TEXT("0"), Font).Y * 0.95f);
	}
}

FQMPainter::FQMPainter(const UQMUITheme& InTheme, const FGeometry& InGeometry, const FSlateRect& CullingRect, FSlateWindowElementList& InElements, int32 InLayer, const FWidgetStyle& InStyle, bool bInEnabled)
	: Theme(InTheme)
	, Geometry(InGeometry)
	, Elements(InElements)
	, VisibleArea(ForceInit)
	, BaseLayer(InLayer)
	, Tint(InStyle.GetColorAndOpacityTint())
	, Effects(bInEnabled ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect)
{
	const FSlateRenderTransform ToLocal = Geometry.GetAccumulatedRenderTransform().Inverse();
	VisibleArea += FVector2f(ToLocal.TransformPoint(FVector2D(CullingRect.Left, CullingRect.Top)));
	VisibleArea += FVector2f(ToLocal.TransformPoint(FVector2D(CullingRect.Right, CullingRect.Bottom)));
}

FLinearColor FQMPainter::Tinted(const FLinearColor& Color) const
{
	return Color * Tint;
}

void FQMPainter::Rounded(ELayer Layer, const FBox2f& Area, const FLinearColor& Color, float Radius, const FLinearColor& Outline, float OutlineWidth)
{
	const FSlateBrush Brush = UQMUITheme::MakeRoundedBrush(FLinearColor::White, Radius, Tinted(Outline), OutlineWidth);
	FSlateDrawElement::MakeBox(Elements, BaseLayer + Layer, Geometry.ToPaintGeometry(Area.GetSize(), FSlateLayoutTransform(Area.Min)), &Brush, Effects, Tinted(Color));
}

void FQMPainter::Image(ELayer Layer, const FBox2f& Area, const FSlateBrush& Brush, const FLinearColor& Color, float Angle)
{
	const FPaintGeometry PaintGeometry = Geometry.ToPaintGeometry(Area.GetSize(), FSlateLayoutTransform(Area.Min));
	if (Angle == 0.f)
	{
		FSlateDrawElement::MakeBox(Elements, BaseLayer + Layer, PaintGeometry, &Brush, Effects, Tinted(Color));
	}
	else
	{
		FSlateDrawElement::MakeRotatedBox(Elements, BaseLayer + Layer, PaintGeometry, &Brush, Effects, Angle, TOptional<FVector2f>(), FSlateDrawElement::RelativeToElement, Tinted(Color));
	}
}

void FQMPainter::Symbol(ELayer Layer, const FBox2f& Area, const FSlateBrush* Brush, const FLinearColor& Color)
{
	if (Brush)
	{
		const FVector2f ImageSize = FVector2f(Brush->GetImageSize());
		const float Scale = FMath::Min(Area.GetSize().X / FMath::Max(1.f, ImageSize.X), Area.GetSize().Y / FMath::Max(1.f, ImageSize.Y));
		const FVector2f Half = ImageSize * Scale * 0.5f;
		Image(Layer, FBox2f(Area.GetCenter() - Half, Area.GetCenter() + Half), *Brush, Color);
	}
}

void FQMPainter::Glowing(ELayer Layer, const FBox2f& Area, const FLinearColor& Color, float Radius)
{
	// The orientation of a gradient names the direction of its lines, not the direction in which the color changes.
	const FLinearColor Final = Tinted(Color);
	TArray<FSlateGradientStop> Stops;
	Stops.Emplace(FVector2f(0.f, 0.f), Final.CopyWithNewOpacity(Final.A * 0.12f));
	Stops.Emplace(FVector2f(0.f, Area.GetSize().Y), Final);
	FSlateDrawElement::MakeGradient(Elements, BaseLayer + Layer, Geometry.ToPaintGeometry(Area.GetSize(), FSlateLayoutTransform(Area.Min)), MoveTemp(Stops), Orient_Horizontal, Effects,
		FVector4f(Radius, Radius, Radius, Radius));
}

FVector2f FQMPainter::MeasureText(const FString& Text, const FSlateFontInfo& Font)
{
	return FVector2f(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font));
}

FString FQMPainter::Shorten(const FString& Text, const FSlateFontInfo& Font, float MaxWidth) const
{
	const float Width = MeasureText(Text, Font).X;
	if (Width <= MaxWidth || Text.Len() < 3)
	{
		return Text;
	}
	// A first guess from the average width of a letter, corrected step by step.
	int32 Length = FMath::Clamp(FMath::FloorToInt(Text.Len() * MaxWidth / Width), 1, Text.Len() - 1);
	FString Result = Text.Left(Length).TrimEnd() + TEXT("\u2026");
	while (Length > 1 && MeasureText(Result, Font).X > MaxWidth)
	{
		Result = Text.Left(--Length).TrimEnd() + TEXT("\u2026");
	}
	return Result;
}

FVector2f FQMPainter::Text(ELayer Layer, const FBox2f& Area, const FString& InText, const FSlateFontInfo& Font, const FLinearColor& Color, EHorizontalAlignment Horizontal, EVerticalAlignment Vertical, bool bShadow)
{
	const FString Shown = Shorten(InText, Font, Area.GetSize().X);
	const FVector2f Size = MeasureText(Shown, Font);
	FVector2f Position = Area.Min;
	if (Horizontal != HAlign_Left)
	{
		Position.X = Horizontal == HAlign_Right ? Area.Max.X - Size.X : Area.GetCenter().X - Size.X * 0.5f;
	}
	if (Vertical != VAlign_Top)
	{
		Position.Y = Vertical == VAlign_Bottom ? Area.Max.Y - Size.Y : Area.GetCenter().Y - Size.Y * 0.5f;
	}
	const FPaintGeometry PaintGeometry = Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Position));
	if (bShadow)
	{
		FSlateFontInfo Outlined = Font;
		Outlined.OutlineSettings = FFontOutlineSettings(2, Tinted(FLinearColor(0.f, 0.f, 0.f, 0.85f * Color.A)));
		FSlateDrawElement::MakeText(Elements, BaseLayer + Layer, PaintGeometry, Shown, Outlined, Effects, Tinted(Color));
	}
	else
	{
		FSlateDrawElement::MakeText(Elements, BaseLayer + Layer, PaintGeometry, Shown, Font, Effects, Tinted(Color));
	}
	return Size;
}

void FQMPainter::Sweep(ELayer Layer, const FBox2f& Area, float Fraction, const FLinearColor& Color)
{
	Fraction = FMath::Clamp(Fraction, 0.f, 1.f);
	if (Fraction <= 0.f)
	{
		return;
	}
	const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
	const FColor VertexColor = Tinted(Color).ToFColor(true);
	const FVector2f Center = Area.GetCenter();
	const FVector2f Half = Area.GetSize() * 0.5f;

	TArray<FSlateVertex> Vertices;
	TArray<SlateIndex> Indices;
	const auto AddVertex = [&](const FVector2f& Position)
	{
		Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Position, FVector2f(0.f, 0.f), VertexColor));
	};
	// A fan from the current angle back to the top. Points are pushed outwards onto the border of the square.
	AddVertex(Center);
	constexpr int32 FullCircle = 32;
	const int32 Segments = FMath::Max(1, FMath::CeilToInt(Fraction * FullCircle));
	for (int32 Index = 0; Index <= Segments; ++Index)
	{
		const float Angle = (1.f - Fraction * (1.f - static_cast<float>(Index) / Segments)) * UE_TWO_PI;
		const FVector2f Direction(FMath::Sin(Angle), -FMath::Cos(Angle));
		const float Length = 1.f / FMath::Max(FMath::Abs(Direction.X), FMath::Abs(Direction.Y));
		AddVertex(Center + Direction * Length * Half);
		if (Index > 0)
		{
			Indices.Append({ 0, static_cast<SlateIndex>(Index), static_cast<SlateIndex>(Index + 1) });
		}
	}
	const FSlateResourceHandle White = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("GenericWhiteBox"));
	FSlateDrawElement::MakeCustomVerts(Elements, BaseLayer + Layer, White, Vertices, Indices, nullptr, 0, 0, Effects);
}

void FQMPainter::Bar(ELayer Layer, const FBox2f& Area, float Fraction, const FLinearColor& Color, const FLinearColor& Background)
{
	const float Radius = Area.GetSize().Y * 0.5f;
	Rounded(Layer, Area, Background, Radius);
	if (Fraction > 0.f)
	{
		FBox2f Filled = Area;
		Filled.Max.X = Area.Min.X + FMath::Max(Area.GetSize().Y, Area.GetSize().X * FMath::Min(Fraction, 1.f));
		Rounded(static_cast<ELayer>(Layer + 1), Filled, Color, Radius);
	}
}

float FQMPainter::MeasureMoney(int64 Amount, FName Currency, const FSlateFontInfo& Font)
{
	float Width = 0.f;
	for (const FQMItemQuantity& Coin : GetShownCoins(Amount, Currency))
	{
		Width += (Width > 0.f ? CoinSpacing : 0.f) + MeasureText(FText::AsNumber(Coin.Quantity).ToString(), Font).X + CoinGap + GetCoinSize(Font);
	}
	return Width;
}

void FQMPainter::Money(const FBox2f& Area, int64 Amount, FName Currency, const FSlateFontInfo& Font, const FLinearColor& Color)
{
	const float CoinSize = GetCoinSize(Font);
	float X = Area.Min.X;
	for (const FQMItemQuantity& Coin : GetShownCoins(Amount, Currency))
	{
		const FString Number = FText::AsNumber(Coin.Quantity).ToString();
		const float NumberWidth = MeasureText(Number, Font).X;
		Text(Label, FBox2f(FVector2f(X, Area.Min.Y), FVector2f(X + NumberWidth + 1.f, Area.Max.Y)), Number, Font, Color);
		X += NumberWidth + CoinGap;
		const FBox2f CoinArea(FVector2f(X, Area.GetCenter().Y - CoinSize * 0.5f), FVector2f(X + CoinSize, Area.GetCenter().Y + CoinSize * 0.5f));
		const FSlateBrush* Picture = UQMIconCache::Find(Coin.Item->Icon);
		Symbol(ELayer::Icon, CoinArea, Picture ? Picture : Theme.FindCategoryIcon(Coin.Item->Category), Picture ? FLinearColor(1.f, 1.f, 1.f, Color.A) : Color);
		X += CoinSize + CoinSpacing;
	}
}

void FQMPainter::Slot(const FBox2f& Area, bool bActive, float Opacity)
{
	FLinearColor Fill = bActive ? UQMUITheme::Lighten(Theme.Slot, 0.05f) : Theme.Slot;
	FLinearColor Outline = bActive ? Theme.Accent : Theme.SlotOutline;
	Fill.A *= Opacity;
	Outline.A *= Opacity;
	if (Theme.SlotTexture)
	{
		Image(Back, Area, UQMUITheme::MakeImageBrush(Theme.SlotTexture, FVector2D(Area.GetSize())), bActive ? Theme.Accent : Fill);
		return;
	}
	Rounded(Back, Area, Fill, Theme.SlotRadius, Outline, bActive ? 2.f : 1.f);
}

namespace
{
	/** Swords and other long things would look small in a square. They lean, which gives them the length of the diagonal. */
	bool LeansInSlot(const UQMItemDefinition& Item, const FVector2f& ImageSize, const FVector2f& Room)
	{
		const float Proportion = ImageSize.GetMax() / ImageSize.GetMin();
		if (Proportion < 1.8f || Room.GetMax() > Room.GetMin() * 1.35f)
		{
			return false;
		}
		if (Proportion > 2.5f)
		{
			return true;
		}
		// Bottles and lamps may have the same proportions, but they should stand.
		const UQMFragment_Equippable* Equippable = Item.FindFragment<UQMFragment_Equippable>();
		return Equippable && (Equippable->Slots.HasTag(QMTags::Slot_MainHand) || Equippable->Slots.HasTag(QMTags::Slot_OffHand));
	}
}

void FQMPainter::Item(const FQMItemPaint& Paint)
{
	const UQMItemDefinition* Definition = Paint.Item ? ToRawPtr(Paint.Item->Definition) : Paint.Definition;
	if (!Definition)
	{
		return;
	}
	const TSoftObjectPtr<UTexture2D>& IconTexture = Paint.CustomIcon && !Paint.CustomIcon->IsNull() ? *Paint.CustomIcon : Definition->Icon;
	const FQMRarity& Rarity = UQMSettings::Get().GetRarity(Definition->Rarity);
	const bool bBroken = Paint.Item && Paint.Item->IsBroken();
	const FBox2f Inner = Paint.Area.ExpandBy(-1.f);

	// The color of the rarity behind the icon. Common items stay plain.
	const bool bPlain = Definition->Rarity == QMTags::Rarity_Common || !Definition->Rarity.IsValid();
	const FLinearColor GlowColor = bBroken ? Theme.Negative : Rarity.Color;
	if (Paint.bBackground)
	{
		const float Strength = Paint.Opacity * (bPlain && !bBroken ? 0.1f : 0.38f);
		if (Paint.Footprint && Paint.Footprint->Cells.Num() > 0)
		{
			for (int32 Y = 0; Y < Paint.Footprint->Size.Y; ++Y)
			{
				for (int32 X = 0; X < Paint.Footprint->Size.X; ++X)
				{
					if (Paint.Footprint->Covers(X, Y))
					{
						// Neighboring cells are connected, so that the shape can be recognized.
						const float Pitch = Paint.CellSize + Paint.CellSpacing;
						FBox2f Cell(Paint.Area.Min + FVector2f(X, Y) * Pitch, Paint.Area.Min + FVector2f(X, Y) * Pitch + FVector2f(Paint.CellSize, Paint.CellSize));
						Cell.Max.X += X + 1 < Paint.Footprint->Size.X && Paint.Footprint->Covers(X + 1, Y) ? Paint.CellSpacing : 0.f;
						Cell.Max.Y += Y + 1 < Paint.Footprint->Size.Y && Paint.Footprint->Covers(X, Y + 1) ? Paint.CellSpacing : 0.f;
						Rounded(Glow, Cell, GlowColor.CopyWithNewOpacity(Strength * 0.7f), 0.f);
					}
				}
			}
		}
		else
		{
			Glowing(Glow, Inner, GlowColor.CopyWithNewOpacity(Strength), Theme.SlotRadius - 1.f);
			if (!bPlain)
			{
				Rounded(Glow, Paint.Area, FLinearColor::Transparent, Theme.SlotRadius, Rarity.Color.CopyWithNewOpacity(0.55f * Paint.Opacity), 1.f);
			}
		}
	}

	// The icon keeps its proportions, also when the item is turned.
	const float Shortest = FMath::Min(Paint.Area.GetSize().X, Paint.Area.GetSize().Y);
	const FBox2f IconArea = Paint.Area.ExpandBy(-FMath::Max(2.f, Shortest * 0.07f));
	const FLinearColor IconColor = bBroken || Paint.bUnusable ? FLinearColor(1.f, 0.42f, 0.38f, Paint.Opacity) : FLinearColor(1.f, 1.f, 1.f, Paint.Opacity);
	if (const FSlateBrush* Icon = UQMIconCache::Find(IconTexture))
	{
		const FVector2f ImageSize = FVector2f::Max(FVector2f(Icon->GetImageSize()), FVector2f(1.f, 1.f));
		const FVector2f Room = IconArea.GetSize();
		const bool bLeans = LeansInSlot(*Definition, ImageSize, Room);
		const float Angle = Paint.QuarterTurns * UE_HALF_PI + (bLeans ? (ImageSize.Y > ImageSize.X ? 0.5f : -0.5f) * UE_HALF_PI : 0.f);
		const float Sine = FMath::Abs(FMath::Sin(Angle));
		const float Cosine = FMath::Abs(FMath::Cos(Angle));
		const FVector2f Turned(ImageSize.X * Cosine + ImageSize.Y * Sine, ImageSize.X * Sine + ImageSize.Y * Cosine);
		// The corners of the picture are empty, so a leaning one can be a little larger.
		const float Scale = FMath::Min(Room.X / Turned.X, Room.Y / Turned.Y) * (bLeans ? 1.15f : 1.f);
		const FVector2f Half = ImageSize * Scale * 0.5f;
		Image(ELayer::Icon, FBox2f(IconArea.GetCenter() - Half, IconArea.GetCenter() + Half), *Icon, IconColor, Angle);
	}
	else if (IconTexture.IsNull())
	{
		// Better than an empty slot: the symbol of the category, or the first letters of the name.
		if (const FSlateBrush* Category = Theme.FindCategoryIcon(Definition->Category))
		{
			Symbol(ELayer::Icon, IconArea.ExpandBy(-Shortest * 0.1f), Category, Rarity.Color.CopyWithNewOpacity(0.8f * Paint.Opacity));
		}
		else
		{
			Text(ELayer::Icon, IconArea, Definition->DisplayName.ToString().Left(3), Theme.HeadingFont, Theme.MutedText.CopyWithNewOpacity(Paint.Opacity), HAlign_Center);
		}
	}

	if (Paint.Cooldown > 0.f)
	{
		Sweep(Overlay, Inner, Paint.Cooldown, FLinearColor(0.f, 0.f, 0.f, 0.68f));
	}
	float Bottom = Paint.Area.Max.Y - 3.f;
	if (Paint.Item && Paint.Item->State.HasStat(QMTags::Stat_MaxDurability))
	{
		const float Condition = Paint.Item->GetDurabilityFraction();
		if (Condition < 1.f)
		{
			const FLinearColor Color = Condition > 0.5f ? Theme.Positive : (Condition > 0.2f ? Theme.Warning : Theme.Negative);
			const FBox2f Area(FVector2f(Paint.Area.Min.X + 6.f, Bottom - 4.f), FVector2f(Paint.Area.Max.X - 6.f, Bottom - 1.f));
			Bar(Overlay, Area, Condition, Color.CopyWithNewOpacity(Paint.Opacity), FLinearColor(0.f, 0.f, 0.f, 0.6f * Paint.Opacity));
			Bottom -= 5.f;
		}
	}
	const FLinearColor LabelColor = Theme.OverlayText.CopyWithNewOpacity(Paint.Opacity);
	if (Paint.Quantity > 1 || !Paint.Note.IsEmpty())
	{
		const FBox2f Area(FVector2f(Paint.Area.Min.X + 2.f, Bottom - 18.f), FVector2f(Paint.Area.Max.X - 5.f, Bottom + 1.f));
		Text(Label, Area, Paint.Quantity > 1 ? QMUIText::GetQuantity(Paint.Quantity).ToString() : Paint.Note, Paint.Quantity > 1 ? Theme.NumberFont : Theme.SmallFont, LabelColor, HAlign_Right, VAlign_Bottom, true);
	}

	if (Paint.bMarkers && Paint.Item)
	{
		const float Size = FMath::Clamp(Shortest * 0.22f, 10.f, 18.f);
		FVector2f Position = Paint.Area.Min + FVector2f(4.f, 4.f);
		const auto Marker = [&](EQMUIIcon Symbol, const FLinearColor& Color)
		{
			if (const FSlateBrush* Brush = Theme.FindIcon(Symbol))
			{
				const FBox2f Area(Position, Position + FVector2f(Size, Size));
				Image(Overlay, FBox2f(Area.Min + FVector2f(1.f, 1.f), Area.Max + FVector2f(1.f, 1.f)), *Brush, FLinearColor(0.f, 0.f, 0.f, 0.7f * Paint.Opacity));
				Image(Label, Area, *Brush, Color.CopyWithNewOpacity(Paint.Opacity));
				Position.Y += Size + 1.f;
			}
		};
		if (bBroken)
		{
			Marker(EQMUIIcon::Broken, Theme.Negative);
		}
		if (Paint.Item->HasFlag(EQMItemFlags::Favorite))
		{
			Marker(EQMUIIcon::Star, Theme.Accent);
		}
		if (Paint.Item->HasFlag(EQMItemFlags::Locked) || Paint.Item->HasFlag(EQMItemFlags::Reserved))
		{
			Marker(EQMUIIcon::Lock, Theme.Text);
		}
		if (Paint.Item->HasFlag(EQMItemFlags::Junk))
		{
			Marker(EQMUIIcon::Junk, Theme.MutedText);
		}
		if (Paint.Item->HasFlag(EQMItemFlags::New))
		{
			// A dot is enough to notice what was added.
			const FVector2f Dot(Paint.Area.Max.X - 11.f, Paint.Area.Min.Y + 5.f);
			Rounded(Label, FBox2f(Dot, Dot + FVector2f(6.f, 6.f)), Theme.Accent.CopyWithNewOpacity(Paint.Opacity), 3.f);
		}
	}
}

void FQMPainter::Lifted(const FQMItemPaint& Paint)
{
	BaseLayer += LayerCount;
	Item(Paint);
	BaseLayer -= LayerCount;
}

void FQMPainter::Row(const FQMRowPaint& Paint)
{
	const float Height = Paint.Area.GetSize().Y;
	Slot(Paint.Area, Paint.bActive, Paint.Opacity);
	if (Paint.bSelected)
	{
		Rounded(Glow, Paint.Area, Theme.Accent.CopyWithNewOpacity(0.16f), Theme.SlotRadius);
	}

	FQMItemPaint ItemPaint;
	ItemPaint.Item = Paint.Item;
	ItemPaint.CustomIcon = Paint.CustomIcon;
	ItemPaint.Area = FBox2f(Paint.Area.Min + FVector2f(3.f, 3.f), Paint.Area.Min + FVector2f(Height - 3.f, Height - 3.f));
	ItemPaint.Opacity = Paint.Opacity;
	Item(ItemPaint);

	const float DetailWidth = Paint.Price >= 0 ? MeasureMoney(Paint.Price, Paint.Currency, Theme.BodyFont) : Paint.Detail.IsEmpty() ? 0.f : MeasureText(Paint.Detail, Theme.BodyFont).X;
	if (Paint.Price >= 0)
	{
		Money(FBox2f(FVector2f(Paint.Area.Max.X - DetailWidth - 10.f, Paint.Area.Min.Y), FVector2f(Paint.Area.Max.X - 10.f, Paint.Area.Max.Y)), Paint.Price, Paint.Currency, Theme.BodyFont,
			Paint.DetailColor.CopyWithNewOpacity(Paint.Opacity));
	}
	else if (DetailWidth > 0.f)
	{
		Text(Label, FBox2f(FVector2f(Paint.Area.Max.X - DetailWidth - 11.f, Paint.Area.Min.Y), FVector2f(Paint.Area.Max.X - 9.f, Paint.Area.Max.Y)), Paint.Detail, Theme.BodyFont,
			Paint.DetailColor.CopyWithNewOpacity(Paint.Opacity), HAlign_Right);
	}
	FString Name = Paint.Label;
	FLinearColor NameColor = Theme.Text;
	if (Paint.Item && Paint.Item->Definition)
	{
		if (Name.IsEmpty())
		{
			Name = Paint.Item->GetDisplayName().ToString();
			if (Paint.Item->Quantity > 1)
			{
				Name += FString::Printf(TEXT("  \u00d7%s"), *QMUIText::GetQuantity(Paint.Item->Quantity).ToString());
			}
		}
		NameColor = Theme.GetNameColor(Paint.Item->Definition);
	}
	Text(Label, FBox2f(FVector2f(Paint.Area.Min.X + Height + 6.f, Paint.Area.Min.Y), FVector2f(Paint.Area.Max.X - DetailWidth - 18.f, Paint.Area.Max.Y)), Name, Theme.BodyFont, NameColor.CopyWithNewOpacity(Paint.Opacity));
}
