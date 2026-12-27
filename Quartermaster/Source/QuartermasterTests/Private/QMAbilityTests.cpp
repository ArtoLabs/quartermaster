// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "QMAbilityEffects.h"
#include "QMAbilityFragment.h"
#include "QMAbilityLinkComponent.h"
#include "QMAbilityStatics.h"
#include "QMTestAbilities.h"
#include "QMTestWorld.h"
#include "QMVersion.h"

void UQMTestAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	++ActivationCount;
	FQMItemInstance Item;
	UQMInventoryComponent* Inventory = nullptr;
	UQMAbilityStatics::GetItemOfAbility(this, Item, Inventory);
	LastItem = Item.Id;
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

namespace
{
	void SetModifier(UClass* Effect, EGameplayEffectDurationType Duration, const TArray<TTuple<FGameplayAttribute, EGameplayModOp::Type, FGameplayTag>>& Modifiers)
	{
		UGameplayEffect* Default = Effect->GetDefaultObject<UGameplayEffect>();
		Default->DurationPolicy = Duration;
		Default->Modifiers.Reset();
		for (const TTuple<FGameplayAttribute, EGameplayModOp::Type, FGameplayTag>& Modifier : Modifiers)
		{
			FSetByCallerFloat Magnitude;
			Magnitude.DataTag = Modifier.Get<2>();
			FGameplayModifierInfo& Info = Default->Modifiers.AddDefaulted_GetRef();
			Info.Attribute = Modifier.Get<0>();
			Info.ModifierOp = Modifier.Get<1>();
			Info.ModifierMagnitude = FGameplayEffectModifierMagnitude(Magnitude);
		}
	}

	struct FAbilityPlayer
	{
		UQMInventoryComponent* Inventory = nullptr;
		UAbilitySystemComponent* AbilitySystem = nullptr;
		UQMAbilityLinkComponent* Link = nullptr;

		explicit FAbilityPlayer(FQMTestWorld& World)
		{
			const FGameplayTag Attack = UQMAbilityLinkComponent::GetMagnitudeTag(QMTags::Stat_Attack);
			SetModifier(UQMTestEquipmentEffect::StaticClass(), EGameplayEffectDurationType::Infinite,
			{
				{ UQMTestAttributes::GetAttackAttribute(), EGameplayModOp::Additive, Attack },
				{ UQMTestAttributes::GetAttackAttribute(), EGameplayModOp::Multiplicitive, UQMAbilityLinkComponent::GetFactorTag(QMTags::Stat_Attack) },
			});
			SetModifier(UQMTestStrengthEffect::StaticClass(), EGameplayEffectDurationType::Infinite, { { UQMTestAttributes::GetStrengthAttribute(), EGameplayModOp::Additive, Attack } });
			SetModifier(UQMTestHealingEffect::StaticClass(), EGameplayEffectDurationType::Instant, { { UQMTestAttributes::GetHealthAttribute(), EGameplayModOp::Additive, UQMAbilityLinkComponent::GetMagnitudeTag(QMTags::Stat_Health) } });

			// The ability system only activates abilities of players that the engine calls local. In a game, attaching the player does this.
			Inventory = World.SpawnPlayer();
			Inventory->GetPlayerController()->SetAsLocalPlayerController();
			AActor* Character = Inventory->GetOwner();
			AbilitySystem = NewObject<UAbilitySystemComponent>(Character);
			AbilitySystem->RegisterComponent();
			AbilitySystem->AddAttributeSetSubobject(NewObject<UQMTestAttributes>(Character));
			AbilitySystem->InitAbilityActorInfo(Character, Character);

			// Nobody has added this component. It appears on its own as soon as there is an ability system component.
			World.Advance(1.f);
			Link = Character->FindComponentByClass<UQMAbilityLinkComponent>();
			if (Link)
			{
				Link->EquipmentEffect = UQMTestEquipmentEffect::StaticClass();
				Link->StatChangeEffects.Add(QMTags::Stat_Health, UQMTestHealingEffect::StaticClass());
				Link->Refresh();
			}
		}

		float Get(const FGameplayAttribute& Attribute) const { return AbilitySystem->GetNumericAttribute(Attribute); }
	};
}

QM_TEST(FQMAbilityEquipmentTest, "Abilities.Equipment")
{
	FQMTestWorld World(*this);
	const FAbilityPlayer Player(World);
	if (!TestNotNull(TEXT("The inventory is connected automatically"), Player.Link))
	{
		return false;
	}
	const FGameplayTag InputTag = QMTags::Slot_MainHand;
	const auto MakeSword = [&](const TCHAR* Name, float Attack)
	{
		return World.MakeItem(Name, 1, [&](UQMItemDefinition& Item)
		{
			UQMFragment_Equippable& Equippable = FQMTestWorld::AddFragment<UQMFragment_Equippable>(Item);
			Equippable.Slots.AddTag(QMTags::Slot_MainHand);
			Equippable.GrantedTags.AddTag(QMTags::Category_Weapon);
			UQMFragment_Stats& Stats = FQMTestWorld::AddFragment<UQMFragment_Stats>(Item);
			FQMStatModifier& Flat = Stats.Modifiers.AddDefaulted_GetRef();
			Flat.Stat = QMTags::Stat_Attack;
			Flat.Value = Attack;
			FQMStatModifier& Percent = Stats.Modifiers.AddDefaulted_GetRef();
			Percent.Stat = QMTags::Stat_Attack;
			Percent.Operation = EQMModifierOp::Percent;
			Percent.Value = 0.5f;
			UQMFragment_Abilities& Abilities = FQMTestWorld::AddFragment<UQMFragment_Abilities>(Item);
			FQMGrantedAbility& Granted = Abilities.Abilities.AddDefaulted_GetRef();
			Granted.Ability = UQMTestAbility::StaticClass();
			Granted.InputTag = InputTag;
			Abilities.Effects.Add(UQMTestStrengthEffect::StaticClass());
		});
	};
	UQMItemDefinition* Sword = MakeSword(TEXT("AbilitySword"), 20.f);
	UQMItemDefinition* Axe = MakeSword(TEXT("AbilityAxe"), 6.f);
	Player.Inventory->AddItem(Sword, 1);
	Player.Inventory->AddItem(Axe, 1);
	const FGuid SwordId = FQMTestWorld::FindId(*Player.Inventory, Sword);

	TestEqual(TEXT("Attack without a weapon"), Player.Get(UQMTestAttributes::GetAttackAttribute()), 10.f);
	World.Expect(TEXT("Equipping the sword"), Player.Inventory->EquipItem(SwordId), EQMResult::Success);
	TestEqual(TEXT("Attack with the sword: (10 + 20) * 1.5"), Player.Get(UQMTestAttributes::GetAttackAttribute()), 45.f);
	TestEqual(TEXT("The effect of the sword receives its stats"), Player.Get(UQMTestAttributes::GetStrengthAttribute()), 25.f);
	TestTrue(TEXT("The tags are on the ability system"), Player.AbilitySystem->HasMatchingGameplayTag(QMTags::Category_Weapon));
	TestEqual(TEXT("One ability"), Player.AbilitySystem->GetActivatableAbilities().Num(), 1);
#if QM_UE_AT_LEAST(5, 5)
	TestTrue(TEXT("The input tag was added"), Player.AbilitySystem->GetActivatableAbilities().Num() > 0 && Player.AbilitySystem->GetActivatableAbilities()[0].GetDynamicSpecSourceTags().HasTagExact(InputTag));
#else
	TestTrue(TEXT("The input tag was added"), Player.AbilitySystem->GetActivatableAbilities().Num() > 0 && Player.AbilitySystem->GetActivatableAbilities()[0].DynamicAbilityTags.HasTagExact(InputTag));
#endif

	UQMTestAbility::ActivationCount = 0;
	UQMTestAbility::LastItem.Invalidate();
	Player.AbilitySystem->TryActivateAbilityByClass(UQMTestAbility::StaticClass());
	TestTrue(TEXT("The ability knows its item"), UQMTestAbility::ActivationCount == 1 && UQMTestAbility::LastItem == SwordId);

	World.Expect(TEXT("Equipping the axe instead"), Player.Inventory->EquipItem(FQMTestWorld::FindId(*Player.Inventory, Axe)), EQMResult::Success);
	TestEqual(TEXT("Attack with the axe: (10 + 6) * 1.5"), Player.Get(UQMTestAttributes::GetAttackAttribute()), 24.f);
	TestEqual(TEXT("Still one ability"), Player.AbilitySystem->GetActivatableAbilities().Num(), 1);

	Player.Inventory->UnequipItem(FQMTestWorld::FindId(*Player.Inventory, Axe));
	TestEqual(TEXT("Attack without a weapon again"), Player.Get(UQMTestAttributes::GetAttackAttribute()), 10.f);
	TestEqual(TEXT("Strength without a weapon"), Player.Get(UQMTestAttributes::GetStrengthAttribute()), 5.f);
	TestEqual(TEXT("No abilities"), Player.AbilitySystem->GetActivatableAbilities().Num(), 0);
	TestFalse(TEXT("The tags are gone"), Player.AbilitySystem->HasMatchingGameplayTag(QMTags::Category_Weapon));

	// Everything is taken back when the inventory disappears.
	Player.Inventory->EquipItem(SwordId);
	Player.Link->DestroyComponent();
	TestEqual(TEXT("Attack after the connection was removed"), Player.Get(UQMTestAttributes::GetAttackAttribute()), 10.f);
	return true;
}

QM_TEST(FQMAbilityItemTest, "Abilities.UsingItems")
{
	FQMTestWorld World(*this);
	const FAbilityPlayer Player(World);
	if (!TestNotNull(TEXT("The inventory is connected automatically"), Player.Link))
	{
		return false;
	}
	const auto MakeUsable = [&World](const TCHAR* Name, const TFunction<void(UQMItemDefinition&, UQMFragment_Usable&)>& Configure)
	{
		return World.MakeItem(Name, 10, [&](UQMItemDefinition& Item) { Configure(Item, FQMTestWorld::AddFragment<UQMFragment_Usable>(Item)); });
	};
	const auto Use = [&Player](UQMItemDefinition* Item)
	{
		Player.Inventory->AddItem(Item, 1);
		return Player.Inventory->UseItem(FQMTestWorld::FindId(*Player.Inventory, Item));
	};

	// A simple healing potion works without a gameplay effect of its own.
	World.Expect(TEXT("Potion"), Use(MakeUsable(TEXT("Potion"), [](UQMItemDefinition& Item, UQMFragment_Usable& Usable)
	{
		UQMEffect_ModifyStat* Effect = NewObject<UQMEffect_ModifyStat>(&Item);
		Effect->Amount = 30.f;
		Usable.Effects.Add(Effect);
	})), EQMResult::Success);
	TestEqual(TEXT("Health after the potion"), Player.Get(UQMTestAttributes::GetHealthAttribute()), 80.f);

	World.Expect(TEXT("Gameplay effect"), Use(MakeUsable(TEXT("Elixir"), [](UQMItemDefinition& Item, UQMFragment_Usable& Usable)
	{
		UQMEffect_ApplyGameplayEffect* Effect = NewObject<UQMEffect_ApplyGameplayEffect>(&Item);
		Effect->Effect = UQMTestHealingEffect::StaticClass();
		Effect->Magnitudes.Add(UQMAbilityLinkComponent::GetMagnitudeTag(QMTags::Stat_Health), 5.f);
		Usable.Effects.Add(Effect);
	})), EQMResult::Success);
	TestEqual(TEXT("Health after the elixir"), Player.Get(UQMTestAttributes::GetHealthAttribute()), 85.f);

	UQMTestAbility::ActivationCount = 0;
	World.Expect(TEXT("Ability"), Use(MakeUsable(TEXT("Scroll"), [](UQMItemDefinition& Item, UQMFragment_Usable& Usable)
	{
		UQMEffect_ActivateAbility* Effect = NewObject<UQMEffect_ActivateAbility>(&Item);
		Effect->Ability = UQMTestAbility::StaticClass();
		Usable.Effects.Add(Effect);
	})), EQMResult::Success);
	TestEqual(TEXT("The scroll activated its ability"), UQMTestAbility::ActivationCount, 1);
	TestEqual(TEXT("The ability was only granted once"), Player.AbilitySystem->GetActivatableAbilities().Num(), 0);

	// Requirements that look at attributes and tags.
	UQMItemDefinition* Heavy = MakeUsable(TEXT("Heavy"), [](UQMItemDefinition& Item, UQMFragment_Usable& Usable)
	{
		UQMCondition_AttributeAtLeast* Condition = NewObject<UQMCondition_AttributeAtLeast>(&Item);
		Condition->Attribute = UQMTestAttributes::GetStrengthAttribute();
		Condition->Minimum = 12.f;
		Usable.Requirements.Add(Condition);
	});
	World.Expect(TEXT("Too weak"), Use(Heavy), EQMResult::RequirementsNotMet);
	Player.AbilitySystem->SetNumericAttributeBase(UQMTestAttributes::GetStrengthAttribute(), 12.f);
	World.Expect(TEXT("Strong enough"), Use(Heavy), EQMResult::Success);

	UQMItemDefinition* Class = MakeUsable(TEXT("Class"), [](UQMItemDefinition& Item, UQMFragment_Usable& Usable)
	{
		UQMCondition_AbilitySystemTags* Condition = NewObject<UQMCondition_AbilitySystemTags>(&Item);
		Condition->RequiredTags.AddTag(QMTags::Category_Book);
		Usable.Requirements.Add(Condition);
	});
	World.Expect(TEXT("Without the tag"), Use(Class), EQMResult::RequirementsNotMet);
	Player.AbilitySystem->AddLooseGameplayTag(QMTags::Category_Book);
	World.Expect(TEXT("With the tag"), Use(Class), EQMResult::Success);
	return true;
}
