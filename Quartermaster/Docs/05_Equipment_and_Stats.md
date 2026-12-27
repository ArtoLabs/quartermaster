# Equipment and Stats

How items are worn, how they appear on the character, and how their bonuses reach your game.

![A character with equipment](Images/Inventory.jpg)

## Making an item wearable

Add the fragment **Equippable** to an item definition and choose the **Slots** it can go into. Items whose names contain a known word, such as *Helmet*, *Sword* or *Ring*, already have it when they are marked.

| Setting | Meaning |
| --- | --- |
| **Slots** | One matching slot is enough. A dagger can go into *Main Hand* and *Off Hand* |
| **Blocked Slots** | Must stay empty as long as the item is worn. Two-handed weapons block *Off Hand*; whatever is in there is put away |
| **Requirements** | Conditions for the wearer, for example a minimum of a stat or a gameplay tag |
| **Granted Tags** | Gameplay tags that **Get Equipment Tags** reports while the item is worn, for example *Can Swim* |
| **Equip Sound** | Played when it is put on |

Players equip items by dragging them into a slot, by a double click, from the menu, or with a quick slot. In code, call **Equip Item** and **Unequip Item** on the server, or **Request Equip** and **Request Unequip** on the client.

## Slots

A slot belongs to a container with **Is Equipment** enabled. The default inventory of players has twelve: head, neck, chest, back, hands, waist, legs, feet, two rings, main hand and off hand.

To change them, create an *Inventory Profile*, and edit the **Named Slots** of its equipment container:

| Setting | Meaning |
| --- | --- |
| **Slot Tag** | What kind of slot it is. Several slots can have the same tag, such as two rings |
| **Display Name, Empty Icon** | What players see |
| **Accepts** | An additional filter |
| **Attach Socket** | The socket or bone of the character on which items appear |

Your own slots only need a new gameplay tag, for example `Slot.Shoulder`. The equipment does not have to be a person: a spaceship with the slots *Engine*, *Shield* and *Cannon* works in the same way.

## Showing items on the character

Equipped items appear on the skeletal mesh of the character. All players see them. **Show Equipment** of the inventory component switches this off.

What is shown is decided by the fragment *Equippable*:

| Setting | Meaning |
| --- | --- |
| **Equipped Mesh** | A static or skeletal mesh. The world mesh is used if it is empty |
| **Equipped Actor Class** | An actor instead of a mesh, for example a weapon with its own logic |
| **Attach Socket** | Overrides the socket of the slot |
| **Attach Transform** | Position, rotation and scale relative to the socket |
| **Follow Character Pose** | For clothing with the same skeleton. The mesh moves with the character instead of hanging from a single bone |
| **Hide When Equipped** | For things that nobody sees, such as rings |

The default slots use the bones of the Unreal Engine 5 mannequins. For another skeleton, enter the names of its bones or sockets in the slots of your profile.

An actor that is shown as equipment can add the interface **QMEquippedActor**. Its functions **Item Equipped** and **Item Unequipped** tell it who holds it and which item it represents.

The component **Quartermaster Equipment Visuals** is created automatically. Add it yourself if a character has more than one skeletal mesh and the first one is not the right one, or if you want to use its event **On Visual Created**, for example to change a material. **Get Equipped Actor** returns the actor in a slot, for example to fire the weapon in the main hand.

## Stats

Stats are gameplay tags, such as `Quartermaster.Stat.Armor`. The fragment **Stats** lists what an item grants while it is worn:

| Operation | Example | Meaning |
| --- | --- | --- |
| **Add** | 15 | +15 |
| **Percent** | 0.1 | +10 %. Several percentages are added up |
| **Multiply** | 1.5 | × 1.5. Applied last |

The result is *(base value + all additions) × (1 + all percentages) × all factors*.

### Using stats in your game

Ask for a stat whenever you need it. **Get Modified Stat** of the inventory component takes your base value and returns the value with all bonuses:

- Damage of an attack: *Get Modified Stat* (`Quartermaster.Stat.Attack`, base value 10)
- Walking speed: *Get Modified Stat* (`Quartermaster.Stat.MoveSpeed`, base value 500), and set **Max Walk Speed** whenever **On Item Equipped** or **On Item Unequipped** is called

Bonuses of items, sockets and sets are included. The function works on clients too, so it can be used for displays.

### Changing health and other values

Items with the effect *Modify Stat*, such as healing potions, have to reach your health system. Choose one of these ways:

1. Add the interface **QMStatReceiver** to your character, or to one of its components, and implement **Apply Item Stat Change**. It receives the stat and the amount. This is the recommended way.
2. Bind the event **On Stat Effect** of the inventory component.
3. If you use the Gameplay Ability System, see [Gameplay Abilities](10_Gameplay_Abilities.md).

All of them run on the server.

### Your own stats

Create a gameplay tag, for example `Stat.Stealth`, and use it like the others. To give it a name in tooltips, add it to **Stats** in *Project Settings > Plugins > Quartermaster*. There you can also choose whether it is shown as a percentage, and whether a higher value is better, so that comparisons get the right color.

## Durability in combat

**Damage Equipment** wears down everything the character has on, for example when it is hit. To wear down only the weapon, call **Get Equipped Item** for the main hand and **Modify Durability** for the result. A broken item grants nothing.

## Item sets

Choose *Add > Quartermaster > Item Set*, enter the number of pieces and a list of bonuses, each with the number of pieces it requires. Then add the fragment **Set Piece** to the items and select the set.

The tooltip shows how many pieces the player wears and which bonuses are active. Bonuses can also grant gameplay tags, for special effects that you implement yourself.

## Sockets

The fragment **Sockets** gives an item places for gems, runes or attachments. Each socket has a slot tag, a name and a filter. Everything that is mounted adds its own *Stats* to the item. With **Permanent** enabled, gems cannot be taken out again.

Players mount an item by dragging it onto the other one.

## Rarities

The list of rarities is in *Project Settings > Plugins > Quartermaster*, from the lowest to the highest. A rarity has a color, a multiplier for the value, and a number of extra random modifiers that items of this rarity receive. Add your own with a new gameplay tag.

## Comparing items

If an item can be worn, its tooltip shows the differences to what is currently in the slot. This can be switched off in *Project Settings > Plugins > Quartermaster UI*.
