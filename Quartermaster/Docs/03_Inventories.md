# Inventories

The component **Quartermaster Inventory** gives any actor space for items. This chapter describes how to shape that space.

## Setup

**Setup** decides where the containers come from.

| Setup | Result |
| --- | --- |
| **Automatic** | Pawns, player controllers and player states get a backpack, equipment, a wallet and quick slots. Everything else gets simple storage. |
| **Profile** | The containers of an *Inventory Profile*. Any number of actors can share one. |
| **Custom** | The containers that are listed on the component itself. |

### How much fits in

With the setup *Automatic*, there are two ways to set the capacity:

- **Capacity** is the number of slots.
- **Capacity From Actor Size** calculates it from the size of the actor: a shipping crate holds more than a jewelry box. **Liters Per Slot** controls the ratio. This is what **Add Inventory** uses for actors in a level.

For everything beyond that, use a profile.

### Profiles

Choose *Add > Quartermaster > Inventory Profile* in the Content Browser, add containers, and select the profile in the component. The samples contain six profiles to start from: *Adventurer*, *Grid Adventurer*, *Small Storage*, *Large Storage*, *Grid Storage* and *Larder*.

To change the default for all players or all containers of your project, set **Player Profile** or **Storage Profile** in *Project Settings > Plugins > Quartermaster*. Every component with the setup *Automatic* uses it.

## Containers

An inventory consists of one or more containers. A character might have a backpack, equipment, a wallet and a key ring; a wardrobe might have a rail and a drawer.

Each container has a **Tag** that identifies it, such as `Quartermaster.Container.Main`. Use your own gameplay tags for additional containers. When something is added without naming a container, the one with the highest **Auto Place Priority** that accepts the item is used first. Containers with a negative priority are only used when they are named.

### Layouts

![An inventory with a grid](Images/Grid.jpg)

| Layout | Behavior | Known from |
| --- | --- | --- |
| **Slots** | A number of slots. A stack uses one slot, whatever its size. | Most role-playing games |
| **Grid** | Items cover several cells and can be rotated. Irregular shapes interlock. | Survival and extraction games |
| **List** | One entry per stack. Limited by weight, volume or a number of entries, or not at all. | Large open worlds |

The three can be mixed within one inventory.

### Limits

| Setting | Effect |
| --- | --- |
| **Max Weight, Max Volume** | How much the container holds in total |
| **Weight Multiplier** | Which part of the weight its owner feels. 0 makes the contents weightless |
| **Stack Size Multiplier** | Larger or smaller stacks than elsewhere, for example ten times as large in a warehouse |
| **Stack Size Override** | The same size for everything. 1 forbids stacking |

### Filters and rules

| Setting | Effect |
| --- | --- |
| **Accepts** | A gameplay tag query. Only matching items can be put in |
| **Rejects** | Items with one of these tags are refused |
| **Rules** | More checks. *Limit Per Item Type*, *Access Requires Conditions* and *One Way* are included, and you can add your own |
| **Allow Insert** | Disable it, and players can only take things out |
| **Exclude From Bulk Actions** | *Take all* and *store all* leave this container alone |

Filters look at the tags of an item, and at its category and rarity. The query *any of `Quartermaster.Category.Gem`* makes a gem pouch.

### Named slots

**Named Slots** give the first slots a meaning: a tag, a name, a filter and a symbol. With **Is Equipment** enabled, everything in the container is equipped, see [Equipment and Stats](05_Equipment_and_Stats.md).

### Recipes for containers

| Container | Settings |
| --- | --- |
| Refrigerator | *Decay Rate* 0.25, *Accepts* consumables |
| Bag of holding | *Weight Multiplier* 0 |
| Key ring | *List*, *Accepts* keys, *Auto Place Priority* 10, *Weight Multiplier* 0 |
| Quiver | *Accepts* ammo, *Stack Size Multiplier* 5 |
| Donation box | Rule *One Way*, *Deposit Only* |
| Reward chest | *Allow Insert* off |
| Weapon rack | *Slots* with *Accepts* weapons, *Stack Size Override* 1 |
| Trophy cabinet | Rule *Limit Per Item Type*, 1 stack |

## Weight and encumbrance

**Max Carry Weight** of the layout limits the whole inventory, including equipment and bags. If **Allow Overweight** is enabled, players can carry more, but **Encumbrance Levels** slow them down. A level applies as soon as the carried weight exceeds a fraction of the limit. Its **Speed Multiplier** changes the walking speed of characters, and its name appears on the screen.

Equipment can raise the limit with the fragment *Capacity Bonus*.

## Contents

- **Starting Items** are always there.
- **Starting Loot** rolls a loot table, see [World and Loot](04_World_and_Loot.md). This happens when a player opens the inventory for the first time, so that the luck of this player counts. Disable **Roll Loot When Opened** if the contents have to be there from the beginning, for example for an enemy that wears what the table gives.
- **Loot Level** is the level of both.
- **Refill Time** fills the container again some time after it was emptied.

## Access

These settings decide who may open the inventory of an actor.

| Setting | Effect |
| --- | --- |
| **Can Be Opened** | Players can open it by interacting with the actor |
| **Can Be Opened While Controlled** | Also applies to characters that are controlled by an AI, such as companions and pack animals. Without it, characters can only be opened when nobody controls them, for example after they died |
| **Allow Deposit, Allow Withdraw** | Restrict what players can do with it |
| **Locked, Lock Tag** | It takes a key. An item fits if its fragment *Key* lists the lock, or a parent tag of it. The key is used automatically |
| **Max Users** | How many players can have it open at the same time |
| **Access Distance** | How far away players can be |
| **Access Conditions** | Conditions such as *Has Item* or *Has Gameplay Tags* |

For anything else, such as teams or ownership, derive a Blueprint from the component and override **Check Access**. The inventory of a player can never be opened by others, whatever these settings are. Players exchange items by [trading](06_Crafting_and_Trading.md).

## When the actor is destroyed

**When Owner Destroyed** decides what happens to the contents:

| Choice | Effect |
| --- | --- |
| **Destroy Contents** | Everything is gone |
| **Drop Bag** | One bag that players can open. The default |
| **Drop Items** | Every stack lies on the ground |
| **Keep For Player** | The next character of the player has everything again |

A player who leaves a multiplayer game takes everything along and has it again after coming back.

## When there is no room

Nothing gets lost when an inventory shrinks, for example because the player takes off a backpack. **Overflow Policy** either puts the excess items into a special container from which the player can only take things, or drops them on the ground. The same happens with rewards that are given with **Give Item**.

## Changing an inventory in the game

These functions run on the server:

| Function | Purpose |
| --- | --- |
| **Set Capacity Modifier** | Adds slots, rows or weight. A modifier has a name, so it can be replaced or removed again |
| **Remove Capacity Modifiers** | Removes the modifiers with a name |
| **Set Container** | Adds a container or changes an existing one |
| **Remove Container** | Removes a container |
| **Set Layout** | Replaces everything |

Modifiers are the right choice for upgrades: call **Set Capacity Modifier** with the source `BackpackUpgrade` and 6 more slots, and later with 12.

## Several inventories for one player

For most games, the component belongs on the character. If the inventory should not be tied to a character, for example in a strategy game or if players change characters often, put it on the player controller or the player state instead. The setup is the same, and **Get Player Inventory** finds it in all three places.

An actor can also have more than one inventory component. Interacting with the actor opens the first one. For others, call **Request Open** on the inventory of the player.
