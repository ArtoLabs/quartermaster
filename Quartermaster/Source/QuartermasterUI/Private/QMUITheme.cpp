// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMUITheme.h"

#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Items/QMItemDefinition.h"
#include "QMIconCache.h"
#include "QMTags.h"
#include "QMUISettings.h"
#include "UObject/ConstructorHelpers.h"

UQMUITheme::UQMUITheme()
{
	if (!IsRunningDedicatedServer())
	{
		static ConstructorHelpers::FObjectFinder<UFont> Roboto(TEXT("/Engine/EngineFonts/Roboto"));
		TitleFont = FSlateFontInfo(Roboto.Object, 17, TEXT("Bold"));
		HeadingFont = FSlateFontInfo(Roboto.Object, 12, TEXT("Bold"));
		BodyFont = FSlateFontInfo(Roboto.Object, 11, TEXT("Regular"));
		SmallFont = FSlateFontInfo(Roboto.Object, 9, TEXT("Regular"));
		NumberFont = FSlateFontInfo(Roboto.Object, 11, TEXT("Bold"));
	}

	const UEnum* IconEnum = StaticEnum<EQMUIIcon>();
	for (int32 Index = 1; Index < IconEnum->NumEnums() - 1; ++Index)
	{
		const FString Name = TEXT("T_QM_Icon_") + IconEnum->GetNameStringByIndex(Index);
		Icons.Add(static_cast<EQMUIIcon>(IconEnum->GetValueByIndex(Index)), TSoftObjectPtr<UTexture2D>(FSoftObjectPath(FString::Printf(TEXT("/Quartermaster/UI/Icons/%s.%s"), *Name, *Name))));
	}
	for (const FGameplayTag& Category : { QMTags::Category_Weapon.GetTag(), QMTags::Category_Armor.GetTag(), QMTags::Category_Consumable.GetTag(), QMTags::Category_Material.GetTag(),
		QMTags::Category_Tool.GetTag(), QMTags::Category_Ammo.GetTag(), QMTags::Category_Container.GetTag(), QMTags::Category_Gem.GetTag(), QMTags::Category_Book.GetTag(),
		QMTags::Category_Key.GetTag(), QMTags::Category_Quest.GetTag(), QMTags::Category_Currency.GetTag(), QMTags::Category_Misc.GetTag() })
	{
		FString Name = Category.ToString();
		Name = TEXT("T_QM_Category_") + Name.RightChop(Name.Find(TEXT("."), ESearchCase::CaseSensitive, ESearchDir::FromEnd) + 1);
		CategoryIcons.Add(Category, TSoftObjectPtr<UTexture2D>(FSoftObjectPath(FString::Printf(TEXT("/Quartermaster/UI/Icons/%s.%s"), *Name, *Name))));
	}

	const auto Sound = [](const TCHAR* Name)
	{
		return TSoftObjectPtr<USoundBase>(FSoftObjectPath(FString::Printf(TEXT("/Quartermaster/Audio/%s.%s"), Name, Name)));
	};
	OpenSound = Sound(TEXT("S_QM_Open"));
	CloseSound = Sound(TEXT("S_QM_Close"));
	ClickSound = Sound(TEXT("S_QM_Click"));
	GrabSound = Sound(TEXT("S_QM_Grab"));
	PlaceSound = Sound(TEXT("S_QM_Place"));
	EquipSound = Sound(TEXT("S_QM_Equip"));
	MoneySound = Sound(TEXT("S_QM_Money"));
	ErrorSound = Sound(TEXT("S_QM_Error"));
}

const UQMUITheme& UQMUITheme::GetDefaultTheme()
{
	const UQMUITheme* Theme = UQMUISettings::Get().Theme.LoadSynchronous();
	return Theme ? *Theme : *GetDefault<UQMUITheme>();
}

const FSlateFontInfo& UQMUITheme::GetFont(EQMTextStyle Style) const
{
	switch (Style)
	{
	case EQMTextStyle::Title: return TitleFont;
	case EQMTextStyle::Heading: return HeadingFont;
	case EQMTextStyle::Small: return SmallFont;
	case EQMTextStyle::Number: return NumberFont;
	default: return BodyFont;
	}
}

const FSlateBrush* UQMUITheme::FindIcon(EQMUIIcon Icon) const
{
	const TSoftObjectPtr<UTexture2D>* Texture = Icons.Find(Icon);
	return Texture ? UQMIconCache::Find(*Texture) : nullptr;
}

const FSlateBrush* UQMUITheme::FindCategoryIcon(const FGameplayTag& Category) const
{
	// Subcategories without a symbol of their own use the one of the category above.
	for (FGameplayTag Tag = Category; Tag.IsValid(); Tag = Tag.RequestDirectParent())
	{
		if (const TSoftObjectPtr<UTexture2D>* Texture = CategoryIcons.Find(Tag))
		{
			return UQMIconCache::Find(*Texture);
		}
	}
	return nullptr;
}

FSlateBrush UQMUITheme::MakePanelBrush() const
{
	if (!PanelTexture)
	{
		return MakeRoundedBrush(Panel, PanelRadius, PanelOutline, 1.f);
	}
	FSlateBrush Brush = MakeImageBrush(PanelTexture, GetTextureSize(*PanelTexture), Panel);
	Brush.DrawAs = ESlateBrushDrawType::Box;
	Brush.Margin = PanelTextureMargin;
	return Brush;
}

FLinearColor UQMUITheme::GetNameColor(const UQMItemDefinition* Item) const
{
	return Item && Item->Rarity.IsValid() && Item->Rarity != QMTags::Rarity_Common ? GetReadable(Item->GetRarityColor()) : Text;
}

FLinearColor UQMUITheme::GetReadable(const FLinearColor& Color) const
{
	constexpr float LargestLuminance = 0.09f;
	const float Luminance = Color.GetLuminance();
	// Panels are light if their text is dark.
	return Text.GetLuminance() < 0.2f && Luminance > LargestLuminance ? (Color * (LargestLuminance / Luminance)).CopyWithNewOpacity(Color.A) : Color;
}

FLinearColor UQMUITheme::GetReadableOnGame(const FLinearColor& Color)
{
	constexpr float SmallestLuminance = 0.3f;
	const float Luminance = Color.GetLuminance();
	return Luminance < SmallestLuminance ? Lighten(Color, (SmallestLuminance - Luminance) / (1.f - Luminance)) : Color;
}

FSlateBrush UQMUITheme::MakeRoundedBrush(const FLinearColor& Color, float Radius, const FLinearColor& Outline, float OutlineWidth)
{
	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.TintColor = Color;
	Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(Radius, Radius, Radius, Radius), Outline, OutlineWidth);
	Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	return Brush;
}

FSlateBrush UQMUITheme::MakeImageBrush(UTexture2D* Texture, const FVector2D& Size, const FLinearColor& Tint)
{
	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::Image;
	Brush.SetResourceObject(Texture);
	Brush.SetImageSize(Size);
	Brush.TintColor = Tint;
	return Brush;
}

FVector2D UQMUITheme::GetTextureSize(const UTexture2D& Texture)
{
#if WITH_EDITOR
	if (Texture.IsCompiling())
	{
		return FVector2D(Texture.GetImportedSize());
	}
#endif
	return FVector2D(Texture.GetSizeX(), Texture.GetSizeY());
}

FLinearColor UQMUITheme::Lighten(const FLinearColor& Color, float Amount)
{
	const FLinearColor Target = Amount > 0.f ? FLinearColor(1.f, 1.f, 1.f, Color.A) : FLinearColor(0.f, 0.f, 0.f, Color.A);
	return FMath::Lerp(Color, Target, FMath::Abs(Amount));
}
