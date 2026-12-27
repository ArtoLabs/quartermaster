// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Items/QMItemInstance.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "QMInventoryList.generated.h"

class UQMInventoryComponent;
struct FQMInventoryList;

/** An item stack together with its position in the inventory. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMInventoryEntry : public FFastArraySerializerItem
{
	GENERATED_BODY()

	/** The stack itself. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	FQMItemInstance Item;

	/** Where it is. In grids, this is the upper left cell. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	FQMSlotRef Slot;

	/** Clockwise quarter turns, for items in grids. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	uint8 Rotation = 0;

	bool IsValid() const { return Item.IsValid(); }

	void PreReplicatedRemove(const FQMInventoryList& List);
	void PostReplicatedAdd(const FQMInventoryList& List);
	void PostReplicatedChange(const FQMInventoryList& List);

private:
	friend class UQMInventoryComponent;

	/** The values that listeners were last told about. Used to work out what changed. */
	int32 ReportedQuantity = 0;
	FQMSlotRef ReportedSlot;
	bool bReported = false;
};

/** What a client may see of an inventory. */
enum class EQMVisibility : uint8
{
	Nothing,
	/** Only containers that count as equipment, so that other players can see what a character wears. */
	Equipment,
	Everything
};

/** The replicated item list of an inventory. Sends each client only the entries it is allowed to see. */
USTRUCT()
struct QUARTERMASTER_API FQMInventoryList : public FFastArraySerializer
{
	GENERATED_BODY()

	FQMInventoryList();

	UPROPERTY()
	TArray<FQMInventoryEntry> Entries;

	/** Set by the owning component. Not replicated. */
	UQMInventoryComponent* Owner = nullptr;

	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParams);
	void PostReplicatedReceive(const FFastArraySerializer::FPostReplicatedReceiveParameters& Parameters);

	/** Called by the fast array serializer for every entry that is about to be written for a connection. */
	template <typename Type, typename SerializerType>
	bool ShouldWriteFastArrayItem(const Type& Entry, const bool bIsWritingOnClient) const
	{
		if (bIsWritingOnClient)
		{
			return Entry.ReplicationID != INDEX_NONE;
		}
		return IsVisible(Entry);
	}

private:
	bool IsVisible(const FQMInventoryEntry& Entry) const;

	/** What the connection that is currently being written for may see. */
	EQMVisibility WriteVisibility = EQMVisibility::Everything;
};

template <>
struct TStructOpsTypeTraits<FQMInventoryList> : public TStructOpsTypeTraitsBase2<FQMInventoryList>
{
	enum
	{
		WithNetDeltaSerializer = true,
		WithCopy = false
	};
};
