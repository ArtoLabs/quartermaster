// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Components/ActorComponent.h"
#include "QMSettings.h"
#include "World/QMInteractable.h"
#include "QMInteractorComponent.generated.h"

class APlayerController;
class UEnhancedInputComponent;
class UInputAction;
class UMaterialInterface;
class UMeshComponent;
class UQMInteractorComponent;
class UQMInventoryComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQMTargetChangedEvent, UQMInteractorComponent*, Interactor, AActor*, Target);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQMInteractorEvent, UQMInteractorComponent*, Interactor);

/**
 * Finds what the player is looking at, highlights it, and listens for the interact, inventory and quick slot keys.
 * Only exists on the machine of the player. It is created automatically for player-controlled actors that have an
 * inventory, so there is no need to add it by hand unless its settings should differ from the project settings.
 */
UCLASS(ClassGroup = (Quartermaster), HideCategories = (Activation, Cooking, AssetUserData, ComponentReplication, Navigation, Tags, Variable),
	meta = (BlueprintSpawnableComponent, DisplayName = "Quartermaster Interactor"))
class QUARTERMASTER_API UQMInteractorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQMInteractorComponent();

	/** The player is looking at something else. Target is null if there is nothing to interact with. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMTargetChangedEvent OnTargetChanged;

	/** The inventory key was pressed. The built-in UI listens to this. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMInteractorEvent OnInventoryKey;

	/** Another quick slot was selected, for example with a gamepad. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMInteractorEvent OnQuickSlotSelected;

	/** What the interact key currently refers to. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Interaction")
	AActor* GetTarget() const { return Target.Get(); }

	/** What a prompt for the current target should show. Returns false if there is no target. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Interaction")
	bool GetTargetInfo(FQMInteractionInfo& Info) const;

	/** How far a key that has to be held has progressed, from 0 to 1. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Interaction")
	float GetHoldProgress() const;

	/** Whether the alternate key is held at the moment. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Interaction")
	bool IsAlternateHeld() const { return bAlternateHeld; }

	/** Same as pressing the interact key. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Interaction")
	void StartInteract();

	/** Same as releasing the interact key. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Interaction")
	void StopInteract();

	/** While the alternate key is held, interacting triggers the target's second action. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Interaction")
	void SetAlternateHeld(bool bHeld) { bAlternateHeld = bHeld; }

	/** Same as pressing the inventory key. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Interaction")
	void PressInventoryKey();

	/** The quick slot that Use Selected Quick Slot refers to. -1 until the player selects one. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Interaction")
	int32 GetSelectedQuickSlot() const { return SelectedQuickSlot; }

	/** Selects a quick slot without using it. -1 selects none. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Interaction")
	void SelectQuickSlot(int32 Index);

	/** Selects the next quick slot that is not empty, or the previous one if Step is negative. Continues at the other end. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Interaction")
	void CycleQuickSlot(int32 Step = 1);

	/** Uses what is in the selected quick slot. If none is selected yet, this selects the first one instead. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Interaction")
	void UseSelectedQuickSlot();

	/** Stops looking for targets, for example during a cutscene or while a menu is open. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Interaction")
	void SetPaused(bool bNewPaused);

	/** The inventory of the player. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Interaction")
	UQMInventoryComponent* GetInventory() const;

	/** Applies changed key settings. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Interaction")
	void RebuildInput();

	/**
	 * The keys that currently trigger a binding of the project settings. If it names an Enhanced Input action, these are the
	 * keys the player has mapped to it.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Interaction")
	static TArray<FKey> GetKeys(const FQMKeyBinding& Binding, const APlayerController* Player);

	/** Looks for a target right now instead of waiting for the next update. */
	void UpdateTarget();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	AActor* FindTarget(FQMInteractionInfo& OutInfo) const;
	bool IsCandidate(AActor* Actor, FQMInteractionInfo& OutInfo) const;
	void SetTarget(AActor* NewTarget);
	void SetHighlighted(AActor* Actor);
	void FinishInteract();
	void ReleaseInput();
	void BindKey(const FQMKeyBinding& Binding, void (UQMInteractorComponent::*Pressed)(), void (UQMInteractorComponent::*Released)());
	void HandleAlternatePressed() { bAlternateHeld = true; }
	void HandleAlternateReleased() { bAlternateHeld = false; }
	void HandleQuickSlotKey(FKey Key);
	void HandleNextQuickSlot();
	void HandlePreviousQuickSlot();
	void HandleUseQuickSlot();
	void UseQuickSlot(int32 Index);

	TWeakObjectPtr<AActor> Target;
	FQMInteractionInfo TargetInfo;

	/** Our own set of key bindings on the player controller. It leaves the project's bindings alone. */
	UPROPERTY(Transient)
	TObjectPtr<UEnhancedInputComponent> Input;
	TWeakObjectPtr<APlayerController> InputOwner;

	struct FHighlightedMesh
	{
		TWeakObjectPtr<UMeshComponent> Mesh;
		TWeakObjectPtr<UMaterialInterface> PreviousOverlay;
	};
	TArray<FHighlightedMesh> HighlightedMeshes;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> LoadedHighlight;

	int32 SelectedQuickSlot = INDEX_NONE;
	float TimeSinceUpdate = 0.f;
	double HoldStartTime = 0.0;
	bool bInteractHeld = false;
	bool bAlternateHeld = false;
	bool bPaused = false;
};
