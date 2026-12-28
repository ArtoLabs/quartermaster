# Quartermaster

A complete inventory framework for Unreal Engine 5.3, 5.7 and 5.8. Drop one component on any actor and it can hold items. Mark any asset with one click and it can be picked up. The user interface, the icons, the sounds and the network code are already there.

![The inventory screen](Docs/Images/Inventory.jpg)

**New to Unreal?** The [Beginner's Guide](Docs/00_Beginners_Guide.md) explains every click, from installing the engine to a small game with chests, a merchant and a forge. It has a picture for almost every step and is also available as a [PDF](Docs/Quartermaster_Beginners_Guide.pdf).

## Five-minute start

For readers who know the editor:

1. Copy the folder `Quartermaster` into the `Plugins` folder of your project. Open the project, enable **Quartermaster** under *Edit > Plugins* and restart the editor.
2. Right-click the Blueprint of your character in the Content Browser and choose **Add Inventory**.
3. Right-click a static mesh and choose **Mark as Inventory Item**. Drag the mesh into your level.
4. Open the *Place Actors* panel, choose **Quartermaster** and drag a **Chest** into the level.
5. Press Play. **E** picks things up and opens the chest, **I** opens the inventory.

No input actions, no game mode, no widget Blueprints and no C++ are needed for this. [Getting Started](Docs/01_Getting_Started.md) explains each step.

## What is included

| Area | Features |
| --- | --- |
| **Any actor** | One component for players, companions, chests, cars, tree stumps. Capacity as a number, from the size of the actor, or as a detailed layout. Works on pawns, player controllers and player states. |
| **Marking assets** | One click on any mesh, Blueprint or texture. The icon is rendered, and weight and size are estimated. Everything that is not marked is refused. |
| **Containers** | Slots, grids with rotation and irregular shapes, and lists. Weight and volume limits, filters, own rules. Nested bags, sockets, wallets, key rings, quivers, refrigerators. |
| **Moving items** | Drag and drop, swapping, stacking, splitting, consolidating, sorting by eight criteria, take all, store all, store matching items, store to everything nearby. |
| **Items** | Equipment, random stats, levels, durability and repair, spoiling, charges and cooldowns, sets, gems, keys, books, binding, renaming, salvaging, favorites, locks, junk. |
| **World** | Picking up, dropping with a toss, automatic pickup, loot bags, respawning, despawning, lids and doors, highlighting, prompts. |
| **Loot** | Loot tables with pools, weights, levels, luck, conditions, nested tables and a simulator. |
| **Crafting** | Recipes, stations, queues, tools, by-products, learning recipes, materials from containers nearby. |
| **Economy** | Vendors with prices that follow supply, limited money, buyback, several currencies, coins with change, safe trading between players. |
| **Interface** | Finished screens for mouse, keyboard and gamepad. Three themes, a 3D character preview, comparison tooltips, quick slots, notifications. Everything can be replaced. |
| **Multiplayer** | The server decides everything. Moves are predicted, contents are only sent to those who may see them, and requests are checked and limited. |
| **Saving** | Inventories, dropped items and picked up actors of all levels, streaming levels included. Works with your own save system too. |
| **Abilities** | Optional connection to the Gameplay Ability System. |
| **Editor** | A table of all items with search, validation and CSV import and export. Icon rendering, thumbnails, Python functions. |
| **Content** | 47 sample items, 14 recipes, 6 inventory profiles, 9 ready-made objects, 63 symbols, 19 sounds, 3 themes. |

## Requirements

- Unreal Engine 5.3, 5.7 or 5.8. The same folder works for all of them. The versions in between have not been tested
- Windows, macOS or Linux
- Two plugins that are part of the engine and are enabled automatically: Enhanced Input and Gameplay Abilities
- A C++ compiler if you received the plugin as source code, and for packaging your game, as with every plugin that contains code

### Using several versions of Unreal

There is only one Quartermaster for all supported versions. The few places where the versions differ are marked in the source code with `QM_UE_AT_LEAST`.

- Give each project a copy of its own. Copy the folder without `Binaries` and `Intermediate` if you take it from a project of another version. The editor then builds the modules that it needs.
- The assets of the plugin are saved in the format of 5.3, which every newer version can read. Do not save them again in a newer version, because older versions could no longer open them. This concerns only the folder `Content` of the plugin, not your own project. To change a sample item or a theme, duplicate it into the folder `Content` of your project and change the duplicate.

## Documentation

| Chapter | Contents |
| --- | --- |
| [Beginner's Guide](Docs/00_Beginners_Guide.md) | Step by step for people who have never used Unreal, with 16 lessons |
| [Getting Started](Docs/01_Getting_Started.md) | Installation, first inventory, first item, controls |
| [Items](Docs/02_Items.md) | Marking assets, properties, fragments, icons, tables |
| [Inventories](Docs/03_Inventories.md) | Capacity, containers, filters, limits, access |
| [World and Loot](Docs/04_World_and_Loot.md) | Interaction, picking up, dropping, loot tables, chests |
| [Equipment and Stats](Docs/05_Equipment_and_Stats.md) | Slots, showing equipment, stats, sets, sockets |
| [Crafting and Trading](Docs/06_Crafting_and_Trading.md) | Recipes, stations, money, vendors, player trading |
| [User Interface](Docs/07_User_Interface.md) | Controls, themes, changing or replacing the interface |
| [Multiplayer](Docs/08_Multiplayer.md) | What runs where, requests, security |
| [Saving](Docs/09_Saving.md) | Save games, own save systems, levels |
| [Gameplay Abilities](Docs/10_Gameplay_Abilities.md) | Abilities, effects and attributes from items |
| [Extending](Docs/11_Extending.md) | Own fragments, effects, conditions and rules in Blueprint and C++ |
| [Troubleshooting](Docs/12_Troubleshooting.md) | Answers to common questions |
| [Reference](Docs/13_Reference.md) | All settings, functions, events and tags |

All chapters after the Beginner's Guide are also available as one document: [Quartermaster_Manual.pdf](Docs/Quartermaster_Manual.pdf). The guide has its own: [Quartermaster_Beginners_Guide.pdf](Docs/Quartermaster_Beginners_Guide.pdf).

## Modules

| Module | Type | Purpose |
| --- | --- | --- |
| Quartermaster | Runtime | Items, inventories, world, loot, crafting, trading, saving |
| QuartermasterUI | Runtime | The user interface. Can be switched off in the project settings. |
| QuartermasterGAS | Runtime | Connection to the Gameplay Ability System |
| QuartermasterEditor | Editor | Marking assets, item table, icons, details panels |
| QuartermasterTests | Editor | Automated tests, found under *Tools > Session Frontend > Automation* |

Copyright 2026 ArtoLabs. All Rights Reserved.
