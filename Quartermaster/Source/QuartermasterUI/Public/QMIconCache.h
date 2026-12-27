// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Styling/SlateBrush.h"
#include "Subsystems/EngineSubsystem.h"
#include "QMIconCache.generated.h"

class UQMItemDefinition;
class UTexture2D;
struct FStreamableHandle;

/** Loads icons in the background the first time they are needed, and keeps them until the level changes. */
UCLASS()
class QUARTERMASTERUI_API UQMIconCache : public UEngineSubsystem
{
	GENERATED_BODY()

public:
	/** A brush for the texture, or null while it is being loaded. Only use it right away, do not keep the pointer. */
	static const FSlateBrush* Find(const TSoftObjectPtr<UTexture2D>& Texture);

	/** Waits until the texture is loaded. */
	static const FSlateBrush* FindNow(const TSoftObjectPtr<UTexture2D>& Texture);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	const FSlateBrush* FindBrush(const TSoftObjectPtr<UTexture2D>& Texture, bool bWait);

	/** The brushes also keep the textures in memory. */
	UPROPERTY(Transient)
	TMap<FSoftObjectPath, FSlateBrush> Brushes;

	/** Textures that are being loaded, or that do not exist. */
	TSet<FSoftObjectPath> Requested;
	TArray<TSharedPtr<FStreamableHandle>> Handles;
	FDelegateHandle WorldCleanupHandle;
};
