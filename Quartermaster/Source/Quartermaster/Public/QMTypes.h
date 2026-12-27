// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/ObjectMacros.h"
#include "QMTypes.generated.h"

class UQMItemDefinition;

/** Outcome of an inventory operation. Success and Partial are the only values that mean something changed. */
UENUM(BlueprintType)
enum class EQMResult : uint8
{
	/** Everything that was asked for was done. */
	Success,
	/** Some of the requested quantity was processed; see FQMOperationResult::Processed. */
	Partial,
	/** The request was sent to the server. The final result arrives through OnRequestCompleted. */
	Pending,
	/** There was nothing to do. */
	NothingToDo,
	/** The arguments make no sense, for example a negative quantity. */
	InvalidRequest,
	/** The function changes state and was called on a machine that does not own that state. */
	NotAuthority,
	/** The asset or actor has not been marked as a Quartermaster item. */
	IncompatibleAsset,
	/** The inventory does not contain this item. */
	ItemNotFound,
	/** The inventory does not have this container. */
	ContainerNotFound,
	/** The slot index does not exist, or the item would stick out of the grid. */
	InvalidSlot,
	/** Something else is in the way and cannot be moved. */
	SlotOccupied,
	/** There is not enough free space. */
	NoSpace,
	/** The weight limit would be exceeded. */
	TooHeavy,
	/** The volume limit would be exceeded. */
	TooBulky,
	/** The item limits how many may be carried and the limit is reached. */
	CarryLimit,
	/** The container, slot or one of its rules does not accept this item. */
	NotAccepted,
	/** The item is protected by the player, reserved by a trade, or not allowed to leave its owner. */
	ItemLocked,
	/** The caller may not use this inventory. */
	AccessDenied,
	/** The container is locked and the caller has no matching key. */
	ContainerLocked,
	/** The player is too far away. */
	OutOfRange,
	/** Another player is using this container and it only allows a limited number of users. */
	InUse,
	/** The item was used a moment ago. */
	OnCooldown,
	/** A condition is not met. */
	RequirementsNotMet,
	/** There are fewer units than needed. */
	NotEnoughItems,
	/** The buyer cannot afford it. */
	NotEnoughMoney,
	/** Too many requests arrived in a short time. */
	RateLimited,
	/** Somebody has cancelled it before it was finished. */
	Cancelled
};

/** How the space inside a container is organized. */
UENUM(BlueprintType)
enum class EQMContainerLayout : uint8
{
	/** A fixed number of slots. Every stack uses exactly one slot, whatever its size. */
	Slots,
	/** A two-dimensional grid. Items cover as many cells as their footprint and can be rotated. */
	Grid,
	/** An open-ended list, limited only by weight, volume or an optional entry count. */
	List
};

/** Player-controlled and system-controlled markers on an item stack. */
UENUM(BlueprintType, meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class EQMItemFlags : uint8
{
	None = 0 UMETA(Hidden),
	/** Not looked at yet. Cleared by the UI. */
	New = 1 << 0,
	/** Marked by the player. Skipped by bulk transfer, bulk sell and salvage. */
	Favorite = 1 << 1,
	/** Protected by the player. Cannot be dropped, sold, traded, destroyed or moved by sorting. */
	Locked = 1 << 2,
	/** Marked by the player to be sold with one click. */
	Junk = 1 << 3,
	/** Reserved by the system, for example while it is offered in a trade. */
	Reserved = 1 << 4
};
ENUM_CLASS_FLAGS(EQMItemFlags);

UENUM(BlueprintType)
enum class EQMSortMode : uint8
{
	/** Alphabetically. */
	Name,
	/** By category, then by rarity and name. */
	Category,
	/** Rarest first. */
	Rarity,
	/** Most valuable first. */
	Value,
	/** Heaviest first. */
	Weight,
	/** Largest stacks first. */
	Quantity,
	/** Most recently received first. */
	Newest,
	/** Best condition first. */
	Durability
};

/** What happens to items that no longer fit because a container shrank or was removed. */
UENUM(BlueprintType)
enum class EQMOverflowPolicy : uint8
{
	/** Keep the items in a holding area that the player can only take from. Nothing is lost. */
	HoldInOverflow,
	/** Drop the items into the world. */
	DropToWorld
};

/** Which clients receive the contents of an inventory. */
UENUM(BlueprintType)
enum class EQMReplicationMode : uint8
{
	/** Owner Only for pawns, controllers and player states, Viewers Only for everything else. */
	Automatic,
	/** Every client that knows the actor. Needed when contents are visible in the world. */
	Everyone,
	/** Only the player who owns the actor. */
	OwnerOnly,
	/** Only players who currently have the container open. Prevents looking into chests with cheats and saves bandwidth. */
	ViewersOnly
};

/** What an operation on another inventory needs to be allowed to do. */
UENUM(BlueprintType)
enum class EQMAccess : uint8
{
	/** Look inside. */
	View,
	/** Put something in. */
	Deposit,
	/** Take something out. */
	Withdraw
};

UENUM(BlueprintType)
enum class EQMModifierOp : uint8
{
	/** Added to the base value. */
	Add,
	/** Added to a shared percentage: two +10% modifiers give +20%. 0.1 means +10%. */
	Percent,
	/** Multiplies the final value. 1.1 means times 1.1. */
	Multiply
};

/** Fine-grained change notifications. */
UENUM(BlueprintType)
enum class EQMItemEvent : uint8
{
	/** A new stack. */
	Added,
	/** The stack is gone. */
	Removed,
	/** The stack has grown or shrunk. */
	QuantityChanged,
	/** The stack is in another slot. */
	Moved,
	/** The data of the item has changed, for example its durability. */
	StateChanged,
	/** The item was put on. */
	Equipped,
	/** The item was taken off. */
	Unequipped
};

/** Why a player received an item. Used for notifications and audio. */
UENUM(BlueprintType)
enum class EQMAcquireReason : uint8
{
	/** Given by your game, for example as a reward. */
	Granted,
	/** Picked up from the world. */
	PickedUp,
	/** Taken out of a container. */
	Looted,
	/** Made from a recipe. */
	Crafted,
	/** Bought from a vendor. */
	Bought,
	/** Received from another player. */
	Traded,
	/** Given back, for example after an order was cancelled. */
	Refunded
};

/** Identifies one compartment of an inventory: either a top-level container or the inside of a bag or socketed item. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMContainerId
{
	GENERATED_BODY()

	FQMContainerId() = default;
	explicit FQMContainerId(const FGameplayTag& InTag) : Tag(InTag) {}
	FQMContainerId(const FGameplayTag& InTag, const FGuid& InOwnerItem) : Tag(InTag), OwnerItem(InOwnerItem) {}

	/** Which container this is, for example Quartermaster.Container.Main. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quartermaster", meta = (Categories = "Quartermaster.Container"))
	FGameplayTag Tag;

	/** For containers that live inside an item (bags, sockets), the id of that item. Not set for top-level containers. */
	UPROPERTY(BlueprintReadWrite, SaveGame, Category = "Quartermaster")
	FGuid OwnerItem;

	bool IsValid() const { return Tag.IsValid(); }
	bool IsNested() const { return OwnerItem.IsValid(); }

	bool operator==(const FQMContainerId& Other) const { return Tag == Other.Tag && OwnerItem == Other.OwnerItem; }
	bool operator!=(const FQMContainerId& Other) const { return !(*this == Other); }
	friend uint32 GetTypeHash(const FQMContainerId& Id) { return HashCombine(GetTypeHash(Id.Tag), GetTypeHash(Id.OwnerItem)); }

	FString ToString() const;
};

/** The position of an item: a container and a slot in it. For grids the index is the top-left cell, counted row by row. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMSlotRef
{
	GENERATED_BODY()

	FQMSlotRef() = default;
	FQMSlotRef(const FQMContainerId& InContainer, int32 InIndex) : Container(InContainer), Index(InIndex) {}
	FQMSlotRef(const FGameplayTag& InContainerTag, int32 InIndex) : Container(InContainerTag), Index(InIndex) {}

	/** The container of the slot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quartermaster")
	FQMContainerId Container;

	/** Position within the container, counted from 0. Grids are counted row by row. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quartermaster")
	int32 Index = INDEX_NONE;

	bool IsValid() const { return Container.IsValid() && Index >= 0; }

	bool operator==(const FQMSlotRef& Other) const { return Index == Other.Index && Container == Other.Container; }
	bool operator!=(const FQMSlotRef& Other) const { return !(*this == Other); }
	friend uint32 GetTypeHash(const FQMSlotRef& Ref) { return HashCombine(GetTypeHash(Ref.Container), ::GetTypeHash(Ref.Index)); }

	FString ToString() const;
};

/** Result of an inventory operation. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMOperationResult
{
	GENERATED_BODY()

	FQMOperationResult() = default;
	FQMOperationResult(EQMResult InCode, int32 InRequested = 0, int32 InProcessed = 0) : Code(InCode), Requested(InRequested), Processed(InProcessed) {}

	/** Whether it worked, or why it did not. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	EQMResult Code = EQMResult::InvalidRequest;

	/** How many units the caller asked for. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	int32 Requested = 0;

	/** How many units were actually processed. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	int32 Processed = 0;

	/** The stack that was created or affected, when there is a single one. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	FGuid ItemId;

	/** Optional text that explains a failure in more detail than Code does. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	FText Detail;

	bool Succeeded() const { return Code == EQMResult::Success || Code == EQMResult::Partial; }
	int32 GetRemainder() const { return FMath::Max(0, Requested - Processed); }

	/** Success, Partial or the given failure, depending on how much was processed. */
	static FQMOperationResult FromCounts(int32 InRequested, int32 InProcessed, EQMResult FailureCode, const FGuid& InItemId = FGuid());
	static FQMOperationResult Fail(EQMResult InCode, const FText& InDetail = FText::GetEmpty());
};

/** A numeric value identified by a gameplay tag. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMStat
{
	GENERATED_BODY()

	FQMStat() = default;
	FQMStat(const FGameplayTag& InTag, float InValue) : Tag(InTag), Value(InValue) {}

	/** Which value it is. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quartermaster", meta = (Categories = "Quartermaster.Stat"))
	FGameplayTag Tag;

	/** The value itself. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quartermaster")
	float Value = 0.f;
};

/** A change that an item applies to a stat of whoever has it equipped. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMStatModifier
{
	GENERATED_BODY()

	/** The stat that is changed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quartermaster", meta = (Categories = "Quartermaster.Stat"))
	FGameplayTag Stat;

	/** How the value is applied. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quartermaster")
	EQMModifierOp Operation = EQMModifierOp::Add;

	/** 0.1 is 10% for the operation Percent. 1.1 is 10% more for the operation Multiply. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Quartermaster")
	float Value = 0.f;

	bool operator==(const FQMStatModifier& Other) const
	{
		return Stat == Other.Stat && Operation == Other.Operation && FMath::IsNearlyEqual(Value, Other.Value);
	}
};

/** An item type together with a quantity. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMItemQuantity
{
	GENERATED_BODY()

	FQMItemQuantity() = default;
	FQMItemQuantity(UQMItemDefinition* InItem, int32 InQuantity) : Item(InItem), Quantity(InQuantity) {}

	/** What. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	TObjectPtr<UQMItemDefinition> Item;

	/** How many. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster", meta = (ClampMin = "1"))
	int32 Quantity = 1;
};

/** Text helpers shared by gameplay code and the UI. */
namespace QMText
{
	/** A short, player-facing explanation of a result code. */
	QUARTERMASTER_API FText GetResultText(EQMResult Result);
}
