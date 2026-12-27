# User Interface

Quartermaster comes with a complete interface for mouse, keyboard and gamepad. It appears for every player character with an inventory. This chapter shows how to adapt it, step by step: settings, themes, your own Blueprints, and finally an interface of your own.

![The inventory](Images/Inventory.jpg)

## Settings

*Project Settings > Plugins > Quartermaster UI* contains the most common choices:

| Setting | Effect |
| --- | --- |
| **Theme** | Colors, fonts, symbols and sounds |
| **Scale** | Size of everything |
| **Show Quick Slots, Show Prompt, Show Notifications** | Parts of the HUD |
| **Allow Movement** | The player can keep walking while the inventory is open |
| **Pause Game** | Pauses single player games |
| **Show Character** | The character with its equipment next to the inventory |
| **Slots Per Row** | Width of the containers |
| **Confirm Destroying** | Asks before an item is destroyed |
| **Compare With Equipment** | Shows what the player wears next to the item under the cursor |
| **Show Key Hints** | The keys at the bottom of the screen |

The size also follows *DPI Scaling* in the project settings of the engine.

**Highlight Target** in the settings of *Quartermaster* outlines the object the player is looking at.

## Themes

| Slate | Parchment | Neon |
| --- | --- | --- |
| ![Slate](Images/Theme_Slate.jpg) | ![Parchment](Images/Theme_Parchment.jpg) | ![Neon](Images/Theme_Neon.jpg) |

Three themes are included. To make your own, duplicate one of them from `Quartermaster/UI/Themes` into your project and select it in the settings. A theme contains colors, sizes, fonts, textures for panels and slots, all symbols, and the sounds of the interface.

- **Text** is used on panels and slots, **Overlay Text** for everything directly on top of the game. A theme with light panels needs a dark *Text* and a light *Overlay Text*.
- All symbols are white and are tinted by the theme. Your own should be white as well.
- Add symbols for your own item categories to **Category Icons**.

**Set Theme** of the subsystem *Quartermaster UI* changes the theme while the game is running, for example when the player enters another world.

## Changing the interface with Blueprints

The interface consists of two widgets: the screen with the inventory, and the HUD. Each of them can be replaced by a Blueprint of your own.

### The screen

1. Create a Widget Blueprint with the parent class **Quartermaster Screen**.
2. Select it as **Screen Class** in *Quartermaster UI*.

If the Blueprint has no widgets, it looks like the original, and you can change its properties: width and height, or the classes that are used for the individual panels. To arrange the parts yourself, add widgets with these names:

| Name | Type | Purpose |
| --- | --- | --- |
| `TabBox` | Any panel | Receives the tabs |
| `SubjectBox` | Any panel | Receives what the player has opened |
| `CharacterPanel` | Quartermaster Character Panel | The character and its equipment |
| `InventoryPanel` | Quartermaster Inventory Panel | The inventory of the player |
| `QuickBar` | Quartermaster Quick Bar | Quick slots |
| `KeyHints` | Quartermaster Key Hints | Keys at the bottom |
| `Notifications` | Quartermaster Notification List | Messages |
| `PopupCanvas`, `TooltipCanvas` | Canvas Panel | Menus and tooltips. Should cover the whole screen |
| `PopupBackground` | Border | Darkens the screen behind a dialog |

All of them are optional. What you leave out does not appear.

### The HUD

The parent class is **Quartermaster HUD**, the setting is **Hud Class**, and the names are `QuickBar`, `Prompt`, `Notifications`, `StatusText`, `InvitationBox`, `InvitationText` and `InvitationKey`.

### More entries in the menu of an item

Override two functions in your screen Blueprint:

1. **Get Custom Commands** returns additional entries for an item, for example *Inspect*.
2. **On Custom Command** is called when the player chooses one of them.

### Parts of the interface in your own widgets

The panels, containers and buttons of Quartermaster are in the *Palette* of the Widget Blueprint editor and can be used in your own widgets. A **Quartermaster Container**, for example, shows any container of any inventory, including drag and drop:

1. Add it to your widget.
2. Choose a **Container Tag** to show a container of the player, or call **Set Container** for any other.

## Opening windows from Blueprint

Get the local player subsystem **Quartermaster UI**:

| Function | Effect |
| --- | --- |
| **Open Inventory, Close Inventory, Toggle Inventory** | For buttons of your own, for example in a touch game |
| **Show Notification** | Shows a message in the same style |
| **Set Hud Visible** | Hides the HUD during a cutscene |
| **On Screen Opened, On Screen Closed** | Events |

To open a chest or a shop from code, call **Request Open** on the inventory of the player. The server checks whether that is allowed, and the window appears by itself.

## Keys

All keys are in the project settings, each with a key for the keyboard and one for the gamepad. The symbols on the screen follow the device that the player used last.

To let players change them, create Enhanced Input actions and select them as **Action**. They replace the keys, and the prompts show what the player has assigned. Your project adds the mapping context, as for its other actions.

If you want to handle all input yourself, disable **Use Built In Input** and call the functions of the component *Quartermaster Interactor*, such as **Start Interact** and **Press Inventory Key**.

## The preview of the character

The character next to the inventory is filmed on a small stage outside of the level, with its own light. To change the light or the background, derive a Blueprint from **QMPreviewStage** and select it as **Preview Stage Class**.

The stage copies the skeletal and static meshes of the character, including modular characters. Other components, such as grooms, can be added in the event **On Actor Shown**.

## Your own interface

Disable **Enabled** in the settings of *Quartermaster UI*. Everything else keeps working. The inventory component has all you need:

- **Get All Items** returns all stacks, **Get Items In Container** those of one container.
- **On Inventory Changed** is called after every change, once per action, however many items were involved.
- The functions that start with *Request* do what the player wants.
- **On Request Completed** reports whether it worked. **Get Result Message** turns the result into text for the player.
- **Get Target** and **Get Target Info** of the interactor tell what a prompt should show.

## Split screen

Every local player has their own interface and their own input. There is nothing to set up.

## Languages

All texts are localizable, in the plugin as well as in the item definitions. Add the plugin to the localization dashboard of your project with *Gather from Text Files* for its source code and *Gather from Packages* for its assets, or use your own texts.
