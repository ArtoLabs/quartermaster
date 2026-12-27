// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMAssetFactories.h"

#include "AssetRegistry/AssetData.h"
#include "Crafting/QMRecipe.h"
#include "Inventory/QMInventoryProfile.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemSet.h"
#include "Loot/QMLootTable.h"
#include "QMItemTable.h"
#include "QMSettings.h"
#include "QMTags.h"
#include "QMUITheme.h"
#include "World/QMWorldItem.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

// ------------------------------------------------------------------------------------------------------------- Data assets

UQMAssetFactory::UQMAssetFactory()
{
	bCreateNew = true;
	bEditAfterNew = true;
}

UObject* UQMAssetFactory::FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn)
{
	return NewObject<UObject>(InParent, InClass, InName, Flags | RF_Transactional);
}

UQMItemFactory::UQMItemFactory()
{
	SupportedClass = UQMItemDefinition::StaticClass();
	AssetName = TEXT("Item_New");
}

UObject* UQMItemFactory::FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn)
{
	UQMItemDefinition* Item = CastChecked<UQMItemDefinition>(Super::FactoryCreateNew(InClass, InParent, InName, Flags, Context, Warn));
	FString Name = InName.ToString();
	Name.RemoveFromStart(TEXT("Item_"));
	Item->ItemId = *Name;
	Item->DisplayName = QMItemTable::MakeText(*Item, FName::NameToDisplayString(Name, false));
	Item->Category = QMTags::Category_Misc;
	Item->Rarity = QMTags::Rarity_Common;
	return Item;
}

UQMInventoryProfileFactory::UQMInventoryProfileFactory()
{
	SupportedClass = UQMInventoryProfile::StaticClass();
	AssetName = TEXT("Inventory_New");
}

UQMLootTableFactory::UQMLootTableFactory()
{
	SupportedClass = UQMLootTable::StaticClass();
	AssetName = TEXT("Loot_New");
}

UQMRecipeFactory::UQMRecipeFactory()
{
	SupportedClass = UQMRecipe::StaticClass();
	AssetName = TEXT("Recipe_New");
}

UQMItemSetFactory::UQMItemSetFactory()
{
	SupportedClass = UQMItemSet::StaticClass();
	AssetName = TEXT("Set_New");
}

UQMUIThemeFactory::UQMUIThemeFactory()
{
	SupportedClass = UQMUITheme::StaticClass();
	AssetName = TEXT("Theme_New");
}

// ------------------------------------------------------------------------------------------------------------------ Actors

UQMWorldItemActorFactory::UQMWorldItemActorFactory()
{
	DisplayName = LOCTEXT("WorldItemFactory", "Quartermaster Item");
	NewActorClass = AQMWorldItem::StaticClass();
	bShowInEditorQuickMenu = false;
}

bool UQMWorldItemActorFactory::CanCreateActorFrom(const FAssetData& AssetData, FText& OutErrorMsg)
{
	if (AssetData.IsValid() && (AssetData.IsInstanceOf(UQMItemDefinition::StaticClass()) || AssetData.IsInstanceOf(UQMLootTable::StaticClass())))
	{
		return true;
	}
	OutErrorMsg = LOCTEXT("NotAnItem", "Only item definitions and loot tables can be placed as items.");
	return false;
}

UClass* UQMWorldItemActorFactory::GetDefaultActorClass(const FAssetData& AssetData)
{
	UClass* Chosen = UQMSettings::Get().WorldItemClass.LoadSynchronous();
	return Chosen ? Chosen : AQMWorldItem::StaticClass();
}

void UQMWorldItemActorFactory::PostSpawnActor(UObject* Asset, AActor* NewActor)
{
	Super::PostSpawnActor(Asset, NewActor);
	if (AQMWorldItem* WorldItem = Cast<AQMWorldItem>(NewActor))
	{
		WorldItem->Item = Cast<UQMItemDefinition>(Asset);
		WorldItem->Loot = Cast<UQMLootTable>(Asset);
		WorldItem->RerunConstructionScripts();
	}
}

UObject* UQMWorldItemActorFactory::GetAssetFromActorInstance(AActor* ActorInstance)
{
	const AQMWorldItem* WorldItem = Cast<AQMWorldItem>(ActorInstance);
	if (!WorldItem)
	{
		return nullptr;
	}
	return WorldItem->Item ? static_cast<UObject*>(WorldItem->Item) : static_cast<UObject*>(WorldItem->Loot);
}

FString UQMWorldItemActorFactory::GetDefaultActorLabel(UObject* Asset) const
{
	return Asset ? Asset->GetName() : Super::GetDefaultActorLabel(Asset);
}

#undef LOCTEXT_NAMESPACE
