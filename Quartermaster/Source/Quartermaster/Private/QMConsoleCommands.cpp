// Copyright 2026 ArtoLabs. All Rights Reserved.

// Console commands for testing. They act on the first local player and need a server, so in a network game they only work on the host.

#include "Crafting/QMRecipe.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemRegistry.h"
#include "QMStatics.h"
#include "QuartermasterModule.h"
#include "Save/QMSaveSubsystem.h"
#include "Trade/QMCurrency.h"
#include "World/QMWorldSubsystem.h"

#if !UE_BUILD_SHIPPING

namespace
{
	UQMInventoryComponent* FindTarget(UWorld* World, FOutputDevice& Output)
	{
		const UQMWorldSubsystem* Subsystem = World ? World->GetSubsystem<UQMWorldSubsystem>() : nullptr;
		UQMInventoryComponent* Inventory = Subsystem ? Subsystem->FindLocalPlayerInventory() : nullptr;
		if (!Inventory)
		{
			Output.Log(TEXT("The local player has no inventory."));
		}
		else if (!Inventory->HasInventoryAuthority())
		{
			Output.Log(TEXT("This command only works on the server."));
			Inventory = nullptr;
		}
		return Inventory;
	}

	/** Finds an item by its id, or by a part of its id or name. */
	UQMItemDefinition* FindItem(const FString& Text, FOutputDevice& Output)
	{
		UQMItemRegistry* Registry = UQMItemRegistry::Get();
		UQMItemDefinition* Exact = Registry ? Registry->FindItemById(FName(*Text)) : nullptr;
		if (Exact || !Registry)
		{
			return Exact;
		}
		for (UQMItemDefinition* Item : Registry->GetAllItems())
		{
			if (Item->GetItemId().ToString().Contains(Text) || Item->DisplayName.ToString().Contains(Text))
			{
				return Item;
			}
		}
		Output.Logf(TEXT("There is no item called '%s'. QM.Items lists all items."), *Text);
		return nullptr;
	}

	void LogResult(const FQMOperationResult& Result, FOutputDevice& Output)
	{
		Output.Logf(TEXT("%s (%d of %d)"), *UEnum::GetValueAsString(Result.Code), Result.Processed, Result.Requested);
	}

	using FArguments = TArray<FString>;

	FAutoConsoleCommandWithWorldArgsAndOutputDevice GiveCommand(TEXT("QM.Give"), TEXT("QM.Give <Item> [Quantity] [Level]. Gives an item to the player."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const FArguments& Arguments, UWorld* World, FOutputDevice& Output)
		{
			UQMInventoryComponent* Inventory = FindTarget(World, Output);
			UQMItemDefinition* Item = Inventory && Arguments.Num() > 0 ? FindItem(Arguments[0], Output) : nullptr;
			if (Item)
			{
				const int32 Quantity = Arguments.Num() > 1 ? FMath::Max(1, FCString::Atoi(*Arguments[1])) : 1;
				const int32 Level = Arguments.Num() > 2 ? FCString::Atoi(*Arguments[2]) : 0;
				const int32 UnitsPerInstance = Item->GetMaxStackSize() > 1 ? Quantity : 1;
				for (int32 Given = 0; Given < Quantity; Given += UnitsPerInstance)
				{
					LogResult(Inventory->GiveItem(UQMStatics::MakeItem(Item, UnitsPerInstance, Level)), Output);
				}
			}
		}));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice GiveAllCommand(TEXT("QM.GiveAll"), TEXT("Gives the player one of every item that fits."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const FArguments& Arguments, UWorld* World, FOutputDevice& Output)
		{
			if (UQMInventoryComponent* Inventory = FindTarget(World, Output))
			{
				Inventory->BeginChanges();
				for (UQMItemDefinition* Item : UQMItemRegistry::Get()->GetAllItems())
				{
					Inventory->AddItem(Item, 1);
				}
				Inventory->EndChanges();
			}
		}));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice ClearCommand(TEXT("QM.Clear"), TEXT("Removes everything from the player's inventory."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const FArguments& Arguments, UWorld* World, FOutputDevice& Output)
		{
			if (UQMInventoryComponent* Inventory = FindTarget(World, Output))
			{
				Inventory->ClearInventory();
			}
		}));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice ListCommand(TEXT("QM.List"), TEXT("Lists the contents of the player's inventory. QM.List All lists every inventory in the world."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const FArguments& Arguments, UWorld* World, FOutputDevice& Output)
		{
			const UQMWorldSubsystem* Subsystem = World ? World->GetSubsystem<UQMWorldSubsystem>() : nullptr;
			if (!Subsystem)
			{
				return;
			}
			TArray<UQMInventoryComponent*> Inventories;
			if (Arguments.Num() > 0 && Arguments[0].Equals(TEXT("All"), ESearchCase::IgnoreCase))
			{
				Inventories = Subsystem->GetInventories();
			}
			else if (UQMInventoryComponent* Inventory = Subsystem->FindLocalPlayerInventory())
			{
				Inventories.Add(Inventory);
			}
			for (const UQMInventoryComponent* Inventory : Inventories)
			{
				Output.Logf(TEXT("%s: %d stacks, %.1f kg%s"), *Inventory->GetOwner()->GetActorNameOrLabel(), Inventory->GetEntries().Num(), Inventory->GetCarriedWeight(),
					Inventory->IsLootPending() ? TEXT(", loot is rolled when it is opened") : TEXT(""));
				for (const FQMInventoryEntry& Entry : Inventory->GetEntries())
				{
					Output.Logf(TEXT("  %4d x %-30s %s"), Entry.Item.Quantity, *GetNameSafe(Entry.Item.Definition), *Entry.Slot.ToString());
				}
			}
		}));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice ItemsCommand(TEXT("QM.Items"), TEXT("QM.Items [Text]. Lists all items of the project."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const FArguments& Arguments, UWorld* World, FOutputDevice& Output)
		{
			if (UQMItemRegistry* Registry = UQMItemRegistry::Get())
			{
				for (const UQMItemDefinition* Item : Registry->GetAllItems())
				{
					const FString Line = FString::Printf(TEXT("%-30s %s"), *Item->GetItemId().ToString(), *Item->DisplayName.ToString());
					if (Arguments.Num() == 0 || Line.Contains(Arguments[0]))
					{
						Output.Log(Line);
					}
				}
			}
		}));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice MoneyCommand(TEXT("QM.Money"), TEXT("QM.Money <Amount>. Gives the player money, or takes it if the amount is negative."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const FArguments& Arguments, UWorld* World, FOutputDevice& Output)
		{
			if (UQMInventoryComponent* Inventory = FindTarget(World, Output))
			{
				const int64 Amount = Arguments.Num() > 0 ? FCString::Atoi64(*Arguments[0]) : 0;
				const FQMOperationResult Result = Amount >= 0 ? UQMStatics::GiveMoney(Inventory, Amount) : UQMStatics::TakeMoney(Inventory, -Amount);
				Output.Logf(TEXT("%s The player has %s."), *UQMStatics::GetResultMessage(Result).ToString(), *QMCurrency::Format(QMCurrency::Count(*Inventory, NAME_None), NAME_None).ToString());
			}
		}));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice RepairCommand(TEXT("QM.Repair"), TEXT("Restores the durability of everything the player has."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const FArguments& Arguments, UWorld* World, FOutputDevice& Output)
		{
			if (UQMInventoryComponent* Inventory = FindTarget(World, Output))
			{
				for (const FQMInventoryEntry& Entry : TArray<FQMInventoryEntry>(Inventory->GetEntries()))
				{
					Inventory->ModifyDurability(Entry.Item.Id, UE_BIG_NUMBER);
				}
			}
		}));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice RecipesCommand(TEXT("QM.LearnRecipes"), TEXT("Teaches the player all recipes."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const FArguments& Arguments, UWorld* World, FOutputDevice& Output)
		{
			if (UQMInventoryComponent* Inventory = FindTarget(World, Output))
			{
				for (UQMRecipe* Recipe : UQMRecipe::GetAllRecipes())
				{
					Inventory->LearnRecipe(Recipe);
				}
			}
		}));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice SaveCommand(TEXT("QM.Save"), TEXT("QM.Save [Slot]. Saves all inventories."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const FArguments& Arguments, UWorld* World, FOutputDevice& Output)
		{
			UQMSaveSubsystem* Saves = UQMSaveSubsystem::Get(World);
			Output.Log(Saves && Saves->SaveGame(Arguments.Num() > 0 ? Arguments[0] : FString()) ? TEXT("Saved.") : TEXT("Saving failed."));
		}));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice LoadCommand(TEXT("QM.Load"), TEXT("QM.Load [Slot]. Loads all inventories."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const FArguments& Arguments, UWorld* World, FOutputDevice& Output)
		{
			UQMSaveSubsystem* Saves = UQMSaveSubsystem::Get(World);
			Output.Log(Saves && Saves->LoadGame(Arguments.Num() > 0 ? Arguments[0] : FString()) ? TEXT("Loading.") : TEXT("There is no such saved game."));
		}));
}

#endif
