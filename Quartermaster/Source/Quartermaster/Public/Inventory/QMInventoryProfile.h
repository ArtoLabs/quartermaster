// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Engine/DataAsset.h"
#include "Inventory/QMContainerTypes.h"
#include "QMInventoryProfile.generated.h"

/** A reusable inventory layout, for example "Small Chest" or "Player". Assign it to any number of inventory components. */
UCLASS(BlueprintType, meta = (DisplayName = "Quartermaster Inventory Profile"))
class QUARTERMASTER_API UQMInventoryProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UQMInventoryProfile();

	/** The containers of the inventory. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profile", meta = (ShowOnlyInnerProperties))
	FQMInventoryLayout Layout;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
