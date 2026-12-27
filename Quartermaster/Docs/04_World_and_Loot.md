# World and Loot

How players find items, pick them up, drop them, and where loot comes from.

## Finding things to interact with

While a player walks through the level, Quartermaster looks for something to interact with and shows a prompt with its name. It searches along the view, or below the mouse cursor if one is visible. If there is nothing, it takes the closest thing within reach that the player can see. What is in front of the character comes first. It never reaches through walls.

![The prompt](Images/World.jpg)

An actor is found if

- it can be picked up, opened, traded with or used, and
- it has collision that blocks or overlaps the interaction channel, which is *Visibility* by default.

If the prompt does not appear for one of your actors, missing collision is almost always the reason.

The search is configured in *Project Settings > Plugins > Quartermaster > Interaction*:

| Setting | Meaning |
| --- | --- |
| **Interaction Distance** | How far from the character an actor can be |
| **Interaction Radius** | Thickness of the search. Larger values are more forgiving |
| **Proximity Distance** | How close something has to be to be found without looking at it. 0 switches this off |
| **Interaction Channel** | The collision channel |

The keys and gamepad buttons are in the same place. To use your own prompt, see [User Interface](07_User_Interface.md).

## Picking up

Actors of marked assets can be picked up as they are. If the inventory is full, the player keeps what fits, and the rest stays where it is.

For more control over a single actor, add the component **Quartermaster Pickup** to it:

| Setting | Effect |
| --- | --- |
| **Item, Quantity, Item Level** | Give something else, or more of it. A mesh of a woodpile can give 20 logs |
| **Can Be Picked Up** | Disable it for decoration that should stay where it is, although its asset is marked |
| **Hold Duration** | The key has to be held |
| **Respawn Time** | It comes back after a while: herbs, berries, ore |

Its event **On Picked Up** runs on the server, for example to continue a quest.

### Picking up without a key

Enable **Auto Pickup** in the item definition, for example for coins. Players then collect the item by walking near it. This works for dropped items, for items that were placed in the level, and for every actor of the marked asset.

- For items that should take effect at once, such as a health orb, also enable **Use On Pickup** of the fragment *Usable*. They are used instead of being stored.
- **Auto Pickup Radius** in the project settings is the distance. The inventory component of a character can override it, or switch collecting off with its own **Auto Pickup**.
- Things a player has dropped are left alone until this player walks away and comes back.
- Actors for which the key has to be held, and containers that can be opened, are never collected this way.

## Dropping

Players drop items from the menu of an item, with a key, or by dragging them out of the window. What appears depends on **Drop Mode** of the item:

| Drop Mode | What appears |
| --- | --- |
| **Automatic** | The original actor if a Blueprint was marked, otherwise a pickup |
| **Pickup** | A light actor that shows **World Mesh**. If there is no mesh, it is a parcel |
| **Actor** | Always **World Actor Class** |

Items fly in a small arc to a free place on the ground in front of the character. Equal items that lie close together merge into one stack. **Despawn Time** makes dropped items disappear after a while, either for a single item or for the whole project.

### Actors that remember their state

If a marked Blueprint is picked up and dropped again, a new actor is created. All variables with the flag *SaveGame* get their old values back, including those of components. A lantern that was half empty is still half empty. Set the flag in the advanced details of the variable.

### Placing items in a level

Drag an item definition from the Content Browser into the level. It becomes a pickup with a quantity, a level and a respawn time. If you select a loot table for it, it contains something else every time.

You can also place the marked mesh or Blueprint itself.

## Loot tables

A loot table describes what a chest contains or what an enemy leaves behind. Choose *Add > Quartermaster > Loot Table*.

A table consists of **pools**. Every pool is rolled on its own:

| Setting | Meaning |
| --- | --- |
| **Chance** | How often the pool gives anything at all |
| **Min Rolls, Max Rolls** | How many entries are drawn |
| **Nothing Weight** | Weight of drawing nothing |
| **Allow Duplicates** | An entry can be drawn more than once |
| **Give All** | Gives all entries instead of drawing. For guaranteed loot |

Each **entry** is an item or another loot table:

| Setting | Meaning |
| --- | --- |
| **Weight** | An entry with weight 2 is drawn twice as often as one with weight 1 |
| **Min Quantity, Max Quantity** | How many units |
| **Weight Per Luck** | Added for every point of luck of the player. Use it for rare entries |
| **Min Level, Max Level** | Only available at these loot levels |
| **Conditions** | Only if the player meets them, for example *Has Item* turned around with *None Of*, so that nobody finds a quest item twice |

The button **Simulate** at the top rolls the table 1000 times and writes into the *Output Log* how often each item appears, so that you do not have to guess.

### Where loot tables are used

- **Starting Loot** of an inventory fills a chest. The table is rolled when a player opens the chest for the first time, so the luck and the conditions of this player count. Disable **Roll Loot When Opened** to fill it from the beginning.
- **Loot** of a pickup in the level.
- The effect **Give Items** of a usable item makes a loot box or a purse.
- The function **Spawn Loot** creates loot anywhere, as single items or in one bag.
- The function **Roll** of a loot table returns the items, for everything else. Hand them to a player with **Give Item**.

### Enemies that drop loot

Choose whichever fits your game better:

1. **A body that can be searched.** Give the enemy an inventory with a loot table. While it is alive, nobody can open it. As soon as it has no controller anymore, players can search it. Call *Detach From Controller Pending Destroy* when it dies. If the actor is destroyed before it has been searched, its contents are left in a bag.
2. **Loot on the ground.** Call **Spawn Loot** when the enemy dies.

For multiplayer games, **Reserve For** of a pickup keeps the loot for one player for a while.

## Lids, doors and drawers

The component **Quartermaster Lid** moves whatever is attached to it while somebody has the inventory open. Add it to the actor, move it to the hinge, and attach the mesh of the lid to it. **Open Rotation** and **Open Offset** describe the movement, and it can play a sound for opening and closing. All players see it.

The chests of the plugin are built this way. Have a look at `BP_QM_Chest`.

## Ready-made objects

*Place Actors > Quartermaster*, or the folder `Quartermaster/Blueprints` in the Content Browser, contains objects that can be used right away:

| Object | Purpose |
| --- | --- |
| **Chest, Crate, Barrel** | Storage of different sizes |
| **Locked Chest** | Needs a key |
| **Workbench, Forge, Campfire, Alchemy Table** | Crafting stations |
| **Market Stall** | A vendor |

Use them as they are, change the settings, or replace the meshes with your own.

## Your own interactive objects

Quartermaster's prompt and keys work for doors, levers and anything else. Add the interface **QMInteractable** to a Blueprint, in *Class Settings > Implemented Interfaces*, and implement two functions:

- **Get Interaction** describes what the player can do. Fill in **Action** ("Open"), **Name** ("Door"), and return *true*. Set **Hold Duration** if the key has to be held, and disable **Available** to show the prompt grayed out.
- **Interact** is called on the server when the player does it. Use **Make Result** for the return value: *Success*, or the reason why it did not work.

A second action can be offered with **Alternate Action**. Players trigger it while holding the alternate key.

The interface also works on components, which is useful for behavior that is shared by many actors.
