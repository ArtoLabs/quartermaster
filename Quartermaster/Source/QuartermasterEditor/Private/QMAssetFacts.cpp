// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMAssetFacts.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "PhysicsEngine/BodySetup.h"
#include "QMTags.h"
#include "StaticMeshResources.h"

namespace
{
	/** How much of the box around an object is filled on average. */
	constexpr float FillFactor = 0.45f;

	/** Unknown things that are larger than this, in centimeters, are not stacked: furniture, machines. */
	constexpr double LargestStackable = 60.0;

	/** The space that the surface of a mesh encloses, in cubic centimeters. */
	double GetEnclosedVolume(const UStaticMesh& Mesh)
	{
		const FStaticMeshRenderData* Data = Mesh.GetRenderData();
		if (!Data || Data->LODResources.Num() == 0)
		{
			return 0.0;
		}
		const FPositionVertexBuffer& Positions = Data->LODResources[0].VertexBuffers.PositionVertexBuffer;
		const FIndexArrayView Indices = Data->LODResources[0].IndexBuffer.GetArrayView();
		const FVector Center = Mesh.GetBoundingBox().GetCenter();
		double Volume = 0.0;
		for (int32 Index = 0; Index + 2 < Indices.Num(); Index += 3)
		{
			const FVector A = FVector(Positions.VertexPosition(Indices[Index])) - Center;
			const FVector B = FVector(Positions.VertexPosition(Indices[Index + 1])) - Center;
			const FVector C = FVector(Positions.VertexPosition(Indices[Index + 2])) - Center;
			Volume += FVector::DotProduct(A, FVector::CrossProduct(B, C)) / 6.0;
		}
		return FMath::Abs(Volume);
	}

	/** "SM_IronSword_01" becomes "Iron Sword" and "01". */
	void SplitName(const FString& AssetName, FString& OutName, FString& OutNumber)
	{
		static const TSet<FString> Prefixes = { TEXT("SM"), TEXT("SK"), TEXT("SKM"), TEXT("SKEL"), TEXT("S"), TEXT("BP"), TEXT("B"), TEXT("T"), TEXT("TX"), TEXT("TEX"), TEXT("M"), TEXT("MI"), TEXT("NS"),
			TEXT("P"), TEXT("PS"), TEXT("DA"), TEXT("A"), TEXT("ST"), TEXT("STATIC"), TEXT("MESH"), TEXT("ICON"), TEXT("UI"), TEXT("ITEM"), TEXT("PROP"), TEXT("SW"), TEXT("SC") };
		static const TSet<FString> Suffixes = { TEXT("SM"), TEXT("SK"), TEXT("BP"), TEXT("C"), TEXT("MESH"), TEXT("ICON"), TEXT("LOD0"), TEXT("STATIC"), TEXT("SKELETAL"), TEXT("BLUEPRINT"), TEXT("D"), TEXT("BC"),
			TEXT("LOW"), TEXT("HIGH"), TEXT("LP"), TEXT("HP") };

		TArray<FString> Parts;
		AssetName.ParseIntoArray(Parts, TEXT("_"), true);
		while (Parts.Num() > 1 && Prefixes.Contains(Parts[0].ToUpper()))
		{
			Parts.RemoveAt(0);
		}
		while (Parts.Num() > 1 && (Suffixes.Contains(Parts.Last().ToUpper()) || Parts.Last().IsNumeric()))
		{
			if (Parts.Last().IsNumeric() && OutNumber.IsEmpty())
			{
				OutNumber = Parts.Last();
			}
			Parts.Pop();
		}
		FString Name = FString::Join(Parts, TEXT("_"));
		int32 Digits = 0;
		while (Digits < Name.Len() - 1 && FChar::IsDigit(Name[Name.Len() - 1 - Digits]))
		{
			++Digits;
		}
		if (Digits > 0)
		{
			OutNumber = Name.Right(Digits);
			Name.LeftChopInline(Digits);
			Name.RemoveFromEnd(TEXT("_"));
		}
		OutName = FName::NameToDisplayString(Name, false);
	}

	const TMap<FString, FQMAssetFacts::FKind>& GetKinds()
	{
		using namespace QMTags;
		static TMap<FString, FQMAssetFacts::FKind> Kinds;
		if (Kinds.Num() > 0)
		{
			return Kinds;
		}
		const auto Add = [](const TCHAR* Words, const FGameplayTag& Category, const FGameplayTag& Slot = FGameplayTag(), bool bTwoHanded = false, bool bStacks = false, bool bIsBag = false)
		{
			TArray<FString> List;
			FString(Words).ParseIntoArray(List, TEXT(" "));
			for (const FString& Word : List)
			{
				Kinds.Add(Word, { Category, Slot, bTwoHanded, bStacks, bIsBag });
			}
		};
		Add(TEXT("sword longsword shortsword broadsword blade dagger knife katana rapier saber sabre machete mace club axe hatchet spear javelin pistol revolver gun handgun wand sceptre scepter whip cutlass"), Category_Weapon, Slot_MainHand);
		Add(TEXT("greatsword claymore halberd warhammer battleaxe greataxe staff bow longbow shortbow crossbow rifle shotgun smg sniper launcher minigun musket carbine polearm glaive scythe trident quarterstaff"), Category_Weapon, Slot_MainHand, true);
		Add(TEXT("grenade bomb dynamite mine molotov shuriken"), Category_Weapon, FGameplayTag(), false, true);
		Add(TEXT("helmet helm hat hood cap mask crown tiara goggles"), Category_Armor, Slot_Head);
		Add(TEXT("chestplate breastplate cuirass armor armour vest shirt robe jacket coat tunic chainmail"), Category_Armor, Slot_Chest);
		Add(TEXT("glove gauntlet bracer mitten"), Category_Armor, Slot_Hands);
		Add(TEXT("boot shoe sandal slipper"), Category_Armor, Slot_Feet);
		Add(TEXT("pant trouser legging greave skirt cuisse"), Category_Armor, Slot_Legs);
		Add(TEXT("belt girdle sash"), Category_Armor, Slot_Waist);
		Add(TEXT("cloak cape mantle"), Category_Armor, Slot_Back);
		Add(TEXT("amulet necklace pendant collar talisman medallion"), Category_Armor, Slot_Neck);
		Add(TEXT("ring signet"), Category_Armor, Slot_Ring);
		Add(TEXT("shield buckler"), Category_Armor, Slot_OffHand);
		Add(TEXT("pickaxe shovel spade hammer hoe sickle wrench saw chisel crowbar fishingrod rod tongs plier"), Category_Tool, Slot_MainHand);
		Add(TEXT("torch lantern flashlight lamp"), Category_Tool, Slot_OffHand);
		Add(TEXT("screwdriver compass binocular scissor lighter toolbox"), Category_Tool);
		Add(TEXT("lockpick rope trap"), Category_Tool, FGameplayTag(), false, true);
		Add(TEXT("potion elixir flask vial tonic food apple bread meat fish cheese berry mushroom steak soup stew drink water beer wine medkit bandage pill syringe herb egg banana orange carrot potato tomato pumpkin corn cake pie "
			"honey milk canteen ration ham sausage chicken lemon grape pear onion cabbage donut burger pizza sandwich antidote medicine"), Category_Consumable, FGameplayTag(), false, true);
		Add(TEXT("ore ingot wood log plank board stick branch stone rock pebble coal cloth fabric leather hide fur bone feather fiber fibre string thread wool nail screw bolt scrap plastic rubber glass clay brick sand resin leaf "
			"flower seed powder dust bar wire gear spring pipe tooth claw scale lump nugget sheet"), Category_Material, FGameplayTag(), false, true);
		Add(TEXT("arrow bullet ammo ammunition shell cartridge magazine rocket quarrel"), Category_Ammo, FGameplayTag(), false, true);
		Add(TEXT("backpack rucksack knapsack"), Category_Container, Slot_Back, false, false, true);
		Add(TEXT("bag pouch sack satchel purse"), Category_Container, FGameplayTag(), false, false, true);
		Add(TEXT("crate chest barrel box basket casket coffer jar"), Category_Container);
		Add(TEXT("gem gemstone ruby emerald sapphire diamond amethyst topaz crystal pearl jewel opal rune garnet"), Category_Gem, FGameplayTag(), false, true);
		Add(TEXT("book tome note letter journal diary page parchment manual"), Category_Book);
		Add(TEXT("scroll"), Category_Consumable, FGameplayTag(), false, true);
		Add(TEXT("key keycard passkey"), Category_Key);
		Add(TEXT("coin money cash banknote credit doubloon"), Category_Currency, FGameplayTag(), false, true);
		return Kinds;
	}
}

FQMAssetFacts::FQMAssetFacts(UObject& Asset)
{
	SplitName(Asset.GetName(), Name, Number);
	Texture = Cast<UTexture2D>(&Asset);

	const auto UseMesh = [this](UObject* Candidate, const FVector& Scale)
	{
		FVector MeshSize = FVector::ZeroVector;
		const UBodySetup* Body = nullptr;
		if (const UStaticMesh* StaticMesh = Cast<UStaticMesh>(Candidate))
		{
			MeshSize = StaticMesh->GetBoundingBox().GetSize();
			Body = StaticMesh->GetBodySetup();
		}
		else if (const USkeletalMesh* SkeletalMesh = Cast<USkeletalMesh>(Candidate))
		{
			MeshSize = SkeletalMesh->GetImportedBounds().GetBox().GetSize();
		}
		MeshSize *= Scale.GetAbs();
		// Actors often have several meshes. The largest one says most about them.
		if (MeshSize.IsNearlyZero() || MeshSize.Size() <= Size.Size())
		{
			return;
		}
		Mesh = Candidate;
		MeshScale = Scale;
		Size = MeshSize;
		const double Liters = MeshSize.X * MeshSize.Y * MeshSize.Z * 0.001;
		// The estimate of the engine is better than ours, but needs simple collision. Both assume a mix of dense and hollow objects.
		const bool bHasShapes = Body && Body->AggGeom.GetElementCount() > 0;
		Mass = bHasShapes ? Body->CalculateMass() * FMath::Pow(static_cast<float>(Scale.GetAbs().GetMax()), 2.25f) : static_cast<float>(FMath::Pow(FMath::Max(0.0, Liters * FillFactor), 0.75));

		// Collision is often a simple hull around everything. The air between the legs of a chair weighs nothing.
		const UStaticMesh* StaticMesh = Cast<UStaticMesh>(Candidate);
		const double Enclosed = StaticMesh && bHasShapes ? GetEnclosedVolume(*StaticMesh) : 0.0;
		const double Hull = Enclosed > 0.0 ? static_cast<double>(Body->GetScaledVolume(FVector::OneVector)) : 0.0;
		if (Hull > Enclosed && Enclosed > Hull * 0.01)
		{
			Mass *= static_cast<float>(FMath::Pow(Enclosed / Hull, 0.75));
		}
	};

	const UBlueprint* Blueprint = Cast<UBlueprint>(&Asset);
	UClass* Class = Blueprint ? Blueprint->GeneratedClass.Get() : Cast<UClass>(&Asset);
	if (Class && Class->IsChildOf<AActor>())
	{
		ActorClass = Class;
		const AActor* Default = Class->GetDefaultObject<AActor>();
		const FVector ActorScale = Default->GetRootComponent() ? Default->GetRootComponent()->GetRelativeScale3D() : FVector::OneVector;
		AActor::ForEachComponentOfActorClassDefault<UMeshComponent>(Class, [&](const UMeshComponent* Component)
		{
			const FVector Scale = Component == Default->GetRootComponent() ? Component->GetRelativeScale3D() : Component->GetRelativeScale3D() * ActorScale;
			if (const UStaticMeshComponent* StaticMesh = Cast<UStaticMeshComponent>(Component))
			{
				if (!Component->IsA<UInstancedStaticMeshComponent>())
				{
					UseMesh(StaticMesh->GetStaticMesh(), Scale);
				}
			}
			else if (const USkeletalMeshComponent* SkeletalMesh = Cast<USkeletalMeshComponent>(Component))
			{
				UseMesh(SkeletalMesh->GetSkeletalMeshAsset(), Scale);
			}
			return true;
		});
	}
	else
	{
		UseMesh(&Asset, FVector::OneVector);
	}
}

FQMAssetFacts::FKind FQMAssetFacts::GuessKind() const
{
	TArray<FString> Words;
	Name.ToLower().ParseIntoArrayWS(Words);

	// The last word usually names the thing itself: a "Sword Rack" is not a sword, but an "Iron Sword" is one.
	for (int32 Index = Words.Num() - 1; Index >= 0; --Index)
	{
		FString Word = Words[Index];
		const FKind* Found = GetKinds().Find(Word);
		if (!Found && Word.RemoveFromEnd(TEXT("s")))
		{
			Found = GetKinds().Find(Word);
		}
		if (!Found && Word.RemoveFromEnd(TEXT("ie")))
		{
			Found = GetKinds().Find(Word + TEXT("y"));
		}
		if (Found)
		{
			return *Found;
		}
	}
	FKind Unknown;
	Unknown.Category = QMTags::Category_Misc;
	Unknown.bStacks = Size.GetMax() <= LargestStackable;
	return Unknown;
}

float FQMAssetFacts::GetVolume() const
{
	return static_cast<float>(Size.X * Size.Y * Size.Z) * 0.001f * FillFactor;
}

bool FQMAssetFacts::IsLong(const FVector& Size)
{
	const double Longest = Size.GetMax();
	const double Middle = Size.X + Size.Y + Size.Z - Longest - Size.GetMin();
	return Longest > Middle * 1.8;
}

FIntPoint FQMAssetFacts::GetGridSize(float CellSize) const
{
	const double Longest = Size.GetMax();
	const double Middle = Size.X + Size.Y + Size.Z - Longest - Size.GetMin();
	const double Width = IsLong(Size) ? Middle : FMath::Max(Size.X, Size.Y);
	const double Height = IsLong(Size) ? Longest : Size.Z;
	const auto GetCells = [CellSize](double Length)
	{
		return FMath::Clamp(FMath::CeilToInt32(Length / FMath::Max(1.f, CellSize) - 0.25), 1, 6);
	};
	return FIntPoint(GetCells(Width), GetCells(Height));
}
