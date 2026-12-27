// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Items/QMItemCondition.h"

#include "GameFramework/Actor.h"
#include "GameplayTagAssetInterface.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "QMSettings.h"
#include "QMWorldContext.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

bool UQMItemCondition::IsMet_Implementation(AActor* Actor, UQMInventoryComponent* Inventory) const
{
	return true;
}

FText UQMItemCondition::GetRequirementText_Implementation() const
{
	// The display name of a class is only known in the editor.
	FString Name = GetClass()->GetName();
	Name.RemoveFromEnd(TEXT("_C"));
	return FText::FromString(FName::NameToDisplayString(Name, false));
}

UWorld* UQMItemCondition::GetWorld() const
{
	return FQMWorldContext::Find(*this);
}

bool UQMItemCondition::AreAllMet(const TArray<TObjectPtr<UQMItemCondition>>& Conditions, AActor* Actor, UQMInventoryComponent* Inventory, FText* OutUnmet)
{
	const FQMWorldContext WorldContext(Inventory ? static_cast<const UObject*>(Inventory) : Actor);
	for (const TObjectPtr<UQMItemCondition>& Condition : Conditions)
	{
		if (Condition && !Condition->IsMet(Actor, Inventory))
		{
			if (OutUnmet)
			{
				*OutUnmet = Condition->GetRequirementText();
			}
			return false;
		}
	}
	return true;
}

bool UQMCondition_HasItem::IsMet_Implementation(AActor* Actor, UQMInventoryComponent* Inventory) const
{
	return Item && Inventory && Inventory->HasItem(Item, Quantity);
}

FText UQMCondition_HasItem::GetRequirementText_Implementation() const
{
	const FText Name = Item ? Item->DisplayName : FText::GetEmpty();
	return Quantity > 1 ? FText::Format(LOCTEXT("ItemTimes", "{0} \u00d7{1}"), Name, Quantity) : Name;
}

bool UQMCondition_HasTags::IsMet_Implementation(AActor* Actor, UQMInventoryComponent* Inventory) const
{
	FGameplayTagContainer OwnedTags;
	if (const IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Actor))
	{
		TagInterface->GetOwnedGameplayTags(OwnedTags);
	}
	else if (Actor)
	{
		// Many projects keep the tags on a component, such as the ability system component.
		for (UActorComponent* Component : Actor->GetComponents())
		{
			if (const IGameplayTagAssetInterface* ComponentInterface = Cast<IGameplayTagAssetInterface>(Component))
			{
				FGameplayTagContainer ComponentTags;
				ComponentInterface->GetOwnedGameplayTags(ComponentTags);
				OwnedTags.AppendTags(ComponentTags);
			}
		}
	}
	if (Inventory)
	{
		OwnedTags.AppendTags(Inventory->GetEquipmentTags());
	}
	return OwnedTags.HasAll(RequiredTags) && !OwnedTags.HasAny(BlockedTags);
}

FText UQMCondition_HasTags::GetRequirementText_Implementation() const
{
	return RequirementText.IsEmpty() ? FText::FromString(RequiredTags.ToStringSimple()) : RequirementText;
}

bool UQMCondition_StatAtLeast::IsMet_Implementation(AActor* Actor, UQMInventoryComponent* Inventory) const
{
	return Inventory && Inventory->GetModifiedStat(Stat) >= MinValue;
}

FText UQMCondition_StatAtLeast::GetRequirementText_Implementation() const
{
	return FText::Format(LOCTEXT("StatRequirement", "{0} {1}"), UQMSettings::Get().GetStatName(Stat), FText::AsNumber(MinValue));
}

bool UQMCondition_Group::IsMet_Implementation(AActor* Actor, UQMInventoryComponent* Inventory) const
{
	const bool bAnyMet = Conditions.ContainsByPredicate([Actor, Inventory](const TObjectPtr<UQMItemCondition>& Condition) { return Condition && Condition->IsMet(Actor, Inventory); });
	return bNoneOf ? !bAnyMet : bAnyMet;
}

FText UQMCondition_Group::GetRequirementText_Implementation() const
{
	TArray<FText> Parts;
	for (const TObjectPtr<UQMItemCondition>& Condition : Conditions)
	{
		if (Condition)
		{
			Parts.Add(Condition->GetRequirementText());
		}
	}
	const FText Joined = FText::Join(LOCTEXT("OrSeparator", " or "), Parts);
	return bNoneOf ? FText::Format(LOCTEXT("NoneOf", "Not: {0}"), Joined) : Joined;
}

#undef LOCTEXT_NAMESPACE
