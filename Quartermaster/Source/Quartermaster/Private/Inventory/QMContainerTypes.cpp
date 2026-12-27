// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Inventory/QMContainerTypes.h"

#include "Inventory/QMContainerRule.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

FQMContainerConfig FQMContainerConfig::MakeSlots(const FGameplayTag& InTag, const FText& InName, int32 InSlotCount)
{
	FQMContainerConfig Config;
	Config.Tag = InTag;
	Config.DisplayName = InName;
	Config.Layout = EQMContainerLayout::Slots;
	Config.SlotCount = InSlotCount;
	return Config;
}

FQMContainerConfig FQMContainerConfig::MakeGrid(const FGameplayTag& InTag, const FText& InName, int32 InColumns, int32 InRows)
{
	FQMContainerConfig Config;
	Config.Tag = InTag;
	Config.DisplayName = InName;
	Config.Layout = EQMContainerLayout::Grid;
	Config.Columns = InColumns;
	Config.Rows = InRows;
	return Config;
}

FQMContainerConfig FQMContainerConfig::MakeList(const FGameplayTag& InTag, const FText& InName, int32 MaxEntries)
{
	FQMContainerConfig Config;
	Config.Tag = InTag;
	Config.DisplayName = InName;
	Config.Layout = EQMContainerLayout::List;
	Config.SlotCount = MaxEntries;
	return Config;
}

const FQMContainerConfig* FQMInventoryLayout::FindContainer(const FGameplayTag& Tag) const
{
	return Containers.FindByPredicate([&Tag](const FQMContainerConfig& Config) { return Config.Tag == Tag; });
}

FQMContainerConfig* FQMInventoryLayout::FindContainer(const FGameplayTag& Tag)
{
	return Containers.FindByPredicate([&Tag](const FQMContainerConfig& Config) { return Config.Tag == Tag; });
}

FQMInventoryLayout FQMInventoryLayout::MakePlayerDefault(int32 MainSlots)
{
	FQMInventoryLayout Layout;

	FQMContainerConfig& Equipment = Layout.Containers.Add_GetRef(FQMContainerConfig::MakeSlots(QMTags::Container_Equipment, LOCTEXT("ContainerEquipment", "Equipment"), 0));
	Equipment.bIsEquipment = true;
	Equipment.bExcludeFromBulkActions = true;
	Equipment.AutoPlacePriority = -1;

	const auto AddSlot = [&Equipment](const FGameplayTag& Tag, const FText& Name, const TCHAR* Icon, FName Socket)
	{
		FQMSlotDefinition& Slot = Equipment.NamedSlots.AddDefaulted_GetRef();
		Slot.SlotTag = Tag;
		Slot.DisplayName = Name;
		Slot.AttachSocket = Socket;
		Slot.EmptyIcon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(FString::Printf(TEXT("/Quartermaster/UI/Slots/T_QM_Slot_%s.T_QM_Slot_%s"), Icon, Icon)));
	};
	// The socket names are bones of the UE5 mannequin. Characters with other skeletons define their own slots in a profile.
	AddSlot(QMTags::Slot_Head, LOCTEXT("SlotHead", "Head"), TEXT("Head"), TEXT("head"));
	AddSlot(QMTags::Slot_Neck, LOCTEXT("SlotNeck", "Neck"), TEXT("Neck"), TEXT("neck_02"));
	AddSlot(QMTags::Slot_Chest, LOCTEXT("SlotChest", "Chest"), TEXT("Chest"), TEXT("spine_04"));
	AddSlot(QMTags::Slot_Back, LOCTEXT("SlotBack", "Back"), TEXT("Back"), TEXT("spine_05"));
	AddSlot(QMTags::Slot_Hands, LOCTEXT("SlotHands", "Hands"), TEXT("Hands"), TEXT("hand_r"));
	AddSlot(QMTags::Slot_Waist, LOCTEXT("SlotWaist", "Waist"), TEXT("Waist"), TEXT("pelvis"));
	AddSlot(QMTags::Slot_Legs, LOCTEXT("SlotLegs", "Legs"), TEXT("Legs"), TEXT("pelvis"));
	AddSlot(QMTags::Slot_Feet, LOCTEXT("SlotFeet", "Feet"), TEXT("Feet"), TEXT("foot_r"));
	AddSlot(QMTags::Slot_Ring, LOCTEXT("SlotRing", "Ring"), TEXT("Ring"), NAME_None);
	AddSlot(QMTags::Slot_Ring, LOCTEXT("SlotRing", "Ring"), TEXT("Ring"), NAME_None);
	AddSlot(QMTags::Slot_MainHand, LOCTEXT("SlotMainHand", "Main Hand"), TEXT("MainHand"), TEXT("hand_r"));
	AddSlot(QMTags::Slot_OffHand, LOCTEXT("SlotOffHand", "Off Hand"), TEXT("OffHand"), TEXT("hand_l"));
	Equipment.SlotCount = Equipment.NamedSlots.Num();

	Layout.Containers.Add(FQMContainerConfig::MakeSlots(QMTags::Container_Main, LOCTEXT("ContainerBackpack", "Backpack"), MainSlots));

	FQMContainerConfig& Wallet = Layout.Containers.Add_GetRef(FQMContainerConfig::MakeList(QMTags::Container_Wallet, LOCTEXT("ContainerWallet", "Wallet")));
	Wallet.Accepts = FGameplayTagQuery::MakeQuery_MatchAnyTags(FGameplayTagContainer(QMTags::Category_Currency));
	Wallet.AutoPlacePriority = 10;
	Wallet.StackSizeOverride = MAX_int32;
	Wallet.WeightMultiplier = 0.f;
	Wallet.bExcludeFromBulkActions = true;

	Layout.QuickSlotCount = 8;
	return Layout;
}

FQMInventoryLayout FQMInventoryLayout::MakeStorageDefault(int32 MainSlots)
{
	FQMInventoryLayout Layout;
	Layout.Containers.Add(FQMContainerConfig::MakeSlots(QMTags::Container_Main, LOCTEXT("ContainerStorage", "Storage"), MainSlots));
	return Layout;
}

#undef LOCTEXT_NAMESPACE
