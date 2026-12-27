// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "World/QMLidComponent.h"

#include "Inventory/QMInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

UQMLidComponent::UQMLidComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	Mobility = EComponentMobility::Movable;
}

void UQMLidComponent::BeginPlay()
{
	Super::BeginPlay();
	ClosedTransform = GetRelativeTransform();
	if (UQMInventoryComponent* Inventory = UQMInventoryComponent::FindOn(GetOwner()))
	{
		ObservedInventory = Inventory;
		Inventory->OnOpenStateChanged.AddUniqueDynamic(this, &UQMLidComponent::HandleOpenStateChanged);
		SetOpen(Inventory->IsOpen(), true);
	}
}

void UQMLidComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UQMInventoryComponent* Inventory = ObservedInventory.Get())
	{
		Inventory->OnOpenStateChanged.RemoveDynamic(this, &UQMLidComponent::HandleOpenStateChanged);
	}
	Super::EndPlay(EndPlayReason);
}

void UQMLidComponent::HandleOpenStateChanged(UQMInventoryComponent* Inventory)
{
	SetOpen(Inventory->IsOpen());
}

void UQMLidComponent::SetOpen(bool bNewOpen, bool bInstantly)
{
	if (bOpen == bNewOpen)
	{
		return;
	}
	bOpen = bNewOpen;
	if (bInstantly || GetNetMode() == NM_DedicatedServer)
	{
		Position = bOpen ? 1.f : 0.f;
		SetComponentTickEnabled(false);
		ApplyPosition();
		return;
	}
	if (bOpen)
	{
		PlaySound(OpenSound);
	}
	SetComponentTickEnabled(true);
}

void UQMLidComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const float Target = bOpen ? 1.f : 0.f;
	const float Duration = bOpen ? OpenDuration : CloseDuration;
	Position = Duration > 0.f ? FMath::FInterpConstantTo(Position, Target, DeltaTime, 1.f / Duration) : Target;
	ApplyPosition();
	if (Position == Target)
	{
		SetComponentTickEnabled(false);
		if (!bOpen)
		{
			PlaySound(CloseSound);
		}
	}
}

void UQMLidComponent::ApplyPosition()
{
	// It opens gently and gets faster while it falls shut.
	const float Alpha = bOpen ? FMath::InterpEaseOut(0.f, 1.f, Position, 2.5f) : FMath::InterpEaseInOut(0.f, 1.f, Position, 1.6f);
	const FQuat Closed = ClosedTransform.GetRotation();
	SetRelativeLocationAndRotation(ClosedTransform.GetLocation() + Closed.RotateVector(OpenOffset * Alpha), Closed * (OpenRotation * Alpha).Quaternion());
}

void UQMLidComponent::PlaySound(USoundBase* Sound) const
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetComponentLocation());
	}
}
