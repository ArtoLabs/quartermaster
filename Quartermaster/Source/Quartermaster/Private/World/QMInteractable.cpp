// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "World/QMInteractable.h"

#include "Components/MeshComponent.h"
#include "GameFramework/Pawn.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "Items/QMItemRegistry.h"
#include "QMSettings.h"
#include "World/QMPickupComponent.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	/** Describes picking an actor up. Returns false if neither the actor nor its assets are marked. */
	bool DescribePickup(AActor* Target, UQMInventoryComponent* User, FQMInteractionInfo& OutInfo)
	{
		const UQMPickupComponent* Pickup = Target->FindComponentByClass<UQMPickupComponent>();
		if (Pickup && !Pickup->IsAvailable())
		{
			return false;
		}
		UQMItemRegistry* Registry = UQMItemRegistry::Get();
		UQMItemDefinition* Item = Pickup ? Pickup->GetItem() : (Registry ? Registry->FindItemForActor(Target) : nullptr);
		if (!Item || !Item->bInventoryCompatible)
		{
			return false;
		}
		OutInfo.Action = LOCTEXT("ActionPickUp", "Pick Up");
		OutInfo.Name = Item->DisplayName;
		OutInfo.Item = Item;
		OutInfo.Quantity = Pickup ? FMath::Max(1, Pickup->Quantity) : 1;
		OutInfo.HoldDuration = Pickup ? Pickup->HoldDuration : 0.f;
		if (User->GetSpaceFor(Item, 1) <= 0)
		{
			OutInfo.bAvailable = false;
			OutInfo.Detail = QMText::GetResultText(EQMResult::NoSpace);
		}
		return true;
	}

	/** The ways in which an actor can react to the interact key. */
	enum class EReaction : uint8
	{
		None,
		Custom,
		Trade,
		Open,
		PickUp
	};

	struct FReaction
	{
		EReaction Type = EReaction::None;

		/** The object that implements the interface. */
		UObject* Handler = nullptr;
		UQMInventoryComponent* Inventory = nullptr;
	};

	bool HasMatchingKey(const UQMInventoryComponent& User, const UQMInventoryComponent& Container)
	{
		return User.GetEntries().ContainsByPredicate([&Container](const FQMInventoryEntry& Entry)
		{
			const UQMFragment_Key* Key = Entry.Item.Definition ? Entry.Item.Definition->FindFragment<UQMFragment_Key>() : nullptr;
			return Key && Container.LockTag.IsValid() && Container.LockTag.MatchesAny(Key->Opens);
		});
	}

	FReaction FindReaction(AActor* Target, UQMInventoryComponent* User, FQMInteractionInfo& OutInfo)
	{
		OutInfo = FQMInteractionInfo();
		FReaction Reaction;
		if (!IsValid(Target) || Target->IsActorBeingDestroyed() || !User || Target == User->GetOwner() || Target == User->GetAvatar())
		{
			return Reaction;
		}
		const UClass* Interface = UQMInteractable::StaticClass();
		if (Target->GetClass()->ImplementsInterface(Interface))
		{
			Reaction.Handler = Target;
			Reaction.Type = IQMInteractable::Execute_GetInteraction(Target, User, OutInfo) ? EReaction::Custom : EReaction::None;
			return Reaction;
		}
		for (UActorComponent* Component : Target->GetComponents())
		{
			FQMInteractionInfo Info;
			if (Component && Component->GetClass()->ImplementsInterface(Interface) && IQMInteractable::Execute_GetInteraction(Component, User, Info))
			{
				OutInfo = Info;
				Reaction.Handler = Component;
				Reaction.Type = EReaction::Custom;
				return Reaction;
			}
		}

		UQMInventoryComponent* Container = UQMInventoryComponent::FindOn(Target);
		Reaction.Inventory = Container;
		if (Container && Container->BelongsToPlayer())
		{
			OutInfo.Action = LOCTEXT("ActionTrade", "Trade");
			OutInfo.Name = Container->GetInventoryName();
			Reaction.Type = UQMSettings::Get().bAllowPlayerTrading ? EReaction::Trade : EReaction::None;
			return Reaction;
		}
		if (Container && Container->IsOwnerControlled() && !Container->bCanBeOpenedWhileControlled)
		{
			// Characters that are alive are neither furniture nor loot.
			return Reaction;
		}
		if (!Container || !Container->bCanBeOpened)
		{
			Reaction.Type = DescribePickup(Target, User, OutInfo) ? EReaction::PickUp : EReaction::None;
			return Reaction;
		}

		FQMInteractionInfo PickupInfo;
		if (DescribePickup(Target, User, PickupInfo))
		{
			OutInfo.AlternateAction = PickupInfo.Action;
			OutInfo.Item = PickupInfo.Item;
		}
		OutInfo.Action = Target->IsA<APawn>() && !Container->IsOwnerControlled() ? LOCTEXT("ActionSearch", "Search") : LOCTEXT("ActionOpen", "Open");
		OutInfo.Name = Container->GetInventoryName();
		if (Container->bLocked)
		{
			OutInfo.bAvailable = HasMatchingKey(*User, *Container);
			OutInfo.Action = OutInfo.bAvailable ? LOCTEXT("ActionUnlock", "Unlock") : OutInfo.Action;
			OutInfo.Detail = OutInfo.bAvailable ? FText::GetEmpty() : QMText::GetResultText(EQMResult::ContainerLocked);
		}
		Reaction.Type = EReaction::Open;
		return Reaction;
	}
}

bool IQMInteractable::GetInteraction_Implementation(UQMInventoryComponent* User, FQMInteractionInfo& Info) const
{
	Info.Action = LOCTEXT("ActionInteract", "Interact");
	return true;
}

FQMOperationResult IQMInteractable::Interact_Implementation(UQMInventoryComponent* User, bool bAlternate)
{
	return FQMOperationResult(EQMResult::NothingToDo);
}

bool QMInteraction::Describe(AActor* Target, UQMInventoryComponent* User, FQMInteractionInfo& OutInfo)
{
	return FindReaction(Target, User, OutInfo).Type != EReaction::None;
}

FQMOperationResult QMInteraction::Execute(AActor* Target, UQMInventoryComponent* User, bool bAlternate)
{
	// The client has already asked the same question, but its answer does not count.
	FQMInteractionInfo Info;
	const FReaction Reaction = FindReaction(Target, User, Info);
	switch (Reaction.Type)
	{
	case EReaction::Custom:
		return IQMInteractable::Execute_Interact(Reaction.Handler, User, bAlternate);

	case EReaction::Trade:
		return User->InviteToTrade(Reaction.Inventory);

	case EReaction::Open:
		return bAlternate && !Info.AlternateAction.IsEmpty() ? User->PickUpActor(Target) : Reaction.Inventory->OpenFor(User);

	case EReaction::PickUp:
		return User->PickUpActor(Target);

	default:
		return FQMOperationResult(EQMResult::IncompatibleAsset);
	}
}

bool QMInteraction::IsCollectedAutomatically(AActor* Target, UQMInventoryComponent* User)
{
	FQMInteractionInfo Info;
	const bool bWouldBePickedUp = FindReaction(Target, User, Info).Type == EReaction::PickUp;
	return bWouldBePickedUp && Info.bAvailable && Info.HoldDuration <= 0.f && Info.Item && Info.Item->bAutoPickup;
}

FBox QMInteraction::GetBounds(const AActor* Actor)
{
	FBox Bounds(ForceInit);
	if (!Actor)
	{
		return Bounds;
	}
	Actor->ForEachComponent<UMeshComponent>(false, [&Bounds](const UMeshComponent* Mesh)
	{
		if (Mesh->IsRegistered() && Mesh->Bounds.SphereRadius > UE_KINDA_SMALL_NUMBER)
		{
			Bounds += Mesh->Bounds.GetBox();
		}
	});
	if (!Bounds.IsValid)
	{
		Bounds = Actor->GetComponentsBoundingBox(false);
	}
	return Bounds;
}

UObject* QMInteraction::FindImplementer(AActor* Actor, const UClass* InterfaceClass)
{
	if (!Actor)
	{
		return nullptr;
	}
	if (Actor->GetClass()->ImplementsInterface(InterfaceClass))
	{
		return Actor;
	}
	for (UActorComponent* Component : Actor->GetComponents())
	{
		if (Component && Component->GetClass()->ImplementsInterface(InterfaceClass))
		{
			return Component;
		}
	}
	return nullptr;
}

#undef LOCTEXT_NAMESPACE
