// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Containers/BitArray.h"
#include "Items/QMItemDefinition.h"

/** Tracks which slots or cells of a container are taken while a place for an item is being searched. */
class FQMSpaceMap
{
public:
	/** For slot containers and lists. A limit of MAX_int32 means the container grows as needed. */
	explicit FQMSpaceMap(int32 InSlotLimit) : SlotLimit(InSlotLimit) {}

	/** For grids. */
	explicit FQMSpaceMap(const FIntPoint& InGridSize) : GridSize(InGridSize), SlotLimit(InGridSize.X * InGridSize.Y) {}

	bool IsGrid() const { return GridSize.X > 0; }

	bool Fits(int32 Index, const FQMFootprint& Footprint) const
	{
		if (Index < 0 || Index >= SlotLimit)
		{
			return false;
		}
		if (!IsGrid())
		{
			return !IsTaken(Index);
		}
		const int32 Left = Index % GridSize.X;
		const int32 Top = Index / GridSize.X;
		if (Left + Footprint.Size.X > GridSize.X || Top + Footprint.Size.Y > GridSize.Y)
		{
			return false;
		}
		for (int32 Y = 0; Y < Footprint.Size.Y; ++Y)
		{
			for (int32 X = 0; X < Footprint.Size.X; ++X)
			{
				if (Footprint.Covers(X, Y) && IsTaken((Top + Y) * GridSize.X + Left + X))
				{
					return false;
				}
			}
		}
		return true;
	}

	void Fill(int32 Index, const FQMFootprint& Footprint)
	{
		if (Index < 0)
		{
			return;
		}
		if (!IsGrid())
		{
			Take(Index);
			return;
		}
		const int32 Left = Index % GridSize.X;
		const int32 Top = Index / GridSize.X;
		for (int32 Y = 0; Y < Footprint.Size.Y; ++Y)
		{
			for (int32 X = 0; X < Footprint.Size.X; ++X)
			{
				// Items may stick out for a moment after a grid has become smaller.
				if (Footprint.Covers(X, Y) && Left + X < GridSize.X && Top + Y < GridSize.Y)
				{
					Take((Top + Y) * GridSize.X + Left + X);
				}
			}
		}
	}

	/** First position at or after StartIndex where the footprint fits, or INDEX_NONE. */
	int32 FindFree(const FQMFootprint& Footprint, int32 StartIndex = 0) const
	{
		if (!IsGrid())
		{
			int32 Index = StartIndex;
			while (Index < Taken.Num() && Taken[Index])
			{
				++Index;
			}
			return Index < SlotLimit ? Index : INDEX_NONE;
		}
		for (int32 Index = StartIndex; Index < SlotLimit; ++Index)
		{
			if (Fits(Index, Footprint))
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

private:
	bool IsTaken(int32 Index) const { return Index < Taken.Num() && Taken[Index]; }

	void Take(int32 Index)
	{
		if (Index >= Taken.Num())
		{
			Taken.Add(false, Index + 1 - Taken.Num());
		}
		Taken[Index] = true;
	}

	FIntPoint GridSize = FIntPoint(0, 0);
	int32 SlotLimit = 0;
	TBitArray<> Taken;
};
