// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Inventory/QMContainerRule.h"

#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemCondition.h"
#include "QMWorldContext.h"

UWorld* UQMContainerRule::GetWorld() const
{
	return FQMWorldContext::Find(*this);
}

bool UQMContainerRule::CanInsert_Implementation(const UQMInventoryComponent* Inventory, const FQMItemInstance& Item, int32 SlotIndex) const
{
	return true;
}

bool UQMContainerRule::CanRemove_Implementation(const UQMInventoryComponent* Inventory, const FQMItemInstance& Item) const
{
	return true;
}

bool UQMContainerRule::CanAccess_Implementation(const UQMInventoryComponent* Inventory, AActor* User, EQMAccess Access) const
{
	return true;
}

bool UQMRule_LimitPerItem::CanInsert_Implementation(const UQMInventoryComponent* Inventory, const FQMItemInstance& Item, int32 SlotIndex) const
{
	if (!Inventory)
	{
		return true;
	}
	// The rule belongs to the settings of a container, which tells which one it has to count in.
	for (const FQMContainerConfig& Config : Inventory->GetLayout().Containers)
	{
		if (Config.Rules.Contains(this))
		{
			int32 Stacks = 0;
			for (const FQMInventoryEntry& Entry : Inventory->GetEntries())
			{
				if (Entry.Slot.Container == FQMContainerId(Config.Tag) && Entry.Item.Definition == Item.Definition && Entry.Item.Id != Item.Id)
				{
					++Stacks;
				}
			}
			return Stacks < MaxStacksPerItem;
		}
	}
	return true;
}

bool UQMRule_AccessConditions::CanAccess_Implementation(const UQMInventoryComponent* Inventory, AActor* User, EQMAccess Access) const
{
	if (bAllowViewing && Access == EQMAccess::View)
	{
		return true;
	}
	UQMInventoryComponent* UserInventory = UQMInventoryComponent::FindOn(User);
	return UQMItemCondition::AreAllMet(Conditions, User, UserInventory);
}

bool UQMRule_OneWay::CanAccess_Implementation(const UQMInventoryComponent* Inventory, AActor* User, EQMAccess Access) const
{
	return Access == EQMAccess::View || Access == (bDepositOnly ? EQMAccess::Deposit : EQMAccess::Withdraw);
}
