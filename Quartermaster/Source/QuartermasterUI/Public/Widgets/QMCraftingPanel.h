// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMWidget.h"
#include "QMCraftingPanel.generated.h"

class UQMBar;
class UQMButton;
class UQMCraftingComponent;
class UQMItemList;
class UQMRecipe;
class UQMTextField;
class UTextBlock;
class UVerticalBox;

/** The recipes of a crafting station or of the character, what they need, and the orders that are being worked on. */
UCLASS(meta = (DisplayName = "Quartermaster Crafting Panel"))
class QUARTERMASTERUI_API UQMCraftingPanel : public UQMWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetCrafting(UQMCraftingComponent* NewCrafting);

	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMCraftingComponent* GetCrafting() const { return Crafting; }

	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SelectRecipe(UQMRecipe* Recipe);

	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMRecipe* GetSelectedRecipe() const { return SelectedRecipe; }

	virtual UQMWidget* GetFirstView() const override;

protected:
	virtual void BuildTree() override;
	virtual void HandleTreeReady() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMTextField> SearchField;

	/** Hides recipes that are not possible at the moment. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMButton> PossibleOnlyButton;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMItemList> RecipeList;

	/** Filled with the details of the selected recipe. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> DetailBox;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMButton> LessButton;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> AmountText;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMButton> MoreButton;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMButton> MaximumButton;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMButton> CraftButton;

	/** Filled with the orders. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> QueueBox;

private:
	UFUNCTION()
	void HandleQueueChanged(UQMCraftingComponent* ChangedCrafting);

	UFUNCTION()
	void HandleInventoryChanged(UQMInventoryComponent* ChangedInventory);

	UFUNCTION()
	void HandleRecipeLearned(UQMInventoryComponent* ChangedInventory, UQMRecipe* Recipe);

	void Bind(bool bBind);
	void CollectRecipes();
	void RefreshRecipes();
	void RefreshDetails();
	void RefreshQueue();
	void SetAmount(int32 NewAmount);
	void Craft();

	UPROPERTY(Transient)
	TObjectPtr<UQMCraftingComponent> Crafting;

	UPROPERTY(Transient)
	TObjectPtr<UQMInventoryComponent> Crafter;

	/** Everything this station offers. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UQMRecipe>> Recipes;

	/** The recipes in the list, after searching and filtering. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UQMRecipe>> ShownRecipes;

	UPROPERTY(Transient)
	TObjectPtr<UQMRecipe> SelectedRecipe;

	/** Progress bars of the orders. */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UQMBar>> JobBars;

	FString SearchText;
	int32 Amount = 1;
	int32 MaxAmount = 0;
	bool bPossibleOnly = false;
	bool bDirty = true;
	bool bQueueDirty = true;
	/** Containers nearby can change without anybody telling us. */
	float TimeSinceRefresh = 0.f;
};
