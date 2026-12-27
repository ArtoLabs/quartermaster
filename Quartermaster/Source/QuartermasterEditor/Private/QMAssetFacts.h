// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "GameplayTagContainer.h"

class UTexture2D;

/** What an asset reveals about the item it is going to be. */
struct FQMAssetFacts
{
	/** What the name of an asset says about its use. */
	struct FKind
	{
		FGameplayTag Category;
		/** Where it can be worn or held. */
		FGameplayTag Slot;
		bool bTwoHanded = false;
		bool bStacks = false;
		bool bIsBag = false;
	};

	explicit FQMAssetFacts(UObject& Asset);

	/** The name without prefixes and numbers. "SM_IronSword_01" becomes "Iron Sword". */
	FString Name;
	/** The number at the end of the name of the asset, if there is one. */
	FString Number;

	/** A static or skeletal mesh that shows the item. */
	UObject* Mesh = nullptr;
	FVector MeshScale = FVector::OneVector;
	UClass* ActorClass = nullptr;
	UTexture2D* Texture = nullptr;

	/** Size in the world in centimeters. Zero if the asset has no shape. */
	FVector Size = FVector::ZeroVector;
	/** In kilograms. Zero if the asset has no shape. */
	float Mass = 0.f;

	FKind GuessKind() const;

	/** Volume in liters. Objects rarely fill the whole box around them. */
	float GetVolume() const;

	/** Long objects stand upright in a grid, all others the way they stand in the world. */
	FIntPoint GetGridSize(float CellSize) const;

	/** True for swords, bottles and everything else that is much longer than wide. */
	static bool IsLong(const FVector& Size);
};
