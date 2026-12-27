# Getting Started

This chapter takes you from an empty project to a character with a backpack, a chest, and items of your own. No code is needed.

It assumes that you know the basics of the Unreal Editor. If you do not, start with the [Beginner's Guide](00_Beginners_Guide.md), which explains every click.

## Install the plugin

1. **From Fab or the Epic Games Launcher:** Install the plugin to the engine. **From a folder:** Copy the folder `Quartermaster` into the folder `Plugins` of your project, see below.
2. Open your project, choose *Edit > Plugins*, search for **Quartermaster** and enable it.
3. Restart the editor when it asks you to.

If your project has no folder `Plugins` yet, create it. The result looks like this:

```
YourProject/
    YourProject.uproject
    Plugins/
        Quartermaster/
            Quartermaster.uplugin
```

If the plugin contains only source code, the editor offers to build the missing modules when it starts again. Choose Yes. This needs a C++ compiler, for example Visual Studio 2022 on Windows or Xcode on a Mac. The [Beginner's Guide](00_Beginners_Guide.md#step-2-install-a-compiler) lists which version of it fits your version of Unreal. The compiler is also needed to package your game, as with every plugin that contains code.

That is all. There are no input actions, game modes or widgets to set up.

## Give your character an inventory

Right-click the Blueprint of your character in the Content Browser and choose **Add Inventory** in the section *Quartermaster*. You can also open the Blueprint and add the component **Quartermaster Inventory** yourself, which is the same.

Press Play and then **I**. The character now has:

- a backpack with 24 slots
- twelve equipment slots, from head to feet, with two rings and two hands
- a wallet for coins
- eight quick slots
- a prompt that appears in front of everything that can be picked up or opened

The component notices that it belongs to a character and sets all of this up by itself. How to change it is described in [Inventories](03_Inventories.md).

## Mark an asset as an item

Quartermaster only accepts assets that have been marked. This is the one step that turns an asset into an item:

Right-click a static mesh, a skeletal mesh, an actor Blueprint or any other asset in the Content Browser and choose **Mark as Inventory Item**.

![Marking a mesh](Images/Editor_Mark.png)

This creates an *item definition* for the asset in the folder `Quartermaster/Items` of your content. It has a name, an icon that was rendered from the mesh, and a weight and a size that were estimated from its shape. A symbol in the corner of the thumbnail shows that the asset is marked.

From now on, every actor in the world that is made from this asset can be picked up. Drag the mesh into the level, press Play, look at it and press **E**.

- If a message says that the mesh has no collision, click **Add collision** in it. Without collision, players cannot find the item.
- Marking works for several selected assets at once, and for actors in the level as well.
- To change the item, right-click the asset again and choose **Edit Inventory Item**.
- To take the mark away, choose **Remove Inventory Item Mark**.
- Item definitions are normal assets. Remember to save them.

Everything an item can be, from a potion to a suit of armor, is described in [Items](02_Items.md).

## Place a chest

Open *Window > Place Actors* and choose the category **Quartermaster**. It contains a chest, a locked chest, a crate, a barrel, a market stall and four crafting stations. Drag one into the level.

To turn something of your own into a container, there are two more ways:

- Right-click an actor in the level and choose **Add Inventory**. Its size determines how much fits into it.
- Right-click a mesh in the Content Browser and choose **Create Storage Blueprint**. The result is a Blueprint that you can place as often as you like.

To put something into the container, select it and add entries to **Starting Items** or choose a table for **Starting Loot**. Both are in the category *Contents* of the inventory component.

## Try the samples

The plugin contains 47 items, 14 recipes, a merchant and several other examples. To see them in the Content Browser, open its *Settings* menu at the top right and enable **Show Plugin Content**. They are under *Plugins > Quartermaster Content > Samples*.

![Some of the sample items](Images/Sample_Items.jpg)

- Drag an item definition such as `Item_IronSword` into the level to place it as a pickup.
- Drag `BP_Sample_TreasureChest`, `BP_Sample_Merchant` or `BP_Sample_Forge` from the folder *Blueprints* into the level.
- While the game is running, open the console and enter `QM.Give IronSword` or `QM.GiveAll` to get items, and `QM.Money 500` to get money.

The samples can be used in your game. To keep those that you do not use out of the packaged game, see [Troubleshooting](12_Troubleshooting.md).

## Controls

In the game:

| Action | Keyboard | Gamepad |
| --- | --- | --- |
| Pick up, open, talk | E | X / Square |
| Open the inventory | I | View / Share |
| Pick up a container instead of opening it | Left Alt + E | Left shoulder + X / Square |
| Use a quick slot | 1 to 8 | D-pad left and right to select, D-pad up to use |

In the inventory:

| Action | Mouse | Keyboard | Gamepad |
| --- | --- | --- | --- |
| Use, equip, take, buy or sell | Double click | E or Enter | A / Cross |
| Move to the other container | Ctrl + click | T | X / Square |
| Everything else that is possible | Right click | M | Y / Triangle |
| Pick up and put down | Drag | Space | Right trigger |
| Take half of a stack | Shift + drag | | |
| Take a single one | Alt + drag | | |
| Turn the item in a grid | R while dragging | R | Right shoulder |
| Split a stack | Shift + click | X | Left trigger |
| Drop into the world | Drag out of the window | Q | Right stick |
| Mark as favorite | Alt + click | F | Left stick |
| Assign to a quick slot | Drag onto the slot | 1 to 8 | |
| Destroy | | Delete | |
| Next tab | Click | Tab | Left shoulder |
| Close | | I or Esc | B / Circle |

All keys can be changed in *Project Settings > Plugins > Quartermaster* and *Quartermaster UI*. To let players change them, assign Enhanced Input actions there, see [User Interface](07_User_Interface.md).

## Where to go from here

| You want to | Read |
| --- | --- |
| make a potion, a weapon or a backpack | [Items](02_Items.md) |
| change the backpack, or build a refrigerator | [Inventories](03_Inventories.md) |
| let enemies drop something | [World and Loot](04_World_and_Loot.md) |
| let armor protect your character | [Equipment and Stats](05_Equipment_and_Stats.md) |
| open a shop | [Crafting and Trading](06_Crafting_and_Trading.md) |
| change how it looks | [User Interface](07_User_Interface.md) |
| save the game | [Saving](09_Saving.md) |
