// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMAbilityLinkComponent.h"

#include "Abilities/GameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GameplayEffect.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "QMAbilityFragment.h"
#include "QMAbilitySettings.h"
#include "QMSettings.h"
#include "QMVersion.h"

namespace
{
	FGameplayTag FindSetByCallerTag(const FGameplayTag& Stat, const TCHAR* Suffix)
	{
		return Stat.IsValid() ? FGameplayTag::RequestGameplayTag(*(TEXT("SetByCaller.") + Stat.ToString() + Suffix), false) : FGameplayTag();
	}

	int32 GetItemLevel(const FQMItemInstance& Item)
	{
		return FMath::Max(1, Item.State.Level);
	}

	/** Adds tags on the server and on all clients. */
	void AddTags(UAbilitySystemComponent& Target, const FGameplayTagContainer& Tags)
	{
#if QM_UE_AT_LEAST(5, 7)
		Target.AddLooseGameplayTags(Tags, 1, EGameplayTagReplicationState::TagAndCountToAll);
#else
		Target.AddLooseGameplayTags(Tags);
		Target.AddReplicatedLooseGameplayTags(Tags);
#endif
	}

	/** Takes back what AddTags has added. */
	void RemoveTags(UAbilitySystemComponent& Target, const FGameplayTagContainer& Tags)
	{
#if QM_UE_AT_LEAST(5, 7)
		Target.RemoveLooseGameplayTags(Tags, 1, EGameplayTagReplicationState::TagAndCountToAll);
#else
		Target.RemoveLooseGameplayTags(Tags);
		Target.RemoveReplicatedLooseGameplayTags(Tags);
#endif
	}
}

UQMAbilityLinkComponent::UQMAbilityLinkComponent()
{
	// Equipment is applied at once. Ticking only finds out whether the player controls another character now.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.2f;
}

// --------------------------------------------------------------------------------------------------------------- Connection

UAbilitySystemComponent* UQMAbilityLinkComponent::FindAbilitySystem(const UQMInventoryComponent* ForInventory)
{
	const AActor* Avatar = ForInventory ? ForInventory->GetAvatar() : nullptr;
	if (UAbilitySystemComponent* Found = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Avatar))
	{
		return Found;
	}
	const APawn* Pawn = Cast<APawn>(Avatar);
	if (UAbilitySystemComponent* Found = Pawn ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn->GetPlayerState()) : nullptr)
	{
		return Found;
	}
	if (UAbilitySystemComponent* Found = Pawn ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn->GetController()) : nullptr)
	{
		return Found;
	}
	return ForInventory ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(ForInventory->GetOwner()) : nullptr;
}

void UQMAbilityLinkComponent::BeginPlay()
{
	Super::BeginPlay();
	UQMInventoryComponent* Found = UQMInventoryComponent::FindOn(GetOwner());
	if (!Found || !Found->HasInventoryAuthority())
	{
		// Everything is granted by the server and replicated from there.
		SetComponentTickEnabled(false);
		return;
	}
	Inventory = Found;
	Found->OnInventoryChanged.AddDynamic(this, &UQMAbilityLinkComponent::HandleInventoryChanged);
	Found->OnStatEffect.AddDynamic(this, &UQMAbilityLinkComponent::HandleStatEffect);
	Refresh();
}

void UQMAbilityLinkComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UQMInventoryComponent* Previous = Inventory.Get())
	{
		Previous->OnInventoryChanged.RemoveAll(this);
		Previous->OnStatEffect.RemoveAll(this);
	}
	RevokeAll();
	Inventory.Reset();
	Super::EndPlay(EndPlayReason);
}

void UQMAbilityLinkComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (FindAbilitySystem(Inventory.Get()) != AbilitySystem.Get())
	{
		Refresh();
	}
}

void UQMAbilityLinkComponent::HandleInventoryChanged(UQMInventoryComponent* ChangedInventory)
{
	Refresh();
}

// ---------------------------------------------------------------------------------------------------------------- Equipment

void UQMAbilityLinkComponent::Refresh()
{
	const UQMInventoryComponent* Source = Inventory.Get();
	UAbilitySystemComponent* Target = FindAbilitySystem(Source);
	if (Target != AbilitySystem.Get())
	{
		RevokeAll();
		AbilitySystem = Target;
	}
	if (!Source || !Target)
	{
		return;
	}

	// Items in the sockets of equipped items count as well.
	TArray<FQMItemInstance> Active;
	for (const FQMInventoryEntry& Equipped : Source->GetEquippedItems())
	{
		if (!Equipped.Item.Definition || Equipped.Item.IsBroken())
		{
			continue;
		}
		Active.Add(Equipped.Item);
		for (const FQMContainerId& Inside : Source->GetContainersOfItem(Equipped.Item.Id))
		{
			if (Inside.Tag == QMTags::Container_Sockets)
			{
				for (const FQMInventoryEntry& Mounted : Source->GetItemsInContainer(Inside))
				{
					Active.Add(Mounted.Item);
				}
			}
		}
	}
	Active.RemoveAll([](const FQMItemInstance& Item) { return !Item.Definition || !Item.Definition->FindFragment<UQMFragment_Abilities>(); });

	for (auto It = Grants.CreateIterator(); It; ++It)
	{
		const FQMItemInstance* Item = Active.FindByPredicate([&It](const FQMItemInstance& Candidate) { return Candidate.Id == It.Key(); });
		if (!Item || GetItemLevel(*Item) != It.Value().Level)
		{
			RevokeItem(It.Value());
			It.RemoveCurrent();
		}
	}
	for (const FQMItemInstance& Item : Active)
	{
		if (!Grants.Contains(Item.Id))
		{
			GrantItem(Item);
		}
	}
	RefreshStats();
	RefreshTags();
}

void UQMAbilityLinkComponent::GrantItem(const FQMItemInstance& Item)
{
	UAbilitySystemComponent& Target = *AbilitySystem;
	const UQMFragment_Abilities* Fragment = Item.Definition->FindFragment<UQMFragment_Abilities>();
	FGrant& Grant = Grants.Add(Item.Id);
	Grant.Level = GetItemLevel(Item);

	for (const FQMGrantedAbility& Granted : Fragment->Abilities)
	{
		if (Granted.Ability)
		{
			FGameplayAbilitySpec Spec(Granted.Ability, Granted.Level > 0 ? Granted.Level : Grant.Level, INDEX_NONE, Item.Definition);
			if (Granted.InputTag.IsValid())
			{
#if QM_UE_AT_LEAST(5, 5)
				Spec.GetDynamicSpecSourceTags().AddTag(Granted.InputTag);
#else
				Spec.DynamicAbilityTags.AddTag(Granted.InputTag);
#endif
			}
			Grant.Abilities.Add(Target.GiveAbility(Spec));
		}
	}
	if (Fragment->Effects.Num() > 0)
	{
		TArray<FQMStatModifier> Modifiers;
		Item.GetStatModifiers(Modifiers);
		const TMap<FGameplayTag, float> Magnitudes = MakeMagnitudes(Modifiers);
		for (const TSubclassOf<UGameplayEffect>& Effect : Fragment->Effects)
		{
			FGameplayEffectContextHandle Context = Target.MakeEffectContext();
			Context.AddSourceObject(Item.Definition);
			const FGameplayEffectSpecHandle Spec = Effect ? Target.MakeOutgoingSpec(Effect, static_cast<float>(Grant.Level), Context) : FGameplayEffectSpecHandle();
			if (Spec.IsValid())
			{
				for (const TPair<FGameplayTag, float>& Magnitude : Magnitudes)
				{
					Spec.Data->SetSetByCallerMagnitude(Magnitude.Key, Magnitude.Value);
				}
				Grant.Effects.Add(Target.ApplyGameplayEffectSpecToSelf(*Spec.Data));
			}
		}
	}
}

void UQMAbilityLinkComponent::RevokeItem(const FGrant& Grant)
{
	if (UAbilitySystemComponent* Target = AbilitySystem.Get())
	{
		for (const FGameplayAbilitySpecHandle& Ability : Grant.Abilities)
		{
			Target->ClearAbility(Ability);
		}
		for (const FActiveGameplayEffectHandle& Effect : Grant.Effects)
		{
			Target->RemoveActiveGameplayEffect(Effect);
		}
	}
}

void UQMAbilityLinkComponent::RevokeAll()
{
	for (const TPair<FGuid, FGrant>& Grant : Grants)
	{
		RevokeItem(Grant.Value);
	}
	Grants.Reset();
	if (UAbilitySystemComponent* Target = AbilitySystem.Get())
	{
		if (StatsEffect.IsValid())
		{
			Target->RemoveActiveGameplayEffect(StatsEffect);
		}
		RemoveTags(*Target, GrantedTags);
	}
	StatsEffect.Invalidate();
	StatMagnitudes.Reset();
	GrantedTags.Reset();
	AbilitySystem.Reset();
}

void UQMAbilityLinkComponent::RefreshTags()
{
	FGameplayTagContainer Added = Inventory->GetEquipmentTags();
	FGameplayTagContainer Removed = GrantedTags;
	Removed.RemoveTags(Added);
	const FGameplayTagContainer Current = Added;
	Added.RemoveTags(GrantedTags);
	GrantedTags = Current;
	if (Removed.Num() > 0)
	{
		RemoveTags(*AbilitySystem, Removed);
	}
	if (Added.Num() > 0)
	{
		AddTags(*AbilitySystem, Added);
	}
}

// -------------------------------------------------------------------------------------------------------------------- Stats

FGameplayTag UQMAbilityLinkComponent::GetMagnitudeTag(const FGameplayTag& Stat)
{
	return FindSetByCallerTag(Stat, TEXT(""));
}

FGameplayTag UQMAbilityLinkComponent::GetFactorTag(const FGameplayTag& Stat)
{
	return FindSetByCallerTag(Stat, TEXT(".Factor"));
}

TMap<FGameplayTag, float> UQMAbilityLinkComponent::MakeMagnitudes(const TArray<FQMStatModifier>& Modifiers)
{
	struct FSum
	{
		float Flat = 0.f;
		float Percent = 0.f;
		float Factor = 1.f;
	};
	TMap<FGameplayTag, FSum> Sums;
	for (const FQMStatDisplay& Stat : UQMSettings::Get().Stats)
	{
		Sums.Add(Stat.Stat);
	}
	for (const FQMStatModifier& Modifier : Modifiers)
	{
		FSum& Sum = Sums.FindOrAdd(Modifier.Stat);
		switch (Modifier.Operation)
		{
		case EQMModifierOp::Add: Sum.Flat += Modifier.Value; break;
		case EQMModifierOp::Percent: Sum.Percent += Modifier.Value; break;
		case EQMModifierOp::Multiply: Sum.Factor *= Modifier.Value; break;
		}
	}
	TMap<FGameplayTag, float> Result;
	for (const TPair<FGameplayTag, FSum>& Sum : Sums)
	{
		if (const FGameplayTag Flat = GetMagnitudeTag(Sum.Key); Flat.IsValid())
		{
			Result.Add(Flat, Sum.Value.Flat);
		}
		if (const FGameplayTag Factor = GetFactorTag(Sum.Key); Factor.IsValid())
		{
			Result.Add(Factor, (1.f + Sum.Value.Percent) * Sum.Value.Factor);
		}
	}
	return Result;
}

void UQMAbilityLinkComponent::RefreshStats()
{
	const TSubclassOf<UGameplayEffect> Effect = EquipmentEffect ? EquipmentEffect : TSubclassOf<UGameplayEffect>(UQMAbilitySettings::Get().EquipmentEffect.LoadSynchronous());
	if (!Effect)
	{
		return;
	}
	TArray<FQMStatModifier> Modifiers;
	Inventory->GetEquipmentModifiers(Modifiers);
	TMap<FGameplayTag, float> Magnitudes = MakeMagnitudes(Modifiers);
	if (StatsEffect.IsValid() && AbilitySystem->GetActiveGameplayEffect(StatsEffect))
	{
		if (!Magnitudes.OrderIndependentCompareEqual(StatMagnitudes))
		{
			AbilitySystem->UpdateActiveGameplayEffectSetByCallerMagnitudes(StatsEffect, Magnitudes);
			StatMagnitudes = MoveTemp(Magnitudes);
		}
		return;
	}
	FGameplayEffectContextHandle Context = AbilitySystem->MakeEffectContext();
	Context.AddSourceObject(Inventory.Get());
	const FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(Effect, 1.f, Context);
	if (Spec.IsValid())
	{
		for (const TPair<FGameplayTag, float>& Magnitude : Magnitudes)
		{
			Spec.Data->SetSetByCallerMagnitude(Magnitude.Key, Magnitude.Value);
		}
		StatsEffect = AbilitySystem->ApplyGameplayEffectSpecToSelf(*Spec.Data);
		StatMagnitudes = MoveTemp(Magnitudes);
	}
}

void UQMAbilityLinkComponent::HandleStatEffect(UQMInventoryComponent* SourceInventory, FGameplayTag Stat, float Amount)
{
	const TSubclassOf<UGameplayEffect>* Own = StatChangeEffects.Find(Stat);
	const TSoftClassPtr<UGameplayEffect>* Shared = UQMAbilitySettings::Get().StatChangeEffects.Find(Stat);
	const TSubclassOf<UGameplayEffect> Effect = Own && *Own ? *Own : TSubclassOf<UGameplayEffect>(Shared ? Shared->LoadSynchronous() : nullptr);
	UAbilitySystemComponent* Target = FindAbilitySystem(SourceInventory);
	if (!Effect || !Target)
	{
		return;
	}
	const FGameplayEffectSpecHandle Spec = Target->MakeOutgoingSpec(Effect, 1.f, Target->MakeEffectContext());
	if (Spec.IsValid())
	{
		if (const FGameplayTag Magnitude = GetMagnitudeTag(Stat); Magnitude.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(Magnitude, Amount);
		}
		Spec.Data->SetSetByCallerMagnitude(Stat, Amount);
		Target->ApplyGameplayEffectSpecToSelf(*Spec.Data);
	}
}

bool UQMAbilityLinkComponent::FindItemOfAbility(const FGameplayAbilitySpecHandle& Ability, FGuid& ItemId) const
{
	for (const TPair<FGuid, FGrant>& Grant : Grants)
	{
		if (Grant.Value.Abilities.Contains(Ability))
		{
			ItemId = Grant.Key;
			return true;
		}
	}
	return false;
}
