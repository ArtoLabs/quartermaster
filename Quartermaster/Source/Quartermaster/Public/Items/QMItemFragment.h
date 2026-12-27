// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Items/QMItemInstance.h"
#include "UObject/Object.h"
#include "QMItemFragment.generated.h"

class AActor;
class FDataValidationContext;
class UQMInventoryComponent;
struct FQMContainerConfig;

/** One line of a tooltip. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMTooltipLine
{
	GENERATED_BODY()

	FQMTooltipLine() = default;
	FQMTooltipLine(const FText& InLabel, const FText& InValue, FLinearColor InColor = FLinearColor::White) : Label(InLabel), Value(InValue), Color(InColor) {}

	/** Left side of the line. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	FText Label;

	/** Right side of the line. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	FText Value;

	/** Color of the value. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	FLinearColor Color = FLinearColor::White;
};

/**
 * A piece of behavior or data that is added to an item type. Everything beyond the basics of an item is a fragment:
 * being equippable, usable, breakable, perishable, a bag, and so on. Fragments are shared by all copies of the item and
 * never change at runtime; values that differ between copies live in FQMItemState.
 *
 * Derive from this class in Blueprint or C++ to add your own.
 */
UCLASS(Abstract, Blueprintable, BlueprintType, DefaultToInstanced, EditInlineNew, CollapseCategories)
class QUARTERMASTER_API UQMItemFragment : public UObject
{
	GENERATED_BODY()

public:
	/** Sets up the state of a newly created copy of the item. */
	virtual void InitializeInstance(FQMItemInstance& Instance, FRandomStream& Random) const {}

	/** Return true if copies carry individual data that would be lost by stacking them. */
	virtual bool PreventsStacking() const { return false; }

	/** Additional condition for stacking two copies whose states are otherwise equal. */
	virtual bool CanStack(const FQMItemInstance& A, const FQMItemInstance& B) const { return true; }

	/** Called after MovedQuantity units of From were added to Into, which held QuantityBefore units until then. */
	virtual void OnStacked(FQMItemInstance& Into, int32 QuantityBefore, const FQMItemInstance& From, int32 MovedQuantity) const {}

	/** Containers that every copy of the item brings along, for example the inside of a bag. */
	virtual void GetContainers(TArray<const FQMContainerConfig*>& OutContainers) const {}

	/** Stat modifiers granted while the item is equipped or socketed into an equipped item. */
	virtual void GetStatModifiers(const FQMItemInstance& Instance, TArray<FQMStatModifier>& OutModifiers) const {}

	/** Adjusts the value of one unit. */
	virtual void ModifyValue(const FQMItemInstance& Instance, float& InOutValue) const {}

	/** Adds lines to the item's tooltip. The base version forwards to the Blueprint event. */
	virtual void AppendTooltip(const FQMItemInstance& Instance, TArray<FQMTooltipLine>& OutLines) const;

	/** Called on the server when a copy is equipped or unequipped. The base version forwards to the Blueprint events. */
	virtual void NotifyEquipped(UQMInventoryComponent* Inventory, const FQMItemInstance& Instance, const FGameplayTag& SlotTag) const;
	virtual void NotifyUnequipped(UQMInventoryComponent* Inventory, const FQMItemInstance& Instance, const FGameplayTag& SlotTag) const;

	virtual UWorld* GetWorld() const override;

#if WITH_EDITOR
	/** Reports setup mistakes to the data validation system. */
	virtual void ValidateFragment(const UQMItemDefinition& Item, FDataValidationContext& Context) const {}
#endif

protected:
	/** Return extra tooltip lines for a copy of the item. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Quartermaster", meta = (DisplayName = "Get Tooltip Lines"))
	TArray<FQMTooltipLine> ReceiveGetTooltipLines(const FQMItemInstance& Item) const;

	/** The item was put on. Called on the server. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Quartermaster", meta = (DisplayName = "On Equipped"))
	void ReceiveEquipped(UQMInventoryComponent* Inventory, const FQMItemInstance& Item, FGameplayTag SlotTag) const;

	/** The item was taken off. Called on the server. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Quartermaster", meta = (DisplayName = "On Unequipped"))
	void ReceiveUnequipped(UQMInventoryComponent* Inventory, const FQMItemInstance& Item, FGameplayTag SlotTag) const;
};
