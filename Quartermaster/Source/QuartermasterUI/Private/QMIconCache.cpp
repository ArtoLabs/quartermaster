// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMIconCache.h"

#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/StreamableManager.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "QMUITheme.h"

void UQMIconCache::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	WorldCleanupHandle = FWorldDelegates::OnWorldCleanup.AddWeakLambda(this, [this](UWorld* World, bool bSessionEnded, bool bCleanupResources)
	{
		if (World && World->IsGameWorld())
		{
			Brushes.Reset();
			Requested.Reset();
			Handles.Reset();
		}
	});
}

void UQMIconCache::Deinitialize()
{
	FWorldDelegates::OnWorldCleanup.Remove(WorldCleanupHandle);
	Handles.Reset();
	Super::Deinitialize();
}

const FSlateBrush* UQMIconCache::Find(const TSoftObjectPtr<UTexture2D>& Texture)
{
	UQMIconCache* Cache = GEngine ? GEngine->GetEngineSubsystem<UQMIconCache>() : nullptr;
	return Cache ? Cache->FindBrush(Texture, false) : nullptr;
}

const FSlateBrush* UQMIconCache::FindNow(const TSoftObjectPtr<UTexture2D>& Texture)
{
	UQMIconCache* Cache = GEngine ? GEngine->GetEngineSubsystem<UQMIconCache>() : nullptr;
	return Cache ? Cache->FindBrush(Texture, true) : nullptr;
}

const FSlateBrush* UQMIconCache::FindBrush(const TSoftObjectPtr<UTexture2D>& Texture, bool bWait)
{
	if (Texture.IsNull())
	{
		return nullptr;
	}
	const FSoftObjectPath& Path = Texture.ToSoftObjectPath();
	if (const FSlateBrush* Brush = Brushes.Find(Path))
	{
		return Brush;
	}
	if (UTexture2D* Loaded = bWait ? Texture.LoadSynchronous() : Texture.Get())
	{
		return &Brushes.Add(Path, UQMUITheme::MakeImageBrush(Loaded, FVector2D(Loaded->GetSizeX(), Loaded->GetSizeY())));
	}
	if (!Requested.Contains(Path))
	{
		// The next attempt finds the texture in memory. The handle keeps it there until then.
		Requested.Add(Path);
		Handles.Add(UAssetManager::GetStreamableManager().RequestAsyncLoad(Path));
	}
	return nullptr;
}
