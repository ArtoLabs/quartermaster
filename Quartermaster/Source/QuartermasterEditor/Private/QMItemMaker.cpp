// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMItemMaker.h"

#include "AssetToolsModule.h"
#include "Engine/Texture2D.h"
#include "IAssetTools.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "Items/QMItemRegistry.h"
#include "Misc/PackageName.h"
#include "ObjectTools.h"
#include "QMAssetFacts.h"
#include "QMIconRenderer.h"
#include "QMItemTable.h"
#include "QMSettings.h"
#include "QMTags.h"

namespace
{
	/** Numbers that a person would have chosen: 1.2 instead of 1.2374. */
	float RoundNicely(float Value)
	{
		const float Step = Value < 1.f ? 0.05f : (Value < 10.f ? 0.1f : (Value < 100.f ? 0.5f : 5.f));
		return FMath::Max(0.05f, FMath::RoundToFloat(Value / Step) * Step);
	}

	template <typename FragmentType>
	FragmentType* AddFragmentTo(UQMItemDefinition& Item)
	{
		if (Item.FindFragment<FragmentType>())
		{
			return nullptr;
		}
		FragmentType* Fragment = NewObject<FragmentType>(&Item, NAME_None, RF_Transactional);
		Item.Fragments.Add(Fragment);
		return Fragment;
	}
}

UQMItemDefinition* QMItemMaker::CreateDefinition(const FString& Name)
{
	FString Folder = UQMSettings::Get().MarkedItemsFolder.Path;
	Folder.RemoveFromEnd(TEXT("/"));
	if (!FPackageName::IsValidLongPackageName(Folder / TEXT("Item")))
	{
		Folder = TEXT("/Game/Quartermaster/Items");
	}
	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
	FString PackageName;
	FString AssetName;
	AssetTools.CreateUniqueAssetName(Folder / TEXT("Item_") + ObjectTools::SanitizeObjectName(Name.Replace(TEXT(" "), TEXT(""))), FString(), PackageName, AssetName);
	return Cast<UQMItemDefinition>(AssetTools.CreateAsset(AssetName, FPackageName::GetLongPackagePath(PackageName), UQMItemDefinition::StaticClass(), nullptr, TEXT("Quartermaster")));
}

UQMItemDefinition* QMItemMaker::CreateItemFor(UObject& Asset)
{
	const FQMAssetFacts Facts(Asset);
	UQMItemDefinition* Item = CreateDefinition(Facts.Name);
	if (!Item)
	{
		return nullptr;
	}
	const UQMSettings& Settings = UQMSettings::Get();
	const FString Unnumbered = TEXT("Item_") + ObjectTools::SanitizeObjectName(Facts.Name.Replace(TEXT(" "), TEXT("")));
	const bool bNameTaken = Item->GetName() != Unnumbered;

	FString Id = Item->GetName();
	Id.RemoveFromStart(TEXT("Item_"));
	Item->ItemId = *Id;
	for (int32 Number = 2; UQMItemRegistry::Get()->FindItemById(Item->ItemId) && UQMItemRegistry::Get()->FindItemById(Item->ItemId) != Item; ++Number)
	{
		Item->ItemId = *FString::Printf(TEXT("%s%d"), *Id, Number);
	}

	// Several versions of the same object would otherwise look the same to players.
	const FString Suffix = !bNameTaken ? FString() : TEXT(" ") + (Facts.Number.IsEmpty() ? Item->GetName().RightChop(Unnumbered.Len()) : Facts.Number);
	Item->DisplayName = QMItemTable::MakeText(*Item, Facts.Name + Suffix);
	Item->SourceAssets.Add(&Asset);
	Item->Rarity = QMTags::Rarity_Common;
	Item->WorldMesh = Facts.Mesh;
	Item->WorldScale = Facts.ActorClass ? Facts.MeshScale : FVector::OneVector;
	Item->WorldActorClass = Facts.ActorClass;
	if (Settings.bEstimateProperties)
	{
		Estimate(*Item, Facts, true);
	}
	else
	{
		Item->Category = QMTags::Category_Misc;
		Item->MaxStackSize = Settings.NewItemStackSize;
	}
	if (Facts.Texture)
	{
		Item->Icon = Facts.Texture;
	}
	else if (Settings.bRenderIcons)
	{
		RenderIcon(*Item);
	}
	ApplyChanges(*Item);
	return Item;
}

void QMItemMaker::Estimate(UQMItemDefinition& Item, const FQMAssetFacts& Facts, bool bNewItem)
{
	const UQMSettings& Settings = UQMSettings::Get();
	const FQMAssetFacts::FKind Kind = Facts.GuessKind();
	if (!Facts.Size.IsNearlyZero())
	{
		Item.Weight = RoundNicely(Facts.Mass);
		Item.Volume = RoundNicely(Facts.GetVolume());
		Item.GridSize = Facts.GetGridSize(Settings.GridCellWorldSize);
	}
	else if (bNewItem)
	{
		Item.Weight = 0.1f;
		Item.Volume = 0.1f;
	}
	if (!Item.Category.IsValid())
	{
		Item.Category = Kind.Category;
	}
	if (!bNewItem)
	{
		return;
	}
	// Nobody carries a stack of boulders, whatever their name says.
	constexpr double LargestStack = 150.0;
	Item.MaxStackSize = Kind.bStacks && Facts.Size.GetMax() <= LargestStack ? Settings.NewItemStackSize : 1;
	if (Kind.Category == QMTags::Category_Currency)
	{
		Item.MaxStackSize = 9999;
		Item.Weight = 0.f;
	}
	if (Kind.Slot.IsValid())
	{
		if (UQMFragment_Equippable* Equippable = AddFragmentTo<UQMFragment_Equippable>(Item))
		{
			Equippable->Slots.AddTag(Kind.Slot);
			if (Kind.bTwoHanded)
			{
				Equippable->BlockedSlots.AddTag(QMTags::Slot_OffHand);
			}
		}
	}
	if (Kind.bIsBag)
	{
		AddFragmentTo<UQMFragment_Bag>(Item);
	}
}

bool QMItemMaker::RenderIcon(UQMItemDefinition& Item)
{
	UTexture2D* Icon = QMIconRenderer::CreateIcon(Item);
	if (!Icon)
	{
		for (const TSoftObjectPtr<UObject>& Source : Item.SourceAssets)
		{
			UObject* Asset = Source.LoadSynchronous();
			Icon = Asset ? QMIconRenderer::CreateIconFromThumbnail(Item, *Asset) : nullptr;
			if (Icon)
			{
				break;
			}
		}
	}
	if (!Icon)
	{
		return false;
	}
	if (Item.Icon.Get() != Icon)
	{
		Item.Modify();
		Item.Icon = Icon;
	}
	return true;
}

void QMItemMaker::ApplyChanges(UQMItemDefinition& Item)
{
	Item.PostEditChange();
	Item.MarkPackageDirty();
}
