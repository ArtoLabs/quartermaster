// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "QMTypes.h"
#include "UObject/Interface.h"
#include "QMInventoryRequest.generated.h"

class UQMInventoryComponent;

/** Everything a player can ask the server to do. */
UENUM()
enum class EQMRequestType : uint8
{
	Move,
	Transfer,
	TransferAll,
	StoreMatching,
	StoreNearby,
	Split,
	Sort,
	Consolidate,
	Use,
	Equip,
	Unequip,
	Drop,
	Destroy,
	PickUp,
	SetFlag,
	Rename,
	Salvage,
	Repair,
	AssignQuickSlot,
	UseQuickSlot,
	Open,
	Close,
	Interact,

	// Handled by vendors.
	Buy,
	Sell,
	SellJunk,
	BuyBack,

	// Handled by crafting components.
	Craft,
	CancelCraft,

	// Handled by trade sessions.
	TradeInvite,
	TradeRespond,
	TradeOffer,
	TradeWithdraw,
	TradeAccept,
	TradeCancel
};

/** A player's request, sent from the client that owns the inventory to the server. Which fields matter depends on the type. */
USTRUCT()
struct QUARTERMASTER_API FQMRequest
{
	GENERATED_BODY()

	FQMRequest() = default;
	explicit FQMRequest(EQMRequestType InType) : Type(InType) {}

	/** Assigned when the request is submitted, and returned with the result. */
	UPROPERTY()
	int32 RequestId = 0;

	UPROPERTY()
	EQMRequestType Type = EQMRequestType::Move;

	/** Inventory that holds the item. The requesting player's own inventory if not set. */
	UPROPERTY()
	TObjectPtr<UQMInventoryComponent> Source;

	UPROPERTY()
	TObjectPtr<UQMInventoryComponent> Target;

	/** The actor or component the request is about. */
	UPROPERTY()
	TObjectPtr<UObject> Subject;

	/** An asset, for example the recipe to craft. */
	UPROPERTY()
	TObjectPtr<UObject> Asset;

	UPROPERTY()
	FGuid ItemId;

	UPROPERTY()
	FGuid OtherItemId;

	UPROPERTY()
	FQMSlotRef Slot;

	/** 0 means the whole stack. */
	UPROPERTY()
	int32 Quantity = 0;

	UPROPERTY()
	int32 Parameter = 0;

	/** Quarter turns, or a negative value to keep the current rotation. */
	UPROPERTY()
	int8 Rotation = -1;

	/** The price the player was shown. The server refuses if it has become worse in the meantime. Negative if it does not matter. */
	UPROPERTY()
	int64 Price = -1;

	UPROPERTY()
	FString Text;
};

UINTERFACE(meta = (CannotImplementInterfaceInBlueprint))
class QUARTERMASTER_API UQMRequestHandler : public UInterface
{
	GENERATED_BODY()
};

/** Implemented by the parts of the plugin that take player requests of their own, such as vendors and crafting stations. */
class QUARTERMASTER_API IQMRequestHandler
{
	GENERATED_BODY()

public:
	/** Called on the server. Only the request rate has been checked so far, not whether the player may do this. */
	virtual FQMOperationResult HandleRequest(UQMInventoryComponent& Requester, const FQMRequest& Request) = 0;
};
