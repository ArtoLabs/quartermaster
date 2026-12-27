# Multiplayer

Quartermaster works in single player games, split screen, listen servers and dedicated servers without any changes. This chapter explains what to pay attention to in your own Blueprints and code.

## Server functions and requests

Items only exist on the server. Clients see a copy.

| You are | Use | Example |
| --- | --- | --- |
| on the server | The plain functions. They return the result at once | **Add Item**, **Remove Item**, **Move Item** |
| on the client of a player | The functions that start with *Request*, called on the inventory **of this player** | **Request Drop**, **Request Open**, **Request Buy** |

A request is checked and carried out by the server. It returns a number, and as soon as the answer has arrived, **On Request Completed** is called with this number and the result.

Requests also work on the server and in single player games. If a function could be called on either side, use the request.

There is intentionally no request that creates items. Rewards, cheats and quests have to be handed out by code that runs on the server.

## What players see

**Replication Mode** of the inventory component decides who receives the contents:

| Mode | Who | For |
| --- | --- | --- |
| **Automatic** | Players receive their own inventory, and the contents of containers they have opened | Almost everything |
| **Everyone** | All players nearby | A shelf or a shop window where the contents are visible |
| **Owner Only** | The player who owns the actor | |
| **Viewers Only** | Whoever has it open | |

With *Automatic*, nobody can find out with a modified client what is inside a closed chest or in the pockets of another player. Equipment that is worn is visible to everyone.

Only changes are transmitted. A chest that nobody has opened costs nothing.

## Quick reactions

Moving items within the own inventory is shown immediately, without waiting for the server. If the server decides otherwise, the item returns to its place. **Predict Moves** in the project settings switches this off.

## Protection against cheating

The server never trusts a client:

- Every request is checked for permission, distance, locks, limits and free space.
- Containers must have been opened first, and are closed when the player moves away.
- Prices are calculated on the server. The price that the player saw is sent along, and if it has become worse in the meantime, nothing is bought or sold.
- **Max Requests Per Second** limits how many requests a client can send.
- Trades take place in a single step.

If you write your own interactions, effects or conditions, they run on the server too. Apply the same principle: never accept a value from a client without checking it.

## Joining, leaving and coming back

Players who leave the game take their inventory along. When they come back during the same session, or after a saved game was loaded, they have it again.

Players are recognized by the unique id of the online service. Without an online service, only their name is available, and anybody can choose any name. Use an online subsystem for games on the internet.

## Traveling to another level

Inventories are kept when the server travels to another level, with and without seamless travel. The levels remember their state as well: whoever returns finds chests as they were left. This also applies to *Open Level* in single player games. **Keep Inventory Between Levels** switches it off.

Call **Start New Game** of the *QMSaveSubsystem* in your main menu, before the first level is opened. Otherwise the new game begins with the items of the previous one.

## Testing

Choose *Net Mode > Play As Client* and two or more players in the menu next to the *Play* button. All functions of Quartermaster can be tried out in this way.

To simulate a slow connection, enable *Network Emulation* in the editor preferences, under *Play*.
