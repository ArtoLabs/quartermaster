// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Inventory/QMInventoryList.h"

#include "Inventory/QMInventoryComponent.h"

void FQMInventoryEntry::PreReplicatedRemove(const FQMInventoryList& List)
{
	if (List.Owner)
	{
		List.Owner->HandleReplicatedRemove(*this);
	}
}

void FQMInventoryEntry::PostReplicatedAdd(const FQMInventoryList& List)
{
	if (List.Owner)
	{
		List.Owner->HandleReplicatedChange(*this);
	}
}

void FQMInventoryEntry::PostReplicatedChange(const FQMInventoryList& List)
{
	if (List.Owner)
	{
		List.Owner->HandleReplicatedChange(*this);
	}
}

FQMInventoryList::FQMInventoryList()
{
	// Delta serialization of the inner structs keeps one shared history for all connections, which cannot work when
	// every connection is shown a different selection of entries.
	SetDeltaSerializationEnabled(false);
}

bool FQMInventoryList::IsVisible(const FQMInventoryEntry& Entry) const
{
	switch (WriteVisibility)
	{
	case EQMVisibility::Everything: return true;
	case EQMVisibility::Equipment: return Owner && Owner->IsPubliclyVisible(Entry);
	default: return false;
	}
}

bool FQMInventoryList::NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParams)
{
	if (DeltaParams.Writer && !DeltaParams.bIsWritingOnClient)
	{
		WriteVisibility = Owner ? Owner->GetVisibilityFor(DeltaParams.Connection) : EQMVisibility::Everything;

		if (const FNetFastTArrayBaseState* OldState = static_cast<const FNetFastTArrayBaseState*>(DeltaParams.OldState))
		{
			// The base class checks its cached entry count here. That count is shared by all connections, so unchanged
			// lists have to be recognized before the base class sees them.
			const bool bUnchanged = OldState->ArrayReplicationKey == ArrayReplicationKey;
			const bool bStillHidden = WriteVisibility == EQMVisibility::Nothing && OldState->IDToCLMap.Num() == 0;
			if (bUnchanged || bStillHidden)
			{
				*DeltaParams.NewState = DeltaParams.OldState->AsShared();
				return false;
			}
		}
	}
	return FastArrayDeltaSerialize<FQMInventoryEntry, FQMInventoryList>(Entries, DeltaParams, *this);
}

void FQMInventoryList::PostReplicatedReceive(const FFastArraySerializer::FPostReplicatedReceiveParameters& Parameters)
{
	if (Owner)
	{
		Owner->HandleReplicationFinished();
	}
}
