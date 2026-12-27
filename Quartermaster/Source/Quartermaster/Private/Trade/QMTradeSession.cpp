// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Trade/QMTradeSession.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Net/UnrealNetwork.h"
#include "QMSettings.h"
#include "QMVersion.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	/** Seconds the invited player has to answer. */
	constexpr double InvitationDuration = 30.0;

	/** Players may move a little further apart once they have started trading. */
	constexpr float DistanceTolerance = 1.5f;
}

AQMTradeSession::AQMTradeSession()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
	bReplicates = true;
#if QM_UE_AT_LEAST(5, 5)
	SetNetUpdateFrequency(20.f);
#else
	NetUpdateFrequency = 20.f;
#endif
	SetHidden(true);
	Sides.SetNum(2);
}

void AQMTradeSession::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQMTradeSession, Sides);
	DOREPLIFETIME(AQMTradeSession, State);
	DOREPLIFETIME(AQMTradeSession, Revision);
}

bool AQMTradeSession::IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const
{
	return Sides.ContainsByPredicate([RealViewer](const FQMTradeSide& Side) { return Side.Inventory && Side.Inventory->GetPlayerController() == RealViewer; });
}

FQMOperationResult AQMTradeSession::Invite(UQMInventoryComponent& From, UQMInventoryComponent& To)
{
	UWorld* World = From.GetWorld();
	if (!World || !From.HasInventoryAuthority())
	{
		return FQMOperationResult(EQMResult::NotAuthority);
	}
	if (!UQMSettings::Get().bAllowPlayerTrading || &From == &To || !From.BelongsToPlayer() || !To.BelongsToPlayer())
	{
		return FQMOperationResult(EQMResult::AccessDenied);
	}
	if (To.GetDistanceTo(&From) > UQMSettings::Get().AccessDistance)
	{
		return FQMOperationResult(EQMResult::OutOfRange);
	}
	if (AQMTradeSession* Existing = To.GetActiveTrade())
	{
		if (Existing->IsWaitingFor(&From))
		{
			// Both want to trade with each other. No further question is needed.
			Existing->State = EQMTradeState::Active;
			Existing->NotifyChanged();
			return FQMOperationResult(EQMResult::Success, 1, 1);
		}
		return FQMOperationResult::Fail(EQMResult::InUse, LOCTEXT("TradePartnerBusy", "This player is busy"));
	}
	if (From.GetActiveTrade())
	{
		From.GetActiveTrade()->Cancel();
	}

	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AQMTradeSession* Trade = World->SpawnActor<AQMTradeSession>(Parameters);
	if (!Trade)
	{
		return FQMOperationResult(EQMResult::InvalidRequest);
	}
	Trade->Sides[0].Inventory = &From;
	Trade->Sides[1].Inventory = &To;
	Trade->InvitationTime = World->GetTimeSeconds();
	From.ActiveTrade = Trade;
	To.ActiveTrade = Trade;
	Trade->NotifyChanged();
	From.OpenScreen(Trade);
	To.OpenScreen(Trade);
	return FQMOperationResult(EQMResult::Success, 1, 1);
}

const FQMTradeSide* AQMTradeSession::FindSide(const UQMInventoryComponent* Player) const
{
	return Sides.FindByPredicate([Player](const FQMTradeSide& Side) { return Player && Side.Inventory == Player; });
}

const FQMTradeSide* AQMTradeSession::FindOtherSide(const UQMInventoryComponent* Player) const
{
	const FQMTradeSide* Side = FindSide(Player);
	return Side && Sides.Num() == 2 ? (Side == &Sides[0] ? &Sides[1] : &Sides[0]) : nullptr;
}

FQMTradeSide AQMTradeSession::GetSide(const UQMInventoryComponent* Player) const
{
	const FQMTradeSide* Side = FindSide(Player);
	return Side ? *Side : FQMTradeSide();
}

FQMTradeSide AQMTradeSession::GetOtherSide(const UQMInventoryComponent* Player) const
{
	const FQMTradeSide* Side = FindOtherSide(Player);
	return Side ? *Side : FQMTradeSide();
}

bool AQMTradeSession::IsWaitingFor(const UQMInventoryComponent* Player) const
{
	return State == EQMTradeState::Invited && Player && Sides.Num() == 2 && Sides[1].Inventory == Player;
}

// ----------------------------------------------------------------------------------------------------------------- Changes

FQMOperationResult AQMTradeSession::HandleRequest(UQMInventoryComponent& Requester, const FQMRequest& Request)
{
	FQMTradeSide* Side = FindSideMutable(&Requester);
	if (!HasAuthority() || !Side)
	{
		return FQMOperationResult(EQMResult::AccessDenied);
	}
	switch (Request.Type)
	{
	case EQMRequestType::TradeRespond:
		if (!IsWaitingFor(&Requester))
		{
			return FQMOperationResult(EQMResult::InvalidRequest);
		}
		if (Request.Parameter != 0)
		{
			State = EQMTradeState::Active;
			NotifyChanged();
		}
		else
		{
			Cancel();
		}
		return FQMOperationResult(EQMResult::Success, 1, 1);

	case EQMRequestType::TradeOffer:
		return Offer(*Side, Request.ItemId, Request.Quantity);

	case EQMRequestType::TradeWithdraw:
		return Withdraw(*Side, Request.ItemId);

	case EQMRequestType::TradeAccept:
		return Accept(*Side, Request.Quantity != 0, Request.Parameter);

	case EQMRequestType::TradeCancel:
		if (State != EQMTradeState::Invited && State != EQMTradeState::Active)
		{
			return FQMOperationResult(EQMResult::NothingToDo);
		}
		Cancel();
		return FQMOperationResult(EQMResult::Success, 1, 1);

	default:
		return FQMOperationResult(EQMResult::InvalidRequest);
	}
}

FQMOperationResult AQMTradeSession::Offer(FQMTradeSide& Side, const FGuid& ItemId, int32 Quantity)
{
	const FQMInventoryEntry* Entry = Side.Inventory->FindEntry(ItemId);
	if (State != EQMTradeState::Active || !Entry || !Entry->Item.Definition || Quantity < 0)
	{
		return FQMOperationResult(Entry ? EQMResult::InvalidRequest : EQMResult::ItemNotFound, Quantity);
	}
	FQMItemInstance* Existing = Side.Offer.FindByPredicate([&ItemId](const FQMItemInstance& Offered) { return Offered.Id == ItemId; });
	const bool bBound = !Entry->Item.State.BoundTo.IsEmpty();
	if (!Entry->Item.Definition->bCanTrade || bBound || Entry->Item.HasFlag(EQMItemFlags::Locked) || (!Existing && Entry->Item.HasFlag(EQMItemFlags::Reserved)))
	{
		return FQMOperationResult::Fail(EQMResult::ItemLocked, bBound || !Entry->Item.Definition->bCanTrade ? LOCTEXT("TradeNotTradable", "This item cannot be traded") : FText::GetEmpty());
	}
	if (Side.Inventory->GetEntries().ContainsByPredicate([&ItemId](const FQMInventoryEntry& Other) { return Other.Slot.Container.OwnerItem == ItemId; }))
	{
		// The other player could not see what is inside.
		return FQMOperationResult::Fail(EQMResult::NotAccepted, LOCTEXT("TradeNotEmpty", "It has to be empty"));
	}
	if (!Existing && Side.Offer.Num() >= MaxOfferedStacks)
	{
		return FQMOperationResult(EQMResult::NoSpace, Quantity);
	}

	const int32 Units = Quantity == 0 ? Entry->Item.Quantity : FMath::Min(Quantity, Entry->Item.Quantity);
	FQMItemInstance Offered = Entry->Item;
	Offered.Quantity = Units;
	if (Existing)
	{
		*Existing = Offered;
	}
	else
	{
		Side.Offer.Add(Offered);
		Side.Inventory->SetReserved(ItemId, true);
	}
	HandleOffersChanged();
	return FQMOperationResult(EQMResult::Success, Units, Units);
}

FQMOperationResult AQMTradeSession::Withdraw(FQMTradeSide& Side, const FGuid& ItemId)
{
	if (State != EQMTradeState::Active || Side.Offer.RemoveAll([&ItemId](const FQMItemInstance& Offered) { return Offered.Id == ItemId; }) == 0)
	{
		return FQMOperationResult(EQMResult::ItemNotFound);
	}
	Side.Inventory->SetReserved(ItemId, false);
	HandleOffersChanged();
	return FQMOperationResult(EQMResult::Success, 1, 1);
}

FQMOperationResult AQMTradeSession::Accept(FQMTradeSide& Side, bool bAccept, int32 SeenRevision)
{
	if (State != EQMTradeState::Active)
	{
		return FQMOperationResult(EQMResult::InvalidRequest);
	}
	if (bAccept && SeenRevision != Revision)
	{
		// The other player has changed something the moment this player agreed.
		return FQMOperationResult::Fail(EQMResult::Cancelled, LOCTEXT("TradeChanged", "The offer has changed"));
	}
	Side.bAccepted = bAccept;
	if (Sides[0].bAccepted && Sides[1].bAccepted)
	{
		return Complete();
	}
	NotifyChanged();
	return FQMOperationResult(EQMResult::Success, 1, 1);
}

FQMOperationResult AQMTradeSession::Complete()
{
	TArray<FQMItemSelection> Selections[2];
	for (int32 Index = 0; Index < 2; ++Index)
	{
		for (const FQMItemInstance& Offered : Sides[Index].Offer)
		{
			Selections[Index].Emplace(Offered.Id, Offered.Quantity);
		}
	}
	UQMInventoryComponent* First = Sides[0].Inventory;
	UQMInventoryComponent* Second = Sides[1].Inventory;
	FQMOperationResult Result;
	{
		// If the exchange fails, the stacks are reserved again as if nothing had happened.
		FQMInventoryTransaction Transaction({ First, Second });
		ReleaseItems();
		Result = UQMInventoryComponent::ExchangeItems(First, Selections[0], Second, Selections[1]);
		if (Result.Succeeded())
		{
			Transaction.Commit();
		}
	}
	if (Result.Succeeded())
	{
		Finish(EQMTradeState::Completed);
	}
	else
	{
		// Usually because one of the players has no room. They can put something else on the table and try again.
		HandleOffersChanged();
	}
	return Result;
}

void AQMTradeSession::Cancel()
{
	if (HasAuthority() && (State == EQMTradeState::Invited || State == EQMTradeState::Active))
	{
		ReleaseItems();
		Finish(EQMTradeState::Cancelled);
	}
}

void AQMTradeSession::ReleaseItems()
{
	for (const FQMTradeSide& Side : Sides)
	{
		if (IsValid(Side.Inventory))
		{
			Side.Inventory->BeginChanges();
			for (const FQMItemInstance& Offered : Side.Offer)
			{
				Side.Inventory->SetReserved(Offered.Id, false);
			}
			Side.Inventory->EndChanges();
		}
	}
}

void AQMTradeSession::Finish(EQMTradeState FinalState)
{
	State = FinalState;
	for (const FQMTradeSide& Side : Sides)
	{
		if (Side.Inventory && Side.Inventory->ActiveTrade == this)
		{
			Side.Inventory->ActiveTrade = nullptr;
			if (IsValid(Side.Inventory))
			{
				Side.Inventory->CloseScreen(this);
			}
		}
	}
	NotifyChanged();
	SetActorTickEnabled(false);
	if (!IsActorBeingDestroyed())
	{
		// Leaves enough time for the players to receive the final state.
		SetLifeSpan(2.f);
	}
}

void AQMTradeSession::HandleOffersChanged()
{
	++Revision;
	for (FQMTradeSide& Side : Sides)
	{
		Side.bAccepted = false;
	}
	NotifyChanged();
}

void AQMTradeSession::NotifyChanged()
{
	ForceNetUpdate();
	OnTradeChanged.Broadcast(this);
}

void AQMTradeSession::OnRep_Trade()
{
	for (const FQMTradeSide& Side : Sides)
	{
		if (Side.Inventory && Side.Inventory->IsLocallyControlled())
		{
			const bool bRunning = State == EQMTradeState::Invited || State == EQMTradeState::Active;
			if (bRunning)
			{
				Side.Inventory->ActiveTrade = this;
			}
			else if (Side.Inventory->ActiveTrade == this)
			{
				Side.Inventory->ActiveTrade = nullptr;
			}
		}
	}
}

void AQMTradeSession::PostNetReceive()
{
	Super::PostNetReceive();

	// Raised once after all properties have arrived.
	OnTradeChanged.Broadcast(this);
}

void AQMTradeSession::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || (State != EQMTradeState::Invited && State != EQMTradeState::Active))
	{
		return;
	}
	const bool bPlayersLeft = !IsValid(Sides[0].Inventory) || !IsValid(Sides[1].Inventory) || !Sides[0].Inventory->BelongsToPlayer() || !Sides[1].Inventory->BelongsToPlayer();
	const bool bTimedOut = State == EQMTradeState::Invited && GetWorld()->GetTimeSeconds() - InvitationTime > InvitationDuration;
	if (bPlayersLeft || bTimedOut || Sides[0].Inventory->GetDistanceTo(Sides[1].Inventory) > UQMSettings::Get().AccessDistance * DistanceTolerance)
	{
		Cancel();
		return;
	}

	// The game itself may still have changed an offered stack, for example because it spoiled.
	bool bChanged = false;
	for (FQMTradeSide& Side : Sides)
	{
		for (int32 Index = Side.Offer.Num() - 1; Index >= 0; --Index)
		{
			FQMItemInstance& Offered = Side.Offer[Index];
			const FQMInventoryEntry* Entry = Side.Inventory->FindEntry(Offered.Id);
			if (!Entry)
			{
				Side.Offer.RemoveAt(Index);
				bChanged = true;
			}
			else if (Entry->Item.Quantity < Offered.Quantity || !Entry->Item.State.IsEquivalent(Offered.State))
			{
				Offered.State = Entry->Item.State;
				Offered.Quantity = FMath::Min(Offered.Quantity, Entry->Item.Quantity);
				bChanged = true;
			}
		}
	}
	if (bChanged)
	{
		HandleOffersChanged();
	}
}

void AQMTradeSession::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		Cancel();
	}
	Super::EndPlay(EndPlayReason);
}

#undef LOCTEXT_NAMESPACE
