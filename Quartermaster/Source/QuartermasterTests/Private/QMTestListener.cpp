// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMTestListener.h"

#include "Algo/Count.h"
#include "Components/InputComponent.h"
#include "GameFramework/PlayerInput.h"
#include "QMVersion.h"

UQMTestListener* UQMTestListener::Create(UQMInventoryComponent& Inventory)
{
	// The inventory keeps no strong reference to its listeners, so the listener lives inside the inventory's owner.
	UQMTestListener* Listener = NewObject<UQMTestListener>(Inventory.GetOwner());
	Listener->AddToRoot();
	Inventory.OnInventoryChanged.AddDynamic(Listener, &UQMTestListener::HandleChanged);
	Inventory.OnItemAdded.AddDynamic(Listener, &UQMTestListener::HandleAdded);
	Inventory.OnItemRemoved.AddDynamic(Listener, &UQMTestListener::HandleRemoved);
	Inventory.OnItemEquipped.AddDynamic(Listener, &UQMTestListener::HandleEquipped);
	Inventory.OnItemUnequipped.AddDynamic(Listener, &UQMTestListener::HandleUnequipped);
	Inventory.OnItemUsed.AddDynamic(Listener, &UQMTestListener::HandleUsed);
	Inventory.OnItemBroken.AddDynamic(Listener, &UQMTestListener::HandleBroken);
	Inventory.OnItemSpoiled.AddDynamic(Listener, &UQMTestListener::HandleSpoiled);
	Inventory.OnItemReceived.AddDynamic(Listener, &UQMTestListener::HandleReceived);
	Inventory.OnOpenStateChanged.AddDynamic(Listener, &UQMTestListener::HandleOpenState);
	Inventory.OnStatEffect.AddDynamic(Listener, &UQMTestListener::HandleStatEffect);
	Inventory.OnRequestCompleted.AddDynamic(Listener, &UQMTestListener::HandleRequest);
	return Listener;
}

void UQMTestListener::Reset()
{
	ChangedCount = EquippedCount = UnequippedCount = UsedCount = BrokenCount = SpoiledCount = OpenStateCount = RequestCount = 0;
	AddedUnits = RemovedUnits = ReceivedUnits = 0;
	StatAmount = 0.f;
	LastSlot = FGameplayTag();
	LastResult = FQMOperationResult();
}

void AQMTestController::SendKey(const FKey& Key, EInputEvent Event)
{
#if QM_UE_AT_LEAST(5, 6)
	InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, Event, Event == IE_Pressed ? 1.f : 0.f, false, 0));
#else
	InputKey(FInputKeyParams(Key, Event, Event == IE_Pressed ? 1.0 : 0.0));
#endif
	ProcessPlayerInput(0.02f, false);
}

int32 AQMTestController::CountListeners(const FKey& Key)
{
	TArray<UInputComponent*> Stack;
	BuildInputStack(Stack);
	return Algo::CountIf(Stack, [&Key](const UInputComponent* Component)
	{
		return Component->KeyBindings.ContainsByPredicate([&Key](const FInputKeyBinding& Binding) { return Binding.Chord.Key == Key; });
	});
}
