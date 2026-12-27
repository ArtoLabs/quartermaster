// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMSettings.h"

#include "QMTags.h"
#include "World/QMWorldItem.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

UQMSettings::UQMSettings()
{
	InteractKey = FQMKeyBinding(EKeys::E, EKeys::Gamepad_FaceButton_Left);
	InventoryKey = FQMKeyBinding(EKeys::I, EKeys::Gamepad_Special_Left);
	AlternateKey = FQMKeyBinding(EKeys::LeftAlt, EKeys::Gamepad_LeftShoulder);
	QuickSlotKeys = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight };
	NextQuickSlotKey.GamepadKey = EKeys::Gamepad_DPad_Right;
	PreviousQuickSlotKey.GamepadKey = EKeys::Gamepad_DPad_Left;
	UseQuickSlotKey.GamepadKey = EKeys::Gamepad_DPad_Up;

	WorldItemClass = AQMWorldItem::StaticClass();
	ParcelMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Quartermaster/Meshes/SM_QM_Parcel.SM_QM_Parcel")));
	LootBagMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Quartermaster/Meshes/SM_QM_LootBag.SM_QM_LootBag")));
	HighlightMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Quartermaster/Materials/MI_QM_Highlight.MI_QM_Highlight")));
	DefaultPickupSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Quartermaster/Audio/S_QM_Pickup.S_QM_Pickup")));
	DefaultDropSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Quartermaster/Audio/S_QM_Drop.S_QM_Drop")));

	MarkedItemsFolder.Path = TEXT("/Game/Quartermaster/Items");
	WeightUnit = LOCTEXT("WeightUnit", "kg");

	const auto AddRarity = [this](const FGameplayTag& Tag, const FText& Name, const FLinearColor& Color, float ValueMultiplier, int32 ExtraModifiers)
	{
		FQMRarity& Rarity = Rarities.AddDefaulted_GetRef();
		Rarity.Tag = Tag;
		Rarity.DisplayName = Name;
		Rarity.Color = Color;
		Rarity.ValueMultiplier = ValueMultiplier;
		Rarity.ExtraRandomModifiers = ExtraModifiers;
	};
	AddRarity(QMTags::Rarity_Common, LOCTEXT("RarityCommon", "Common"), FLinearColor(0.46f, 0.49f, 0.52f), 1.f, 0);
	AddRarity(QMTags::Rarity_Uncommon, LOCTEXT("RarityUncommon", "Uncommon"), FLinearColor(0.13f, 0.55f, 0.18f), 1.5f, 0);
	AddRarity(QMTags::Rarity_Rare, LOCTEXT("RarityRare", "Rare"), FLinearColor(0.06f, 0.32f, 0.85f), 2.5f, 1);
	AddRarity(QMTags::Rarity_Epic, LOCTEXT("RarityEpic", "Epic"), FLinearColor(0.42f, 0.12f, 0.8f), 5.f, 2);
	AddRarity(QMTags::Rarity_Legendary, LOCTEXT("RarityLegendary", "Legendary"), FLinearColor(0.95f, 0.38f, 0.03f), 10.f, 3);

	const auto AddStat = [this](const FGameplayTag& Tag, const FText& Name, bool bPercentage)
	{
		FQMStatDisplay& Stat = Stats.AddDefaulted_GetRef();
		Stat.Stat = Tag;
		Stat.DisplayName = Name;
		Stat.bShowAsPercentage = bPercentage;
	};
	AddStat(QMTags::Stat_Attack, LOCTEXT("StatAttack", "Attack"), false);
	AddStat(QMTags::Stat_Armor, LOCTEXT("StatArmor", "Armor"), false);
	AddStat(QMTags::Stat_Health, LOCTEXT("StatHealth", "Health"), false);
	AddStat(QMTags::Stat_Stamina, LOCTEXT("StatStamina", "Stamina"), false);
	AddStat(QMTags::Stat_Mana, LOCTEXT("StatMana", "Mana"), false);
	AddStat(QMTags::Stat_MoveSpeed, LOCTEXT("StatMoveSpeed", "Move Speed"), true);
	AddStat(QMTags::Stat_CritChance, LOCTEXT("StatCritChance", "Critical Chance"), true);
	AddStat(QMTags::Stat_Luck, LOCTEXT("StatLuck", "Luck"), false);
	AddStat(QMTags::Stat_Durability, LOCTEXT("StatDurability", "Durability"), false);
}

const FQMRarity& UQMSettings::GetRarity(const FGameplayTag& Tag) const
{
	static const FQMRarity Fallback;
	const FQMRarity* Rarity = Rarities.FindByPredicate([&Tag](const FQMRarity& Candidate) { return Candidate.Tag == Tag; });
	return Rarity ? *Rarity : (Rarities.Num() > 0 ? Rarities[0] : Fallback);
}

int32 UQMSettings::GetRarityOrder(const FGameplayTag& Tag) const
{
	return FMath::Max(0, Rarities.IndexOfByPredicate([&Tag](const FQMRarity& Candidate) { return Candidate.Tag == Tag; }));
}

const FQMStatDisplay* UQMSettings::FindStatDisplay(const FGameplayTag& Stat) const
{
	return Stats.FindByPredicate([&Stat](const FQMStatDisplay& Candidate) { return Candidate.Stat == Stat; });
}

FText UQMSettings::GetStatName(const FGameplayTag& Stat) const
{
	const FQMStatDisplay* Display = FindStatDisplay(Stat);
	if (Display && !Display->DisplayName.IsEmpty())
	{
		return Display->DisplayName;
	}
	FString Name = Stat.ToString();
	int32 LastDot = INDEX_NONE;
	if (Name.FindLastChar(TEXT('.'), LastDot))
	{
		Name.RightChopInline(LastDot + 1);
	}
	return FText::FromString(FName::NameToDisplayString(Name, false));
}

FText UQMSettings::FormatModifierValue(const FQMStatModifier& Modifier) const
{
	const FQMStatDisplay* Display = FindStatDisplay(Modifier.Stat);
	const bool bAsPercentage = Modifier.Operation == EQMModifierOp::Percent || (Modifier.Operation == EQMModifierOp::Add && Display && Display->bShowAsPercentage);

	FNumberFormattingOptions Options;
	Options.SetAlwaysSign(Modifier.Operation != EQMModifierOp::Multiply);
	Options.SetMaximumFractionalDigits(bAsPercentage || Modifier.Operation == EQMModifierOp::Multiply ? 2 : 1);

	if (Modifier.Operation == EQMModifierOp::Multiply)
	{
		return FText::Format(LOCTEXT("ModifierTimes", "x{0}"), FText::AsNumber(Modifier.Value, &Options));
	}
	return bAsPercentage ? FText::Format(LOCTEXT("ModifierPercent", "{0}%"), FText::AsNumber(Modifier.Value * 100.f, &Options)) : FText::AsNumber(Modifier.Value, &Options);
}

FText UQMSettings::FormatModifier(const FQMStatModifier& Modifier) const
{
	return FText::Format(LOCTEXT("ModifierFull", "{0} {1}"), FormatModifierValue(Modifier), GetStatName(Modifier.Stat));
}

FText UQMSettings::FormatWeight(float Weight) const
{
	FNumberFormattingOptions Options;
	Options.SetMaximumFractionalDigits(Weight < 10.f ? 2 : 1);
	return FText::Format(LOCTEXT("WeightFormat", "{0} {1}"), FText::AsNumber(Weight, &Options), WeightUnit);
}

#undef LOCTEXT_NAMESPACE
