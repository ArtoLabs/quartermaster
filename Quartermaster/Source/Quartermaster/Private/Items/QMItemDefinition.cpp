// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Items/QMItemDefinition.h"

#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "Items/QMItemFragments.h"
#include "Items/QMItemRegistry.h"
#include "Misc/DataValidation.h"
#include "QMSettings.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

const FPrimaryAssetType UQMItemDefinition::PrimaryAssetType(TEXT("QMItem"));

int32 FQMFootprint::GetCellCount() const
{
	if (Cells.Num() == 0)
	{
		return Size.X * Size.Y;
	}
	int32 Count = 0;
	for (const bool bCovered : Cells)
	{
		Count += bCovered ? 1 : 0;
	}
	return Count;
}

FQMFootprint FQMFootprint::RotatedClockwise() const
{
	FQMFootprint Result;
	Result.Size = FIntPoint(Size.Y, Size.X);
	if (Cells.Num() > 0)
	{
		Result.Cells.SetNumZeroed(Cells.Num());
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				// A cell in row Y ends up in column (Height - 1 - Y).
				Result.Cells[X * Result.Size.X + (Size.Y - 1 - Y)] = Cells[Y * Size.X + X];
			}
		}
	}
	return Result;
}

const UQMItemFragment* UQMItemDefinition::K2_FindFragment(TSubclassOf<UQMItemFragment> FragmentClass) const
{
	for (const TObjectPtr<UQMItemFragment>& Fragment : Fragments)
	{
		if (Fragment && FragmentClass && Fragment->IsA(FragmentClass))
		{
			return Fragment;
		}
	}
	return nullptr;
}

int32 UQMItemDefinition::GetMaxStackSize() const
{
	if (CachedMaxStack <= 0)
	{
		CachedMaxStack = FMath::Max(1, MaxStackSize);
		for (const TObjectPtr<UQMItemFragment>& Fragment : Fragments)
		{
			if (Fragment && Fragment->PreventsStacking())
			{
				CachedMaxStack = 1;
				break;
			}
		}
	}
	return CachedMaxStack;
}

const FGameplayTagContainer& UQMItemDefinition::GetAllTags() const
{
	if (!bTagsCached)
	{
		CachedTags = Tags;
		if (Category.IsValid())
		{
			CachedTags.AddTag(Category);
		}
		if (Rarity.IsValid())
		{
			CachedTags.AddTag(Rarity);
		}
		if (FindFragment<UQMFragment_Currency>())
		{
			// Wallets accept everything that is money, whatever its category says.
			CachedTags.AddTag(QMTags::Category_Currency);
		}
		bTagsCached = true;
	}
	return CachedTags;
}

const FQMRarity& UQMItemDefinition::GetRarityInfo() const
{
	return UQMSettings::Get().GetRarity(Rarity);
}

FLinearColor UQMItemDefinition::GetRarityColor() const
{
	return GetRarityInfo().Color;
}

FName UQMItemDefinition::GetItemId() const
{
	return ItemId.IsNone() ? GetFName() : ItemId;
}

FQMFootprint UQMItemDefinition::GetFootprint(uint8 Rotation) const
{
	FQMFootprint Footprint;
	Footprint.Size = FIntPoint(FMath::Max(1, GridSize.X), FMath::Max(1, GridSize.Y));
	if (GridShape.Num() > 0)
	{
		Footprint.Cells.SetNumZeroed(Footprint.Size.X * Footprint.Size.Y);
		for (int32 Y = 0; Y < FMath::Min(GridShape.Num(), Footprint.Size.Y); ++Y)
		{
			for (int32 X = 0; X < FMath::Min(GridShape[Y].Len(), Footprint.Size.X); ++X)
			{
				Footprint.Cells[Y * Footprint.Size.X + X] = GridShape[Y][X] == TEXT('#');
			}
		}
		// An outline without a single covered cell would let any number of items share the same spot.
		if (Footprint.GetCellCount() == 0)
		{
			Footprint.Cells.Reset();
		}
	}
	for (int32 Turn = 0; Turn < Rotation % 4; ++Turn)
	{
		Footprint = Footprint.RotatedClockwise();
	}
	return Footprint;
}

int32 UQMItemDefinition::GetRotationCount() const
{
	if (!bCanRotate)
	{
		return 1;
	}
	if (GridShape.Num() > 0)
	{
		return 4;
	}
	return GridSize.X != GridSize.Y ? 2 : 1;
}

FQMItemInstance UQMItemDefinition::CreateInstance(int32 Quantity, int32 Level, FRandomStream& Random) const
{
	FQMItemInstance Instance;
	Instance.Id = FGuid::NewGuid();
	Instance.Definition = const_cast<UQMItemDefinition*>(this);
	Instance.Quantity = Quantity;
	Instance.State.Level = Level;
	for (const TObjectPtr<UQMItemFragment>& Fragment : Fragments)
	{
		if (Fragment)
		{
			Fragment->InitializeInstance(Instance, Random);
		}
	}
	return Instance;
}

TSoftClassPtr<AActor> UQMItemDefinition::GetDropActorClass() const
{
	return DropMode == EQMDropMode::Pickup ? TSoftClassPtr<AActor>() : WorldActorClass;
}

FPrimaryAssetId UQMItemDefinition::GetPrimaryAssetId() const
{
	return HasAnyFlags(RF_ClassDefaultObject) ? FPrimaryAssetId() : FPrimaryAssetId(PrimaryAssetType, GetItemId());
}

void UQMItemDefinition::PostLoad()
{
	Super::PostLoad();
	InvalidateCaches();
}

void UQMItemDefinition::InvalidateCaches() const
{
	CachedMaxStack = 0;
	bTagsCached = false;
}

#if WITH_EDITOR
void UQMItemDefinition::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	InvalidateCaches();
	if (UQMItemRegistry* Registry = UQMItemRegistry::Get())
	{
		Registry->RefreshItem(this);
	}
}

void UQMItemDefinition::PostDuplicate(bool bDuplicateForPIE)
{
	Super::PostDuplicate(bDuplicateForPIE);
	if (!bDuplicateForPIE)
	{
		// A copy is a new item: it needs an id of its own and does not take the marked assets away from the original.
		ItemId = GetFName();
		SourceAssets.Reset();
	}
	InvalidateCaches();
}

EDataValidationResult UQMItemDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	const uint32 ErrorsBefore = Context.GetNumErrors();

	if (DisplayName.IsEmpty())
	{
		Context.AddWarning(LOCTEXT("ValidationNoName", "The item has no display name."));
	}
	if (Icon.IsNull())
	{
		Context.AddWarning(LOCTEXT("ValidationNoIcon", "The item has no icon."));
	}
	if (GridShape.Num() > 0)
	{
		if (GridShape.Num() != GridSize.Y || GridShape.ContainsByPredicate([this](const FString& Row) { return Row.Len() != GridSize.X; }))
		{
			Context.AddError(LOCTEXT("ValidationShape", "Grid Shape must have as many rows and columns as Grid Size."));
		}
		else if (!GridShape.ContainsByPredicate([](const FString& Row) { return Row.Contains(TEXT("#")); }))
		{
			Context.AddError(LOCTEXT("ValidationShapeEmpty", "Grid Shape does not cover any cell. Mark covered cells with '#'."));
		}
	}
	if (DropMode == EQMDropMode::Actor && WorldActorClass.IsNull())
	{
		Context.AddError(LOCTEXT("ValidationNoActor", "Drop Mode is Actor, but no World Actor Class is set."));
	}

	if (const UQMItemRegistry* Registry = bInventoryCompatible ? UQMItemRegistry::Get() : nullptr)
	{
		const FSoftObjectPath OwnPath(this);
		const FSoftObjectPath SameId = Registry->FindDefinitionPathById(GetItemId());
		if (!SameId.IsNull() && SameId != OwnPath)
		{
			Context.AddError(FText::Format(LOCTEXT("ValidationSameId", "{0} has the same Item Id. Saved games could not tell the two items apart."), FText::FromString(SameId.GetAssetName())));
		}
		for (const TSoftObjectPtr<UObject>& Source : SourceAssets)
		{
			const FSoftObjectPath Owner = Registry->FindDefinitionPath(Source.ToSoftObjectPath());
			if (!Owner.IsNull() && Owner != OwnPath)
			{
				Context.AddError(FText::Format(LOCTEXT("ValidationSameAsset", "{0} is already marked by {1}. An asset can only belong to one item."), FText::FromString(Source.GetAssetName()), FText::FromString(Owner.GetAssetName())));
			}
		}
	}

	TSet<const UClass*> FragmentClasses;
	bool bPreventsStacking = false;
	for (const TObjectPtr<UQMItemFragment>& Fragment : Fragments)
	{
		if (!Fragment)
		{
			Context.AddWarning(LOCTEXT("ValidationEmptyFragment", "The list of fragments contains an empty entry."));
			continue;
		}
		bool bAlreadyPresent = false;
		FragmentClasses.Add(Fragment->GetClass(), &bAlreadyPresent);
		if (bAlreadyPresent)
		{
			Context.AddWarning(FText::Format(LOCTEXT("ValidationDuplicateFragment", "The item has more than one {0} fragment. Only the first one is used."), Fragment->GetClass()->GetDisplayNameText()));
		}
		bPreventsStacking |= Fragment->PreventsStacking();
		Fragment->ValidateFragment(*this, Context);
	}
	if (bPreventsStacking && MaxStackSize > 1)
	{
		Context.AddWarning(LOCTEXT("ValidationStack", "Max Stack Size has no effect because one of the fragments stores individual data for every copy."));
	}

	return Context.GetNumErrors() > ErrorsBefore ? EDataValidationResult::Invalid : Result;
}
#endif

#undef LOCTEXT_NAMESPACE
