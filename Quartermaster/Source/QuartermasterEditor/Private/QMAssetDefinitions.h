// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "AssetDefinitionDefault.h"
#include "QMAssetDefinitions.generated.h"

/** Name, color and place in the menus of an asset type. */
UCLASS(Abstract)
class UAssetDefinition_QMAsset : public UAssetDefinitionDefault
{
	GENERATED_BODY()

public:
	virtual FText GetAssetDisplayName() const override { return Label; }
	virtual FLinearColor GetAssetColor() const override { return Color; }
	virtual TSoftClassPtr<UObject> GetAssetClass() const override { return AssetClass; }
	virtual TConstArrayView<FAssetCategoryPath> GetAssetCategories() const override;
	virtual FText GetAssetDescription(const FAssetData& AssetData) const override { return Description; }

protected:
	FText Label;
	FText Description;
	FLinearColor Color = FLinearColor::White;
	TSoftClassPtr<UObject> AssetClass;
};

UCLASS()
class UAssetDefinition_QMItem : public UAssetDefinition_QMAsset
{
	GENERATED_BODY()

public:
	UAssetDefinition_QMItem();
};

UCLASS()
class UAssetDefinition_QMInventoryProfile : public UAssetDefinition_QMAsset
{
	GENERATED_BODY()

public:
	UAssetDefinition_QMInventoryProfile();
};

UCLASS()
class UAssetDefinition_QMLootTable : public UAssetDefinition_QMAsset
{
	GENERATED_BODY()

public:
	UAssetDefinition_QMLootTable();
};

UCLASS()
class UAssetDefinition_QMRecipe : public UAssetDefinition_QMAsset
{
	GENERATED_BODY()

public:
	UAssetDefinition_QMRecipe();
};

UCLASS()
class UAssetDefinition_QMItemSet : public UAssetDefinition_QMAsset
{
	GENERATED_BODY()

public:
	UAssetDefinition_QMItemSet();
};

UCLASS()
class UAssetDefinition_QMUITheme : public UAssetDefinition_QMAsset
{
	GENERATED_BODY()

public:
	UAssetDefinition_QMUITheme();
};
