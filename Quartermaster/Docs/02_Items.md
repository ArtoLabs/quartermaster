# Items

An item consists of two things: an asset that is marked, and an item definition that describes what players can do with it.

## Marking assets

Right-click one or several assets in the Content Browser, or actors in the level, and choose **Mark as Inventory Item**. Meshes, skeletal meshes, actor Blueprints, textures and almost every other type of asset can be marked.

For each asset, Quartermaster creates an item definition in the folder that is set in the project settings, by default `/Game/Quartermaster/Items`. It fills in what it can find out:

| Property | Source |
| --- | --- |
| Name | The name of the asset, without prefixes such as `SM_` or `BP_` |
| Icon | Rendered from the mesh or the actor. For textures, the texture itself |
| Weight | The size of the mesh, and the density of its physical material |
| Volume, grid size | The size of the mesh |
| Category | The name: *Iron Sword* becomes a weapon, *Healing Potion* a consumable |
| Equipment slot | The name as well: a helmet goes on the head, a two-handed sword keeps the other hand free |
| World mesh, world actor | The asset itself, so that the item looks the same when it is dropped |

These are suggestions. Correct them in the item definition where they are wrong. Estimating can be switched off in *Project Settings > Plugins > Quartermaster > Marking Assets*.

### What counts as marked

An actor in the world can be picked up if one of these is marked:

1. its Blueprint class, or a parent of it
2. the mesh of its root component
3. one of its other meshes, except for pawns

Whatever is not marked is refused everywhere: it cannot be picked up, stored, bought or found in loot. In C++ and Blueprint, **Is Inventory Item** answers the question for any asset.

A Blueprint that is derived from a marked Blueprint counts as marked too. Mark it as well to make it an item of its own, or disable **Include Child Blueprints** in the item definition of the parent.

Instanced meshes, such as foliage, cannot be picked up, because one actor stands for all of them.

### Removing a mark

**Remove Inventory Item Mark** switches off **Inventory Compatible** in the item definition. All settings are kept. If you mark the asset again, the same definition is used.

### Items without an asset

Not every item needs something in the world. Choose *Add > Quartermaster > Item* in the Content Browser, or **New Item** in the item table. When such an item is dropped, a parcel lies on the ground.

## The item table

*Tools > Quartermaster Items* opens a table with all items of the project.

![The item table](Images/Editor_Items.png)

- **Mark Selected Assets** marks what is selected in the Content Browser. You can also drop assets into the window.
- **Render Icons** renders the icons of the selected items again.
- **Validate** looks for mistakes: missing names, ids that are used twice, equipment without a slot, and more. The same checks run with *Validate Assets* and in automated builds.
- **Export** writes a CSV file for a spreadsheet program, **Import** reads it again.
- **Samples** shows the items that come with the plugin.

### Working with spreadsheets

The first row of a table contains the names of the properties, the first column is `ItemId`. Rows with an unknown id create a new item, all others change the existing one.

```
ItemId,DisplayName,Category,Rarity,MaxStackSize,Weight,GridSize,BaseValue
HealthPotion,Health Potion,Consumable,Common,10,0.3,1x1,25
WarHammer,War Hammer,Weapon,Uncommon,1,6.5,2x4,340
```

- Columns can be left out, and their order does not matter.
- Empty cells leave the property as it is.
- Every property of an item definition can be a column, not only the ones that are exported.
- Categories and rarities can be written in full (`Quartermaster.Category.Weapon`) or short (`Weapon`).

## Properties

![An item definition](Images/Editor_Item.png)

| Property | Meaning |
| --- | --- |
| **Inventory Compatible** | The mark itself |
| **Source Assets** | The assets this item stands for. An item can have several, for example three different apples |
| **Item Id** | Identifies the item in save games. Do not change it once players have saves |
| **Display Name, Description, Icon** | What players see |
| **Category, Rarity, Tags** | For sorting, colors, filters, recipes and your own logic |
| **Max Stack Size** | Units per stack |
| **Max Carried** | Units that one inventory may hold in total. 1 makes the item unique |
| **Weight, Volume** | Per unit, in kilograms and liters |
| **Grid Size, Grid Shape, Can Rotate** | For inventories with a grid |
| **Base Value** | Per unit, in the smallest coin |
| **Can Drop, Trade, Sell, Destroy** | What players may do with it. A quest item allows none of it |
| **Binding** | *On Pickup* or *On Equip* ties the item to the player. Nobody else can take it then |
| **Drop Mode** | What appears in the world: a pickup with the mesh, or the original actor |
| **Auto Pickup** | Collected by walking near it |
| **Despawn Time** | Seconds until a dropped item disappears |
| **Pickup Sound, Drop Sound** | Use the sounds of the project settings if empty |

**Grid Shape** describes irregular outlines. Each line is a row, `#` is a covered cell. An axe that leaves room next to its handle:

```
##
#.
#.
```

The button **Outline from Icon** in the details panel does this for you: it leaves out the cells in which the icon is empty.

## Fragments

Everything beyond being stored is added with *fragments*. Add an entry to **Fragments** and choose what the item can do. An item can have any combination.

| Fragment | What it adds |
| --- | --- |
| **Equippable** | Can be worn or wielded, see [Equipment and Stats](05_Equipment_and_Stats.md) |
| **Stats** | Bonuses while equipped, fixed or random |
| **Usable** | Can be eaten, drunk, read, activated or applied to another item |
| **Durability** | Wears down, breaks, can be repaired |
| **Perishable** | Spoils and turns into something else |
| **Bag** | Has space of its own that travels with it |
| **Sockets** | Other items can be mounted on it, such as gems |
| **Capacity Bonus** | Makes the inventory larger while it is worn or carried |
| **Currency** | Counts as money, see [Crafting and Trading](06_Crafting_and_Trading.md) |
| **Key** | Opens locks |
| **Set Piece** | Belongs to a set with bonuses |
| **Salvageable** | Can be dismantled into materials |
| **Readable** | Has pages of text that can be read |
| **Abilities** | Grants gameplay abilities, see [Gameplay Abilities](10_Gameplay_Abilities.md) |

Your own fragments appear in the same list, see [Extending](11_Extending.md).

### Usable items

A usable item has one or more **Effects**. They run on the server when the item is used.

| Effect | What happens |
| --- | --- |
| **Modify Stat** | Changes health, mana or any other stat, at once or over time |
| **Damage User** | Applies damage through the normal damage system of the engine |
| **Give Items** | Gives items or rolls a loot table: loot boxes, purses, presents |
| **Spawn Actor** | Places an actor in front of the user: a campfire, a trap |
| **Repair** | Restores durability of one item or of all equipment |
| **Expand Inventory** | Adds slots, rows or carry weight for good |
| **Learn Recipes** | Teaches crafting recipes |
| **Upgrade Item** | Raises the level of another item, adds stats or rolls them again |
| **Call Function** | Calls a function of your character by name |
| **Apply Gameplay Effect, Activate Ability, Send Gameplay Event** | For the Gameplay Ability System |

*Modify Stat* does not know your health system. It hands the change to your character, which is explained in [Equipment and Stats](05_Equipment_and_Stats.md). *Call Function* is the quickest way to connect an item to something that already exists: enter the name of a function of your character that takes no parameter or one number.

Further settings:

- **Verb** is the word players see, such as *Drink*.
- **Consume Quantity** is 1 for food and 0 for things that can be used again and again.
- **Max Charges** allows several uses before the item is used up.
- **Cooldown** and **Cooldown Group** limit how often it can be used. All items with the same group share the cooldown.
- **Requirements** are conditions such as *Has Gameplay Tags*.
- **Requires Target Item** makes the player choose another item, as for a whetstone or a scroll of enchantment.
- **Use On Pickup** uses the item instead of storing it, as for a health orb.

If one of the effects would do nothing, for example repairing something that is not damaged, the item is not used up.

### Durability

Durability goes down with **Wear Per Use**, through **Modify Durability** and **Damage Equipment** of the inventory component, or as wear on a tool in a recipe. A broken item grants nothing until it is repaired. It can also disappear or turn into another item.

**Repair Cost** lists the materials for a complete repair. Partial repairs cost less. With **Max Loss On Repair**, an item gets a little worse each time.

### Perishable items

**Shelf Life** is measured in seconds. When it is over, the item turns into **Spoils Into** or disappears. Containers can slow this down: see **Decay Rate** in [Inventories](03_Inventories.md). Stacks of different age are averaged, unless you disable **Stack Different Ages**.

### Bags

The space inside a bag has the same settings as every other container: number of slots or a grid, filters, limits, weight. Open a bag from its menu, or drag items onto it. A bag inside a bag is only possible if **Allow Nested Bags** is enabled.

A **Weight Multiplier** of 0 makes a bag of holding. A filter for the category *Ammo* makes a quiver, one for *Key* a key ring.

### Random stats and levels

The fragment **Stats** has a list of **Random Modifiers**. When an item is created, some of them are drawn and given a random value. The rarity of an item can add more of them.

Every copy also has a level. It comes from the loot level of a chest, from the vendor, or from the function **Make Item**. **Growth Per Level** makes stats grow with it, and random modifiers can require a minimum level.

Items with different stats never stack.

## Icons

**Render Icon** in the details panel or in the context menu creates a new icon from the mesh or the actor. The background is transparent, and the picture has the proportions of the item in a grid: a sword that covers one column and three rows gets a tall icon. In inventories without a grid, it is fitted into the slot.

You can use your own textures instead. Set **Icon** to any texture. Its proportions should match the grid size as well.

## Creating items in the game

Items can also be created while the game is running, for example from the data of a server or a mod. This takes a few lines of C++:

```cpp
UQMItemDefinition* Pumpkin = NewObject<UQMItemDefinition>();
Pumpkin->ItemId = TEXT("SeasonalPumpkin");
Pumpkin->DisplayName = FText::FromString(TEXT("Pumpkin"));
Pumpkin->MaxStackSize = 5;
UQMItemRegistry::Get()->RegisterRuntimeItem(Pumpkin);
```

In a multiplayer game, every machine has to register the item with the same **Item Id** before it is used. Do this when the game starts, for example in the *Init* function of your game instance. *BeginPlay* is too late on a client, because the server may send the item together with the character. Registering an item again with the same id replaces the previous one.
