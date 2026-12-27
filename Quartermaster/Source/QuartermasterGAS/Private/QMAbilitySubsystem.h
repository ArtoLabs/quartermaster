// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "QMAbilitySubsystem.generated.h"

class UQMInventoryComponent;

/** Connects inventories with the ability system of their characters, so that nobody has to add a component for it. */
UCLASS()
class UQMAbilitySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void HandleInventoryRegistered(UQMInventoryComponent* Inventory);
	void LinkInventories();

	/** Inventories that could belong to a character with an ability system component. It may be added later. */
	TArray<TWeakObjectPtr<UQMInventoryComponent>> Candidates;
	FTimerHandle Timer;
};
