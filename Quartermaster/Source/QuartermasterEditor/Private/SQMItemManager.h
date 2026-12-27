// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "UObject/WeakObjectPtrTemplates.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/SHeaderRow.h"
#include "Widgets/Views/SListView.h"

class FAssetThumbnailPool;
class IDetailsView;
class ITableRow;
class STableViewBase;
class UQMItemDefinition;

/**
 * A window with all items of the project. Several items can be selected and changed at once, assets can be dropped here to
 * mark them, and items can be dragged from here into a level.
 */
class SQMItemManager : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SQMItemManager) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SQMItemManager() override;

	virtual FReply OnDragOver(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent) override;
	virtual FReply OnDrop(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent) override;

	static const FName TabName;
	static void RegisterTab();
	static void UnregisterTab();

private:
	using FItemPtr = TSharedPtr<TWeakObjectPtr<UQMItemDefinition>>;

	TSharedRef<SWidget> MakeToolBar();
	TSharedRef<SWidget> MakeCategoryMenu();
	TSharedRef<ITableRow> MakeRow(FItemPtr Item, const TSharedRef<STableViewBase>& Table);
	FReply StartDrag(const FGeometry& Geometry, const FPointerEvent& Event);
	void HandleSelectionChanged(FItemPtr Item, ESelectInfo::Type SelectInfo);
	void HandleSort(EColumnSortPriority::Type Priority, const FName& Column, EColumnSortMode::Type Mode);
	EColumnSortMode::Type GetSortMode(FName Column) const;
	FText GetSummary() const;
	FText GetEmptyHint() const;

	/** Applies search text, category and order again. */
	void Refresh();
	void RequestRefresh();
	void SelectItems(const TArray<UQMItemDefinition*>& Definitions);
	TArray<UQMItemDefinition*> GetSelectedItems() const;

	FReply MarkSelectedAssets();
	FReply CreateItem();
	FReply RenderIcons();
	FReply Validate();
	FReply Import();
	FReply Export();

	TSharedPtr<SListView<FItemPtr>> List;
	TSharedPtr<IDetailsView> Details;
	TSharedPtr<FAssetThumbnailPool> Thumbnails;
	TArray<FItemPtr> Items;
	FText SearchText;
	/** Empty for all categories. */
	FString Category;
	FName SortColumn;
	EColumnSortMode::Type SortMode = EColumnSortMode::Ascending;
	int32 TotalCount = 0;
	bool bShowSamples = false;
	bool bRefreshPending = false;
};
