# Crafting and Trading

## Crafting

![The crafting window](Images/Crafting.jpg)

### Recipes

Choose *Add > Quartermaster > Recipe* in the Content Browser. A recipe is available as soon as it is saved; it does not have to be registered anywhere.

| Setting | Meaning |
| --- | --- |
| **Ingredients** | What is needed. Either a particular item, or **Any Item With Tag**, for example any kind of wood |
| **Is Tool, Tool Wear** | The ingredient only has to be there. It is not used up, but it can lose durability |
| **Results** | One or more items, each with a quantity and a chance |
| **Craft Time** | Seconds for each one. 0 makes it immediately |
| **Station** | Where it can be made. Leave it empty for things that can be made anywhere |
| **Known From Start** | Disable it for recipes that have to be learned |
| **Requirements** | Conditions for the player, such as a gameplay tag for a skill |

Recipes are learned from items with the effect *Learn Recipes*, or with the function **Learn Recipe** of the inventory component.

### Stations

Add the component **Quartermaster Crafting** to any actor and select what kind of station it is. The samples use *Workbench*, *Forge*, *Campfire* and *Alchemy*. For your own stations, create a gameplay tag and enter it in the station and in its recipes.

| Setting | Meaning |
| --- | --- |
| **Stations** | One or more kinds. A master workshop can be all of them at once |
| **Offer Hand Recipes** | Also shows recipes that need no station |
| **Only Recipes** | Offers exactly these recipes, for example for a machine with one purpose |
| **Speed Multiplier** | 2 makes everything in half the time |
| **Max Jobs** | Length of the queue |
| **Use Nearby Containers** | Also takes materials from chests nearby that the player may open |

The plugin contains a workbench, a forge, a campfire and an alchemy table that work out of the box.

### Crafting by hand

Add **Quartermaster Crafting** to the character, without a station. A tab for crafting appears in its inventory, with all recipes that need no station.

### How it works

The materials are taken when the order is placed. Orders are worked off one after the other, even if the player walks away. Results go into the inventory of the player who placed the order, or into the overflow if it is full. Whoever cancels an order gets back the materials that have not been used yet.

The event **On Crafted** is the right place to give experience.

## Money

Coins are ordinary items with the fragment **Currency**. This has a practical advantage: coins can be found in chests, dropped, stolen and traded like everything else.

**Unit Value** is the worth of one coin in the smallest unit. The samples use copper (1), silver (10) and gold (100). Quartermaster gives change and always finds a way to pay the exact amount.

A game with a single currency needs only one item with the unit value 1. If you want several independent currencies, such as coins and event tokens, give each of them its own **Currency Name**.

| Function | Purpose |
| --- | --- |
| **Get Money** | Worth of all coins |
| **Give Money, Take Money** | For rewards and fees. *Take Money* takes nothing if there is not enough |
| **Format Money** | Text such as *3 Gold, 25 Silver* |

By default, players have a wallet, a container that only accepts coins. They weigh nothing there, and stacks have no limit.

## Vendors

![A merchant](Images/Vendor.jpg)

Add the component **Quartermaster Vendor** to a character or to a market stall, and enter the **Goods**.

| Setting | Meaning |
| --- | --- |
| **Goods** | Items that are always for sale, with a quantity or *Unlimited*, an optional fixed price, and conditions such as a reputation |
| **Random Goods, Goods Level** | A loot table for goods that change with every delivery |
| **Delivery Interval** | Seconds until the stock is filled up again |
| **Markup** | Selling price relative to the value of the item. 1.2 is 20 % more |
| **Buy Ratio** | What the vendor pays, relative to the value |
| **Supply Effect** | Prices react to supply: scarce goods become more expensive, and whoever sells 200 swords gets less and less for them |
| **Limited Money, Starting Money** | The vendor can run out of money |
| **Buys Items, Buys Only** | What the vendor is interested in. A smith does not buy bread |
| **Buyback Slots** | How many sold stacks a player can get back for the same price |
| **Resells Items** | Offers things that players have sold |
| **Open For Business** | Close the shop at night |

The value of an item results from its base value, its rarity, its random modifiers and its condition.

For prices that depend on the customer, derive a Blueprint from the component and override **Get Price Multiplier**. Return 0.9 for a discount of 10 %.

A merchant can have an inventory of their own in addition to the goods. If the merchant can die, disable **Open For Business** at that moment, so that players can search the body.

### Selling junk

Players can mark items as junk and sell all of them with a single click. Favorites are protected from being sold, dropped or salvaged by accident.

## Trading between players

A player who interacts with another player sends an invitation. If it is accepted, both see a window with the two offers.

- Offered items stay in the inventory, but are reserved: they cannot be used or offered twice.
- Every change of an offer takes back the agreement of both sides, so nobody can swap something at the last moment.
- When both agree, all items change hands in one step on the server. If something does not fit, nothing happens at all.
- Moving too far away cancels the trade.

*Project Settings > Plugins > Quartermaster > Allow Player Trading* switches it off.

## Moving items between other inventories

For everything else, there are functions that run on the server:

| Function | Purpose |
| --- | --- |
| **Transfer Item** | Moves a stack or a part of it to another inventory |
| **Transfer All** | Moves everything that fits |
| **Store Matching Items** | Only moves what the other inventory already contains |
| **Exchange Items** | Two inventories give each other items in one step |

In C++, `FQMInventoryTransaction` combines any number of changes to several inventories. Either all of them happen, or none:

```cpp
FQMInventoryTransaction Transaction({ Buyer, Shop });
if (Buyer->ConsumeItem(Ticket, 1).Succeeded() && Shop->TransferItem(PrizeId, Buyer).Code == EQMResult::Success)
{
	Transaction.Commit();
}
// Without Commit, both inventories are restored as they were.
```
