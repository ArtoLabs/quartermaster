// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "SQMItemManager.h"

#include "AssetRegistry/AssetData.h"
#include "AssetThumbnail.h"
#include "ContentBrowserModule.h"
#include "DesktopPlatformModule.h"
#include "DragAndDrop/AssetDragDropOp.h"
#include "Editor.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "IContentBrowserSingleton.h"
#include "IDetailsView.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemRegistry.h"
#include "Logging/MessageLog.h"
#include "Misc/DataValidation.h"
#include "Misc/MessageDialog.h"
#include "Misc/Paths.h"
#include "Misc/ScopedSlowTask.h"
#include "Misc/UObjectToken.h"
#include "PropertyEditorModule.h"
#include "QMEditorLibrary.h"
#include "QMEditorStyle.h"
#include "QMItemMaker.h"
#include "QMSettings.h"
#include "Styling/AppStyle.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

const FName SQMItemManager::TabName = TEXT("QuartermasterItems");

namespace
{
	namespace ItemColumns
	{
		const FName Icon = TEXT("Icon");
		const FName Name = TEXT("Name");
		const FName Id = TEXT("Id");
		const FName Category = TEXT("Category");
		const FName Rarity = TEXT("Rarity");
		const FName Stack = TEXT("Stack");
		const FName Weight = TEXT("Weight");
		const FName Value = TEXT("Value");
		const FName Assets = TEXT("Assets");
	}

	/** "Quartermaster.Category.Weapon.Sword" is shown as "Weapon.Sword". */
	FString GetShortName(const FGameplayTag& Tag)
	{
		FString Name = Tag.IsValid() ? Tag.ToString() : FString();
		Name.RemoveFromStart(TEXT("Quartermaster.Category."));
		Name.RemoveFromStart(TEXT("Quartermaster.Rarity."));
		return Name;
	}

	FString GetAssetNames(const UQMItemDefinition& Item)
	{
		return FString::JoinBy(Item.SourceAssets, TEXT(", "), [](const TSoftObjectPtr<UObject>& Asset) { return Asset.GetAssetName(); });
	}

	/** One item in the list. */
	class SItemRow : public SMultiColumnTableRow<TSharedPtr<TWeakObjectPtr<UQMItemDefinition>>>
	{
	public:
		SLATE_BEGIN_ARGS(SItemRow) {}
			SLATE_ARGUMENT(TWeakObjectPtr<UQMItemDefinition>, Item)
			SLATE_ARGUMENT(TSharedPtr<FAssetThumbnailPool>, Thumbnails)
			SLATE_EVENT(FOnDragDetected, OnDragDetected)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs, const TSharedRef<STableViewBase>& Table)
		{
			Item = InArgs._Item;
			Thumbnails = InArgs._Thumbnails;
			FSuperRowType::Construct(FSuperRowType::FArguments().Padding(FMargin(0.f, 2.f)).OnDragDetected(InArgs._OnDragDetected), Table);
		}

		virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& Column) override
		{
			UQMItemDefinition* Definition = Item.Get();
			if (!Definition)
			{
				return SNullWidget::NullWidget;
			}
			if (Column == ItemColumns::Icon)
			{
				Thumbnail = MakeShared<FAssetThumbnail>(FAssetData(Definition), 32, 32, Thumbnails);
				return SNew(SBox).WidthOverride(32.f).HeightOverride(32.f)[Thumbnail->MakeThumbnailWidget()];
			}
			// Everything is read again when it is drawn, so changes in the details panel show up at once.
			const TWeakObjectPtr<UQMItemDefinition> Weak = Item;
			return SNew(SBox).VAlign(VAlign_Center).Padding(FMargin(6.f, 0.f))
			[
				SNew(STextBlock)
				.Text_Lambda([Weak, Column]() { return Weak.IsValid() ? GetText(*Weak, Column) : FText(); })
				.ToolTipText_Lambda([Weak, Column]() { return Weak.IsValid() ? GetText(*Weak, Column) : FText(); })
				.ColorAndOpacity_Lambda([Weak, Column]()
				{
					if (!Weak.IsValid() || !Weak->bInventoryCompatible)
					{
						return FSlateColor::UseSubduedForeground();
					}
					return Column == ItemColumns::Rarity ? FSlateColor(Weak->GetRarityColor()) : FSlateColor::UseForeground();
				})
			];
		}

		static FText GetText(const UQMItemDefinition& Definition, FName Column)
		{
			if (Column == ItemColumns::Name)
			{
				return Definition.bInventoryCompatible ? Definition.DisplayName : FText::Format(LOCTEXT("UnmarkedName", "{0} (not marked)"), Definition.DisplayName);
			}
			if (Column == ItemColumns::Id)
			{
				return FText::FromName(Definition.GetItemId());
			}
			if (Column == ItemColumns::Category)
			{
				return FText::FromString(GetShortName(Definition.Category));
			}
			if (Column == ItemColumns::Rarity)
			{
				return FText::FromString(GetShortName(Definition.Rarity));
			}
			if (Column == ItemColumns::Stack)
			{
				return FText::AsNumber(Definition.GetMaxStackSize());
			}
			if (Column == ItemColumns::Weight)
			{
				return FText::AsNumber(Definition.Weight);
			}
			if (Column == ItemColumns::Value)
			{
				return FText::AsNumber(Definition.BaseValue);
			}
			return FText::FromString(GetAssetNames(Definition));
		}

	private:
		TWeakObjectPtr<UQMItemDefinition> Item;
		TSharedPtr<FAssetThumbnailPool> Thumbnails;
		TSharedPtr<FAssetThumbnail> Thumbnail;
	};

	/** Assets that are selected in the Content Browser. */
	TArray<UObject*> GetSelectedAssets()
	{
		TArray<FAssetData> Selection;
		FModuleManager::LoadModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser")).Get().GetSelectedAssets(Selection);
		TArray<UObject*> Assets;
		for (const FAssetData& Asset : Selection)
		{
			if (UQMEditorLibrary::CanBeMarked(Asset))
			{
				Assets.Add(Asset.GetAsset());
			}
		}
		return Assets;
	}

	TArray<UQMItemDefinition*> MarkAll(const TArray<UObject*>& Assets)
	{
		FScopedSlowTask Task(static_cast<float>(Assets.Num()), LOCTEXT("Marking", "Creating inventory items..."));
		Task.MakeDialogDelayed(0.5f, true);
		TArray<UQMItemDefinition*> Result;
		for (UObject* Asset : Assets)
		{
			if (Task.ShouldCancel())
			{
				break;
			}
			Task.EnterProgressFrame();
			if (UQMItemDefinition* Item = UQMEditorLibrary::MarkAsItem(Asset))
			{
				Result.AddUnique(Item);
			}
		}
		return Result;
	}
}

// --------------------------------------------------------------------------------------------------------------------- Tab

void SQMItemManager::RegisterTab()
{
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TabName, FOnSpawnTab::CreateLambda([](const FSpawnTabArgs&)
	{
		return SNew(SDockTab).TabRole(ETabRole::NomadTab)[SNew(SQMItemManager)];
	}))
		.SetDisplayName(LOCTEXT("ManagerTab", "Quartermaster Items"))
		.SetTooltipText(LOCTEXT("ManagerTabTip", "All inventory items of the project in one table."))
		.SetGroup(WorkspaceMenu::GetMenuStructure().GetToolsCategory())
		.SetIcon(FQMEditorStyle::GetIcon("Quartermaster.Manager"));
}

void SQMItemManager::UnregisterTab()
{
	if (FSlateApplication::IsInitialized())
	{
		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TabName);
	}
}

// ------------------------------------------------------------------------------------------------------------------ Window

void SQMItemManager::Construct(const FArguments& InArgs)
{
	SortColumn = ItemColumns::Name;
	Thumbnails = MakeShared<FAssetThumbnailPool>(64);

	FDetailsViewArgs DetailsArgs;
	DetailsArgs.bHideSelectionTip = true;
	DetailsArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	Details = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor")).CreateDetailView(DetailsArgs);

	const auto MakeColumn = [this](FName Id, const FText& Label, float Width)
	{
		return SHeaderRow::Column(Id).DefaultLabel(Label).FillWidth(Width).SortMode(this, &SQMItemManager::GetSortMode, Id).OnSort(this, &SQMItemManager::HandleSort);
	};
	ChildSlot
	[
		SNew(SBorder).BorderImage(FAppStyle::GetBrush("Brushes.Panel")).Padding(0.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(6.f)
			[
				MakeToolBar()
			]
			+ SVerticalBox::Slot().FillHeight(1.f)
			[
				SNew(SSplitter)
				+ SSplitter::Slot().Value(0.65f)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					[
						SAssignNew(List, SListView<FItemPtr>)
						.ListItemsSource(&Items)
						.SelectionMode(ESelectionMode::Multi)
						.OnGenerateRow(this, &SQMItemManager::MakeRow)
						.OnSelectionChanged(this, &SQMItemManager::HandleSelectionChanged)
						.OnMouseButtonDoubleClick_Lambda([](FItemPtr Item)
						{
							if (Item.IsValid() && Item->IsValid())
							{
								GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Item->Get());
							}
						})
						.HeaderRow
						(
							SNew(SHeaderRow)
							+ SHeaderRow::Column(ItemColumns::Icon).DefaultLabel(FText()).FixedWidth(40.f)
							+ MakeColumn(ItemColumns::Name, LOCTEXT("ColumnName", "Name"), 1.6f)
							+ MakeColumn(ItemColumns::Id, LOCTEXT("ColumnId", "Id"), 1.2f)
							+ MakeColumn(ItemColumns::Category, LOCTEXT("ColumnCategory", "Category"), 1.f)
							+ MakeColumn(ItemColumns::Rarity, LOCTEXT("ColumnRarity", "Rarity"), 0.8f)
							+ MakeColumn(ItemColumns::Stack, LOCTEXT("ColumnStack", "Stack"), 0.5f)
							+ MakeColumn(ItemColumns::Weight, LOCTEXT("ColumnWeight", "Weight"), 0.6f)
							+ MakeColumn(ItemColumns::Value, LOCTEXT("ColumnValue", "Value"), 0.6f)
							+ MakeColumn(ItemColumns::Assets, LOCTEXT("ColumnAssets", "Marked Asset"), 1.4f)
						)
					]
					+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(40.f)
					[
						SNew(STextBlock).Text(this, &SQMItemManager::GetEmptyHint).ColorAndOpacity(FSlateColor::UseSubduedForeground()).Justification(ETextJustify::Center).WrapTextAt(520.f)
						.Visibility_Lambda([this]() { return Items.Num() > 0 ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
					]
				]
				+ SSplitter::Slot().Value(0.35f)
				[
					Details.ToSharedRef()
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(8.f, 4.f)
			[
				SNew(STextBlock).Text(this, &SQMItemManager::GetSummary).ColorAndOpacity(FSlateColor::UseSubduedForeground())
			]
		]
	];

	if (UQMItemRegistry* Registry = UQMItemRegistry::Get())
	{
		Registry->OnRegistryChanged.AddSP(this, &SQMItemManager::RequestRefresh);
	}
	Refresh();
}

SQMItemManager::~SQMItemManager()
{
	if (UQMItemRegistry* Registry = UQMItemRegistry::Get())
	{
		Registry->OnRegistryChanged.RemoveAll(this);
	}
}

TSharedRef<SWidget> SQMItemManager::MakeToolBar()
{
	const auto MakeButton = [](const FText& Label, const FText& ToolTip, const FOnClicked& OnClicked)
	{
		return SNew(SButton).Text(Label).ToolTipText(ToolTip).OnClicked(OnClicked).VAlign(VAlign_Center);
	};
	const FMargin Gap(0.f, 0.f, 4.f, 0.f);
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(Gap)
		[
			MakeButton(LOCTEXT("MarkSelected", "Mark Selected Assets"), LOCTEXT("MarkSelectedTip", "Marks the assets that are selected in the Content Browser. You can also drop assets into this window."),
				FOnClicked::CreateSP(this, &SQMItemManager::MarkSelectedAssets))
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(Gap)
		[
			MakeButton(LOCTEXT("NewItem", "New Item"), LOCTEXT("NewItemTip", "Creates an item that is not based on an asset."), FOnClicked::CreateSP(this, &SQMItemManager::CreateItem))
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(Gap)
		[
			MakeButton(LOCTEXT("RenderSelected", "Render Icons"), LOCTEXT("RenderSelectedTip", "Makes new icons for the selected items."), FOnClicked::CreateSP(this, &SQMItemManager::RenderIcons))
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(Gap)
		[
			MakeButton(LOCTEXT("Validate", "Validate"), LOCTEXT("ValidateTip", "Looks for mistakes in all items."), FOnClicked::CreateSP(this, &SQMItemManager::Validate))
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(Gap)
		[
			MakeButton(LOCTEXT("Import", "Import..."), LOCTEXT("ImportTip", "Reads a table with items and changes or creates them."), FOnClicked::CreateSP(this, &SQMItemManager::Import))
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(Gap)
		[
			MakeButton(LOCTEXT("Export", "Export..."), LOCTEXT("ExportTip", "Writes all items into a table for a spreadsheet program."), FOnClicked::CreateSP(this, &SQMItemManager::Export))
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(8.f, 0.f, 4.f, 0.f)
		[
			SNew(SSearchBox).HintText(LOCTEXT("SearchItems", "Search items")).OnTextChanged_Lambda([this](const FText& Text)
			{
				SearchText = Text;
				Refresh();
			})
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(Gap)
		[
			SNew(SComboButton).OnGetMenuContent(this, &SQMItemManager::MakeCategoryMenu).ButtonContent()
			[
				SNew(STextBlock).Text_Lambda([this]() { return Category.IsEmpty() ? LOCTEXT("AllCategories", "All categories") : FText::FromString(Category); })
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SCheckBox).ToolTipText(LOCTEXT("SamplesTip", "Shows the examples that come with the plugin."))
			.IsChecked_Lambda([this]() { return bShowSamples ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([this](ECheckBoxState State)
			{
				bShowSamples = State == ECheckBoxState::Checked;
				Refresh();
			})
			[
				SNew(STextBlock).Text(LOCTEXT("Samples", "Samples"))
			]
		];
}

TSharedRef<SWidget> SQMItemManager::MakeCategoryMenu()
{
	TSet<FString> Categories;
	for (const UQMItemDefinition* Item : UQMItemRegistry::Get()->GetAllItems())
	{
		if (bShowSamples || !UQMItemRegistry::IsSample(FSoftObjectPath(Item)))
		{
			Categories.Add(GetShortName(Item->Category));
		}
	}
	Categories.Remove(FString());
	Categories.Sort(TLess<FString>());

	FMenuBuilder Menu(true, nullptr);
	const auto AddEntry = [&](const FText& Label, const FString& Value)
	{
		Menu.AddMenuEntry(Label, FText(), FSlateIcon(), FUIAction(FExecuteAction::CreateLambda([this, Value]()
		{
			Category = Value;
			Refresh();
		})));
	};
	AddEntry(LOCTEXT("AllCategories", "All categories"), FString());
	Menu.AddMenuSeparator();
	for (const FString& Name : Categories)
	{
		AddEntry(FText::FromString(Name), Name);
	}
	return Menu.MakeWidget();
}

FText SQMItemManager::GetSummary() const
{
	const int32 SelectedCount = List->GetNumItemsSelected();
	const FText Shown = Items.Num() == TotalCount ? FText::Format(LOCTEXT("SummaryAll", "{0} {0}|plural(one=item, other=items)"), TotalCount)
		: FText::Format(LOCTEXT("SummarySome", "{0} of {1} items"), Items.Num(), TotalCount);
	return SelectedCount > 0 ? FText::Format(LOCTEXT("SummarySelected", "{0}, {1} selected"), Shown, SelectedCount) : Shown;
}

FText SQMItemManager::GetEmptyHint() const
{
	return TotalCount > 0 ? LOCTEXT("NothingFound", "No item matches the search and the category.")
		: LOCTEXT("NoItems", "This project has no inventory items yet.\n\nSelect assets in the Content Browser and press Mark Selected Assets, or right-click an asset there and choose Mark as Inventory Item. Turn on Samples to see the examples of the plugin.");
}

// -------------------------------------------------------------------------------------------------------------------- List

TSharedRef<ITableRow> SQMItemManager::MakeRow(FItemPtr Item, const TSharedRef<STableViewBase>& Table)
{
	return SNew(SItemRow, Table).Item(*Item).Thumbnails(Thumbnails).OnDragDetected(this, &SQMItemManager::StartDrag);
}

FReply SQMItemManager::StartDrag(const FGeometry& Geometry, const FPointerEvent& Event)
{
	TArray<FAssetData> Assets;
	for (UQMItemDefinition* Item : GetSelectedItems())
	{
		Assets.Emplace(Item);
	}
	return Assets.Num() > 0 && Event.IsMouseButtonDown(EKeys::LeftMouseButton) ? FReply::Handled().BeginDragDrop(FAssetDragDropOp::New(Assets)) : FReply::Unhandled();
}

FReply SQMItemManager::OnDragOver(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent)
{
	const TSharedPtr<FAssetDragDropOp> Operation = DragDropEvent.GetOperationAs<FAssetDragDropOp>();
	return Operation && Operation->GetAssets().ContainsByPredicate([](const FAssetData& Asset) { return UQMEditorLibrary::CanBeMarked(Asset); }) ? FReply::Handled() : FReply::Unhandled();
}

FReply SQMItemManager::OnDrop(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent)
{
	const TSharedPtr<FAssetDragDropOp> Operation = DragDropEvent.GetOperationAs<FAssetDragDropOp>();
	if (!Operation)
	{
		return FReply::Unhandled();
	}
	TArray<UObject*> Assets;
	for (const FAssetData& Asset : Operation->GetAssets())
	{
		if (UQMEditorLibrary::CanBeMarked(Asset))
		{
			Assets.Add(Asset.GetAsset());
		}
	}
	SelectItems(MarkAll(Assets));
	return FReply::Handled();
}

TArray<UQMItemDefinition*> SQMItemManager::GetSelectedItems() const
{
	TArray<UQMItemDefinition*> Result;
	for (const FItemPtr& Item : List->GetSelectedItems())
	{
		if (Item.IsValid() && Item->IsValid())
		{
			Result.Add(Item->Get());
		}
	}
	return Result;
}

void SQMItemManager::HandleSelectionChanged(FItemPtr Item, ESelectInfo::Type SelectInfo)
{
	Details->SetObjects(TArray<UObject*>(GetSelectedItems()));
}

void SQMItemManager::HandleSort(EColumnSortPriority::Type Priority, const FName& Column, EColumnSortMode::Type Mode)
{
	SortColumn = Column;
	SortMode = Mode;
	Refresh();
}

EColumnSortMode::Type SQMItemManager::GetSortMode(FName Column) const
{
	return Column == SortColumn ? SortMode : EColumnSortMode::None;
}

void SQMItemManager::RequestRefresh()
{
	// Many changes often come at once, for example while assets are being marked.
	if (!bRefreshPending)
	{
		bRefreshPending = true;
		RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateLambda([this](double, float)
		{
			bRefreshPending = false;
			Refresh();
			return EActiveTimerReturnType::Stop;
		}));
	}
}

void SQMItemManager::Refresh()
{
	const TArray<UQMItemDefinition*> PreviousSelection = GetSelectedItems();
	TArray<UQMItemDefinition*> Definitions = UQMItemRegistry::Get()->GetAllItems();
	Definitions.RemoveAll([this](const UQMItemDefinition* Item) { return !bShowSamples && UQMItemRegistry::IsSample(FSoftObjectPath(Item)); });
	TotalCount = Definitions.Num();

	TArray<FString> Words;
	SearchText.ToString().ParseIntoArrayWS(Words);
	Definitions.RemoveAll([&](const UQMItemDefinition* Item)
	{
		const FString Shown = GetShortName(Item->Category);
		if (!Category.IsEmpty() && Shown != Category && !Shown.StartsWith(Category + TEXT(".")))
		{
			return true;
		}
		const FString Text = FString::Printf(TEXT("%s %s %s %s %s %s"), *Item->DisplayName.ToString(), *Item->GetItemId().ToString(), *Shown, *GetShortName(Item->Rarity), *Item->Tags.ToStringSimple(), *GetAssetNames(*Item));
		return Words.ContainsByPredicate([&Text](const FString& Word) { return !Text.Contains(Word); });
	});

	const bool bDescending = SortMode == EColumnSortMode::Descending;
	Definitions.StableSort([this, bDescending](const UQMItemDefinition& Left, const UQMItemDefinition& Right)
	{
		const UQMItemDefinition& A = bDescending ? Right : Left;
		const UQMItemDefinition& B = bDescending ? Left : Right;
		if (SortColumn == ItemColumns::Stack)
		{
			return A.GetMaxStackSize() < B.GetMaxStackSize();
		}
		if (SortColumn == ItemColumns::Weight)
		{
			return A.Weight < B.Weight;
		}
		if (SortColumn == ItemColumns::Value)
		{
			return A.BaseValue < B.BaseValue;
		}
		if (SortColumn == ItemColumns::Rarity)
		{
			return UQMSettings::Get().GetRarityOrder(A.Rarity) < UQMSettings::Get().GetRarityOrder(B.Rarity);
		}
		return SItemRow::GetText(A, SortColumn).CompareToCaseIgnored(SItemRow::GetText(B, SortColumn)) < 0;
	});

	Items.Reset();
	for (UQMItemDefinition* Item : Definitions)
	{
		Items.Add(MakeShared<TWeakObjectPtr<UQMItemDefinition>>(Item));
	}
	List->RequestListRefresh();
	SelectItems(PreviousSelection);
}

void SQMItemManager::SelectItems(const TArray<UQMItemDefinition*>& Definitions)
{
	TArray<FItemPtr> Selection;
	for (const FItemPtr& Item : Items)
	{
		if (Definitions.Contains(Item->Get()))
		{
			Selection.Add(Item);
		}
	}
	List->ClearSelection();
	if (Selection.Num() > 0)
	{
		List->SetItemSelection(Selection, true);
	}
}

// ---------------------------------------------------------------------------------------------------------------- Commands

FReply SQMItemManager::MarkSelectedAssets()
{
	const TArray<UObject*> Assets = GetSelectedAssets();
	if (Assets.Num() == 0)
	{
		FMessageDialog::Open(EAppMsgType::Ok, LOCTEXT("NothingSelected", "Select meshes, Blueprints, textures or other assets in the Content Browser first."));
		return FReply::Handled();
	}
	const TArray<UQMItemDefinition*> Marked = MarkAll(Assets);
	Refresh();
	SelectItems(Marked);
	return FReply::Handled();
}

FReply SQMItemManager::CreateItem()
{
	if (UQMItemDefinition* Item = QMItemMaker::CreateDefinition(TEXT("New")))
	{
		FString Name = Item->GetName();
		Name.RemoveFromStart(TEXT("Item_"));
		Item->ItemId = *Name;
		QMItemMaker::ApplyChanges(*Item);
		SearchText = FText();
		Category.Reset();
		Refresh();
		SelectItems({ Item });
		GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Item);
	}
	return FReply::Handled();
}

FReply SQMItemManager::RenderIcons()
{
	const TArray<UQMItemDefinition*> Selection = GetSelectedItems();
	FScopedSlowTask Task(static_cast<float>(Selection.Num()), LOCTEXT("RenderingIcons", "Rendering icons..."));
	Task.MakeDialogDelayed(0.5f, true);
	for (UQMItemDefinition* Item : Selection)
	{
		if (Task.ShouldCancel())
		{
			break;
		}
		Task.EnterProgressFrame();
		UQMEditorLibrary::RenderItemIcon(Item);
	}
	return FReply::Handled();
}

FReply SQMItemManager::Validate()
{
	FMessageLog Log("AssetCheck");
	Log.NewPage(LOCTEXT("ValidationPage", "Quartermaster items"));
	int32 Problems = 0;
	const TArray<UQMItemDefinition*> Definitions = UQMItemRegistry::Get()->GetAllItems();
	for (UQMItemDefinition* Item : Definitions)
	{
		if (!bShowSamples && UQMItemRegistry::IsSample(FSoftObjectPath(Item)))
		{
			continue;
		}
		FDataValidationContext Context;
		const UObject* Object = Item;
		Object->IsDataValid(Context);
		for (const FDataValidationContext::FIssue& Issue : Context.GetIssues())
		{
			++Problems;
			Log.Message(Issue.Severity)->AddToken(FUObjectToken::Create(Item))->AddToken(FTextToken::Create(Issue.Message));
		}
	}
	if (Problems == 0)
	{
		Log.Info(LOCTEXT("ValidationSuccess", "No problems found."));
	}
	Log.Open(EMessageSeverity::Info, true);
	return FReply::Handled();
}

FReply SQMItemManager::Import()
{
	TArray<FString> Files;
	if (IDesktopPlatform* Platform = FDesktopPlatformModule::Get())
	{
		Platform->OpenFileDialog(FSlateApplication::Get().FindBestParentWindowHandleForDialogs(AsShared()), LOCTEXT("ImportTitle", "Import items").ToString(), FPaths::ProjectDir(), FString(),
			TEXT("Tables (*.csv;*.txt;*.tsv)|*.csv;*.txt;*.tsv"), 0, Files);
	}
	if (Files.Num() > 0)
	{
		const int32 Count = UQMEditorLibrary::ImportItemTable(Files[0]);
		FMessageDialog::Open(EAppMsgType::Ok, Count < 0 ? LOCTEXT("ImportFailed", "The file cannot be read. The first line has to contain the names of the columns, starting with ItemId.")
			: FText::Format(LOCTEXT("ImportDone", "{0} {0}|plural(one=item was, other=items were) changed or created. The output log lists cells that could not be read."), Count));
		Refresh();
	}
	return FReply::Handled();
}

FReply SQMItemManager::Export()
{
	TArray<FString> Files;
	if (IDesktopPlatform* Platform = FDesktopPlatformModule::Get())
	{
		Platform->SaveFileDialog(FSlateApplication::Get().FindBestParentWindowHandleForDialogs(AsShared()), LOCTEXT("ExportTitle", "Export items").ToString(), FPaths::ProjectDir(), TEXT("Items.csv"),
			TEXT("Table (*.csv)|*.csv"), 0, Files);
	}
	if (Files.Num() > 0 && !UQMEditorLibrary::ExportItemTable(Files[0]))
	{
		FMessageDialog::Open(EAppMsgType::Ok, FText::Format(LOCTEXT("ExportFailed", "{0} cannot be written. It may be open in another program."), FText::FromString(Files[0])));
	}
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
