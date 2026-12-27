// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Save/QMActorSnapshot.h"

#include "GameFramework/Actor.h"
#include "Inventory/QMInventoryComponent.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "World/QMPickupComponent.h"

namespace
{
	struct FSnapshotArchive : public FObjectAndNameAsStringProxyArchive
	{
		explicit FSnapshotArchive(FArchive& InInnerArchive) : FObjectAndNameAsStringProxyArchive(InInnerArchive, false)
		{
			ArIsSaveGame = true;
			ArNoDelta = true;
		}
	};

	/** The actor and its components that have something to save. The inventory takes care of its own contents. */
	TArray<UObject*> GetSavedObjects(AActor& Actor)
	{
		const auto HasSavedProperties = [](const UObject& Object)
		{
			for (TFieldIterator<FProperty> It(Object.GetClass()); It; ++It)
			{
				if (It->HasAnyPropertyFlags(CPF_SaveGame))
				{
					return true;
				}
			}
			return false;
		};

		TArray<UObject*> Result;
		if (HasSavedProperties(Actor))
		{
			Result.Add(&Actor);
		}
		for (UActorComponent* Component : Actor.GetComponents())
		{
			if (Component && !Component->IsA<UQMInventoryComponent>() && !Component->IsA<UQMPickupComponent>() && HasSavedProperties(*Component))
			{
				Result.Add(Component);
			}
		}
		return Result;
	}
}

TArray<uint8> QMActorSnapshot::Capture(AActor& Actor)
{
	TArray<uint8> Data;
	const TArray<UObject*> Objects = GetSavedObjects(Actor);
	if (Objects.Num() > 0)
	{
		FMemoryWriter Writer(Data);
		int32 Count = Objects.Num();
		Writer << Count;
		for (UObject* Object : Objects)
		{
			FString Name = Object == &Actor ? FString() : Object->GetName();
			TArray<uint8> ObjectData;
			FMemoryWriter ObjectWriter(ObjectData);
			FSnapshotArchive Archive(ObjectWriter);
			Object->Serialize(Archive);
			Writer << Name;
			Writer << ObjectData;
		}
	}
	return Data;
}

void QMActorSnapshot::Restore(AActor& Actor, const TArray<uint8>& Data)
{
	if (Data.Num() == 0)
	{
		return;
	}
	const TArray<UObject*> Objects = GetSavedObjects(Actor);
	FMemoryReader Reader(Data);
	int32 Count = 0;
	Reader << Count;
	for (int32 Index = 0; Index < Count && !Reader.IsError(); ++Index)
	{
		FString Name;
		TArray<uint8> ObjectData;
		Reader << Name;
		Reader << ObjectData;
		for (UObject* Object : Objects)
		{
			if (Object == &Actor ? Name.IsEmpty() : Object->GetName() == Name)
			{
				FMemoryReader ObjectReader(ObjectData);
				FSnapshotArchive Archive(ObjectReader);
				Object->Serialize(Archive);
				break;
			}
		}
	}
}
