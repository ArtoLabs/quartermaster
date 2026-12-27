// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMAbilityEffects.h"

#include "Abilities/GameplayAbility.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameplayEffect.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "QMAbilityLinkComponent.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	UAbilitySystemComponent* FindTarget(const AActor* User, const UQMInventoryComponent* Inventory)
	{
		UAbilitySystemComponent* Found = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(User);
		return Found ? Found : UQMAbilityLinkComponent::FindAbilitySystem(Inventory);
	}

	float ChooseLevel(float Level, const FQMItemInstance& Item)
	{
		return Level > 0.f ? Level : static_cast<float>(FMath::Max(1, Item.State.Level));
	}
}

// ------------------------------------------------------------------------------------------------------------------ Effects

bool UQMEffect_ApplyGameplayEffect::CanApply_Implementation(const FQMUseContext& Context) const
{
	return Effect && FindTarget(Context.User, Context.Inventory);
}

void UQMEffect_ApplyGameplayEffect::Apply_Implementation(const FQMUseContext& Context) const
{
	UAbilitySystemComponent* Target = FindTarget(Context.User, Context.Inventory);
	if (!Effect || !Target)
	{
		return;
	}
	FGameplayEffectContextHandle EffectContext = Target->MakeEffectContext();
	EffectContext.AddSourceObject(Context.Item.Definition);
	const FGameplayEffectSpecHandle Spec = Target->MakeOutgoingSpec(Effect, ChooseLevel(Level, Context.Item), EffectContext);
	if (Spec.IsValid())
	{
		for (const TPair<FGameplayTag, float>& Magnitude : Magnitudes)
		{
			Spec.Data->SetSetByCallerMagnitude(Magnitude.Key, Magnitude.Value);
		}
		Target->ApplyGameplayEffectSpecToSelf(*Spec.Data);
	}
}

bool UQMEffect_ActivateAbility::CanApply_Implementation(const FQMUseContext& Context) const
{
	UAbilitySystemComponent* Target = FindTarget(Context.User, Context.Inventory);
	if (!Ability || !Target)
	{
		return false;
	}
	const UGameplayAbility* Default = Ability->GetDefaultObject<UGameplayAbility>();
	return Default->CheckCooldown(FGameplayAbilitySpecHandle(), Target->AbilityActorInfo.Get()) && Target->AbilityActorInfo.IsValid();
}

void UQMEffect_ActivateAbility::Apply_Implementation(const FQMUseContext& Context) const
{
	UAbilitySystemComponent* Target = FindTarget(Context.User, Context.Inventory);
	if (!Ability || !Target)
	{
		return;
	}
	if (const FGameplayAbilitySpec* Known = Target->FindAbilitySpecFromClass(Ability))
	{
		Target->TryActivateAbility(Known->Handle);
		return;
	}
	FGameplayAbilitySpec Spec(Ability, FMath::RoundToInt32(ChooseLevel(static_cast<float>(Level), Context.Item)), INDEX_NONE, Context.Item.Definition);
	Target->GiveAbilityAndActivateOnce(Spec);
}

void UQMEffect_SendGameplayEvent::Apply_Implementation(const FQMUseContext& Context) const
{
	if (UAbilitySystemComponent* Target = FindTarget(Context.User, Context.Inventory))
	{
		FGameplayEventData Payload;
		Payload.EventTag = EventTag;
		Payload.EventMagnitude = Magnitude;
		Payload.Instigator = Context.User;
		Payload.Target = Context.User;
		Payload.OptionalObject = Context.Item.Definition;
		Target->HandleGameplayEvent(EventTag, &Payload);
	}
}

// --------------------------------------------------------------------------------------------------------------- Conditions

bool UQMCondition_AttributeAtLeast::IsMet_Implementation(AActor* Actor, UQMInventoryComponent* Inventory) const
{
	const UAbilitySystemComponent* Target = FindTarget(Actor, Inventory);
	if (!Target || !Attribute.IsValid() || !Target->HasAttributeSetForAttribute(Attribute))
	{
		return false;
	}
	return (bUseBaseValue ? Target->GetNumericAttributeBase(Attribute) : Target->GetNumericAttribute(Attribute)) >= Minimum;
}

FText UQMCondition_AttributeAtLeast::GetRequirementText_Implementation() const
{
	const FText Name = DisplayName.IsEmpty() ? FText::FromString(FName::NameToDisplayString(Attribute.GetName(), false)) : DisplayName;
	return FText::Format(LOCTEXT("AttributeAtLeast", "{0} {1}"), Name, FText::AsNumber(Minimum));
}

bool UQMCondition_AbilitySystemTags::IsMet_Implementation(AActor* Actor, UQMInventoryComponent* Inventory) const
{
	FGameplayTagContainer OwnedTags;
	if (const UAbilitySystemComponent* Target = FindTarget(Actor, Inventory))
	{
		Target->GetOwnedGameplayTags(OwnedTags);
	}
	return OwnedTags.HasAll(RequiredTags) && !OwnedTags.HasAny(BlockedTags);
}

#undef LOCTEXT_NAMESPACE
