// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Items/QMItemFragments.h"

#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemCondition.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemEffect.h"
#include "Items/QMItemSet.h"
#include "Misc/DataValidation.h"
#include "QMSettings.h"
#include "QMTags.h"
#include "QMWorldContext.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

UWorld* UQMItemFragment::GetWorld() const
{
	return FQMWorldContext::Find(*this);
}

void UQMItemFragment::AppendTooltip(const FQMItemInstance& Instance, TArray<FQMTooltipLine>& OutLines) const
{
	OutLines.Append(ReceiveGetTooltipLines(Instance));
}

void UQMItemFragment::NotifyEquipped(UQMInventoryComponent* Inventory, const FQMItemInstance& Instance, const FGameplayTag& SlotTag) const
{
	const FQMWorldContext WorldContext(Inventory);
	ReceiveEquipped(Inventory, Instance, SlotTag);
}

void UQMItemFragment::NotifyUnequipped(UQMInventoryComponent* Inventory, const FQMItemInstance& Instance, const FGameplayTag& SlotTag) const
{
	const FQMWorldContext WorldContext(Inventory);
	ReceiveUnequipped(Inventory, Instance, SlotTag);
}

// ------------------------------------------------------------------------------------------------------------- Equippable

void UQMFragment_Equippable::AppendTooltip(const FQMItemInstance& Instance, TArray<FQMTooltipLine>& OutLines) const
{
	for (const TObjectPtr<UQMItemCondition>& Requirement : Requirements)
	{
		if (Requirement)
		{
			OutLines.Emplace(LOCTEXT("TooltipRequires", "Requires"), Requirement->GetRequirementText());
		}
	}
	Super::AppendTooltip(Instance, OutLines);
}

#if WITH_EDITOR
void UQMFragment_Equippable::ValidateFragment(const UQMItemDefinition& Item, FDataValidationContext& Context) const
{
	if (Slots.IsEmpty())
	{
		Context.AddError(LOCTEXT("ValidationNoSlots", "The item is equippable but lists no slot it can go into."));
	}
}
#endif

// ------------------------------------------------------------------------------------------------------------------ Stats

void UQMFragment_Stats::InitializeInstance(FQMItemInstance& Instance, FRandomStream& Random) const
{
	if (!Instance.Definition || RandomModifiers.Num() == 0)
	{
		return;
	}
	const int32 Count = Random.RandRange(MinRandomModifiers, FMath::Max(MinRandomModifiers, MaxRandomModifiers)) + Instance.Definition->GetRarityInfo().ExtraRandomModifiers;

	TArray<const FQMAffixRoll*> Candidates;
	float TotalWeight = 0.f;
	for (const FQMAffixRoll& Roll : RandomModifiers)
	{
		if (Roll.Stat.IsValid() && Roll.Weight > 0.f && Instance.State.Level >= Roll.MinLevel)
		{
			Candidates.Add(&Roll);
			TotalWeight += Roll.Weight;
		}
	}

	for (int32 Index = 0; Index < Count && Candidates.Num() > 0; ++Index)
	{
		float Pick = Random.FRand() * TotalWeight;
		int32 Chosen = 0;
		while (Chosen < Candidates.Num() - 1 && Pick >= Candidates[Chosen]->Weight)
		{
			Pick -= Candidates[Chosen]->Weight;
			++Chosen;
		}
		const FQMAffixRoll& Roll = *Candidates[Chosen];

		FQMStatModifier& Affix = Instance.State.Affixes.AddDefaulted_GetRef();
		Affix.Stat = Roll.Stat;
		Affix.Operation = Roll.Operation;
		Affix.Value = Random.FRandRange(Roll.MinValue, FMath::Max(Roll.MinValue, Roll.MaxValue));
		if (Roll.RoundTo > 0.f)
		{
			Affix.Value = FMath::Clamp(FMath::RoundToFloat(Affix.Value / Roll.RoundTo) * Roll.RoundTo, Roll.MinValue, FMath::Max(Roll.MinValue, Roll.MaxValue));
		}

		TotalWeight -= Roll.Weight;
		Candidates.RemoveAt(Chosen);
	}
}

void UQMFragment_Stats::GetStatModifiers(const FQMItemInstance& Instance, TArray<FQMStatModifier>& OutModifiers) const
{
	for (const FQMStatModifier& Modifier : Modifiers)
	{
		FQMStatModifier& Added = OutModifiers.Add_GetRef(Modifier);
		if (Modifier.Operation == EQMModifierOp::Add)
		{
			Added.Value *= 1.f + GrowthPerLevel * Instance.State.Level;
		}
	}
}

void UQMFragment_Stats::ModifyValue(const FQMItemInstance& Instance, float& InOutValue) const
{
	// Every random modifier makes the item a quarter more valuable.
	InOutValue *= 1.f + 0.25f * Instance.State.Affixes.Num();
	InOutValue *= 1.f + GrowthPerLevel * Instance.State.Level;
}

// ----------------------------------------------------------------------------------------------------------------- Usable

FText UQMFragment_Usable::GetVerb() const
{
	return Verb.IsEmpty() ? LOCTEXT("DefaultUseVerb", "Use") : Verb;
}

void UQMFragment_Usable::InitializeInstance(FQMItemInstance& Instance, FRandomStream& Random) const
{
	if (MaxCharges > 0)
	{
		Instance.State.SetStat(QMTags::Stat_Charges, MaxCharges);
	}
}

void UQMFragment_Usable::AppendTooltip(const FQMItemInstance& Instance, TArray<FQMTooltipLine>& OutLines) const
{
	TArray<FText> Descriptions;
	for (const TObjectPtr<UQMItemEffect>& Effect : Effects)
	{
		const FText Description = Effect ? Effect->GetDescription() : FText::GetEmpty();
		if (!Description.IsEmpty())
		{
			Descriptions.Add(Description);
		}
	}
	if (Descriptions.Num() > 0)
	{
		OutLines.Emplace(GetVerb(), FText::Join(FText::FromString(TEXT("\n")), Descriptions), FLinearColor(0.45f, 0.85f, 0.5f));
	}
	if (MaxCharges > 0)
	{
		OutLines.Emplace(LOCTEXT("TooltipCharges", "Charges"), FText::Format(LOCTEXT("TooltipFraction", "{0} / {1}"), FMath::RoundToInt(Instance.State.GetStat(QMTags::Stat_Charges)), MaxCharges));
	}
	if (Cooldown > 0.f)
	{
		OutLines.Emplace(LOCTEXT("TooltipCooldown", "Cooldown"), FText::Format(LOCTEXT("TooltipSeconds", "{0} s"), FText::AsNumber(Cooldown)));
	}
	for (const TObjectPtr<UQMItemCondition>& Requirement : Requirements)
	{
		if (Requirement)
		{
			OutLines.Emplace(LOCTEXT("TooltipRequires", "Requires"), Requirement->GetRequirementText());
		}
	}
	Super::AppendTooltip(Instance, OutLines);
}

// ------------------------------------------------------------------------------------------------------------- Durability

void UQMFragment_Durability::InitializeInstance(FQMItemInstance& Instance, FRandomStream& Random) const
{
	const float Fraction = Random.FRandRange(static_cast<float>(FMath::Min(StartingFraction.X, StartingFraction.Y)), static_cast<float>(FMath::Max(StartingFraction.X, StartingFraction.Y)));
	Instance.State.SetStat(QMTags::Stat_MaxDurability, MaxDurability);
	Instance.State.SetStat(QMTags::Stat_Durability, FMath::Max(1.f, FMath::RoundToFloat(MaxDurability * Fraction)));
}

void UQMFragment_Durability::ModifyValue(const FQMItemInstance& Instance, float& InOutValue) const
{
	InOutValue *= 1.f - ValueLoss * (1.f - Instance.GetDurabilityFraction());
}

void UQMFragment_Durability::AppendTooltip(const FQMItemInstance& Instance, TArray<FQMTooltipLine>& OutLines) const
{
	const float Current = Instance.State.GetStat(QMTags::Stat_Durability);
	const float Max = Instance.State.GetStat(QMTags::Stat_MaxDurability, MaxDurability);
	const float Fraction = Instance.GetDurabilityFraction();
	const FLinearColor Color = Fraction <= 0.f ? FLinearColor(0.9f, 0.2f, 0.15f) : (Fraction < 0.25f ? FLinearColor(0.95f, 0.6f, 0.2f) : FLinearColor::White);
	OutLines.Emplace(LOCTEXT("TooltipDurability", "Durability"), FText::Format(LOCTEXT("TooltipFraction", "{0} / {1}"), FMath::CeilToInt(Current), FMath::CeilToInt(Max)), Color);
	Super::AppendTooltip(Instance, OutLines);
}

#if WITH_EDITOR
void UQMFragment_Durability::ValidateFragment(const UQMItemDefinition& Item, FDataValidationContext& Context) const
{
	if (WhenBroken == EQMBreakBehavior::Replace && !BrokenItem)
	{
		Context.AddError(LOCTEXT("ValidationNoBrokenItem", "The item is replaced when it breaks, but Broken Item is not set."));
	}
}
#endif

// ------------------------------------------------------------------------------------------------------------- Perishable

void UQMFragment_Perishable::InitializeInstance(FQMItemInstance& Instance, FRandomStream& Random) const
{
	// The time stamp stays at zero until the item enters an inventory, which then starts the clock.
	Instance.State.ShelfLife.Remaining = ShelfLife;
	Instance.State.ShelfLife.Rate = 0.f;
	Instance.State.ShelfLife.TimeStamp = 0.0;
}

bool UQMFragment_Perishable::CanStack(const FQMItemInstance& A, const FQMItemInstance& B) const
{
	if (bStackDifferentAges)
	{
		return true;
	}
	return FMath::IsNearlyEqual(A.State.ShelfLife.Remaining, B.State.ShelfLife.Remaining, 1.f) && FMath::IsNearlyEqual(A.State.ShelfLife.TimeStamp, B.State.ShelfLife.TimeStamp, 1.0);
}

void UQMFragment_Perishable::OnStacked(FQMItemInstance& Into, int32 QuantityBefore, const FQMItemInstance& From, int32 MovedQuantity) const
{
	FQMShelfLife& Target = Into.State.ShelfLife;
	const FQMShelfLife& Source = From.State.ShelfLife;
	const double Now = FMath::Max(Target.TimeStamp, Source.TimeStamp);
	const int32 Total = QuantityBefore + MovedQuantity;
	if (Total > 0)
	{
		Target.Remaining = (Target.GetRemaining(Now) * QuantityBefore + Source.GetRemaining(Now) * MovedQuantity) / Total;
		Target.TimeStamp = Now;
	}
}

// -------------------------------------------------------------------------------------------------------------------- Bag

UQMFragment_Bag::UQMFragment_Bag()
{
	Container.Tag = QMTags::Container_Contents;
	Container.SlotCount = 8;
	Container.AutoPlacePriority = -10;
}

void UQMFragment_Bag::GetContainers(TArray<const FQMContainerConfig*>& OutContainers) const
{
	OutContainers.Add(&Container);
}

void UQMFragment_Bag::PostLoad()
{
	Super::PostLoad();
	Container.Tag = QMTags::Container_Contents;
}

#if WITH_EDITOR
void UQMFragment_Bag::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	Container.Tag = QMTags::Container_Contents;
	Container.bIsEquipment = false;
}
#endif

// ---------------------------------------------------------------------------------------------------------------- Sockets

void UQMFragment_Sockets::GetContainers(TArray<const FQMContainerConfig*>& OutContainers) const
{
	if (!bSocketContainerBuilt)
	{
		SocketContainer = FQMContainerConfig::MakeSlots(QMTags::Container_Sockets, LOCTEXT("SocketsName", "Sockets"), Sockets.Num());
		SocketContainer.NamedSlots = Sockets;
		SocketContainer.StackSizeOverride = 1;
		SocketContainer.AutoPlacePriority = -10;
		SocketContainer.bExcludeFromBulkActions = true;
		bSocketContainerBuilt = true;
	}
	if (SocketContainer.SlotCount > 0)
	{
		OutContainers.Add(&SocketContainer);
	}
}

#if WITH_EDITOR
void UQMFragment_Sockets::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	bSocketContainerBuilt = false;
}
#endif

// --------------------------------------------------------------------------------------------------------- Capacity bonus

void UQMFragment_CapacityBonus::AppendTooltip(const FQMItemInstance& Instance, TArray<FQMTooltipLine>& OutLines) const
{
	const FLinearColor BonusColor(0.45f, 0.85f, 0.5f);
	for (const FQMCapacityModifier& Bonus : Bonuses)
	{
		if (Bonus.BonusSlots != 0)
		{
			OutLines.Emplace(LOCTEXT("TooltipSlots", "Inventory slots"), FText::Format(LOCTEXT("TooltipPlus", "+{0}"), Bonus.BonusSlots), BonusColor);
		}
		if (Bonus.BonusRows != 0)
		{
			OutLines.Emplace(LOCTEXT("TooltipRows", "Inventory rows"), FText::Format(LOCTEXT("TooltipPlus", "+{0}"), Bonus.BonusRows), BonusColor);
		}
		if (Bonus.BonusCarryWeight != 0.f)
		{
			OutLines.Emplace(LOCTEXT("TooltipCarry", "Carry weight"), FText::Format(LOCTEXT("TooltipPlus", "+{0}"), UQMSettings::Get().FormatWeight(Bonus.BonusCarryWeight)), BonusColor);
		}
	}
	Super::AppendTooltip(Instance, OutLines);
}

#undef LOCTEXT_NAMESPACE
