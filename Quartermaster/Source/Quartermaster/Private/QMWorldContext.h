// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Engine/World.h"
#include "UObject/Object.h"

/**
 * Effects, conditions, rules and fragments live in assets and belong to no world. Their Blueprint versions still want to
 * use functions such as Spawn Actor or Get Player Character. While the plugin calls into them, this tells them where the
 * action takes place.
 */
class FQMWorldContext
{
public:
	explicit FQMWorldContext(const UObject* Context) : Previous(Current)
	{
		Current = Context ? Context->GetWorld() : nullptr;
	}
	~FQMWorldContext() { Current = Previous; }

	FQMWorldContext(const FQMWorldContext&) = delete;
	FQMWorldContext& operator=(const FQMWorldContext&) = delete;

	/** To be used in GetWorld of such an object. */
	static UWorld* Find(const UObject& Object)
	{
		if (Object.HasAnyFlags(RF_ClassDefaultObject))
		{
			return nullptr;
		}
		UWorld* OuterWorld = Object.GetOuter() ? Object.GetOuter()->GetWorld() : nullptr;
		return OuterWorld ? OuterWorld : Current;
	}

private:
	UWorld* Previous;
	inline static UWorld* Current = nullptr;
};
