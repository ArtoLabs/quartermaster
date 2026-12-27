// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Layout/Geometry.h"
#include "Math/Box2D.h"
#include "QMUITypes.h"
#include "Rendering/RenderingCommon.h"
#include "Styling/SlateBrush.h"
#include "Types/SlateEnums.h"

class FSlateRect;
class FSlateWindowElementList;
class FWidgetStyle;
class UQMItemDefinition;
class UQMUITheme;
class UTexture2D;
struct FQMFootprint;
struct FSlateFontInfo;

/** How an item is drawn. */
struct FQMItemPaint
{
	/** What to draw. The state of the instance is optional, a definition is enough. */
	const FQMItemInstance* Item = nullptr;
	const UQMItemDefinition* Definition = nullptr;
	/** Used instead of the icon of the item. */
	const TSoftObjectPtr<UTexture2D>* CustomIcon = nullptr;

	FBox2f Area = FBox2f(ForceInit);
	/** Number shown in the corner. Nothing is shown for 1. */
	int32 Quantity = 0;
	int32 QuarterTurns = 0;
	float Opacity = 1.f;
	/** Remaining cooldown from 1 to 0. */
	float Cooldown = 0.f;
	/** The player does not meet the requirements. */
	bool bUnusable = false;
	/** Symbols for new, favorite, locked and broken items. */
	bool bMarkers = true;
	bool bBackground = true;
	/** Text in place of the quantity, such as how full a bag is. */
	FString Note;

	/** For irregular shapes in grids. */
	const FQMFootprint* Footprint = nullptr;
	float CellSize = 0.f;
	float CellSpacing = 0.f;
};

/** An item as a row with its name. */
struct FQMRowPaint
{
	const FQMItemInstance* Item = nullptr;
	const TSoftObjectPtr<UTexture2D>* CustomIcon = nullptr;
	FBox2f Area = FBox2f(ForceInit);
	/** Used instead of the name of the item. */
	FString Label;
	/** Shown at the right end. */
	FString Detail;
	/** Shown at the right end instead of the detail. Negative for things without a price. */
	int64 Price = -1;
	FName Currency;
	FLinearColor DetailColor = FLinearColor::White;
	float Opacity = 1.f;
	bool bActive = false;
	bool bSelected = false;
};

/**
 * Draws slots and items directly into Slate. A container with hundreds of slots is a single widget this way, instead of
 * several widgets for every slot.
 */
class FQMPainter
{
public:
	/** From back to front. Elements of the same kind share a layer, so that Slate can draw them with few draw calls. */
	enum ELayer : int32
	{
		Back,
		Glow,
		Icon,
		Overlay,
		Label,
		Front,
		FrontLabel,
		LayerCount
	};

	FQMPainter(const UQMUITheme& InTheme, const FGeometry& InGeometry, const FSlateRect& CullingRect, FSlateWindowElementList& InElements, int32 InLayer, const FWidgetStyle& InStyle, bool bInEnabled);

	/** False if an area is scrolled out of view. */
	bool IsVisible(const FBox2f& Area) const { return VisibleArea.Intersect(Area); }

	void Rounded(ELayer Layer, const FBox2f& Area, const FLinearColor& Color, float Radius, const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f);
	/** The angle (clockwise, in radians) turns the image around the center of the area. */
	void Image(ELayer Layer, const FBox2f& Area, const FSlateBrush& Brush, const FLinearColor& Color = FLinearColor::White, float Angle = 0.f);
	/** Keeps the proportions of the image. */
	void Symbol(ELayer Layer, const FBox2f& Area, const FSlateBrush* Brush, const FLinearColor& Color);
	/** From transparent at the top to the color at the bottom. */
	void Glowing(ELayer Layer, const FBox2f& Area, const FLinearColor& Color, float Radius);
	/** Text that is too long is shortened. Returns the size. */
	FVector2f Text(ELayer Layer, const FBox2f& Area, const FString& Text, const FSlateFontInfo& Font, const FLinearColor& Color, EHorizontalAlignment Horizontal = HAlign_Left,
		EVerticalAlignment Vertical = VAlign_Center, bool bShadow = false);
	/** A clock hand that uncovers the area. */
	void Sweep(ELayer Layer, const FBox2f& Area, float Fraction, const FLinearColor& Color);
	void Bar(ELayer Layer, const FBox2f& Area, float Fraction, const FLinearColor& Color, const FLinearColor& Background);
	/** An amount of money: every number is followed by the icon of the coin. */
	void Money(const FBox2f& Area, int64 Amount, FName Currency, const FSlateFontInfo& Font, const FLinearColor& Color);

	void Slot(const FBox2f& Area, bool bActive, float Opacity = 1.f);
	void Item(const FQMItemPaint& Paint);
	/** An item above all others. */
	void Lifted(const FQMItemPaint& Paint);
	void Row(const FQMRowPaint& Paint);

	int32 GetTopLayer() const { return BaseLayer + LayerCount * 2; }

	static FVector2f MeasureText(const FString& Text, const FSlateFontInfo& Font);
	static float MeasureMoney(int64 Amount, FName Currency, const FSlateFontInfo& Font);

private:
	FLinearColor Tinted(const FLinearColor& Color) const;
	FString Shorten(const FString& Text, const FSlateFontInfo& Font, float MaxWidth) const;

	const UQMUITheme& Theme;
	const FGeometry& Geometry;
	FSlateWindowElementList& Elements;
	FBox2f VisibleArea;
	int32 BaseLayer;
	FLinearColor Tint;
	ESlateDrawEffect Effects;
};
