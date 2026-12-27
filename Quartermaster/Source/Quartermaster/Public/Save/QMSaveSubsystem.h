// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "GameFramework/SaveGame.h"
#include "Save/QMSaveTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "QMSaveSubsystem.generated.h"

/** The file that the save subsystem writes. */
UCLASS()
class QUARTERMASTER_API UQMSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	/** The contents of all inventories and everything in the world. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FQMWorldSaveData World;

	/** Package name of the level the player was in. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FName Level;

	/** The options the level was opened with, for example its game mode. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FString LevelOptions;

	/** In UTC. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FDateTime SavedAt = FDateTime(0);

	/** Whatever you want to show in the list of save games. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Quartermaster")
	FString Description;
};

/** Describes a save game without its contents. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMSaveInfo
{
	GENERATED_BODY()

	/** Pass this to Load Game. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	FString SlotName;

	/** The text that was passed to Save Game. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	FString Description;

	/** Package name of the level the player was in. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	FName Level;

	/** In local time. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	FDateTime SavedAt = FDateTime(0);
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQMSaveEvent, const FString&, SlotName, bool, bSuccess);

/**
 * Saves and loads inventories, and carries them from one level to the next. If your game has a save system of its own, use
 * Capture World and Restore World of the world subsystem instead and store the data wherever you like.
 */
UCLASS()
class QUARTERMASTER_API UQMSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UQMSaveSubsystem* Get(const UObject* WorldContext);

	/** Raised after a game was saved, in the foreground or in the background. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMSaveEvent OnGameSaved;

	/** Platform user that the save games belong to. */
	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster|Saving")
	int32 UserIndex = 0;

	/** Saves all inventories, dropped items and picked up actors of all levels visited so far. Uses the default slot if no name is given. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Saving", meta = (AdvancedDisplay = "Description"))
	bool SaveGame(const FString& SlotName = TEXT(""), const FString& Description = TEXT(""));

	/** Same as Save Game, but writes the file in the background. On Game Saved reports the result. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Saving", meta = (AdvancedDisplay = "Description"))
	void SaveGameInBackground(const FString& SlotName = TEXT(""), const FString& Description = TEXT(""));

	/**
	 * Loads a saved game. Opens the level it was saved in, so that everything is exactly as it was.
	 *
	 * @param bOpenLevel  Disable to apply the data to the level that is running. Actors that have been picked up since the
	 *                    game was saved do not come back then.
	 * @param Options     More options for opening the level, for example "listen" if other players may join the game.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Saving", meta = (AdvancedDisplay = "Options"))
	bool LoadGame(const FString& SlotName = TEXT(""), bool bOpenLevel = true, const FString& Options = TEXT(""));

	/** Uses the default slot if no name is given. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Saving")
	bool DoesSaveExist(const FString& SlotName = TEXT("")) const;

	/** Deletes a saved game. Returns false if there is none with this name. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Saving")
	bool DeleteSave(const FString& SlotName = TEXT(""));

	/** All saved games, most recent first. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Saving")
	TArray<FQMSaveInfo> GetSaves() const;

	/** Forgets everything that would be carried over to the next level. Call this from your main menu before opening the first level. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Saving")
	void StartNewGame();

	/** Writes save data as text, for debugging or for services that expect JSON. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Saving")
	static FString ExportToJson(const FQMWorldSaveData& Data);

	/** Reads what Export To Json has written. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Saving", meta = (ReturnDisplayName = "Success"))
	static bool ImportFromJson(const FString& Json, FQMWorldSaveData& Data);

	/** Hands the data to the world that has just started. */
	FQMWorldSaveData TakeCarriedData();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	UQMSaveGame* CreateSave(const FString& Description) const;
	void HandleWorldTearDown(UWorld* World);

	/** What the next level starts with. */
	UPROPERTY(Transient)
	FQMWorldSaveData CarriedData;

	/** A new game or a loaded one is about to begin, so the state of the current level is no longer of interest. */
	bool bIgnoreCurrentWorld = false;

	FDelegateHandle TearDownHandle;
};
