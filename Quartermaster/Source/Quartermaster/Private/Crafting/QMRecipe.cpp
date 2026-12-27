// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Crafting/QMRecipe.h"

#include "Items/QMItemDefinition.h"
#include "Items/QMItemInstance.h"
#include "Items/QMItemRegistry.h"
#include "Misc/DataValidation.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

bool FQMIngredient::Accepts(const FQMItemInstance& Instance) const
{
	if (!Instance.Definition)
	{
		return false;
	}
	return Item ? Instance.Definition == Item : (AnyItemWithTag.IsValid() && Instance.GetAllTags().HasTag(AnyItemWithTag));
}

FText FQMIngredient::GetDisplayName() const
{
	if (Item)
	{
		return Item->DisplayName;
	}
	FString Name = AnyItemWithTag.ToString();
	int32 LastDot = INDEX_NONE;
	if (Name.FindLastChar(TEXT('.'), LastDot))
	{
		Name.RightChopInline(LastDot + 1);
	}
	return FText::Format(LOCTEXT("AnyIngredient", "Any {0}"), FText::FromString(FName::NameToDisplayString(Name, false)));
}

FText UQMRecipe::GetRecipeName() const
{
	const UQMItemDefinition* Result = GetMainResult();
	return DisplayName.IsEmpty() && Result ? Result->DisplayName : DisplayName;
}

TSoftObjectPtr<UTexture2D> UQMRecipe::GetRecipeIcon() const
{
	const UQMItemDefinition* Result = GetMainResult();
	return Icon.IsNull() && Result ? Result->Icon : Icon;
}

UQMItemDefinition* UQMRecipe::GetMainResult() const
{
	return Results.Num() > 0 ? ToRawPtr(Results[0].Item) : nullptr;
}

TArray<UQMRecipe*> UQMRecipe::GetAllRecipes()
{
	TArray<UQMRecipe*> Recipes;
	if (UQMItemRegistry* Registry = UQMItemRegistry::Get())
	{
		for (const TObjectPtr<UObject>& Asset : Registry->GetAllAssets(StaticClass()))
		{
			if (UQMRecipe* Recipe = Cast<UQMRecipe>(Asset))
			{
				Recipes.Add(Recipe);
			}
		}
	}
	return Recipes;
}

FPrimaryAssetId UQMRecipe::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("QuartermasterRecipe"), GetFName());
}

#if WITH_EDITOR
EDataValidationResult UQMRecipe::IsDataValid(FDataValidationContext& Context) const
{
	for (const FQMIngredient& Ingredient : Ingredients)
	{
		if (!Ingredient.Item && !Ingredient.AnyItemWithTag.IsValid())
		{
			Context.AddError(LOCTEXT("RecipeEmptyIngredient", "An ingredient has neither an item nor a tag."));
		}
	}
	if (Results.Num() == 0)
	{
		Context.AddError(LOCTEXT("RecipeNoResult", "The recipe does not produce anything."));
	}
	for (const FQMRecipeResult& Result : Results)
	{
		if (!Result.Item)
		{
			Context.AddError(LOCTEXT("RecipeEmptyResult", "A result has no item."));
		}
	}
	if (bKnownFromStart == false && Station.IsValid() == false && Ingredients.Num() == 0)
	{
		Context.AddWarning(LOCTEXT("RecipeFree", "The recipe needs no ingredients."));
	}
	Super::IsDataValid(Context);
	return Context.GetNumErrors() > 0 ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
}
#endif

#undef LOCTEXT_NAMESPACE
