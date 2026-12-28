# Troubleshooting

## Console commands

These commands help with testing. They work in the editor and in development builds, on the server only. They are not part of shipping builds.

| Command | Effect |
| --- | --- |
| `QM.Give <Item> [Quantity] [Level]` | Gives an item. A part of its name is enough |
| `QM.GiveAll` | Gives one of each item |
| `QM.Clear` | Empties the inventory |
| `QM.List [All]` | Lists the contents of the player's inventory, or of all inventories |
| `QM.Items [Text]` | Lists all items of the project |
| `QM.Money <Amount>` | Gives money, or takes it if the amount is negative |
| `QM.Repair` | Repairs everything |
| `QM.LearnRecipes` | Teaches all recipes |
| `QM.Save [Slot]`, `QM.Load [Slot]` | Saves and loads the game |

For more messages in the log, enter `Log LogQuartermaster Verbose`.

## An item cannot be picked up

There is no prompt:

- **No collision.** The actor needs collision that blocks or overlaps the channel *Visibility*. When you mark a mesh without collision, a message offers to add it. To do it later, open the mesh and choose *Collision > Add Box Simplified Collision*. Also check the collision preset of the actor.
- **Not marked.** Right-click the actor in the level and choose *Edit Inventory Item*. If the entry is missing, the asset has no mark.
- **Too far away.** Increase *Interaction Distance* in the project settings. In games with a camera from above, use a visible mouse cursor.
- **Not a single actor.** Foliage and other instanced meshes cannot be picked up.
- **The character is not set up.** It needs the component *Quartermaster Inventory* and has to be controlled by a player.

There is a prompt, but nothing happens: the message at the edge of the screen names the reason. Often the inventory is full, or the item is too large for the grid.

## The inventory does not open

- Is the component on the character that the player controls, on the player controller, or on the player state?
- Is **Enabled** switched on in *Project Settings > Plugins > Quartermaster UI*?
- Is **Set Up Players Automatically** switched on in *Quartermaster*?
- Does another part of your game consume the key? Input actions with *Consume Input* and a higher priority come first. Choose another key, or assign an input action.

## The key I or E is already used

Change the keys in the project settings, or assign an Enhanced Input action. See [User Interface](07_User_Interface.md).

## A chest cannot be opened

- Pawns can only be opened while nobody controls them, unless **Can Be Opened While Controlled** is enabled.
- Does the actor have collision?
- Is it locked? Then the prompt says so.

## Equipment appears in the wrong place

The default slots use the bones of the Unreal Engine 5 mannequins. For other skeletons, enter your own sockets in the *Named Slots* of an inventory profile. Correct the position of a single item with **Attach Transform** in its fragment *Equippable*.

If clothing does not move with the body, enable **Follow Character Pose**. It must use the same skeleton as the character.

## An item has the wrong icon, or none

Open its definition and click **Render Icon**. For actors that create their meshes only when the game starts, choose a texture yourself.

## Icons or items are missing in the packaged game

All items that are marked in your project are packaged automatically. The samples of the plugin are only guaranteed to be there if your project uses them somewhere. To package a sample item that is only given by its id, copy it into your project.

## A level is missing in the packaged game

Unreal only includes levels that it knows about. Add yours to **List of maps to include in a packaged build** in *Project Settings > Packaging*. In Unreal Engine 5.7 and 5.8, a new project packages only its default level until you do that.

## The packaged game contains samples that I do not use

If your project does not say which levels belong to the game, Unreal packages everything it can find, including the contents of plugins in the folder of the project. Add your levels to **List of maps to include in a packaged build** in *Project Settings > Project > Packaging*, below *Advanced*. Then only what these levels use is packaged.

## Contents are not saved

- Actors that are spawned by your game need a unique **Save Id**.
- Is **Save Contents** enabled?
- Only the server can save.
- Did your main menu call **Start New Game**? It forgets everything on purpose.

## Clients see nothing

- Call the functions that start with *Request* on clients. All others only work on the server.
- **Get Player Inventory** with the index 0 is the local player on a client. On the server, get the inventory from the character with **Get Inventory**.
- An actor with an inventory is replicated automatically. If it is spawned, it has to be spawned on the server.

## Changes to an item have no effect

Items that exist already keep their own data, such as durability, random stats and level. Properties of the definition, such as weight or name, apply to all copies immediately.

## Something is wrong with a definition

Select the items in the table *Tools > Quartermaster Items* and click **Validate**. It finds duplicate ids, missing names, and settings that contradict each other.

## Performance

- Closed containers cost next to nothing, in memory as well as on the network. Thousands of them are no problem.
- Dropped items do not tick and are not simulated by the physics engine.
- If items appear with a delay the first time, enable **Preload Item Definitions** in the project settings.
- Set a **Despawn Time** if your players drop large numbers of items.
