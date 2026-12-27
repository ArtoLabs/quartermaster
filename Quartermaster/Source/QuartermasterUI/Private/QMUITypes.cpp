// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMUITypes.h"

#include "InputCoreTypes.h"
#include "Items/QMItemDefinition.h"
#include "QMSettings.h"
#include "QMTags.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

bool FQMItemFilter::MatchesText(const FString& SearchText, const FString& Text)
{
	TArray<FString> Words;
	SearchText.ParseIntoArrayWS(Words);
	return !Words.ContainsByPredicate([&Text](const FString& Word) { return !Text.Contains(Word, ESearchCase::IgnoreCase); });
}

bool FQMItemFilter::Matches(const FQMItemInstance& Item) const
{
	if (!Item.Definition)
	{
		return false;
	}
	if (Category.IsValid() && !Item.GetAllTags().HasTag(Category))
	{
		return false;
	}
	if (Text.IsEmpty())
	{
		return true;
	}
	const FString Searchable = FString::Printf(TEXT("%s\n%s\n%s\n%s"), *Item.GetDisplayName().ToString(), *QMUIText::GetCategoryName(Item.Definition->Category).ToString(),
		*UQMSettings::Get().GetRarity(Item.Definition->Rarity).DisplayName.ToString(), *Item.Definition->Description.ToString());
	return MatchesText(Text, Searchable);
}

FText QMUIText::GetCategoryName(const FGameplayTag& Category)
{
	if (!Category.IsValid())
	{
		return FText::GetEmpty();
	}
	static const TMap<FGameplayTag, FText> Names =
	{
		{ QMTags::Category_Weapon, LOCTEXT("CategoryWeapon", "Weapon") },
		{ QMTags::Category_Armor, LOCTEXT("CategoryArmor", "Armor") },
		{ QMTags::Category_Consumable, LOCTEXT("CategoryConsumable", "Consumable") },
		{ QMTags::Category_Material, LOCTEXT("CategoryMaterial", "Material") },
		{ QMTags::Category_Tool, LOCTEXT("CategoryTool", "Tool") },
		{ QMTags::Category_Ammo, LOCTEXT("CategoryAmmo", "Ammunition") },
		{ QMTags::Category_Container, LOCTEXT("CategoryContainer", "Container") },
		{ QMTags::Category_Gem, LOCTEXT("CategoryGem", "Gem") },
		{ QMTags::Category_Book, LOCTEXT("CategoryBook", "Book") },
		{ QMTags::Category_Key, LOCTEXT("CategoryKey", "Key") },
		{ QMTags::Category_Quest, LOCTEXT("CategoryQuest", "Quest item") },
		{ QMTags::Category_Currency, LOCTEXT("CategoryCurrency", "Currency") },
		{ QMTags::Category_Misc, LOCTEXT("CategoryMisc", "Miscellaneous") },
	};
	if (const FText* Name = Names.Find(Category))
	{
		return *Name;
	}
	FString Name = Category.ToString();
	int32 Dot = INDEX_NONE;
	if (Name.FindLastChar(TEXT('.'), Dot))
	{
		Name.RightChopInline(Dot + 1);
	}
	return FText::FromString(FName::NameToDisplayString(Name, false));
}

FText QMUIText::GetQuantity(int32 Quantity)
{
	// Large stacks would not fit into a slot.
	if (Quantity >= 10000)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = Quantity >= 100000 ? 0 : 1;
		Options.RoundingMode = ERoundingMode::ToZero;
		return Quantity >= 1000000 ? FText::Format(LOCTEXT("Millions", "{0}M"), FText::AsNumber(Quantity / 1000000.0, &Options))
			: FText::Format(LOCTEXT("Thousands", "{0}k"), FText::AsNumber(Quantity / 1000.0, &Options));
	}
	return FText::AsNumber(Quantity, &FNumberFormattingOptions::DefaultNoGrouping());
}

FText QMUIText::GetDuration(float Seconds)
{
	const int32 Total = FMath::CeilToInt(FMath::Max(0.f, Seconds));
	if (Total < 60)
	{
		return FText::Format(LOCTEXT("Seconds", "{0} s"), Total);
	}
	if (Total < 3600)
	{
		return FText::Format(LOCTEXT("Minutes", "{0} min"), FMath::DivideAndRoundUp(Total, 60));
	}
	return Total < 86400 ? FText::Format(LOCTEXT("Hours", "{0} h"), FMath::DivideAndRoundUp(Total, 3600)) : FText::Format(LOCTEXT("Days", "{0} d"), FMath::DivideAndRoundUp(Total, 86400));
}

FText QMUIText::GetKey(const FKey& Key)
{
	// The names of the engine are too long for a small box, for example "Gamepad Face Button Bottom".
	static const TMap<FKey, FText> Names =
	{
		{ EKeys::Gamepad_FaceButton_Bottom, INVTEXT("A") },
		{ EKeys::Gamepad_FaceButton_Right, INVTEXT("B") },
		{ EKeys::Gamepad_FaceButton_Left, INVTEXT("X") },
		{ EKeys::Gamepad_FaceButton_Top, INVTEXT("Y") },
		{ EKeys::Gamepad_LeftShoulder, INVTEXT("LB") },
		{ EKeys::Gamepad_RightShoulder, INVTEXT("RB") },
		{ EKeys::Gamepad_LeftTrigger, INVTEXT("LT") },
		{ EKeys::Gamepad_RightTrigger, INVTEXT("RT") },
		{ EKeys::Gamepad_LeftThumbstick, INVTEXT("LS") },
		{ EKeys::Gamepad_RightThumbstick, INVTEXT("RS") },
		{ EKeys::Escape, LOCTEXT("KeyEscape", "Esc") },
		{ EKeys::SpaceBar, LOCTEXT("KeySpace", "Space") },
		{ EKeys::LeftControl, LOCTEXT("KeyControl", "Ctrl") },
		{ EKeys::LeftShift, LOCTEXT("KeyShift", "Shift") },
		{ EKeys::LeftAlt, LOCTEXT("KeyAlt", "Alt") },
	};
	const FText* Name = Names.Find(Key);
	return Name ? *Name : Key.GetDisplayName(false);
}

#undef LOCTEXT_NAMESPACE
