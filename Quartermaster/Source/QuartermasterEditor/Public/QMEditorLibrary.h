// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "QMEditorLibrary.generated.h"

class AActor;
class UBlueprint;
class UQMInventoryComponent;
class UQMItemDefinition;
class UStaticMesh;
struct FAssetData;

/** What the editor menus of Quartermaster do, for your own editor tools and scripts in Blueprint and Python. */
UCLASS()
class QUARTERMASTEREDITOR_API UQMEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// ------------------------------------------------------------------------------------------------------ Marking assets

	/**
	 * Marks an asset as an inventory item, like "Mark as Inventory Item" in the Content Browser. Creates an item definition
	 * with a name, an icon and estimated properties. If the asset has been marked before, its item definition is used again.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Editor")
	static UQMItemDefinition* MarkAsItem(UObject* Asset);

	/**
	 * Takes the mark away, so that the asset can no longer be picked up or stored. The item definition keeps its settings
	 * and is used again if the asset is marked once more. Returns false if the asset was not marked.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Editor")
	static bool RemoveItemMark(UObject* Asset);

	/** The item definition of a marked asset, or null. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Editor")
	static UQMItemDefinition* GetItemOfMarkedAsset(UObject* Asset);

	/** False for assets that cannot become items, such as levels. */
	static bool CanBeMarked(const FAssetData& Asset);

	/** The asset that has to be marked so that an actor can be picked up: its Blueprint or its mesh. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Editor")
	static UObject* GetMarkableAssetOfActor(const AActor* Actor);

	// ----------------------------------------------------------------------------------------------------- Item definitions

	/** Renders the icon of an item from its mesh or actor. Returns false if it has neither. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Editor")
	static bool RenderItemIcon(UQMItemDefinition* Item);

	/** Estimates weight, volume and grid size from the marked asset, and the category from its name if none is set. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Editor")
	static void EstimateItemProperties(UQMItemDefinition* Item);

	/** Leaves out the grid cells in which the icon is empty. Returns false if there are none. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Editor")
	static bool OutlineItemFromIcon(UQMItemDefinition* Item);

	/** Writes all items of the project into a table that spreadsheet programs can open. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Editor")
	static bool ExportItemTable(const FString& Filename);

	/**
	 * Reads such a table and changes the items with the ids in the first column. Unknown ids become new items. Columns can be
	 * left out. Returns the number of items that were changed or created, or -1 if the file cannot be read.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Editor")
	static int32 ImportItemTable(const FString& Filename);

	// -------------------------------------------------------------------------------------------------------------- Storage

	/** Gives an actor in the level an inventory. Returns the one it has if there is one already. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Editor")
	static UQMInventoryComponent* AddInventoryToActor(AActor* Actor);

	/** Gives an actor Blueprint an inventory. Returns false if it has one already. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Editor")
	static bool AddInventoryToBlueprint(UBlueprint* Blueprint);

	/** Creates an actor Blueprint with a mesh and an inventory next to the mesh. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Editor")
	static UBlueprint* CreateStorageBlueprint(UObject* Mesh);

	// ------------------------------------------------------------------------------------------------------------ Collision

	/**
	 * Players only find what has collision. Returns the static meshes that keep a mesh, an actor Blueprint or an actor from
	 * being found, because none of its parts has any.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Editor")
	static TArray<UStaticMesh*> GetMeshesWithoutCollision(UObject* AssetOrActor);

	/** Surrounds a static mesh with a simple collision hull, unless it has collision already. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Editor")
	static bool AddCollision(UStaticMesh* Mesh);
};
