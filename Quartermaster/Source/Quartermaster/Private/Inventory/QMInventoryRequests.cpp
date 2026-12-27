// Copyright 2026 ArtoLabs. All Rights Reserved.

// The part of the inventory component that carries the wishes of a player to the server and back.

#include "Inventory/QMInventoryComponent.h"

#include "Crafting/QMCraftingComponent.h"
#include "Crafting/QMRecipe.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "QMSettings.h"
#include "Trade/QMTradeSession.h"
#include "Trade/QMVendorComponent.h"
#include "World/QMInteractable.h"
#include "World/QMWorldSubsystem.h"

namespace
{
	/** Longest text a request may carry. */
	constexpr int32 MaxTextLength = 256;
}

// --------------------------------------------------------------------------------------------------------------- Shortcuts

int32 UQMInventoryComponent::RequestMove(UQMInventoryComponent* Source, FGuid ItemId, UQMInventoryComponent* Target, const FQMSlotRef& Slot, int32 Quantity, int32 Rotation)
{
	FQMRequest Request(EQMRequestType::Move);
	Request.Source = Source;
	Request.ItemId = ItemId;
	Request.Target = Target;
	Request.Slot = Slot;
	Request.Quantity = Quantity;
	Request.Rotation = static_cast<int8>(Rotation < 0 ? -1 : Rotation % 4);
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestTransfer(UQMInventoryComponent* Source, FGuid ItemId, UQMInventoryComponent* Target, int32 Quantity)
{
	FQMRequest Request(EQMRequestType::Transfer);
	Request.Source = Source;
	Request.ItemId = ItemId;
	Request.Target = Target;
	Request.Quantity = Quantity;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestTransferAll(UQMInventoryComponent* Source, UQMInventoryComponent* Target)
{
	FQMRequest Request(EQMRequestType::TransferAll);
	Request.Source = Source;
	Request.Target = Target;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestStoreMatching(UQMInventoryComponent* Target)
{
	FQMRequest Request(EQMRequestType::StoreMatching);
	Request.Target = Target;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestStoreNearby()
{
	return SubmitRequest(FQMRequest(EQMRequestType::StoreNearby));
}

int32 UQMInventoryComponent::RequestSplit(UQMInventoryComponent* Source, FGuid ItemId, int32 Quantity)
{
	FQMRequest Request(EQMRequestType::Split);
	Request.Source = Source;
	Request.ItemId = ItemId;
	Request.Quantity = Quantity;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestSort(UQMInventoryComponent* Target, const FQMContainerId& Container, EQMSortMode Mode, bool bReverse)
{
	FQMRequest Request(EQMRequestType::Sort);
	Request.Target = Target;
	Request.Slot.Container = Container;
	Request.Parameter = static_cast<int32>(Mode) | (bReverse ? 0x100 : 0);
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestConsolidate(UQMInventoryComponent* Target, const FQMContainerId& Container)
{
	FQMRequest Request(EQMRequestType::Consolidate);
	Request.Target = Target;
	Request.Slot.Container = Container;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestUse(FGuid ItemId, const FGuid& TargetItem)
{
	FQMRequest Request(EQMRequestType::Use);
	Request.ItemId = ItemId;
	Request.OtherItemId = TargetItem;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestEquip(UQMInventoryComponent* Source, FGuid ItemId, int32 SlotIndex)
{
	FQMRequest Request(EQMRequestType::Equip);
	Request.Source = Source;
	Request.ItemId = ItemId;
	Request.Parameter = SlotIndex;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestUnequip(FGuid ItemId)
{
	FQMRequest Request(EQMRequestType::Unequip);
	Request.ItemId = ItemId;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestDrop(FGuid ItemId, int32 Quantity)
{
	FQMRequest Request(EQMRequestType::Drop);
	Request.ItemId = ItemId;
	Request.Quantity = Quantity;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestDestroy(FGuid ItemId, int32 Quantity)
{
	FQMRequest Request(EQMRequestType::Destroy);
	Request.ItemId = ItemId;
	Request.Quantity = Quantity;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestPickUp(AActor* Actor)
{
	FQMRequest Request(EQMRequestType::PickUp);
	Request.Subject = Actor;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestSetFlag(FGuid ItemId, EQMItemFlags Flag, bool bSet)
{
	FQMRequest Request(EQMRequestType::SetFlag);
	Request.ItemId = ItemId;
	Request.Parameter = static_cast<int32>(Flag);
	Request.Quantity = bSet ? 1 : 0;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestRename(FGuid ItemId, const FString& NewName)
{
	FQMRequest Request(EQMRequestType::Rename);
	Request.ItemId = ItemId;
	Request.Text = NewName.Left(32);
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestSalvage(FGuid ItemId)
{
	FQMRequest Request(EQMRequestType::Salvage);
	Request.ItemId = ItemId;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestRepair(FGuid ItemId)
{
	FQMRequest Request(EQMRequestType::Repair);
	Request.ItemId = ItemId;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestAssignQuickSlot(int32 SlotIndex, FGuid ItemId)
{
	FQMRequest Request(EQMRequestType::AssignQuickSlot);
	Request.Parameter = SlotIndex;
	Request.ItemId = ItemId;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestUseQuickSlot(int32 SlotIndex)
{
	FQMRequest Request(EQMRequestType::UseQuickSlot);
	Request.Parameter = SlotIndex;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestOpen(UQMInventoryComponent* Target)
{
	FQMRequest Request(EQMRequestType::Open);
	Request.Target = Target;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestClose(UQMInventoryComponent* Target)
{
	FQMRequest Request(EQMRequestType::Close);
	Request.Target = Target;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestInteract(AActor* Actor, bool bAlternate)
{
	FQMRequest Request(EQMRequestType::Interact);
	Request.Subject = Actor;
	Request.Parameter = bAlternate ? 1 : 0;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestCraft(UQMCraftingComponent* Station, UQMRecipe* Recipe, int32 Quantity)
{
	FQMRequest Request(EQMRequestType::Craft);
	Request.Subject = Station;
	Request.Asset = Recipe;
	Request.Quantity = Quantity;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestCancelCraft(UQMCraftingComponent* Station, int32 JobId)
{
	FQMRequest Request(EQMRequestType::CancelCraft);
	Request.Subject = Station;
	Request.Parameter = JobId;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestBuy(UQMVendorComponent* Vendor, FGuid ItemId, int32 Quantity, int64 ExpectedPrice)
{
	FQMRequest Request(EQMRequestType::Buy);
	Request.Subject = Vendor;
	Request.ItemId = ItemId;
	Request.Quantity = Quantity;
	Request.Price = ExpectedPrice;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestSell(UQMVendorComponent* Vendor, FGuid ItemId, int32 Quantity, int64 ExpectedPrice)
{
	FQMRequest Request(EQMRequestType::Sell);
	Request.Subject = Vendor;
	Request.ItemId = ItemId;
	Request.Quantity = Quantity;
	Request.Price = ExpectedPrice;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestSellJunk(UQMVendorComponent* Vendor)
{
	FQMRequest Request(EQMRequestType::SellJunk);
	Request.Subject = Vendor;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestBuyBack(UQMVendorComponent* Vendor, FGuid ItemId)
{
	FQMRequest Request(EQMRequestType::BuyBack);
	Request.Subject = Vendor;
	Request.ItemId = ItemId;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestTrade(UQMInventoryComponent* OtherPlayer)
{
	FQMRequest Request(EQMRequestType::TradeInvite);
	Request.Target = OtherPlayer;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestAnswerTrade(AQMTradeSession* Trade, bool bAccept)
{
	FQMRequest Request(EQMRequestType::TradeRespond);
	Request.Subject = Trade;
	Request.Parameter = bAccept ? 1 : 0;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestOfferItem(AQMTradeSession* Trade, FGuid ItemId, int32 Quantity)
{
	FQMRequest Request(EQMRequestType::TradeOffer);
	Request.Subject = Trade;
	Request.ItemId = ItemId;
	Request.Quantity = Quantity;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestWithdrawOffer(AQMTradeSession* Trade, FGuid ItemId)
{
	FQMRequest Request(EQMRequestType::TradeWithdraw);
	Request.Subject = Trade;
	Request.ItemId = ItemId;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestAcceptTrade(AQMTradeSession* Trade, bool bAccept)
{
	FQMRequest Request(EQMRequestType::TradeAccept);
	Request.Subject = Trade;
	Request.Quantity = bAccept ? 1 : 0;
	Request.Parameter = Trade ? Trade->GetRevision() : 0;
	return SubmitRequest(Request);
}

int32 UQMInventoryComponent::RequestCancelTrade(AQMTradeSession* Trade)
{
	FQMRequest Request(EQMRequestType::TradeCancel);
	Request.Subject = Trade;
	return SubmitRequest(Request);
}

// ------------------------------------------------------------------------------------------------------------ Transmission

int32 UQMInventoryComponent::SubmitRequest(FQMRequest Request)
{
	Request.RequestId = NextRequestId++;
	Request.Quantity = FMath::Max(0, Request.Quantity);
	Request.Text = Request.Text.Left(MaxTextLength);
	if (HasInventoryAuthority())
	{
		const FQMOperationResult Result = ExecuteRequest(Request);
		OnRequestCompleted.Broadcast(Request.RequestId, Result);
	}
	else
	{
		if (Request.Type == EQMRequestType::Move && UQMSettings::Get().bPredictMoves)
		{
			PredictMove(Request);
		}
		ServerSubmitRequest(Request);
	}
	return Request.RequestId;
}

bool UQMInventoryComponent::ServerSubmitRequest_Validate(const FQMRequest& Request)
{
	// Submit Request never produces such values, so only a manipulated client can send them.
	return Request.Quantity >= 0 && Request.Text.Len() <= MaxTextLength;
}

void UQMInventoryComponent::ServerSubmitRequest_Implementation(const FQMRequest& Request)
{
	const FQMOperationResult Result = ConsumeRequestBudget() ? ExecuteRequest(Request) : FQMOperationResult(EQMResult::RateLimited);
	ClientRequestCompleted(Request.RequestId, Result);
}

void UQMInventoryComponent::ClientRequestCompleted_Implementation(int32 RequestId, const FQMOperationResult& Result)
{
	ResolvePrediction(RequestId, Result.Succeeded() || Result.Code == EQMResult::NothingToDo);
	OnRequestCompleted.Broadcast(RequestId, Result);
}

void UQMInventoryComponent::ClientNotifyReceived_Implementation(UQMItemDefinition* Item, int32 Quantity, EQMAcquireReason Reason)
{
	HandleReceivedLocally(Item, Quantity, Reason);
}

void UQMInventoryComponent::ClientNotifyUsed_Implementation(UQMItemDefinition* Item)
{
	const UQMFragment_Usable* Usable = Item ? Item->FindFragment<UQMFragment_Usable>() : nullptr;
	if (Usable)
	{
		PlaySoundOnAvatar(Usable->UseSound);
		FQMItemInstance Used;
		Used.Definition = Item;
		Used.Quantity = 1;
		OnItemUsed.Broadcast(this, Used, 1);
	}
}

void UQMInventoryComponent::ClientNotifyLost_Implementation(UQMItemDefinition* Item, int32 Quantity, bool bSpoiled)
{
	if (Item)
	{
		FQMItemInstance Lost;
		Lost.Definition = Item;
		Lost.Quantity = Quantity;
		(bSpoiled ? OnItemSpoiled : OnItemBroken).Broadcast(this, Lost, Quantity);
	}
}

void UQMInventoryComponent::OpenScreen(UObject* Subject)
{
	if (IsLocallyControlled())
	{
		OnScreenRequested.Broadcast(this, Subject);
	}
	else if (BelongsToPlayer())
	{
		ClientOpenScreen(Subject);
	}
}

void UQMInventoryComponent::CloseScreen(UObject* Subject)
{
	if (IsLocallyControlled())
	{
		OnScreenClosed.Broadcast(this, Subject);
	}
	else if (BelongsToPlayer())
	{
		ClientCloseScreen(Subject);
	}
}

void UQMInventoryComponent::ClientSetUsing_Implementation(UQMInventoryComponent* Opened, bool bUsing)
{
	if (Opened)
	{
		SetUsing(*Opened, bUsing);
	}
}

void UQMInventoryComponent::ClientOpenScreen_Implementation(UObject* Subject)
{
	if (Subject)
	{
		OnScreenRequested.Broadcast(this, Subject);
	}
}

void UQMInventoryComponent::ClientCloseScreen_Implementation(UObject* Subject)
{
	OnScreenClosed.Broadcast(this, Subject);
}

bool UQMInventoryComponent::ConsumeRequestBudget()
{
	const float Rate = static_cast<float>(FMath::Max(1, UQMSettings::Get().MaxRequestsPerSecond));
	const double Now = GetWorld()->GetRealTimeSeconds();
	RequestBudget = LastRequestTime > 0.0 ? FMath::Min(Rate, RequestBudget + static_cast<float>(Now - LastRequestTime) * Rate) : Rate;
	LastRequestTime = Now;
	if (RequestBudget < 1.f)
	{
		return false;
	}
	RequestBudget -= 1.f;
	return true;
}

// --------------------------------------------------------------------------------------------------------------- Execution

EQMResult UQMInventoryComponent::CheckRequestAccess(UQMInventoryComponent* Inventory, EQMAccess Access)
{
	if (!Inventory)
	{
		return EQMResult::InvalidRequest;
	}
	if (Inventory == this)
	{
		return EQMResult::Success;
	}
	// Looking into a container comes first. This keeps clients from guessing the ids of items in chests they never opened.
	return Inventory->IsUsedBy(this) ? Inventory->CheckAccess(this, Access) : EQMResult::AccessDenied;
}

FQMOperationResult UQMInventoryComponent::ExecuteRequest(const FQMRequest& Request)
{
	const FActingUserScope Scope(this);
	UQMInventoryComponent* Source = Request.Source ? ToRawPtr(Request.Source) : this;
	UQMInventoryComponent* Target = Request.Target ? ToRawPtr(Request.Target) : this;
	AActor* SubjectActor = Cast<AActor>(Request.Subject);
	if (!SubjectActor)
	{
		const UActorComponent* SubjectComponent = Cast<UActorComponent>(Request.Subject);
		SubjectActor = SubjectComponent ? SubjectComponent->GetOwner() : nullptr;
	}

	const auto CheckBoth = [this, Source, Target]
	{
		if (Source == Target)
		{
			// Rearranging a container changes it, so looking at it is not enough.
			const EQMResult Deposit = CheckRequestAccess(Source, EQMAccess::Deposit);
			return Deposit == EQMResult::Success ? Deposit : CheckRequestAccess(Source, EQMAccess::Withdraw);
		}
		const EQMResult Withdraw = CheckRequestAccess(Source, EQMAccess::Withdraw);
		return Withdraw != EQMResult::Success ? Withdraw : CheckRequestAccess(Target, EQMAccess::Deposit);
	};
	const auto IsSubjectInReach = [this, SubjectActor]
	{
		return SubjectActor && GetDistanceBetween(GetAvatar(), SubjectActor) <= UQMSettings::Get().AccessDistance;
	};

	EQMResult Access = EQMResult::Success;
	switch (Request.Type)
	{
	case EQMRequestType::Move:
		Access = CheckBoth();
		return Access != EQMResult::Success ? FQMOperationResult(Access) : Source->MoveItem(Request.ItemId, Target, Request.Slot, Request.Quantity, Request.Rotation);

	case EQMRequestType::Transfer:
		Access = CheckBoth();
		return Access != EQMResult::Success ? FQMOperationResult(Access) : Source->TransferItem(Request.ItemId, Target, Request.Quantity);

	case EQMRequestType::TransferAll:
		Access = CheckBoth();
		return Access != EQMResult::Success ? FQMOperationResult(Access) : Source->TransferAll(Target);

	case EQMRequestType::StoreMatching:
		Access = CheckRequestAccess(Target, EQMAccess::Deposit);
		return Access != EQMResult::Success ? FQMOperationResult(Access) : StoreMatchingItems(Target);

	case EQMRequestType::StoreNearby:
	{
		int32 Requested = 0;
		int32 Moved = 0;
		if (UQMWorldSubsystem* Subsystem = UQMWorldSubsystem::Get(this))
		{
			for (UQMInventoryComponent* Container : Subsystem->FindUsableContainers(*this, UQMSettings::Get().AccessDistance, EQMAccess::Deposit))
			{
				const FQMOperationResult Result = StoreMatchingItems(Container);
				Requested += Result.Requested;
				Moved += Result.Processed;
			}
		}
		return FQMOperationResult::FromCounts(Requested, Moved, EQMResult::NothingToDo);
	}

	case EQMRequestType::Split:
		Target = Source;
		Access = CheckRequestAccess(Source, EQMAccess::Deposit);
		return Access != EQMResult::Success ? FQMOperationResult(Access) : Source->SplitStack(Request.ItemId, Request.Quantity);

	case EQMRequestType::Sort:
	{
		Access = CheckRequestAccess(Target, EQMAccess::Deposit);
		const int32 Mode = FMath::Clamp(Request.Parameter & 0xFF, 0, static_cast<int32>(EQMSortMode::Durability));
		return Access != EQMResult::Success ? FQMOperationResult(Access) : Target->SortContainer(Request.Slot.Container, static_cast<EQMSortMode>(Mode), (Request.Parameter & 0x100) != 0);
	}

	case EQMRequestType::Consolidate:
		Access = CheckRequestAccess(Target, EQMAccess::Deposit);
		return Access != EQMResult::Success ? FQMOperationResult(Access) : Target->ConsolidateStacks(Request.Slot.Container);

	case EQMRequestType::Use:
		return UseItem(Request.ItemId, Request.OtherItemId);

	case EQMRequestType::Equip:
		Access = CheckRequestAccess(Source, EQMAccess::Withdraw);
		return Access != EQMResult::Success ? FQMOperationResult(Access) : Source->EquipInto(*this, Request.ItemId, Request.Parameter);

	case EQMRequestType::Unequip:
		return UnequipItem(Request.ItemId);

	case EQMRequestType::Drop:
		return DropItem(Request.ItemId, Request.Quantity);

	case EQMRequestType::Destroy:
		return DestroyItem(Request.ItemId, Request.Quantity);

	case EQMRequestType::PickUp:
		return IsSubjectInReach() ? PickUpActor(SubjectActor) : FQMOperationResult(EQMResult::OutOfRange);

	case EQMRequestType::SetFlag:
	{
		// Reserving items is up to the server.
		constexpr EQMItemFlags PlayerFlags = EQMItemFlags::New | EQMItemFlags::Favorite | EQMItemFlags::Locked | EQMItemFlags::Junk;
		return SetItemFlag(Request.ItemId, static_cast<EQMItemFlags>(static_cast<uint8>(Request.Parameter)) & PlayerFlags, Request.Quantity != 0);
	}

	case EQMRequestType::Rename:
		return RenameItem(Request.ItemId, Request.Text);

	case EQMRequestType::Salvage:
		return SalvageItem(Request.ItemId);

	case EQMRequestType::Repair:
		return RepairItem(Request.ItemId);

	case EQMRequestType::AssignQuickSlot:
		return AssignQuickSlot(Request.Parameter, Request.ItemId);

	case EQMRequestType::UseQuickSlot:
		return UseQuickSlot(Request.Parameter);

	case EQMRequestType::Open:
		return Target != this ? Target->OpenFor(this) : FQMOperationResult(EQMResult::InvalidRequest);

	case EQMRequestType::Close:
		Target->CloseFor(this);
		return FQMOperationResult(EQMResult::Success);

	case EQMRequestType::Interact:
		return IsSubjectInReach() ? QMInteraction::Execute(SubjectActor, this, Request.Parameter != 0) : FQMOperationResult(EQMResult::OutOfRange);

	case EQMRequestType::TradeInvite:
		return InviteToTrade(Request.Target);

	default:
		break;
	}

	// Vendors, crafting stations and trades look after themselves.
	IQMRequestHandler* Handler = Cast<IQMRequestHandler>(Request.Subject);
	if (!Handler)
	{
		return FQMOperationResult(EQMResult::InvalidRequest);
	}
	return Handler->HandleRequest(*this, Request);
}

// -------------------------------------------------------------------------------------------------------------- Prediction

void UQMInventoryComponent::PredictMove(const FQMRequest& Request)
{
	const FQMInventoryEntry* Entry = FindEntry(Request.ItemId);
	const bool bOwnInventory = (!Request.Source || Request.Source == this) && (!Request.Target || Request.Target == this);
	if (!bOwnInventory || !Entry || !Entry->Item.Definition || (Request.Quantity > 0 && Request.Quantity < Entry->Item.Quantity) || Entry->Item.HasFlag(EQMItemFlags::Reserved))
	{
		return;
	}
	const FQMContainerConfig* Config = FindContainer(Request.Slot.Container);
	const FQMContainerConfig* CurrentConfig = FindContainer(Entry->Slot.Container);
	if (!Config || !CurrentConfig || Config->bIsEquipment || CurrentConfig->bIsEquipment || Config->IsUnlimitedList())
	{
		// Equipping has side effects. It is not worth guessing them.
		return;
	}
	const bool bGrid = Config->Layout == EQMContainerLayout::Grid;
	const uint8 Rotation = bGrid && Entry->Item.Definition->GetRotationCount() > 1 ? static_cast<uint8>(Request.Rotation < 0 ? Entry->Rotation : Request.Rotation) : 0;
	const TArray<FGuid> Ignored = { Request.ItemId };
	const TArray<FGuid> Blockers = FindBlockers(Request.Slot, bGrid ? Entry->Item.Definition->GetFootprint(Rotation) : FQMFootprint(), Ignored);

	const auto Apply = [this, &Request](const FGuid& ItemId, const FQMSlotRef& Slot, uint8 NewRotation)
	{
		FQMInventoryEntry* Moved = const_cast<FQMInventoryEntry*>(FindEntry(ItemId));
		PredictedMoves.Add({ Request.RequestId, ItemId, Moved->Slot, Slot, Moved->Rotation });
		Moved->Slot = Slot;
		Moved->Rotation = NewRotation;
		TouchedItems.Add(ItemId);
	};
	if (Blockers.Num() == 0)
	{
		if (CanPlace(Entry->Item, Request.Slot, Rotation, Ignored) == EQMResult::Success)
		{
			Apply(Request.ItemId, Request.Slot, Rotation);
		}
	}
	else if (Blockers.Num() == 1 && !bGrid && CurrentConfig->Layout != EQMContainerLayout::Grid)
	{
		// The common case of exchanging two items in a slot-based inventory.
		const FQMInventoryEntry* Other = FindEntry(Blockers[0]);
		const TArray<FGuid> Both = { Request.ItemId, Blockers[0] };
		const FQMSlotRef OldSlot = Entry->Slot;
		if (!Other->Item.CanStackWith(Entry->Item) && !Other->Item.HasFlag(EQMItemFlags::Reserved) && GetContainersOfItem(Blockers[0]).Num() == 0
			&& CanPlace(Entry->Item, Request.Slot, 0, Both) == EQMResult::Success && CanPlace(Other->Item, OldSlot, 0, Both) == EQMResult::Success)
		{
			Apply(Request.ItemId, Request.Slot, 0);
			Apply(Blockers[0], OldSlot, 0);
		}
	}
	bWeightsDirty = true;
	FlushChanges();
}

void UQMInventoryComponent::ResolvePrediction(int32 RequestId, bool bSucceeded)
{
	bool bRestored = false;
	for (int32 Index = PredictedMoves.Num() - 1; Index >= 0; --Index)
	{
		const FPredictedMove Move = PredictedMoves[Index];
		if (Move.RequestId != RequestId)
		{
			continue;
		}
		PredictedMoves.RemoveAt(Index);

		// If the server has sent a different position in the meantime, that one is right.
		FQMInventoryEntry* Entry = const_cast<FQMInventoryEntry*>(FindEntry(Move.ItemId));
		if (!bSucceeded && Entry && Entry->Slot == Move.NewSlot)
		{
			Entry->Slot = Move.OldSlot;
			Entry->Rotation = Move.OldRotation;
			TouchedItems.Add(Move.ItemId);
			bRestored = true;
		}
	}
	if (bRestored)
	{
		bWeightsDirty = true;
		FlushChanges();
	}
}
