// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Loot/QMLootTable.h"

#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemCondition.h"
#include "Items/QMItemDefinition.h"
#include "Misc/DataValidation.h"
#include "QMTags.h"
#include "QuartermasterModule.h"

#if WITH_EDITOR
#include "Logging/MessageLog.h"
#endif

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	/** Tables can refer to other tables. This stops tables that refer to each other. */
	constexpr int32 MaxTableDepth = 8;

	bool IsAvailable(const FQMLootEntry& Entry, int32 Level, UQMInventoryComponent* Looter)
	{
		if (Level < Entry.MinLevel || (Entry.MaxLevel > 0 && Level > Entry.MaxLevel) || (!Entry.Item && !Entry.Table))
		{
			return false;
		}
		return !Looter || UQMItemCondition::AreAllMet(Entry.Conditions, Looter->GetAvatar(), Looter);
	}
}

TArray<FQMItemInstance> UQMLootTable::Roll(int32 Level, float Luck, int32 Seed, UQMInventoryComponent* Looter) const
{
	FRandomStream Random(Seed != 0 ? Seed : FMath::Rand());
	TArray<FQMItemInstance> Items;
	RollInto(Random, Level, Luck, Looter, Items);
	return Items;
}

void UQMLootTable::RollInto(FRandomStream& Random, int32 Level, float Luck, UQMInventoryComponent* Looter, TArray<FQMItemInstance>& OutItems) const
{
	const float TotalLuck = Luck + (Looter ? Looter->GetModifiedStat(QMTags::Stat_Luck) : 0.f);
	RollRecursive(Random, Level, TotalLuck, Looter, OutItems, 0);
}

void UQMLootTable::RollRecursive(FRandomStream& Random, int32 Level, float Luck, UQMInventoryComponent* Looter, TArray<FQMItemInstance>& OutItems, int32 Depth) const
{
	if (Depth >= MaxTableDepth)
	{
		UE_LOG(LogQuartermaster, Warning, TEXT("Loot table %s is nested too deeply. Do two tables refer to each other?"), *GetPathName());
		return;
	}

	const auto Give = [&](const FQMLootEntry& Entry)
	{
		const int32 Quantity = Random.RandRange(FMath::Min(Entry.MinQuantity, Entry.MaxQuantity), FMath::Max(Entry.MinQuantity, Entry.MaxQuantity));
		if (Entry.Table)
		{
			for (int32 Repeat = 0; Repeat < Quantity; ++Repeat)
			{
				Entry.Table->RollRecursive(Random, Level, Luck, Looter, OutItems, Depth + 1);
			}
		}
		if (Entry.Item && Quantity > 0)
		{
			// Items with random stats are rolled one by one, so that no two of them are the same.
			const int32 UnitsPerInstance = Entry.Item->GetMaxStackSize() > 1 ? Quantity : 1;
			for (int32 Given = 0; Given < Quantity; Given += UnitsPerInstance)
			{
				OutItems.Add(Entry.Item->CreateInstance(UnitsPerInstance, Level, Random));
			}
		}
	};

	for (const FQMLootPool& Pool : Pools)
	{
		if (Pool.Chance < 1.f && Random.FRand() >= Pool.Chance)
		{
			continue;
		}

		struct FCandidate
		{
			const FQMLootEntry* Entry;
			float Weight;
		};
		TArray<FCandidate> Candidates;
		for (const FQMLootEntry& Entry : Pool.Entries)
		{
			const float Weight = Entry.Weight * FMath::Max(0.f, 1.f + Entry.WeightPerLuck * Luck);
			if (IsAvailable(Entry, Level, Looter) && (Weight > 0.f || Pool.bGiveAll))
			{
				Candidates.Add({ &Entry, Weight });
			}
		}
		if (Pool.bGiveAll)
		{
			for (const FCandidate& Candidate : Candidates)
			{
				Give(*Candidate.Entry);
			}
			continue;
		}

		const int32 Rolls = Random.RandRange(FMath::Min(Pool.MinRolls, Pool.MaxRolls), FMath::Max(Pool.MinRolls, Pool.MaxRolls));
		for (int32 RollIndex = 0; RollIndex < Rolls && Candidates.Num() > 0; ++RollIndex)
		{
			float Total = FMath::Max(0.f, Pool.NothingWeight);
			for (const FCandidate& Candidate : Candidates)
			{
				Total += Candidate.Weight;
			}
			float Pick = Random.FRand() * Total;
			for (int32 Index = 0; Index < Candidates.Num(); ++Index)
			{
				Pick -= Candidates[Index].Weight;
				if (Pick < 0.f)
				{
					Give(*Candidates[Index].Entry);
					if (!Pool.bAllowDuplicates)
					{
						Candidates.RemoveAt(Index);
					}
					break;
				}
			}
		}
	}
}

FPrimaryAssetId UQMLootTable::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("QuartermasterLootTable"), GetFName());
}

#if WITH_EDITOR
void UQMLootTable::Simulate()
{
	constexpr int32 RollCount = 1000;
	TMap<const UQMItemDefinition*, int32> Units;
	TMap<const UQMItemDefinition*, int32> Hits;
	FRandomStream Random(FMath::Rand());
	for (int32 Index = 0; Index < RollCount; ++Index)
	{
		TArray<FQMItemInstance> Items;
		RollInto(Random, 0, 0.f, nullptr, Items);
		TSet<const UQMItemDefinition*> Seen;
		for (const FQMItemInstance& Item : Items)
		{
			Units.FindOrAdd(Item.Definition) += Item.Quantity;
			Seen.Add(Item.Definition);
		}
		for (const UQMItemDefinition* Item : Seen)
		{
			++Hits.FindOrAdd(Item);
		}
	}
	Hits.ValueSort([](int32 A, int32 B) { return A > B; });

	FMessageLog Log("LogQuartermaster");
	Log.Info(FText::Format(LOCTEXT("SimulationTitle", "{0}: {1} rolls at level 0 without luck"), FText::FromString(GetName()), FText::AsNumber(RollCount)));
	for (const TPair<const UQMItemDefinition*, int32>& Hit : Hits)
	{
		FNumberFormattingOptions Options;
		Options.SetMaximumFractionalDigits(2);
		Log.Info(FText::Format(LOCTEXT("SimulationLine", "{0}: found in {1}% of all rolls, {2} units per roll"), Hit.Key->DisplayName, FText::AsNumber(100.0 * Hit.Value / RollCount, &Options),
			FText::AsNumber(static_cast<double>(Units[Hit.Key]) / RollCount, &Options)));
	}
	Log.Open(EMessageSeverity::Info, true);
}

EDataValidationResult UQMLootTable::IsDataValid(FDataValidationContext& Context) const
{
	for (int32 PoolIndex = 0; PoolIndex < Pools.Num(); ++PoolIndex)
	{
		const FQMLootPool& Pool = Pools[PoolIndex];
		const FText PoolName = Pool.Name.IsNone() ? FText::AsNumber(PoolIndex) : FText::FromName(Pool.Name);
		if (Pool.Entries.Num() == 0)
		{
			Context.AddWarning(FText::Format(LOCTEXT("LootEmptyPool", "Pool {0} has no entries."), PoolName));
		}
		for (const FQMLootEntry& Entry : Pool.Entries)
		{
			if (!Entry.Item && !Entry.Table)
			{
				Context.AddError(FText::Format(LOCTEXT("LootEmptyEntry", "Pool {0} has an entry without an item or a table."), PoolName));
			}
			if (Entry.Table == this)
			{
				Context.AddError(FText::Format(LOCTEXT("LootRecursion", "Pool {0} rolls the table it belongs to."), PoolName));
			}
			if (Entry.MinQuantity > Entry.MaxQuantity)
			{
				Context.AddWarning(FText::Format(LOCTEXT("LootQuantities", "Pool {0} has an entry whose minimum quantity is larger than its maximum."), PoolName));
			}
		}
	}
	Super::IsDataValid(Context);
	return Context.GetNumErrors() > 0 ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
}
#endif

#undef LOCTEXT_NAMESPACE
