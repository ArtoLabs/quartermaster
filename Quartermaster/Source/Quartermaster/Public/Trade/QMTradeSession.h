// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "GameFramework/Actor.h"
#include "Inventory/QMInventoryRequest.h"
#include "Items/QMItemInstance.h"
#include "QMTradeSession.generated.h"

class AQMTradeSession;
class UQMInventoryComponent;

UENUM(BlueprintType)
enum class EQMTradeState : uint8
{
	/** Waiting for the second player to answer. */
	Invited,
	/** Both players put items on the table. */
	Active,
	/** The items have changed hands. */
	Completed,
	/** Nothing has changed. */
	Cancelled
};

/** One of the two players of a trade. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMTradeSide
{
	GENERATED_BODY()

	/** The inventory of the player. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	TObjectPtr<UQMInventoryComponent> Inventory;

	/** What this player gives. The quantity of each stack is what was offered, and its id is that of the original stack. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	TArray<FQMItemInstance> Offer;

	/** The player agrees to the trade as it is. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	bool bAccepted = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQMTradeEvent, AQMTradeSession*, Trade);

/**
 * A direct exchange of items between two players. It exists on the server and on the machines of the two players only.
 * Offered stacks are reserved, so they cannot be used up or offered twice. Every change of an offer takes back both
 * agreements, and the items change hands in a single step.
 */
UCLASS(NotPlaceable, NotBlueprintable, Transient)
class QUARTERMASTER_API AQMTradeSession : public AActor, public IQMRequestHandler
{
	GENERATED_BODY()

public:
	AQMTradeSession();

	/** Most stacks each player can offer. */
	static constexpr int32 MaxOfferedStacks = 16;

	/** Raised on the server and for both players whenever something about the trade changes. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMTradeEvent OnTradeChanged;

	/** Starts a trade between two players. Server only. */
	static FQMOperationResult Invite(UQMInventoryComponent& From, UQMInventoryComponent& To);

	/** How far the trade has progressed. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Trade")
	EQMTradeState GetState() const { return State; }

	/** The side of a player. Null if the player does not take part. */
	const FQMTradeSide* FindSide(const UQMInventoryComponent* Player) const;
	const FQMTradeSide* FindOtherSide(const UQMInventoryComponent* Player) const;

	/** The offer of a player. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Trade")
	FQMTradeSide GetSide(const UQMInventoryComponent* Player) const;

	/** The offer of the other player. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Trade")
	FQMTradeSide GetOtherSide(const UQMInventoryComponent* Player) const;

	/** True for the player who has been invited and has not answered yet. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Trade")
	bool IsWaitingFor(const UQMInventoryComponent* Player) const;

	/** Counts up with every change of the offers. */
	int32 GetRevision() const { return Revision; }

	/** Ends the trade. All items stay where they are. Server only. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Trade")
	void Cancel();

	virtual FQMOperationResult HandleRequest(UQMInventoryComponent& Requester, const FQMRequest& Request) override;

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PostNetReceive() override;
	virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_Trade();

	FQMTradeSide* FindSideMutable(const UQMInventoryComponent* Player) { return const_cast<FQMTradeSide*>(FindSide(Player)); }
	FQMOperationResult Offer(FQMTradeSide& Side, const FGuid& ItemId, int32 Quantity);
	FQMOperationResult Withdraw(FQMTradeSide& Side, const FGuid& ItemId);
	FQMOperationResult Accept(FQMTradeSide& Side, bool bAccept, int32 SeenRevision);
	FQMOperationResult Complete();
	void ReleaseItems();
	void HandleOffersChanged();
	void NotifyChanged();
	void Finish(EQMTradeState FinalState);

	/** The player who invited, and the player who was invited. Always two entries. */
	UPROPERTY(ReplicatedUsing = OnRep_Trade)
	TArray<FQMTradeSide> Sides;

	UPROPERTY(ReplicatedUsing = OnRep_Trade)
	EQMTradeState State = EQMTradeState::Invited;

	UPROPERTY(Replicated)
	int32 Revision = 0;

	double InvitationTime = 0.0;
};
