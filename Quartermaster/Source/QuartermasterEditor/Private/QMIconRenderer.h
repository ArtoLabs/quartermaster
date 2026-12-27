// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Math/Color.h"
#include "Math/IntPoint.h"

class UQMItemDefinition;
class UTexture2D;

/** Makes icons for items from their meshes. */
namespace QMIconRenderer
{
	/** Draws the mesh or the actor of an item on a transparent background. Returns false if it has neither. */
	bool Render(const UQMItemDefinition& Item, const FIntPoint& Size, TArray<FColor>& OutPixels);

	/** Renders an icon and stores it next to the item definition. An icon that was made earlier is updated. Returns null if there is nothing to draw. */
	UTexture2D* CreateIcon(UQMItemDefinition& Item);

	/** Turns the thumbnail of any asset into an icon. */
	UTexture2D* CreateIconFromThumbnail(UQMItemDefinition& Item, UObject& Asset);
}
