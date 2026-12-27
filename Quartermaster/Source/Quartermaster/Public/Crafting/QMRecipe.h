// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Engine/DataAsset.h"
#include "QMTypes.h"
#include "QMRecipe.generated.h"

class UQMItemCondition;
class UTexture2D;
struct FQMItemInstance;

/** Something a recipe needs. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMIngredient
{
	GENERATED_BODY()

	/** The required item. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ingredient")
	TObjectPtr<UQMItemDefinition> Item;

	/** Accepts any item with this tag instead of one particular item, for example any kind of wood. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ingredient")
	FGameplayTag AnyItemWithTag;

	/** Units needed each time the recipe is made. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ingredient", meta = (ClampMin = "1"))
	int32 Quantity = 1;

	/** The item only has to be there and is not used up, for example a hammer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ingredient")
	bool bIsTool = false;

	/** Durability a tool loses each time the recipe is made. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ingredient", meta = (ClampMin = "0", EditCondition = "bIsTool"))
	float ToolWear = 0.f;

	bool Accepts(const FQMItemInstance& Instance) const;

	/** Name for display, for example "Iron Ingot" or "Any Wood". */
	FText GetDisplayName() const;
};

/** Something a recipe produces. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMRecipeResult
{
	GENERATED_BODY()

	/** What is produced. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Result")
	TObjectPtr<UQMItemDefinition> Item;

	/** Units produced each time the recipe is made. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Result", meta = (ClampMin = "1"))
	int32 Quantity = 1;

	/** Probability that this result is produced. Use it for by-products. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Result", meta = (ClampMin = "0", ClampMax = "1"))
	float Chance = 1.f;
};

/** Turns items into other items. Crafting components find all recipes of the project by themselves. */
UCLASS(BlueprintType, meta = (DisplayName = "Quartermaster Recipe"))
class QUARTERMASTER_API UQMRecipe : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Uses the name of the first result if empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe")
	FText DisplayName;

	/** Additional information for players. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe", meta = (MultiLine = "true"))
	FText Description;

	/** Uses the icon of the first result if empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe")
	TSoftObjectPtr<UTexture2D> Icon;

	/** What is needed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe", meta = (TitleProperty = "Item"))
	TArray<FQMIngredient> Ingredients;

	/** What is produced. The first one is the main result. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe", meta = (TitleProperty = "Item"))
	TArray<FQMRecipeResult> Results;

	/** Seconds needed to make it once. 0 makes it immediately. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe", meta = (ClampMin = "0", Units = "s"))
	float CraftTime = 2.f;

	/** Kind of station that is needed, for example a forge. Leave empty for things that can be made by hand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category = "Recipe", meta = (Categories = "Quartermaster.Station"))
	FGameplayTag Station;

	/** Disable for recipes that have to be learned first, for example from a book. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe")
	bool bKnownFromStart = true;

	/** Conditions the crafting character must meet, such as a skill. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Instanced, Category = "Recipe")
	TArray<TObjectPtr<UQMItemCondition>> Requirements;

	/** Name shown to players. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Crafting")
	FText GetRecipeName() const;

	/** Icon of the recipe or of its first result. */
	TSoftObjectPtr<UTexture2D> GetRecipeIcon() const;

	/** The item shown in tooltips. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Crafting")
	UQMItemDefinition* GetMainResult() const;

	/** Name used to remember that a player has learned this recipe. */
	FName GetRecipeId() const { return GetFName(); }

	/** Loads all recipes of the project. */
	static TArray<UQMRecipe*> GetAllRecipes();

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
