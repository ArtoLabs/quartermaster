// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMThumbnailRenderers.h"

#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Crafting/QMRecipe.h"
#include "Engine/Texture2D.h"
#include "Items/QMItemDefinition.h"
#include "QMSettings.h"
#include "QMTags.h"
#include "QMUISettings.h"
#include "QMUITheme.h"
#include "TextureCompiler.h"
#include "TextureResource.h"

namespace
{
	const UQMItemDefinition* FindShownItem(const UObject* Object)
	{
		const UQMRecipe* Recipe = Cast<UQMRecipe>(Object);
		return Recipe ? Recipe->GetMainResult() : Cast<UQMItemDefinition>(Object);
	}
}

bool UQMItemThumbnailRenderer::CanVisualizeAsset(UObject* Object)
{
	return FindShownItem(Object) != nullptr;
}

void UQMItemThumbnailRenderer::GetThumbnailSize(UObject* Object, float Zoom, uint32& OutWidth, uint32& OutHeight) const
{
	OutWidth = OutHeight = static_cast<uint32>(256.f * Zoom);
}

void UQMItemThumbnailRenderer::Draw(UObject* Object, int32 X, int32 Y, uint32 Width, uint32 Height, FRenderTarget* Viewport, FCanvas* Canvas, bool bAdditionalViewFamily)
{
	const UQMItemDefinition* Item = FindShownItem(Object);
	if (!Item)
	{
		return;
	}
	const FVector2D Position(X, Y);
	const FVector2D Size(Width, Height);
	const bool bPlain = !Item->Rarity.IsValid() || Item->Rarity == QMTags::Rarity_Common;
	const FLinearColor Color = bPlain ? FLinearColor(0.12f, 0.13f, 0.15f) : Item->GetRarityColor() * 0.35f;

	// A few stripes are enough for a gradient at this size.
	constexpr int32 Stripes = 32;
	for (int32 Index = 0; Index < Stripes; ++Index)
	{
		const FLinearColor Stripe = FMath::Lerp(FLinearColor(0.015f, 0.017f, 0.021f), Color, FMath::Square(static_cast<float>(Index) / Stripes)).CopyWithNewOpacity(1.f);
		const double Top = FMath::FloorToDouble(Size.Y * Index / Stripes);
		const double Bottom = FMath::FloorToDouble(Size.Y * (Index + 1) / Stripes);
		FCanvasTileItem Background(Position + FVector2D(0.0, Top), FVector2D(Size.X, Bottom - Top), Stripe);
		Background.Draw(Canvas);
	}

	UTexture2D* Icon = Item->Icon.LoadSynchronous();
	FLinearColor Tint = FLinearColor::White;
	double Room = 0.9;
	if (!Icon)
	{
		// The same symbol that players see for items without an icon.
		const UQMUITheme* Theme = GetDefault<UQMUISettings>()->Theme.LoadSynchronous();
		for (FGameplayTag Tag = Item->Category; Theme && !Icon && Tag.IsValid(); Tag = Tag.RequestDirectParent())
		{
			Icon = Theme->CategoryIcons.FindRef(Tag).LoadSynchronous();
		}
		Tint = bPlain ? FLinearColor(0.6f, 0.6f, 0.6f) : Item->GetRarityColor();
		Room = 0.6;
	}
	if (Icon && Icon->IsCompiling())
	{
		// Thumbnails are kept, so they must not show the placeholder that the engine uses until the texture is ready.
		FTextureCompilingManager::Get().FinishCompilation({ Icon });
	}
	if (Icon && Icon->GetResource())
	{
		const double Scale = FMath::Min(Size.X * Room / FMath::Max(1, Icon->GetSizeX()), Size.Y * Room / FMath::Max(1, Icon->GetSizeY()));
		const FVector2D IconSize(Icon->GetSizeX() * Scale, Icon->GetSizeY() * Scale);
		FCanvasTileItem Tile(Position + (Size - IconSize) * 0.5, Icon->GetResource(), IconSize, Tint);
		Tile.BlendMode = SE_BLEND_Translucent;
		Tile.Draw(Canvas);
	}
}
