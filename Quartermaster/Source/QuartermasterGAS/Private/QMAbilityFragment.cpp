// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMAbilityFragment.h"

#include "Abilities/GameplayAbility.h"
#include "GameplayEffect.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "Quartermaster"

#if WITH_EDITOR
EDataValidationResult UQMFragment_Abilities::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	for (const FQMGrantedAbility& Granted : Abilities)
	{
		if (!Granted.Ability)
		{
			Context.AddError(LOCTEXT("AbilityMissing", "An entry in the list of abilities has no ability."));
			Result = EDataValidationResult::Invalid;
		}
	}
	for (const TSubclassOf<UGameplayEffect>& Effect : Effects)
	{
		if (!Effect)
		{
			Context.AddError(LOCTEXT("EffectMissing", "An entry in the list of effects has no gameplay effect."));
			Result = EDataValidationResult::Invalid;
		}
		else if (Effect->GetDefaultObject<UGameplayEffect>()->DurationPolicy != EGameplayEffectDurationType::Infinite)
		{
			Context.AddWarning(FText::Format(LOCTEXT("EffectNotInfinite", "{0} should have an infinite duration. It is removed when the item is taken off."), FText::FromString(Effect->GetName())));
		}
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
