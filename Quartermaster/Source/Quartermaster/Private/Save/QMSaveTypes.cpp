// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Save/QMSaveTypes.h"

#include "Items/QMItemDefinition.h"
#include "Items/QMItemRegistry.h"

void FQMSavedItem::Capture(const FQMItemInstance& Instance, double ServerTime)
{
	Item = Instance.Definition ? Instance.Definition->GetItemId() : NAME_None;
	DefinitionPath = FSoftObjectPath(Instance.Definition);
	Id = Instance.Id;
	Quantity = Instance.Quantity;
	Flags = Instance.Flags & ~static_cast<uint8>(EQMItemFlags::Reserved);
	AcquisitionOrder = Instance.AcquisitionOrder;
	State = Instance.State;

	// World time starts over with every level, so only the remaining time is meaningful.
	State.ShelfLife.Rebase(ServerTime, State.ShelfLife.Rate);
	State.ShelfLife.TimeStamp = 0.0;
}

FQMItemInstance FQMSavedItem::MakeInstance(double ServerTime) const
{
	FQMItemInstance Instance;
	UQMItemRegistry* Registry = UQMItemRegistry::Get();
	if (Registry && !Item.IsNone())
	{
		Instance.Definition = Registry->FindItemById(Item);
	}
	if (!Instance.Definition)
	{
		// The id may have been changed. The asset itself is probably still the same.
		Instance.Definition = Cast<UQMItemDefinition>(DefinitionPath.TryLoad());
	}
	if (Registry && !Registry->IsRegistered(Instance.Definition))
	{
		// The item is no longer marked. It stays in the save data in case the mark comes back.
		Instance.Definition = nullptr;
	}
	Instance.Id = Id;
	Instance.Quantity = Quantity;
	Instance.Flags = Flags;
	Instance.AcquisitionOrder = AcquisitionOrder;
	Instance.State = State;
	Instance.State.ShelfLife.TimeStamp = ServerTime;
	return Instance;
}
