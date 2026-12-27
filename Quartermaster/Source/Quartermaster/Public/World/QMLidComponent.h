// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Components/SceneComponent.h"
#include "QMLidComponent.generated.h"

class UQMInventoryComponent;
class USoundBase;

/**
 * Moves whatever is attached to it while somebody has the inventory of the actor open: the lid of a chest, a door, a drawer.
 * Place it at the hinge, attach the movable mesh and set how far it turns or slides. All players see the movement.
 */
UCLASS(ClassGroup = (Quartermaster), HideCategories = (Activation, AssetUserData, Cooking, HLOD, LOD, Mobility, Navigation, Physics, RayTracing, Rendering, Tags, Variable),
	meta = (BlueprintSpawnableComponent, DisplayName = "Quartermaster Lid"))
class QUARTERMASTER_API UQMLidComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UQMLidComponent();

	/** How far the lid turns around this component when it opens. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lid")
	FRotator OpenRotation = FRotator(105.f, 0.f, 0.f);

	/** How far it slides, for drawers and sliding doors. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lid")
	FVector OpenOffset = FVector::ZeroVector;

	/** Seconds until the lid is open. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lid", meta = (ClampMin = "0", Units = "s"))
	float OpenDuration = 0.6f;

	/** Seconds until the lid is closed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lid", meta = (ClampMin = "0", Units = "s"))
	float CloseDuration = 0.45f;

	/** Played when the lid starts to open. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lid")
	TObjectPtr<USoundBase> OpenSound;

	/** Played when the lid falls shut. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lid")
	TObjectPtr<USoundBase> CloseSound;

	/** Opens or closes the lid on this machine. Only needed for actors without an inventory, everything else happens on its own. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Lid")
	void SetOpen(bool bNewOpen, bool bInstantly = false);

	/** True from the moment in which the lid starts to open until it starts to close. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Lid")
	bool IsOpen() const { return bOpen; }

	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	//~ End UActorComponent Interface

private:
	UFUNCTION()
	void HandleOpenStateChanged(UQMInventoryComponent* Inventory);

	void ApplyPosition();
	void PlaySound(USoundBase* Sound) const;

	/** Where the lid is when it is closed. */
	FTransform ClosedTransform;

	TWeakObjectPtr<UQMInventoryComponent> ObservedInventory;

	/** 0 when closed, 1 when open. */
	float Position = 0.f;
	bool bOpen = false;
};
