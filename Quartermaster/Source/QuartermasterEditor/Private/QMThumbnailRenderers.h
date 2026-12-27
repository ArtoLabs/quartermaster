// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "ThumbnailRendering/ThumbnailRenderer.h"
#include "QMThumbnailRenderers.generated.h"

/** Shows the icon of items and recipes in the Content Browser, in front of the color of their rarity. */
UCLASS()
class UQMItemThumbnailRenderer : public UThumbnailRenderer
{
	GENERATED_BODY()

public:
	virtual bool CanVisualizeAsset(UObject* Object) override;
	virtual void GetThumbnailSize(UObject* Object, float Zoom, uint32& OutWidth, uint32& OutHeight) const override;
	virtual void Draw(UObject* Object, int32 X, int32 Y, uint32 Width, uint32 Height, FRenderTarget* Viewport, FCanvas* Canvas, bool bAdditionalViewFamily) override;
	virtual EThumbnailRenderFrequency GetThumbnailRenderFrequency(UObject* Object) const override { return EThumbnailRenderFrequency::OnPropertyChange; }
};
