// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "QMUITypes.h"
#include "Widgets/QMWidget.h"
#include "QMInventoryPanel.generated.h"

class UHorizontalBox;
class UQMBar;
class UQMButton;
class UQMContainerSection;
class UQMMoneyView;
class UQMTextField;
class UScrollBox;
class UTextBlock;
class UVerticalBox;
class UWrapBox;

/**
 * A complete inventory: all containers with search, filters and sorting, how much is carried, the money, and buttons that
 * move many items at once.
 */
UCLASS(meta = (DisplayName = "Quartermaster Inventory Panel"))
class QUARTERMASTERUI_API UQMInventoryPanel : public UQMWidget
{
	GENERATED_BODY()

public:
	/** Shows an inventory. Without one, the panel shows the inventory of the player. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetInventory(UQMInventoryComponent* NewInventory);

	/** The inventory that is shown. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMInventoryComponent* GetInventory() const { return Inventory; }

	/** Leaves out the slots for equipment, for example because the character is shown next to the panel. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetEquipmentHidden(bool bHidden);

	/** Shows the inside of a bag, or the sockets of an item, below the other containers. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void OpenItem(FGuid ItemId);

	/** Hides the inside of an item again. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void CloseItem(FGuid ItemId);

	/** Whether the inside of an item is shown. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	bool IsItemOpen(FGuid ItemId) const { return OpenItems.Contains(ItemId); }

	/** Sorts everything the panel shows. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void Sort(EQMSortMode Mode);

	virtual UQMWidget* GetFirstView() const override;

	/** Scrolls while an item is held near the upper or lower edge. */
	void ScrollWhileDragging(const FVector2D& ScreenPosition, float DeltaTime);

protected:
	virtual void BuildTree() override;
	virtual void HandleTreeReady() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> WeightText;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMBar> WeightBar;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMTextField> SearchField;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMButton> SortButton;

	/** Filled with a button for every category of items in the inventory. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UWrapBox> CategoryBox;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UScrollBox> ScrollBox;

	/** Filled with the containers. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> SectionBox;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMMoneyView> MoneyView;

	/** Buttons for moving many items at once. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UWrapBox> ActionBox;

private:
	UFUNCTION()
	void HandleInventoryChanged(UQMInventoryComponent* ChangedInventory);

	void BindInventory(bool bBind);
	void Refresh();
	void RefreshSections();
	void RefreshCategories();
	void RefreshActions();
	void ApplyFilter();
	void ChooseSorting();
	bool IsPlayerInventory() const;

	UPROPERTY(Transient)
	TObjectPtr<UQMInventoryComponent> Inventory;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UQMContainerSection>> Sections;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UQMButton>> CategoryButtons;

	/** Containers in Sections. */
	TArray<FQMContainerId> ShownContainers;
	TArray<FGameplayTag> ShownCategories;
	TArray<FGuid> OpenItems;
	FQMItemFilter Filter;
	TOptional<EQMSortMode> LastSortMode;
	bool bLastSortReversed = false;
	bool bChosenByCode = false;
	bool bEquipmentHidden = false;
	bool bDirty = true;
};
