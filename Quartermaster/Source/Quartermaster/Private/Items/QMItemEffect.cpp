// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Items/QMItemEffect.h"

#include "Crafting/QMRecipe.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "Kismet/GameplayStatics.h"
#include "Loot/QMLootTable.h"
#include "QMSettings.h"
#include "QMTags.h"
#include "QMWorldContext.h"
#include "QuartermasterModule.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

UWorld* UQMItemEffect::GetWorld() const
{
	return FQMWorldContext::Find(*this);
}

bool UQMItemEffect::CanApply_Implementation(const FQMUseContext& Context) const
{
	return true;
}

void UQMItemEffect::Apply_Implementation(const FQMUseContext& Context) const
{
}

FText UQMItemEffect::GetDescription_Implementation() const
{
	return FText::GetEmpty();
}

// ------------------------------------------------------------------------------------------------------------ Modify stat

void UQMEffect_ModifyStat::Apply_Implementation(const FQMUseContext& Context) const
{
	if (!Context.Inventory)
	{
		return;
	}
	UWorld* World = Context.Inventory->GetWorld();
	if (Duration <= 0.f || !World)
	{
		Context.Inventory->ApplyStatEffect(Stat, Amount);
		return;
	}

	// Two portions per second. Rounding errors go into the last one, so that the total is always right.
	const int32 PortionCount = FMath::Max(1, FMath::RoundToInt32(Duration * 2.f));
	struct FProgress
	{
		FTimerHandle Timer;
		int32 Applied = 0;
	};
	const TSharedRef<FProgress> Progress = MakeShared<FProgress>();
	const TWeakObjectPtr<UQMInventoryComponent> Inventory(Context.Inventory);
	const FTimerDelegate Apply = FTimerDelegate::CreateLambda([Progress, Inventory, PortionCount, ChangedStat = Stat, Total = Amount]
	{
		UQMInventoryComponent* Target = Inventory.Get();
		if (!Target || !Target->GetWorld())
		{
			return;
		}
		++Progress->Applied;
		const float Portion = Total * Progress->Applied / PortionCount - Total * (Progress->Applied - 1) / PortionCount;
		if (Progress->Applied >= PortionCount)
		{
			Target->GetWorld()->GetTimerManager().ClearTimer(Progress->Timer);
		}
		Target->ApplyStatEffect(ChangedStat, Portion);
	});
	World->GetTimerManager().SetTimer(Progress->Timer, Apply, Duration / PortionCount, true);
}

FText UQMEffect_ModifyStat::GetDescription_Implementation() const
{
	FNumberFormattingOptions Options;
	Options.SetMaximumFractionalDigits(1);
	const FText Value = FText::AsNumber(FMath::Abs(Amount), &Options);
	const FText Name = UQMSettings::Get().GetStatName(Stat);
	if (Duration > 0.f)
	{
		const FText Seconds = FText::AsNumber(Duration, &Options);
		return Amount >= 0.f ? FText::Format(LOCTEXT("EffectRestoreOverTime", "Restores {0} {1} over {2} seconds"), Value, Name, Seconds)
			: FText::Format(LOCTEXT("EffectDrainOverTime", "Costs {0} {1} over {2} seconds"), Value, Name, Seconds);
	}
	return Amount >= 0.f ? FText::Format(LOCTEXT("EffectRestore", "Restores {0} {1}"), Value, Name) : FText::Format(LOCTEXT("EffectDrain", "Costs {0} {1}"), Value, Name);
}

// ----------------------------------------------------------------------------------------------------------------- Damage

void UQMEffect_Damage::Apply_Implementation(const FQMUseContext& Context) const
{
	if (Context.User)
	{
		const APawn* Pawn = Cast<APawn>(Context.User);
		UGameplayStatics::ApplyDamage(Context.User, Damage, Pawn ? Pawn->GetController() : nullptr, Context.User, UDamageType::StaticClass());
	}
}

FText UQMEffect_Damage::GetDescription_Implementation() const
{
	return FText::Format(LOCTEXT("EffectDamage", "Deals {0} damage to whoever uses it"), FText::AsNumber(FMath::RoundToInt32(Damage)));
}

// ------------------------------------------------------------------------------------------------------------- Give items

void UQMEffect_GiveItems::Apply_Implementation(const FQMUseContext& Context) const
{
	if (!Context.Inventory)
	{
		return;
	}
	FRandomStream Random(FMath::Rand());
	TArray<FQMItemInstance> Rewards;
	for (const FQMItemQuantity& Reward : Items)
	{
		if (Reward.Item && Reward.Quantity > 0)
		{
			const int32 UnitsPerInstance = Reward.Item->GetMaxStackSize() > 1 ? Reward.Quantity : 1;
			for (int32 Given = 0; Given < Reward.Quantity; Given += UnitsPerInstance)
			{
				Rewards.Add(Reward.Item->CreateInstance(UnitsPerInstance, Context.Item.State.Level, Random));
			}
		}
	}
	if (LootTable)
	{
		LootTable->RollInto(Random, Context.Item.State.Level, 0.f, Context.Inventory, Rewards);
	}
	for (const FQMItemInstance& Reward : Rewards)
	{
		Context.Inventory->GiveItem(Reward, EQMAcquireReason::Looted);
	}
}

FText UQMEffect_GiveItems::GetDescription_Implementation() const
{
	TArray<FText> Names;
	for (const FQMItemQuantity& Reward : Items)
	{
		if (Reward.Item && Reward.Quantity > 0)
		{
			Names.Add(Reward.Quantity > 1 ? FText::Format(LOCTEXT("EffectItemQuantity", "{0} \u00d7{1}"), Reward.Item->DisplayName, Reward.Quantity) : Reward.Item->DisplayName);
		}
	}
	if (LootTable)
	{
		Names.Add(LOCTEXT("EffectRandomItems", "random items"));
	}
	return Names.Num() > 0 ? FText::Format(LOCTEXT("EffectGiveItems", "Gives {0}"), FText::Join(FText::AsCultureInvariant(TEXT(", ")), Names)) : FText::GetEmpty();
}

// ------------------------------------------------------------------------------------------------------------ Spawn actor

bool UQMEffect_SpawnActor::CanApply_Implementation(const FQMUseContext& Context) const
{
	return Context.User && Context.User->GetWorld() && !ActorClass.IsNull();
}

void UQMEffect_SpawnActor::Apply_Implementation(const FQMUseContext& Context) const
{
	UClass* Class = ActorClass.LoadSynchronous();
	UWorld* World = Context.User ? Context.User->GetWorld() : nullptr;
	if (!Class || !World)
	{
		return;
	}
	// The user may look up or down, but things are placed upright.
	const FTransform UserTransform(FRotator(0.f, Context.User->GetActorRotation().Yaw, 0.f), Context.User->GetActorLocation());
	FTransform Transform = RelativeTransform * UserTransform;
	if (bSnapToGround)
	{
		FHitResult Hit;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(QMSpawnEffect), false, Context.User);
		const FVector Location = Transform.GetLocation();
		if (World->LineTraceSingleByChannel(Hit, Location + FVector(0.f, 0.f, 100.f), Location - FVector(0.f, 0.f, 1000.f), ECC_WorldStatic, Params))
		{
			Transform.SetLocation(Hit.Location);
		}
	}
	FActorSpawnParameters Parameters;
	Parameters.Owner = Context.User;
	Parameters.Instigator = Cast<APawn>(Context.User);
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	World->SpawnActor<AActor>(Class, Transform, Parameters);
}

// ----------------------------------------------------------------------------------------------------------------- Repair

bool UQMEffect_Repair::CanApply_Implementation(const FQMUseContext& Context) const
{
	if (!Context.Inventory)
	{
		return false;
	}
	if (bAllEquipped)
	{
		return Context.Inventory->GetEquippedItems().ContainsByPredicate([](const FQMInventoryEntry& Entry) { return Entry.Item.GetDurabilityFraction() < 1.f; });
	}
	const FQMInventoryEntry* Target = Context.Inventory->FindEntry(Context.TargetItem);
	return Target && Target->Item.GetDurabilityFraction() < 1.f;
}

void UQMEffect_Repair::Apply_Implementation(const FQMUseContext& Context) const
{
	if (!Context.Inventory)
	{
		return;
	}
	if (!bAllEquipped)
	{
		Context.Inventory->ModifyDurability(Context.TargetItem, Amount);
		return;
	}
	for (const FQMInventoryEntry& Entry : Context.Inventory->GetEquippedItems())
	{
		Context.Inventory->ModifyDurability(Entry.Item.Id, Amount);
	}
}

FText UQMEffect_Repair::GetDescription_Implementation() const
{
	const FText Value = FText::AsNumber(FMath::RoundToInt32(Amount));
	return bAllEquipped ? FText::Format(LOCTEXT("EffectRepairAll", "Repairs everything you wear by {0}"), Value) : FText::Format(LOCTEXT("EffectRepairOne", "Repairs an item by {0}"), Value);
}

// ------------------------------------------------------------------------------------------------------- Expand inventory

void UQMEffect_ExpandInventory::Apply_Implementation(const FQMUseContext& Context) const
{
	if (!Context.Inventory)
	{
		return;
	}
	FQMCapacityModifier Total = Bonus;
	Total.Source = Bonus.Source.IsNone() && Context.Item.Definition ? Context.Item.Definition->GetItemId() : Bonus.Source;
	for (const FQMCapacityModifier& Existing : Context.Inventory->GetCapacityModifiers())
	{
		if (!Existing.SourceItem.IsValid() && Existing.Source == Total.Source && Existing.Container == Total.Container)
		{
			Total.BonusSlots += Existing.BonusSlots;
			Total.BonusRows += Existing.BonusRows;
			Total.BonusContainerWeight += Existing.BonusContainerWeight;
			Total.BonusCarryWeight += Existing.BonusCarryWeight;
			break;
		}
	}
	Context.Inventory->SetCapacityModifier(Total);
}

FText UQMEffect_ExpandInventory::GetDescription_Implementation() const
{
	return LOCTEXT("EffectExpand", "Permanently enlarges your inventory");
}

// ---------------------------------------------------------------------------------------------------------- Learn recipes

bool UQMEffect_LearnRecipes::CanApply_Implementation(const FQMUseContext& Context) const
{
	return Context.Inventory && Recipes.ContainsByPredicate([&Context](const TObjectPtr<UQMRecipe>& Recipe) { return Recipe && !Context.Inventory->KnowsRecipe(Recipe); });
}

void UQMEffect_LearnRecipes::Apply_Implementation(const FQMUseContext& Context) const
{
	for (const TObjectPtr<UQMRecipe>& Recipe : Recipes)
	{
		if (Recipe && Context.Inventory)
		{
			Context.Inventory->LearnRecipe(Recipe);
		}
	}
}

FText UQMEffect_LearnRecipes::GetDescription_Implementation() const
{
	TArray<FText> Names;
	for (const TObjectPtr<UQMRecipe>& Recipe : Recipes)
	{
		if (Recipe)
		{
			Names.Add(Recipe->GetRecipeName());
		}
	}
	return FText::Format(LOCTEXT("EffectLearn", "Teaches how to make: {0}"), FText::Join(FText::AsCultureInvariant(TEXT(", ")), Names));
}

// ----------------------------------------------------------------------------------------------------------- Upgrade item

bool UQMEffect_UpgradeItem::CanApply_Implementation(const FQMUseContext& Context) const
{
	const FQMInventoryEntry* Target = Context.Inventory ? Context.Inventory->FindEntry(Context.TargetItem) : nullptr;
	if (!Target || !Target->Item.Definition || Context.TargetItem == Context.Item.Id || (MaxLevel > 0 && Levels > 0 && Target->Item.State.Level >= MaxLevel))
	{
		return false;
	}
	return ItemTags.IsEmpty() ? Target->Item.Definition->FindFragment<UQMFragment_Equippable>() != nullptr : Target->Item.GetAllTags().HasAny(ItemTags);
}

void UQMEffect_UpgradeItem::Apply_Implementation(const FQMUseContext& Context) const
{
	const FQMInventoryEntry* Target = Context.Inventory ? Context.Inventory->FindEntry(Context.TargetItem) : nullptr;
	if (!Target)
	{
		return;
	}
	const UQMItemDefinition* Definition = Target->Item.Definition;
	const int32 OldLevel = Target->Item.State.Level;
	const int32 NewLevel = FMath::Max(0, MaxLevel > 0 ? FMath::Min(FMath::Max(MaxLevel, OldLevel), OldLevel + Levels) : OldLevel + Levels);

	TArray<FQMStatModifier> NewAffixes = Target->Item.State.Affixes;
	if (bRerollRandomStats)
	{
		FRandomStream Random(FMath::Rand());
		NewAffixes = Definition->CreateInstance(1, NewLevel, Random).State.Affixes;
	}
	for (const FQMStatModifier& Added : AddedModifiers)
	{
		FQMStatModifier* Existing = NewAffixes.FindByPredicate([&Added](const FQMStatModifier& Candidate) { return Candidate.Stat == Added.Stat && Candidate.Operation == Added.Operation; });
		if (Existing && Added.Operation != EQMModifierOp::Multiply)
		{
			Existing->Value += Added.Value;
		}
		else
		{
			NewAffixes.Add(Added);
		}
	}
	Context.Inventory->ModifyItemState(Context.TargetItem, [NewLevel, &NewAffixes](FQMItemState& State)
	{
		State.Level = NewLevel;
		State.Affixes = NewAffixes;
	});
}

FText UQMEffect_UpgradeItem::GetDescription_Implementation() const
{
	TArray<FText> Parts;
	if (Levels != 0)
	{
		Parts.Add(FText::Format(LOCTEXT("EffectUpgradeLevel", "Raises the level of an item by {0}"), FText::AsNumber(Levels)));
	}
	for (const FQMStatModifier& Added : AddedModifiers)
	{
		Parts.Add(FText::Format(LOCTEXT("EffectUpgradeModifier", "Adds {0} to an item"), UQMSettings::Get().FormatModifier(Added)));
	}
	if (bRerollRandomStats)
	{
		Parts.Add(LOCTEXT("EffectUpgradeReroll", "Rolls the random stats of an item again"));
	}
	return FText::Join(FText::AsCultureInvariant(TEXT("\n")), Parts);
}

// ---------------------------------------------------------------------------------------------------------- Call function

UFunction* UQMEffect_CallFunction::FindTargetFunction(AActor* Actor, UObject*& OutTarget) const
{
	const auto FindOn = [this](const UObject* Object) -> UFunction*
	{
		UFunction* Function = Object->FindFunction(FunctionName);
		if (!Function || Function->HasAnyFunctionFlags(FUNC_Delegate))
		{
			return nullptr;
		}
		if (Function->NumParms == 0)
		{
			return Function;
		}
		// A single number is fine as well, in either precision.
		const FProperty* Parameter = Function->PropertyLink;
		const bool bNumber = Parameter && (Parameter->IsA<FFloatProperty>() || Parameter->IsA<FDoubleProperty>()) && !Parameter->HasAnyPropertyFlags(CPF_OutParm);
		return Function->NumParms == 1 && bNumber ? Function : nullptr;
	};

	OutTarget = nullptr;
	if (!Actor || FunctionName.IsNone())
	{
		return nullptr;
	}
	if (UFunction* Function = FindOn(Actor))
	{
		OutTarget = Actor;
		return Function;
	}
	for (UActorComponent* Component : Actor->GetComponents())
	{
		if (UFunction* Function = Component ? FindOn(Component) : nullptr)
		{
			OutTarget = Component;
			return Function;
		}
	}
	return nullptr;
}

bool UQMEffect_CallFunction::CanApply_Implementation(const FQMUseContext& Context) const
{
	UObject* Target = nullptr;
	if (!FindTargetFunction(Context.User, Target))
	{
		UE_LOG(LogQuartermaster, Warning, TEXT("%s: neither %s nor its components have a function named '%s' that takes no parameter or a single number."),
			*GetPathName(), *GetNameSafe(Context.User), *FunctionName.ToString());
		return false;
	}
	return true;
}

void UQMEffect_CallFunction::Apply_Implementation(const FQMUseContext& Context) const
{
	UObject* Target = nullptr;
	UFunction* Function = FindTargetFunction(Context.User, Target);
	if (!Function)
	{
		return;
	}
	TArray<uint8, TAlignedHeapAllocator<16>> Parameters;
	Parameters.SetNumZeroed(FMath::Max<int32>(1, Function->ParmsSize));
	if (const FNumericProperty* Parameter = Function->NumParms == 1 ? CastField<FNumericProperty>(Function->PropertyLink) : nullptr)
	{
		Parameter->SetFloatingPointPropertyValue(Parameter->ContainerPtrToValuePtr<void>(Parameters.GetData()), Magnitude);
	}
	Target->ProcessEvent(Function, Parameters.GetData());
}

#undef LOCTEXT_NAMESPACE
