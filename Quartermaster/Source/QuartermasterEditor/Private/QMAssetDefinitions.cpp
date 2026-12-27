// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMAssetDefinitions.h"

#include "Crafting/QMRecipe.h"
#include "Inventory/QMInventoryProfile.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemSet.h"
#include "Loot/QMLootTable.h"
#include "QMUITheme.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

TConstArrayView<FAssetCategoryPath> UAssetDefinition_QMAsset::GetAssetCategories() const
{
	static const FAssetCategoryPath Categories[] = { FAssetCategoryPath(LOCTEXT("AssetCategory", "Quartermaster")) };
	return Categories;
}

UAssetDefinition_QMItem::UAssetDefinition_QMItem()
{
	Label = LOCTEXT("AssetItem", "Item");
	Description = LOCTEXT("AssetItemDescription", "Marks an asset as an inventory item and describes what it can do.");
	Color = FLinearColor(0.83f, 0.55f, 0.13f);
	AssetClass = UQMItemDefinition::StaticClass();
}

UAssetDefinition_QMInventoryProfile::UAssetDefinition_QMInventoryProfile()
{
	Label = LOCTEXT("AssetProfile", "Inventory Profile");
	Description = LOCTEXT("AssetProfileDescription", "The containers, slots and limits that several inventories have in common.");
	Color = FLinearColor(0.12f, 0.42f, 0.75f);
	AssetClass = UQMInventoryProfile::StaticClass();
}

UAssetDefinition_QMLootTable::UAssetDefinition_QMLootTable()
{
	Label = LOCTEXT("AssetLoot", "Loot Table");
	Description = LOCTEXT("AssetLootDescription", "Random items for chests, enemies and merchants.");
	Color = FLinearColor(0.18f, 0.6f, 0.22f);
	AssetClass = UQMLootTable::StaticClass();
}

UAssetDefinition_QMRecipe::UAssetDefinition_QMRecipe()
{
	Label = LOCTEXT("AssetRecipe", "Recipe");
	Description = LOCTEXT("AssetRecipeDescription", "What is needed to craft an item.");
	Color = FLinearColor(0.75f, 0.25f, 0.08f);
	AssetClass = UQMRecipe::StaticClass();
}

UAssetDefinition_QMItemSet::UAssetDefinition_QMItemSet()
{
	Label = LOCTEXT("AssetSet", "Item Set");
	Description = LOCTEXT("AssetSetDescription", "Bonuses for wearing several items that belong together.");
	Color = FLinearColor(0.45f, 0.18f, 0.7f);
	AssetClass = UQMItemSet::StaticClass();
}

UAssetDefinition_QMUITheme::UAssetDefinition_QMUITheme()
{
	Label = LOCTEXT("AssetTheme", "Inventory UI Theme");
	Description = LOCTEXT("AssetThemeDescription", "Colors, fonts, icons and sounds of the inventory screens.");
	Color = FLinearColor(0.75f, 0.2f, 0.45f);
	AssetClass = UQMUITheme::StaticClass();
}

#undef LOCTEXT_NAMESPACE
