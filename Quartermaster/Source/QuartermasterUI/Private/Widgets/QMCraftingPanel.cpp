// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMCraftingPanel.h"

#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Crafting/QMCraftingComponent.h"
#include "Crafting/QMRecipe.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemCondition.h"
#include "Items/QMItemDefinition.h"
#include "QMUITheme.h"
#include "Widgets/QMBar.h"
#include "Widgets/QMButton.h"
#include "Widgets/QMItemList.h"
#include "Widgets/QMTextField.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

void UQMCraftingPanel::BuildTree()
{
	UVerticalBox* Box = Make<UVerticalBox>();
	TitleText = MakeText(FText::GetEmpty(), EQMTextStyle::Title);
	Add(Box, TitleText);

	UHorizontalBox* Tools = Make<UHorizontalBox>();
	SearchField = Make<UQMTextField>();
	Add(Tools, SearchField, 1.f);
	PossibleOnlyButton = Make<UQMButton>();
	Add(Tools, PossibleOnlyButton, 0.f, FMargin(8.f, 0.f, 0.f, 0.f));
	Add(Box, Tools, 0.f, FMargin(0.f, 16.f, 0.f, 0.f));

	UScrollBox* ScrollBox = MakeScrollBox();
	RecipeList = Make<UQMItemList>();
	ScrollBox->AddChild(RecipeList);
	Add(Box, ScrollBox, 1.f, FMargin(0.f, 12.f, 0.f, 0.f));

	Add(Box, MakeLine(), 0.f, FMargin(0.f, 10.f));
	DetailBox = Make<UVerticalBox>();
	Add(Box, DetailBox);
	UHorizontalBox* Controls = Make<UHorizontalBox>();
	LessButton = Make<UQMButton>();
	Add(Controls, LessButton);
	AmountText = MakeText(FText::GetEmpty(), EQMTextStyle::Heading);
	AmountText->SetMinDesiredWidth(36.f);
	AmountText->SetJustification(ETextJustify::Center);
	Add(Controls, AmountText);
	MoreButton = Make<UQMButton>();
	Add(Controls, MoreButton);
	MaximumButton = Make<UQMButton>();
	Add(Controls, MaximumButton, 0.f, FMargin(6.f, 0.f, 0.f, 0.f));
	Add(Controls, MakeGap(1.f, 1.f), 1.f);
	CraftButton = Make<UQMButton>();
	Add(Controls, CraftButton);
	Add(Box, Controls, 0.f, FMargin(0.f, 10.f, 0.f, 0.f));

	QueueBox = Make<UVerticalBox>();
	Add(Box, QueueBox);
	WidgetTree->RootWidget = MakePanel(Box);
}

void UQMCraftingPanel::HandleTreeReady()
{
	if (SearchField)
	{
		SearchField->Setup(LOCTEXT("Search", "Search"), EQMUIIcon::Search, 60);
		SearchField->OnEdited.BindWeakLambda(this, [this](const FString& Text)
		{
			SearchText = Text;
			bDirty = true;
		});
	}
	if (PossibleOnlyButton)
	{
		PossibleOnlyButton->Setup(LOCTEXT("PossibleOnly", "Possible"), EQMUIIcon::Check, EQMButtonStyle::Quiet);
		PossibleOnlyButton->HelpText = LOCTEXT("PossibleOnlyHelp", "Only shows what you have the materials for");
		PossibleOnlyButton->OnPressed.AddWeakLambda(this, [this]()
		{
			bPossibleOnly = !bPossibleOnly;
			PossibleOnlyButton->SetSelected(bPossibleOnly);
			bDirty = true;
		});
	}
	if (RecipeList)
	{
		const auto Select = [this](int32 Cell)
		{
			SelectRecipe(ShownRecipes.IsValidIndex(Cell) ? ToRawPtr(ShownRecipes[Cell]) : nullptr);
			return true;
		};
		RecipeList->SetEmptyText(LOCTEXT("NoRecipes", "No recipes"));
		RecipeList->OnCellClicked.BindWeakLambda(this, Select);
		RecipeList->OnCellAccepted.BindWeakLambda(this, [this, Select](int32 Cell)
		{
			// The first time selects the recipe, the second time makes it.
			const bool bAgain = ShownRecipes.IsValidIndex(Cell) && ShownRecipes[Cell] == SelectedRecipe;
			Select(Cell);
			if (bAgain)
			{
				Craft();
			}
			return true;
		});
	}
	const auto SetUpButton = [this](UQMButton* Button, const FText& Label, EQMUIIcon Icon, EQMButtonStyle Style, TFunction<void()> Action)
	{
		if (Button)
		{
			Button->Setup(Label, Icon, Style);
			Button->OnPressed.AddWeakLambda(this, MoveTemp(Action));
		}
	};
	SetUpButton(LessButton, FText::GetEmpty(), EQMUIIcon::Minus, EQMButtonStyle::Quiet, [this]() { SetAmount(Amount - 1); });
	SetUpButton(MoreButton, FText::GetEmpty(), EQMUIIcon::Plus, EQMButtonStyle::Quiet, [this]() { SetAmount(Amount + 1); });
	SetUpButton(MaximumButton, LOCTEXT("Maximum", "Max"), EQMUIIcon::None, EQMButtonStyle::Quiet, [this]() { SetAmount(MaxAmount); });
	SetUpButton(CraftButton, LOCTEXT("Craft", "Craft"), EQMUIIcon::Hammer, EQMButtonStyle::Primary, [this]() { Craft(); });
}

void UQMCraftingPanel::Bind(bool bBind)
{
	if (IsValid(Crafting))
	{
		Crafting->OnQueueChanged.RemoveDynamic(this, &UQMCraftingPanel::HandleQueueChanged);
	}
	if (IsValid(Crafter))
	{
		Crafter->OnInventoryChanged.RemoveDynamic(this, &UQMCraftingPanel::HandleInventoryChanged);
		Crafter->OnRecipeLearned.RemoveDynamic(this, &UQMCraftingPanel::HandleRecipeLearned);
	}
	if (bBind)
	{
		Crafter = GetPlayerInventory();
		if (IsValid(Crafting))
		{
			Crafting->OnQueueChanged.AddDynamic(this, &UQMCraftingPanel::HandleQueueChanged);
		}
		if (IsValid(Crafter))
		{
			Crafter->OnInventoryChanged.AddDynamic(this, &UQMCraftingPanel::HandleInventoryChanged);
			Crafter->OnRecipeLearned.AddDynamic(this, &UQMCraftingPanel::HandleRecipeLearned);
		}
	}
}

void UQMCraftingPanel::SetCrafting(UQMCraftingComponent* NewCrafting)
{
	EnsureTree();
	Bind(false);
	Crafting = NewCrafting;
	SelectedRecipe = nullptr;
	Bind(true);
	CollectRecipes();
	RefreshRecipes();
	RefreshQueue();
}

void UQMCraftingPanel::NativeDestruct()
{
	Bind(false);
	Super::NativeDestruct();
}

void UQMCraftingPanel::HandleQueueChanged(UQMCraftingComponent* ChangedCrafting)
{
	bQueueDirty = true;
	bDirty = true;
}

void UQMCraftingPanel::HandleInventoryChanged(UQMInventoryComponent* ChangedInventory)
{
	bDirty = true;
}

void UQMCraftingPanel::HandleRecipeLearned(UQMInventoryComponent* ChangedInventory, UQMRecipe* Recipe)
{
	CollectRecipes();
	bDirty = true;
}

void UQMCraftingPanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!IsValid(Crafting) || !IsValid(Crafter))
	{
		return;
	}
	TimeSinceRefresh += InDeltaTime;
	if (bDirty || (Crafting->bUseNearbyContainers && TimeSinceRefresh > 1.f))
	{
		RefreshRecipes();
	}
	if (bQueueDirty)
	{
		RefreshQueue();
	}
	for (const TPair<int32, TObjectPtr<UQMBar>>& Job : JobBars)
	{
		Job.Value->SetFraction(Crafting->GetJobProgress(Job.Key), GetTheme()->Accent);
	}
}

// ---------------------------------------------------------------------------------------------------------------- Recipes

void UQMCraftingPanel::CollectRecipes()
{
	Recipes.Reset();
	if (IsValid(Crafting) && IsValid(Crafter))
	{
		SetText(TitleText, Crafting->GetStationName());
		for (UQMRecipe* Recipe : Crafting->GetRecipes(Crafter))
		{
			Recipes.Add(Recipe);
		}
	}
	const auto GetCategory = [](const UQMRecipe& Recipe) { return Recipe.GetMainResult() ? Recipe.GetMainResult()->Category.ToString() : FString(); };
	Recipes.Sort([&GetCategory](const UQMRecipe& A, const UQMRecipe& B)
	{
		const FString CategoryA = GetCategory(A);
		const FString CategoryB = GetCategory(B);
		return CategoryA != CategoryB ? CategoryA < CategoryB : A.GetRecipeName().CompareTo(B.GetRecipeName()) < 0;
	});
}

void UQMCraftingPanel::RefreshRecipes()
{
	bDirty = false;
	TimeSinceRefresh = 0.f;
	if (!IsValid(Crafting) || !IsValid(Crafter) || !RecipeList)
	{
		return;
	}
	const UQMUITheme& Theme = *GetTheme();
	ShownRecipes.Reset();
	TArray<FQMListItem> Items;
	for (UQMRecipe* Recipe : Recipes)
	{
		if (!FQMItemFilter::MatchesText(SearchText, Recipe->GetRecipeName().ToString()))
		{
			continue;
		}
		const int32 Possible = Crafting->GetMaxCraftable(Recipe, Crafter);
		if (bPossibleOnly && Possible == 0)
		{
			continue;
		}
		ShownRecipes.Add(Recipe);
		FQMListItem& ListItem = Items.AddDefaulted_GetRef();
		ListItem.Item.Item.Definition = Recipe->GetMainResult();
		ListItem.Item.Item.Quantity = 1;
		ListItem.Label = Recipe->GetRecipeName();
		ListItem.Icon = Recipe->GetRecipeIcon();
		ListItem.Detail = Possible > 0 ? FText::Format(LOCTEXT("PossibleCount", "\u00d7{0}"), Possible) : FText::GetEmpty();
		ListItem.DetailColor = Theme.MutedText;
		ListItem.bAvailable = Possible > 0;
	}
	RecipeList->SetItems(Items);
	if (!ShownRecipes.Contains(SelectedRecipe))
	{
		SelectedRecipe = ShownRecipes.Num() > 0 ? ToRawPtr(ShownRecipes[0]) : nullptr;
		Amount = 1;
	}
	RecipeList->SetSelectedItem(ShownRecipes.IndexOfByKey(SelectedRecipe));
	RefreshDetails();
}

void UQMCraftingPanel::SelectRecipe(UQMRecipe* Recipe)
{
	if (Recipe && Recipe != SelectedRecipe)
	{
		SelectedRecipe = Recipe;
		Amount = 1;
		if (RecipeList)
		{
			RecipeList->SetSelectedItem(ShownRecipes.IndexOfByKey(SelectedRecipe));
		}
		RefreshDetails();
	}
}

void UQMCraftingPanel::SetAmount(int32 NewAmount)
{
	Amount = FMath::Clamp(NewAmount, 1, FMath::Max(1, MaxAmount));
	RefreshDetails();
}

void UQMCraftingPanel::RefreshDetails()
{
	if (!DetailBox)
	{
		return;
	}
	DetailBox->ClearChildren();
	const bool bAny = IsValid(SelectedRecipe) && IsValid(Crafting) && IsValid(Crafter);
	SetShown(CraftButton, bAny, ESlateVisibility::Visible);
	if (!bAny)
	{
		return;
	}
	const UQMUITheme& Theme = *GetTheme();
	MaxAmount = Crafting->GetMaxCraftable(SelectedRecipe, Crafter);
	Amount = FMath::Clamp(Amount, 1, FMath::Max(1, MaxAmount));

	UHorizontalBox* Header = Make<UHorizontalBox>();
	const FQMRecipeResult* Main = SelectedRecipe->Results.Num() > 0 ? &SelectedRecipe->Results[0] : nullptr;
	const int32 Made = Main ? Main->Quantity * Amount : 0;
	Add(Header, MakeText(Made > 1 ? FText::Format(LOCTEXT("RecipeTitle", "{0}  \u00d7{1}"), SelectedRecipe->GetRecipeName(), Made) : SelectedRecipe->GetRecipeName(), EQMTextStyle::Heading), 1.f);
	if (SelectedRecipe->CraftTime > 0.f)
	{
		Add(Header, MakeIcon(EQMUIIcon::Clock, 14.f, Theme.MutedText), 0.f, FMargin(0.f, 0.f, 5.f, 0.f));
		Add(Header, MakeText(QMUIText::GetDuration(SelectedRecipe->CraftTime * Amount / FMath::Max(0.01f, Crafting->SpeedMultiplier)), EQMTextStyle::Small, true));
	}
	Add(DetailBox, Header, 0.f, FMargin(0.f, 0.f, 0.f, 4.f));
	if (!SelectedRecipe->Description.IsEmpty())
	{
		UTextBlock* Description = MakeText(SelectedRecipe->Description, EQMTextStyle::Small, true);
		Description->SetAutoWrapText(true);
		Add(DetailBox, Description, 0.f, FMargin(0.f, 0.f, 0.f, 4.f));
	}

	const TArray<FQMIngredientStatus> Status = Crafting->GetIngredientStatus(SelectedRecipe, Crafter, Amount);
	for (int32 Index = 0; Index < SelectedRecipe->Ingredients.Num() && Index < Status.Num(); ++Index)
	{
		const FQMIngredient& Ingredient = SelectedRecipe->Ingredients[Index];
		const bool bEnough = Status[Index].Available >= Status[Index].Required;
		UHorizontalBox* Row = Make<UHorizontalBox>();
		Add(Row, MakeIcon(bEnough ? EQMUIIcon::Check : EQMUIIcon::Close, 13.f, bEnough ? Theme.Positive : Theme.Negative), 0.f, FMargin(0.f, 0.f, 7.f, 0.f));
		Add(Row, MakeText(Ingredient.bIsTool ? FText::Format(LOCTEXT("ToolIngredient", "{0} (tool)"), Ingredient.GetDisplayName()) : Ingredient.GetDisplayName(), EQMTextStyle::Body), 1.f);
		Add(Row, MakeText(FText::Format(LOCTEXT("IngredientCount", "{0} / {1}"), QMUIText::GetQuantity(Status[Index].Available), Status[Index].Required), EQMTextStyle::Body, bEnough ? Theme.MutedText : Theme.Negative));
		Add(DetailBox, Row, 0.f, FMargin(0.f, 1.f));
	}
	for (int32 Index = 1; Index < SelectedRecipe->Results.Num(); ++Index)
	{
		const FQMRecipeResult& Result = SelectedRecipe->Results[Index];
		if (Result.Item)
		{
			const FText Chance = Result.Chance < 1.f ? FText::Format(LOCTEXT("ByProductChance", " ({0})"), FText::AsPercent(Result.Chance)) : FText::GetEmpty();
			Add(DetailBox, MakeText(FText::Format(LOCTEXT("ByProduct", "Also makes {0} \u00d7{1}{2}"), Result.Item->DisplayName, Result.Quantity * Amount, Chance), EQMTextStyle::Small, true), 0.f, FMargin(0.f, 2.f));
		}
	}

	// What else is missing, such as a skill, or a place in the queue.
	const FQMOperationResult CanCraft = Crafting->CanCraft(SelectedRecipe, Crafter, Amount);
	if (!CanCraft.Succeeded() && CanCraft.Code != EQMResult::NotEnoughItems)
	{
		UTextBlock* Reason = MakeText(CanCraft.Detail.IsEmpty() ? QMText::GetResultText(CanCraft.Code) : CanCraft.Detail, EQMTextStyle::Small, Theme.Negative);
		Reason->SetAutoWrapText(true);
		Add(DetailBox, Reason, 0.f, FMargin(0.f, 3.f, 0.f, 0.f));
	}
	SetText(AmountText, FText::AsNumber(Amount));
	const auto Enable = [](UQMButton* Button, bool bEnabled)
	{
		if (Button)
		{
			Button->SetIsEnabled(bEnabled);
		}
	};
	Enable(LessButton, Amount > 1);
	Enable(MoreButton, Amount < MaxAmount);
	Enable(MaximumButton, Amount < MaxAmount);
	Enable(CraftButton, CanCraft.Succeeded());
}

void UQMCraftingPanel::Craft()
{
	if (IsValid(SelectedRecipe) && IsValid(Crafting) && IsValid(Crafter))
	{
		Crafter->RequestCraft(Crafting, SelectedRecipe, Amount);
	}
}

// ------------------------------------------------------------------------------------------------------------------ Orders

void UQMCraftingPanel::RefreshQueue()
{
	bQueueDirty = false;
	if (!QueueBox || !IsValid(Crafting))
	{
		return;
	}
	QueueBox->ClearChildren();
	JobBars.Reset();
	const TArray<FQMCraftingJob>& Jobs = Crafting->GetJobs();
	if (Jobs.Num() == 0)
	{
		return;
	}
	Add(QueueBox, MakeLine(), 0.f, FMargin(0.f, 10.f, 0.f, 6.f));
	constexpr int32 MaxShown = 4;
	for (int32 Index = 0; Index < FMath::Min(Jobs.Num(), MaxShown); ++Index)
	{
		const FQMCraftingJob& Job = Jobs[Index];
		if (!Job.Recipe)
		{
			continue;
		}
		UHorizontalBox* Row = Make<UHorizontalBox>();
		UVerticalBox* Column = Make<UVerticalBox>();
		const FText Name = Job.Remaining > 1 ? FText::Format(LOCTEXT("JobName", "{0}  \u00d7{1}"), Job.Recipe->GetRecipeName(), Job.Remaining) : Job.Recipe->GetRecipeName();
		Add(Column, MakeText(Name, EQMTextStyle::Body, Index > 0));
		if (Index == 0)
		{
			UQMBar* Bar = Make<UQMBar>();
			Add(Column, Bar, 0.f, FMargin(0.f, 3.f, 0.f, 0.f));
			JobBars.Add(Job.JobId, Bar);
		}
		Add(Row, Column, 1.f);
		if (Job.Crafter == Crafter)
		{
			UQMButton* Cancel = MakeButton(FText::GetEmpty(), EQMUIIcon::Close, FSimpleDelegate::CreateWeakLambda(this, [this, JobId = Job.JobId]()
			{
				if (IsValid(Crafter) && IsValid(Crafting))
				{
					Crafter->RequestCancelCraft(Crafting, JobId);
				}
			}), EQMButtonStyle::Quiet);
			Cancel->HelpText = LOCTEXT("CancelJob", "Cancel and get the materials back");
			Cancel->SetContentPadding(FMargin(5.f, 3.f));
			Add(Row, Cancel, 0.f, FMargin(8.f, 0.f, 0.f, 0.f));
		}
		Add(QueueBox, Row, 0.f, FMargin(0.f, 2.f));
	}
	if (Jobs.Num() > MaxShown)
	{
		Add(QueueBox, MakeText(FText::Format(LOCTEXT("MoreJobs", "and {0} more"), Jobs.Num() - MaxShown), EQMTextStyle::Small, true));
	}
}

UQMWidget* UQMCraftingPanel::GetFirstView() const
{
	return RecipeList;
}

#undef LOCTEXT_NAMESPACE
