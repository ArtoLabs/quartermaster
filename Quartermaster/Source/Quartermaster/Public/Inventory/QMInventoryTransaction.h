// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Inventory/QMInventoryList.h"

class UQMInventoryComponent;

/**
 * Makes a series of changes to one or more inventories all-or-nothing. Unless Commit is called, every enlisted inventory
 * returns to the state it had when it was enlisted, and nobody is told that anything happened.
 *
 *     FQMInventoryTransaction Transaction({ Buyer, Seller });
 *     if (Pay(...) && Deliver(...))
 *     {
 *         Transaction.Commit();
 *     }
 *
 * Transactions can be nested. Listeners are notified once, after the outermost one has been committed. Only use them as
 * local variables: the changes have to be completed within the function that started them. They cover the items, but not
 * the settings of an inventory, such as its layout or its capacity.
 */
class QUARTERMASTER_API FQMInventoryTransaction
{
public:
	explicit FQMInventoryTransaction(std::initializer_list<UQMInventoryComponent*> Inventories);
	~FQMInventoryTransaction();

	FQMInventoryTransaction(const FQMInventoryTransaction&) = delete;
	FQMInventoryTransaction& operator=(const FQMInventoryTransaction&) = delete;

	/** Adds another inventory. Must be called before that inventory is changed. */
	void Enlist(UQMInventoryComponent* Inventory);

	void Commit();
	void Rollback();

private:
	friend class UQMInventoryComponent;

	enum class EChange : uint8
	{
		Added,
		Removed,
		Edited
	};

	/** A stack as it was before it changed. Copying an entry clears its replication ids, so they are kept separately. */
	struct FRecord
	{
		EChange Change = EChange::Edited;
		FQMInventoryEntry Before;
		int32 ReplicationId = INDEX_NONE;
		int32 ReplicationKey = INDEX_NONE;
		int32 ArrayReplicationKey = INDEX_NONE;
	};

	/** Everything that is needed to undo the changes of one inventory. */
	struct FJournal
	{
		UQMInventoryComponent* Inventory = nullptr;
		FQMInventoryTransaction* Outer = nullptr;
		TArray<FRecord> Records;
		TSet<FGuid> TouchedItems;
		TArray<FQMInventoryEntry> RemovedEntries;
		int32 AcquisitionCounter = 0;
	};

	void Record(const UQMInventoryComponent& Inventory, EChange Change, const FQMInventoryEntry& Entry);
	FJournal* FindJournal(const UQMInventoryComponent* Inventory);
	void Finish(bool bCommit);

	TArray<FJournal, TInlineAllocator<2>> Journals;
	bool bFinished = false;
};
