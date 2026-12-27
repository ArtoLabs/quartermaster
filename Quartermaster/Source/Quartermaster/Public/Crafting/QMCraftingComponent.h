// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Components/ActorComponent.h"
#include "Inventory/QMInventoryRequest.h"
#include "Items/QMItemInstance.h"
#include "World/QMInteractable.h"
#include "QMCraftingComponent.generated.h"

class UQMCraftingComponent;
class UQMInventoryComponent;
class UQMRecipe;
class USoundBase;

/** Something that is being made, or waits for its turn. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMCraftingJob
{
	GENERATED_BODY()

	/** Identifies the order, for example to cancel it. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	int32 JobId = 0;

	/** What is being made. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	TObjectPtr<UQMRecipe> Recipe;

	/** Inventory of the player who ordered it. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	TObjectPtr<UQMInventoryComponent> Crafter;

	/** How many times the recipe still has to be made, including the one in progress. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	int32 Remaining = 0;

	/** Server time at which the current one was started. 0 while the job is waiting. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	double StartTime = 0.0;

	/** Seconds needed for each one. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	float Duration = 0.f;
};

/** What was taken for one execution of a recipe, so that it can be given back. */
USTRUCT()
struct FQMCraftingMaterials
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FQMItemInstance> Items;
};

/** The materials of a job, one entry for each time the recipe still has to be made. */
USTRUCT()
struct FQMCraftingStock
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FQMCraftingMaterials> Units;
};

/** How much of an ingredient is there and how much is needed. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMIngredientStatus
{
	GENERATED_BODY()

	/** Units at hand. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	int32 Available = 0;

	/** Units needed. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	int32 Required = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQMCraftingEvent, UQMCraftingComponent*, Crafting);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FQMCraftedEvent, UQMCraftingComponent*, Crafting, UQMRecipe*, Recipe, UQMInventoryComponent*, Crafter, const TArray<FQMItemInstance>&, Results);

/**
 * Makes items from recipes. On a character it offers everything that can be made by hand. On any other actor it is a
 * crafting station that players use by interacting with it. Materials are taken when the order is placed and given back
 * when it is cancelled.
 */
UCLASS(Blueprintable, ClassGroup = (Quartermaster), HideCategories = (Activation, Cooking, AssetUserData, ComponentReplication, Navigation, Tags, Variable),
	meta = (BlueprintSpawnableComponent, DisplayName = "Quartermaster Crafting"))
class QUARTERMASTER_API UQMCraftingComponent : public UActorComponent, public IQMInteractable, public IQMRequestHandler
{
	GENERATED_BODY()

public:
	UQMCraftingComponent();

	/** What kind of station this is. A station can be several at once. Recipes without a station can be made everywhere. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting", meta = (Categories = "Quartermaster.Station"))
	FGameplayTagContainer Stations;

	/** Also offer recipes that can be made by hand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
	bool bOfferHandRecipes = true;

	/** Only offer these recipes. If empty, all recipes of the project that fit this station are offered. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
	TArray<TObjectPtr<UQMRecipe>> OnlyRecipes;

	/** Name shown to players, for example "Forge". Uses the actor's name if empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
	FText DisplayName;

	/** 2 makes everything in half the time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Crafting", meta = (ClampMin = "0.01"))
	float SpeedMultiplier = 1.f;

	/** How many orders can be placed at the same time. They are worked off one after the other. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting", meta = (ClampMin = "1", ClampMax = "50"))
	int32 MaxJobs = 8;

	/** Also take materials from containers nearby that the player may use. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
	bool bUseNearbyContainers = false;

	/** How far away these containers can be. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting", meta = (ClampMin = "0", Units = "cm", EditCondition = "bUseNearbyContainers"))
	float ContainerRadius = 800.f;

	/** Played at this place each time the work on an item begins, for example the strokes of a hammer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
	TObjectPtr<USoundBase> WorkSound;

	/** Raised everywhere when an order was placed, finished or cancelled. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMCraftingEvent OnQueueChanged;

	/** Raised on the server for every finished item. Award experience here. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMCraftedEvent OnCrafted;

	/** Recipes this component offers to a player, including those that are not possible right now. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Crafting")
	TArray<UQMRecipe*> GetRecipes(const UQMInventoryComponent* Crafter) const;

	/** Whether a recipe can be made here, and if not, why. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Crafting")
	FQMOperationResult CanCraft(const UQMRecipe* Recipe, UQMInventoryComponent* Crafter, int32 Quantity = 1) const;

	/** How often a recipe can be made with the materials at hand. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Crafting")
	int32 GetMaxCraftable(const UQMRecipe* Recipe, UQMInventoryComponent* Crafter) const;

	/** Available and required amount for each ingredient, in the order of the recipe. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Crafting")
	TArray<FQMIngredientStatus> GetIngredientStatus(const UQMRecipe* Recipe, UQMInventoryComponent* Crafter, int32 Quantity = 1) const;

	/** Takes the materials and starts working. Server only; clients use Request Craft on their inventory. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Crafting")
	FQMOperationResult Craft(UQMRecipe* Recipe, UQMInventoryComponent* Crafter, int32 Quantity = 1);

	/** Stops an order and returns the materials that have not been used yet. Server only. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Crafting")
	bool CancelJob(int32 JobId);

	/** All orders, the current one first. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Crafting")
	const TArray<FQMCraftingJob>& GetJobs() const { return Jobs; }

	/** Progress of the current item of a job, from 0 to 1. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Crafting")
	float GetJobProgress(int32 JobId) const;

	/** Name shown to players. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Crafting")
	FText GetStationName() const;

	/** True if this component is part of a character and not a station in the world. */
	bool IsHandCrafting() const;

	// IQMInteractable
	virtual bool GetInteraction_Implementation(UQMInventoryComponent* User, FQMInteractionInfo& Info) const override;
	virtual FQMOperationResult Interact_Implementation(UQMInventoryComponent* User, bool bAlternate) override;

	// IQMRequestHandler
	virtual FQMOperationResult HandleRequest(UQMInventoryComponent& Requester, const FQMRequest& Request) override;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_Jobs();

	bool IsOffered(const UQMRecipe& Recipe) const;
	EQMResult CheckReach(const UQMInventoryComponent& Crafter) const;
	UQMInventoryComponent* GetStationInventory() const;
	TArray<UQMInventoryComponent*> GetSources(UQMInventoryComponent& Crafter) const;
	bool TakeMaterials(const UQMRecipe& Recipe, const TArray<UQMInventoryComponent*>& Sources, FQMCraftingMaterials& OutMaterials) const;
	void ProduceResults(const UQMRecipe& Recipe, UQMInventoryComponent* Crafter);
	void Deliver(const FQMItemInstance& Item, UQMInventoryComponent* Crafter, EQMAcquireReason Reason);
	void StartNextJob();
	void FinishCurrentUnit();
	void NotifyQueueChanged();
	void PlayWorkSound();

	/** The first job is the one being worked on. */
	UPROPERTY(ReplicatedUsing = OnRep_Jobs, Transient)
	TArray<FQMCraftingJob> Jobs;

	UPROPERTY(Transient)
	TMap<int32, FQMCraftingStock> Materials;

	FTimerHandle JobTimer;
	int32 NextJobId = 1;

	/** When the work began for which the sound was played last. */
	double LastWorkTime = 0.0;
};
