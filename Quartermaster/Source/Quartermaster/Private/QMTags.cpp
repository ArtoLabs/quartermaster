// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMTags.h"

namespace QMTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Container, "Quartermaster.Container", "Named compartments of an inventory.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Container_Main, "Quartermaster.Container.Main", "General storage. Every inventory has one by default.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Container_Equipment, "Quartermaster.Container.Equipment", "Worn and wielded items.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Container_Hotbar, "Quartermaster.Container.Hotbar", "Items that physically sit on the hotbar.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Container_Wallet, "Quartermaster.Container.Wallet", "Currencies.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Container_KeyRing, "Quartermaster.Container.KeyRing", "Keys.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Container_Overflow, "Quartermaster.Container.Overflow", "Holding area for items that no longer fit.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Container_Buyback, "Quartermaster.Container.Buyback", "Items recently sold to a vendor.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Container_Contents, "Quartermaster.Container.Contents", "The inside of a bag or other container item.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Container_Sockets, "Quartermaster.Container.Sockets", "Gems and attachments mounted on an item.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Slot, "Quartermaster.Slot", "Equipment slots.");
	UE_DEFINE_GAMEPLAY_TAG(Slot_Head, "Quartermaster.Slot.Head");
	UE_DEFINE_GAMEPLAY_TAG(Slot_Neck, "Quartermaster.Slot.Neck");
	UE_DEFINE_GAMEPLAY_TAG(Slot_Chest, "Quartermaster.Slot.Chest");
	UE_DEFINE_GAMEPLAY_TAG(Slot_Back, "Quartermaster.Slot.Back");
	UE_DEFINE_GAMEPLAY_TAG(Slot_Hands, "Quartermaster.Slot.Hands");
	UE_DEFINE_GAMEPLAY_TAG(Slot_Waist, "Quartermaster.Slot.Waist");
	UE_DEFINE_GAMEPLAY_TAG(Slot_Legs, "Quartermaster.Slot.Legs");
	UE_DEFINE_GAMEPLAY_TAG(Slot_Feet, "Quartermaster.Slot.Feet");
	UE_DEFINE_GAMEPLAY_TAG(Slot_Ring, "Quartermaster.Slot.Ring");
	UE_DEFINE_GAMEPLAY_TAG(Slot_MainHand, "Quartermaster.Slot.MainHand");
	UE_DEFINE_GAMEPLAY_TAG(Slot_OffHand, "Quartermaster.Slot.OffHand");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Category, "Quartermaster.Category", "Item categories.");
	UE_DEFINE_GAMEPLAY_TAG(Category_Weapon, "Quartermaster.Category.Weapon");
	UE_DEFINE_GAMEPLAY_TAG(Category_Armor, "Quartermaster.Category.Armor");
	UE_DEFINE_GAMEPLAY_TAG(Category_Consumable, "Quartermaster.Category.Consumable");
	UE_DEFINE_GAMEPLAY_TAG(Category_Material, "Quartermaster.Category.Material");
	UE_DEFINE_GAMEPLAY_TAG(Category_Tool, "Quartermaster.Category.Tool");
	UE_DEFINE_GAMEPLAY_TAG(Category_Ammo, "Quartermaster.Category.Ammo");
	UE_DEFINE_GAMEPLAY_TAG(Category_Container, "Quartermaster.Category.Container");
	UE_DEFINE_GAMEPLAY_TAG(Category_Gem, "Quartermaster.Category.Gem");
	UE_DEFINE_GAMEPLAY_TAG(Category_Book, "Quartermaster.Category.Book");
	UE_DEFINE_GAMEPLAY_TAG(Category_Key, "Quartermaster.Category.Key");
	UE_DEFINE_GAMEPLAY_TAG(Category_Quest, "Quartermaster.Category.Quest");
	UE_DEFINE_GAMEPLAY_TAG(Category_Currency, "Quartermaster.Category.Currency");
	UE_DEFINE_GAMEPLAY_TAG(Category_Misc, "Quartermaster.Category.Misc");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Rarity, "Quartermaster.Rarity", "Item rarities.");
	UE_DEFINE_GAMEPLAY_TAG(Rarity_Common, "Quartermaster.Rarity.Common");
	UE_DEFINE_GAMEPLAY_TAG(Rarity_Uncommon, "Quartermaster.Rarity.Uncommon");
	UE_DEFINE_GAMEPLAY_TAG(Rarity_Rare, "Quartermaster.Rarity.Rare");
	UE_DEFINE_GAMEPLAY_TAG(Rarity_Epic, "Quartermaster.Rarity.Epic");
	UE_DEFINE_GAMEPLAY_TAG(Rarity_Legendary, "Quartermaster.Rarity.Legendary");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat, "Quartermaster.Stat", "Item stats.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_Durability, "Quartermaster.Stat.Durability", "Remaining durability of an item instance.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_MaxDurability, "Quartermaster.Stat.MaxDurability", "Maximum durability of an item instance.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_Charges, "Quartermaster.Stat.Charges", "Remaining charges of an item instance.");
	UE_DEFINE_GAMEPLAY_TAG(Stat_Attack, "Quartermaster.Stat.Attack");
	UE_DEFINE_GAMEPLAY_TAG(Stat_Armor, "Quartermaster.Stat.Armor");
	UE_DEFINE_GAMEPLAY_TAG(Stat_Health, "Quartermaster.Stat.Health");
	UE_DEFINE_GAMEPLAY_TAG(Stat_Stamina, "Quartermaster.Stat.Stamina");
	UE_DEFINE_GAMEPLAY_TAG(Stat_Mana, "Quartermaster.Stat.Mana");
	UE_DEFINE_GAMEPLAY_TAG(Stat_MoveSpeed, "Quartermaster.Stat.MoveSpeed");
	UE_DEFINE_GAMEPLAY_TAG(Stat_CritChance, "Quartermaster.Stat.CritChance");
	UE_DEFINE_GAMEPLAY_TAG(Stat_Luck, "Quartermaster.Stat.Luck");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Station, "Quartermaster.Station", "Crafting stations.");
	UE_DEFINE_GAMEPLAY_TAG(Station_Workbench, "Quartermaster.Station.Workbench");
	UE_DEFINE_GAMEPLAY_TAG(Station_Forge, "Quartermaster.Station.Forge");
	UE_DEFINE_GAMEPLAY_TAG(Station_Campfire, "Quartermaster.Station.Campfire");
	UE_DEFINE_GAMEPLAY_TAG(Station_Alchemy, "Quartermaster.Station.Alchemy");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown, "Quartermaster.Cooldown", "Shared cooldown groups.");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Potion, "Quartermaster.Cooldown.Potion");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Food, "Quartermaster.Cooldown.Food");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Lock, "Quartermaster.Lock", "Locks that keys can open.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Lock_Chest, "Quartermaster.Lock.Chest", "Generic chest lock.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_InfiniteStock, "Quartermaster.State.InfiniteStock", "Vendor stock that never runs out.");
}
