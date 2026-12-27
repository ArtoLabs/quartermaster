// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Engine/DataAsset.h"
#include "Fonts/SlateFontInfo.h"
#include "GameplayTagContainer.h"
#include "QMUITypes.h"
#include "Styling/SlateBrush.h"
#include "QMUITheme.generated.h"

class UQMItemDefinition;
class USoundBase;
class UTexture2D;

/** The look of the built-in UI. Duplicate one of the included themes, or create a new one, and choose it in the project settings. */
UCLASS(BlueprintType, meta = (DisplayName = "Quartermaster UI Theme"))
class QUARTERMASTERUI_API UQMUITheme : public UDataAsset
{
	GENERATED_BODY()

public:
	UQMUITheme();

	// ---------------------------------------------------------------------------------------------------------- Colors

	/** Covers the game while the inventory is open. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor Backdrop = FLinearColor(0.004f, 0.005f, 0.008f, 0.55f);

	/** Background of panels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor Panel = FLinearColor(0.011f, 0.013f, 0.019f, 0.94f);

	/** Border of panels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor PanelOutline = FLinearColor(0.07f, 0.08f, 0.11f, 1.f);

	/** Background of slots. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor Slot = FLinearColor(0.021f, 0.025f, 0.036f, 1.f);

	/** Border of slots. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor SlotOutline = FLinearColor(0.055f, 0.063f, 0.088f, 1.f);

	/** Background of buttons. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor Button = FLinearColor(0.035f, 0.041f, 0.058f, 1.f);

	/** The slot under the cursor, selected tabs and the most important buttons. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor Accent = FLinearColor(0.91f, 0.48f, 0.09f, 1.f);

	/** Text on top of the accent color. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor AccentText = FLinearColor(0.02f, 0.012f, 0.004f, 1.f);

	/** Text on panels and slots. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor Text = FLinearColor(0.83f, 0.85f, 0.9f, 1.f);

	/** Less important text. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor MutedText = FLinearColor(0.32f, 0.35f, 0.42f, 1.f);

	/** Text outside of the panels, directly on top of the game, and numbers on top of item icons. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor OverlayText = FLinearColor(0.83f, 0.85f, 0.9f, 1.f);

	/** Improvements, and actions that are possible. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor Positive = FLinearColor(0.16f, 0.62f, 0.22f, 1.f);

	/** Disadvantages, and actions that are not possible. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor Negative = FLinearColor(0.8f, 0.08f, 0.06f, 1.f);

	/** Things that need attention, such as a worn item. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor Warning = FLinearColor(0.91f, 0.48f, 0.05f, 1.f);

	// ---------------------------------------------------------------------------------------------------------- Shapes

	/** How much the game is blurred while the inventory is open. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shapes", meta = (ClampMin = "0", ClampMax = "100"))
	float BackdropBlur = 6.f;

	/** Rounding of the corners of panels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shapes", meta = (ClampMin = "0"))
	float PanelRadius = 12.f;

	/** Space between the border of a panel and its content. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shapes", meta = (ClampMin = "0"))
	float PanelPadding = 18.f;

	/** Rounding of the corners of slots. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shapes", meta = (ClampMin = "0"))
	float SlotRadius = 6.f;

	/** Width and height of a slot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shapes", meta = (ClampMin = "16"))
	float SlotSize = 66.f;

	/** Space between slots. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shapes", meta = (ClampMin = "0"))
	float SlotSpacing = 5.f;

	/** Rounding of the corners of buttons. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shapes", meta = (ClampMin = "0"))
	float ButtonRadius = 6.f;

	/** Optional background for panels. It is tinted with the panel color. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shapes")
	TObjectPtr<UTexture2D> PanelTexture;

	/** The part of the panel texture that is not stretched, as a fraction of its size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shapes", meta = (EditCondition = "PanelTexture != nullptr"))
	FMargin PanelTextureMargin = FMargin(0.25f);

	/** Optional background for slots. It is tinted with the slot color. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shapes")
	TObjectPtr<UTexture2D> SlotTexture;

	// ----------------------------------------------------------------------------------------------------------- Fonts

	/** Titles of panels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fonts")
	FSlateFontInfo TitleFont;

	/** Names of containers and items. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fonts")
	FSlateFontInfo HeadingFont;

	/** Normal text. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fonts")
	FSlateFontInfo BodyFont;

	/** Notes and labels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fonts")
	FSlateFontInfo SmallFont;

	/** Quantities on top of icons. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fonts")
	FSlateFontInfo NumberFont;

	// ----------------------------------------------------------------------------------------------------------- Icons

	/** White symbols, which are tinted when they are used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icons")
	TMap<EQMUIIcon, TSoftObjectPtr<UTexture2D>> Icons;

	/** Symbols of the item categories. Add your own categories here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icons", meta = (Categories = "Quartermaster.Category"))
	TMap<FGameplayTag, TSoftObjectPtr<UTexture2D>> CategoryIcons;

	// ---------------------------------------------------------------------------------------------------------- Sounds

	/** The inventory opens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sounds")
	TSoftObjectPtr<USoundBase> OpenSound;

	/** The inventory closes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sounds")
	TSoftObjectPtr<USoundBase> CloseSound;

	/** A button is pressed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sounds")
	TSoftObjectPtr<USoundBase> ClickSound;

	/** An item is picked up with the cursor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sounds")
	TSoftObjectPtr<USoundBase> GrabSound;

	/** An item is put down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sounds")
	TSoftObjectPtr<USoundBase> PlaceSound;

	/** An item without a sound of its own is put on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sounds")
	TSoftObjectPtr<USoundBase> EquipSound;

	/** Something was bought or sold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sounds")
	TSoftObjectPtr<USoundBase> MoneySound;

	/** Something is not possible. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sounds")
	TSoftObjectPtr<USoundBase> ErrorSound;

	// ------------------------------------------------------------------------------------------------------- Functions

	/** The theme from the project settings, or the default look if it is missing. */
	static const UQMUITheme& GetDefaultTheme();

	const FSlateFontInfo& GetFont(EQMTextStyle Style) const;

	/** The symbol, or null while it is still being loaded. */
	const FSlateBrush* FindIcon(EQMUIIcon Icon) const;
	const FSlateBrush* FindCategoryIcon(const FGameplayTag& Category) const;

	FSlateBrush MakePanelBrush() const;

	/** Background of small elements, which never use the panel texture. */
	const FLinearColor& GetPlainPanel() const { return PanelTexture ? Slot : Panel; }

	/** Color for the name of an item on a panel. */
	FLinearColor GetNameColor(const UQMItemDefinition* Item) const;

	/** Adjusts a color that was made for dark panels, so that it can also be read on the light panels of a theme. */
	FLinearColor GetReadable(const FLinearColor& Color) const;

	/** Adjusts a color so that it can be read directly on top of the game. */
	static FLinearColor GetReadableOnGame(const FLinearColor& Color);

	static FSlateBrush MakeRoundedBrush(const FLinearColor& Color, float Radius, const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f);
	static FSlateBrush MakeImageBrush(UTexture2D* Texture, const FVector2D& Size, const FLinearColor& Tint = FLinearColor::White);

	/** The size of a texture. While the editor still prepares the texture, the engine reports the size of a placeholder. This does not. */
	static FVector2D GetTextureSize(const UTexture2D& Texture);

	/** Mixes a color with white or black. Positive amounts make it lighter. */
	static FLinearColor Lighten(const FLinearColor& Color, float Amount);
};
