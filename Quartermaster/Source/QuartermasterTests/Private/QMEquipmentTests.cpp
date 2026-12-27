// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/QMItemCondition.h"
#include "Items/QMItemSet.h"
#include "QMTestWorld.h"

namespace
{
	UQMItemDefinition* MakeEquipment(FQMTestWorld& World, const TCHAR* Name, const FGameplayTag& Slot, float Attack = 0.f, const TFunction<void(UQMItemDefinition&, UQMFragment_Equippable&)>& Configure = nullptr)
	{
		return World.MakeItem(Name, 1, [&](UQMItemDefinition& Item)
		{
			UQMFragment_Equippable& Equippable = FQMTestWorld::AddFragment<UQMFragment_Equippable>(Item);
			Equippable.Slots.AddTag(Slot);
			if (Attack != 0.f)
			{
				FQMStatModifier& Modifier = FQMTestWorld::AddFragment<UQMFragment_Stats>(Item).Modifiers.AddDefaulted_GetRef();
				Modifier.Stat = QMTags::Stat_Attack;
				Modifier.Value = Attack;
			}
			if (Configure)
			{
				Configure(Item, Equippable);
			}
		});
	}
}

QM_TEST(FQMEquippingTest, "Equipment.Equipping")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Sword = MakeEquipment(World, TEXT("Sword"), QMTags::Slot_MainHand, 10.f);
	UQMItemDefinition* Axe = MakeEquipment(World, TEXT("Axe"), QMTags::Slot_MainHand, 14.f);
	UQMItemDefinition* Shield = MakeEquipment(World, TEXT("Shield"), QMTags::Slot_OffHand);
	UQMItemDefinition* Greatsword = MakeEquipment(World, TEXT("Greatsword"), QMTags::Slot_MainHand, 25.f, [](UQMItemDefinition&, UQMFragment_Equippable& Equippable)
	{
		Equippable.BlockedSlots.AddTag(QMTags::Slot_OffHand);
	});
	UQMItemDefinition* Ring = MakeEquipment(World, TEXT("Ring"), QMTags::Slot_Ring, 1.f);
	UQMItemDefinition* Rock = World.MakeItem(TEXT("Rock"));
	UQMInventoryComponent* Player = World.SpawnPlayer();
	UQMTestListener* Events = UQMTestListener::Create(*Player);
	for (UQMItemDefinition* Item : { Sword, Axe, Shield, Greatsword })
	{
		Player->AddItem(Item, 1);
	}
	Player->AddItem(Ring, 3);
	const auto Id = [Player](const UQMItemDefinition* Item) { return FQMTestWorld::FindId(*Player, Item); };

	World.Expect(TEXT("Sword"), Player->EquipItem(Id(Sword)), EQMResult::Success);
	TestTrue(TEXT("The event names the slot"), Events->EquippedCount == 1 && Events->LastSlot == QMTags::Slot_MainHand);
	World.Expect(TEXT("Shield"), Player->EquipItem(Id(Shield)), EQMResult::Success);
	World.Expect(TEXT("Axe instead of the sword"), Player->EquipItem(Id(Axe)), EQMResult::Success);
	TestFalse(TEXT("The sword is back in the backpack"), Player->IsEquipped(Id(Sword)));
	TestEqual(TEXT("Attack"), Player->GetModifiedStat(QMTags::Stat_Attack, 5.f), 19.f);

	// A two-handed weapon needs both hands.
	World.Expect(TEXT("Two-handed"), Player->EquipItem(Id(Greatsword)), EQMResult::Success);
	TestTrue(TEXT("Both hands were freed"), !Player->IsEquipped(Id(Shield)) && !Player->IsEquipped(Id(Axe)));
	World.Expect(TEXT("Shield again"), Player->EquipItem(Id(Shield)), EQMResult::Success);
	TestFalse(TEXT("The two-handed weapon was put away"), Player->IsEquipped(Id(Greatsword)));
	World.Verify(*Player, TEXT("After switching weapons:"));

	// Two ring slots, and the third ring replaces one of the others.
	TArray<FGuid> Rings;
	for (const FQMInventoryEntry& Entry : Player->FindItems(FQMItemQuery::ForItem(Ring)))
	{
		Rings.Add(Entry.Item.Id);
		World.Expect(TEXT("Ring"), Player->EquipItem(Entry.Item.Id), EQMResult::Success);
	}
	TestEqual(TEXT("Rings worn"), Player->GetEquippedItems().FilterByPredicate([Ring](const FQMInventoryEntry& Entry) { return Entry.Item.Definition == Ring; }).Num(), 2);

	World.Expect(TEXT("Unequipping"), Player->UnequipItem(Id(Shield)), EQMResult::Success);
	World.Expect(TEXT("Unequipping what is not worn"), Player->UnequipItem(Id(Sword)), EQMResult::NothingToDo);
	Player->AddItem(Rock, 1);
	World.Expect(TEXT("Something that cannot be worn"), Player->EquipItem(Id(Rock)), EQMResult::NotAccepted);
	World.Expect(TEXT("Into the wrong slot"), Player->MoveItem(Id(Sword), Player, FQMTestWorld::Slot(QMTags::Container_Equipment, 0)), EQMResult::NotAccepted);

	// Straight out of a chest.
	UQMInventoryComponent* Chest = World.SpawnStorage(5);
	Chest->AddItem(Axe, 1);
	const int32 MainHand = Player->FindContainer(FQMContainerId(QMTags::Container_Equipment))->NamedSlots.IndexOfByPredicate([](const FQMSlotDefinition& Slot) { return Slot.SlotTag == QMTags::Slot_MainHand; });
	World.Expect(TEXT("From a chest into the hand"), Chest->MoveItem(FQMTestWorld::FindId(*Chest, Axe), Player, FQMTestWorld::Slot(QMTags::Container_Equipment, MainHand)), EQMResult::Success);

	Player->ClearInventory();
	TestEqual(TEXT("Every equipped item was reported when it went away"), Events->EquippedCount, Events->UnequippedCount);
	World.Verify(*Player);
	return true;
}

QM_TEST(FQMStatsTest, "Equipment.Stats")
{
	FQMTestWorld World(*this);
	UQMItemSet* Set = NewObject<UQMItemSet>();
	Set->AddToRoot();
	FQMSetBonus& Bonus = Set->Bonuses.AddDefaulted_GetRef();
	Bonus.RequiredPieces = 2;
	Bonus.GrantedTags.AddTag(QMTags::Lock_Chest);
	FQMStatModifier& SetModifier = Bonus.Modifiers.AddDefaulted_GetRef();
	SetModifier.Stat = QMTags::Stat_Armor;
	SetModifier.Operation = EQMModifierOp::Percent;
	SetModifier.Value = 0.5f;

	const auto MakePiece = [&World, Set](const TCHAR* Name, const FGameplayTag& Slot)
	{
		return MakeEquipment(World, Name, Slot, 0.f, [Set](UQMItemDefinition& Item, UQMFragment_Equippable&)
		{
			UQMFragment_Stats& Stats = FQMTestWorld::AddFragment<UQMFragment_Stats>(Item);
			FQMStatModifier& Modifier = Stats.Modifiers.AddDefaulted_GetRef();
			Modifier.Stat = QMTags::Stat_Armor;
			Modifier.Value = 10.f;
			Stats.GrowthPerLevel = 0.1f;
			FQMTestWorld::AddFragment<UQMFragment_SetPiece>(Item).Set = Set;
			FQMTestWorld::AddFragment<UQMFragment_Durability>(Item).MaxDurability = 20.f;
		});
	};
	UQMItemDefinition* Helmet = MakePiece(TEXT("Helmet"), QMTags::Slot_Head);
	UQMItemDefinition* Boots = MakePiece(TEXT("Boots"), QMTags::Slot_Feet);
	UQMInventoryComponent* Player = World.SpawnPlayer();
	FRandomStream Random(1);
	Player->AddItemInstance(Helmet->CreateInstance(1, 5, Random));
	Player->AddItem(Boots, 1);
	const FGuid HelmetId = FQMTestWorld::FindId(*Player, Helmet);
	const FGuid BootsId = FQMTestWorld::FindId(*Player, Boots);

	Player->EquipItem(HelmetId);
	TestEqual(TEXT("Grows with the level"), Player->GetModifiedStat(QMTags::Stat_Armor), 15.f);
	TestEqual(TEXT("Pieces"), Player->CountSetPieces(Set), 1);
	Player->EquipItem(BootsId);
	TestEqual(TEXT("Set bonus"), Player->GetModifiedStat(QMTags::Stat_Armor), 37.5f);
	TestTrue(TEXT("Tags of the set"), Player->GetEquipmentTags().HasTag(QMTags::Lock_Chest));

	Player->ModifyDurability(BootsId, -100.f);
	TestTrue(TEXT("Broken"), Player->FindEntry(BootsId)->Item.IsBroken());
	TestEqual(TEXT("Broken items grant nothing"), Player->GetModifiedStat(QMTags::Stat_Armor), 15.f);
	TestFalse(TEXT("And they do not count for the set"), Player->GetEquipmentTags().HasTag(QMTags::Lock_Chest));
	Player->ModifyDurability(BootsId, 5.f);
	TestEqual(TEXT("Repaired"), Player->GetModifiedStat(QMTags::Stat_Armor), 37.5f);
	Set->RemoveFromRoot();
	return true;
}

QM_TEST(FQMRequirementTest, "Equipment.Requirements")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* License = World.MakeItem(TEXT("License"));
	UQMItemDefinition* Crown = MakeEquipment(World, TEXT("Crown"), QMTags::Slot_Head, 0.f, [License](UQMItemDefinition& Item, UQMFragment_Equippable& Equippable)
	{
		UQMCondition_HasItem* Condition = NewObject<UQMCondition_HasItem>(&Equippable);
		Condition->Item = License;
		Equippable.Requirements.Add(Condition);
		Item.Binding = EQMBindRule::OnEquip;
	});
	UQMInventoryComponent* Player = World.SpawnPlayer();
	UQMInventoryComponent* Chest = World.SpawnStorage(5);
	Player->AddItem(Crown, 1);
	const FGuid CrownId = FQMTestWorld::FindId(*Player, Crown);
	const FQMOperationResult Refused = Player->EquipItem(CrownId);
	World.Expect(TEXT("Without a license"), Refused, EQMResult::RequirementsNotMet);
	TestFalse(TEXT("The player is told why"), Refused.Detail.IsEmpty());
	Player->AddItem(License, 1);
	World.Expect(TEXT("With a license"), Player->EquipItem(CrownId), EQMResult::Success);
	TestEqual(TEXT("Bound to the player"), Player->FindEntry(CrownId)->Item.State.BoundTo, Player->GetPlayerIdentity());
	Player->UnequipItem(CrownId);
	World.Expect(TEXT("Bound items can be stored"), Player->TransferItem(CrownId, Chest), EQMResult::Success);
	World.Expect(TEXT("And taken back by their owner"), Chest->TransferItem(CrownId, Player), EQMResult::Success);
	Player->TransferItem(CrownId, Chest);
	Chest->ModifyItemState(CrownId, [](FQMItemState& State) { State.BoundTo = TEXT("SomebodyElse"); });
	World.Expect(TEXT("But not by anybody else"), Chest->TransferItem(CrownId, Player), EQMResult::NotAccepted);
	return true;
}

QM_TEST(FQMEncumbranceTest, "Equipment.Encumbrance")
{
	FQMTestWorld World(*this);
	UQMItemDefinition* Rock = World.MakeItem(TEXT("Rock"), 100, [](UQMItemDefinition& Item) { Item.Weight = 1.f; });
	FQMInventoryLayout Layout = FQMInventoryLayout::MakePlayerDefault(20);
	Layout.MaxCarryWeight = 50.f;
	Layout.bAllowOverweight = true;
	Layout.EncumbranceLevels.AddDefaulted_GetRef().SpeedMultiplier = 0.5f;
	UQMInventoryComponent* Player = World.SpawnPlayer(FVector::ZeroVector, &Layout);
	const UCharacterMovementComponent* Movement = CastChecked<ACharacter>(Player->GetOwner())->GetCharacterMovement();
	const float Speed = Movement->MaxWalkSpeed;
	World.Expect(TEXT("Overweight is allowed"), Player->AddItem(Rock, 80), EQMResult::Success, 80);
	TestEqual(TEXT("Slowed down"), Movement->MaxWalkSpeed, Speed * 0.5f);
	Player->ConsumeItem(Rock, 40);
	TestEqual(TEXT("Back to normal"), Movement->MaxWalkSpeed, Speed);
	return true;
}
