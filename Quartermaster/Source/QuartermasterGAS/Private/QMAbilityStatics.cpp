// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMAbilityStatics.h"

#include "Abilities/GameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "QMAbilityLinkComponent.h"

bool UQMAbilityStatics::GetItemOfAbility(const UGameplayAbility* Ability, FQMItemInstance& Item, UQMInventoryComponent*& Inventory)
{
	Item = FQMItemInstance();
	Inventory = nullptr;
	const FGameplayAbilityActorInfo* Info = Ability && Ability->IsInstantiated() ? Ability->GetCurrentActorInfo() : nullptr;
	const UQMItemDefinition* Definition = Info ? Cast<UQMItemDefinition>(Ability->GetCurrentSourceObject()) : nullptr;
	if (!Definition)
	{
		return false;
	}
	const APawn* Pawn = Cast<APawn>(Info->AvatarActor.Get());
	for (const AActor* Candidate : { static_cast<const AActor*>(Info->AvatarActor.Get()), static_cast<const AActor*>(Info->OwnerActor.Get()), Pawn ? static_cast<const AActor*>(Pawn->GetController()) : nullptr,
		Pawn ? static_cast<const AActor*>(Pawn->GetPlayerState()) : nullptr })
	{
		UQMInventoryComponent* Found = Candidate ? UQMInventoryComponent::FindOn(Candidate) : nullptr;
		if (!Found)
		{
			continue;
		}
		const UQMAbilityLinkComponent* Link = Candidate->FindComponentByClass<UQMAbilityLinkComponent>();
		FGuid ItemId;
		const FQMInventoryEntry* Entry = Link && Link->FindItemOfAbility(Ability->GetCurrentAbilitySpecHandle(), ItemId) ? Found->FindEntry(ItemId) : nullptr;
		if (!Entry)
		{
			// Clients do not know which item it was, but two equal ones are rarely equipped at the same time.
			Entry = Found->GetEntries().FindByPredicate([Found, Definition](const FQMInventoryEntry& Other) { return Other.Item.Definition == Definition && Found->IsEquipped(Other.Item.Id); });
		}
		if (Entry)
		{
			Item = Entry->Item;
			Inventory = Found;
			return true;
		}
	}
	return false;
}

UAbilitySystemComponent* UQMAbilityStatics::GetAbilitySystem(const UQMInventoryComponent* Inventory)
{
	return UQMAbilityLinkComponent::FindAbilitySystem(Inventory);
}
