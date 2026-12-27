// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Items/QMItemRegistry.h"

#include "AssetRegistry/ARFilter.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Interfaces/IPluginManager.h"
#include "Items/QMItemDefinition.h"
#include "Misc/PackageName.h"
#include "QMVersion.h"
#include "QuartermasterModule.h"
#include "UObject/Package.h"

UQMItemRegistry* UQMItemRegistry::Get()
{
	return GEngine ? GEngine->GetEngineSubsystem<UQMItemRegistry>() : nullptr;
}

void UQMItemRegistry::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	IAssetRegistry& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	AssetRegistry.OnAssetAdded().AddUObject(this, &UQMItemRegistry::HandleAssetAdded);
	AssetRegistry.OnAssetRemoved().AddUObject(this, &UQMItemRegistry::HandleAssetRemoved);
	AssetRegistry.OnAssetRenamed().AddUObject(this, &UQMItemRegistry::HandleAssetRenamed);
	AssetRegistry.OnAssetUpdated().AddUObject(this, &UQMItemRegistry::HandleAssetUpdated);
	AssetRegistry.OnFilesLoaded().AddUObject(this, &UQMItemRegistry::HandleFilesLoaded);

	if (!GIsEditor && !FPlatformProperties::RequiresCookedData())
	{
		// Standalone games and servers that run without cooked content only know the assets somebody has looked for.
		TArray<FString> Folders = { TEXT("/Game") };
		for (const TSharedRef<IPlugin>& Plugin : IPluginManager::Get().GetEnabledPluginsWithContent())
		{
			const auto IsQuartermaster = [](const FString& Name) { return Name == TEXT("Quartermaster"); };
			if (Plugin->GetLoadedFrom() == EPluginLoadedFrom::Project || IsQuartermaster(Plugin->GetName())
				|| Plugin->GetDescriptor().Plugins.ContainsByPredicate([&](const FPluginReferenceDescriptor& Reference) { return IsQuartermaster(Reference.Name); }))
			{
				FString& Folder = Folders.Add_GetRef(Plugin->GetMountedAssetPath());
				Folder.RemoveFromEnd(TEXT("/"));
			}
		}
		AssetRegistry.ScanPathsSynchronous(Folders);
	}
	Rebuild();
}

void UQMItemRegistry::Deinitialize()
{
	if (FAssetRegistryModule* Module = FModuleManager::GetModulePtr<FAssetRegistryModule>(TEXT("AssetRegistry")))
	{
		if (IAssetRegistry* AssetRegistry = Module->TryGet())
		{
			AssetRegistry->OnAssetAdded().RemoveAll(this);
			AssetRegistry->OnAssetRemoved().RemoveAll(this);
			AssetRegistry->OnAssetRenamed().RemoveAll(this);
			AssetRegistry->OnAssetUpdated().RemoveAll(this);
			AssetRegistry->OnFilesLoaded().RemoveAll(this);
		}
	}
	PreloadHandle.Reset();
	Super::Deinitialize();
}

FSoftObjectPath UQMItemRegistry::NormalizePath(const FSoftObjectPath& Path)
{
	FString AssetPath = FPackageName::ExportTextPathToObjectPath(Path.GetAssetPathString());
	AssetPath.RemoveFromEnd(TEXT("_C"), ESearchCase::CaseSensitive);
	return FSoftObjectPath(AssetPath);
}

bool UQMItemRegistry::IsSample(const FSoftObjectPath& Path)
{
	return Path.GetLongPackageName().StartsWith(TEXT("/Quartermaster/Samples/"));
}

bool UQMItemRegistry::IsItemDefinition(const FAssetData& AssetData)
{
	if (AssetData.AssetClassPath == UQMItemDefinition::StaticClass()->GetClassPathName())
	{
		return true;
	}
	// Native subclasses are found through their loaded class. Data assets of Blueprint classes are rare enough to resolve here too.
	if (AssetData.AssetClassPath.GetPackageName() == NAME_None || AssetData.AssetClassPath.GetPackageName().ToString().StartsWith(TEXT("/Script/Engine")))
	{
		return false;
	}
	const UClass* AssetClass = FindObject<UClass>(AssetData.AssetClassPath);
	return AssetClass && AssetClass->IsChildOf(UQMItemDefinition::StaticClass());
}

void UQMItemRegistry::ReadRecord(const UQMItemDefinition& Definition, FRecord& OutRecord)
{
	OutRecord.ItemId = Definition.GetItemId();
	OutRecord.bCompatible = Definition.bInventoryCompatible;
	OutRecord.bIncludeChildren = Definition.bIncludeChildBlueprints;
	for (const TSoftObjectPtr<UObject>& Source : Definition.SourceAssets)
	{
		if (!Source.IsNull())
		{
			OutRecord.Sources.Add(NormalizePath(Source.ToSoftObjectPath()));
		}
	}
}

bool UQMItemRegistry::ReadRecord(const FAssetData& AssetData, FRecord& OutRecord) const
{
	// An object in memory is always more current than the tags on disk.
	if (const UQMItemDefinition* Loaded = Cast<UQMItemDefinition>(AssetData.FastGetAsset(false)))
	{
		ReadRecord(*Loaded, OutRecord);
		return true;
	}

	FString SourcesText;
	if (!AssetData.GetTagValue(GET_MEMBER_NAME_CHECKED(UQMItemDefinition, SourceAssets), SourcesText))
	{
		// The tags were stripped from the asset registry, so the asset itself has to be read.
		if (const UQMItemDefinition* Definition = Cast<UQMItemDefinition>(AssetData.GetAsset()))
		{
			ReadRecord(*Definition, OutRecord);
			return true;
		}
		return false;
	}

	AssetData.GetTagValue(GET_MEMBER_NAME_CHECKED(UQMItemDefinition, ItemId), OutRecord.ItemId);
	AssetData.GetTagValue(GET_MEMBER_NAME_CHECKED(UQMItemDefinition, bInventoryCompatible), OutRecord.bCompatible);
	AssetData.GetTagValue(GET_MEMBER_NAME_CHECKED(UQMItemDefinition, bIncludeChildBlueprints), OutRecord.bIncludeChildren);
	if (OutRecord.ItemId.IsNone())
	{
		OutRecord.ItemId = AssetData.AssetName;
	}

	static const FArrayProperty* SourcesProperty = CastFieldChecked<FArrayProperty>(UQMItemDefinition::StaticClass()->FindPropertyByName(GET_MEMBER_NAME_CHECKED(UQMItemDefinition, SourceAssets)));
	TArray<TSoftObjectPtr<UObject>> Sources;
	if (!SourcesText.IsEmpty())
	{
		SourcesProperty->ImportText_Direct(*SourcesText, &Sources, nullptr, PPF_None);
	}
	for (const TSoftObjectPtr<UObject>& Source : Sources)
	{
		if (!Source.IsNull())
		{
			OutRecord.Sources.Add(NormalizePath(Source.ToSoftObjectPath()));
		}
	}
	return true;
}

void UQMItemRegistry::Rebuild()
{
	// Items registered at runtime have no asset to be found again, so they are kept.
	TMap<FSoftObjectPath, FRecord> RuntimeRecords;
	for (TPair<FSoftObjectPath, FRecord>& Pair : Records)
	{
		const TObjectPtr<UQMItemDefinition>* Loaded = LoadedDefinitions.Find(Pair.Key);
		if (Loaded && *Loaded && !(*Loaded)->IsAsset())
		{
			RuntimeRecords.Add(Pair.Key, MoveTemp(Pair.Value));
		}
	}

	Records.Reset();
	DefinitionBySource.Reset();
	DefinitionById.Reset();

	TArray<FAssetData> Assets;
	IAssetRegistry::GetChecked().GetAssetsByClass(UQMItemDefinition::StaticClass()->GetClassPathName(), Assets, true);
	Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.PackageName.LexicalLess(B.PackageName); });
	for (const FAssetData& AssetData : Assets)
	{
		FRecord Record;
		if (ReadRecord(AssetData, Record))
		{
			AddRecord(AssetData.GetSoftObjectPath(), MoveTemp(Record));
		}
	}
	for (TPair<FSoftObjectPath, FRecord>& Pair : RuntimeRecords)
	{
		AddRecord(Pair.Key, MoveTemp(Pair.Value));
	}

	UE_LOG(LogQuartermaster, Verbose, TEXT("Item registry contains %d items and %d marked assets."), Records.Num(), DefinitionBySource.Num());
	OnRegistryChanged.Broadcast();
}

void UQMItemRegistry::AddRecord(const FSoftObjectPath& DefinitionPath, FRecord&& Record)
{
	RemoveRecord(DefinitionPath);

	if (const FSoftObjectPath* Existing = DefinitionById.Find(Record.ItemId))
	{
		UE_LOG(LogQuartermaster, Warning, TEXT("Items %s and %s share the id '%s'. Saved games cannot tell them apart; give one of them another id."),
			*Existing->ToString(), *DefinitionPath.ToString(), *Record.ItemId.ToString());
	}
	else
	{
		DefinitionById.Add(Record.ItemId, DefinitionPath);
	}

	if (Record.bCompatible)
	{
		for (const FSoftObjectPath& Source : Record.Sources)
		{
			FSoftObjectPath& Owner = DefinitionBySource.FindOrAdd(Source);
			if (Owner.IsNull())
			{
				Owner = DefinitionPath;
			}
			else if (Owner != DefinitionPath)
			{
				UE_LOG(LogQuartermaster, Warning, TEXT("%s is marked by two items, %s and %s. The first one is used."), *Source.ToString(), *Owner.ToString(), *DefinitionPath.ToString());
			}
		}
	}
	Records.Add(DefinitionPath, MoveTemp(Record));
}

void UQMItemRegistry::RemoveRecord(const FSoftObjectPath& DefinitionPath)
{
	FRecord Removed;
	if (!Records.RemoveAndCopyValue(DefinitionPath, Removed))
	{
		return;
	}
	for (const FSoftObjectPath& Source : Removed.Sources)
	{
		const FSoftObjectPath* Owner = DefinitionBySource.Find(Source);
		if (Owner && *Owner == DefinitionPath)
		{
			DefinitionBySource.Remove(Source);
		}
	}
	const FSoftObjectPath* IdOwner = DefinitionById.Find(Removed.ItemId);
	if (IdOwner && *IdOwner == DefinitionPath)
	{
		DefinitionById.Remove(Removed.ItemId);
	}
}

UQMItemDefinition* UQMItemRegistry::LoadDefinition(const FSoftObjectPath& DefinitionPath)
{
	if (const TObjectPtr<UQMItemDefinition>* Loaded = LoadedDefinitions.Find(DefinitionPath))
	{
		if (IsValid(*Loaded))
		{
			return *Loaded;
		}
	}
	UQMItemDefinition* Definition = Cast<UQMItemDefinition>(DefinitionPath.TryLoad());
	if (Definition)
	{
		LoadedDefinitions.Add(DefinitionPath, Definition);
	}
	return Definition;
}

FSoftObjectPath UQMItemRegistry::FindDefinitionPath(const FSoftObjectPath& AssetPath) const
{
	const FSoftObjectPath Normalized = NormalizePath(AssetPath);
	if (const FSoftObjectPath* Definition = DefinitionBySource.Find(Normalized))
	{
		return *Definition;
	}
	const FRecord* Record = Records.Find(AssetPath);
	return Record && Record->bCompatible ? AssetPath : FSoftObjectPath();
}

TArray<FSoftObjectPath> UQMItemRegistry::FindMarks(const FSoftObjectPath& AssetPath) const
{
	const FSoftObjectPath Normalized = NormalizePath(AssetPath);
	TArray<FSoftObjectPath> Result;
	for (const TPair<FSoftObjectPath, FRecord>& Pair : Records)
	{
		if (Pair.Value.Sources.Contains(Normalized))
		{
			Result.Add(Pair.Key);
		}
	}
	return Result;
}

UQMItemDefinition* UQMItemRegistry::FindItemForPath(const FSoftObjectPath& AssetPath)
{
	const FSoftObjectPath DefinitionPath = FindDefinitionPath(AssetPath);
	return DefinitionPath.IsNull() ? nullptr : LoadDefinition(DefinitionPath);
}

bool UQMItemRegistry::IsAssetCompatible(const UObject* Asset) const
{
	if (!Asset)
	{
		return false;
	}
	if (const UQMItemDefinition* Definition = Cast<UQMItemDefinition>(Asset))
	{
		return IsRegistered(Definition);
	}
	if (!FindDefinitionPath(FSoftObjectPath(Asset)).IsNull())
	{
		return true;
	}
	// A child Blueprint inherits the mark of its closest marked parent.
	const UClass* Class = Cast<UClass>(Asset);
	for (Class = Class ? Class->GetSuperClass() : nullptr; Class; Class = Class->GetSuperClass())
	{
		if (const FSoftObjectPath* DefinitionPath = DefinitionBySource.Find(NormalizePath(FSoftObjectPath(Class))))
		{
			const FRecord* Record = Records.Find(*DefinitionPath);
			return Record && Record->bIncludeChildren;
		}
	}
	return false;
}

UQMItemDefinition* UQMItemRegistry::FindItemForAsset(const UObject* Asset)
{
	if (!Asset)
	{
		return nullptr;
	}
	if (const UQMItemDefinition* Definition = Cast<UQMItemDefinition>(Asset))
	{
		return IsRegistered(Definition) ? const_cast<UQMItemDefinition*>(Definition) : nullptr;
	}
	if (UQMItemDefinition* Definition = FindItemForPath(FSoftObjectPath(Asset)))
	{
		return Definition;
	}
	const UClass* Class = Cast<UClass>(Asset);
	for (Class = Class ? Class->GetSuperClass() : nullptr; Class; Class = Class->GetSuperClass())
	{
		if (const FSoftObjectPath* DefinitionPath = DefinitionBySource.Find(NormalizePath(FSoftObjectPath(Class))))
		{
			const FRecord* Record = Records.Find(*DefinitionPath);
			return Record && Record->bIncludeChildren ? LoadDefinition(*DefinitionPath) : nullptr;
		}
	}
	return nullptr;
}

UQMItemDefinition* UQMItemRegistry::FindItemForActor(const AActor* Actor)
{
	if (!Actor || DefinitionBySource.Num() == 0)
	{
		return nullptr;
	}

	// The actor's own class says most about what it is, its meshes come second.
	if (UQMItemDefinition* Definition = FindItemForAsset(Actor->GetClass()))
	{
		return Definition;
	}

	const auto FindForComponent = [this](const UActorComponent* Component) -> UQMItemDefinition*
	{
		// Instanced meshes stand for many objects at once, so taking one would remove all of them.
		if (!Component || Component->IsA<UInstancedStaticMeshComponent>())
		{
			return nullptr;
		}
		if (const UStaticMeshComponent* StaticMeshComponent = Cast<UStaticMeshComponent>(Component))
		{
			return FindItemForAsset(StaticMeshComponent->GetStaticMesh());
		}
		if (const USkeletalMeshComponent* SkeletalMeshComponent = Cast<USkeletalMeshComponent>(Component))
		{
			return FindItemForAsset(SkeletalMeshComponent->GetSkeletalMeshAsset());
		}
		return nullptr;
	};

	if (UQMItemDefinition* Definition = FindForComponent(Actor->GetRootComponent()))
	{
		return Definition;
	}

	// Pawns are left alone from here on: a character does not become an item because of the sword in its hand.
	if (Actor->IsA<APawn>())
	{
		return nullptr;
	}
	for (const UActorComponent* Component : Actor->GetComponents())
	{
		if (UQMItemDefinition* Definition = FindForComponent(Component))
		{
			return Definition;
		}
	}
	return nullptr;
}

UQMItemDefinition* UQMItemRegistry::FindItemById(FName ItemId)
{
	const FSoftObjectPath* DefinitionPath = DefinitionById.Find(ItemId);
	return DefinitionPath ? LoadDefinition(*DefinitionPath) : nullptr;
}

bool UQMItemRegistry::IsRegistered(const UQMItemDefinition* Definition) const
{
	if (!Definition || !Definition->bInventoryCompatible)
	{
		return false;
	}
	if (Records.Contains(FSoftObjectPath(Definition)))
	{
		return true;
	}
	if (!Definition->IsAsset())
	{
		return false;
	}
	// The asset has been loaded although the asset registry does not know it yet, for example during the first seconds in the editor.
	const_cast<UQMItemRegistry*>(this)->RefreshItem(const_cast<UQMItemDefinition*>(Definition));
	return true;
}

TArray<UQMItemDefinition*> UQMItemRegistry::GetAllItems()
{
	TArray<UQMItemDefinition*> Result;
	for (const FSoftObjectPath& Path : GetAllItemPaths())
	{
		if (UQMItemDefinition* Definition = LoadDefinition(Path))
		{
			Result.Add(Definition);
		}
	}
	return Result;
}

TArray<FSoftObjectPath> UQMItemRegistry::GetAllItemPaths() const
{
	TArray<FSoftObjectPath> Paths;
	Records.GenerateKeyArray(Paths);
	return Paths;
}

void UQMItemRegistry::RegisterRuntimeItem(UQMItemDefinition* Definition)
{
	if (!Definition)
	{
		return;
	}
	if (!Definition->IsAsset())
	{
		// Other machines find the item by its path, so the path must not depend on how and when the item was created.
		Definition->ItemId = Definition->GetItemId();
		UPackage* Package = GetTransientPackage();
		const FString Name = TEXT("QMRuntimeItem_") + SlugStringForValidName(Definition->ItemId.ToString(), TEXT("_"));
#if QM_UE_AT_LEAST(5, 8)
		// Renaming no longer resets the loaders.
		constexpr ERenameFlags RenameFlags = REN_DontCreateRedirectors | REN_NonTransactional;
#else
		constexpr ERenameFlags RenameFlags = REN_DontCreateRedirectors | REN_NonTransactional | REN_ForceNoResetLoaders;
#endif
		UObject* Existing = StaticFindObjectFast(UObject::StaticClass(), Package, *Name);
		if (Existing && Existing != Definition)
		{
			UnregisterRuntimeItem(Cast<UQMItemDefinition>(Existing));
			Existing->Rename(nullptr, Package, RenameFlags);
		}
		if (Existing != Definition)
		{
			UnregisterRuntimeItem(Definition);
			Definition->Rename(*Name, Package, RenameFlags);
		}
		Definition->bRegisteredAtRuntime = true;
	}
	FRecord Record;
	ReadRecord(*Definition, Record);
	const FSoftObjectPath Path(Definition);
	AddRecord(Path, MoveTemp(Record));
	LoadedDefinitions.Add(Path, Definition);
	OnRegistryChanged.Broadcast();
}

void UQMItemRegistry::UnregisterRuntimeItem(UQMItemDefinition* Definition)
{
	if (Definition)
	{
		const FSoftObjectPath Path(Definition);
		RemoveRecord(Path);
		LoadedDefinitions.Remove(Path);
		OnRegistryChanged.Broadcast();
	}
}

void UQMItemRegistry::PreloadItems()
{
	TArray<FSoftObjectPath> Paths;
	for (const TPair<FSoftObjectPath, FRecord>& Pair : Records)
	{
		if (!LoadedDefinitions.Contains(Pair.Key))
		{
			Paths.Add(Pair.Key);
		}
	}
	if (Paths.Num() == 0)
	{
		return;
	}
	PreloadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths, FStreamableDelegate::CreateWeakLambda(this, [this, Paths]()
	{
		for (const FSoftObjectPath& Path : Paths)
		{
			if (UQMItemDefinition* Definition = Cast<UQMItemDefinition>(Path.ResolveObject()))
			{
				LoadedDefinitions.Add(Path, Definition);
			}
		}
		PreloadHandle.Reset();
	}));
}

void UQMItemRegistry::RefreshItem(const UQMItemDefinition* Definition)
{
	const FSoftObjectPath Path(Definition);
	if (Definition && (Records.Contains(Path) || Definition->IsAsset()))
	{
		FRecord Record;
		ReadRecord(*Definition, Record);
		AddRecord(Path, MoveTemp(Record));
		OnRegistryChanged.Broadcast();
	}
}

const TArray<TObjectPtr<UObject>>& UQMItemRegistry::GetAllAssets(UClass* AssetClass)
{
	if (const FQMAssetList* Known = LoadedAssets.Find(AssetClass))
	{
		return Known->Assets;
	}
	TArray<FAssetData> Found;
	IAssetRegistry::GetChecked().GetAssetsByClass(AssetClass->GetClassPathName(), Found, true);
	Found.Sort([](const FAssetData& A, const FAssetData& B) { return A.PackageName.LexicalLess(B.PackageName); });

	// Loading an asset can cause others to be loaded and reported, which would change the map while it is being filled.
	TArray<TObjectPtr<UObject>> Assets;
	for (const FAssetData& AssetData : Found)
	{
		if (UObject* Asset = AssetData.GetAsset())
		{
			Assets.Add(Asset);
		}
	}
	FQMAssetList& List = LoadedAssets.FindOrAdd(AssetClass);
	List.Assets = MoveTemp(Assets);
	return List.Assets;
}

void UQMItemRegistry::ForgetAssetsLike(const FAssetData& AssetData)
{
	for (auto It = LoadedAssets.CreateIterator(); It; ++It)
	{
		if (It.Key() && It.Key()->GetClassPathName() == AssetData.AssetClassPath)
		{
			It.RemoveCurrent();
		}
	}
}

void UQMItemRegistry::HandleFilesLoaded()
{
	LoadedAssets.Reset();
	Rebuild();
}

void UQMItemRegistry::HandleAssetAdded(const FAssetData& AssetData)
{
	ForgetAssetsLike(AssetData);

	// During the initial scan everything is picked up at once in HandleFilesLoaded.
	if (IAssetRegistry::GetChecked().IsLoadingAssets() || !IsItemDefinition(AssetData))
	{
		return;
	}
	FRecord Record;
	if (ReadRecord(AssetData, Record))
	{
		AddRecord(AssetData.GetSoftObjectPath(), MoveTemp(Record));
		OnRegistryChanged.Broadcast();
	}
}

void UQMItemRegistry::HandleAssetRemoved(const FAssetData& AssetData)
{
	ForgetAssetsLike(AssetData);
	const FSoftObjectPath Path = AssetData.GetSoftObjectPath();
	if (Records.Contains(Path))
	{
		RemoveRecord(Path);
		LoadedDefinitions.Remove(Path);
		OnRegistryChanged.Broadcast();
	}
}

void UQMItemRegistry::HandleAssetRenamed(const FAssetData& AssetData, const FString& OldPath)
{
	const FSoftObjectPath OldObjectPath(OldPath);
	if (IsItemDefinition(AssetData))
	{
		RemoveRecord(OldObjectPath);
		LoadedDefinitions.Remove(OldObjectPath);
		HandleAssetAdded(AssetData);
	}
	else if (DefinitionBySource.Contains(NormalizePath(OldObjectPath)))
	{
		// A marked asset was moved. The editor updates the soft reference in its definition, so the definitions are read again.
		Rebuild();
	}
}

void UQMItemRegistry::HandleAssetUpdated(const FAssetData& AssetData)
{
	HandleAssetAdded(AssetData);
}
