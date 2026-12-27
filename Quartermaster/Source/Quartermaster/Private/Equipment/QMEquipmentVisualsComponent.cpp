// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Equipment/QMEquipmentVisualsComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "Save/QMActorSnapshot.h"

namespace
{
	/** Common names of the same body part in other skeletons, tried when a character does not have the bones of the UE5 mannequin. */
	const TArray<TArray<FName>>& GetEquivalentBones()
	{
		static const TArray<TArray<FName>> Bones =
		{
			{ "head", "mixamorig:Head", "Bip01-Head" },
			{ "neck_02", "neck_01", "Neck", "mixamorig:Neck", "Bip01-Neck" },
			{ "spine_05", "spine_04", "spine_03", "Spine2", "mixamorig:Spine2", "UpperChest", "Chest", "Bip01-Spine2" },
			{ "pelvis", "Hips", "mixamorig:Hips", "Bip01-Pelvis" },
			{ "hand_r", "RightHand", "mixamorig:RightHand", "hand.R", "Bip01-R-Hand" },
			{ "hand_l", "LeftHand", "mixamorig:LeftHand", "hand.L", "Bip01-L-Hand" },
			{ "foot_r", "RightFoot", "mixamorig:RightFoot", "foot.R", "Bip01-R-Foot" },
			{ "foot_l", "LeftFoot", "mixamorig:LeftFoot", "foot.L", "Bip01-L-Foot" },
		};
		return Bones;
	}

	/** Finds a socket or bone, or the bone that another skeleton uses for the same body part. */
	FName FindSocket(const USkeletalMeshComponent& Mesh, FName Socket)
	{
		if (Socket.IsNone() || Mesh.DoesSocketExist(Socket))
		{
			return Socket;
		}
		for (const TArray<FName>& Names : GetEquivalentBones())
		{
			if (Names.Contains(Socket))
			{
				const FName* Found = Names.FindByPredicate([&Mesh](FName Name) { return Mesh.DoesSocketExist(Name); });
				return Found ? *Found : NAME_None;
			}
		}
		return NAME_None;
	}

	/** Clothing shares most of its bones with the body. A gun has bones as well, but not the same ones. */
	bool SharesSkeleton(const USkeletalMesh& Mesh, const USkeletalMesh& Body)
	{
		const FReferenceSkeleton& Bones = Mesh.GetRefSkeleton();
		int32 Shared = 0;
		for (int32 Index = 0; Index < Bones.GetNum(); ++Index)
		{
			Shared += Body.GetRefSkeleton().FindBoneIndex(Bones.GetBoneName(Index)) != INDEX_NONE ? 1 : 0;
		}
		return Bones.GetNum() > 1 && Shared * 2 > Bones.GetNum();
	}
}

UQMEquipmentVisualsComponent::UQMEquipmentVisualsComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UQMEquipmentVisualsComponent::BeginPlay()
{
	Super::BeginPlay();
	SetInventory(Inventory ? ToRawPtr(Inventory) : UQMInventoryComponent::FindOn(GetOwner()));
}

void UQMEquipmentVisualsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetInventory(nullptr);
	RemoveAll();
	Super::EndPlay(EndPlayReason);
}

void UQMEquipmentVisualsComponent::SetInventory(UQMInventoryComponent* NewInventory)
{
	if (Inventory)
	{
		Inventory->OnItemEquipped.RemoveDynamic(this, &UQMEquipmentVisualsComponent::HandleEquipped);
		Inventory->OnItemUnequipped.RemoveDynamic(this, &UQMEquipmentVisualsComponent::HandleUnequipped);
	}
	Inventory = NewInventory;
	if (Inventory && HasBegunPlay())
	{
		Inventory->OnItemEquipped.AddUniqueDynamic(this, &UQMEquipmentVisualsComponent::HandleEquipped);
		Inventory->OnItemUnequipped.AddUniqueDynamic(this, &UQMEquipmentVisualsComponent::HandleUnequipped);
		RefreshVisuals();
	}
}

void UQMEquipmentVisualsComponent::SetTargetMesh(USkeletalMeshComponent* NewMesh)
{
	TargetMesh = NewMesh;
	RefreshVisuals();
}

void UQMEquipmentVisualsComponent::SetEquipmentHidden(bool bNewHidden)
{
	bEquipmentHidden = bNewHidden;
	for (const FQMEquipmentVisual& Visual : Visuals)
	{
		if (Visual.Actor)
		{
			Visual.Actor->SetActorHiddenInGame(bNewHidden);
		}
		else if (Visual.Component)
		{
			Visual.Component->SetHiddenInGame(bNewHidden, true);
		}
	}
}

void UQMEquipmentVisualsComponent::RefreshVisuals()
{
	RemoveAll();
	if (!Inventory)
	{
		return;
	}
	for (const FQMInventoryEntry& Entry : Inventory->GetEquippedItems())
	{
		const FQMSlotDefinition* Slot = Inventory->FindSlotDefinition(Entry.Slot);
		Show(Entry.Item, Slot ? Slot->SlotTag : FGameplayTag());
	}
}

USceneComponent* UQMEquipmentVisualsComponent::GetVisual(FGuid ItemId) const
{
	const FQMEquipmentVisual* Visual = Visuals.FindByPredicate([&ItemId](const FQMEquipmentVisual& Candidate) { return Candidate.Item.Id == ItemId; });
	return Visual ? ToRawPtr(Visual->Component) : nullptr;
}

AActor* UQMEquipmentVisualsComponent::GetEquippedActor(FGameplayTag SlotTag) const
{
	const FQMEquipmentVisual* Visual = Visuals.FindByPredicate([&SlotTag](const FQMEquipmentVisual& Candidate) { return Candidate.SlotTag.MatchesTag(SlotTag) && Candidate.Actor; });
	return Visual ? ToRawPtr(Visual->Actor) : nullptr;
}

USkeletalMeshComponent* UQMEquipmentVisualsComponent::FindTargetMesh() const
{
	if (IsValid(TargetMesh))
	{
		return TargetMesh;
	}
	const AActor* Avatar = Inventory ? Inventory->GetAvatar() : GetOwner();
	if (!Avatar)
	{
		return nullptr;
	}
	TInlineComponentArray<USkeletalMeshComponent*> Meshes;
	Avatar->GetComponents(Meshes);
	if (!MeshComponentName.IsNone())
	{
		USkeletalMeshComponent** Named = Meshes.FindByPredicate([this](const USkeletalMeshComponent* Mesh) { return Mesh->GetFName() == MeshComponentName; });
		if (Named)
		{
			return *Named;
		}
	}
	const ACharacter* Character = Cast<ACharacter>(Avatar);
	if (Character && Character->GetMesh() && Character->GetMesh()->GetSkeletalMeshAsset())
	{
		return Character->GetMesh();
	}
	USkeletalMeshComponent** Found = Meshes.FindByPredicate([](const USkeletalMeshComponent* Mesh) { return Mesh->GetSkeletalMeshAsset() != nullptr; });
	return Found ? *Found : nullptr;
}

void UQMEquipmentVisualsComponent::HandleEquipped(UQMInventoryComponent* ChangedInventory, const FQMItemInstance& Item, FGameplayTag SlotTag)
{
	Show(Item, SlotTag);
}

void UQMEquipmentVisualsComponent::HandleUnequipped(UQMInventoryComponent* ChangedInventory, const FQMItemInstance& Item, FGameplayTag SlotTag)
{
	const int32 Index = Visuals.IndexOfByPredicate([&Item, &SlotTag](const FQMEquipmentVisual& Visual) { return Visual.Item.Id == Item.Id && Visual.SlotTag == SlotTag; });
	if (Index != INDEX_NONE)
	{
		RemoveVisual(Visuals[Index]);
		Visuals.RemoveAt(Index);
	}
}

void UQMEquipmentVisualsComponent::Show(const FQMItemInstance& Item, const FGameplayTag& SlotTag)
{
	const UQMFragment_Equippable* Equippable = Item.Definition ? Item.Definition->FindFragment<UQMFragment_Equippable>() : nullptr;
	if (!Equippable || Equippable->bHideWhenEquipped)
	{
		return;
	}
	FQMEquipmentVisual& Visual = Visuals.AddDefaulted_GetRef();
	Visual.Item = Item;
	Visual.SlotTag = SlotTag;

	FSoftObjectPath Asset = Equippable->EquippedActorClass.ToSoftObjectPath();
	if (Asset.IsNull())
	{
		if (GetNetMode() == NM_DedicatedServer)
		{
			// Nobody is there to see it.
			return;
		}
		Asset = Equippable->EquippedMesh.IsNull() ? Item.Definition->WorldMesh.ToSoftObjectPath() : Equippable->EquippedMesh.ToSoftObjectPath();
	}
	if (Asset.IsNull())
	{
		return;
	}
	if (Asset.ResolveObject())
	{
		CreateVisual(Item.Id);
		return;
	}
	const FGuid ItemId = Item.Id;
	TSharedPtr<FStreamableHandle> Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Asset, FStreamableDelegate::CreateUObject(this, &UQMEquipmentVisualsComponent::CreateVisual, ItemId));
	if (FQMEquipmentVisual* Waiting = FindVisual(ItemId))
	{
		Waiting->Loading = Handle;
	}
}

FQMEquipmentVisual* UQMEquipmentVisualsComponent::FindVisual(const FGuid& ItemId)
{
	return Visuals.FindByPredicate([&ItemId](const FQMEquipmentVisual& Candidate) { return Candidate.Item.Id == ItemId; });
}

void UQMEquipmentVisualsComponent::CreateVisual(FGuid ItemId)
{
	// The item may have been taken off while its assets were loading.
	const FQMEquipmentVisual* Requested = FindVisual(ItemId);
	const AActor* Avatar = Inventory ? Inventory->GetAvatar() : nullptr;
	if (!Requested || Requested->Component || !Avatar || !Avatar->GetRootComponent())
	{
		return;
	}
	const FQMItemInstance Item = Requested->Item;
	const FGameplayTag SlotTag = Requested->SlotTag;
	const UQMItemDefinition& Definition = *Item.Definition;
	const UQMFragment_Equippable& Equippable = *Definition.FindFragment<UQMFragment_Equippable>();

	const FQMInventoryEntry* Entry = Inventory->FindEntry(ItemId);
	const FQMSlotDefinition* Slot = Entry ? Inventory->FindSlotDefinition(Entry->Slot) : nullptr;
	const FName WantedSocket = Equippable.AttachSocket.IsNone() && Slot ? Slot->AttachSocket : Equippable.AttachSocket;
	USkeletalMeshComponent* Target = FindTargetMesh();
	USceneComponent* Parent = Target ? static_cast<USceneComponent*>(Target) : Avatar->GetRootComponent();
	const FName Socket = Target ? FindSocket(*Target, WantedSocket) : NAME_None;

	AActor* Actor = nullptr;
	USceneComponent* Component = nullptr;
	if (UClass* ActorClass = Equippable.EquippedActorClass.Get())
	{
		Actor = SpawnEquippedActor(Item, ActorClass, *Parent, Socket, Equippable.AttachTransform);
		Component = Actor ? Actor->GetRootComponent() : nullptr;
	}
	else if (GetNetMode() != NM_DedicatedServer)
	{
		const bool bOwnMesh = !Equippable.EquippedMesh.IsNull();
		UObject* Mesh = bOwnMesh ? Equippable.EquippedMesh.Get() : Definition.WorldMesh.Get();
		const USkeletalMesh* Clothing = Cast<USkeletalMesh>(Mesh);
		const bool bFollowPose = Equippable.bFollowCharacterPose && Clothing && Target && Target->GetSkeletalMeshAsset() && SharesSkeleton(*Clothing, *Target->GetSkeletalMeshAsset());
		if (!Mesh || (!bFollowPose && Socket.IsNone()))
		{
			// The character has no suitable place for it. An item at its feet would look worse than none.
			return;
		}
		FTransform Offset = Equippable.AttachTransform;
		if (!bOwnMesh)
		{
			Offset.SetScale3D(Offset.GetScale3D() * Definition.WorldScale);
		}
		Component = CreateMesh(Mesh, Target, *Parent, Socket, Offset, bFollowPose);
	}
	if (!Component)
	{
		return;
	}

	// Spawning an actor runs its own code, which may have changed the equipment again.
	FQMEquipmentVisual* Visual = FindVisual(ItemId);
	if (!Visual)
	{
		if (Actor)
		{
			Actor->Destroy();
		}
		return;
	}
	Visual->Actor = Actor;
	Visual->Component = Component;
	if (bEquipmentHidden)
	{
		SetEquipmentHidden(true);
	}
	if (Actor && Actor->GetClass()->ImplementsInterface(UQMEquippedActor::StaticClass()))
	{
		IQMEquippedActor::Execute_ItemEquipped(Actor, Inventory, Item, SlotTag);
	}
	OnVisualCreated.Broadcast(Item, SlotTag, Component);
}

AActor* UQMEquipmentVisualsComponent::SpawnEquippedActor(const FQMItemInstance& Item, UClass* ActorClass, USceneComponent& Parent, FName Socket, const FTransform& Offset) const
{
	const bool bReplicatedActor = GetDefault<AActor>(ActorClass)->GetIsReplicated();
	const bool bAuthority = Inventory->HasInventoryAuthority();
	if ((bReplicatedActor && !bAuthority) || (!bReplicatedActor && GetNetMode() == NM_DedicatedServer))
	{
		// Either the server sends the actor to everyone, or everyone spawns their own.
		return nullptr;
	}
	AActor* Avatar = Parent.GetOwner();
	FActorSpawnParameters Parameters;
	Parameters.Owner = Avatar;
	Parameters.Instigator = Cast<APawn>(Avatar);
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Parameters.ObjectFlags |= RF_Transient;
	AActor* Actor = GetWorld()->SpawnActor<AActor>(ActorClass, Offset * Parent.GetSocketTransform(Socket), Parameters);
	if (!Actor || !Actor->GetRootComponent())
	{
		return nullptr;
	}
	Actor->ForEachComponent<UPrimitiveComponent>(false, [](UPrimitiveComponent* Primitive)
	{
		// It is carried from now on, and must neither fall down nor push the character around.
		Primitive->SetSimulatePhysics(false);
	});
	Actor->SetActorEnableCollision(false);
	Actor->AttachToComponent(&Parent, FAttachmentTransformRules::KeepRelativeTransform, Socket);
	Actor->SetActorRelativeTransform(Offset);
	QMActorSnapshot::Restore(*Actor, Item.State.ActorData);
	return Actor;
}

USceneComponent* UQMEquipmentVisualsComponent::CreateMesh(UObject* Mesh, USkeletalMeshComponent* Target, USceneComponent& Parent, FName Socket, const FTransform& Offset, bool bFollowPose)
{
	AActor* Avatar = Parent.GetOwner();
	UMeshComponent* Component = nullptr;
	if (UStaticMesh* StaticMesh = Cast<UStaticMesh>(Mesh))
	{
		UStaticMeshComponent* StaticComponent = NewObject<UStaticMeshComponent>(Avatar, NAME_None, RF_Transient);
		StaticComponent->SetStaticMesh(StaticMesh);
		Component = StaticComponent;
	}
	else if (USkeletalMesh* SkeletalMesh = Cast<USkeletalMesh>(Mesh))
	{
		USkeletalMeshComponent* SkeletalComponent = NewObject<USkeletalMeshComponent>(Avatar, NAME_None, RF_Transient);
		SkeletalComponent->SetSkeletalMeshAsset(SkeletalMesh);
		SkeletalComponent->bUseBoundsFromLeaderPoseComponent = bFollowPose;
		Component = SkeletalComponent;
	}
	if (!Component)
	{
		return nullptr;
	}
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetGenerateOverlapEvents(false);
	Component->SetCanEverAffectNavigation(false);
	Component->SetMobility(EComponentMobility::Movable);
	if (Target)
	{
		// Looks the same to everyone as the body it is worn on, also in first person.
		Component->SetOwnerNoSee(Target->bOwnerNoSee);
		Component->SetOnlyOwnerSee(Target->bOnlyOwnerSee);
		Component->SetCastHiddenShadow(Target->bCastHiddenShadow);
		Component->LightingChannels = Target->LightingChannels;
	}
	Component->SetupAttachment(&Parent, bFollowPose ? NAME_None : Socket);
	Component->SetRelativeTransform(bFollowPose ? FTransform::Identity : Offset);
	Component->RegisterComponent();
	if (bFollowPose)
	{
		CastChecked<USkeletalMeshComponent>(Component)->SetLeaderPoseComponent(Target);
	}
	return Component;
}

void UQMEquipmentVisualsComponent::RemoveVisual(FQMEquipmentVisual& Visual)
{
	if (Visual.Loading.IsValid() && Visual.Loading->IsLoadingInProgress())
	{
		Visual.Loading->CancelHandle();
	}
	Visual.Loading.Reset();
	if (IsValid(Visual.Actor))
	{
		if (Visual.Actor->GetClass()->ImplementsInterface(UQMEquippedActor::StaticClass()))
		{
			IQMEquippedActor::Execute_ItemUnequipped(Visual.Actor);
		}
		Visual.Actor->Destroy();
	}
	else if (IsValid(Visual.Component))
	{
		Visual.Component->DestroyComponent();
	}
	Visual.Actor = nullptr;
	Visual.Component = nullptr;
}

void UQMEquipmentVisualsComponent::RemoveAll()
{
	TArray<FQMEquipmentVisual> Old = MoveTemp(Visuals);
	Visuals.Reset();
	for (FQMEquipmentVisual& Visual : Old)
	{
		RemoveVisual(Visual);
	}
}
