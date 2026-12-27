# Saving

Quartermaster can save and load all items of the game. You can use its own save games, or put the data into yours.

## Save games

Get the game instance subsystem **QMSaveSubsystem**:

| Function | Purpose |
| --- | --- |
| **Save Game** | Saves everything. The name of the slot is optional |
| **Save Game In Background** | The same, without a pause. **On Game Saved** reports the result |
| **Load Game** | Opens the level in which the game was saved, and restores everything |
| **Get Saves** | A list for your menu, with level, date and description |
| **Does Save Exist, Delete Save** | |
| **Start New Game** | Forgets everything. Call it in the main menu before opening the first level |

For a quick test, enter `QM.Save` and `QM.Load` in the console.

### What is saved

- The contents of all inventories: players, chests, characters
- Items that were dropped, and which items of the level were picked up
- The state of every item: durability, charges, random stats, level, names, sockets, contents of bags
- Quick slots, learned recipes, permanent upgrades, locks
- All levels that were visited before

### What is not saved

Quartermaster only takes care of items. The position of the player, health, quests and everything else are up to your game. **Load Game** opens the level again, so the player starts at the *Player Start*.

## Using your own save games

If your game already has a save system, take the data from the *QMWorldSubsystem* and store it together with your own:

1. Create a variable of the type **QMWorldSaveData** in your *SaveGame* class.
2. To save, set it to the result of **Capture World**.
3. To load, pass it to **Restore World** after the level was opened.

To save a single inventory, for example for each character of a character selection, use **Save To Data** and **Load From Data** of the component. **Export To Json** turns the data into text for a database or a web service, **Import From Json** reads it.

Both are only available on the server.

If **Restore World** is called without opening the level again, items of the level that were picked up in the meantime do not come back, because their actors no longer exist.

## Which inventories are recognized

Every inventory needs a name that is the same after loading:

| Inventory | Recognized by |
| --- | --- |
| Players | Who they are, see [Multiplayer](08_Multiplayer.md) |
| Actors that were placed in a level | The name of the level and of the actor |
| Actors that your game spawns | **Save Id**. Give each of them a unique one, otherwise the contents are not saved |

If a player has several characters or save slots within one game, set **Save Id** on the inventory of the character, for example to the name of the character.

Disable **Save Contents** for inventories that should be new every time.

## Large worlds

World Partition and streamed levels need no preparation. When a part of the world is unloaded, Quartermaster remembers the contents of its containers and which items were picked up, and restores both when it is loaded again. Dropped items stay where they are.

## Changes after release

- Items are identified by their **Item Id**. You can rename or move item definitions at any time, as long as the id stays the same.
- If an item no longer exists, its data is kept and written again with the next save. When you bring the item back, players have it again.
- New containers are added to existing inventories. If a container was removed or became smaller, its items go to the overflow.
- Perishable items do not age while the game is not running, unless you enable **Decay While Not Playing**.
