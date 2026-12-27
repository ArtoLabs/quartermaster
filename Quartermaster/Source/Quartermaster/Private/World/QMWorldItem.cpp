// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "World/QMWorldItem.h"

#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Kismet/GameplayStatics.h"
#include "Loot/QMLootTable.h"
#include "Net/UnrealNetwork.h"
#include "QMSettings.h"
#include "QMVersion.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "World/QMWorldSubsystem.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

AQMWorldItem::AQMWorldItem()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(RootComponent);
	InteractionBox->SetBoxExtent(FVector(15.f));
	InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBox->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	InteractionBox->SetCanEverAffectNavigation(false);
	InteractionBox->SetGenerateOverlapEvents(false);
	InteractionBox->CanCharacterStepUpOn = ECB_No;

	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Visual"));
	Visual->SetupAttachment(RootComponent);

	StaticMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StaticMesh"));
	StaticMesh->SetupAttachment(Visual);
	StaticMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StaticMesh->SetCanEverAffectNavigation(false);
	StaticMesh->SetGenerateOverlapEvents(false);

	SkeletalMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SkeletalMesh"));
	SkeletalMesh->SetupAttachment(Visual);
	SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SkeletalMesh->SetCanEverAffectNavigation(false);
	SkeletalMesh->SetGenerateOverlapEvents(false);
	SkeletalMesh->SetVisibility(false);

	Inventory = CreateDefaultSubobject<UQMInventoryComponent>(TEXT("Inventory"));
	Inventory->Setup = EQMInventorySetup::Custom;
	Inventory->CustomLayout.Containers.Add(FQMContainerConfig::MakeList(QMTags::Container_Main, LOCTEXT("ContainerLootBag", "Loot Bag")));
	Inventory->ReplicationMode = EQMReplicationMode::Everyone;
	Inventory->WhenOwnerDestroyed = EQMDestroyedPolicy::DestroyContents;
	Inventory->bAllowDeposit = false;

	// What lies there can be seen from afar.
	Inventory->bRollLootWhenOpened = false;

	// The save system stores world items as a whole.
	Inventory->bSaveContents = false;

	bReplicates = true;
#if QM_UE_AT_LEAST(5, 5)
	SetNetUpdateFrequency(10.f);
	SetMinNetUpdateFrequency(1.f);
#else
	NetUpdateFrequency = 10.f;
	MinNetUpdateFrequency = 1.f;
#endif

	// Items that just lie there cost the server nothing. Every change of the contents wakes the actor up for a moment.
	NetDormancy = DORM_DormantAll;
	SetCanBeDamaged(false);
}

void AQMWorldItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQMWorldItem, Toss);
	DOREPLIFETIME(AQMWorldItem, bTaken);
	DOREPLIFETIME(AQMWorldItem, ReservedPlayer);
}

AQMWorldItem* AQMWorldItem::Spawn(UWorld& World, const FTransform& Transform)
{
	UClass* Class = UQMSettings::Get().WorldItemClass.LoadSynchronous();
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Parameters.ObjectFlags |= RF_Transient;
	return World.SpawnActor<AQMWorldItem>(Class ? Class : StaticClass(), Transform, Parameters);
}

void AQMWorldItem::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (!GetWorld() || !GetWorld()->IsGameWorld())
	{
		// Preview in the editor.
		RefreshAppearance();
	}
}

void AQMWorldItem::BeginPlay()
{
	if (HasAuthority() && GetNetMode() != NM_Client && (Item || Loot))
	{
		bWasPlaced = true;
		if (Item)
		{
			Inventory->StartingItems = { FQMItemQuantity(Item, Quantity) };
		}
		Inventory->StartingLoot = Loot;
		Inventory->LootLevel = ItemLevel;

		// Items that belong to the level are recognized by their name. The save system stores all others as a whole.
		Inventory->bSaveContents = UQMWorldSubsystem::IsPartOfLevel(*this);
	}
	Super::BeginPlay();
	SpawnTime = GetWorld()->GetTimeSeconds();
	Inventory->OnInventoryChanged.AddUniqueDynamic(this, &AQMWorldItem::HandleContentsChanged);
	if (UQMWorldSubsystem* Subsystem = UQMWorldSubsystem::Get(this))
	{
		Subsystem->RegisterWorldItem(*this);
	}

	if (HasAuthority() && GetNetMode() != NM_Client)
	{
		// Whoever spawned this actor puts something into it within the same frame. Placed items can be empty as well: because
		// the loot table did not give anything, or because they were taken before the game was saved.
		GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]
		{
			if (Inventory->IsEmpty() && !bTaken)
			{
				HandleEmptied();
			}
		}));
		bHadContents = !Inventory->IsEmpty();
		if (bHadContents)
		{
			RestartDespawnTimer();
		}
	}
	RefreshAppearance();
}

void AQMWorldItem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UQMWorldSubsystem* Subsystem = UQMWorldSubsystem::Get(this))
	{
		Subsystem->UnregisterWorldItem(*this);
	}
	GetWorldTimerManager().ClearAllTimersForObject(this);
	Super::EndPlay(EndPlayReason);
}

// --------------------------------------------------------------------------------------------------------------- Contents

FQMItemInstance AQMWorldItem::GetFirstItem() const
{
	const FQMInventoryEntry* First = nullptr;
	for (const FQMInventoryEntry& Entry : Inventory->GetEntries())
	{
		if (!Entry.Slot.Container.IsNested() && (!First || Entry.Slot.Index < First->Slot.Index))
		{
			First = &Entry;
		}
	}
	return First ? First->Item : FQMItemInstance();
}

bool AQMWorldItem::IsLootBag() const
{
	int32 Stacks = 0;
	for (const FQMInventoryEntry& Entry : Inventory->GetEntries())
	{
		Stacks += Entry.Slot.Container.IsNested() ? 0 : 1;
	}
	return Stacks > 1;
}

void AQMWorldItem::HandleContentsChanged(UQMInventoryComponent* ChangedInventory)
{
	RefreshAppearance();
	if (!Inventory->HasInventoryAuthority())
	{
		return;
	}
	if (!Inventory->IsEmpty())
	{
		bHadContents = true;
		if (bTaken)
		{
			// Filled again before its time, for example because a save game was loaded.
			GetWorldTimerManager().ClearTimer(RespawnTimer);
			bTaken = false;
			OnRep_Taken();
			ForceNetUpdate();
		}
		RestartDespawnTimer();
	}
	else if (bHadContents && !bBeingCollected)
	{
		HandleEmptied();
	}
}

void AQMWorldItem::HandleEmptied()
{
	bHadContents = false;
	Inventory->CloseForAll();
	if (bWasPlaced && RespawnTime > 0.f)
	{
		bTaken = true;
		OnRep_Taken();
		ForceNetUpdate();
		GetWorldTimerManager().SetTimer(RespawnTimer, this, &AQMWorldItem::Respawn, RespawnTime, false);
	}
	else if (!IsActorBeingDestroyed())
	{
		UQMWorldSubsystem::RemoveFromWorld(*this);
	}
}

void AQMWorldItem::Respawn()
{
	bTaken = false;
	OnRep_Taken();
	Inventory->AddStartingContents();
	ForceNetUpdate();
}

void AQMWorldItem::OnRep_Taken()
{
	SetActorHiddenInGame(bTaken);
	SetActorEnableCollision(!bTaken);
}

void AQMWorldItem::RestartDespawnTimer()
{
	if (bWasPlaced)
	{
		return;
	}
	float Seconds = UQMSettings::Get().DespawnTime;
	const FQMItemInstance First = GetFirstItem();
	if (!IsLootBag() && First.Definition && First.Definition->DespawnTime != 0.f)
	{
		Seconds = First.Definition->DespawnTime;
	}
	if (Seconds > 0.f)
	{
		GetWorldTimerManager().SetTimer(DespawnTimer, this, &AQMWorldItem::HandleDespawn, Seconds, false);
	}
	else
	{
		GetWorldTimerManager().ClearTimer(DespawnTimer);
	}
}

void AQMWorldItem::HandleDespawn()
{
	if (Inventory->IsOpen())
	{
		// Somebody is looking into the bag right now.
		GetWorldTimerManager().SetTimer(DespawnTimer, this, &AQMWorldItem::HandleDespawn, 5.f, false);
	}
	else
	{
		Destroy();
	}
}

void AQMWorldItem::ReserveFor(APlayerState* Player, float Seconds)
{
	if (!HasAuthority())
	{
		return;
	}
	ReservedPlayer = Player;
	GetWorldTimerManager().ClearTimer(ReservationTimer);
	if (Player && Seconds > 0.f)
	{
		GetWorldTimerManager().SetTimer(ReservationTimer, FTimerDelegate::CreateWeakLambda(this, [this]
		{
			ReservedPlayer = nullptr;
			ForceNetUpdate();
		}), Seconds, false);
	}
	ForceNetUpdate();
}

bool AQMWorldItem::IsReservedForOther(const UQMInventoryComponent* User) const
{
	const APlayerController* Controller = User ? User->GetPlayerController() : nullptr;
	return ReservedPlayer && (!Controller || Controller->PlayerState != ReservedPlayer);
}

bool AQMWorldItem::CanBeAutoCollected() const
{
	if (bTaken || Inventory->IsEmpty() || IsActorBeingDestroyed() || IsLootBag())
	{
		return false;
	}
	const FQMItemInstance First = GetFirstItem();
	return First.Definition && First.Definition->bAutoPickup && (bWasPlaced || GetWorld()->GetTimeSeconds() - SpawnTime >= UQMSettings::Get().AutoPickupDelay);
}

FQMOperationResult AQMWorldItem::CollectInto(UQMInventoryComponent& User, EQMAcquireReason Reason)
{
	if (!Inventory->HasInventoryAuthority() || bTaken || IsActorBeingDestroyed())
	{
		return FQMOperationResult(EQMResult::InvalidRequest);
	}
	if (IsReservedForOther(&User))
	{
		return FQMOperationResult(EQMResult::AccessDenied);
	}

	const TArray<FQMInventoryEntry> Before = Inventory->GetEntries();
	FQMOperationResult Result;
	{
		const TGuardValue<bool> Collecting(bBeingCollected, true);
		Result = User.CollectFrom(*Inventory, Reason);
	}
	if (Result.Succeeded() && !IsActorBeingDestroyed())
	{
		for (const FQMInventoryEntry& Entry : Before)
		{
			const FQMInventoryEntry* Left = Inventory->FindEntry(Entry.Item.Id);
			const int32 Taken = Entry.Item.Quantity - (Left ? Left->Item.Quantity : 0);
			if (Taken > 0 && !Entry.Slot.Container.IsNested())
			{
				OnPickedUp.Broadcast(&User, Entry.Item, Taken);
			}
		}
		if (Inventory->IsEmpty() && !IsActorBeingDestroyed())
		{
			HandleEmptied();
		}
	}
	return Result;
}

void AQMWorldItem::AbsorbEqualItemsNearby()
{
	const UQMSettings& Settings = UQMSettings::Get();
	UQMWorldSubsystem* Subsystem = UQMWorldSubsystem::Get(this);
	if (!Settings.bMergeDroppedItems || !Subsystem || IsLootBag() || ReservedPlayer)
	{
		return;
	}
	for (AQMWorldItem* Other : Subsystem->GetWorldItems())
	{
		if (Other == this || Other->bWasPlaced || Other->bTaken || Other->ReservedPlayer || Other->IsLootBag() || Other->IsActorBeingDestroyed()
			|| FVector::DistSquared(Other->GetActorLocation(), GetActorLocation()) > FMath::Square(Settings.MergeRadius))
		{
			continue;
		}
		const FQMItemInstance Mine = GetFirstItem();
		const FQMItemInstance Theirs = Other->GetFirstItem();
		if (Mine.IsValid() && Theirs.IsValid() && Mine.CanStackWith(Theirs) && Mine.Quantity + Theirs.Quantity <= Mine.Definition->GetMaxStackSize())
		{
			Other->Inventory->TransferItem(Theirs.Id, Inventory);
		}
	}
}

// ------------------------------------------------------------------------------------------------------------- Appearance

void AQMWorldItem::RefreshAppearance()
{
	const bool bInGame = GetWorld() && GetWorld()->IsGameWorld();
	if (bInGame && Inventory->IsEmpty())
	{
		// Clients see the actor a moment before its contents arrive.
		StaticMesh->SetVisibility(false);
		SkeletalMesh->SetVisibility(false);
		return;
	}
	const bool bLootBag = bInGame ? IsLootBag() : (Loot != nullptr || (Item && Quantity > Item->GetMaxStackSize()));
	UpdateAppearance(bInGame ? ToRawPtr(GetFirstItem().Definition) : ToRawPtr(Item), bLootBag);
}

void AQMWorldItem::UpdateAppearance_Implementation(UQMItemDefinition* ShownItem, bool bAsLootBag)
{
	const UQMSettings& Settings = UQMSettings::Get();
	UObject* Mesh = nullptr;
	FVector Scale = FVector::OneVector;
	if (bAsLootBag)
	{
		Mesh = Settings.LootBagMesh.LoadSynchronous();
	}
	else if (ShownItem)
	{
		Mesh = ShownItem->WorldMesh.LoadSynchronous();
		Scale = Mesh ? ShownItem->WorldScale : Scale;
	}
	ShowMesh(Mesh ? Mesh : Settings.ParcelMesh.LoadSynchronous(), Scale);
}

void AQMWorldItem::ShowMesh(UObject* Mesh, const FVector& Scale)
{
	UStaticMesh* NewStaticMesh = Cast<UStaticMesh>(Mesh);
	USkeletalMesh* NewSkeletalMesh = Cast<USkeletalMesh>(Mesh);
	StaticMesh->SetStaticMesh(NewStaticMesh);
	StaticMesh->SetVisibility(NewStaticMesh != nullptr);
	SkeletalMesh->SetSkeletalMeshAsset(NewSkeletalMesh);
	SkeletalMesh->SetVisibility(NewSkeletalMesh != nullptr);
	if (!NewStaticMesh && !NewSkeletalMesh)
	{
		return;
	}

	FBox Bounds = NewStaticMesh ? NewStaticMesh->GetBoundingBox() : NewSkeletalMesh->GetImportedBounds().GetBox();
	Bounds = FBox(Bounds.Min * Scale, Bounds.Max * Scale);
	const FVector Size = Bounds.GetSize();

	// Swords, shields and other things that would fall over lie on their broad side, with the front up.
	FQuat Rotation = FQuat::Identity;
	if (Size.Z > 3.0 * FMath::Min(Size.X, Size.Y))
	{
		Rotation = Size.X < Size.Y ? FQuat(FVector::YAxisVector, -UE_HALF_PI) : FQuat(FVector::XAxisVector, UE_HALF_PI);
		Bounds = Bounds.TransformBy(FTransform(Rotation));
	}

	// Wherever the origin of the mesh is, it rests on the ground, centered on the actor.
	const FVector Offset(-Bounds.GetCenter().X, -Bounds.GetCenter().Y, -Bounds.Min.Z);
	USceneComponent* Shown = NewStaticMesh ? static_cast<USceneComponent*>(StaticMesh) : static_cast<USceneComponent*>(SkeletalMesh);
	Shown->SetRelativeTransform(FTransform(Rotation, Offset, Scale));

	const FVector Extent = Bounds.GetExtent().ComponentMax(FVector(8.0));
	InteractionBox->SetBoxExtent(Extent);
	InteractionBox->SetRelativeLocation(FVector(0.0, 0.0, Extent.Z));
}

void AQMWorldItem::PlayToss(const FVector& From)
{
	Toss.Origin = From;
	Toss.StartTime = Inventory->GetServerTime();
	Toss.Duration = UQMSettings::Get().TossDuration;
	OnRep_Toss();
	ForceNetUpdate();
}

void AQMWorldItem::OnRep_Toss()
{
	bTossFinished = false;
	if (GetNetMode() != NM_DedicatedServer)
	{
		SetActorTickEnabled(true);
		Tick(0.f);
	}
}

void AQMWorldItem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Elapsed = Inventory->GetServerTime() - Toss.StartTime;
	const float Progress = Toss.Duration > 0.f ? FMath::Clamp(static_cast<float>(Elapsed / Toss.Duration), 0.f, 1.f) : 1.f;
	if (Progress < 1.f)
	{
		const FVector Start = GetActorTransform().InverseTransformPosition(FVector(Toss.Origin));
		const float Height = 45.f * 4.f * Progress * (1.f - Progress);
		Visual->SetRelativeLocationAndRotation(FMath::Lerp(Start, FVector::ZeroVector, Progress) + FVector(0.f, 0.f, Height), FRotator(0.f, 360.f * (1.f - Progress), 0.f));
		return;
	}

	Visual->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	SetActorTickEnabled(false);
	if (!bTossFinished)
	{
		bTossFinished = true;

		// Players who come by later see the item lying there. They do not need to hear it fall.
		const FQMItemInstance First = GetFirstItem();
		if (Elapsed < Toss.Duration + 1.0)
		{
			const TSoftObjectPtr<USoundBase>& Sound = First.Definition && !First.Definition->DropSound.IsNull() ? First.Definition->DropSound : UQMSettings::Get().DefaultDropSound;
			if (USoundBase* LoadedSound = Sound.LoadSynchronous())
			{
				UGameplayStatics::PlaySoundAtLocation(this, LoadedSound, GetActorLocation());
			}
		}
	}
}

// ------------------------------------------------------------------------------------------------------------ Interaction

bool AQMWorldItem::GetInteraction_Implementation(UQMInventoryComponent* User, FQMInteractionInfo& Info) const
{
	const FQMItemInstance First = GetFirstItem();
	if (bTaken || !First.IsValid())
	{
		return false;
	}
	Info.HoldDuration = HoldDuration;
	if (IsReservedForOther(User))
	{
		Info.bAvailable = false;
		Info.Detail = FText::Format(LOCTEXT("ReservedFor", "Belongs to {0}"), FText::AsCultureInvariant(ReservedPlayer->GetPlayerName()));
	}
	if (IsLootBag())
	{
		Info.Action = LOCTEXT("ActionOpenBag", "Open");
		Info.AlternateAction = LOCTEXT("ActionTakeAll", "Take All");
		Info.Name = Inventory->DisplayName.IsEmpty() ? LOCTEXT("LootBagName", "Loot Bag") : Inventory->DisplayName;
		return true;
	}
	Info.Action = LOCTEXT("ActionPickUpItem", "Pick Up");
	Info.Name = First.GetDisplayName();
	Info.Item = First.Definition;
	Info.Quantity = First.Quantity;
	if (Info.bAvailable && User && User->GetSpaceFor(First.Definition, 1) <= 0)
	{
		Info.bAvailable = false;
		Info.Detail = QMText::GetResultText(EQMResult::NoSpace);
	}
	return true;
}

FQMOperationResult AQMWorldItem::Interact_Implementation(UQMInventoryComponent* User, bool bAlternate)
{
	if (!User)
	{
		return FQMOperationResult(EQMResult::InvalidRequest);
	}
	return IsLootBag() && !bAlternate ? Inventory->OpenFor(User) : CollectInto(*User, EQMAcquireReason::PickedUp);
}

#undef LOCTEXT_NAMESPACE
