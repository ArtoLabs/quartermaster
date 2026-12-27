// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "ActorFactories/ActorFactory.h"
#include "Factories/Factory.h"
#include "QMAssetFactories.generated.h"

/** Creates data assets from the Add menu of the Content Browser. */
UCLASS(Abstract)
class UQMAssetFactory : public UFactory
{
	GENERATED_BODY()

public:
	UQMAssetFactory();

	virtual UObject* FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn) override;
	virtual bool ShouldShowInNewMenu() const override { return true; }
	virtual FString GetDefaultNewAssetName() const override { return AssetName; }

protected:
	/** Suggested name of new assets. */
	FString AssetName;
};

UCLASS()
class UQMItemFactory : public UQMAssetFactory
{
	GENERATED_BODY()

public:
	UQMItemFactory();
	virtual UObject* FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn) override;
};

UCLASS()
class UQMInventoryProfileFactory : public UQMAssetFactory
{
	GENERATED_BODY()

public:
	UQMInventoryProfileFactory();
};

UCLASS()
class UQMLootTableFactory : public UQMAssetFactory
{
	GENERATED_BODY()

public:
	UQMLootTableFactory();
};

UCLASS()
class UQMRecipeFactory : public UQMAssetFactory
{
	GENERATED_BODY()

public:
	UQMRecipeFactory();
};

UCLASS()
class UQMItemSetFactory : public UQMAssetFactory
{
	GENERATED_BODY()

public:
	UQMItemSetFactory();
};

UCLASS()
class UQMUIThemeFactory : public UQMAssetFactory
{
	GENERATED_BODY()

public:
	UQMUIThemeFactory();
};

/** Places pickups when item definitions or loot tables are dragged into a level. */
UCLASS()
class UQMWorldItemActorFactory : public UActorFactory
{
	GENERATED_BODY()

public:
	UQMWorldItemActorFactory();

	virtual bool CanCreateActorFrom(const FAssetData& AssetData, FText& OutErrorMsg) override;
	virtual UClass* GetDefaultActorClass(const FAssetData& AssetData) override;
	virtual void PostSpawnActor(UObject* Asset, AActor* NewActor) override;
	virtual UObject* GetAssetFromActorInstance(AActor* ActorInstance) override;
	virtual FString GetDefaultActorLabel(UObject* Asset) const override;
};
