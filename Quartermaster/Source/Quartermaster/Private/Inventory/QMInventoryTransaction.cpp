// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Inventory/QMInventoryTransaction.h"

#include "Inventory/QMInventoryComponent.h"

FQMInventoryTransaction::FQMInventoryTransaction(std::initializer_list<UQMInventoryComponent*> Inventories)
{
	for (UQMInventoryComponent* Inventory : Inventories)
	{
		Enlist(Inventory);
	}
}

FQMInventoryTransaction::~FQMInventoryTransaction()
{
	Rollback();
}

void FQMInventoryTransaction::Enlist(UQMInventoryComponent* Inventory)
{
	check(!bFinished);
	if (!Inventory || FindJournal(Inventory))
	{
		return;
	}
	Inventory->BeginChanges();

	FJournal& Journal = Journals.AddDefaulted_GetRef();
	Journal.Inventory = Inventory;
	Journal.Outer = Inventory->ActiveTransaction;
	Journal.TouchedItems = Inventory->TouchedItems;
	Journal.RemovedEntries = Inventory->RemovedEntries;
	Journal.AcquisitionCounter = Inventory->AcquisitionCounter;
	Inventory->ActiveTransaction = this;
}

void FQMInventoryTransaction::Commit()
{
	Finish(true);
}

void FQMInventoryTransaction::Rollback()
{
	Finish(false);
}

FQMInventoryTransaction::FJournal* FQMInventoryTransaction::FindJournal(const UQMInventoryComponent* Inventory)
{
	return Journals.FindByPredicate([Inventory](const FJournal& Journal) { return Journal.Inventory == Inventory; });
}

void FQMInventoryTransaction::Record(const UQMInventoryComponent& Inventory, EChange Change, const FQMInventoryEntry& Entry)
{
	FJournal* Journal = FindJournal(&Inventory);
	if (ensure(Journal))
	{
		FRecord& Added = Journal->Records.AddDefaulted_GetRef();
		Added.Change = Change;
		Added.Before = Entry;
		Added.ReplicationId = Entry.ReplicationID;
		Added.ReplicationKey = Entry.ReplicationKey;
		Added.ArrayReplicationKey = Entry.MostRecentArrayReplicationKey;
	}
}

void FQMInventoryTransaction::Finish(bool bCommit)
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;

	for (int32 JournalIndex = Journals.Num() - 1; JournalIndex >= 0; --JournalIndex)
	{
		FJournal& Journal = Journals[JournalIndex];
		UQMInventoryComponent& Inventory = *Journal.Inventory;
		ensureMsgf(Inventory.ActiveTransaction == this, TEXT("Inventory transactions have to be finished in the reverse order of their creation."));

		if (!bCommit)
		{
			for (int32 Index = Journal.Records.Num() - 1; Index >= 0; --Index)
			{
				Inventory.UndoChange(Journal.Records[Index]);
			}
			Inventory.TouchedItems = MoveTemp(Journal.TouchedItems);
			Inventory.RemovedEntries = MoveTemp(Journal.RemovedEntries);
			Inventory.AcquisitionCounter = Journal.AcquisitionCounter;
		}
		else if (Journal.Outer)
		{
			// The enclosing transaction must still be able to undo these changes.
			if (FJournal* OuterJournal = Journal.Outer->FindJournal(&Inventory))
			{
				OuterJournal->Records.Append(MoveTemp(Journal.Records));
			}
		}
		Inventory.ActiveTransaction = Journal.Outer;
	}

	// Listeners may start operations on any of the inventories, so nobody is told before all of them are consistent.
	for (FJournal& Journal : Journals)
	{
		Journal.Inventory->EndChanges();
	}
}
