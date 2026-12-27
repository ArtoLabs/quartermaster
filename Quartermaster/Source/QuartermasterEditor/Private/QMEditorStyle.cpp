// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMEditorStyle.h"

#include "Interfaces/IPluginManager.h"
#include "Styling/SlateStyleMacros.h"
#include "Styling/SlateStyleRegistry.h"

#define RootToContentDir FSlateStyleSet::RootToContentDir

namespace
{
	TUniquePtr<FQMEditorStyle> EditorStyle;
}

FQMEditorStyle::FQMEditorStyle()
	: FSlateStyleSet(TEXT("QuartermasterStyle"))
{
	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("Quartermaster"));
	SetContentRoot(Plugin.IsValid() ? Plugin->GetBaseDir() / TEXT("Resources/Icons") : FString());

	const FVector2D Small(16.0, 16.0);
	const FVector2D Large(64.0, 64.0);
	for (const TCHAR* Name : { TEXT("Item"), TEXT("Inventory"), TEXT("Edit"), TEXT("Remove"), TEXT("Render"), TEXT("Storage"), TEXT("Manager"), TEXT("Marked") })
	{
		Set(*FString::Printf(TEXT("Quartermaster.%s"), Name), new IMAGE_BRUSH_SVG(Name, Small));
	}

	const auto SetClassIcon = [&](const TCHAR* ClassName, const TCHAR* Image)
	{
		Set(*FString::Printf(TEXT("ClassIcon.%s"), ClassName), new IMAGE_BRUSH_SVG(Image, Small));
		Set(*FString::Printf(TEXT("ClassThumbnail.%s"), ClassName), new IMAGE_BRUSH_SVG(Image, Large));
	};
	SetClassIcon(TEXT("QMItemDefinition"), TEXT("Item"));
	SetClassIcon(TEXT("QMInventoryProfile"), TEXT("Inventory"));
	SetClassIcon(TEXT("QMLootTable"), TEXT("Loot"));
	SetClassIcon(TEXT("QMRecipe"), TEXT("Recipe"));
	SetClassIcon(TEXT("QMItemSet"), TEXT("Set"));
	SetClassIcon(TEXT("QMUITheme"), TEXT("Theme"));
	SetClassIcon(TEXT("QMInventoryComponent"), TEXT("Inventory"));
	SetClassIcon(TEXT("QMVendorComponent"), TEXT("Vendor"));
	SetClassIcon(TEXT("QMCraftingComponent"), TEXT("Recipe"));
	SetClassIcon(TEXT("QMPickupComponent"), TEXT("Item"));
	SetClassIcon(TEXT("QMInteractorComponent"), TEXT("Hand"));
	SetClassIcon(TEXT("QMEquipmentVisualsComponent"), TEXT("Equipment"));
	SetClassIcon(TEXT("QMAbilityLinkComponent"), TEXT("Equipment"));
	SetClassIcon(TEXT("QMWorldItem"), TEXT("Item"));
}

void FQMEditorStyle::Register()
{
	if (!EditorStyle)
	{
		EditorStyle.Reset(new FQMEditorStyle());
		FSlateStyleRegistry::RegisterSlateStyle(*EditorStyle);
	}
}

void FQMEditorStyle::Unregister()
{
	if (EditorStyle)
	{
		FSlateStyleRegistry::UnRegisterSlateStyle(*EditorStyle);
		EditorStyle.Reset();
	}
}

const FSlateStyleSet& FQMEditorStyle::Get()
{
	check(EditorStyle);
	return *EditorStyle;
}

FSlateIcon FQMEditorStyle::GetIcon(FName Name)
{
	return FSlateIcon(TEXT("QuartermasterStyle"), Name);
}

#undef RootToContentDir
