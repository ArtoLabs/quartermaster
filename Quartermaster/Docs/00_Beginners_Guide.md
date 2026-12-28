# Beginner's Guide

This guide is for you if you have never used the Unreal Editor, or have only just started. It explains every click. You do not need to know anything about programming.

At the end you will have a small game in which your character

- carries a backpack and wears equipment
- picks up things that you turned into items yourself
- opens chests, one of them with a key
- drinks a potion that heals
- buys from a merchant and crafts at a forge
- can save and load

If you already know the editor, [Getting Started](01_Getting_Started.md) is the faster way.

## How to read this guide

Do the lessons in order. Most of them use something from an earlier one. You can stop after any lesson and continue another day.

| It looks like this | It means |
| --- | --- |
| **Bold** | A button, a menu entry or a setting. Look for exactly this text on the screen |
| *Edit > Plugins* | Click *Edit*, then click *Plugins* in the menu that opens |
| `sword` | Type this text |
| The numbers in the pictures | They belong to the numbers in the text below or above the picture |

"Click" always means the left mouse button. If you need the right one, the text says "right-click". "Drag" means: press the left mouse button on something, keep it pressed, move the mouse, and let go at the target.

On a Mac, press `Cmd` wherever this guide says `Ctrl`. The pictures were taken on Linux. The editor looks the same on Windows and on a Mac.

### Unreal Engine 5.3, 5.7 or 5.8?

Quartermaster works with all three. If you are not sure which one to install, take **5.8**. It is the newest one.

The pictures show version 5.3. In 5.7 and 5.8, some things look a little different. Where a step differs, a box that starts with **Unreal Engine 5.7 and 5.8** says so.

One difference concerns several lessons: the *Starter Content* with its chair and its rock no longer exists in 5.7 and 5.8. Use models from the template instead. Wherever this guide speaks of the things on the left, take the ones on the right:

| Unreal Engine 5.3 | Unreal Engine 5.7 and 5.8 |
| --- | --- |
| The folder *Content > StarterContent > Props* | *Content > LevelPrototyping > Meshes* |
| The chair **SM_Chair**, which becomes **Item_Chair** and *Chair* | The cube **SM_ChamferCube**, which becomes **Item_ChamferCube** and *Chamfer Cube* |
| The table **SM_TableRound** | **SM_Ramp** |
| The rock **SM_Rock** | **SM_Cylinder** |
| The level **ThirdPersonMap** | **Lvl_ThirdPerson** |

Unreal Engine 5.7 and 5.8 also need a stronger graphics card. If the editor closes by itself soon after it has opened, see [Problems and solutions](#problems-and-solutions).

### Eight words you will meet

| Word | Meaning |
| --- | --- |
| **Project** | Your game, with everything that belongs to it. It is a folder on your computer |
| **Level** | A place in your game. The gray hall that you will see in a moment is a level |
| **Asset** | A single file of your project, for example a picture, a sound or a 3D model |
| **Static mesh** | An asset that is a 3D model, for example a chair. Its name often starts with `SM_` |
| **Actor** | A thing that stands in the level. One chair asset can be in the level ten times. Those are ten actors |
| **Blueprint** | An asset that describes a thing that can do something, for example your character. Its name often starts with `BP_` |
| **Component** | A part that gives an actor an ability. Quartermaster is a component: whatever has it can hold items |
| **Plugin** | An extension for Unreal. Quartermaster is a plugin |

# Part 1: Preparation

You do this part only once.

## Step 1: Install Unreal Engine

Skip this step if you have it already.

1. Install the **Epic Games Launcher** from [unrealengine.com](https://www.unrealengine.com/download) and sign in. An account is free.
2. Click **Unreal Engine** on the left, then **Library** at the top.
3. Click the yellow **+** next to *Engine Versions*. A new tile appears.
4. Click the version number on the tile and choose a version that starts with **5.8**, **5.7** or **5.3**.
5. Click **Install**. If you are asked for options, leave **Templates and Feature Packs** ticked, and **Starter Content** if it is there. This guide uses both.

The download is large. Let it run.

## Step 2: Install a compiler

A compiler translates source code into a program. You will never have to look at it, but Unreal needs it once to prepare Quartermaster, and later to turn your project into a finished game.

### Windows

> **Unreal Engine 5.7 and 5.8:** In number 5, type `14.44` instead of `14.36`. In number 6, tick **MSVC v143 - VS 2022 C++ x64/x86 build tools (v14.44-17.14)**. The rest is the same.

1. Download **Visual Studio 2022 Community**. It is free for individuals. This is the direct link from Microsoft: [vs_community.exe](https://aka.ms/vs/17/release/vs_community.exe). It is suitable for all three versions of Unreal. A newer Visual Studio is not suitable for Unreal Engine 5.3.
2. Start the file. After a short time you see a window with large tiles.
3. Tick the tile **Game development with C++**.
4. Click **Individual components** at the top.
5. Type `14.36` into the search field.
6. Tick **MSVC v143 - VS 2022 C++ x64/x86 build tools (v14.36-17.6)**. The entry may have the addition *Out of Support*. That is fine: it is the version for which Unreal Engine 5.3 was made.
7. Click **Install** and wait until it has finished. Then restart the computer.

You do not have to open Visual Studio.

### Mac

1. Install **Xcode**. For Unreal Engine 5.3, take version 14. It needs at least 14.1. Much newer versions can cause errors. **Unreal Engine 5.7 and 5.8** need at least Xcode 15.2. For 5.8, Epic recommends 26.1.1. Older versions are available on the [download page for Apple developers](https://developer.apple.com/download/all/).
2. Open Xcode once and accept its license.

### Linux

There is nothing to do. The engine brings its own compiler.

## Step 3: Create a project

1. Start Unreal Engine: in the Epic Games Launcher, choose *Unreal Engine > Library* and click **Launch** on the tile of your version. The window *Unreal Project Browser* opens.
2. Make the choices that are shown in the picture:

![Creating a project](Images/Guide/Setup_NewProject.jpg)

| Number | What to do |
| --- | --- |
| 1 | Click **Games** |
| 2 | Click **Third Person** |
| 3 | Make sure that **Blueprint** is chosen, not C++ |
| 4 | Make sure that **Starter Content** is ticked. It contains the chair that we will use |
| 5 | Type `MyProject` as the name. A name must not contain spaces |
| 6 | Click **Create** |

> **Unreal Engine 5.7 and 5.8:** The box of number 4 does not exist. There is a list named **Variant** instead. Leave it at **None**.

Remember the folder next to *Project Location*. You will need it in step 6.

> **What you should see:** After a while the editor opens and shows a hall with gray walls and a few colored shapes. The first start takes longer than all later ones.

If small messages appear in the corner at the bottom right, for example *New plugins are available*, click **Dismiss**. They are not important.

## Step 4: Get to know the editor

![The editor](Images/Guide/Setup_Overview.jpg)

| Number | Name | What it is for |
| --- | --- | --- |
| 1 | **Viewport** | Shows your level. Here you place things |
| 2 | **Content Browser** | All assets of your project, in folders. If you do not see it yet, do step 5 |
| 3 | **Outliner** | A list of all actors in the level |
| 4 | **Details** | The settings of whatever you have selected |
| 5 | **Play** | The green triangle starts your game. `Esc` ends it |
| 6 | **Save** | Saves the level |

Try this in the viewport:

| You want to | Do this |
| --- | --- |
| Look around | Keep the right mouse button pressed and move the mouse |
| Fly | Keep the right mouse button pressed and use `W` `A` `S` `D` |
| Select something | Click it |
| Move it | Press `W`, then drag one of the three colored arrows |
| Turn it | Press `E`, then drag one of the colored arcs |
| Fly to what is selected | Press `F` |
| Put it on the floor | Press `End` |
| Remove it | Press `Delete` |
| Undo a mistake | Press `Ctrl + Z`. This works for almost everything |

## Step 5: Arrange the editor

In a new project, the Content Browser hides at the bottom and disappears whenever you click somewhere else. Pin it, so that it stays open:

![Pinning the Content Browser](Images/Guide/Setup_Drawer.jpg)

1. Click **Content Drawer** at the bottom left.
2. Click **Dock in Layout** at the right end of the drawer.

Two more things make this guide easier to follow:

- Your panel *Details* may be narrow, so that texts are cut off. Move the mouse to the edge between the viewport and *Details* until the pointer turns into a double arrow, then drag the edge to the left.
- If the pictures in the Content Browser are too small for you, click **Settings** at the top right of the Content Browser, then *Thumbnail Size > Large*. In Unreal Engine 5.7 and 5.8, *Settings* is only a gear symbol, without the word.

## Step 6: Install Quartermaster

If you installed Quartermaster with the Epic Games Launcher, skip numbers 1 to 4.

1. Close the editor. If it asks whether to save, save everything.
2. Open the folder of your project in the file manager of your computer. It is the folder *Project Location* from step 3, and in it `MyProject`. On Windows this is usually `Documents\Unreal Projects\MyProject`.
3. Check whether there is a folder named `Plugins`. If not, create it. The name must be written exactly like this.
4. Copy the folder `Quartermaster` into the folder `Plugins`.

It has to look like this. The most common mistake is one folder too many, such as `Plugins/Quartermaster/Quartermaster/Quartermaster.uplugin`.

```
MyProject/
    MyProject.uproject
    Config/
    Content/
    Plugins/
        Quartermaster/
            Quartermaster.uplugin
            Content/
            Source/
            ...
```

5. Double-click `MyProject.uproject`. The editor opens.
6. Choose *Edit > Plugins*.

![Opening the list of plugins](Images/Guide/Setup_EditMenu.jpg)

7. Type `quartermaster` into the search field at the top (1).
8. Tick the box in front of **Quartermaster** (2).

![Enabling Quartermaster](Images/Guide/Setup_Plugins.jpg)

9. A button **Restart Now** appears at the bottom right of this window. Click it.
10. The editor closes and starts again. If a message says *The following modules are missing or built with a different engine version*, click **Yes**. This is not an error: Unreal asks whether it should prepare the plugin now. It takes some minutes and happens only once.

> **What you should see:** The editor opens again. When you choose *Edit > Plugins* and search for `quartermaster`, the box is ticked. You can close this window.

> **If that did not happen:** If a message says that the project *could not be compiled*, the compiler from step 2 is missing or has the wrong version. See [Problems and solutions](#problems-and-solutions).

## Step 7: Show the sample items

Quartermaster contains 47 finished items, such as potions and swords. The editor hides the contents of plugins at first. **Do not skip this step.** Without it, you will not find the samples in any list.

1. Click **Settings** at the top right of the Content Browser. Do not confuse it with the *Settings* at the top right of the whole window.
2. Click **Show Plugin Content**, so that it is ticked. You may have to scroll down in the menu.

![Showing the content of plugins](Images/Guide/Setup_PluginContent.jpg)

> **Unreal Engine 5.7 and 5.8:** *Settings* is the gear symbol at the top right of the Content Browser. The entry is called **Plugin Content**. In 5.8 it is usually ticked already. In 5.7 it is not, so tick it.

## Step 8: How to save

The editor does not save by itself. Look at the bottom right of the window:

- **All Saved** means that everything is safe.
- **1 Unsaved** means that one file has changes that are not saved yet. Such assets have a small star in their picture.

Press `Ctrl + Shift + S` to save everything. If a window lists several files, click **Save Selected**. Do this at the end of every lesson.

# Part 2: Lessons

## Lesson 1: Give your character a backpack

**Goal:** Your character has an inventory that opens with a key.

1. In the Content Browser, look at the folders on the left. Click the small triangle in front of **Content** if you do not see anything below it. Open **ThirdPerson**, then click **Blueprints** (1).
2. On the right you see **BP_ThirdPersonCharacter** (2). This is the character that you play.

![The Blueprint of the character](Images/Guide/L01_Folder.jpg)

3. Right-click **BP_ThirdPersonCharacter**. A menu opens.
4. Find the section *Quartermaster* and click **Add Inventory**.

![Adding an inventory](Images/Guide/L01_Menu.jpg)

> **What you should see:** A message says *1 Blueprint has an inventory now* (1). At the bottom right it says *1 Unsaved* (2).

![The confirmation](Images/Guide/L01_Added.jpg)

5. Press `Ctrl + Shift + S` to save.
6. Click **Play**, the green triangle at the top.
7. Click into the picture of the game once. From now on the game receives your keys.
8. Walk around with `W` `A` `S` `D` and the mouse. Then press `I`.

![The empty inventory](Images/Guide/L01_Inventory.jpg)

On the right is the backpack with 24 slots. In the middle is your character, surrounded by the places for equipment. The eight slots at the bottom are for things you want to reach quickly.

9. Press `Esc` to close the inventory. Press `Esc` again to end the game.

> **If that did not happen:** If nothing happens when you press `I`, click into the picture of the game first. If it still does not work, repeat steps 3 and 4 and check that you chose the *character*, not *BP_ThirdPersonGameMode*.

## Lesson 2: Turn a chair into an item

**Goal:** You can pick up a chair and carry it with you.

Quartermaster ignores everything that you have not marked. One click marks an asset.

> **Unreal Engine 5.7 and 5.8:** Open the folder *Content > LevelPrototyping > Meshes* and use **SM_ChamferCube**, the white cube at the very front. Its name may be cut off. Do not take **SM_Cube** next to it: walls and floors of the level are made of it, and you could pick them up.

1. In the Content Browser, open the folder *Content > StarterContent > Props*.
2. Right-click **SM_Chair**.
3. In the section *Quartermaster*, click **Mark as Inventory Item**.

![Marking the chair](Images/Guide/L02_Menu.jpg)

> **What you should see:** A message says *Chair is now an inventory item* (1). The picture of the chair has a small symbol in its corner (2). This is how you recognize marked assets.

![The chair is marked](Images/Guide/L02_Marked.jpg)

What happened? Quartermaster created a second asset, **Item_Chair**, in the folder *Content > Quartermaster > Items*. It holds everything the inventory has to know: a name, a picture, a weight and a size. It was all filled in for you.

Now put the chair into the level:

4. Drag **SM_Chair** (1) from the Content Browser into the viewport and let go in front of the character's starting point (2). Do not worry if your level looks emptier than the picture.

![Placing the chair](Images/Guide/L02_Drag.jpg)

5. If the chair hovers in the air or is stuck in the floor, press `End`. It is put on the floor.
6. Press `Ctrl + Shift + S` to save.
7. Click **Play** and then into the picture. Walk to the chair.

![The chair can be picked up](Images/Guide/L02_Prompt.jpg)

8. A small sign says *Pick Up*. Press `E`.

![A note confirms it](Images/Guide/L02_Picked.jpg)

9. The chair disappears from the level and a note says *Chair +1*. Press `I`. The chair is in your backpack.

![The chair in the backpack](Images/Guide/L02_Inventory.jpg)

10. Press `Esc` twice to end the game. The chair is back in the level: what happens while you play does not change your level.

> **If that did not happen:** If there is no sign, walk closer and look at the chair. If the sign still does not appear, check in the Content Browser that the chair has the symbol from step 3.

**Try it:** Drag **SM_TableRound** from the same folder into the level, without marking it. You cannot pick it up. That is intended: only marked things are items.

## Lesson 3: Change the item

**Goal:** The chair gets its own description and weight.

1. In the Content Browser, right-click **SM_Chair** again.
2. Click **Edit Inventory Item**. The entry has replaced *Mark as Inventory Item*.

![Opening the item](Images/Guide/L03_Menu.jpg)

A window opens. It looks like a lot, but you only need a few lines:

![The settings of the item](Images/Guide/L03_Item.jpg)

| Number | Setting | Meaning |
| --- | --- | --- |
| 1 | **Display Name** | The name that players see |
| 2 | **Description** | A sentence or two for the tooltip |
| 3 | **Max Stack Size** | How many of them fit into one slot. 1 means that each needs a slot of its own |
| 4 | **Weight** | In kilograms. It was estimated from the shape |
| 5 | **Base Value** | What it is worth when you sell it, in the smallest coin |

3. Click into the field next to **Description** and type `A comfortable chair. A bit bulky.` Then press `Enter`.
4. Click into the field next to **Base Value**, type `40` and press `Enter`.
5. Press `Ctrl + S` to save, and close the window.
6. Click **Play**, pick up the chair, press `I` and move the mouse over the chair in the backpack. The tooltip shows your text.
7. End the game with `Esc`, twice.

**If you change your mind:** Right-click **SM_Chair** and choose **Remove Inventory Item Mark**. The chair is an ordinary chair again.

## Lesson 4: Place a chest and fill it

**Goal:** A chest with three healing potions.

1. Choose *Window > Place Actors*.

![Opening the panel](Images/Guide/L04_Window.jpg)

2. A new panel opens on the left. Click the symbol with the backpack (1). If you hold the mouse over it, it says *Quartermaster*.
3. Drag **Chest** (2) into the viewport and let go on the floor.

> **Unreal Engine 5.7 and 5.8:** If you do not see the backpack, click **More** at the bottom of the panel and choose **Quartermaster**.

![The objects of Quartermaster](Images/Guide/L04_Place.jpg)

The chest is selected now. You can tell by its orange outline and its colored arrows. Its settings are in the panel *Details* on the right.

4. At the top of *Details* is a list of the parts of the chest. Click **Inventory** (1). You may have to scroll down in this list.
5. There are many settings now. To find the right one, type `starting` into the search field below the list (2).

![Selecting the inventory of the chest](Images/Guide/L04_Component.jpg)

6. Next to **Starting Items**, click the small **+** in a circle. A new line *Index [0]* appears. Computers start counting at zero, so this is the first entry.
7. If you do not see *Item* and *Quantity* below it, click the small triangles in front of *Starting Items* and *Index [0]*.
8. Click the field that says **None** next to **Item**. A list of all items opens.
9. Type `health` (1) and click **Item_HealthPotion** (2).

![Choosing an item](Images/Guide/L04_Picker.jpg)

10. Click into the field next to **Quantity**, type `3` and press `Enter`.

> **What you should see:** The line now reads *3 x Health Potion*.

![Three potions](Images/Guide/L04_Filled.jpg)

11. Press `Ctrl + Shift + S` to save, then click **Play**.
12. Walk to the chest and press `E`. The lid opens.

![The chest can be opened](Images/Guide/L04_Prompt.jpg)

13. The chest is on the left (1), your backpack on the right. Click **Take all** (2).

![Inside the chest](Images/Guide/L04_Open.jpg)

14. End the game.

> **If that did not happen:** If the list in step 8 is empty or does not contain the potion, the sample items are hidden. Do [step 7 of the preparation](#step-7-show-the-sample-items).

## Lesson 5: Use the inventory

**Goal:** You know what players can do. There is nothing to build in this lesson.

Click **Play**, take the potions from the chest, close it with `Esc` and press `I`.

Hold the mouse over the potions. A tooltip shows what they do:

![The tooltip](Images/Guide/L05_Tooltip.jpg)

Right-click them. The menu contains everything that is possible with this item:

![The menu of an item](Images/Guide/L05_Menu.jpg)

Try the following:

| You want to | Do this |
| --- | --- |
| Move an item | Drag it to another slot |
| Swap two items | Drag one onto the other |
| Take half of a stack | Hold `Shift` and drag |
| Take a single one | Hold `Alt` and drag |
| Put two stacks together | Drag one onto the other |
| Tidy up | Click **Sort** at the top right |
| Throw an item away | Drag it out of the window, or press `Q` |
| Put it on a quick slot | Drag it to one of the eight slots at the bottom. The keys `1` to `8` then use it |
| Protect an item | Right-click it and choose **Mark as favorite** |
| Move it to an open chest | Hold `Ctrl` and click it |

In the menu there is also **Drink**. The potion disappears and leaves an empty bottle, but your character does not get healthier. That is because your game does not know yet what health is. We will change this now.

## Lesson 6: Let the potion heal

**Goal:** The character has health, and the potion increases it.

This is the longest lesson, because it is your first bit of real game logic. In Unreal you do not write it, you draw it: boxes are connected with lines. The boxes are called *nodes*, the little circles and arrows at their sides are called *pins*.

### Give the character health

1. In the Content Browser, open *Content > ThirdPerson > Blueprints* and double-click **BP_ThirdPersonCharacter**. A new window or tab opens.
2. Click the tab **Event Graph** at the top of the middle area.

![A variable for the health](Images/Guide/L06_Variable.jpg)

3. On the left, in the panel *My Blueprint*, find the line **Variables**. Click the **+** in the circle at its right end (1).
4. A new entry appears and waits for a name. Type `Health` and press `Enter` (2).
5. On the right, in *Details*, click the field next to **Variable Type** and choose **Float** (3). A float is a number with decimals.
6. Click **Compile** at the top left (5). This tells the Blueprint about your changes. Only now does the field for the next step appear.
7. In *Details*, below *Default Value*, type `40` next to **Health** (4) and press `Enter`. The character starts wounded, so that the potion has something to do.

### React to the potion

8. On the left, in the panel *Components*, click **Inventory** (1). You may have to scroll down in this list.
9. On the right, in *Details*, type `stat effect` into the search field (2).
10. Click the **+** next to **On Stat Effect** (3).

![The event of the inventory](Images/Guide/L06_Event.jpg)

A red node appears in the middle. It is called *On Stat Effect (Inventory)*, and it is triggered whenever an item wants to change a value of the character. *Amount* says by how much.

You can move the view with the right mouse button, and zoom with the mouse wheel. Find a spot with enough space, and drag the red node there if necessary.

### Calculate the new health

11. Move the mouse to the green circle next to **Amount** (1). Drag a line from it to an empty spot on the right and let go. A list opens.
12. Type `+` (2) and click **Add**, below *Operators* (3).

![Adding a node](Images/Guide/L06_Add.jpg)

A small node with a plus sign appears. Its upper input is already connected.

13. Right-click an empty spot to the left of the plus node, type `get health` and click **Get Health**.
14. Drag a line from the green circle of *Health* to the free input of the plus node. Now it calculates *amount + health*.
15. Drag a line from the output on the right of the plus node to an empty spot. Type `clamp` and click **Clamp (Float)**.
16. On the new node, type `100` into the field next to **Max**. The health can no longer rise above 100.
17. Drag a line from **Return Value** to an empty spot. Type `set health` and click **Set Health**. This node stores the result.

### Connect the white arrows

Green lines carry numbers. White lines say in which order things happen. Without them, nothing happens.

18. Drag a line from the white arrow of the red node to the white arrow on the left side of **SET**.
19. Drag a line from the white arrow on the right side of **SET** to an empty spot. Type `print string` and click **Print String**. This node writes a text on the screen, so that we can see the result.
20. Drag a line from the green circle on the right side of **SET** to the pink circle **In String**. A small node appears in between. It turns the number into text.

> **What you should see:** Compare it with this picture. The positions of the nodes do not matter, only the lines.

![The finished logic](Images/Guide/L06_Graph.jpg)

21. Click **Compile**, then press `Ctrl + S`. The button *Compile* shows a green check mark.
22. Go back to the level: click the tab **ThirdPersonMap**, or close the window of the Blueprint.
23. Click **Play**, take the potions from the chest, close it, and press `I`.
24. Right-click the potions and choose **Drink**.

> **What you should see:** The number *90.0* appears at the top left. 40 + 50 = 90. Wait five seconds, drink another one, and it says *100.0*.

![The potion heals](Images/Guide/L06_Healed.jpg)

> **If that did not happen:** Check the two white lines first. If *Compile* shows a red symbol, a line is missing or in the wrong place. The error is listed at the bottom of the window.

**For later:** This simple version reacts to every potion, also to one for mana. The pin **Stat** tells you which value is meant, for example `Quartermaster.Stat.Health`. More about this is in [Equipment and Stats](05_Equipment_and_Stats.md).

## Lesson 7: Equip a sword

**Goal:** The character holds a sword.

1. In the Content Browser, click **All** at the very top of the path. Then open *Plugins > Quartermaster Content > Samples > Items*. The path has to look like in the picture (1).
2. Type `sword` into the search field of the Content Browser (2).
3. Drag **Item_IronSword** (3) into the level. The second result, *T_Item_IronSword*, is only the picture for the inventory.

![The sword among the samples](Images/Guide/L07_Items.jpg)

4. Click the **x** in the search field, so that you see all files again later.
5. Save and click **Play**. Pick up the sword with `E` and press `I`.

![The sword in the backpack](Images/Guide/L07_Tooltip.jpg)

6. Double-click the sword.

> **What you should see:** The sword moves to the slot for the main hand (1). At the bottom, below the character, it says *Attack +12* (2).

![The sword is equipped](Images/Guide/L07_Equipped.jpg)

7. Press `Esc` once. Your character carries the sword.

![The sword in the hand](Images/Guide/L07_Hand.jpg)

Double-click the sword again in the inventory to take it off.

**Try it:** The same folder contains a helmet, a cuirass, gloves, boots, a shield and much more. Drag some of them into the level.

## Lesson 8: Make the backpack bigger

**Goal:** 40 slots instead of 24.

1. Double-click **BP_ThirdPersonCharacter** in *Content > ThirdPerson > Blueprints*.
2. In the panel *Components* on the left, click **Inventory**.
3. In *Details* on the right, find **Capacity**. If the search field still contains a text from an earlier lesson, click its **x** first.
4. Type `40` and press `Enter`.

![The size of the backpack](Images/Guide/L08_Capacity.jpg)

5. Click **Compile** and press `Ctrl + S`.
6. Click **Play** and press `I`.

![The larger backpack](Images/Guide/L08_Backpack.jpg)

The same setting exists for every chest, so each of them can have its own size.

## Lesson 9: Turn a rock into a hiding place

**Goal:** Anything can be a container, even a rock.

1. In the Content Browser, open *Content > StarterContent > Props* and type `rock` into the search field.
2. Drag **SM_Rock** into the level. The other result, *M_Rock*, is only a surface, not a model.
3. Right-click the rock **in the level**.
4. In the section *Quartermaster*, click **Add Inventory**.

![Adding an inventory to the rock](Images/Guide/L09_Menu.jpg)

Two messages appear. The first one (1) confirms that it worked. The second one (2) warns you: *SM_Rock has no collision*. Collision is the invisible shape that makes a thing solid. This rock has none. Players could walk through it, and the game could not tell that they stand in front of it.

5. Click **Add collision** in the message (3). Quartermaster repairs it for you.

> **Unreal Engine 5.7 and 5.8:** The cylinder has collision already. The second message does not appear, and you can skip number 5.

![The rock needs collision](Images/Guide/L09_NoCollision.jpg)

6. Press `Ctrl + Shift + S` and click **Play**.
7. Walk to the rock and press `E`.

![The rock can be opened](Images/Guide/L09_Prompt.jpg)

![Inside the rock](Images/Guide/L09_Open.jpg)

The number of slots follows from the size of the rock. A bigger rock holds more. To choose the number yourself, select the rock, click **Inventory** at the top of *Details*, remove the tick at **Capacity from Actor Size** and enter a **Capacity**.

**If the message is gone:** Messages disappear after a while. Right-click the rock and look for the section *Quartermaster* again, or double-click **SM_Rock** in the Content Browser and choose *Collision > Add Box Simplified Collision*.

## Lesson 10: Lock and key

**Goal:** A chest that only opens for players with the key.

1. In the panel *Place Actors*, drag **Locked Chest** into the level. If the panel is gone, open it again with *Window > Place Actors*.
2. Click **Play**, walk to it and press `E`.

![The chest is locked](Images/Guide/L10_Locked.jpg)

3. It says *It is locked*. End the game.

The key is one of the sample items. Put it into your first chest:

4. Click your first chest in the level.
5. At the top of *Details*, click **Inventory**. Type `starting` into the search field.
6. Click the **+** next to **Starting Items**. A second line, *Index [1]*, appears.
7. Open it with its small triangle, click the field next to **Item**, type `key` and click **Item_ChestKey**.
8. Save and click **Play**.
9. Open the first chest and take everything. Then go to the locked chest and press `E`.

> **What you should see:** It opens. The key was used up and is no longer in your backpack.

## Lesson 11: Random loot

**Goal:** The locked chest contains something different every time.

A *loot table* is a list of things that can be found, with a chance for each.

1. In the Content Browser, open the folder *Content > Quartermaster > Items*. *Item_Chair* is there as well.
2. Click **Add** at the top left of the Content Browser (1).
3. The menu is long. Just type `loot` (2), then click **Loot Table** (3).

![Creating a loot table](Images/Guide/L11_Add.jpg)

4. Type `Loot_MyChest` as the name and press `Enter`.
5. Double-click **Loot_MyChest**. A window opens.
6. Click the **+** next to **Pools** (2). If necessary, open *Pools* and *Index [0]* with their small triangles.
7. Set **Min Rolls** to `2` and **Max Rolls** to `3` (3). The game will draw two or three times from the list.
8. Click the **+** next to **Entries** three times (4). Open each entry with its triangle and fill it in:

| Entry | Item | Weight | Min Quantity | Max Quantity |
| --- | --- | --- | --- | --- |
| Index [0] | `Item_HealthPotion` | 5 | 1 | 3 |
| Index [1] | `Item_GoldCoin` | 3 | 2 | 10 |
| Index [2] | `Item_Ruby` | 1 | 1 | 1 |

**Weight** has nothing to do with kilograms here. It says how often an entry is drawn compared to the others: the potion five times as often as the ruby.

![The finished loot table](Images/Guide/L11_Table.jpg)

9. Press `Ctrl + S` to save.
10. If you are curious, click **Simulate** (1). Quartermaster opens this imaginary chest 1000 times. Click **Output Log** at the bottom of the window to read the result, for example *Ruby: found in 25.6% of all rolls*.

Now give the table to the chest:

11. Close the window and click the locked chest in the level.
12. At the top of *Details*, click **Inventory**, and type `starting` into the search field.
13. Click the field next to **Starting Loot**, type `mychest` and click **Loot_MyChest**.
14. Save, play, fetch the key and open the chest. Do this a few times.

![This time it was four potions](Images/Guide/L10_Open.jpg)

## Lesson 12: Trade with a merchant

**Goal:** You buy and sell for gold.

1. In the Content Browser, click **All** at the start of the path, then open *Plugins > Quartermaster Content > Samples > Blueprints* (1).
2. Drag **BP_Sample_Merchant** (2) into the level. If the stall hovers, press `End`. If it faces the wrong way, press `E` and turn it with the colored arcs.

![The merchant among the samples](Images/Guide/L12_Merchant.jpg)

Your character needs money:

3. Double-click **BP_ThirdPersonCharacter** in *Content > ThirdPerson > Blueprints*.
4. Click **Inventory** in the panel *Components*, and type `starting` into the search field of *Details*.
5. Click the **+** next to **Starting Items**, choose **Item_GoldCoin** and set **Quantity** to `10`.
6. Click **Compile**, press `Ctrl + S` and return to the level.
7. Click **Play**, walk to the stall and press `E`.

![Trading](Images/Guide/L12_Trade.jpg)

- To buy, double-click something on the left (1). The line at the bottom shows the price (2).
- Your money is in the wallet (3). Ten copper are one silver, ten silver are one gold. You get change automatically.
- To sell, double-click something in your backpack.
- If you sold something by mistake, click **Buy back** and get it back.

To change what is offered, select the stall in the level, click **Vendor** at the top of *Details* and open **Goods**.

## Lesson 13: Craft at the forge

**Goal:** You make a sword from iron, and a chair with your own recipe.

### Use the forge

1. In the panel *Place Actors*, scroll down and drag **Forge** into the level.
2. Give your character some material. Do the same as in lesson 12, steps 3 to 6, and add three more **Starting Items**:

| Item | Quantity |
| --- | --- |
| `Item_IronIngot` | 3 |
| `Item_OakLog` | 4 |
| `Item_Leather` | 4 |

3. Click **Play**, walk to the forge and press `E`.

![The forge](Images/Guide/L13_Prompt.jpg)

4. The list on the left shows what can be made here (1). Click **Iron Sword**.
5. Below the list you see what is needed (2). Click **Craft** (3) and wait a few seconds.

![Crafting](Images/Guide/L13_Forge.jpg)

### Write your own recipe

6. End the game. In the Content Browser, open *Content > Quartermaster > Items*.
7. Click **Add**, type `recipe`, and click **Recipe**.
8. Type `Recipe_Chair` as the name, press `Enter`, and double-click it.
9. Click the **+** next to **Ingredients** twice (1). Open both entries. Choose **Item_OakLog** with the quantity `2`, and **Item_Leather** with the quantity `1`.
10. Click the **+** next to **Results** (2), open the entry and choose your **Item_Chair**.
11. Click the field next to **Station** (3), type `forge` into the search field and tick **Forge**. If you leave it empty, the chair can be made anywhere.

![Your own recipe](Images/Guide/L13_Recipe.jpg)

12. Press `Ctrl + S`, close the window and click **Play**.
13. Go to the forge. Your chair is in the list (1). Click it, then click **Craft** (2).

![The chair can be crafted](Images/Guide/L13_Own.jpg)

You did not have to tell the forge about the recipe. Quartermaster finds all recipes of your project by itself.

## Lesson 14: Save and load

**Goal:** `F6` saves the game, `F7` loads it.

1. Double-click **BP_ThirdPersonCharacter** and click the tab **Event Graph**.
2. Move to an empty area: keep the right mouse button pressed and move the mouse.
3. Right-click an empty spot and type `f6` (1). Click **F6** below *Keyboard Events* (2). The entry *Debug Key F6* is something else.

![The event of a key](Images/Guide/L14_Key.jpg)

4. Right-click an empty spot, type `save subsystem` and click **Get QMSaveSubsystem**. This is the part of Quartermaster that takes care of saving.
5. Drag a line from the blue circle of this node to an empty spot. Type `save game` and click **Save Game**.
6. Drag a line from the white arrow **Pressed** of the node *F6* to the white arrow on the left side of *Save Game*.
7. Do the same again for loading: right-click, type `f7`, click **F7**. Drag a second line from the blue circle, type `load game`, click **Load Game**. Connect **Pressed** of *F7* with *Load Game*.

![The finished logic](Images/Guide/L14_Graph.jpg)

8. Click **Compile** and press `Ctrl + S`.
9. Return to the level and click **Play**. Take the potions from the chest, then press `F6`. On some laptops you have to hold `Fn` as well.
10. End the game with `Esc` and start it again. Your backpack no longer contains the potions.
11. Press `F7`.

> **What you should see:** The level is opened again, the potions are in your backpack, and the chest is empty.

Quartermaster saves everything about items: what is in each inventory, what was picked up and what was dropped. Position, health and quests belong to your own game, so they are not included. See [Saving](09_Saving.md).

## Lesson 15: Change the look and the keys

**Goal:** The inventory fits your game.

1. Choose *Edit > Project Settings*.
2. The list on the left is long. Scroll down to the section **Plugins** and click **Quartermaster UI** (1).
3. Click the field next to **Theme** (2) and choose **DA_QM_Theme_Parchment**.

![The settings of the interface](Images/Guide/L15_Settings.jpg)

4. Click **Play** and press `I`.

![Parchment](Images/Guide/L15_Parchment.jpg)

There is a third one, **DA_QM_Theme_Neon**:

![Neon](Images/Guide/L15_Neon.jpg)

These settings are saved immediately. You do not have to press a button.

To change the keys:

- The keys for the game, such as `E` and `I`, are in *Project Settings > Plugins > Quartermaster*. They are called **Interact Key** and **Inventory Key**. Click the triangle in front of them. Then click the small keyboard next to **Key** and press the new key.
- The keys inside of the inventory, such as `Q` for dropping, are further down on the page *Quartermaster UI*.

How to make your own theme is described in [User Interface](07_User_Interface.md).

## Lesson 16: Turn it into a real game

**Goal:** A program that you can give to your friends. They do not need Unreal for it.

1. Press `Ctrl + Shift + S` to save everything.
2. Click **Platforms** at the top and choose *Windows > Package Project*. On a Mac it is *Mac*, on Linux it is *Linux*.

> **Unreal Engine 5.7 and 5.8:** Choose *Platforms > Package Project*. Click your system under *Package For* if it has no dot in front of it. Then open the menu again and click *Package Project* at the top of it.

3. Choose an empty folder outside of your project and confirm.
4. A small message at the bottom right shows that Unreal is working. The first time takes long. You can continue to work, or do something else.
5. When the message says that packaging is complete, open the folder that you chose. It contains a folder named after your system, for example `Windows`. Start `MyProject` in it.

> **If that did not happen:** Click **Show Output Log** in the message and look for lines in red. Most often the compiler from [step 2](#step-2-install-a-compiler) is missing.

To give the game to somebody, pass on the whole folder, not only the program.

Congratulations. You have built a game with a complete inventory system.

# Part 3: Good to know

## Test faster with commands

You do not have to walk to a chest each time you want to try something. While the game is running, press the key below `Esc`. On an American keyboard it is the one with `~`. A line for commands opens at the bottom. Type one of these and press `Enter`:

| Command | Effect |
| --- | --- |
| `QM.Give IronSword` | Gives you a sword |
| `QM.Give HealthPotion 5` | Gives you five potions |
| `QM.GiveAll` | Gives you one of every item, as long as there is space |
| `QM.Money 500` | Gives you 5 gold |
| `QM.Clear` | Empties your inventory |

Your own items work as well, for example `QM.Give Chair`, or `QM.Give ChamferCube` in Unreal Engine 5.7 and 5.8.

If the key does nothing on your keyboard, choose another one in *Project Settings > Engine > Input*, at the very bottom, under **Console Keys**.

## See all items at a glance

Choose *Tools > Quartermaster Items*. A table shows all items of your project. Click one of them to change it on the right side. Tick **Samples** at the top right to see the sample items as well.

![The table of all items](Images/Editor_Items.png)

## Use your own 3D models

Drag a file, for example an FBX file, from the file manager of your computer into the Content Browser and confirm the import. Then continue as in lesson 2: right-click the new mesh and choose **Mark as Inventory Item**.

## Make your own potion

The easiest way is to copy a finished one:

1. Open *Plugins > Quartermaster Content > Samples > Items* and find **Item_HealthPotion**.
2. Drag it to your folder *Content > Quartermaster > Items* on the left, let go, and choose **Copy Here**.
3. Rename the copy: click it, press `F2` and type a new name, for example `Item_StrongPotion`.
4. Double-click it and change its **Display Name**.
5. Scroll down to **Fragments** and open it with its triangle. Fragments are the abilities of an item. In the entry *Usable*, below **Effects**, you find what the potion restores, and how much.

All other possibilities, such as weapons, bags and food that goes bad, are described in [Items](02_Items.md).

## Problems and solutions

| Problem | Solution |
| --- | --- |
| *Could not be compiled. Try rebuilding from source manually* when the project opens | The compiler is missing or has the wrong version. On Windows, start the *Visual Studio Installer*, click **Modify** next to *Visual Studio 2022* and check both entries of [step 2](#step-2-install-a-compiler). Then open the project again |
| Unreal Engine 5.7 or 5.8 closes by itself or says *Out of video memory* | The graphics card has too little memory for the lighting of a new project. This can happen with 4 GB. See [below](#too-little-graphics-memory) |
| *Quartermaster* does not appear in *Edit > Plugins* | The folder is in the wrong place. Compare it with the picture of the folders in [step 6](#step-6-install-quartermaster) |
| The section *Quartermaster* is missing when I right-click | The plugin is not enabled, or the editor was not restarted afterwards |
| I cannot find the samples, or the list of items is almost empty | **Show Plugin Content** is not ticked (in 5.7 and 5.8 it is called **Plugin Content**), see [step 7](#step-7-show-the-sample-items). Also check whether an old text is still in the search field |
| There is no folder *StarterContent* | Unreal Engine 5.7 and 5.8 do not have it, see [Unreal Engine 5.3, 5.7 or 5.8?](#unreal-engine-53-57-or-58) In 5.3, look in the Content Browser: choose *Add > Add Feature or Content Pack*, then the tab *Content*, **Starter Content** and **Add to Project** |
| The keys do nothing in the game | Click into the picture of the game first |
| I cannot get out of the game with the mouse | Press `Shift + F1`. Now you can use the editor while the game is running |
| There is no sign in front of my item | Is the asset marked? Does it have collision? The message with **Add collision** from lesson 9 also appears when you mark an asset |
| My item floats, or has sunk into the floor | Click it and press `End` |
| I changed something, but in the game nothing is different | In a Blueprint, click **Compile**. End the game and start it again |
| The potion disappears, but nothing else happens | Check the white lines in lesson 6 |
| A setting is not where this guide says | Type its name into the search field of *Details*. Make sure that **Inventory** is selected at the top, not the whole chest |
| I made a mess | Press `Ctrl + Z` several times. If that does not help, close the editor without saving |

More answers are in [Troubleshooting](12_Troubleshooting.md).

### Too little graphics memory

New projects of Unreal Engine 5.7 and 5.8 use an expensive kind of lighting. You can switch it off without opening the editor:

1. Open the folder of your project and in it the folder `Config`.
2. Open the file `DefaultEngine.ini` with a text editor, for example Notepad.
3. Find these three lines and change the numbers at their ends to `0`:

```
r.ReflectionMethod=0
r.DynamicGlobalIlluminationMethod=0
r.Shadow.Virtual.Enable=0
```

4. Save the file and open the project again. The game looks simpler, but everything in this guide works.

It also helps to close other programs that use the graphics card, such as the web browser.

## Where to go from here

| You want to | Read |
| --- | --- |
| look up all keys | [Getting Started](01_Getting_Started.md) |
| make weapons, food, bags or books | [Items](02_Items.md) |
| build a refrigerator, or a backpack with a grid | [Inventories](03_Inventories.md) |
| let enemies drop something | [World and Loot](04_World_and_Loot.md) |
| let armor protect your character | [Equipment and Stats](05_Equipment_and_Stats.md) |
| open a shop of your own | [Crafting and Trading](06_Crafting_and_Trading.md) |
| play with friends over the network | [Multiplayer](08_Multiplayer.md) |
