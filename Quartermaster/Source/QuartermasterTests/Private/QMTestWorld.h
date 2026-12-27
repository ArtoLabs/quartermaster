// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "Misc/AutomationTest.h"
#include "QMTestListener.h"

class APlayerController;
class UGameInstance;

#define QM_TEST(ClassName, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(ClassName, "Quartermaster." TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter) \
	bool ClassName::RunTest(const FString& Parameters)

/**
 * A small game world without a level. Creates items and inventories for a test and removes everything at the end.
 * Checks the consistency of every inventory again whenever Verify is called.
 */
class FQMTestWorld : public FNoncopyable
{
public:
	explicit FQMTestWorld(FAutomationTestBase& InTest);
	~FQMTestWorld();

	UWorld& GetWorld() const { return *World; }
	UGameInstance& GetGameInstance() const { return *GameInstance; }

	/** Lets time pass. */
	void Advance(float Seconds, float Step = 0.05f);

	/** Ways to get from one level to the next. */
	enum class ETravel : uint8
	{
		/** The player controls a character before the new level begins play. The usual case. */
		PlayerFirst,
		/** The player gets a character while the level is already running. */
		LevelFirst,
		/** The same with seamless travel, where there is a level in between that never begins play. */
		Seamless
	};

	/** Ends the current level and starts an empty one within the same game. Returns the inventory of the player's new character. */
	UQMInventoryComponent* OpenNextLevel(ETravel Travel);

	/** Creates and registers an item, which has the same effect as marking an asset. */
	UQMItemDefinition* MakeItem(const TCHAR* Name, int32 MaxStackSize = 1, const TFunction<void(UQMItemDefinition&)>& Configure = nullptr);

	template <typename FragmentType>
	static FragmentType& AddFragment(UQMItemDefinition& Item)
	{
		FragmentType* Fragment = NewObject<FragmentType>(&Item);
		Item.Fragments.Add(Fragment);
		return *Fragment;
	}

	/** An invisible actor that can be placed anywhere. */
	AActor* SpawnActor(const FVector& Location = FVector::ZeroVector);
	UQMInventoryComponent* AddInventory(AActor& Actor, const TFunction<void(UQMInventoryComponent&)>& Configure = nullptr);
	UQMInventoryComponent* SpawnStorage(int32 Slots, const FVector& Location = FVector::ZeroVector);
	UQMInventoryComponent* SpawnInventory(const FQMInventoryLayout& Layout, const FVector& Location = FVector::ZeroVector);

	/** A character with the default character inventory, controlled by a player. */
	UQMInventoryComponent* SpawnPlayer(const FVector& Location = FVector::ZeroVector, const FQMInventoryLayout* Layout = nullptr);
	void SpawnFloor();

	/** Compares a result and explains the difference. Pass a negative amount to ignore it. */
	bool Expect(const TCHAR* What, const FQMOperationResult& Actual, EQMResult Expected, int32 ExpectedAmount = INDEX_NONE) const;

	/** Checks that an inventory is consistent: unique ids, valid positions, no overlaps, correct weights. */
	bool Verify(const UQMInventoryComponent& Inventory, const FString& When = FString()) const;

	/** The complete contents as text, for comparisons. Leaves out ids if two different inventories are compared. */
	static FString Describe(const UQMInventoryComponent& Inventory, bool bWithIds = true);

	/** The stack of an item at the lowest position. */
	static FGuid FindId(const UQMInventoryComponent& Inventory, const UQMItemDefinition* Item);
	static FQMSlotRef Slot(const FGameplayTag& Container, int32 Index) { return FQMSlotRef(Container, Index); }
	static FQMSlotRef Main(int32 Index) { return FQMSlotRef(QMTags::Container_Main, Index); }

private:
	void ReplaceLevel();
	void StartLevel();
	void EndLevel(EEndPlayReason::Type Reason);
	float SumWeight(const UQMInventoryComponent& Inventory, const FQMContainerId& Container) const;

	FAutomationTestBase& Test;
	TObjectPtr<UGameInstance> GameInstance;
	TObjectPtr<UWorld> World;
	TArray<TObjectPtr<UQMItemDefinition>> Definitions;
};
