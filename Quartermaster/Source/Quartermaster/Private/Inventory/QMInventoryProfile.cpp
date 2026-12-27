// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Inventory/QMInventoryProfile.h"

#include "Misc/DataValidation.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

UQMInventoryProfile::UQMInventoryProfile()
{
	Layout = FQMInventoryLayout::MakeStorageDefault(24);
}

FPrimaryAssetId UQMInventoryProfile::GetPrimaryAssetId() const
{
	return HasAnyFlags(RF_ClassDefaultObject) ? FPrimaryAssetId() : FPrimaryAssetId(TEXT("QMInventoryProfile"), GetFName());
}

#if WITH_EDITOR
EDataValidationResult UQMInventoryProfile::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	const uint32 ErrorsBefore = Context.GetNumErrors();

	if (Layout.Containers.Num() == 0)
	{
		Context.AddError(LOCTEXT("ValidationNoContainers", "The profile has no containers, so nothing could be stored."));
	}
	TSet<FGameplayTag> UsedTags;
	for (const FQMContainerConfig& Config : Layout.Containers)
	{
		if (!Config.Tag.IsValid())
		{
			Context.AddError(LOCTEXT("ValidationNoTag", "Every container needs a tag."));
			continue;
		}
		bool bAlreadyUsed = false;
		UsedTags.Add(Config.Tag, &bAlreadyUsed);
		if (bAlreadyUsed)
		{
			Context.AddError(FText::Format(LOCTEXT("ValidationDuplicateTag", "Two containers use the tag {0}."), FText::FromName(Config.Tag.GetTagName())));
		}
		if (Config.bIsEquipment && Config.NamedSlots.ContainsByPredicate([](const FQMSlotDefinition& Slot) { return !Slot.SlotTag.IsValid(); }))
		{
			Context.AddError(FText::Format(LOCTEXT("ValidationSlotTag", "Every slot of the equipment container {0} needs a slot tag."), FText::FromName(Config.Tag.GetTagName())));
		}
	}
	return Context.GetNumErrors() > ErrorsBefore ? EDataValidationResult::Invalid : Result;
}
#endif

#undef LOCTEXT_NAMESPACE
