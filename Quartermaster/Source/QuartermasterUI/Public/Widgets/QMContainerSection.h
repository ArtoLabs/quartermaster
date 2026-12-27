// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMWidget.h"
#include "QMContainerSection.generated.h"

class UHorizontalBox;
class UQMButton;
class UQMContainerView;
class UTextBlock;

/** A container together with its name and how full it is. The inventory panel creates one for every container. */
UCLASS(meta = (DisplayName = "Quartermaster Container Section"))
class QUARTERMASTERUI_API UQMContainerSection : public UQMWidget
{
	GENERATED_BODY()

public:
	/** Shows a container. The close button is for bags the player has opened. */
	void Setup(UQMInventoryComponent* NewInventory, const FQMContainerId& NewContainer, bool bCanClose);

	/** The close button was pressed. */
	FSimpleDelegate OnCloseRequested;

	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMContainerView* GetView() const { return ContainerView; }

	UQMButton* GetCloseButton() const { return CloseButton; }

	/** Updates the name and the numbers. */
	void RefreshHeader();

protected:
	virtual void BuildTree() override;
	virtual void HandleTreeReady() override;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> FillText;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMButton> CloseButton;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMContainerView> ContainerView;
};
