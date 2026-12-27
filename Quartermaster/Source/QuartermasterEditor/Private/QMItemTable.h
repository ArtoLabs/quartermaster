// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Containers/UnrealString.h"
#include "CoreTypes.h"
#include "Internationalization/Text.h"

class UObject;

/** Item definitions as a table, so that a whole game can be balanced in a spreadsheet. */
namespace QMItemTable
{
	/** All items with the most common properties, as comma-separated values. */
	FString Export();

	/** Applies a table. Commas, semicolons and tabs are understood. Returns the number of changed items, or -1 if the text is not such a table. */
	int32 Import(const FString& Text);

	/** Creates a text that belongs to an asset and can be translated, as if it had been typed into the details panel. */
	FText MakeText(UObject& Owner, const FString& Value, const FText& Previous = FText());
}
