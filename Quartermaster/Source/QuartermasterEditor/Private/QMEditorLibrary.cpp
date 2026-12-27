// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMEditorLibrary.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Crafting/QMRecipe.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "IAssetTools.h"
#include "Inventory/QMInventoryComponent.h"
#include "Inventory/QMInventoryProfile.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemRegistry.h"
#include "Items/QMItemSet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Loot/QMLootTable.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/BodySetup.h"
#include "QMAssetFacts.h"
#include "QMItemMaker.h"
#include "QMItemTable.h"
#include "QMUITheme.h"
#include "ScopedTransaction.h"
#include "StaticMeshEditorSubsystem.h"
#include "StaticMeshEditorSubsystemHelpers.h"
#include "World/QMWorldItem.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	/** Blueprints are marked as a whole, not their generated class. */
	UObject* ResolveAsset(UObject* Asset)
	{
		const UClass* Class = Cast<UClass>(Asset);
		return Class && Class->ClassGeneratedBy ? ToRawPtr(Class->ClassGeneratedBy) : Asset;
	}
}

// ---------------------------------------------------------------------------------------------------------- Marking assets

bool UQMEditorLibrary::CanBeMarked(const FAssetData& Asset)
{
	if (!Asset.IsValid() || Asset.IsRedirector())
	{
		return false;
	}
	const UClass* Class = Asset.GetClass();
	if (!Class)
	{
		return false;
	}
	for (const UClass* Excluded : { UWorld::StaticClass(), UQMItemDefinition::StaticClass(), UQMRecipe::StaticClass(), UQMLootTable::StaticClass(), UQMInventoryProfile::StaticClass(), UQMItemSet::StaticClass(),
		UQMUITheme::StaticClass() })
	{
		if (Class->IsChildOf(Excluded))
		{
			return false;
		}
	}
	return true;
}

UQMItemDefinition* UQMEditorLibrary::MarkAsItem(UObject* Asset)
{
	UQMItemRegistry* Registry = UQMItemRegistry::Get();
	Asset = ResolveAsset(Asset);
	if (!Registry || !Asset || !CanBeMarked(FAssetData(Asset)))
	{
		return nullptr;
	}
	if (UQMItemDefinition* Existing = Registry->FindItemForPath(FSoftObjectPath(Asset)))
	{
		return Existing;
	}
	for (const FSoftObjectPath& Mark : Registry->FindMarks(FSoftObjectPath(Asset)))
	{
		if (UQMItemDefinition* Existing = Cast<UQMItemDefinition>(Mark.TryLoad()))
		{
			const FScopedTransaction Transaction(LOCTEXT("MarkAsItem", "Mark as Inventory Item"));
			Existing->Modify();
			Existing->bInventoryCompatible = true;
			QMItemMaker::ApplyChanges(*Existing);
			return Existing;
		}
	}
	return QMItemMaker::CreateItemFor(*Asset);
}

bool UQMEditorLibrary::RemoveItemMark(UObject* Asset)
{
	UQMItemRegistry* Registry = UQMItemRegistry::Get();
	Asset = ResolveAsset(Asset);
	if (!Registry || !Asset || Registry->FindDefinitionPath(FSoftObjectPath(Asset)).IsNull())
	{
		return false;
	}
	const FScopedTransaction Transaction(LOCTEXT("RemoveMark", "Remove Inventory Item Mark"));
	for (const FSoftObjectPath& Mark : Registry->FindMarks(FSoftObjectPath(Asset)))
	{
		if (UQMItemDefinition* Item = Cast<UQMItemDefinition>(Mark.TryLoad()))
		{
			Item->Modify();
			if (Item->SourceAssets.Num() > 1)
			{
				// The item stands for other assets as well, and those stay marked.
				Item->SourceAssets.RemoveAll([Asset](const TSoftObjectPtr<UObject>& Source) { return UQMItemRegistry::NormalizePath(Source.ToSoftObjectPath()) == UQMItemRegistry::NormalizePath(FSoftObjectPath(Asset)); });
			}
			else
			{
				Item->bInventoryCompatible = false;
			}
			QMItemMaker::ApplyChanges(*Item);
		}
	}
	return true;
}

UQMItemDefinition* UQMEditorLibrary::GetItemOfMarkedAsset(UObject* Asset)
{
	UQMItemRegistry* Registry = UQMItemRegistry::Get();
	return Registry ? Registry->FindItemForAsset(ResolveAsset(Asset)) : nullptr;
}

UObject* UQMEditorLibrary::GetMarkableAssetOfActor(const AActor* Actor)
{
	if (!Actor || Actor->IsA<AQMWorldItem>())
	{
		return nullptr;
	}
	if (UObject* Blueprint = Actor->GetClass()->ClassGeneratedBy)
	{
		return Blueprint;
	}
	const auto GetMesh = [](const UActorComponent* Component) -> UObject*
	{
		if (const UStaticMeshComponent* StaticMesh = Cast<UStaticMeshComponent>(Component))
		{
			return StaticMesh->GetStaticMesh();
		}
		const USkeletalMeshComponent* SkeletalMesh = Cast<USkeletalMeshComponent>(Component);
		return SkeletalMesh ? SkeletalMesh->GetSkeletalMeshAsset() : nullptr;
	};
	UObject* Mesh = GetMesh(Actor->GetRootComponent());
	for (const UActorComponent* Component : Actor->GetComponents())
	{
		Mesh = Mesh ? Mesh : GetMesh(Component);
	}
	return Mesh;
}

// -------------------------------------------------------------------------------------------------------- Item definitions

bool UQMEditorLibrary::RenderItemIcon(UQMItemDefinition* Item)
{
	if (!Item)
	{
		return false;
	}
	const FScopedTransaction Transaction(LOCTEXT("RenderIcon", "Render Icon"));
	if (!QMItemMaker::RenderIcon(*Item))
	{
		return false;
	}
	QMItemMaker::ApplyChanges(*Item);
	return true;
}

void UQMEditorLibrary::EstimateItemProperties(UQMItemDefinition* Item)
{
	UObject* Asset = nullptr;
	if (Item)
	{
		for (const TSoftObjectPtr<UObject>& Source : Item->SourceAssets)
		{
			Asset = Asset ? Asset : Source.LoadSynchronous();
		}
		Asset = Asset ? Asset : Item->WorldMesh.LoadSynchronous();
	}
	if (Asset)
	{
		const FScopedTransaction Transaction(LOCTEXT("EstimateProperties", "Estimate Item Properties"));
		Item->Modify();
		QMItemMaker::Estimate(*Item, FQMAssetFacts(*Asset), false);
		QMItemMaker::ApplyChanges(*Item);
	}
}

bool UQMEditorLibrary::OutlineItemFromIcon(UQMItemDefinition* Item)
{
	UTexture2D* Icon = Item ? Item->Icon.LoadSynchronous() : nullptr;
	const FIntPoint Cells = Item ? Item->GridSize : FIntPoint(1, 1);
	TArray64<uint8> Pixels;
	if (!Icon || Cells.X * Cells.Y < 2 || Icon->Source.GetFormat() != TSF_BGRA8 || !Icon->Source.GetMipData(Pixels, 0))
	{
		return false;
	}
	const FIntPoint Size(static_cast<int32>(Icon->Source.GetSizeX()), static_cast<int32>(Icon->Source.GetSizeY()));
	TArray<FString> Shape;
	bool bHasGaps = false;
	bool bHasCells = false;
	for (int32 CellY = 0; CellY < Cells.Y; ++CellY)
	{
		FString& Row = Shape.AddDefaulted_GetRef();
		for (int32 CellX = 0; CellX < Cells.X; ++CellX)
		{
			int32 Filled = 0;
			int32 Total = 0;
			for (int32 Y = CellY * Size.Y / Cells.Y; Y < (CellY + 1) * Size.Y / Cells.Y; ++Y)
			{
				for (int32 X = CellX * Size.X / Cells.X; X < (CellX + 1) * Size.X / Cells.X; ++X)
				{
					Filled += Pixels[(static_cast<int64>(Y) * Size.X + X) * 4 + 3] > 128 ? 1 : 0;
					++Total;
				}
			}
			const bool bCovered = Filled > Total * 0.06f;
			Row += bCovered ? TEXT("#") : TEXT(".");
			bHasGaps |= !bCovered;
			bHasCells |= bCovered;
		}
	}
	if (!bHasGaps || !bHasCells)
	{
		return false;
	}
	const FScopedTransaction Transaction(LOCTEXT("OutlineItem", "Outline Item"));
	Item->Modify();
	Item->GridShape = MoveTemp(Shape);
	QMItemMaker::ApplyChanges(*Item);
	return true;
}

bool UQMEditorLibrary::ExportItemTable(const FString& Filename)
{
	return FFileHelper::SaveStringToFile(QMItemTable::Export(), *Filename, FFileHelper::EEncodingOptions::ForceUTF8);
}

int32 UQMEditorLibrary::ImportItemTable(const FString& Filename)
{
	FString Text;
	return FFileHelper::LoadFileToString(Text, *Filename) ? QMItemTable::Import(Text) : INDEX_NONE;
}

// ----------------------------------------------------------------------------------------------------------------- Storage

UQMInventoryComponent* UQMEditorLibrary::AddInventoryToActor(AActor* Actor)
{
	if (!Actor || Actor->IsTemplate())
	{
		return nullptr;
	}
	if (UQMInventoryComponent* Existing = Actor->FindComponentByClass<UQMInventoryComponent>())
	{
		return Existing;
	}
	const FScopedTransaction Transaction(LOCTEXT("AddInventory", "Add Inventory"));
	Actor->Modify();
	const FName Name = StaticFindObjectFast(nullptr, Actor, TEXT("Inventory")) ? MakeUniqueObjectName(Actor, UQMInventoryComponent::StaticClass(), TEXT("Inventory")) : FName(TEXT("Inventory"));
	UQMInventoryComponent* Inventory = NewObject<UQMInventoryComponent>(Actor, Name, RF_Transactional);
	if (!Actor->IsA<APawn>() && !Actor->IsA<AController>())
	{
		UObject* Asset = GetMarkableAssetOfActor(Actor);
		Inventory->bCapacityFromActorSize = true;
		Inventory->DisplayName = FText::FromString(Asset ? FQMAssetFacts(*Asset).Name : FName::NameToDisplayString(Actor->GetActorLabel(), false));
	}
	Actor->AddInstanceComponent(Inventory);
	Inventory->OnComponentCreated();
	Inventory->RegisterComponent();
	Actor->MarkPackageDirty();
	if (GEditor)
	{
		GEditor->NoteSelectionChange();
	}
	return Inventory;
}

bool UQMEditorLibrary::AddInventoryToBlueprint(UBlueprint* Blueprint)
{
	USimpleConstructionScript* Script = Blueprint ? ToRawPtr(Blueprint->SimpleConstructionScript) : nullptr;
	if (!Script || !Blueprint->GeneratedClass || !Blueprint->GeneratedClass->IsChildOf<AActor>() || AActor::GetActorClassDefaultComponent<UQMInventoryComponent>(*Blueprint->GeneratedClass))
	{
		return false;
	}
	const FScopedTransaction Transaction(LOCTEXT("AddInventory", "Add Inventory"));
	Blueprint->Modify();
	Script->AddNode(Script->CreateNode(UQMInventoryComponent::StaticClass(), TEXT("Inventory")));
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	return true;
}

UBlueprint* UQMEditorLibrary::CreateStorageBlueprint(UObject* Mesh)
{
	UStaticMesh* StaticMesh = Cast<UStaticMesh>(Mesh);
	USkeletalMesh* SkeletalMesh = Cast<USkeletalMesh>(Mesh);
	if (!StaticMesh && !SkeletalMesh)
	{
		return nullptr;
	}
	// Next to the mesh, unless it belongs to the engine or to a plugin.
	const FString MeshFolder = FPackageName::GetLongPackagePath(Mesh->GetOutermost()->GetName());
	const FString Folder = MeshFolder.StartsWith(TEXT("/Game")) ? MeshFolder : TEXT("/Game/Quartermaster/Storage");
	FString PackageName;
	FString AssetName;
	FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get().CreateUniqueAssetName(Folder / TEXT("BP_") + FQMAssetFacts(*Mesh).Name.Replace(TEXT(" "), TEXT("")) + TEXT("_Storage"), FString(),
		PackageName, AssetName);
	UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(AActor::StaticClass(), CreatePackage(*PackageName), *AssetName, BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass(),
		TEXT("Quartermaster"));
	if (!Blueprint)
	{
		return nullptr;
	}
	USimpleConstructionScript* Script = Blueprint->SimpleConstructionScript;
	USCS_Node* MeshNode = Script->CreateNode(StaticMesh ? UStaticMeshComponent::StaticClass() : USkeletalMeshComponent::StaticClass(), TEXT("Mesh"));
	if (UStaticMeshComponent* StaticTemplate = Cast<UStaticMeshComponent>(MeshNode->ComponentTemplate))
	{
		StaticTemplate->SetStaticMesh(StaticMesh);
	}
	else if (USkeletalMeshComponent* SkeletalTemplate = Cast<USkeletalMeshComponent>(MeshNode->ComponentTemplate))
	{
		SkeletalTemplate->SetSkeletalMeshAsset(SkeletalMesh);
		SkeletalTemplate->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	}
	Script->AddNode(MeshNode);
	USCS_Node* InventoryNode = Script->CreateNode(UQMInventoryComponent::StaticClass(), TEXT("Inventory"));
	UQMInventoryComponent* Inventory = CastChecked<UQMInventoryComponent>(InventoryNode->ComponentTemplate);
	Inventory->bCapacityFromActorSize = true;
	Inventory->DisplayName = FText::FromString(FQMAssetFacts(*Mesh).Name);
	Script->AddNode(InventoryNode);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	FAssetRegistryModule::AssetCreated(Blueprint);
	Blueprint->MarkPackageDirty();
	return Blueprint;
}

// ---------------------------------------------------------------------------------------------------------------- Collision

namespace
{
	/** The search for things to pick up or open only sees simple collision. */
	bool HasSimpleCollision(const UStaticMesh& Mesh)
	{
		const UBodySetup* Body = Mesh.GetBodySetup();
		return Body && (Body->AggGeom.GetElementCount() > 0 || Body->GetCollisionTraceFlag() == CTF_UseComplexAsSimple);
	}
}

TArray<UStaticMesh*> UQMEditorLibrary::GetMeshesWithoutCollision(UObject* AssetOrActor)
{
	TArray<UStaticMesh*> Meshes;
	bool bFound = false;
	const auto CheckMesh = [&Meshes, &bFound](UStaticMesh* Mesh)
	{
		if (Mesh && HasSimpleCollision(*Mesh))
		{
			bFound = true;
		}
		else if (Mesh)
		{
			Meshes.AddUnique(Mesh);
		}
	};
	const auto CheckComponent = [&CheckMesh, &bFound](const UPrimitiveComponent* Component)
	{
		if (Component->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
		{
			const UStaticMeshComponent* StaticMesh = Cast<UStaticMeshComponent>(Component);
			StaticMesh ? CheckMesh(StaticMesh->GetStaticMesh()) : void(bFound = true);
		}
		return true;
	};

	const UBlueprint* Blueprint = Cast<UBlueprint>(AssetOrActor);
	if (UStaticMesh* Mesh = Cast<UStaticMesh>(AssetOrActor))
	{
		CheckMesh(Mesh);
	}
	else if (const AActor* Actor = Cast<AActor>(AssetOrActor))
	{
		TInlineComponentArray<UPrimitiveComponent*> Components(Actor);
		for (const UPrimitiveComponent* Component : Components)
		{
			CheckComponent(Component);
		}
	}
	else if (Blueprint && Blueprint->GeneratedClass && Blueprint->GeneratedClass->IsChildOf<AActor>())
	{
		AActor::ForEachComponentOfActorClassDefault<UPrimitiveComponent>(Blueprint->GeneratedClass.Get(), CheckComponent);
	}
	return bFound ? TArray<UStaticMesh*>() : Meshes;
}

bool UQMEditorLibrary::AddCollision(UStaticMesh* Mesh)
{
	UStaticMeshEditorSubsystem* Subsystem = GEditor ? GEditor->GetEditorSubsystem<UStaticMeshEditorSubsystem>() : nullptr;
	return Mesh && Subsystem && !HasSimpleCollision(*Mesh) && Subsystem->AddSimpleCollisions(Mesh, EScriptCollisionShapeType::NDOP26) != INDEX_NONE;
}

#undef LOCTEXT_NAMESPACE
