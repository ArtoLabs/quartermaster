// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMWidget.h"
#include "QMVendorPanel.generated.h"

class UQMButton;
class UQMItemList;
class UQMMoneyView;
class UQMTextField;
class UQMVendorComponent;
class UTextBlock;

/** The goods of a vendor, and what the player can buy back. */
UCLASS(meta = (DisplayName = "Quartermaster Vendor Panel"))
class QUARTERMASTERUI_API UQMVendorPanel : public UQMWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetVendor(UQMVendorComponent* NewVendor);

	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMVendorComponent* GetVendor() const { return Vendor; }

	virtual UQMWidget* GetFirstView() const override;

protected:
	virtual void BuildTree() override;
	virtual void HandleTreeReady() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	/** What the vendor can still spend. Hidden if that is not limited. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMMoneyView> MoneyView;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMTextField> SearchField;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMButton> GoodsTab;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMButton> BuybackTab;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMItemList> GoodsList;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMButton> SellJunkButton;

private:
	UFUNCTION()
	void HandleVendorChanged(UQMVendorComponent* ChangedVendor);

	UFUNCTION()
	void HandleCustomerChanged(UQMInventoryComponent* ChangedInventory);

	void Bind(bool bBind);
	void Refresh();

	UPROPERTY(Transient)
	TObjectPtr<UQMVendorComponent> Vendor;

	UPROPERTY(Transient)
	TObjectPtr<UQMInventoryComponent> Customer;

	FString SearchText;
	bool bShowsBuyback = false;
	bool bDirty = true;
};
