# Gameplay Abilities

If your characters use the Gameplay Ability System, Quartermaster connects to it. This is optional: projects without it can skip this chapter, and nothing has to be switched off.

## What happens automatically

As soon as a character has an inventory and an ability system component, on itself or on its player state, a link between the two is created:

- Equipped items grant their abilities and gameplay effects. When they are taken off, both are removed.
- **Granted Tags** of the equipment and of item sets are added to the ability system component.
- Stat bonuses of the equipment become attributes, if you set up the effect below.
- Potions and other items that change a stat apply a gameplay effect, if you set up the effects below.

*Project Settings > Plugins > Quartermaster Abilities > Link Automatically* switches this off.

## Items that grant abilities

Add the fragment **Abilities** to an item that can be equipped:

| Setting | Meaning |
| --- | --- |
| **Abilities** | Granted while the item is equipped, each with a level. 0 uses the level of the item |
| **Input Tag** | Is added to the granted ability, so that your input code can recognize it |
| **Effects** | Gameplay effects that are applied while the item is equipped |

Within the ability, call **Get Item Of Ability** to get the item, for example to read its damage or to wear it down with every shot.

## Items that trigger something

The fragment **Usable** has three effects for the ability system:

- **Apply Gameplay Effect** applies an effect to the user
- **Activate Ability** activates an ability. If the character does not have it, it is granted for this one use
- **Send Gameplay Event** sends an event with a tag and a magnitude

## Turning stats into attributes

1. Create a Gameplay Effect with the duration policy **Infinite**.
2. Add two modifiers for each attribute that equipment can change:

| Attribute | Operation | Magnitude | Tag |
| --- | --- | --- | --- |
| Attack | Add | Set By Caller | `SetByCaller.Quartermaster.Stat.Attack` |
| Attack | Multiply | Set By Caller | `SetByCaller.Quartermaster.Stat.Attack.Factor` |

3. Select it as **Equipment Effect** in *Project Settings > Plugins > Quartermaster Abilities*.

The first value is the sum of all fixed bonuses, the second one combines all percentages and factors, and is 1 if there are none. Leave out the second modifier if you do not use percentages.

For your own stats, add gameplay tags with the prefix `SetByCaller.` to your project, for example `SetByCaller.Stat.Stealth`.

## Healing and other changes

1. Create an **Instant** Gameplay Effect with a modifier for the attribute *Health*: operation *Add*, magnitude *Set By Caller*, tag `SetByCaller.Quartermaster.Stat.Health`.
2. Add it to **Stat Change Effects** in the same settings, for the stat `Quartermaster.Stat.Health`.

All items with the effect *Modify Stat* now work with your attribute. An implementation of the interface *QMStatReceiver* is not necessary.

## Requirements

Two conditions can be used wherever Quartermaster checks something, for example in **Requirements** of the fragment *Equippable*:

- **Attribute At Least**, for example a strength of 12. **Use Base Value** ignores temporary bonuses
- **Has Ability System Tags** checks which tags the character has, and which it must not have

## Different effects for one character

If a character needs other effects than the rest of the project, add the component **Quartermaster Abilities** to it and select them there.
