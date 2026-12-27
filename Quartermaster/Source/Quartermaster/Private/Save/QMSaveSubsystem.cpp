// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Save/QMSaveSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "JsonObjectConverter.h"
#include "Kismet/GameplayStatics.h"
#include "PlatformFeatures.h"
#include "QMSettings.h"
#include "QuartermasterModule.h"
#include "SaveGameSystem.h"
#include "UObject/Package.h"
#include "World/QMWorldSubsystem.h"

namespace
{
	/** Keeps the files apart from those of the game itself. */
	const TCHAR* const FilePrefix = TEXT("Quartermaster_");

	FString GetFileName(const FString& SlotName)
	{
		return FilePrefix + (SlotName.IsEmpty() ? UQMSettings::Get().DefaultSaveSlot : SlotName);
	}

	FString GetReportedName(const FString& SlotName)
	{
		return SlotName.IsEmpty() ? UQMSettings::Get().DefaultSaveSlot : SlotName;
	}

	/** The options a level was opened with, except for those that only concern the connection at that time. */
	FString GetLevelOptions(const UWorld& World)
	{
		TArray<FString> Options = World.URL.Op;
		Options.RemoveAll([](const FString& Option)
		{
			FString Name = Option;
			Option.Split(TEXT("="), &Name, nullptr);
			return Name.IsEmpty() || Name == TEXT("listen") || Name == TEXT("closed") || Name == TEXT("failed");
		});
		return FString::Join(Options, TEXT("?"));
	}
}

UQMSaveSubsystem* UQMSaveSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine && WorldContext ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UQMSaveSubsystem>() : nullptr;
}

void UQMSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	TearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UQMSaveSubsystem::HandleWorldTearDown);
}

void UQMSaveSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldBeginTearDown.Remove(TearDownHandle);
	Super::Deinitialize();
}

void UQMSaveSubsystem::HandleWorldTearDown(UWorld* World)
{
	if (!World || World->GetGameInstance() != GetGameInstance() || World->GetNetMode() == NM_Client || bIgnoreCurrentWorld || !UQMSettings::Get().bKeepInventoryBetweenLevels)
	{
		return;
	}
	if (!World->HasBegunPlay())
	{
		// Seamless travel leads through a transition level in which nothing happens. The data waits for the level after that.
		return;
	}
	if (const UQMWorldSubsystem* Subsystem = World->GetSubsystem<UQMWorldSubsystem>())
	{
		CarriedData = Subsystem->CaptureWorld();
		UE_LOG(LogQuartermaster, Verbose, TEXT("%s ends. %d inventories are carried over to the next level."), *World->GetMapName(), CarriedData.Inventories.Num());
	}
}

FQMWorldSaveData UQMSaveSubsystem::TakeCarriedData()
{
	bIgnoreCurrentWorld = false;
	FQMWorldSaveData Data = MoveTemp(CarriedData);
	CarriedData = FQMWorldSaveData();
	return Data;
}

void UQMSaveSubsystem::StartNewGame()
{
	CarriedData = FQMWorldSaveData();
	bIgnoreCurrentWorld = true;
}

UQMSaveGame* UQMSaveSubsystem::CreateSave(const FString& Description) const
{
	const UWorld* World = GetWorld();
	const UQMWorldSubsystem* Subsystem = World ? World->GetSubsystem<UQMWorldSubsystem>() : nullptr;
	if (!Subsystem || World->GetNetMode() == NM_Client)
	{
		UE_LOG(LogQuartermaster, Warning, TEXT("The game can only be saved while a level is running, and only on the server."));
		return nullptr;
	}
	UQMSaveGame* Save = NewObject<UQMSaveGame>();
	Save->World = Subsystem->CaptureWorld();
	Save->Level = FName(*UWorld::RemovePIEPrefix(World->PersistentLevel->GetPackage()->GetName()));
	Save->LevelOptions = GetLevelOptions(*World);
	Save->SavedAt = FDateTime::UtcNow();
	Save->Description = Description;
	return Save;
}

bool UQMSaveSubsystem::SaveGame(const FString& SlotName, const FString& Description)
{
	UQMSaveGame* Save = CreateSave(Description);
	const bool bSuccess = Save && UGameplayStatics::SaveGameToSlot(Save, GetFileName(SlotName), UserIndex);
	OnGameSaved.Broadcast(GetReportedName(SlotName), bSuccess);
	return bSuccess;
}

void UQMSaveSubsystem::SaveGameInBackground(const FString& SlotName, const FString& Description)
{
	UQMSaveGame* Save = CreateSave(Description);
	const FString ReportedName = GetReportedName(SlotName);
	if (!Save)
	{
		OnGameSaved.Broadcast(ReportedName, false);
		return;
	}
	UGameplayStatics::AsyncSaveGameToSlot(Save, GetFileName(SlotName), UserIndex, FAsyncSaveGameToSlotDelegate::CreateWeakLambda(this, [this, ReportedName](const FString&, const int32, bool bSuccess)
	{
		OnGameSaved.Broadcast(ReportedName, bSuccess);
	}));
}

bool UQMSaveSubsystem::LoadGame(const FString& SlotName, bool bOpenLevel, const FString& Options)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		UE_LOG(LogQuartermaster, Warning, TEXT("Only the server can load a saved game."));
		return false;
	}
	const UQMSaveGame* Save = DoesSaveExist(SlotName) ? Cast<UQMSaveGame>(UGameplayStatics::LoadGameFromSlot(GetFileName(SlotName), UserIndex)) : nullptr;
	if (!Save)
	{
		UE_LOG(LogQuartermaster, Warning, TEXT("There is no saved game with the name '%s'."), *GetReportedName(SlotName));
		return false;
	}
	if (!bOpenLevel || Save->Level.IsNone())
	{
		if (UQMWorldSubsystem* Subsystem = World->GetSubsystem<UQMWorldSubsystem>())
		{
			Subsystem->RestoreWorld(Save->World);
			return true;
		}
		return false;
	}

	CarriedData = Save->World;
	bIgnoreCurrentWorld = true;
	FString LevelOptions = Save->LevelOptions;
	if (!Options.IsEmpty())
	{
		LevelOptions += (LevelOptions.IsEmpty() ? TEXT("") : TEXT("?")) + Options;
	}
	if (World->GetNetMode() == NM_Standalone)
	{
		UGameplayStatics::OpenLevel(World, Save->Level, true, LevelOptions);
	}
	else
	{
		World->ServerTravel(LevelOptions.IsEmpty() ? Save->Level.ToString() : Save->Level.ToString() + TEXT("?") + LevelOptions);
	}
	return true;
}

bool UQMSaveSubsystem::DoesSaveExist(const FString& SlotName) const
{
	return UGameplayStatics::DoesSaveGameExist(GetFileName(SlotName), UserIndex);
}

bool UQMSaveSubsystem::DeleteSave(const FString& SlotName)
{
	return UGameplayStatics::DeleteGameInSlot(GetFileName(SlotName), UserIndex);
}

TArray<FQMSaveInfo> UQMSaveSubsystem::GetSaves() const
{
	TArray<FQMSaveInfo> Result;
	TArray<FString> FileNames;
	ISaveGameSystem* SaveSystem = IPlatformFeaturesModule::Get().GetSaveGameSystem();
	if (!SaveSystem || !SaveSystem->GetSaveGameNames(FileNames, UserIndex))
	{
		return Result;
	}
	const FTimespan LocalTimeOffset = FDateTime::Now() - FDateTime::UtcNow();
	for (const FString& FileName : FileNames)
	{
		const UQMSaveGame* Save = FileName.StartsWith(FilePrefix) ? Cast<UQMSaveGame>(UGameplayStatics::LoadGameFromSlot(FileName, UserIndex)) : nullptr;
		if (Save)
		{
			FQMSaveInfo& Info = Result.AddDefaulted_GetRef();
			Info.SlotName = FileName.RightChop(FCString::Strlen(FilePrefix));
			Info.Description = Save->Description;
			Info.Level = Save->Level;
			Info.SavedAt = Save->SavedAt + LocalTimeOffset;
		}
	}
	Result.Sort([](const FQMSaveInfo& A, const FQMSaveInfo& B) { return A.SavedAt > B.SavedAt; });
	return Result;
}

FString UQMSaveSubsystem::ExportToJson(const FQMWorldSaveData& Data)
{
	FString Json;
	FJsonObjectConverter::UStructToJsonObjectString(Data, Json);
	return Json;
}

bool UQMSaveSubsystem::ImportFromJson(const FString& Json, FQMWorldSaveData& Data)
{
	Data = FQMWorldSaveData();
	return FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Data);
}
