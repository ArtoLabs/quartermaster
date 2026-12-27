// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Containers/UnrealString.h"

class UObject;
class UQMItemDefinition;
struct FQMAssetFacts;

/** Creates and fills item definitions. */
namespace QMItemMaker
{
	/** Creates an empty item definition in the folder for marked items. The name gets a number if it is taken. */
	UQMItemDefinition* CreateDefinition(const FString& Name);

	/** Creates the item definition for an asset, with everything that can be found out about it. */
	UQMItemDefinition* CreateItemFor(UObject& Asset);

	/** Weight, volume and grid size from the shape of an asset. The category, stack size and equipment slot of new items come from its name. */
	void Estimate(UQMItemDefinition& Item, const FQMAssetFacts& Facts, bool bNewItem);

	/** Renders the icon from the mesh or the actor, or uses the thumbnail of the marked asset. */
	bool RenderIcon(UQMItemDefinition& Item);

	/** Call this after changing an item from code. */
	void ApplyChanges(UQMItemDefinition& Item);
}
