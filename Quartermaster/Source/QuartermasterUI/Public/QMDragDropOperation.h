// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Blueprint/DragDropOperation.h"
#include "QMUITypes.h"
#include "QMDragDropOperation.generated.h"

/** An item that the player is moving around, with the mouse or with a gamepad. */
USTRUCT(BlueprintType)
struct QUARTERMASTERUI_API FQMCarriedItem
{
	GENERATED_BODY()

	/** Where the item still is. It only leaves its place once it has been put down somewhere else. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	FQMItemContext Source;

	/** How many units are moved. 0 means the whole stack. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	int32 Quantity = 0;

	/** Clockwise quarter turns. Only matters in grids. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	int32 Rotation = 0;

	bool IsValid() const { return Source.IsValid(); }
	int32 GetUnits() const { return Quantity > 0 ? Quantity : Source.Item.Quantity; }
};

/** Dragging an item with the mouse. Cast to this class to accept items in your own widgets. */
UCLASS(BlueprintType)
class QUARTERMASTERUI_API UQMDragDropOperation : public UDragDropOperation
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	FQMCarriedItem Carried;
};
