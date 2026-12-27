// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "QMTypes.h"
#include "UObject/Interface.h"
#include "QMInteractable.generated.h"

class AActor;
class UQMInventoryComponent;

/** What a player can do with an actor, and how the prompt describes it. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMInteractionInfo
{
	GENERATED_BODY()

	/** What the interact key does, for example "Open". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	FText Action;

	/** What the interact key does while the alternate key is held. Empty if there is no second action. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	FText AlternateAction;

	/** Name of the target, for example "Iron Sword". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	FText Name;

	/** Additional information, for example why the interaction is not possible at the moment. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	FText Detail;

	/** The item that would be picked up, if there is one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	TObjectPtr<UQMItemDefinition> Item;

	/** How many units would be picked up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	int32 Quantity = 1;

	/** Seconds the key has to be held. 0 reacts immediately. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "0"))
	float HoldDuration = 0.f;

	/** Disable to show the prompt grayed out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	bool bAvailable = true;
};

UINTERFACE(BlueprintType, Blueprintable)
class QUARTERMASTER_API UQMInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Implement this on an actor or one of its components to make it react to the interact key, for example a door or a lever.
 * Containers, vendors, crafting stations and marked items work without it.
 *
 * An actor that implements it has the last word about itself. If components implement it, the first one that has something to
 * offer is used, and if none has, the actor is treated like any other. This lets players loot a merchant who has closed the
 * shop for good.
 */
class QUARTERMASTER_API IQMInteractable
{
	GENERATED_BODY()

public:
	/** Fills in what the prompt shows. Called on the client. Return false if there is nothing to interact with right now. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quartermaster")
	bool GetInteraction(UQMInventoryComponent* User, FQMInteractionInfo& Info) const;
	virtual bool GetInteraction_Implementation(UQMInventoryComponent* User, FQMInteractionInfo& Info) const;

	/** Called on the server when a player interacts. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quartermaster")
	FQMOperationResult Interact(UQMInventoryComponent* User, bool bAlternate);
	virtual FQMOperationResult Interact_Implementation(UQMInventoryComponent* User, bool bAlternate);
};

/** Decides what the interact key does with any given actor. Used by the prompt on the client and by the server. */
namespace QMInteraction
{
	/** Fills in what a user can do with an actor. Returns false if the actor is not interactive. */
	QUARTERMASTER_API bool Describe(AActor* Target, UQMInventoryComponent* User, FQMInteractionInfo& OutInfo);

	/** Performs the interaction. Server only. */
	QUARTERMASTER_API FQMOperationResult Execute(AActor* Target, UQMInventoryComponent* User, bool bAlternate);

	/**
	 * Whether an actor is collected by walking near it. This requires that picking it up is what the interact key would do, that
	 * the key does not have to be held, and that its item is set to Auto Pickup.
	 */
	QUARTERMASTER_API bool IsCollectedAutomatically(AActor* Target, UQMInventoryComponent* User);

	/** The space an actor's visible meshes take up. Distances are measured to this box. */
	QUARTERMASTER_API FBox GetBounds(const AActor* Actor);

	/** The actor or the first of its components that implements an interface. */
	QUARTERMASTER_API UObject* FindImplementer(AActor* Actor, const UClass* InterfaceClass);
}
