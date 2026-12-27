// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;

/**
 * Stores the properties of an actor and its components that are marked with "SaveGame". An actor that is picked up and
 * dropped again gets them back, so that a lantern with half of its fuel left still has half of its fuel left.
 */
namespace QMActorSnapshot
{
	/** Returns an empty array if the actor has no such properties. */
	TArray<uint8> Capture(AActor& Actor);
	void Restore(AActor& Actor, const TArray<uint8>& Data);
}
