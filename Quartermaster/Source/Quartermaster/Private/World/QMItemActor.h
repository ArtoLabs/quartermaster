// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class UWorld;
struct FQMItemInstance;

/** Items that were marked from an actor turn back into that actor when they are dropped. */
namespace QMItemActor
{
	/**
	 * Spawns the actor that belongs to one unit of an item and gives it the state it had when it was picked up. If the actor
	 * has an inventory, it is empty.
	 *
	 * @param bPlaceOnGround  Puts the lowest point of the actor, instead of its origin, at the location.
	 * @return The actor, or null if the item has no actor of its own.
	 */
	AActor* Spawn(UWorld& World, const FQMItemInstance& Item, const FTransform& Transform, bool bPlaceOnGround);
}
