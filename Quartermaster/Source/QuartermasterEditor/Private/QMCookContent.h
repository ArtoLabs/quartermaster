// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Containers/Array.h"
#include "UObject/SoftObjectPath.h"

/**
 * Takes care of the assets that a packaged game needs although no level refers to them: every item and recipe of the project,
 * and what the settings of the plugin refer to. Without this, items would work in the editor and be missing in the finished game.
 */
namespace QMCookContent
{
	/** Finds these assets. */
	TArray<FSoftObjectPath> FindAssets();

	/**
	 * Tells the cooker about them. They are announced as references of the project itself and not as packages to cook, because
	 * a project that does not ask for any packages gets all of its maps cooked, and this has to stay that way.
	 */
	void AnnounceAssets();
}
