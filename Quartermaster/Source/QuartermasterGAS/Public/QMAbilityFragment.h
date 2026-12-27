// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Items/QMItemFragment.h"
#include "Templates/SubclassOf.h"
#include "QMAbilityFragment.generated.h"

class UGameplayAbility;
class UGameplayEffect;

/** An ability that comes with an item. */
USTRUCT(BlueprintType)
struct QUARTERMASTERGAS_API FQMGrantedAbility
{
	GENERATED_BODY()

	/** The ability to grant. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability")
	TSubclassOf<UGameplayAbility> Ability;

	/** 0 uses the level of the item. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability", meta = (ClampMin = "0"))
	int32 Level = 0;

	/** Added to the granted ability, so that your input code can tell which key activates it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability")
	FGameplayTag InputTag;
};

/**
 * Grants abilities and applies gameplay effects while the item is equipped, or mounted on an equipped item. The character
 * needs an ability system component.
 */
UCLASS(meta = (DisplayName = "Abilities"))
class QUARTERMASTERGAS_API UQMFragment_Abilities : public UQMItemFragment
{
	GENERATED_BODY()

public:
	/** The source object of the granted abilities is the item definition. Get Item Of Ability finds the item itself. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Abilities", meta = (TitleProperty = "Ability"))
	TArray<FQMGrantedAbility> Abilities;

	/**
	 * Applied with the level of the item, and removed when it is taken off. The stats of the item are passed as Set By Caller
	 * with tags such as SetByCaller.Quartermaster.Stat.Attack.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Abilities")
	TArray<TSubclassOf<UGameplayEffect>> Effects;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
