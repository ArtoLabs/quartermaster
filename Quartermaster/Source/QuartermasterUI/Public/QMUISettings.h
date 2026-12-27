// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Engine/DeveloperSettings.h"
#include "QMSettings.h"
#include "QMUITypes.h"
#include "QMUISettings.generated.h"

class AQMPreviewStage;
class UMaterialInterface;
class UQMHud;
class UQMScreen;
class UQMUITheme;

/** Options of the built-in UI. Project Settings > Plugins > Quartermaster UI. */
UCLASS(Config = Quartermaster, DefaultConfig, meta = (DisplayName = "Quartermaster UI"))
class QUARTERMASTERUI_API UQMUISettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UQMUISettings();

	static const UQMUISettings& Get() { return *GetDefault<UQMUISettings>(); }
	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

	// --------------------------------------------------------------------------------------------------------- General

	/** Shows the built-in UI. Turn this off if the project has its own. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "General")
	bool bEnabled = true;

	/** Colors, fonts, icons and sounds. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "General")
	TSoftObjectPtr<UQMUITheme> Theme;

	/** Size of everything in the UI. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "General", meta = (ClampMin = "0.5", ClampMax = "2"))
	float Scale = 1.f;

	/** The window that shows the inventory and everything the player opens. Choose your own Blueprint to change it. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "General")
	TSoftClassPtr<UQMScreen> ScreenClass;

	/** What is visible during the game: quick slots, prompts and notifications. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "General")
	TSoftClassPtr<UQMHud> HudClass;

	/** Position among other widgets in the viewport. Higher values are in front. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "General")
	int32 ZOrder = 50;

	// ------------------------------------------------------------------------------------------------ While playing

	/** Shows the quick slots at the bottom of the screen. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "While Playing")
	bool bShowQuickSlots = true;

	/** Shows what the interact key does while the player looks at something. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "While Playing")
	bool bShowPrompt = true;

	/** Lists received items, and explains why something is not possible. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "While Playing")
	bool bShowNotifications = true;

	/** Seconds until a message disappears. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "While Playing", meta = (ClampMin = "0.5", Units = "s", EditCondition = "bShowNotifications"))
	float NotificationDuration = 4.f;

	// ---------------------------------------------------------------------------------------------- Inventory screen

	/** Lets the player keep walking while the screen is open. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Inventory Screen")
	bool bAllowMovement = false;

	/** Pauses the game while the screen is open. Only works in single player games. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Inventory Screen")
	bool bPauseGame = false;

	/** Shows the character with its equipment next to the inventory. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Inventory Screen")
	bool bShowCharacter = true;

	/** Films the character. Choose your own Blueprint to change its light. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Inventory Screen", meta = (EditCondition = "bShowCharacter"))
	TSoftClassPtr<AQMPreviewStage> PreviewStageClass;

	/** Turns what the stage has filmed into a picture for the UI. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Inventory Screen", meta = (EditCondition = "bShowCharacter"))
	TSoftObjectPtr<UMaterialInterface> PreviewMaterial;

	/** Offers crafting without a station if the character has a crafting component. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Inventory Screen")
	bool bShowHandCrafting = true;

	/** How many slots are next to each other in containers that are not grids. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Inventory Screen", meta = (ClampMin = "1", ClampMax = "20"))
	int32 SlotsPerRow = 6;

	/** Asks before an item is destroyed. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Inventory Screen")
	bool bConfirmDestroying = true;

	/** Shows what the player wears next to the item under the cursor. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Inventory Screen")
	bool bCompareWithEquipment = true;

	/** Shows which keys can be used at the bottom of the screen. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Inventory Screen")
	bool bShowKeyHints = true;

	// ----------------------------------------------------------------------------------------------------------- Keys

	/** Closes the screen. The inventory key works as well. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Keys")
	FQMKeyBinding CloseKey;

	/** Uses or equips an item, takes it out of a container, or sells it. Double-clicking does the same. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Keys")
	FQMKeyBinding PrimaryKey;

	/** Moves an item to the other container. Clicking while holding Ctrl does the same. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Keys")
	FQMKeyBinding TransferKey;

	/** Lists everything that can be done with an item. The right mouse button does the same. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Keys")
	FQMKeyBinding MenuKey;

	/** Picks an item up and puts it down again without a mouse. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Keys")
	FQMKeyBinding MoveKey;

	/** Turns the item that is being moved. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Keys")
	FQMKeyBinding RotateKey;

	/** Divides a stack. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Keys")
	FQMKeyBinding SplitKey;

	/** Drops an item into the world. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Keys")
	FQMKeyBinding DropKey;

	/** Marks an item as a favorite. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Keys")
	FQMKeyBinding FavoriteKey;

	/** Changes between the tabs of the screen. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Keys")
	FQMKeyBinding NextTabKey;
};
