// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Inventory/QMItemQuery.h"

#include "Items/QMItemDefinition.h"
#include "QMSettings.h"

bool FQMItemQuery::Matches(const FQMItemInstance& Instance) const
{
	if (!Instance.Definition || (Item && Instance.Definition != Item))
	{
		return false;
	}
	if ((Instance.Flags & RequiredFlags) != RequiredFlags || (Instance.Flags & ExcludedFlags) != 0)
	{
		return false;
	}
	if (MinRarity.IsValid())
	{
		const UQMSettings& Settings = UQMSettings::Get();
		if (Settings.GetRarityOrder(Instance.Definition->Rarity) < Settings.GetRarityOrder(MinRarity))
		{
			return false;
		}
	}
	if (!Tags.IsEmpty() || AnyTags.Num() > 0)
	{
		const FGameplayTagContainer AllTags = Instance.GetAllTags();
		if ((!Tags.IsEmpty() && !Tags.Matches(AllTags)) || (AnyTags.Num() > 0 && !AllTags.HasAny(AnyTags)))
		{
			return false;
		}
	}
	return NameContains.IsEmpty() || Instance.GetDisplayName().ToString().Contains(NameContains, ESearchCase::IgnoreCase);
}

FQMItemQuery FQMItemQuery::ForItem(UQMItemDefinition* InItem)
{
	FQMItemQuery Query;
	Query.Item = InItem;
	return Query;
}

FQMItemQuery FQMItemQuery::ForAnyTag(const FGameplayTag& Tag)
{
	FQMItemQuery Query;
	Query.AnyTags.AddTag(Tag);
	return Query;
}
