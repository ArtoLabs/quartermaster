// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "World/QMInteractorComponent.h"

#include "Components/MeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "Inventory/QMInventoryComponent.h"
#include "Materials/MaterialInterface.h"
#include "QMSettings.h"
#include "QMVersion.h"
#include "World/QMWorldItem.h"

namespace
{
	/** Seconds between two searches for a target. Fast enough to feel immediate. */
	constexpr float TargetUpdateInterval = 0.05f;
}

UQMInteractorComponent::UQMInteractorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UQMInteractorComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UQMSettings::Get().bHighlightTarget && GetNetMode() != NM_DedicatedServer)
	{
		LoadedHighlight = UQMSettings::Get().HighlightMaterial.LoadSynchronous();
	}
}

void UQMInteractorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetTarget(nullptr);
	ReleaseInput();
	Super::EndPlay(EndPlayReason);
}

UQMInventoryComponent* UQMInteractorComponent::GetInventory() const
{
	return UQMInventoryComponent::FindOn(GetOwner());
}

void UQMInteractorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const UQMInventoryComponent* Inventory = GetInventory();
	APlayerController* Controller = Inventory && Inventory->IsLocallyControlled() ? Inventory->GetPlayerController() : nullptr;
	if (Controller != InputOwner.Get())
	{
		ReleaseInput();
		SetTarget(nullptr);
		if (Controller)
		{
			InputOwner = Controller;
			RebuildInput();
		}
	}
	if (!Controller || bPaused)
	{
		return;
	}

	TimeSinceUpdate += DeltaTime;
	if (TimeSinceUpdate >= TargetUpdateInterval || (Target.IsStale() && TargetInfo.Quantity > 0))
	{
		UpdateTarget();
	}
	if (bInteractHeld && TargetInfo.HoldDuration > 0.f && GetHoldProgress() >= 1.f)
	{
		FinishInteract();
	}
}

// -------------------------------------------------------------------------------------------------------------- Targeting

bool UQMInteractorComponent::IsCandidate(AActor* Actor, FQMInteractionInfo& OutInfo) const
{
	// Attached actors, such as a weapon in the hand of a character, are not separate things in the world.
	UQMInventoryComponent* Inventory = GetInventory();
	return Actor && !Actor->IsHidden() && !Actor->GetAttachParentActor() && QMInteraction::Describe(Actor, Inventory, OutInfo);
}

AActor* UQMInteractorComponent::FindTarget(FQMInteractionInfo& OutInfo) const
{
	const UQMInventoryComponent* Inventory = GetInventory();
	const APlayerController* Controller = InputOwner.Get();
	AActor* Avatar = Inventory->GetAvatar();
	const UWorld* World = GetWorld();
	if (!Avatar || !World || !Controller)
	{
		return nullptr;
	}
	const UQMSettings& Settings = UQMSettings::Get();
	const FVector AvatarLocation = Avatar->GetActorLocation();

	FCollisionQueryParams Params(SCENE_QUERY_STAT(QMInteract), false, Avatar);
	TArray<AActor*> Attached;
	Avatar->GetAttachedActors(Attached, true, true);
	Params.AddIgnoredActors(Attached);

	// Whatever is under the crosshair, or under the cursor in games that show one.
	FVector Start;
	FVector Direction;
	float Length = Settings.InteractionDistance;
	if (Controller->ShouldShowMouseCursor() && Controller->DeprojectMousePositionToWorld(Start, Direction))
	{
		Length = static_cast<float>(FVector::Dist(Start, AvatarLocation)) + Settings.InteractionDistance * 2.f;
	}
	else
	{
		FRotator ViewRotation;
		Controller->GetPlayerViewPoint(Start, ViewRotation);
		Direction = ViewRotation.Vector();

		// With a camera behind the character, things between the two do not count.
		Start += Direction * FMath::Max(0.0, FVector::DotProduct(AvatarLocation - Start, Direction));
	}
	FHitResult Hit;
	const FCollisionShape Shape = FCollisionShape::MakeSphere(FMath::Max(0.1f, Settings.InteractionRadius));
	if (World->SweepSingleByChannel(Hit, Start, Start + Direction * Length, FQuat::Identity, Settings.InteractionChannel, Shape, Params))
	{
		AActor* Actor = Hit.GetActor();
		if (Actor && UQMInventoryComponent::GetDistanceBetween(Avatar, Actor) <= Settings.InteractionDistance && IsCandidate(Actor, OutInfo))
		{
			return Actor;
		}
	}

	// Otherwise the closest thing the player can see within reach. This also covers small items, gamepads and unusual cameras.
	if (Settings.ProximityDistance <= 0.f)
	{
		return nullptr;
	}
	TArray<FOverlapResult> Overlaps;
	const FCollisionShape Reach = FCollisionShape::MakeSphere(Settings.ProximityDistance + Avatar->GetSimpleCollisionRadius());
	World->OverlapMultiByChannel(Overlaps, AvatarLocation, FQuat::Identity, Settings.InteractionChannel, Reach, Params);

	AActor* Best = nullptr;
	double BestScore = UE_DOUBLE_BIG_NUMBER;
	TSet<const AActor*> Seen;
	const FVector Facing = Avatar->GetActorForwardVector().GetSafeNormal2D();
	FVector Eye;
	FRotator EyeRotation;
	Controller->GetPlayerViewPoint(Eye, EyeRotation);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		bool bAlreadySeen = false;
		Seen.Add(Actor, &bAlreadySeen);
		if (!Actor || bAlreadySeen)
		{
			continue;
		}
		const FBox Bounds = QMInteraction::GetBounds(Actor);
		const FVector Closest = Bounds.IsValid ? Bounds.GetClosestPointTo(AvatarLocation) : Actor->GetActorLocation();
		const FVector ToTarget = Closest - AvatarLocation;
		const double Distance = ToTarget.Size2D();
		const double Ahead = FVector::DotProduct(ToTarget.GetSafeNormal2D(), Facing);
		const FVector Center = Bounds.IsValid ? Bounds.GetCenter() : Actor->GetActorLocation();

		// A camera behind the character also shows what is next to it. With a first person camera, that is out of sight.
		const bool bInView = FVector::DotProduct((Center - Eye).GetSafeNormal(), EyeRotation.Vector()) > 0.75;
		const double SmallestAhead = bInView ? -0.5 : 0.35;
		if (Distance > Settings.ProximityDistance + Avatar->GetSimpleCollisionRadius() || (Distance > Avatar->GetSimpleCollisionRadius() * 1.5 && Ahead < SmallestAhead))
		{
			continue;
		}
		const double Score = Distance - Ahead * 40.0;
		FQMInteractionInfo Info;
		if (Score >= BestScore || !IsCandidate(Actor, Info))
		{
			continue;
		}

		// Nothing can be taken through a wall.
		FCollisionQueryParams SightParams = Params;
		SightParams.AddIgnoredActor(Actor);
		if (!World->LineTraceTestByChannel(AvatarLocation, FMath::Lerp(Center, AvatarLocation, 0.05), Settings.InteractionChannel, SightParams))
		{
			Best = Actor;
			BestScore = Score;
			OutInfo = Info;
		}
	}
	return Best;
}

void UQMInteractorComponent::UpdateTarget()
{
	TimeSinceUpdate = 0.f;
	FQMInteractionInfo Info;
	AActor* NewTarget = InputOwner.IsValid() && !bPaused ? FindTarget(Info) : nullptr;
	SetTarget(NewTarget);
	TargetInfo = Info;
}

void UQMInteractorComponent::SetTarget(AActor* NewTarget)
{
	if (Target.Get() == NewTarget && !Target.IsStale())
	{
		return;
	}
	Target = NewTarget;
	TargetInfo = FQMInteractionInfo();
	bInteractHeld = false;
	SetHighlighted(NewTarget);
	OnTargetChanged.Broadcast(this, NewTarget);
}

void UQMInteractorComponent::SetHighlighted(AActor* Actor)
{
	for (const FHighlightedMesh& Highlighted : HighlightedMeshes)
	{
		if (UMeshComponent* Mesh = Highlighted.Mesh.Get(); Mesh && Mesh->GetOverlayMaterial() == LoadedHighlight)
		{
			Mesh->SetOverlayMaterial(Highlighted.PreviousOverlay.Get());
		}
	}
	HighlightedMeshes.Reset();
	if (!Actor || !LoadedHighlight)
	{
		return;
	}
	Actor->ForEachComponent<UMeshComponent>(false, [this](UMeshComponent* Mesh)
	{
		if (Mesh->IsVisible())
		{
			HighlightedMeshes.Add({ Mesh, Mesh->GetOverlayMaterial() });
			Mesh->SetOverlayMaterial(LoadedHighlight);
		}
	});
}

bool UQMInteractorComponent::GetTargetInfo(FQMInteractionInfo& Info) const
{
	Info = TargetInfo;
	return Target.IsValid();
}

void UQMInteractorComponent::SetPaused(bool bNewPaused)
{
	bPaused = bNewPaused;
	bInteractHeld = false;
	bAlternateHeld = false;
	if (bPaused)
	{
		SetTarget(nullptr);
	}
}

// ------------------------------------------------------------------------------------------------------------ Interacting

float UQMInteractorComponent::GetHoldProgress() const
{
	if (!bInteractHeld || TargetInfo.HoldDuration <= 0.f || !GetWorld())
	{
		return 0.f;
	}
	return FMath::Clamp(static_cast<float>(GetWorld()->GetTimeSeconds() - HoldStartTime) / TargetInfo.HoldDuration, 0.f, 1.f);
}

void UQMInteractorComponent::StartInteract()
{
	if (bPaused)
	{
		return;
	}
	UpdateTarget();
	if (!Target.IsValid())
	{
		return;
	}
	bInteractHeld = true;
	HoldStartTime = GetWorld()->GetTimeSeconds();
	if (TargetInfo.HoldDuration <= 0.f)
	{
		FinishInteract();
	}
}

void UQMInteractorComponent::StopInteract()
{
	bInteractHeld = false;
}

void UQMInteractorComponent::FinishInteract()
{
	bInteractHeld = false;
	UQMInventoryComponent* Inventory = GetInventory();
	if (Inventory && Target.IsValid())
	{
		Inventory->RequestInteract(Target.Get(), bAlternateHeld && !TargetInfo.AlternateAction.IsEmpty());
		TimeSinceUpdate = TargetUpdateInterval;
	}
}

void UQMInteractorComponent::PressInventoryKey()
{
	OnInventoryKey.Broadcast(this);
}

// ------------------------------------------------------------------------------------------------------------------ Input

void UQMInteractorComponent::ReleaseInput()
{
	if (Input)
	{
		if (APlayerController* Controller = InputOwner.Get())
		{
			Controller->PopInputComponent(Input);
		}
		Input->DestroyComponent();
		Input = nullptr;
	}
	InputOwner.Reset();
	bInteractHeld = false;
	bAlternateHeld = false;
}

void UQMInteractorComponent::BindKey(const FQMKeyBinding& Binding, void (UQMInteractorComponent::*Pressed)(), void (UQMInteractorComponent::*Released)())
{
	if (const UInputAction* Action = Binding.Action.LoadSynchronous())
	{
		Input->BindAction(Action, ETriggerEvent::Started, this, Pressed);
		if (Released)
		{
			Input->BindAction(Action, ETriggerEvent::Completed, this, Released);
			Input->BindAction(Action, ETriggerEvent::Canceled, this, Released);
		}
		return;
	}
	UInputComponent& Keys = *Input;
	for (const FKey& Key : { Binding.Key, Binding.GamepadKey })
	{
		if (Key.IsValid())
		{
			// The project's own bindings of the same key keep working.
			Keys.BindKey(Key, IE_Pressed, this, Pressed).bConsumeInput = false;
			if (Released)
			{
				Keys.BindKey(Key, IE_Released, this, Released).bConsumeInput = false;
			}
		}
	}
}

void UQMInteractorComponent::RebuildInput()
{
	APlayerController* Controller = InputOwner.Get();
	ReleaseInput();
	const UQMSettings& Settings = UQMSettings::Get();
	if (!Controller)
	{
		return;
	}
	InputOwner = Controller;
	if (!Settings.bUseBuiltInInput)
	{
		return;
	}

	// The base class still handles plain keys, no matter whether the project uses Enhanced Input or the old input system.
	// It belongs to the controller, because the engine listens to all input components of a pawn on its own. Every key would
	// count twice.
	Input = NewObject<UEnhancedInputComponent>(Controller, NAME_None, RF_Transient);
	Input->bBlockInput = false;
	Input->RegisterComponent();
	BindKey(Settings.InteractKey, &UQMInteractorComponent::StartInteract, &UQMInteractorComponent::StopInteract);
	BindKey(Settings.AlternateKey, &UQMInteractorComponent::HandleAlternatePressed, &UQMInteractorComponent::HandleAlternateReleased);
	BindKey(Settings.InventoryKey, &UQMInteractorComponent::PressInventoryKey, nullptr);
	BindKey(Settings.NextQuickSlotKey, &UQMInteractorComponent::HandleNextQuickSlot, nullptr);
	BindKey(Settings.PreviousQuickSlotKey, &UQMInteractorComponent::HandlePreviousQuickSlot, nullptr);
	BindKey(Settings.UseQuickSlotKey, &UQMInteractorComponent::HandleUseQuickSlot, nullptr);
	UInputComponent& Keys = *Input;
	for (const FKey& Key : Settings.QuickSlotKeys)
	{
		if (Key.IsValid())
		{
			Keys.BindKey(Key, IE_Pressed, this, &UQMInteractorComponent::HandleQuickSlotKey).bConsumeInput = false;
		}
	}
	Controller->PushInputComponent(Input);
}

TArray<FKey> UQMInteractorComponent::GetKeys(const FQMKeyBinding& Binding, const APlayerController* Player)
{
	TArray<FKey> Keys;
	if (!Binding.Action.IsNull())
	{
		const ULocalPlayer* LocalPlayer = Player ? Player->GetLocalPlayer() : nullptr;
		const UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
		if (const UInputAction* Action = Subsystem ? Binding.Action.LoadSynchronous() : nullptr)
		{
			Keys = Subsystem->QueryKeysMappedToAction(Action);
		}
		return Keys;
	}
	for (const FKey& Key : { Binding.Key, Binding.GamepadKey })
	{
		if (Key.IsValid())
		{
			Keys.Add(Key);
		}
	}
	return Keys;
}

// ------------------------------------------------------------------------------------------------------------ Quick slots

void UQMInteractorComponent::HandleQuickSlotKey(FKey Key)
{
	if (!bPaused)
	{
		UseQuickSlot(UQMSettings::Get().QuickSlotKeys.IndexOfByKey(Key));
	}
}

void UQMInteractorComponent::HandleNextQuickSlot()
{
	if (!bPaused)
	{
		CycleQuickSlot(1);
	}
}

void UQMInteractorComponent::HandlePreviousQuickSlot()
{
	if (!bPaused)
	{
		CycleQuickSlot(-1);
	}
}

void UQMInteractorComponent::HandleUseQuickSlot()
{
	if (!bPaused)
	{
		UseSelectedQuickSlot();
	}
}

void UQMInteractorComponent::SelectQuickSlot(int32 Index)
{
	const UQMInventoryComponent* Inventory = GetInventory();
	const int32 NewSelection = Inventory && Inventory->GetQuickSlots().IsValidIndex(Index) ? Index : INDEX_NONE;
	if (SelectedQuickSlot != NewSelection)
	{
		SelectedQuickSlot = NewSelection;
		OnQuickSlotSelected.Broadcast(this);
	}
}

void UQMInteractorComponent::CycleQuickSlot(int32 Step)
{
	const UQMInventoryComponent* Inventory = GetInventory();
	const int32 Count = Inventory ? Inventory->GetQuickSlots().Num() : 0;
	const int32 Direction = Step < 0 ? -1 : 1;
	int32 Candidate = SelectedQuickSlot == INDEX_NONE && Direction < 0 ? 0 : SelectedQuickSlot;
	for (int32 Tried = 0; Tried < Count; ++Tried)
	{
		Candidate = (Candidate + Direction + Count) % Count;
		if (Inventory->GetQuickSlots()[Candidate].Definition)
		{
			SelectQuickSlot(Candidate);
			return;
		}
	}
}

void UQMInteractorComponent::UseSelectedQuickSlot()
{
	if (SelectedQuickSlot == INDEX_NONE)
	{
		CycleQuickSlot();
		return;
	}
	UseQuickSlot(SelectedQuickSlot);
}

void UQMInteractorComponent::UseQuickSlot(int32 Index)
{
	UQMInventoryComponent* Inventory = GetInventory();
	if (Inventory && Inventory->GetQuickSlots().IsValidIndex(Index) && Inventory->GetQuickSlots()[Index].ItemId.IsValid())
	{
		Inventory->RequestUseQuickSlot(Index);
	}
}
