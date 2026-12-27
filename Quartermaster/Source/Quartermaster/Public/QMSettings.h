// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Engine/DeveloperSettings.h"
#include "Engine/EngineTypes.h"
#include "GameplayTagContainer.h"
#include "InputCoreTypes.h"
#include "QMTypes.h"
#include "QMSettings.generated.h"

class AQMWorldItem;
class UInputAction;
class UMaterialInterface;
class UQMInventoryProfile;
class USoundBase;
class UStaticMesh;

/** One tier of item rarity. The order of the list in the project settings is the sort order, lowest first. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMRarity
{
	GENERATED_BODY()

	/** Identifies the rarity in items and queries. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rarity", meta = (Categories = "Quartermaster.Rarity"))
	FGameplayTag Tag;

	/** Name shown to players. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rarity")
	FText DisplayName;

	/** Color of names and slot borders. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rarity")
	FLinearColor Color = FLinearColor(0.55f, 0.55f, 0.55f);

	/** Multiplies the base value of items of this rarity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rarity", meta = (ClampMin = "0"))
	float ValueMultiplier = 1.f;

	/** Additional random modifiers for items of this rarity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rarity", meta = (ClampMin = "0"))
	int32 ExtraRandomModifiers = 0;
};

/** How a stat is shown to the player. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMStatDisplay
{
	GENERATED_BODY()

	/** The stat that is described here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stat", meta = (Categories = "Quartermaster.Stat"))
	FGameplayTag Stat;

	/** Name shown to players. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stat")
	FText DisplayName;

	/** Show added values as percentages: 0.05 appears as 5%. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stat")
	bool bShowAsPercentage = false;

	/** Disable for stats where a lower number is better, so that comparisons are colored correctly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stat")
	bool bHigherIsBetter = true;
};

/** A keyboard key together with its gamepad counterpart. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMKeyBinding
{
	GENERATED_BODY()

	FQMKeyBinding() = default;
	FQMKeyBinding(const FKey& InKey, const FKey& InGamepadKey = FKey()) : Key(InKey), GamepadKey(InGamepadKey) {}

	/** Key on the keyboard or button of the mouse. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	FKey Key;

	/** Button of the gamepad. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	FKey GamepadKey;

	/**
	 * Optional Enhanced Input action that replaces both keys, so that players can rebind it like the rest of your controls.
	 * Your project adds the mapping context that contains it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TSoftObjectPtr<UInputAction> Action;
};

/** Project-wide settings, found under Project Settings > Plugins > Quartermaster. */
UCLASS(Config = Quartermaster, DefaultConfig, meta = (DisplayName = "Quartermaster"))
class QUARTERMASTER_API UQMSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UQMSettings();

	static const UQMSettings& Get() { return *GetDefault<UQMSettings>(); }

	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

	// ----------------------------------------------------------------------------------------------------------- Setup

	/** Player-controlled actors that have an inventory automatically get interaction, input and the built-in UI. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Setup")
	bool bSetUpPlayersAutomatically = true;

	/** Layout for player characters whose inventory component is set to Automatic. The built-in layout is used if empty. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Setup")
	TSoftObjectPtr<UQMInventoryProfile> PlayerProfile;

	/** Layout for all other actors whose inventory component is set to Automatic. The built-in layout is used if empty. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Setup")
	TSoftObjectPtr<UQMInventoryProfile> StorageProfile;

	/** Load all item definitions when a game starts, so that looking at an item for the first time never causes a hitch. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Setup")
	bool bPreloadItemDefinitions = true;

	// ----------------------------------------------------------------------------------------------------- Interaction

	/** How far away the player can target items and containers. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (ClampMin = "10", Units = "cm"))
	float InteractionDistance = 300.f;

	/** Radius of the targeting sweep. Larger values make small items easier to target. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (ClampMin = "0", Units = "cm"))
	float InteractionRadius = 18.f;

	/** If nothing is in the crosshair, offer the closest target within this distance that the player can see. What is in front of the character comes first. 0 disables it. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (ClampMin = "0", Units = "cm"))
	float ProximityDistance = 160.f;

	/** Collision channel of the search. Actors are found if they block or overlap it. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Interaction")
	TEnumAsByte<ECollisionChannel> InteractionChannel = ECC_Visibility;

	/** Containers close automatically when the player is farther away than this. The server enforces the same limit for every request. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (ClampMin = "10", Units = "cm"))
	float AccessDistance = 450.f;

	/** Outline the item or container the player is looking at. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Interaction")
	bool bHighlightTarget = true;

	/** Overlay material that draws the outline. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (EditCondition = "bHighlightTarget"))
	TSoftObjectPtr<UMaterialInterface> HighlightMaterial;

	// ----------------------------------------------------------------------------------------------------------- Input

	/** Let Quartermaster listen for the keys below. Disable this to call the functions of the interactor component yourself. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Input")
	bool bUseBuiltInInput = true;

	/** Picks up, opens, or uses what the player is looking at. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (EditCondition = "bUseBuiltInInput"))
	FQMKeyBinding InteractKey;

	/** Opens and closes the inventory. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (EditCondition = "bUseBuiltInInput"))
	FQMKeyBinding InventoryKey;

	/** Hold this together with Interact to pick up a container instead of opening it. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (EditCondition = "bUseBuiltInInput"))
	FQMKeyBinding AlternateKey;

	/** Keys for the quick slots, in order. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (EditCondition = "bUseBuiltInInput"))
	TArray<FKey> QuickSlotKeys;

	/** Selects the next quick slot that is not empty. Meant for gamepads and for the mouse wheel, where not every slot has a key. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (EditCondition = "bUseBuiltInInput"))
	FQMKeyBinding NextQuickSlotKey;

	/** Selects the previous quick slot that is not empty. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (EditCondition = "bUseBuiltInInput"))
	FQMKeyBinding PreviousQuickSlotKey;

	/** Uses the quick slot that is selected. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (EditCondition = "bUseBuiltInInput"))
	FQMKeyBinding UseQuickSlotKey;

	// ----------------------------------------------------------------------------------------------------- World items

	/** Actor used for items lying in the world. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "World Items")
	TSoftClassPtr<AQMWorldItem> WorldItemClass;

	/** Shown for items that have no mesh of their own. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "World Items")
	TSoftObjectPtr<UStaticMesh> ParcelMesh;

	/** Shown for loot bags that hold several items. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "World Items")
	TSoftObjectPtr<UStaticMesh> LootBagMesh;

	/** Played when an item without its own sound is picked up. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "World Items")
	TSoftObjectPtr<USoundBase> DefaultPickupSound;

	/** Played when an item without its own sound is dropped. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "World Items")
	TSoftObjectPtr<USoundBase> DefaultDropSound;

	/** How far in front of the character items are dropped. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "World Items", meta = (ClampMin = "0", Units = "cm"))
	float DropDistance = 90.f;

	/** Seconds a dropped item takes to fly to the ground. 0 places it there at once. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "World Items", meta = (ClampMin = "0", ClampMax = "2", Units = "s"))
	float TossDuration = 0.45f;

	/** Seconds until dropped items disappear. 0 keeps them forever. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "World Items", meta = (ClampMin = "0", Units = "s"))
	float DespawnTime = 0.f;

	/** Combine equal items that are dropped close to each other into one pickup. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "World Items")
	bool bMergeDroppedItems = true;

	/** How close dropped items have to be to each other in order to be combined. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "World Items", meta = (ClampMin = "0", Units = "cm", EditCondition = "bMergeDroppedItems"))
	float MergeRadius = 120.f;

	/** Distance at which auto-pickup items are collected, unless the inventory component overrides it. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "World Items", meta = (ClampMin = "0", Units = "cm"))
	float AutoPickupRadius = 140.f;

	/** Seconds before a dropped item can be collected by auto-pickup, so it is not picked up again right away. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "World Items", meta = (ClampMin = "0", Units = "s"))
	float AutoPickupDelay = 1.5f;

	// ----------------------------------------------------------------------------------------------------------- Items

	/** Rarity tiers, lowest first. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Items", meta = (TitleProperty = "DisplayName"))
	TArray<FQMRarity> Rarities;

	/** Names and formatting of stats. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Items", meta = (TitleProperty = "DisplayName"))
	TArray<FQMStatDisplay> Stats;

	/** Unit shown behind weights. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Items")
	FText WeightUnit;

	// --------------------------------------------------------------------------------------------------------- Trading

	/** Currency used by vendors and coins that do not name one themselves. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Trading")
	FName DefaultCurrency = TEXT("Coins");

	/** Players can offer each other items by interacting with another player. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Trading")
	bool bAllowPlayerTrading = true;

	// -------------------------------------------------------------------------------------------------- Marking assets

	/** Folder for the item definitions that are created when assets are marked. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Marking Assets", meta = (LongPackageName))
	FDirectoryPath MarkedItemsFolder;

	/** Maximum stack size given to newly marked items that can stack. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Marking Assets", meta = (ClampMin = "1"))
	int32 NewItemStackSize = 20;

	/** Render an icon from the marked asset. If disabled, a generic icon for the item's category is used. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Marking Assets")
	bool bRenderIcons = true;

	/** Estimate weight, size, category and grid footprint of newly marked items from the asset. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Marking Assets")
	bool bEstimateProperties = true;

	/** Edge length of one grid cell in the world, used to estimate how many cells an item covers. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Marking Assets", meta = (ClampMin = "1", Units = "cm"))
	float GridCellWorldSize = 25.f;

	// ------------------------------------------------------------------------------------------------------ Multiplayer

	/** Requests a client may send per second before the server starts to ignore them. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Multiplayer", meta = (ClampMin = "1"))
	int32 MaxRequestsPerSecond = 30;

	/** Show moves within the player's own inventory immediately, without waiting for the server's confirmation. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Multiplayer")
	bool bPredictMoves = true;

	// ----------------------------------------------------------------------------------------------------------- Saving

	/** Name of the save slot used when none is given. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Saving")
	FString DefaultSaveSlot = TEXT("Quartermaster");

	/** Players keep their inventory when another level is opened, and every level is found again as it was left. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Saving")
	bool bKeepInventoryBetweenLevels = true;

	/** Perishable items keep aging between saving and loading. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Saving")
	bool bDecayWhileNotPlaying = false;

	// -------------------------------------------------------------------------------------------------------- Functions

	/** Info for a rarity tag. Returns the lowest tier for unknown tags. */
	const FQMRarity& GetRarity(const FGameplayTag& Tag) const;

	/** Position of a rarity in the list, used for sorting. */
	int32 GetRarityOrder(const FGameplayTag& Tag) const;

	const FQMStatDisplay* FindStatDisplay(const FGameplayTag& Stat) const;

	/** Player-facing name of a stat. Falls back to the last part of the tag. */
	FText GetStatName(const FGameplayTag& Stat) const;

	/** Formats a modifier for display, for example "+5 Armor" or "+10% Attack". */
	FText FormatModifier(const FQMStatModifier& Modifier) const;

	/** Formats only the value part of a modifier, for example "+5" or "+10%". */
	FText FormatModifierValue(const FQMStatModifier& Modifier) const;

	FText FormatWeight(float Weight) const;
};
