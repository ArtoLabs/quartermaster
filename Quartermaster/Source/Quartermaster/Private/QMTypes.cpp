// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMTypes.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

FString FQMContainerId::ToString() const
{
	const FString TagName = Tag.IsValid() ? Tag.ToString() : TEXT("None");
	return IsNested() ? FString::Printf(TEXT("%s@%s"), *TagName, *OwnerItem.ToString(EGuidFormats::Short)) : TagName;
}

FString FQMSlotRef::ToString() const
{
	return FString::Printf(TEXT("%s[%d]"), *Container.ToString(), Index);
}

FQMOperationResult FQMOperationResult::FromCounts(int32 InRequested, int32 InProcessed, EQMResult FailureCode, const FGuid& InItemId)
{
	FQMOperationResult Result;
	Result.Requested = InRequested;
	Result.Processed = InProcessed;
	Result.ItemId = InItemId;
	Result.Code = InProcessed <= 0 ? FailureCode : (InProcessed < InRequested ? EQMResult::Partial : EQMResult::Success);
	return Result;
}

FQMOperationResult FQMOperationResult::Fail(EQMResult InCode, const FText& InDetail)
{
	FQMOperationResult Result(InCode);
	Result.Detail = InDetail;
	return Result;
}

FText QMText::GetResultText(EQMResult Result)
{
	switch (Result)
	{
	case EQMResult::Success: return LOCTEXT("ResultSuccess", "Done");
	case EQMResult::Partial: return LOCTEXT("ResultPartial", "Only part of the stack fits");
	case EQMResult::Pending: return LOCTEXT("ResultPending", "Waiting for the server");
	case EQMResult::NothingToDo: return LOCTEXT("ResultNothing", "Nothing to do");
	case EQMResult::InvalidRequest: return LOCTEXT("ResultInvalid", "That is not possible");
	case EQMResult::NotAuthority: return LOCTEXT("ResultAuthority", "Only the server can do that");
	case EQMResult::IncompatibleAsset: return LOCTEXT("ResultIncompatible", "This cannot be put in an inventory");
	case EQMResult::ItemNotFound: return LOCTEXT("ResultItemNotFound", "That item is no longer there");
	case EQMResult::ContainerNotFound: return LOCTEXT("ResultContainerNotFound", "That container does not exist");
	case EQMResult::InvalidSlot: return LOCTEXT("ResultInvalidSlot", "It does not fit there");
	case EQMResult::SlotOccupied: return LOCTEXT("ResultOccupied", "Something is in the way");
	case EQMResult::NoSpace: return LOCTEXT("ResultNoSpace", "Not enough space");
	case EQMResult::TooHeavy: return LOCTEXT("ResultTooHeavy", "Too heavy");
	case EQMResult::TooBulky: return LOCTEXT("ResultTooBulky", "Too bulky");
	case EQMResult::CarryLimit: return LOCTEXT("ResultCarryLimit", "You cannot carry more of these");
	case EQMResult::NotAccepted: return LOCTEXT("ResultNotAccepted", "That does not belong there");
	case EQMResult::ItemLocked: return LOCTEXT("ResultItemLocked", "This item is protected");
	case EQMResult::AccessDenied: return LOCTEXT("ResultAccessDenied", "You do not have access");
	case EQMResult::ContainerLocked: return LOCTEXT("ResultContainerLocked", "It is locked");
	case EQMResult::OutOfRange: return LOCTEXT("ResultOutOfRange", "Too far away");
	case EQMResult::InUse: return LOCTEXT("ResultInUse", "Someone else is using it");
	case EQMResult::OnCooldown: return LOCTEXT("ResultCooldown", "Not ready yet");
	case EQMResult::RequirementsNotMet: return LOCTEXT("ResultRequirements", "Requirements not met");
	case EQMResult::NotEnoughItems: return LOCTEXT("ResultNotEnoughItems", "Not enough materials");
	case EQMResult::NotEnoughMoney: return LOCTEXT("ResultNotEnoughMoney", "Not enough money");
	case EQMResult::RateLimited: return LOCTEXT("ResultRateLimited", "Too many actions at once");
	case EQMResult::Cancelled: return LOCTEXT("ResultCancelled", "Cancelled");
	}
	return FText::GetEmpty();
}

#undef LOCTEXT_NAMESPACE
