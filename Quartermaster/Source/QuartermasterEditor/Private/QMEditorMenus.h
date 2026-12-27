// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Delegates/IDelegateInstance.h"

/** Adds the commands of the plugin to the context menus of assets and actors, a badge to marked assets, and the ready-made objects to the Place Actors panel. */
class FQMEditorMenus
{
public:
	void Register();
	void Unregister();

private:
	void AddMenus();
	void AddBadge();
	static void AddPlaceableObjects();

	FDelegateHandle BadgeHandle;
	FDelegateHandle StartupHandle;
	FDelegateHandle EngineHandle;
};
