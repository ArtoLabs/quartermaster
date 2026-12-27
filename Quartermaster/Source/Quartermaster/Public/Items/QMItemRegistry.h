// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Subsystems/EngineSubsystem.h"
#include "UObject/SoftObjectPath.h"
#include "QMItemRegistry.generated.h"

class AActor;
class UQMItemDefinition;
struct FAssetData;
struct FStreamableHandle;

DECLARE_MULTICAST_DELEGATE(FQMOnRegistryChanged);

/** Loaded assets of one class. */
USTRUCT()
struct FQMAssetList
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> Assets;
};

/**
 * Knows every asset that has been marked as an inventory item and which item definition belongs to it. This is the single
 * place that decides whether something is compatible with Quartermaster: what is not registered here cannot be picked up,
 * stored or spawned as an item.
 *
 * The registry reads the asset registry, so it knows all marks without loading any item definition.
 */
UCLASS()
class QUARTERMASTER_API UQMItemRegistry : public UEngineSubsystem
{
	GENERATED_BODY()

public:
	/** Returns null only while the engine starts up or shuts down. */
	static UQMItemRegistry* Get();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** True if the asset has been marked as an inventory item. Accepts item definitions as well. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Registry")
	bool IsAssetCompatible(const UObject* Asset) const;

	/** The item that belongs to an asset, or null if the asset is not marked. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Registry")
	UQMItemDefinition* FindItemForAsset(const UObject* Asset);

	/** The item an actor can be picked up as, judging by its class and its meshes. Null if neither is marked. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Registry")
	UQMItemDefinition* FindItemForActor(const AActor* Actor);

	/** Finds an item by its save id. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Registry")
	UQMItemDefinition* FindItemById(FName ItemId);

	/** Path of the item with a save id, without loading it. */
	FSoftObjectPath FindDefinitionPathById(FName ItemId) const { return DefinitionById.FindRef(ItemId); }

	/** Same as FindItemForAsset, for assets that are not necessarily loaded. */
	UQMItemDefinition* FindItemForPath(const FSoftObjectPath& AssetPath);

	/** Path of the item definition that belongs to an asset, without loading it. */
	FSoftObjectPath FindDefinitionPath(const FSoftObjectPath& AssetPath) const;

	/** Every item definition that names an asset, including those whose mark is switched off. */
	TArray<FSoftObjectPath> FindMarks(const FSoftObjectPath& AssetPath) const;

	/** True if the definition is known and its mark is switched on. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Registry")
	bool IsRegistered(const UQMItemDefinition* Definition) const;

	/** Loads and returns every item in the project. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Registry")
	TArray<UQMItemDefinition*> GetAllItems();

	/** Paths of all registered item definitions. */
	TArray<FSoftObjectPath> GetAllItemPaths() const;

	/** Loads all assets of a class, for example all recipes. The list is kept until assets of that class are added or removed. */
	const TArray<TObjectPtr<UObject>>& GetAllAssets(UClass* AssetClass);

	/**
	 * Registers an item that was created at runtime and is not saved as an asset. The registry keeps it alive. Replaces an item
	 * that was registered earlier with the same Item Id. In multiplayer games, all machines have to register the item with the
	 * same Item Id before it is used, best when the game instance is created. BeginPlay is too late on clients.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Registry")
	void RegisterRuntimeItem(UQMItemDefinition* Definition);

	/** Forgets an item that was created at runtime. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Registry")
	void UnregisterRuntimeItem(UQMItemDefinition* Definition);

	/** Starts loading all item definitions in the background. */
	void PreloadItems();

	/** Reads the definition's current values again. Called automatically when a definition is edited. */
	void RefreshItem(const UQMItemDefinition* Definition);

	/** Discards everything and scans the asset registry again. */
	void Rebuild();

	/** Broadcast whenever items are added, removed or changed. */
	FQMOnRegistryChanged OnRegistryChanged;

	/** Turns a class path, export text or blueprint object path into the path of the asset it belongs to. */
	static FSoftObjectPath NormalizePath(const FSoftObjectPath& Path);

	/** True for the examples that come with the plugin. They work like all other items, but never show up in a game on their own. */
	static bool IsSample(const FSoftObjectPath& Path);

private:
	struct FRecord
	{
		FName ItemId;
		bool bCompatible = true;
		bool bIncludeChildren = true;
		TArray<FSoftObjectPath> Sources;
	};

	void AddRecord(const FSoftObjectPath& DefinitionPath, FRecord&& Record);
	void RemoveRecord(const FSoftObjectPath& DefinitionPath);
	bool ReadRecord(const FAssetData& AssetData, FRecord& OutRecord) const;
	static void ReadRecord(const UQMItemDefinition& Definition, FRecord& OutRecord);
	UQMItemDefinition* LoadDefinition(const FSoftObjectPath& DefinitionPath);

	void ForgetAssetsLike(const FAssetData& AssetData);
	void HandleFilesLoaded();
	void HandleAssetAdded(const FAssetData& AssetData);
	void HandleAssetRemoved(const FAssetData& AssetData);
	void HandleAssetRenamed(const FAssetData& AssetData, const FString& OldPath);
	void HandleAssetUpdated(const FAssetData& AssetData);
	static bool IsItemDefinition(const FAssetData& AssetData);

	/** All item definitions by path. */
	TMap<FSoftObjectPath, FRecord> Records;
	TMap<FSoftObjectPath, FSoftObjectPath> DefinitionBySource;
	TMap<FName, FSoftObjectPath> DefinitionById;

	/** Definitions that have been loaded, kept in memory because inventories refer to them all the time. */
	UPROPERTY(Transient)
	TMap<FSoftObjectPath, TObjectPtr<UQMItemDefinition>> LoadedDefinitions;

	UPROPERTY(Transient)
	TMap<TObjectPtr<UClass>, FQMAssetList> LoadedAssets;

	TSharedPtr<FStreamableHandle> PreloadHandle;
};
