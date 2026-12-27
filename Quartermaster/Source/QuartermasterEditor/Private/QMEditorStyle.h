// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Styling/SlateStyle.h"
#include "Textures/SlateIcon.h"

/** Icons for menus, components and assets. The images are in the Resources folder of the plugin. */
class FQMEditorStyle final : public FSlateStyleSet
{
public:
	static void Register();
	static void Unregister();

	static const FSlateStyleSet& Get();

	/** An icon for menus and tabs, for example "Quartermaster.Item". */
	static FSlateIcon GetIcon(FName Name);

private:
	FQMEditorStyle();
};
