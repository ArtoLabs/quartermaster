// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMCookContent.h"

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Crafting/QMRecipe.h"
#include "Engine/DeveloperSettings.h"
#include "Inventory/QMContainerTypes.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemRegistry.h"
#include "Misc/PackageName.h"
#include "Misc/RedirectCollector.h"
#include "QMUITheme.h"
#include "QuartermasterModule.h"
#include "Serialization/ArchiveUObject.h"
#include "UObject/UObjectIterator.h"

namespace
{
	/** Collects all soft references of an object, including those that have their default value and are not saved for that reason. */
	class FSoftReferenceFinder : public FArchiveUObject
	{
	public:
		explicit FSoftReferenceFinder(TArray<FSoftObjectPath>& InPaths)
			: Paths(InPaths)
		{
			ArIsObjectReferenceCollector = true;

			// Collectors that are not persistent look for objects in memory, and soft references are hidden from them.
			SetIsPersistent(true);
		}

		using FArchiveUObject::operator<<;

		virtual FArchive& operator<<(FSoftObjectPath& Value) override
		{
			if (Value.IsValid())
			{
				Paths.AddUnique(Value);
			}
			return *this;
		}

		virtual FArchive& operator<<(FSoftObjectPtr& Value) override
		{
			FSoftObjectPath Path = Value.ToSoftObjectPath();
			return *this << Path;
		}

		virtual FArchive& operator<<(UObject*& Value) override
		{
			return *this;
		}

	private:
		TArray<FSoftObjectPath>& Paths;
	};
}

TArray<FSoftObjectPath> QMCookContent::FindAssets()
{
	const IAssetRegistry& AssetRegistry = IAssetRegistry::GetChecked();
	TArray<FAssetData> Assets;
	AssetRegistry.GetAssetsByClass(UQMItemDefinition::StaticClass()->GetClassPathName(), Assets, true);
	Assets.RemoveAll([](const FAssetData& Item)
	{
		bool bCompatible = true;
		return Item.GetTagValue(GET_MEMBER_NAME_CHECKED(UQMItemDefinition, bInventoryCompatible), bCompatible) && !bCompatible;
	});
	AssetRegistry.GetAssetsByClass(UQMRecipe::StaticClass()->GetClassPathName(), Assets, true);

	TArray<FSoftObjectPath> Paths;
	for (const FAssetData& Asset : Assets)
	{
		// The examples are only needed if something of the game uses them, and are found through that.
		if (!UQMItemRegistry::IsSample(Asset.GetSoftObjectPath()))
		{
			Paths.Add(Asset.GetSoftObjectPath());
		}
	}

	// Assets that are selected in the project settings, or used by an inventory that has not been set up any further.
	FSoftReferenceFinder Finder(Paths);
	for (TObjectIterator<UClass> It; It; ++It)
	{
		if (It->IsChildOf<UDeveloperSettings>() && It->GetOutermost()->GetName().StartsWith(TEXT("/Script/Quartermaster")))
		{
			It->GetDefaultObject()->Serialize(Finder);
		}
	}
	FQMInventoryLayout PlayerLayout = FQMInventoryLayout::MakePlayerDefault(24);
	FQMInventoryLayout::StaticStruct()->SerializeBin(Finder, &PlayerLayout);

	// A theme only saves what differs from the defaults, so its other symbols and sounds are not known to anybody else.
	GetMutableDefault<UQMUITheme>()->Serialize(Finder);

	Paths.RemoveAll([](const FSoftObjectPath& Path)
	{
		const FString Package = Path.GetLongPackageName();
		return Package.StartsWith(TEXT("/Script/")) || !FPackageName::DoesPackageExist(Package);
	});
	return Paths;
}

void QMCookContent::AnnounceAssets()
{
	const TArray<FSoftObjectPath> Paths = FindAssets();
	for (const FSoftObjectPath& Path : Paths)
	{
		// The cooker includes everything that was referenced during startup.
		GRedirectCollector.OnSoftObjectPathLoaded(Path, nullptr);
		UE_LOG(LogQuartermaster, Verbose, TEXT("Included in the game: %s"), *Path.ToString());
	}
	UE_LOG(LogQuartermaster, Display, TEXT("Quartermaster includes %d assets in the game that are not referenced by anything else."), Paths.Num());
}
