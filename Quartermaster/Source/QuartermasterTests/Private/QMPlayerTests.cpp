// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Equipment/QMEquipmentVisualsComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "QMSettings.h"
#include "QMStatics.h"
#include "QMTestWorld.h"
#include "World/QMInteractorComponent.h"
#include "World/QMWorldItem.h"

QM_TEST(FQMEquipmentVisualsTest, "Player.EquipmentVisuals")
{
	FQMTestWorld World(*this);
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	USkeletalMesh* Body = LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube"));
	const FName Bone = Body->GetRefSkeleton().GetBoneName(0);
	const auto MakeEquipment = [&World](const TCHAR* Name, const FGameplayTag& Slot, const TFunction<void(UQMFragment_Equippable&)>& Configure)
	{
		return World.MakeItem(Name, 1, [&](UQMItemDefinition& Item)
		{
			UQMFragment_Equippable& Equippable = FQMTestWorld::AddFragment<UQMFragment_Equippable>(Item);
			Equippable.Slots.AddTag(Slot);
			Configure(Equippable);
		});
	};
	UQMItemDefinition* Hat = MakeEquipment(TEXT("Hat"), QMTags::Slot_Head, [Cube, Bone](UQMFragment_Equippable& Equippable)
	{
		Equippable.EquippedMesh = Cube;
		Equippable.AttachSocket = Bone;
		Equippable.AttachTransform.SetScale3D(FVector(0.2));
	});
	UQMItemDefinition* Axe = MakeEquipment(TEXT("Axe"), QMTags::Slot_MainHand, [](UQMFragment_Equippable& Equippable) { Equippable.EquippedActorClass = AQMTestWeapon::StaticClass(); });
	UQMItemDefinition* Shirt = MakeEquipment(TEXT("Shirt"), QMTags::Slot_Chest, [Body](UQMFragment_Equippable& Equippable) { Equippable.EquippedMesh = Body; });
	UQMItemDefinition* Belt = MakeEquipment(TEXT("Belt"), QMTags::Slot_Waist, [Cube](UQMFragment_Equippable& Equippable) { Equippable.EquippedMesh = Cube; });

	UQMInventoryComponent* Player = World.SpawnPlayer();
	ACharacter* Character = CastChecked<ACharacter>(Player->GetOwner());
	Character->GetMesh()->SetSkeletalMeshAsset(Body);
	World.Advance(0.1f);
	UQMEquipmentVisualsComponent* Visuals = Character->FindComponentByClass<UQMEquipmentVisualsComponent>();
	if (!TestNotNull(TEXT("Added automatically"), Visuals))
	{
		return false;
	}

	Player->AddItem(Hat, 1);
	Player->EquipItem(FQMTestWorld::FindId(*Player, Hat));
	const FGuid HatId = FQMTestWorld::FindId(*Player, Hat);
	const USceneComponent* HatMesh = Visuals->GetVisual(HatId);
	TestTrue(TEXT("The hat is on the character"), HatMesh && HatMesh->GetAttachParent() == Character->GetMesh() && HatMesh->GetAttachSocketName() == Bone);
	TestTrue(TEXT("With its own transform"), HatMesh && HatMesh->GetRelativeScale3D().Equals(FVector(0.2)));

	Player->AddItem(Axe, 1);
	Player->EquipItem(FQMTestWorld::FindId(*Player, Axe));
	AQMTestWeapon* Weapon = Cast<AQMTestWeapon>(Visuals->GetEquippedActor(QMTags::Slot_MainHand));
	TestTrue(TEXT("The axe is an actor that knows its item"), Weapon && Weapon->ItemId == FQMTestWorld::FindId(*Player, Axe) && Weapon->Slot == QMTags::Slot_MainHand && Weapon->GetAttachParentActor() == Character);

	Player->AddItem(Shirt, 1);
	Player->EquipItem(FQMTestWorld::FindId(*Player, Shirt));
	const USkeletalMeshComponent* ShirtMesh = Cast<USkeletalMeshComponent>(Visuals->GetVisual(FQMTestWorld::FindId(*Player, Shirt)));
	TestTrue(TEXT("Clothing moves with the body"), ShirtMesh && ShirtMesh->LeaderPoseComponent == Character->GetMesh());

	Player->AddItem(Belt, 1);
	Player->EquipItem(FQMTestWorld::FindId(*Player, Belt));
	TestTrue(TEXT("A character without a hip wears the belt, but does not show it"), Player->IsEquipped(FQMTestWorld::FindId(*Player, Belt)) && !Visuals->GetVisual(FQMTestWorld::FindId(*Player, Belt)));

	Visuals->SetEquipmentHidden(true);
	TestTrue(TEXT("Hidden"), Weapon && Weapon->IsHidden() && HatMesh && HatMesh->bHiddenInGame);
	Visuals->SetEquipmentHidden(false);
	TestTrue(TEXT("Visible again"), Weapon && !Weapon->IsHidden() && HatMesh && !HatMesh->bHiddenInGame);

	Player->UnequipItem(HatId);
	TestNull(TEXT("The hat is gone"), Visuals->GetVisual(HatId));
	Player->DropItem(FQMTestWorld::FindId(*Player, Axe));
	TestTrue(TEXT("The axe was told and removed"), Weapon && Weapon->UnequippedCount == 1 && Weapon->IsActorBeingDestroyed());
	TestNull(TEXT("Nothing in the hand"), Visuals->GetEquippedActor(QMTags::Slot_MainHand));
	return true;
}

QM_TEST(FQMKeyTest, "Player.Keys")
{
	FQMTestWorld World(*this);
	World.SpawnFloor();
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	const auto MakeFood = [Cube](UQMItemDefinition& Item)
	{
		Item.WorldMesh = Cube;
		FQMTestWorld::AddFragment<UQMFragment_Usable>(Item);
	};
	UQMItemDefinition* Apple = World.MakeItem(TEXT("Apple"), 10, MakeFood);
	UQMItemDefinition* Bread = World.MakeItem(TEXT("Bread"), 10, MakeFood);
	UQMInventoryComponent* Player = World.SpawnPlayer(FVector(0.0, 0.0, 100.0));
	AQMTestController* Controller = CastChecked<AQMTestController>(Player->GetPlayerController());
	Controller->InitInputSystem();
	World.Advance(0.2f);

	UQMInteractorComponent* Interactor = Player->GetOwner()->FindComponentByClass<UQMInteractorComponent>();
	const FKey InteractKey = UQMSettings::Get().InteractKey.Key;
	if (!TestNotNull(TEXT("Set up automatically"), Interactor))
	{
		return false;
	}
	TestEqual(TEXT("Every key counts once"), Controller->CountListeners(InteractKey), 1);
	const auto Send = [Controller](const FKey& Key, EInputEvent Event) { Controller->SendKey(Key, Event); };

	// Looking at something and pressing the key.
	AQMWorldItem* Ground = Cast<AQMWorldItem>(UQMStatics::SpawnItem(&World.GetWorld(), UQMStatics::MakeItem(Apple, 3), FVector(150.0, 0.0, 0.0)));
	World.Advance(1.5f);
	FQMInteractionInfo Info;
	TestTrue(TEXT("The apples are the target"), Interactor->GetTarget() == Ground && Interactor->GetTargetInfo(Info) && Info.Item == Apple && Info.Quantity == 3);
	Send(InteractKey, IE_Pressed);
	Send(InteractKey, IE_Released);
	TestEqual(TEXT("Picked up"), Player->CountItem(Apple), 3);
	World.Advance(0.2f);
	TestNull(TEXT("Nothing left to interact with"), Interactor->GetTarget());

	// Some things take a moment.
	Ground = Cast<AQMWorldItem>(UQMStatics::SpawnItem(&World.GetWorld(), UQMStatics::MakeItem(Apple, 2), FVector(150.0, 0.0, 0.0)));
	Ground->HoldDuration = 0.5f;
	World.Advance(1.5f);
	Send(InteractKey, IE_Pressed);
	World.Advance(0.3f);
	TestNearlyEqual(TEXT("Progress"), Interactor->GetHoldProgress(), 0.6f, 0.15f);
	Send(InteractKey, IE_Released);
	World.Advance(0.5f);
	TestEqual(TEXT("Released too early"), Player->CountItem(Apple), 3);
	Send(InteractKey, IE_Pressed);
	World.Advance(0.7f);
	Send(InteractKey, IE_Released);
	TestEqual(TEXT("Held long enough"), Player->CountItem(Apple), 5);

	// Quick slots.
	const FGuid AppleId = FQMTestWorld::FindId(*Player, Apple);
	Player->AssignQuickSlot(0, AppleId);
	Send(EKeys::One, IE_Pressed);
	Send(EKeys::One, IE_Released);
	TestEqual(TEXT("Eaten"), Player->CountItem(Apple), 4);
	Interactor->SetPaused(true);
	Send(EKeys::One, IE_Pressed);
	Send(EKeys::One, IE_Released);
	TestEqual(TEXT("Not while a menu is open"), Player->CountItem(Apple), 4);
	Interactor->SetPaused(false);

	// Gamepads do not have a key for every slot. The player selects one first.
	const auto Press = [&Send](const FKey& Key)
	{
		Send(Key, IE_Pressed);
		Send(Key, IE_Released);
	};
	Player->AddItem(Bread, 3);
	Player->AssignQuickSlot(3, FQMTestWorld::FindId(*Player, Bread));
	Press(EKeys::Gamepad_DPad_Up);
	TestTrue(TEXT("The first press only selects"), Interactor->GetSelectedQuickSlot() == 0 && Player->CountItem(Apple) == 4);
	Press(EKeys::Gamepad_DPad_Up);
	TestEqual(TEXT("Eaten with a gamepad"), Player->CountItem(Apple), 3);
	Press(EKeys::Gamepad_DPad_Right);
	TestEqual(TEXT("Empty slots are skipped"), Interactor->GetSelectedQuickSlot(), 3);
	Press(EKeys::Gamepad_DPad_Up);
	TestTrue(TEXT("The other item is used"), Player->CountItem(Bread) == 2 && Player->CountItem(Apple) == 3);
	Press(EKeys::Gamepad_DPad_Right);
	TestEqual(TEXT("Continues at the other end"), Interactor->GetSelectedQuickSlot(), 0);
	Press(EKeys::Gamepad_DPad_Left);
	TestEqual(TEXT("And back"), Interactor->GetSelectedQuickSlot(), 3);

	// Without a player there is nothing to control.
	Controller->UnPossess();
	World.Advance(0.2f);
	TestEqual(TEXT("The keys are released"), Controller->CountListeners(InteractKey), 0);
	return true;
}
