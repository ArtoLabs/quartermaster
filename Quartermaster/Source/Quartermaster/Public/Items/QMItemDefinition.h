// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Engine/DataAsset.h"
#include "Items/QMItemFragment.h"
#include "QMItemDefinition.generated.h"

class AQMWorldItem;
class UQMItemEffect;
class USoundBase;
class UStaticMesh;
class UTexture2D;
struct FQMRarity;

/** When an item becomes bound to the player who has it. Bound items cannot be traded, sold or picked up by others. */
UENUM(BlueprintType)
enum class EQMBindRule : uint8
{
	/** Everybody can have it. */
	Never,
	/** Belongs to whoever picks it up, buys it or makes it. */
	OnPickup,
	/** Belongs to the first player who equips it. */
	OnEquip
};

/** What appears in the world when the item is dropped. */
UENUM(BlueprintType)
enum class EQMDropMode : uint8
{
	/** The original actor if the item was marked from an actor Blueprint, otherwise a pickup that shows the item's mesh. */
	Automatic,
	/** Always a pickup that shows the item's mesh. */
	Pickup,
	/** Always the actor class set in World Actor Class. */
	Actor
};

/** The cells an item covers in a grid, for one particular rotation. */
struct QUARTERMASTER_API FQMFootprint
{
	FIntPoint Size = FIntPoint(1, 1);

	/** Row by row, true where the item covers a cell. Empty if the whole rectangle is covered. */
	TArray<bool, TInlineAllocator<16>> Cells;

	bool Covers(int32 X, int32 Y) const { return Cells.Num() == 0 || Cells[Y * Size.X + X]; }
	int32 GetCellCount() const;
	FQMFootprint RotatedClockwise() const;
};

/**
 * Describes one type of item. Creating an item definition for an asset is what marks that asset as inventory-compatible:
 * right-click any asset in the Content Browser and choose "Mark as Inventory Item". Assets without a definition cannot
 * be picked up or stored.
 */
UCLASS(BlueprintType, meta = (DisplayName = "Quartermaster Item"))
class QUARTERMASTER_API UQMItemDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// ------------------------------------------------------------------------------------------------------------ Mark

	/** Turns the mark off without deleting any settings. While disabled, the item cannot be picked up or added to inventories. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category = "Inventory Item")
	bool bInventoryCompatible = true;

	/**
	 * The assets this item stands for: meshes, actor Blueprints, textures or anything else. Every actor in the world that is
	 * made from one of them can be picked up as this item.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category = "Inventory Item")
	TArray<TSoftObjectPtr<UObject>> SourceAssets;

	/** Blueprints derived from a marked Blueprint count as marked too, unless they have an item of their own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category = "Inventory Item")
	bool bIncludeChildBlueprints = true;

	/** Identifies the item in save games. Never change it once players have saves. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category = "Inventory Item")
	FName ItemId;

	// ------------------------------------------------------------------------------------------------------ Presentation

	/** Name shown to players. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category = "Presentation")
	FText DisplayName;

	/** Text in the tooltip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation", meta = (MultiLine = "true"))
	FText Description;

	/** Picture shown in inventories. Its proportions should match the grid size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Decides about symbols, filters and the order when sorting. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category = "Presentation", meta = (Categories = "Quartermaster.Category"))
	FGameplayTag Category;

	/** Decides about the color, and multiplies the value. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category = "Presentation", meta = (Categories = "Quartermaster.Rarity"))
	FGameplayTag Rarity;

	/** Additional tags for filters, recipes and your own logic. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	FGameplayTagContainer Tags;

	// -------------------------------------------------------------------------------------------------- Stacking and size

	/** How many units fit into one stack. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category = "Stacking and Size", meta = (ClampMin = "1"))
	int32 MaxStackSize = 1;

	/** How many units one inventory may hold in total. 0 means unlimited. Use 1 for unique items. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stacking and Size", meta = (ClampMin = "0"))
	int32 MaxCarried = 0;

	/** Weight of one unit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category = "Stacking and Size", meta = (ClampMin = "0", Units = "kg"))
	float Weight = 0.f;

	/** Volume of one unit in liters. Only matters for containers that limit volume. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stacking and Size", meta = (ClampMin = "0"))
	float Volume = 0.f;

	/** Width and height in grid cells. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stacking and Size", meta = (ClampMin = "1", ClampMax = "20"))
	FIntPoint GridSize = FIntPoint(1, 1);

	/**
	 * Optional irregular outline for grids, one text row per grid row. '#' marks a covered cell, anything else is free.
	 * For example "##" and "#." describe an L shape. Leave empty to cover the whole grid size.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stacking and Size")
	TArray<FString> GridShape;

	/** Players can turn the item in grids. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stacking and Size")
	bool bCanRotate = true;

	// ----------------------------------------------------------------------------------------------------- Economy and rules

	/** Value of one unit in the smallest currency denomination. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category = "Economy and Rules", meta = (ClampMin = "0"))
	int32 BaseValue = 0;

	/** Players can drop it into the world. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy and Rules")
	bool bCanDrop = true;

	/** Players can offer it to other players. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy and Rules")
	bool bCanTrade = true;

	/** Vendors buy it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy and Rules")
	bool bCanSell = true;

	/** Players can destroy it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy and Rules")
	bool bCanDestroy = true;

	/** When the item is tied to a player. Nobody else can take it from then on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy and Rules")
	EQMBindRule Binding = EQMBindRule::Never;

	// --------------------------------------------------------------------------------------------------------------- World

	/** What appears in the world when the item is dropped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	EQMDropMode DropMode = EQMDropMode::Automatic;

	/** Mesh of the pickup, filled in when a mesh or an actor with a mesh is marked. A generic parcel is shown if it is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (AllowedClasses = "/Script/Engine.StaticMesh,/Script/Engine.SkeletalMesh"))
	TSoftObjectPtr<UObject> WorldMesh;

	/** Actor to spawn when the item is dropped, filled in when an actor Blueprint is marked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	TSoftClassPtr<AActor> WorldActorClass;

	/** Size of the mesh or the actor in the world. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	FVector WorldScale = FVector::OneVector;

	/** Collected by walking near it, without pressing a key. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	bool bAutoPickup = false;

	/** Seconds until a dropped item disappears. 0 uses the project setting, negative values keep it forever. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	float DespawnTime = 0.f;

	/** Uses the sound of the project settings if empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	TSoftObjectPtr<USoundBase> PickupSound;

	/** Uses the sound of the project settings if empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	TSoftObjectPtr<USoundBase> DropSound;

	// ----------------------------------------------------------------------------------------------------------- Fragments

	/** Everything the item can do beyond being stored: equip, use, break, spoil, hold other items, and more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Instanced, Category = "Fragments")
	TArray<TObjectPtr<UQMItemFragment>> Fragments;

	// ----------------------------------------------------------------------------------------------------------- Functions

	/** Returns the first fragment of the given type, or null. */
	template <typename FragmentType>
	const FragmentType* FindFragment() const
	{
		for (const TObjectPtr<UQMItemFragment>& Fragment : Fragments)
		{
			if (const FragmentType* Typed = Cast<FragmentType>(Fragment.Get()))
			{
				return Typed;
			}
		}
		return nullptr;
	}

	/** The settings of a fragment, or None if the item does not have it. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Item", meta = (DisplayName = "Find Fragment", DeterminesOutputType = "FragmentClass"))
	const UQMItemFragment* K2_FindFragment(TSubclassOf<UQMItemFragment> FragmentClass) const;

	/** Maximum stack size, taking into account that items with individual data never stack. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Item")
	int32 GetMaxStackSize() const;

	/** The item's tags together with its category and rarity. */
	const FGameplayTagContainer& GetAllTags() const;

	/** Name, color and order of the item's rarity. */
	const FQMRarity& GetRarityInfo() const;

	/** The color of the rarity in the project settings. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Item")
	FLinearColor GetRarityColor() const;

	/** The stable id used in save games. Falls back to the asset name. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Item")
	FName GetItemId() const;

	/** Covered grid cells after rotating the item clockwise by the given number of quarter turns. */
	FQMFootprint GetFootprint(uint8 Rotation = 0) const;

	/** Number of different orientations worth trying when looking for space: 1, 2 or 4. */
	int32 GetRotationCount() const;

	/** Creates a new copy of the item with freshly initialized state. */
	FQMItemInstance CreateInstance(int32 Quantity, int32 Level, FRandomStream& Random) const;

	/** Actor class to spawn when the item is dropped, or null if a generic pickup should be used. */
	TSoftClassPtr<AActor> GetDropActorClass() const;

	/** Call this after changing properties of a definition from code, so that derived data is rebuilt. */
	void InvalidateCaches() const;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
	virtual void PostLoad() override;

	/** Items that were registered at runtime can be sent over the network like assets, because all machines give them the same path. */
	virtual bool IsNameStableForNetworking() const override { return bRegisteredAtRuntime || Super::IsNameStableForNetworking(); }
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostDuplicate(bool bDuplicateForPIE) override;
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	static const FPrimaryAssetType PrimaryAssetType;

private:
	friend class UQMItemRegistry;

	mutable FGameplayTagContainer CachedTags;
	mutable int32 CachedMaxStack = 0;
	mutable bool bTagsCached = false;
	bool bRegisteredAtRuntime = false;
};
