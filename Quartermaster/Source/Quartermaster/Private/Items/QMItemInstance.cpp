// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Items/QMItemInstance.h"

#include "Items/QMItemDefinition.h"
#include "QMSettings.h"
#include "QMTags.h"

float FQMItemState::GetStat(const FGameplayTag& Tag, float DefaultValue) const
{
	const FQMStat* Stat = Stats.FindByPredicate([&Tag](const FQMStat& Candidate) { return Candidate.Tag == Tag; });
	return Stat ? Stat->Value : DefaultValue;
}

bool FQMItemState::HasStat(const FGameplayTag& Tag) const
{
	return Stats.ContainsByPredicate([&Tag](const FQMStat& Candidate) { return Candidate.Tag == Tag; });
}

void FQMItemState::SetStat(const FGameplayTag& Tag, float Value)
{
	if (FQMStat* Stat = Stats.FindByPredicate([&Tag](const FQMStat& Candidate) { return Candidate.Tag == Tag; }))
	{
		Stat->Value = Value;
	}
	else if (Tag.IsValid())
	{
		Stats.Emplace(Tag, Value);
	}
}

void FQMItemState::RemoveStat(const FGameplayTag& Tag)
{
	Stats.RemoveAll([&Tag](const FQMStat& Candidate) { return Candidate.Tag == Tag; });
}

const FString* FQMItemState::FindCustomValue(FName Key) const
{
	const FQMCustomValue* Entry = CustomData.FindByPredicate([Key](const FQMCustomValue& Candidate) { return Candidate.Key == Key; });
	return Entry ? &Entry->Value : nullptr;
}

void FQMItemState::SetCustomValue(FName Key, const FString& Value)
{
	const int32 Index = CustomData.IndexOfByPredicate([Key](const FQMCustomValue& Candidate) { return Candidate.Key == Key; });
	if (Index != INDEX_NONE && Value.IsEmpty())
	{
		CustomData.RemoveAt(Index);
	}
	else if (Index != INDEX_NONE)
	{
		CustomData[Index].Value = Value;
	}
	else if (!Value.IsEmpty())
	{
		CustomData.Add({ Key, Value });
	}
}

bool FQMItemState::IsEquivalent(const FQMItemState& Other) const
{
	if (Stats.Num() != Other.Stats.Num() || Affixes.Num() != Other.Affixes.Num() || CustomData.Num() != Other.CustomData.Num()
		|| Level != Other.Level || BoundTo != Other.BoundTo || CustomName != Other.CustomName || Tags != Other.Tags || ActorData != Other.ActorData)
	{
		return false;
	}
	// The order in which values were added does not matter.
	for (const FQMStat& Stat : Stats)
	{
		if (!Other.HasStat(Stat.Tag) || !FMath::IsNearlyEqual(Stat.Value, Other.GetStat(Stat.Tag), UE_KINDA_SMALL_NUMBER))
		{
			return false;
		}
	}
	for (const FQMStatModifier& Affix : Affixes)
	{
		if (!Other.Affixes.Contains(Affix))
		{
			return false;
		}
	}
	for (const FQMCustomValue& Entry : CustomData)
	{
		const FString* OtherValue = Other.FindCustomValue(Entry.Key);
		if (!OtherValue || *OtherValue != Entry.Value)
		{
			return false;
		}
	}
	return true;
}

FText FQMItemInstance::GetDisplayName() const
{
	if (!State.CustomName.IsEmpty())
	{
		return FText::AsCultureInvariant(State.CustomName);
	}
	return Definition ? Definition->DisplayName : FText::GetEmpty();
}

float FQMItemInstance::GetStackWeight() const
{
	return Definition ? Definition->Weight * Quantity : 0.f;
}

float FQMItemInstance::GetStackVolume() const
{
	return Definition ? Definition->Volume * Quantity : 0.f;
}

float FQMItemInstance::GetUnitValue() const
{
	if (!Definition)
	{
		return 0.f;
	}
	float Value = Definition->BaseValue * Definition->GetRarityInfo().ValueMultiplier;
	for (const TObjectPtr<UQMItemFragment>& Fragment : Definition->Fragments)
	{
		if (Fragment)
		{
			Fragment->ModifyValue(*this, Value);
		}
	}
	return FMath::Max(0.f, Value);
}

FGameplayTagContainer FQMItemInstance::GetAllTags() const
{
	FGameplayTagContainer Result = Definition ? Definition->GetAllTags() : FGameplayTagContainer();
	Result.AppendTags(State.Tags);
	return Result;
}

bool FQMItemInstance::CanStackWith(const FQMItemInstance& Other) const
{
	if (!Definition || Definition != Other.Definition || Definition->GetMaxStackSize() <= 1 || !State.IsEquivalent(Other.State))
	{
		return false;
	}
	for (const TObjectPtr<UQMItemFragment>& Fragment : Definition->Fragments)
	{
		if (Fragment && !Fragment->CanStack(*this, Other))
		{
			return false;
		}
	}
	return true;
}

float FQMItemInstance::GetDurabilityFraction() const
{
	const float Max = State.GetStat(QMTags::Stat_MaxDurability, 0.f);
	return Max > 0.f ? FMath::Clamp(State.GetStat(QMTags::Stat_Durability, Max) / Max, 0.f, 1.f) : 1.f;
}

bool FQMItemInstance::IsBroken() const
{
	return State.HasStat(QMTags::Stat_MaxDurability) && State.GetStat(QMTags::Stat_Durability) <= 0.f;
}

void FQMItemInstance::GetStatModifiers(TArray<FQMStatModifier>& OutModifiers) const
{
	if (!Definition || IsBroken())
	{
		return;
	}
	for (const TObjectPtr<UQMItemFragment>& Fragment : Definition->Fragments)
	{
		if (Fragment)
		{
			Fragment->GetStatModifiers(*this, OutModifiers);
		}
	}
	OutModifiers.Append(State.Affixes);
}
