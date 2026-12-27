# Reference

All settings, functions and events, with the descriptions from the source code. The names are written as they appear in the editor; in C++ they have no spaces, and yes/no values start with `b`.

An arrow (→) marks an output of a function in addition to its return value.

## Components

### Quartermaster Inventory

Gives any actor an inventory. Add it to a character and it becomes a backpack with equipment slots; add it to a crate, a car or a tree stump and it becomes a container that players can open.

Functions that change the inventory run on the server and return their result at once. Functions whose name starts with "Request" can be called on the client of the player who owns the inventory. They are checked and executed by the server, and the result arrives through On Request Completed.

| Property | Type | Description |
| --- | --- | --- |
| **Setup** | Inventory Setup | Where the containers come from. |
| **Capacity** | whole number | Number of slots in the main container. |
| **Capacity From Actor Size** | yes/no | Derive the number of slots from how big the actor is, so that a shipping crate holds more than a jewelry box. |
| **Liters Per Slot** | number | How many liters of the actor's bounding box make up one slot. |
| **Profile** | Quartermaster Inventory Profile | The profile to use. |
| **Custom Layout** | Inventory Layout | The containers of this inventory. |
| **Display Name** | text | Name shown to players, for example "Old Chest". Uses the actor's name if empty. |
| **Overflow Policy** | Overflow Policy | What happens to items that no longer fit when the inventory gets smaller. |
| **When Owner Destroyed** | Destroyed Policy | What happens to the contents when the actor is destroyed. |
| **Show Equipment** | yes/no | Show equipped items on the owner's skeletal mesh. |
| **Auto Pickup** | yes/no | Collect auto-pickup items by walking over them. Only used while a player controls the owner. |
| **Auto Pickup Radius** | number | Overrides the project-wide auto-pickup distance if greater than 0. |
| **Starting Items** | list of Item Quantity | Items the inventory starts with. |
| **Starting Loot** | Quartermaster Loot Table | Random items the inventory starts with. |
| **Roll Loot When Opened** | yes/no | Rolls the starting loot at the moment in which a player opens the inventory for the first time, so that the luck and the conditions of this player count. Disable it if the contents have to be there from the beginning, for example for an enemy that wears what the loot table gives. Players always get their own starting loot at once. |
| **Loot Level** | whole number | Level used for the starting items and loot. |
| **Refill Time** | number | Fill the inventory again with starting items and loot this many seconds after it was emptied. 0 never refills. |
| **Can Be Opened** | yes/no | Players can open the inventory by interacting with the actor. Characters can only be opened while nobody controls them, for example after they died. |
| **Can Be Opened While Controlled** | yes/no | Characters can also be opened while an AI controls them, for example companions and pack animals. |
| **Allow Deposit** | yes/no | Players can put items in. |
| **Allow Withdraw** | yes/no | Players can take items out. |
| **Locked** | yes/no | Needs a key before it can be opened. |
| **Lock Tag** | gameplay tag | Which keys fit. Compared with the locks listed on items that have a Key fragment. |
| **Max Users** | whole number | How many players may have it open at the same time. 0 means unlimited. |
| **Access Distance** | number | Overrides the project-wide access distance if greater than 0. |
| **Access Conditions** | list of Item Condition | Conditions a player must meet to use the inventory. |
| **Replication Mode** | Replication Mode | Which players receive the contents. |
| **Save Contents** | yes/no | Include the contents in save games. |
| **Save Id** | name | Identifies the inventory in save games. If empty, players are recognized by who they are, and actors that were placed in a level by their name. Actors that your game spawns need a unique name here in order to be saved. For players, their identity is added to it. |

| Functions | Description |
| --- | --- |
| **Get All Items** | All stacks, including the contents of bags. |
| **Get Items In Container** (Container) | Stacks in one container, ordered by slot. |
| **Find Item** (Item Id, → Entry) | Finds a stack by its id. Returns false if it is not in this inventory. |
| **Get Item At Slot** (Slot, → Entry) | The stack at a slot. For grids, any cell the item covers will do. |
| **Find Items** (Query) | All stacks that match a query. |
| **Count Item** (Item) | Total number of units of an item, across all stacks and bags. |
| **Count Matching** (Query) | Total number of units that match a query. |
| **Has Item** (Item, Quantity) | Whether there are at least this many units of an item. |
| **Is Empty** | True if there is nothing in any container. |
| **Get Space For** (Item, Max Quantity) | How many units of an item can be added right now. |
| **Get Inventory Name** | Name for display. Falls back to the marked item or the actor's name. |
| **Get Layout** | The settings of all containers. |
| **Get Container Settings** (Container, → Settings) | The settings of a container. Returns false if there is no such container. |
| **Get Containers Of Item** (Item Id) | Containers that an item brings along, such as the inside of a bag or its sockets. |
| **Get Slot Count** (Container) | Number of slots or grid cells, including bonuses. Lists return the number of entries they can show. |
| **Get Grid Size** (Container) | Columns and rows of a grid container, including bonuses. |
| **Get Free Slot Count** (Container) | Number of empty slots or grid cells. |
| **Get Container Weight** (Container) | Weight of everything in a container. |
| **Get Max Container Weight** (Container) | Weight limit of a container including bonuses. 0 means unlimited. |
| **Get Container Volume** (Container) | Volume of everything in a container, in liters. |
| **Get Carried Weight** | Total weight the owner has to carry. |
| **Get Max Carried Weight** | Carry limit including bonuses. 0 means unlimited. |
| **Get Encumbrance Level** (→ Level) | The encumbrance level that applies to the current load. Returns false if the character is not slowed down. |
| **Get Total Item Weight** (Item Id) | Weight of a stack including everything inside it. |
| **Get Max Stack Size** (Container, Item) | Largest stack of an item that a container can hold. |
| **Preview Move** (Source Inventory, Item Id, Slot, Quantity, Rotation, User) | What would happen if a stack was dragged to a position. Works on clients as well. Used by the UI to color the target. |
| **Get Equipped Items** | Everything the character wears and wields. |
| **Get Equipped Item** (Slot Tag, → Entry) | First item equipped in a slot of the given kind. |
| **Is Equipped** (Item Id) | Whether an item is worn at the moment. |
| **Get Modified Stat** (Stat, Base Value) | Applies the modifiers of all equipped items, their sockets and active set bonuses to a base value. |
| **Get Equipment Tags** | Tags granted by equipped items and set bonuses. |
| **Count Set Pieces** (Set) | Number of equipped pieces of a set. |
| **Add Item** (Item, Quantity, Container) | Adds units of an item. Existing stacks are filled first. Container is optional. |
| **Add Item By Asset** (Asset, Quantity) | Adds units of the item that belongs to a marked asset, such as a mesh or a Blueprint class. Fails for assets that are not marked. |
| **Add Item Instance** (Item, Container) | Adds a stack with a state of its own, for example one that was created by a loot table. |
| **Give Item** (Item, Reason) | Hands a player a reward and tells them about it. Whatever does not fit goes to the overflow container or is dropped in front of the owner, depending on the overflow policy, so nothing is ever lost. |
| **Remove Item** (Item Id, Quantity) | Removes units from a stack. A quantity of 0 removes the whole stack together with its contents. |
| **Consume Item** (Item, Quantity) | Removes units of an item from any stacks. Either the full quantity is removed or nothing. |
| **Consume Matching** (Query, Quantity) | Like Consume Item, for anything that matches a query. |
| **Move Item** (Item Id, Target Inventory, Target Slot, Quantity, Rotation) | Moves a stack to a slot of this or another inventory. Depending on what is there, this places, merges, inserts into a bag or socket, or swaps. |
| **Transfer Item** (Item Id, Target Inventory, Quantity, Container) | Moves a stack to wherever it fits in another inventory. Container is optional. |
| **Transfer All** (Target Inventory) | Moves everything that fits. Skips equipment and protected items, and the favorites of players. |
| **Store Matching Items** (Target Inventory) | Moves all items of which the target already holds some. |
| **Swap Items** (Item Id, Other Inventory, Other Item Id) | Exchanges two stacks, possibly of different inventories. |
| **Exchange Items** (First, From First, Second, From Second) | Two inventories give each other items at the same moment. Either everything changes hands or nothing. |
| **Split Stack** (Item Id, Quantity) | Splits units off a stack and puts them into a free slot of the same container. |
| **Sort Container** (Container, Mode, Reverse) | Combines partial stacks and arranges the container. Protected items keep their place. Names and categories are sorted alphabetically; rarity, value, weight, quantity, age and durability start with the highest or most recent. |
| **Consolidate Stacks** (Container) | Combines partial stacks without moving anything else. |
| **Clear Inventory** | Removes everything. |
| **Add Starting Contents** | Adds the starting items again. The starting loot follows at once or when a player opens the inventory, see Roll Loot When Opened. |
| **Roll Starting Loot** (Looter) | Adds the starting loot now if it is still waiting for a player who opens the inventory. The luck and the conditions of Looter count. |
| **Is Loot Pending** | True if the starting loot has not been rolled yet, because nobody has opened the inventory. |
| **Equip Item** (Item Id, Slot Index) | Equips an item from this inventory. SlotIndex picks one of several matching slots, -1 chooses automatically. |
| **Unequip Item** (Item Id) | Puts an equipped item back into the inventory. |
| **Use Item** (Item Id, Target Item) | Uses an item. TargetItem is only needed for items that are applied to other items. |
| **Can Use Item** (Item Id) | Whether an item could be used right now, and if not, why. |
| **Drop Item** (Item Id, Quantity, → Dropped Actor) | Drops units of a stack into the world in front of the owner. |
| **Drop Everything** (As Bag) | Drops everything that may be dropped, either in one bag or as separate items. |
| **Pick Up Actor** (Actor) | Picks up a pickup, or any actor whose class or mesh has been marked as an item. |
| **Destroy Item** (Item Id, Quantity) | Deletes units of a stack because the player wants to get rid of them. |
| **Salvage Item** (Item Id) | Dismantles one unit into materials. |
| **Repair Item** (Item Id) | Repairs an item with materials from this inventory. |
| **Get Repair Cost** (Item Id) | Materials needed to repair an item completely. |
| **Modify Durability** (Item Id, Amount) | Changes durability by an amount. Handles breaking. |
| **Damage Equipment** (Amount) | Wears down every equipped item, for example when the character is hit. |
| **Set Item Flag** (Item Id, Flag, Set) | Sets or removes a marker, such as Favorite. |
| **Rename Item** (Item Id, New Name) | Gives an item a name of the player's choice. An empty name restores the original one. |
| **Set Item Stat** (Item Id, Stat, Value) | Sets a numeric value on an item. Applies to every unit of the stack. |
| **Set Item Custom Value** (Item Id, Key, Value) | Stores your own data on an item. An empty value removes the entry. |
| **Learn Recipe** (Recipe) | Teaches the player a recipe that is not known from the start. Server only. |
| **Knows Recipe** (Recipe) | Whether the player has learned a recipe, or knows it from the start. |
| **Get Learned Recipes** | Recipes the player has learned. Those that are known from the start are not included. |
| **Invite To Trade** (Other Player) | Asks another player to trade. Server only. |
| **Get Active Trade** | The trade this player is currently taking part in. |
| **Set Layout** (New Layout) | Replaces all containers. Items that no longer have a place are handled by the overflow policy. |
| **Set Container** (Container) | Adds a container, or changes the settings of an existing one with the same tag. |
| **Remove Container** (Container Tag) | Removes a container. Its contents are handled by the overflow policy. |
| **Set Capacity Modifier** (Modifier) | Adds a capacity bonus, or replaces the one with the same source and container. |
| **Remove Capacity Modifiers** (Source) | Removes all bonuses that were set with this name. |
| **Open For** (User) | Lets a user open this inventory. On success, that player's screen opens. |
| **Close For** (User) | Closes the inventory for one user. |
| **Close For All** | Closes the inventory for everyone. |
| **Is Open** | True while at least one player has the container open. Known on all clients. |
| **Set Locked** (New Locked) | Locks or unlocks the inventory. Locking it closes it for everybody. |
| **Try Unlock** (User) | Uses a matching key from the user's inventory. |
| **Check Container Access** (Container, User, Access) | Checks the rules of a single container, in addition to Check Access. |
| **Belongs To Player** | True for inventories that belong to a player: player controllers, player states and pawns that a player controls. |
| **Is Owner Controlled** | True while a player or an AI controls the character that has this inventory. Known on all clients. |
| **Get Avatar** | The actor that is physically present: the owner, or its pawn if the owner is a controller or player state. |
| **Get Player Controller** | The controller of the player this inventory belongs to, or None. |
| **Is Locally Controlled** | True on the machine of the player who owns this inventory. |
| **Get Quick Slots** | What the quick slots point to. |
| **Assign Quick Slot** (Slot Index, Item Id) | Points a quick slot at an item that can be used or equipped. An invalid id clears it. |
| **Use Quick Slot** (Slot Index) | Uses or equips the item a quick slot points to. |
| **Get Cooldown** (Item, → Duration) | Remaining cooldown of an item in seconds. Duration receives the full length. |
| **Clear Cooldowns** | Everything can be used again at once. |
| **Request Move** (Source, Item Id, Target, Slot, Quantity, Rotation) | Moves a stack to a slot, for drag and drop. Source is the inventory that holds the item. Returns an id that identifies the answer. |
| **Request Transfer** (Source, Item Id, Target, Quantity) | Moves a stack to wherever it fits, for shift-clicking. |
| **Request Transfer All** (Source, Target) | Moves everything that fits to another inventory. |
| **Request Store Matching** (Target) | Moves everything the other inventory already contains some of. |
| **Request Store Nearby** | Puts items into all containers nearby that already hold some of them. |
| **Request Split** (Source, Item Id, Quantity) | Moves a part of a stack to a free slot. |
| **Request Sort** (Target, Container, Mode, Reverse) | Sorts a container. |
| **Request Consolidate** (Target, Container) | Combines partial stacks. |
| **Request Use** (Item Id, Target Item) | Uses an item, if necessary on another one. |
| **Request Equip** (Source, Item Id, Slot Index) | Equips an item, also directly from an opened container. |
| **Request Unequip** (Item Id) | Puts an equipped item back into the inventory. |
| **Request Drop** (Item Id, Quantity) | Drops an item into the world. A quantity of 0 drops the whole stack. |
| **Request Destroy** (Item Id, Quantity) | Destroys an item. A quantity of 0 destroys the whole stack. |
| **Request Pick Up** (Actor) | Picks up an actor. |
| **Request Set Flag** (Item Id, Flag, Set) | Sets or removes a marker, such as Favorite. |
| **Request Rename** (Item Id, New Name) | Gives an item a name of the player's choice. |
| **Request Salvage** (Item Id) | Dismantles an item into materials. |
| **Request Repair** (Item Id) | Repairs an item with materials from the inventory. |
| **Request Assign Quick Slot** (Slot Index, Item Id) | Points a quick slot at an item. An invalid id clears it. |
| **Request Use Quick Slot** (Slot Index) | Uses or equips the item a quick slot points to. |
| **Request Open** (Target) | Opens a container, vendor or crafting station. |
| **Request Close** (Target) | Closes a container, vendor or crafting station. |
| **Request Interact** (Actor, Alternate) | Interacts with an actor: picks it up, opens it or calls its interactable interface. |
| **Request Craft** (Station, Recipe, Quantity) | Orders something at a crafting station, or from the character's own crafting component. |
| **Request Cancel Craft** (Station, Job Id) | Cancels an order. |
| **Request Buy** (Vendor, Item Id, Quantity, Expected Price) | Buys from a vendor. ExpectedPrice is the total the player was shown, or -1 to accept any price. |
| **Request Sell** (Vendor, Item Id, Quantity, Expected Price) | Sells to a vendor. ExpectedPrice is the total the player was shown, or -1 to accept any price. |
| **Request Sell Junk** (Vendor) | Sells everything that is marked as junk. |
| **Request Buy Back** (Vendor, Item Id) | Gets back something that was sold a moment ago. |
| **Request Trade** (Other Player) | Asks another player to trade. |
| **Request Answer Trade** (Trade, Accept) | Accepts or declines an invitation. |
| **Request Offer Item** (Trade, Item Id, Quantity) | Puts a stack, or a part of it, on the table. |
| **Request Withdraw Offer** (Trade, Item Id) | Takes a stack off the table. |
| **Request Accept Trade** (Trade, Accept) | Agrees to the trade as it is shown at this moment, or takes the agreement back. |
| **Request Cancel Trade** (Trade) | Ends the trade without any exchange. |
| **Save To Data** | Captures the complete contents. |
| **Load From Data** (Data) | Replaces the contents with saved ones. Items whose definition no longer exists are kept in the data and saved again. |
| **Get Save Id** | Stable name of this inventory in save games, or None if it is not saved. Only meaningful on the server. |

| Functions that can be overridden | Description |
| --- | --- |
| **Check Access** (User, Access) | Checks distance, lock and all access rules. Override it in a Blueprint child to add your own, such as teams. |

| Event | Description |
| --- | --- |
| **On Inventory Changed** | Something about the inventory changed. Raised once per operation, after all changes are complete. |
| **On Item Changed** | Raised for every stack that changed. |
| **On Item Added** | The total amount of an item went up. |
| **On Item Removed** | The total amount of an item went down. |
| **On Item Equipped** | An item was put on. Raised everywhere the inventory is known. |
| **On Item Unequipped** | An item was taken off. Raised everywhere the inventory is known. |
| **On Item Used** | An item was used. Raised on the server and on the owning client. |
| **On Item Broken** | An item's durability reached zero. Raised on the server and on the owning client. |
| **On Item Spoiled** | An item spoiled. Raised on the server and on the owning client. |
| **On Item Received** | The player received an item. Raised on the server and on the owning client. Meant for notifications. |
| **On Stat Effect** | An item changed a stat of the user, for example by healing. Raised on the server. Connect it to your health system. |
| **On Weight Changed** | The carried weight or its limit has changed. |
| **On Layout Changed** | Containers were added, removed or resized. |
| **On Open State Changed** | The first user opened the container, or the last one closed it. Raised everywhere, so it can drive a lid animation. |
| **On Opened** | A user opened the container. Raised on the server. |
| **On Closed** | A user closed the container. Raised on the server. |
| **On Lock State Changed** | The inventory was locked or unlocked. Raised everywhere. |
| **On Quick Slots Changed** | A quick slot points to something else. |
| **On Recipe Learned** | The player has learned a recipe. Raised on the server and on the owning client. |
| **On Request Completed** | The server has answered one of the Request functions. Raised on the client that made the request. |

### Quartermaster Interactor

Finds what the player is looking at, highlights it, and listens for the interact, inventory and quick slot keys. Only exists on the machine of the player. It is created automatically for player-controlled actors that have an inventory, so there is no need to add it by hand unless its settings should differ from the project settings.

| Functions | Description |
| --- | --- |
| **Get Target** | What the interact key currently refers to. |
| **Get Target Info** (→ Info) | What a prompt for the current target should show. Returns false if there is no target. |
| **Get Hold Progress** | How far a key that has to be held has progressed, from 0 to 1. |
| **Is Alternate Held** | Whether the alternate key is held at the moment. |
| **Start Interact** | Same as pressing the interact key. |
| **Stop Interact** | Same as releasing the interact key. |
| **Set Alternate Held** (Held) | While the alternate key is held, interacting triggers the target's second action. |
| **Press Inventory Key** | Same as pressing the inventory key. |
| **Get Selected Quick Slot** | The quick slot that Use Selected Quick Slot refers to. -1 until the player selects one. |
| **Select Quick Slot** (Index) | Selects a quick slot without using it. -1 selects none. |
| **Cycle Quick Slot** (Step) | Selects the next quick slot that is not empty, or the previous one if Step is negative. Continues at the other end. |
| **Use Selected Quick Slot** | Uses what is in the selected quick slot. If none is selected yet, this selects the first one instead. |
| **Set Paused** (New Paused) | Stops looking for targets, for example during a cutscene or while a menu is open. |
| **Get Inventory** | The inventory of the player. |
| **Rebuild Input** | Applies changed key settings. |
| **Get Keys** (Binding, Player) | The keys that currently trigger a binding of the project settings. If it names an Enhanced Input action, these are the keys the player has mapped to it. |

| Event | Description |
| --- | --- |
| **On Target Changed** | The player is looking at something else. Target is null if there is nothing to interact with. |
| **On Inventory Key** | The inventory key was pressed. The built-in UI listens to this. |
| **On Quick Slot Selected** | Another quick slot was selected, for example with a gamepad. |

### Quartermaster Pickup

Fine-tunes how an actor is picked up. This component is optional: actors made from marked assets can be picked up without it. Add it to give a different item, a larger quantity, or to let the actor come back after a while.

| Property | Type | Description |
| --- | --- | --- |
| **Item** | Quartermaster Item | The item to give. Uses the item that belongs to the actor's class or mesh if empty. |
| **Quantity** | whole number | Units to give. |
| **Item Level** | whole number | Level of the item, which decides about random stats. |
| **Can Be Picked Up** | yes/no | Disable to prevent this particular actor from being picked up, even though its asset is marked. |
| **Hold Duration** | number | Seconds the interact key has to be held. |
| **Respawn Time** | number | Seconds until the actor can be picked up again. 0 removes the actor for good. |

| Functions | Description |
| --- | --- |
| **Get Item** | The item this actor stands for, taking the marks of its assets into account. |
| **Is Available** | False while the actor cannot be picked up, for example until it comes back. |

| Event | Description |
| --- | --- |
| **On Picked Up** | Raised on the server after the item was picked up. |

### Quartermaster Lid

Moves whatever is attached to it while somebody has the inventory of the actor open: the lid of a chest, a door, a drawer. Place it at the hinge, attach the movable mesh and set how far it turns or slides. All players see the movement.

| Property | Type | Description |
| --- | --- | --- |
| **Open Rotation** | rotation | How far the lid turns around this component when it opens. |
| **Open Offset** | vector | How far it slides, for drawers and sliding doors. |
| **Open Duration** | number | Seconds until the lid is open. |
| **Close Duration** | number | Seconds until the lid is closed. |
| **Open Sound** | sound | Played when the lid starts to open. |
| **Close Sound** | sound | Played when the lid falls shut. |

| Functions | Description |
| --- | --- |
| **Set Open** (New Open, Instantly) | Opens or closes the lid on this machine. Only needed for actors without an inventory, everything else happens on its own. |
| **Is Open** | True from the moment in which the lid starts to open until it starts to close. |

### Quartermaster Equipment Visuals

Shows equipped items on a character. Added automatically next to an inventory that has equipment slots. Add it yourself to pick a different mesh or to react to the created visuals.

| Property | Type | Description |
| --- | --- | --- |
| **Mesh Component Name** | name | Name of the skeletal mesh component that equipment is attached to. Uses the character's mesh, or the first one that is found, if empty. |

| Functions | Description |
| --- | --- |
| **Get Visual** (Item Id) | The mesh or the root component of the actor that shows an equipped item. |
| **Get Equipped Actor** (Slot Tag) | The actor that was spawned for the item in a slot, for example the weapon in the main hand. |
| **Set Target Mesh** (New Mesh) | Attaches all equipment to another mesh, for example after the character has changed its body. |
| **Set Equipment Hidden** (New Hidden) | Hides all equipment on this machine, for example in first person view. |
| **Refresh Visuals** | Removes all visuals and creates them again. |

| Event | Description |
| --- | --- |
| **On Visual Created** | Raised when an item appears on the character. Use it to change materials or to add effects. |

### Quartermaster Crafting

Makes items from recipes. On a character it offers everything that can be made by hand. On any other actor it is a crafting station that players use by interacting with it. Materials are taken when the order is placed and given back when it is cancelled.

| Property | Type | Description |
| --- | --- | --- |
| **Stations** | gameplay tags | What kind of station this is. A station can be several at once. Recipes without a station can be made everywhere. |
| **Offer Hand Recipes** | yes/no | Also offer recipes that can be made by hand. |
| **Only Recipes** | list of Quartermaster Recipe | Only offer these recipes. If empty, all recipes of the project that fit this station are offered. |
| **Display Name** | text | Name shown to players, for example "Forge". Uses the actor's name if empty. |
| **Speed Multiplier** | number | 2 makes everything in half the time. |
| **Max Jobs** | whole number | How many orders can be placed at the same time. They are worked off one after the other. |
| **Use Nearby Containers** | yes/no | Also take materials from containers nearby that the player may use. |
| **Container Radius** | number | How far away these containers can be. |
| **Work Sound** | sound | Played at this place each time the work on an item begins, for example the strokes of a hammer. |

| Functions | Description |
| --- | --- |
| **Get Recipes** (Crafter) | Recipes this component offers to a player, including those that are not possible right now. |
| **Can Craft** (Recipe, Crafter, Quantity) | Whether a recipe can be made here, and if not, why. |
| **Get Max Craftable** (Recipe, Crafter) | How often a recipe can be made with the materials at hand. |
| **Get Ingredient Status** (Recipe, Crafter, Quantity) | Available and required amount for each ingredient, in the order of the recipe. |
| **Craft** (Recipe, Crafter, Quantity) | Takes the materials and starts working. Server only; clients use Request Craft on their inventory. |
| **Cancel Job** (Job Id) | Stops an order and returns the materials that have not been used yet. Server only. |
| **Get Jobs** | All orders, the current one first. |
| **Get Job Progress** (Job Id) | Progress of the current item of a job, from 0 to 1. |
| **Get Station Name** | Name shown to players. |

| Event | Description |
| --- | --- |
| **On Queue Changed** | Raised everywhere when an order was placed, finished or cancelled. |
| **On Crafted** | Raised on the server for every finished item. Award experience here. |

### Quartermaster Vendor

Turns an actor into a shop. Players open it by interacting with the actor. The goods are kept in an inventory of their own, so a merchant can still have equipment and pockets. Prices are paid with items that have a Currency fragment.

| Property | Type | Description |
| --- | --- | --- |
| **Display Name** | text | Name shown to players, for example "Old Tom's Smithy". Uses the actor's name if empty. |
| **Open For Business** | yes/no | Close the shop for the moment, for example at night. |
| **Goods** | list of Vendor Good | Items that are always for sale. |
| **Random Goods** | Quartermaster Loot Table | Random goods in addition to the regular ones. They change with every delivery. |
| **Goods Level** | whole number | Level of the goods. |
| **Delivery Interval** | number | Seconds between deliveries that fill up the stock. 0 never delivers. |
| **Currency** | name | Currency this vendor accepts. Leave empty for the default currency of the project. |
| **Markup** | number | Price of an item for sale, relative to its value. |
| **Buy Ratio** | number | What the vendor pays for an item, relative to its value. Never more than what it would cost here. |
| **Supply Effect** | number | How strongly prices react to supply. At 0.5, an item that is almost sold out costs up to 50% more, and one the vendor has far too many of costs 50% less. 0 keeps prices fixed. |
| **Limited Money** | yes/no | The vendor only has a certain amount of money and cannot buy more than that. |
| **Starting Money** | whole number | Money the vendor has after each delivery, in the smallest denomination. |
| **Buys Items** | yes/no | Players can sell something here. |
| **Buys Only** | gameplay tag query | Only buy items that match this query. Leave empty to buy everything that can be sold. |
| **Buyback Slots** | whole number | How many of the last stacks a player sold can be bought back for the same price. |
| **Resells Items** | yes/no | Offer what players sold to other players once it can no longer be bought back, until the next delivery. |

| Functions | Description |
| --- | --- |
| **Get Stock** | The inventory that holds the goods. |
| **Get Vendor Name** | Name shown to players. |
| **Get Items For Sale** | Everything that is for sale right now. |
| **Get Buy Price** (Item, Customer, Quantity) | What a customer has to pay for units of an item. |
| **Get Sell Price** (Item, Customer, Quantity) | What a customer gets for units of an item. 0 if the vendor does not want it. |
| **Can Sell** (Customer, Item Id) | Whether the vendor would buy a stack, and if not, why. |
| **Can Buy** (Customer, Item Id, Quantity) | Whether a customer fulfills the conditions for buying an item. |
| **Has Unlimited Stock** (Item) | True if the vendor never runs out of an item. |
| **Get Buyback Items** (Customer) | What a customer can buy back, most recent first. |
| **Get Money** | Money the vendor has. Only meaningful if it is limited. |
| **Buy** (Customer, Item Id, Quantity, Expected Price) | Sells units of an item to a customer. Refused if it costs more than ExpectedPrice. Server only; clients use Request Buy. |
| **Sell** (Customer, Item Id, Quantity, Expected Price) | Buys units of an item from a customer. Refused if it pays less than ExpectedPrice. Server only; clients use Request Sell. |
| **Sell Junk** (Customer) | Sells everything the customer has marked as junk. |
| **Buy Back** (Customer, Item Id) | Returns something a customer has sold for the same price. Server only; clients use Request Buy Back. |
| **Restock** | Brings the regular goods and the money back to their normal amount and replaces everything else that is for sale. |
| **Set Goods** (New Goods) | Replaces the regular goods. |

| Functions that can be overridden | Description |
| --- | --- |
| **Get Price Multiplier** (Item, Customer, Customer Buys) | Changes prices for certain customers, for example depending on their reputation. Override it in a Blueprint child. |

| Event | Description |
| --- | --- |
| **On Vendor Changed** | Goods, prices or the list of items to buy back have changed. Raised everywhere. |
| **On Traded** | Something was sold or bought. Raised on the server. |

### Quartermaster Abilities

Connects an inventory with the Gameplay Ability System: equipped items grant their abilities, effects and tags, stat bonuses become attributes, and stat changes caused by items become gameplay effects.

Works on the server and is created automatically for characters with an inventory and an ability system component. Add it next to the inventory yourself only if a character needs other effects than the ones in the project settings.

| Property | Type | Description |
| --- | --- | --- |
| **Equipment Effect** | gameplay effect class | Turns stat bonuses into attributes. Uses the effect of the project settings if this is empty. |
| **Stat Change Effects** | map of gameplay tag to gameplay effect | Applied when an item changes a stat. Stats that are not listed use the project settings. |

| Functions | Description |
| --- | --- |
| **Get Inventory** | The inventory that is connected. |
| **Get Ability System** | The ability system component that currently receives everything. |

## Assets

### Quartermaster Item

Describes one type of item. Creating an item definition for an asset is what marks that asset as inventory-compatible: right-click any asset in the Content Browser and choose "Mark as Inventory Item". Assets without a definition cannot be picked up or stored.

| Property | Type | Description |
| --- | --- | --- |
| **Inventory Compatible** | yes/no | Turns the mark off without deleting any settings. While disabled, the item cannot be picked up or added to inventories. |
| **Source Assets** | list of any asset | The assets this item stands for: meshes, actor Blueprints, textures or anything else. Every actor in the world that is made from one of them can be picked up as this item. |
| **Include Child Blueprints** | yes/no | Blueprints derived from a marked Blueprint count as marked too, unless they have an item of their own. |
| **Item Id** | name | Identifies the item in save games. Never change it once players have saves. |
| **Display Name** | text | Name shown to players. |
| **Description** | text | Text in the tooltip. |
| **Icon** | texture | Picture shown in inventories. Its proportions should match the grid size. |
| **Category** | gameplay tag | Decides about symbols, filters and the order when sorting. |
| **Rarity** | gameplay tag | Decides about the color, and multiplies the value. |
| **Tags** | gameplay tags | Additional tags for filters, recipes and your own logic. |
| **Max Stack Size** | whole number | How many units fit into one stack. |
| **Max Carried** | whole number | How many units one inventory may hold in total. 0 means unlimited. Use 1 for unique items. |
| **Weight** | number | Weight of one unit. |
| **Volume** | number | Volume of one unit in liters. Only matters for containers that limit volume. |
| **Grid Size** | columns, rows | Width and height in grid cells. |
| **Grid Shape** | list of text | Optional irregular outline for grids, one text row per grid row. '#' marks a covered cell, anything else is free. For example "##" and "#." describe an L shape. Leave empty to cover the whole grid size. |
| **Can Rotate** | yes/no | Players can turn the item in grids. |
| **Base Value** | whole number | Value of one unit in the smallest currency denomination. |
| **Can Drop** | yes/no | Players can drop it into the world. |
| **Can Trade** | yes/no | Players can offer it to other players. |
| **Can Sell** | yes/no | Vendors buy it. |
| **Can Destroy** | yes/no | Players can destroy it. |
| **Binding** | Bind Rule | When the item is tied to a player. Nobody else can take it from then on. |
| **Drop Mode** | Drop Mode | What appears in the world when the item is dropped. |
| **World Mesh** | any asset | Mesh of the pickup, filled in when a mesh or an actor with a mesh is marked. A generic parcel is shown if it is empty. |
| **World Actor Class** | actor class | Actor to spawn when the item is dropped, filled in when an actor Blueprint is marked. |
| **World Scale** | vector | Size of the mesh or the actor in the world. |
| **Auto Pickup** | yes/no | Collected by walking near it, without pressing a key. |
| **Despawn Time** | number | Seconds until a dropped item disappears. 0 uses the project setting, negative values keep it forever. |
| **Pickup Sound** | sound | Uses the sound of the project settings if empty. |
| **Drop Sound** | sound | Uses the sound of the project settings if empty. |
| **Fragments** | list of Item Fragment | Everything the item can do beyond being stored: equip, use, break, spoil, hold other items, and more. |

| Functions | Description |
| --- | --- |
| **Find Fragment** (Fragment Class) | The settings of a fragment, or None if the item does not have it. |
| **Get Max Stack Size** | Maximum stack size, taking into account that items with individual data never stack. |
| **Get Rarity Color** | The color of the rarity in the project settings. |
| **Get Item Id** | The stable id used in save games. Falls back to the asset name. |

### Quartermaster Inventory Profile

A reusable inventory layout, for example "Small Chest" or "Player". Assign it to any number of inventory components.

| Property | Type | Description |
| --- | --- | --- |
| **Layout** | Inventory Layout | The containers of the inventory. |

### Quartermaster Loot Table

Random items for chests, enemies and loot boxes.

| Property | Type | Description |
| --- | --- | --- |
| **Pools** | list of Loot Pool | Every pool is rolled on its own. |

| Functions | Description |
| --- | --- |
| **Roll** (Level, Luck, Seed, Looter) | Rolls the table. |

### Quartermaster Recipe

Turns items into other items. Crafting components find all recipes of the project by themselves.

| Property | Type | Description |
| --- | --- | --- |
| **Display Name** | text | Uses the name of the first result if empty. |
| **Description** | text | Additional information for players. |
| **Icon** | texture | Uses the icon of the first result if empty. |
| **Ingredients** | list of Ingredient | What is needed. |
| **Results** | list of Recipe Result | What is produced. The first one is the main result. |
| **Craft Time** | number | Seconds needed to make it once. 0 makes it immediately. |
| **Station** | gameplay tag | Kind of station that is needed, for example a forge. Leave empty for things that can be made by hand. |
| **Known From Start** | yes/no | Disable for recipes that have to be learned first, for example from a book. |
| **Requirements** | list of Item Condition | Conditions the crafting character must meet, such as a skill. |

| Functions | Description |
| --- | --- |
| **Get Recipe Name** | Name shown to players. |
| **Get Main Result** | The item shown in tooltips. |

### Quartermaster Item Set

A set of items that belong together. Items join a set through their Set Piece fragment.

| Property | Type | Description |
| --- | --- | --- |
| **Display Name** | text | Name shown to players. |
| **Piece Count** | whole number | Total number of pieces, shown in the tooltip. |
| **Bonuses** | list of Set Bonus | Bonuses add up: every entry whose piece count is reached is active. |

### Quartermaster UI Theme

The look of the built-in UI. Duplicate one of the included themes, or create a new one, and choose it in the project settings.

| Property | Type | Description |
| --- | --- | --- |
| **Backdrop** | color | Covers the game while the inventory is open. |
| **Panel** | color | Background of panels. |
| **Panel Outline** | color | Border of panels. |
| **Slot** | color | Background of slots. |
| **Slot Outline** | color | Border of slots. |
| **Button** | color | Background of buttons. |
| **Accent** | color | The slot under the cursor, selected tabs and the most important buttons. |
| **Accent Text** | color | Text on top of the accent color. |
| **Text** | color | Text on panels and slots. |
| **Muted Text** | color | Less important text. |
| **Overlay Text** | color | Text outside of the panels, directly on top of the game, and numbers on top of item icons. |
| **Positive** | color | Improvements, and actions that are possible. |
| **Negative** | color | Disadvantages, and actions that are not possible. |
| **Warning** | color | Things that need attention, such as a worn item. |
| **Backdrop Blur** | number | How much the game is blurred while the inventory is open. |
| **Panel Radius** | number | Rounding of the corners of panels. |
| **Panel Padding** | number | Space between the border of a panel and its content. |
| **Slot Radius** | number | Rounding of the corners of slots. |
| **Slot Size** | number | Width and height of a slot. |
| **Slot Spacing** | number | Space between slots. |
| **Button Radius** | number | Rounding of the corners of buttons. |
| **Panel Texture** | texture | Optional background for panels. It is tinted with the panel color. |
| **Panel Texture Margin** | margin | The part of the panel texture that is not stretched, as a fraction of its size. |
| **Slot Texture** | texture | Optional background for slots. It is tinted with the slot color. |
| **Title Font** | font | Titles of panels. |
| **Heading Font** | font | Names of containers and items. |
| **Body Font** | font | Normal text. |
| **Small Font** | font | Notes and labels. |
| **Number Font** | font | Quantities on top of icons. |
| **Icons** | map of UI Icon to texture | White symbols, which are tinted when they are used. |
| **Category Icons** | map of gameplay tag to texture | Symbols of the item categories. Add your own categories here. |
| **Open Sound** | sound | The inventory opens. |
| **Close Sound** | sound | The inventory closes. |
| **Click Sound** | sound | A button is pressed. |
| **Grab Sound** | sound | An item is picked up with the cursor. |
| **Place Sound** | sound | An item is put down. |
| **Equip Sound** | sound | An item without a sound of its own is put on. |
| **Money Sound** | sound | Something was bought or sold. |
| **Error Sound** | sound | Something is not possible. |

## Fragments

What an item can do. Added to the list **Fragments** of an item.

### QMItemFragment

A piece of behavior or data that is added to an item type. Everything beyond the basics of an item is a fragment: being equippable, usable, breakable, perishable, a bag, and so on. Fragments are shared by all copies of the item and never change at runtime; values that differ between copies live in FQMItemState.

Derive from this class in Blueprint or C++ to add your own.

| Functions that can be overridden | Description |
| --- | --- |
| **Get Tooltip Lines** (Item) | Return extra tooltip lines for a copy of the item. |
| **On Equipped** (Inventory, Item, Slot Tag) | The item was put on. Called on the server. |
| **On Unequipped** (Inventory, Item, Slot Tag) | The item was taken off. Called on the server. |

### Equippable

Lets the item be worn or wielded.

| Property | Type | Description |
| --- | --- | --- |
| **Slots** | gameplay tags | Slots the item can go into. One matching slot is enough. |
| **Blocked Slots** | gameplay tags | Slots that must stay empty while the item is equipped, for example the off hand for a two-handed sword. |
| **Requirements** | list of Item Condition | Conditions the wearer must meet. |
| **Granted Tags** | gameplay tags | Tags the wearer's inventory reports while the item is equipped. |
| **Equipped Mesh** | any asset | Mesh shown on the character. Uses the item's world mesh if empty. |
| **Equipped Actor Class** | actor class | Spawn this actor instead of showing a mesh, for example a weapon with its own logic. |
| **Attach Socket** | name | Socket or bone to attach to. Uses the slot's socket if empty. |
| **Attach Transform** | transform | Position, rotation and scale relative to the socket. |
| **Follow Character Pose** | yes/no | Animate a skeletal mesh together with the character, as needed for clothing and armor. |
| **Hide When Equipped** | yes/no | Hide the item on the character, for example for rings. |
| **Equip Sound** | sound | Played when the item is put on. |

### Stats

Stats granted while the item is equipped or socketed, both fixed and randomly rolled.

| Property | Type | Description |
| --- | --- | --- |
| **Modifiers** | list of Stat Modifier | Granted by every copy. |
| **Growth Per Level** | number | Additive modifiers grow by this fraction per item level. 0.1 adds 10% per level. |
| **Random Modifiers** | list of Affix Roll | Modifiers to choose from when a new copy is created. Each one is used at most once per copy. |
| **Min Random Modifiers** | whole number | Every copy has at least this many random modifiers. |
| **Max Random Modifiers** | whole number | Every copy has at most this many, plus those of its rarity. |

### Usable

Lets the item be used: eaten, drunk, read, activated or applied to another item.

| Property | Type | Description |
| --- | --- | --- |
| **Verb** | text | The word shown for the action, for example "Drink". Defaults to "Use". |
| **Effects** | list of Item Effect | What happens when the item is used. |
| **Consume Quantity** | whole number | Units consumed by each use. 0 makes the item reusable. Ignored while the item still has charges. |
| **Max Charges** | whole number | Number of uses before a unit is consumed. 0 disables charges. |
| **Cooldown** | number | Seconds before the item can be used again. |
| **Cooldown Group** | gameplay tag | Items with the same group share their cooldown. |
| **Requirements** | list of Item Condition | Conditions the user must meet. |
| **Requires Target Item** | yes/no | The item must be applied to another item, such as a whetstone to a sword. |
| **Use On Pickup** | yes/no | Use the item the moment it is picked up instead of storing it, for example a health orb. |
| **Use Sound** | sound | Played when the item is used. |

### Durability

Gives the item durability that wears down.

| Property | Type | Description |
| --- | --- | --- |
| **Max Durability** | number | Durability of a copy in perfect condition. |
| **Starting Fraction** | min, max | New copies start with a random share of the maximum in this range. |
| **When Broken** | Break Behavior | What happens when nothing is left. |
| **Broken Item** | Quartermaster Item | What the item turns into. |
| **Wear Per Use** | number | Durability lost each time the item is used. |
| **Max Loss On Repair** | number | Each repair lowers the maximum by this fraction of the repaired amount. 0 allows unlimited repairs. |
| **Repair Cost** | list of Item Quantity | Materials needed to repair the item from zero to full. Partial repairs cost proportionally less. |
| **Value Loss** | number | How much durability affects the value of the item. 1 makes a broken item worthless. |

### Perishable

Makes the item spoil over time.

| Property | Type | Description |
| --- | --- | --- |
| **Shelf Life** | number | Seconds until a fresh copy is spoiled, at a decay rate of 1. |
| **Spoils Into** | Quartermaster Item | What the item turns into when it spoils. It disappears if nothing is set. |
| **Stack Different Ages** | yes/no | Stack copies of different age and average their remaining shelf life. If disabled, only equally fresh copies stack. |
| **Decays In World** | yes/no | The item keeps aging while it lies in the world. |

### Bag

Turns the item into a bag with its own space. The contents travel with the item.

| Property | Type | Description |
| --- | --- | --- |
| **Container** | Container Config | The space inside. Its tag is always `Quartermaster.Container.Contents`. |
| **Allow Nested Bags** | yes/no | Allow bags inside this bag. |

### Sockets

Lets other items, such as gems or attachments, be mounted on this one. Their stats add to the item's own.

| Property | Type | Description |
| --- | --- | --- |
| **Sockets** | list of Slot Definition | One entry per socket. Use the filter of each socket to decide what fits. |
| **Permanent** | yes/no | Mounted items cannot be taken out again. |

### Capacity Bonus

Enlarges the inventory while the item is equipped, or simply while it is carried.

| Property | Type | Description |
| --- | --- | --- |
| **Bonuses** | list of Capacity Modifier | One entry for each container that gets larger. |
| **Only When Equipped** | yes/no | Only grant the bonus while the item is equipped. |

### Currency

Makes the item count as money.

| Property | Type | Description |
| --- | --- | --- |
| **Currency Name** | name | Coins of the same family convert into each other. Leave empty for the default currency. |
| **Unit Value** | whole number | Worth of one unit in the smallest denomination. For example copper 1, silver 100, gold 10000. |
| **Short Name** | text | Name of the coin in an amount, such as "Gold" in "12 Gold, 5 Silver". Leave empty to use the name of the item. |

### Key

Opens locked containers.

| Property | Type | Description |
| --- | --- | --- |
| **Opens** | gameplay tags | Locks this key opens. A parent tag opens every lock below it. |
| **Consumed** | yes/no | The key is used up when it opens something. |

### Set Piece

Makes the item part of a set that grants bonuses when several pieces are equipped.

| Property | Type | Description |
| --- | --- | --- |
| **Set** | Quartermaster Item Set | The set the item belongs to. |

### Salvageable

Lets the item be dismantled into materials.

| Property | Type | Description |
| --- | --- | --- |
| **Materials** | list of Item Quantity | What the item consists of. |
| **Yield** | number | Fraction of each material that is recovered from an item in perfect condition. |
| **Scale With Durability** | yes/no | Worn items yield proportionally less. |

### Readable

Text that can be read from the inventory, such as a letter or a book.

| Property | Type | Description |
| --- | --- | --- |
| **Pages** | list of text | One entry per page. |

### Abilities

Grants abilities and applies gameplay effects while the item is equipped, or mounted on an equipped item. The character needs an ability system component.

| Property | Type | Description |
| --- | --- | --- |
| **Abilities** | list of Granted Ability | The source object of the granted abilities is the item definition. Get Item Of Ability finds the item itself. |
| **Effects** | list of gameplay effect | Applied with the level of the item, and removed when it is taken off. The stats of the item are passed as Set By Caller with tags such as `SetByCaller.Quartermaster.Stat.Attack`. |

## Effects

What happens when an item is used. Added to the list **Effects** of the fragment *Usable*.

### QMItemEffect

Something that happens on the server when an item is used. Create your own in Blueprint or C++.

| Functions that can be overridden | Description |
| --- | --- |
| **Can Apply** (Context) | Checked before anything is consumed. If any effect returns false, the item is not used. |
| **Apply** (Context) | What happens. Called on the server. |
| **Get Description** | Shown in the tooltip, for example "Restores 50 health". |

### Modify Stat

Changes a stat such as health on the user. The change is offered to the user and its components through IQMStatReceiver, and announced through the inventory's OnStatEffect event, so it works with any health system.

| Property | Type | Description |
| --- | --- | --- |
| **Stat** | gameplay tag | The stat to change, for example Health. |
| **Amount** | number | How much it changes. Negative values take something away. |
| **Duration** | number | Spread the amount over this many seconds. 0 applies it at once. |

### Damage User

Applies engine damage to the user, for poisons and cursed items.

| Property | Type | Description |
| --- | --- | --- |
| **Damage** | number | Amount of damage. |

### Give Items

Gives items or rolls a loot table. Turns an item into a loot box, a coin purse or a seed packet.

| Property | Type | Description |
| --- | --- | --- |
| **Items** | list of Item Quantity | What the user always receives. |
| **Loot Table** | Quartermaster Loot Table | Random items in addition. |

### Spawn Actor

Spawns an actor in front of the user, for example a placed campfire or a thrown grenade.

| Property | Type | Description |
| --- | --- | --- |
| **Actor Class** | actor class | The actor to spawn. |
| **Relative Transform** | transform | Where to spawn, relative to the user. |
| **Snap To Ground** | yes/no | Move the spawn point down onto the ground. |

### Repair

Restores durability, either of the item it is used on or of everything the user has equipped.

| Property | Type | Description |
| --- | --- | --- |
| **Amount** | number | Durability that is restored. |
| **All Equipped** | yes/no | Repair all equipped items instead of a single target. |

### Expand Inventory

Permanently enlarges the user's inventory.

| Property | Type | Description |
| --- | --- | --- |
| **Bonus** | Capacity Modifier | Source is filled in automatically and adds up with each use. |

### Learn Recipes

Teaches the user crafting recipes.

| Property | Type | Description |
| --- | --- | --- |
| **Recipes** | list of Quartermaster Recipe | The recipes to learn. |

### Upgrade Item

Improves the item it is used on: raises its level, adds modifiers or rolls its random stats again.

| Property | Type | Description |
| --- | --- | --- |
| **Levels** | whole number | Levels to add to the item. |
| **Max Level** | whole number | Items at this level cannot be improved any further. 0 means there is no limit. |
| **Added Modifiers** | list of Stat Modifier | Added to the item's own modifiers. |
| **Reroll Random Stats** | yes/no | Throws away the item's random modifiers and rolls new ones. |
| **Item Tags** | gameplay tags | Only works on items with one of these tags. Leave empty to allow all items that can be equipped. |

### Call Function

Calls a Blueprint or C++ function on the user or one of its components by name. The function may take no parameter, or a single number that receives Magnitude. Connects items to existing code without writing a new effect.

| Property | Type | Description |
| --- | --- | --- |
| **Function Name** | name | Name of the function, as it appears in the Blueprint or in the code. |
| **Magnitude** | number | Passed to the function if it has a number as its parameter. |
| **Description** | text | Shown in the tooltip. |

### Apply Gameplay Effect

Applies a gameplay effect to whoever uses the item.

| Property | Type | Description |
| --- | --- | --- |
| **Effect** | gameplay effect class | The effect to apply. |
| **Level** | number | 0 uses the level of the item. |
| **Magnitudes** | map of gameplay tag to number | Values for modifiers of the effect that use Set By Caller. |
| **Description** | text | Shown in the tooltip. |

### Activate Ability

Activates an ability. It is granted for a single use if the character does not have it.

| Property | Type | Description |
| --- | --- | --- |
| **Ability** | gameplay ability class | The ability to activate. |
| **Level** | whole number | 0 uses the level of the item. |
| **Description** | text | Shown in the tooltip. |

### Send Gameplay Event

Sends a gameplay event to the character. The item definition is its optional object.

| Property | Type | Description |
| --- | --- | --- |
| **Event Tag** | gameplay tag | Identifies the event. |
| **Magnitude** | number | Passed along with the event. |
| **Description** | text | Shown in the tooltip. |

## Conditions

Used in all lists of conditions and requirements.

### QMItemCondition

A yes/no check that can be attached to equipment, usable items, recipes, loot and containers. Create your own in Blueprint or C++ by overriding IsMet.

| Functions that can be overridden | Description |
| --- | --- |
| **Is Met** (Actor, Inventory) | Return whether the actor fulfills the condition. |
| **Get Requirement Text** | Shown to the player when the check fails, for example "Requires level 10". |

### Has Item

Requires a number of items to be in the inventory.

| Property | Type | Description |
| --- | --- | --- |
| **Item** | Quartermaster Item | The item that has to be in the inventory. |
| **Quantity** | whole number | How many units are needed. |

### Has Gameplay Tags

Requires the actor to own gameplay tags. Works with every actor that implements the gameplay tag asset interface.

| Property | Type | Description |
| --- | --- | --- |
| **Required Tags** | gameplay tags | All of these are needed. |
| **Blocked Tags** | gameplay tags | None of these may be there. |
| **Requirement Text** | text | Overrides the automatically generated text. |

### Equipment Stat At Least

Requires the total of a stat from all equipped items to reach a value.

| Property | Type | Description |
| --- | --- | --- |
| **Stat** | gameplay tag | The stat to check, including all bonuses of the equipment. |
| **Min Value** | number | The lowest value that is sufficient. |

### Any Of / None Of

Combines other conditions.

| Property | Type | Description |
| --- | --- | --- |
| **None Of** | yes/no | If set, the group passes only when none of the conditions is met. Otherwise one of them is enough. |
| **Conditions** | list of Item Condition | The conditions to combine. |

### Attribute At Least

Requires an attribute to have at least a certain value, for example a strength of 12.

| Property | Type | Description |
| --- | --- | --- |
| **Attribute** | attribute | The attribute to check. |
| **Minimum** | number | The lowest value that is sufficient. |
| **Use Base Value** | yes/no | Ignores temporary bonuses, so that equipment cannot meet its own requirements. |
| **Display Name** | text | Name of the attribute in messages. Uses the name of the attribute itself if this is empty. |

### Has Ability System Tags

Checks the tags of the ability system component, including those granted by active effects.

| Property | Type | Description |
| --- | --- | --- |
| **Required Tags** | gameplay tags | All of these are needed. |
| **Blocked Tags** | gameplay tags | None of these may be there. |
| **Description** | text | Shown to the player, for example "Requires the class Mage". |

## Container rules

Added to the list **Rules** of a container.

### QMContainerRule

Decides what may enter or leave a container and who may use it. Attach rules to a container's settings. Create your own in Blueprint or C++; every function that is not overridden allows everything.

| Functions that can be overridden | Description |
| --- | --- |
| **Can Insert** (Inventory, Item, Slot Index) | May this item be placed into the container? |
| **Can Remove** (Inventory, Item) | May this item be taken out of the container? |
| **Can Access** (Inventory, User, Access) | May this actor use the container at all? |

### Limit Per Item Type

Limits how many units of the same item type a container can hold.

| Property | Type | Description |
| --- | --- | --- |
| **Max Stacks Per Item** | whole number | How many stacks of the same item fit in. |

### Access Requires Conditions

Only lets actors use the container that meet a list of conditions.

| Property | Type | Description |
| --- | --- | --- |
| **Conditions** | list of Item Condition | All of them have to be met. |
| **Allow Viewing** | yes/no | If enabled, anyone may look inside, and the conditions only apply to moving items. |

### One Way

Makes the container take-only or deposit-only, for example a donation box or a reward chest.

| Property | Type | Description |
| --- | --- | --- |
| **Deposit Only** | yes/no | Enabled: items can only be put in. Disabled: items can only be taken out. |

## Settings of containers

### Inventory Layout

The complete shape of an inventory: its containers and the limits that apply to all of them together.

| Field | Type | Description |
| --- | --- | --- |
| **Containers** | list of Container Config | The containers of the inventory, in the order in which they are shown. |
| **Max Carry Weight** | number | Maximum weight that can be carried in total. 0 means unlimited. |
| **Allow Overweight** | yes/no | If enabled, items can still be added beyond the carry limit, and the encumbrance levels take effect. |
| **Encumbrance Levels** | list of Encumbrance Level | Penalties for carrying a lot. The highest level that is reached applies. |
| **Quick Slot Count** | whole number | Number of quick slots. A quick slot points to an item and lets the player use it with one key. |

### Container Config

Settings of one container. An inventory can have any number of them.

| Field | Type | Description |
| --- | --- | --- |
| **Tag** | gameplay tag | Identifies the container within its inventory. Must be unique there. |
| **Display Name** | text | Name shown to players. |
| **Layout** | Container Layout | How the items are arranged. |
| **Slot Count** | whole number | Number of slots. For lists this is the maximum number of stacks, where 0 means unlimited. |
| **Columns** | whole number | Width of the grid. |
| **Rows** | whole number | Height of the grid. |
| **Named Slots** | list of Slot Definition | Gives the first slots a meaning of their own, such as Head or Main Hand. |
| **Is Equipment** | yes/no | Items in this container count as equipped: they show up on the character and grant their stats. |
| **Max Weight** | number | Maximum total weight of the contents. 0 means unlimited. |
| **Max Volume** | number | Maximum total volume of the contents, in liters. 0 means unlimited. |
| **Weight Multiplier** | number | How much of the contents' weight is passed on to whoever carries this container. 0 makes it weightless, like a bag of holding. |
| **Stack Size Multiplier** | number | Makes stacks in this container larger or smaller than the item type allows elsewhere. |
| **Stack Size Override** | whole number | Fixed maximum stack size for everything in this container. 0 uses the item type's own size. |
| **Accepts** | gameplay tag query | Only items that match this query are accepted. Leave empty to accept everything. |
| **Rejects** | gameplay tags | Items with any of these tags are refused. |
| **Rules** | list of Container Rule | Additional checks, including your own. |
| **Decay Rate** | number | How fast perishable items age in here. 1 is normal, 0.25 is a refrigerator, 0 stops time. |
| **Auto Place Priority** | whole number | When items are added without naming a container, containers with a higher priority are tried first. Negative values are never used automatically. |
| **Allow Insert** | yes/no | If disabled, items can be taken out but not put in by players. |
| **Exclude From Bulk Actions** | yes/no | Leaves this container out of "take all", "store all" and similar bulk actions. |
| **Hidden In UI** | yes/no | Does not show the container in the built-in UI. |

### Slot Definition

Describes one particular slot of a container, for example the helmet slot.

| Field | Type | Description |
| --- | --- | --- |
| **Slot Tag** | gameplay tag | For equipment: what kind of slot this is. Items go into slots whose tag they list. Several slots may share a tag, for example two rings. |
| **Display Name** | text | Name shown to players. |
| **Accepts** | gameplay tag query | Only items that match this query may be placed here. Leave empty to accept everything the container accepts. |
| **Empty Icon** | texture | Shown while the slot is empty. |
| **Attach Socket** | name | Socket or bone that items worn in this slot attach to, unless the item names one itself. |

### Capacity Modifier

A temporary or permanent change to the size of a container, for example from wearing a backpack.

| Field | Type | Description |
| --- | --- | --- |
| **Source Item** | item id | The item that grants this bonus. Not set for bonuses that were added by code. |
| **Source** | name | Identifies the modifier so it can be replaced or removed. |
| **Container** | gameplay tag | The container that gets larger. |
| **Bonus Slots** | whole number | Additional slots. Not used by grids. |
| **Bonus Rows** | whole number | Extra rows for grid containers. |
| **Bonus Container Weight** | number | Extra weight limit of the container. |
| **Bonus Carry Weight** | number | Extra weight the whole inventory can carry. |

### Encumbrance Level

What carrying too much does to a character.

| Field | Type | Description |
| --- | --- | --- |
| **Weight Fraction** | number | Applies once the carried weight exceeds this fraction of the carry limit. |
| **Speed Multiplier** | number | Multiplies the walking speed of characters. |
| **Display Name** | text | Shown to players, for example "Overloaded". |

## Data

### Operation Result

Result of an inventory operation.

| Field | Type | Description |
| --- | --- | --- |
| **Code** | Result | Whether it worked, or why it did not. |
| **Requested** | whole number | How many units the caller asked for. |
| **Processed** | whole number | How many units were actually processed. |
| **Item Id** | item id | The stack that was created or affected, when there is a single one. |
| **Detail** | text | Optional text that explains a failure in more detail than Code does. |

### Item Instance

A stack of items: what it is, how many there are, and the state shared by every unit in the stack.

| Field | Type | Description |
| --- | --- | --- |
| **Id** | item id | Identifies this stack for as long as it exists, including while it moves between inventories. |
| **Definition** | Quartermaster Item | What kind of item it is. |
| **Quantity** | whole number | Units in the stack. |
| **Flags** | whole number | Markers such as Favorite. Use Has Item Flag to check them. |
| **Acquisition Order** | whole number | Counts up with every item an inventory receives. Used to sort by newest. |
| **State** | Item State | What distinguishes this stack from others of the same item. |

### Item State

Everything about an item that can differ between two copies of the same item type.

| Field | Type | Description |
| --- | --- | --- |
| **Stats** | list of Stat | Numeric per-instance values such as durability and charges. |
| **Affixes** | list of Stat Modifier | Modifiers that were rolled for this particular copy. |
| **Tags** | gameplay tags | Tags that apply to this copy only. |
| **Custom Data** | list of Custom Value | Your own data. |
| **Custom Name** | text | A name given by the player. |
| **Bound To** | text | Identity of the player this copy is bound to. Empty if it is not bound. |
| **Level** | whole number | Level of this copy. Decides about random stats and about their growth. |
| **Shelf Life** | Shelf Life | How long the item stays fresh. |

### Inventory Entry

An item stack together with its position in the inventory.

| Field | Type | Description |
| --- | --- | --- |
| **Item** | Item Instance | The stack itself. |
| **Slot** | Slot Ref | Where it is. In grids, this is the upper left cell. |
| **Rotation** | whole number | Clockwise quarter turns, for items in grids. |

### Slot Ref

The position of an item: a container and a slot in it. For grids the index is the top-left cell, counted row by row.

| Field | Type | Description |
| --- | --- | --- |
| **Container** | Container Id | The container of the slot. |
| **Index** | whole number | Position within the container, counted from 0. Grids are counted row by row. |

### Container Id

Identifies one compartment of an inventory: either a top-level container or the inside of a bag or socketed item.

| Field | Type | Description |
| --- | --- | --- |
| **Tag** | gameplay tag | Which container this is, for example `Quartermaster.Container.Main`. |
| **Owner Item** | item id | For containers that live inside an item (bags, sockets), the id of that item. Not set for top-level containers. |

### Item Query

Describes a set of items. Every field that is set narrows the result; an empty query matches everything.

| Field | Type | Description |
| --- | --- | --- |
| **Item** | Quartermaster Item | A particular item. |
| **Tags** | gameplay tag query | Matches the item's tags, category and rarity as well as the tags of the individual copy. |
| **Any Tags** | gameplay tags | The item must have at least one of these tags. |
| **Min Rarity** | gameplay tag | Only items of this rarity or a higher one. |
| **Name Contains** | text | Matches parts of the item's name, ignoring case. |
| **Required Flags** | whole number | Only items that have all of these markers. |
| **Excluded Flags** | whole number | Only items that have none of these markers. |

### Stat Modifier

A change that an item applies to a stat of whoever has it equipped.

| Field | Type | Description |
| --- | --- | --- |
| **Stat** | gameplay tag | The stat that is changed. |
| **Operation** | Modifier Op | How the value is applied. |
| **Value** | number | 0.1 is 10% for the operation Percent. 1.1 is 10% more for the operation Multiply. |

### Affix Roll

A modifier that may be rolled when an item is created.

| Field | Type | Description |
| --- | --- | --- |
| **Stat** | gameplay tag | The stat that is changed. |
| **Operation** | Modifier Op | How the value is applied. |
| **Min Value** | number | Lowest value that can be rolled. |
| **Max Value** | number | Highest value that can be rolled. |
| **Round To** | number | Rolled values are rounded to a multiple of this. 0 disables rounding. |
| **Weight** | number | Chance relative to the other affixes of the item. |
| **Min Level** | whole number | Only roll on items of at least this level. |

### Loot Pool

A group of entries that is rolled independently of the other groups.

| Field | Type | Description |
| --- | --- | --- |
| **Name** | name | Only for your own orientation. |
| **Chance** | number | Chance that this pool gives anything at all. 1 is always. |
| **Min Rolls** | whole number | How many entries are drawn. |
| **Max Rolls** | whole number | Upper limit if the number of draws is random. |
| **Nothing Weight** | number | Weight of drawing nothing. |
| **Allow Duplicates** | yes/no | Allows the same entry to be drawn more than once. |
| **Give All** | yes/no | Gives every entry once instead of drawing. Use it for guaranteed loot. |
| **Entries** | list of Loot Entry | What can be drawn. |

### Loot Entry

One possible result of a roll.

| Field | Type | Description |
| --- | --- | --- |
| **Item** | Quartermaster Item | The item to give. |
| **Table** | Quartermaster Loot Table | Rolls another table instead of giving an item. |
| **Weight** | number | Chance relative to the other entries of the pool. An entry with weight 2 is twice as likely as one with weight 1. |
| **Min Quantity** | whole number | Least number of units. |
| **Max Quantity** | whole number | Largest number of units. |
| **Weight Per Luck** | number | Each point of luck adds this fraction to the weight. Use it for rare entries, so that luck shifts the odds towards them. |
| **Min Level** | whole number | Only available from this level on. |
| **Max Level** | whole number | Not available above this level. 0 means no limit. |
| **Conditions** | list of Item Condition | Conditions the looting player must meet. Ignored if the loot is rolled without a player. |

### Ingredient

Something a recipe needs.

| Field | Type | Description |
| --- | --- | --- |
| **Item** | Quartermaster Item | The required item. |
| **Any Item With Tag** | gameplay tag | Accepts any item with this tag instead of one particular item, for example any kind of wood. |
| **Quantity** | whole number | Units needed each time the recipe is made. |
| **Is Tool** | yes/no | The item only has to be there and is not used up, for example a hammer. |
| **Tool Wear** | number | Durability a tool loses each time the recipe is made. |

### Recipe Result

Something a recipe produces.

| Field | Type | Description |
| --- | --- | --- |
| **Item** | Quartermaster Item | What is produced. |
| **Quantity** | whole number | Units produced each time the recipe is made. |
| **Chance** | number | Probability that this result is produced. Use it for by-products. |

### Vendor Good

An item that a vendor regularly has for sale.

| Field | Type | Description |
| --- | --- | --- |
| **Item** | Quartermaster Item | What is for sale. |
| **Quantity** | whole number | Units in stock after each delivery. |
| **Unlimited** | yes/no | Never runs out. |
| **Fixed Price** | whole number | Fixed price per unit. 0 calculates the price from the value of the item. |
| **Conditions** | list of Item Condition | What a customer must fulfill to buy it, for example a reputation. |

### Set Bonus

The bonus for wearing a number of pieces of a set.

| Field | Type | Description |
| --- | --- | --- |
| **Required Pieces** | whole number | Number of pieces that have to be worn. |
| **Description** | text | Additional text in the tooltip, for example what the granted tags do. |
| **Modifiers** | list of Stat Modifier | Bonuses to stats. |
| **Granted Tags** | gameplay tags | Tags the wearer's inventory reports while the bonus is active. |

### Interaction Info

What a player can do with an actor, and how the prompt describes it.

| Field | Type | Description |
| --- | --- | --- |
| **Action** | text | What the interact key does, for example "Open". |
| **Alternate Action** | text | What the interact key does while the alternate key is held. Empty if there is no second action. |
| **Name** | text | Name of the target, for example "Iron Sword". |
| **Detail** | text | Additional information, for example why the interaction is not possible at the moment. |
| **Item** | Quartermaster Item | The item that would be picked up, if there is one. |
| **Quantity** | whole number | How many units would be picked up. |
| **Hold Duration** | number | Seconds the key has to be held. 0 reacts immediately. |
| **Available** | yes/no | Disable to show the prompt grayed out. |

### Use Context

Who uses an item, from where, and on what.

| Field | Type | Description |
| --- | --- | --- |
| **User** | actor | The actor using the item, usually the player's pawn. |
| **Inventory** | Quartermaster Inventory | The inventory of the user. |
| **Item** | Item Instance | A copy of the item as it was when it was used. |
| **Target Item** | item id | Another item in the same inventory that this one is used on, for example the sword a whetstone is applied to. |

### Granted Ability

An ability that comes with an item.

| Field | Type | Description |
| --- | --- | --- |
| **Ability** | gameplay ability class | The ability to grant. |
| **Level** | whole number | 0 uses the level of the item. |
| **Input Tag** | gameplay tag | Added to the granted ability, so that your input code can tell which key activates it. |

## Actors

### QMWorldItem

An item lying in the world. Created whenever something is dropped, and can be placed in levels: drag an item definition from the Content Browser into the viewport. Holds one stack, or several of them as a loot bag.

Derive a Blueprint from it to add effects, and select that Blueprint in the project settings.

| Property | Type | Description |
| --- | --- | --- |
| **Item** | Quartermaster Item | The item to give when placed in a level. |
| **Quantity** | whole number | Units to give. |
| **Loot** | Quartermaster Loot Table | Random items, in addition to the item above. |
| **Item Level** | whole number | Level of the item and of the loot. |
| **Respawn Time** | number | Seconds until the item comes back after it was picked up. 0 removes it for good. |
| **Hold Duration** | number | Seconds the interact key has to be held. |

| Functions | Description |
| --- | --- |
| **Get Inventory** | What the pickup consists of. |
| **Get First Item** | The stack inside, or the first of them. |
| **Is Loot Bag** | True if this is a loot bag that has to be opened, not a single item. |
| **Reserve For** (Player, Seconds) | Only lets one player take the items for a while. Pass null to lift the reservation. |
| **Is Reserved For Other** (User) | Whether somebody else has the right to take it at the moment. |

| Functions that can be overridden | Description |
| --- | --- |
| **Update Appearance** (Shown Item, As Loot Bag) | Shows the mesh that fits the contents. Override it to add effects, for example a light in the color of the rarity. |

| Event | Description |
| --- | --- |
| **On Picked Up** | Raised on the server for every stack that a player picks up. Stacks that are taken out of an open loot bag do not count. |

### QMTradeSession

A direct exchange of items between two players. It exists on the server and on the machines of the two players only. Offered stacks are reserved, so they cannot be used up or offered twice. Every change of an offer takes back both agreements, and the items change hands in a single step.

| Functions | Description |
| --- | --- |
| **Get State** | How far the trade has progressed. |
| **Get Side** (Player) | The offer of a player. |
| **Get Other Side** (Player) | The offer of the other player. |
| **Is Waiting For** (Player) | True for the player who has been invited and has not answered yet. |
| **Cancel** | Ends the trade. All items stay where they are. Server only. |

| Event | Description |
| --- | --- |
| **On Trade Changed** | Raised on the server and for both players whenever something about the trade changes. |

### QMPreviewStage

Films a character or an item for the UI. It stands far away from the level and has its own light, so what it shows looks the same everywhere. It copies the meshes of the character and lets them follow the original pose.

Derive a Blueprint from it to change the light, or to add parts of a character that are not meshes.

| Functions | Description |
| --- | --- |
| **Show Actor** (New Subject) | Shows an actor with everything it wears. |
| **Show Item** (Item) | Shows the mesh of an item. Returns false if it has none. |
| **Get Texture** | The picture of the camera. |

| Functions that can be overridden | Description |
| --- | --- |
| **On Actor Shown** (Shown Actor) | Add your own components here if the character consists of more than meshes. Attach them to Turntable. |

## Subsystems and function libraries

### Quartermaster (function library)

Blueprint functions for everything that does not belong to a particular component.

| Functions | Description |
| --- | --- |
| **Get Inventory** (Actor) | The inventory of an actor, or None. For player characters, inventories on their controller or player state are found as well. |
| **Get Player Inventory** (Player Index) | The inventory of a player. Clients only know their own. |
| **Is Inventory Item** (Asset) | True if the asset has been marked as an inventory item. Only marked assets can be picked up and stored. |
| **Get Item Of Asset** (Asset) | The item that belongs to a marked asset, or None. |
| **Get Item Of Actor** (Actor) | The item an actor can be picked up as, or None. |
| **Find Item** (Item Id) | Finds an item by its id. |
| **Make Item** (Item, Quantity, Level) | Creates a new copy of an item, with random stats if the item has any. Give it to a player with Give Item, or spawn it. |
| **Spawn Item** (Item, Location) | Places an item in the world, as if somebody had dropped it there. It lands on the ground below the location. |
| **Spawn Loot** (Loot Table, Location, Level, Luck, Looter, As Bag) | Rolls a loot table and places the result in the world, for example when an enemy dies. |
| **Get Item Name** (Item) | The name the player has given to the item, or else its display name. |
| **Get Item Stat** (Item, Stat, Default Value) | A numeric value of an item copy, such as its durability or charges. |
| **Get Item Custom Value** (Item, Key, → Value) | Your own data, stored with Set Item Custom Value. |
| **Get Item Durability** (Item) | Durability between 0 and 1. Items without durability return 1. |
| **Get Item Value** (Item) | Value of the whole stack. |
| **Get Item Weight** (Item) | Weight of the whole stack, without the contents of bags. |
| **Get Item Tags** (Item) | The tags of the item type together with the tags of this copy. |
| **Has Item Flag** (Item, Flag) | Whether an item carries a marker, such as Favorite. |
| **Is Item Valid** (Item) | False for empty slots and for items whose definition no longer exists. |
| **Get Money** (Inventory, Currency) | Worth of all coins in an inventory. Leave the currency empty for the default one. |
| **Give Money** (Inventory, Amount, Currency) | Gives coins worth an amount. Server only. |
| **Take Money** (Inventory, Amount, Currency) | Takes coins worth an amount and gives change. Takes nothing if there is not enough money. Server only. |
| **Format Money** (Amount, Currency) | For example "3 Gold, 25 Silver". |
| **Succeeded** (Result) | True if the operation did at least a part of what was asked. |
| **Get Result Message** (Result) | A short explanation that can be shown to players, for example "Not enough space". |
| **Make Result** (Code, Detail) | Creates the result of your own operation, for example for the function Interact of the interface QMInteractable. Detail replaces the general message for this result, for example "The door is stuck". |
| **Make Container Id** (Container) | Refers to a container of an inventory, for example its main container. |

### QMItemRegistry

Knows every asset that has been marked as an inventory item and which item definition belongs to it. This is the single place that decides whether something is compatible with Quartermaster: what is not registered here cannot be picked up, stored or spawned as an item.

The registry reads the asset registry, so it knows all marks without loading any item definition.

| Functions | Description |
| --- | --- |
| **Is Asset Compatible** (Asset) | True if the asset has been marked as an inventory item. Accepts item definitions as well. |
| **Find Item For Asset** (Asset) | The item that belongs to an asset, or null if the asset is not marked. |
| **Find Item For Actor** (Actor) | The item an actor can be picked up as, judging by its class and its meshes. Null if neither is marked. |
| **Find Item By Id** (Item Id) | Finds an item by its save id. |
| **Is Registered** (Definition) | True if the definition is known and its mark is switched on. |
| **Get All Items** | Loads and returns every item in the project. |
| **Register Runtime Item** (Definition) | Registers an item that was created at runtime and is not saved as an asset. The registry keeps it alive. Replaces an item that was registered earlier with the same Item Id. In multiplayer games, all machines have to register the item with the same Item Id before it is used, best when the game instance is created. BeginPlay is too late on clients. |
| **Unregister Runtime Item** (Definition) | Forgets an item that was created at runtime. |

### QMWorldSubsystem

Keeps track of all inventories and world items of a level. Runs auto-pickup, closes containers when players walk away, and remembers the contents of containers that are streamed out, so that nothing resets or duplicates in large worlds.

| Functions | Description |
| --- | --- |
| **Get Inventories** | All inventories that currently exist in the world. |
| **Find Inventories Near** (Location, Radius) | Inventories whose actors are within a radius, closest first. |
| **Get World Items** | All items lying in the world. |
| **Capture World** | The state of this world: the contents of all inventories, everything that was dropped, and which actors were picked up. Includes what is known about levels that were visited before. Only available on the server. |
| **Restore World** (Data) | Brings this world into a saved state. Actors that have been picked up since then do not come back, unless the level is loaded again. To load a save game while playing, use the save subsystem, which takes care of that. |

### QMSaveSubsystem

Saves and loads inventories, and carries them from one level to the next. If your game has a save system of its own, use Capture World and Restore World of the world subsystem instead and store the data wherever you like.

| Functions | Description |
| --- | --- |
| **Save Game** (Slot Name, Description) | Saves all inventories, dropped items and picked up actors of all levels visited so far. Uses the default slot if no name is given. |
| **Save Game In Background** (Slot Name, Description) | Same as Save Game, but writes the file in the background. On Game Saved reports the result. |
| **Load Game** (Slot Name, Open Level, Options) | Loads a saved game. Opens the level it was saved in, so that everything is exactly as it was. |
| **Does Save Exist** (Slot Name) | Uses the default slot if no name is given. |
| **Delete Save** (Slot Name) | Deletes a saved game. Returns false if there is none with this name. |
| **Get Saves** | All saved games, most recent first. |
| **Start New Game** | Forgets everything that would be carried over to the next level. Call this from your main menu before opening the first level. |
| **Export To Json** (Data) | Writes save data as text, for debugging or for services that expect JSON. |
| **Import From Json** (Json, → Data) | Reads what Export To Json has written. |

| Event | Description |
| --- | --- |
| **On Game Saved** | Raised after a game was saved, in the foreground or in the background. |

### Quartermaster UI

The built-in user interface of one player. Creates the HUD, opens the inventory screen when the player presses the inventory key or opens something, and reports what the player has received and why something was not possible.

| Functions | Description |
| --- | --- |
| **Open Inventory** | Shows the inventory of the player. Same as pressing the inventory key. |
| **Open Subject** (Subject) | Shows an inventory, a vendor, a crafting component or a trade next to the inventory of the player. This only opens the window. Whether the player may use it is decided by the server, so call Request Open to open a container. |
| **Close Inventory** | Closes the window. |
| **Toggle Inventory** | Opens the window, or closes it if it is open. |
| **Is Inventory Open** | Whether the window is open. |
| **Get Screen** | Null while the screen is closed. |
| **Get Hud** | Null if the built-in UI is switched off. |
| **Set Hud Visible** (Visible) | Hides quick slots, prompts and messages, for example during a cutscene. |
| **Show Notification** (Message, Icon, Color, Duration) | Shows a message at the edge of the screen. Duration 0 uses the project setting. |
| **Set Theme** (New Theme) | Changes colors, fonts, icons and sounds while the game is running. Null returns to the project setting. |
| **Get Theme** | The theme that is used at the moment. |
| **Get Inventory** | The inventory of the player. |
| **Get Interactor** | The component that looks for targets. |
| **Is Using Gamepad** | Whether the player has used a gamepad most recently. |

| Event | Description |
| --- | --- |
| **On Screen Opened** | The screen was opened, or shows something else. The subject is what the player has opened, or null for the inventory alone. |
| **On Screen Closed** | The screen was closed. |

### Quartermaster Abilities (function library)

Functions for gameplay abilities that come with items.

| Functions | Description |
| --- | --- |
| **Get Item Of Ability** (Ability, → Item, → Inventory) | The item that has granted an ability, for example to wear it down with every shot or to read its damage. Works on the server and on the client that activates the ability. Returns false if the ability does not come from an item. |
| **Get Ability System** (Inventory) | The ability system component of whoever uses an inventory. |

### QMEditorLibrary (editor scripting)

What the editor menus of Quartermaster do, for your own editor tools and scripts in Blueprint and Python.

| Functions | Description |
| --- | --- |
| **Mark As Item** (Asset) | Marks an asset as an inventory item, like "Mark as Inventory Item" in the Content Browser. Creates an item definition with a name, an icon and estimated properties. If the asset has been marked before, its item definition is used again. |
| **Remove Item Mark** (Asset) | Takes the mark away, so that the asset can no longer be picked up or stored. The item definition keeps its settings and is used again if the asset is marked once more. Returns false if the asset was not marked. |
| **Get Item Of Marked Asset** (Asset) | The item definition of a marked asset, or null. |
| **Get Markable Asset Of Actor** (Actor) | The asset that has to be marked so that an actor can be picked up: its Blueprint or its mesh. |
| **Render Item Icon** (Item) | Renders the icon of an item from its mesh or actor. Returns false if it has neither. |
| **Estimate Item Properties** (Item) | Estimates weight, volume and grid size from the marked asset, and the category from its name if none is set. |
| **Outline Item From Icon** (Item) | Leaves out the grid cells in which the icon is empty. Returns false if there are none. |
| **Export Item Table** (Filename) | Writes all items of the project into a table that spreadsheet programs can open. |
| **Import Item Table** (Filename) | Reads such a table and changes the items with the ids in the first column. Unknown ids become new items. Columns can be left out. Returns the number of items that were changed or created, or -1 if the file cannot be read. |
| **Add Inventory To Actor** (Actor) | Gives an actor in the level an inventory. Returns the one it has if there is one already. |
| **Add Inventory To Blueprint** (Blueprint) | Gives an actor Blueprint an inventory. Returns false if it has one already. |
| **Create Storage Blueprint** (Mesh) | Creates an actor Blueprint with a mesh and an inventory next to the mesh. |
| **Get Meshes Without Collision** (Asset Or Actor) | Players only find what has collision. Returns the static meshes that keep a mesh, an actor Blueprint or an actor from being found, because none of its parts has any. |
| **Add Collision** (Mesh) | Surrounds a static mesh with a simple collision hull, unless it has collision already. |

## Interfaces

### QMInteractable

Implement this on an actor or one of its components to make it react to the interact key, for example a door or a lever. Containers, vendors, crafting stations and marked items work without it.  An actor that implements it has the last word about itself. If components implement it, the first one that has something to offer is used, and if none has, the actor is treated like any other. This lets players loot a merchant who has closed the shop for good.

| Functions that can be overridden | Description |
| --- | --- |
| **Get Interaction** (User, → Info) | Fills in what the prompt shows. Called on the client. Return false if there is nothing to interact with right now. |
| **Interact** (User, Alternate) | Called on the server when a player interacts. |

### QMStatReceiver

Implement this on your character or on your health component to receive stat changes from items, such as healing potions. Characters that use the Gameplay Ability System do not need it; the Quartermaster GAS module covers them.

| Functions that can be overridden | Description |
| --- | --- |
| **Apply Item Stat Change** (Stat, Amount, Source Inventory) | Called on the server. Return true if the change was applied. |

### QMEquippedActor

Implement this on actors that are spawned for equipped items, such as weapons, to learn which copy of the item they represent.

| Functions that can be overridden | Description |
| --- | --- |
| **Item Equipped** (Inventory, Item, Slot Tag) | Called after the actor was attached to the character. Actors that replicate receive it on the server only. |
| **Item Unequipped** | Called right before the actor is destroyed. |

## Widgets

### Quartermaster Screen

The inventory screen. Shows the inventory of the player, and next to it whatever the player has opened: a container, a vendor, a crafting station or a trade. It exists only while it is open.

To change it, derive a Blueprint from this class and choose it in the project settings. It can use other classes for the panels, add entries to the menu of the items, or arrange everything in a different way.

| Property | Type | Description |
| --- | --- | --- |
| **Panel Width** | number | Panels get wider if their content needs more space. |
| **Panel Height** | number | Height of all panels. |
| **Inventory Panel Class** | Quartermaster Inventory Panel class | The inventory of the player, and containers. |
| **Character Panel Class** | Quartermaster Character Panel class | The character with its equipment. |
| **Vendor Panel Class** | Quartermaster Vendor Panel class | The goods of a vendor. |
| **Crafting Panel Class** | Quartermaster Crafting Panel class | Recipes and orders. |
| **Trade Panel Class** | Quartermaster Trade Panel class | The offers of a trade between players. |
| **Quick Bar Class** | Quartermaster Quick Bar class | The quick slots. |
| **Dialog Class** | Quartermaster Dialog class | Questions, such as how much to drop. |
| **Tooltip Class** | Quartermaster Tooltip class | The description of an item. |

| Functions | Description |
| --- | --- |
| **Get Subject** | What the current tab shows next to the inventory: an inventory, a vendor, a crafting component or a trade. |
| **Get Opened Subject** | What the player has opened. This is not the same as the subject if there are several tabs. |
| **Get Notifications** | Messages that appear while the screen is open. Null if a Blueprint has left them out. |
| **Show Tab** (Index) | Changes to another tab, counted from 0. |
| **Get Inventory Panel** | The panel with the inventory of the player. |
| **Get Subject Panel** | The panel next to the inventory. |
| **Get Commands** (Item) | Everything that can be done with an item here and now, in the order of the menu. |
| **Get Primary Command** (Item) | What the primary key and a double click do with an item. Returns Primary if there is nothing useful to do. |
| **Execute Command** (Command, Item) | Does something with an item. Asks for an amount or a confirmation first if the command needs it. |
| **Close Popup** | Closes the menu or the dialog that is open. |
| **Cancel Current Action** | Closes the menu, puts the item back, or stops choosing a target. Returns false if there was nothing to cancel. |

| Functions that can be overridden | Description |
| --- | --- |
| **On Subject Shown** (Subject) | Another tab was chosen, or something else was opened. |
| **Get Custom Commands** (Item, → Commands) | Override this to add entries to the menu of an item. |
| **On Custom Command** (Name, Item) | The player has chosen one of the custom entries. |

### Quartermaster HUD

What is visible while playing: the quick slots, a prompt for the thing in front of the character, and messages. Everything except the messages disappears while the inventory screen is open.

| Functions | Description |
| --- | --- |
| **Get Notifications** | The list of messages. |

### Quartermaster Inventory Panel

A complete inventory: all containers with search, filters and sorting, how much is carried, the money, and buttons that move many items at once.

| Functions | Description |
| --- | --- |
| **Set Inventory** (New Inventory) | Shows an inventory. Without one, the panel shows the inventory of the player. |
| **Get Inventory** | The inventory that is shown. |
| **Set Equipment Hidden** (Hidden) | Leaves out the slots for equipment, for example because the character is shown next to the panel. |
| **Open Item** (Item Id) | Shows the inside of a bag, or the sockets of an item, below the other containers. |
| **Close Item** (Item Id) | Hides the inside of an item again. |
| **Is Item Open** (Item Id) | Whether the inside of an item is shown. |
| **Sort** (Mode) | Sorts everything the panel shows. |

### Quartermaster Character Panel

The character in 3D, surrounded by the equipment slots, and the stats it gets from its equipment.

| Functions | Description |
| --- | --- |
| **Get Preview** | The picture of the character. |

### Quartermaster Container

Shows one container of an inventory, no matter whether it consists of slots, a grid or a list. Items can be dragged in and out. To use it in your own widgets, place it there and choose the container. It shows the inventory of the player unless Set Container is called.

| Property | Type | Description |
| --- | --- | --- |
| **Container Tag** | gameplay tag | The container of the player's inventory that is shown automatically. |
| **Only Slots** | list of whole number | Only show these slots. All of them are shown if the list is empty. |
| **Slots Per Row** | whole number | Slots next to each other. 0 uses the project setting. Grids always have the width of the container. |
| **Slot Size** | number | Size of a slot. 0 uses the size of the theme. |

| Functions | Description |
| --- | --- |
| **Set Container** (New Inventory, New Container) | Shows a container of any inventory. |
| **Set Slots** (Slots, New Slots Per Row) | Shows only some of the slots, in this order. |
| **Set Filter** (New Filter) | Slots and grids dim items that do not match, lists hide them. |
| **Get Inventory** | The inventory that is shown. |
| **Get Container** | The container that is shown. |

### Quartermaster Quick Bar

The quick slots of the player with their keys. Items can be dropped onto it while the inventory is open.

| Property | Type | Description |
| --- | --- | --- |
| **Slot Size** | number | Size of a slot. 0 uses the size of the theme. |

### Quartermaster Notifications

Short messages that disappear by themselves, such as the items a player has received.

| Property | Type | Description |
| --- | --- | --- |
| **Max Messages** | whole number | Older messages disappear if there are more. |
| **From Top** | yes/no | Messages appear at the upper edge and slide down, instead of coming in from the right at the lower edge. |

| Functions | Description |
| --- | --- |
| **Show Item** (Item, Quantity) | Adds up if the same item arrives again while its message is still visible. |
| **Show Message** (Message, Icon, Color, Duration) | Showing the same message again only makes it stay longer. |
| **Remove Message** (Message) | Removes a message before its time is over. |

### Widget

Base class of all built-in widgets. Every one of them creates its own content. To change the arrangement, derive a Widget Blueprint from the class and design it: widgets with the names listed under "Bind Widget" are then filled by the code, all of them are optional.

| Functions | Description |
| --- | --- |
| **Get Theme** | Colors, fonts, icons and sounds. Never null. |
| **Get UI** | The user interface this widget belongs to. |
| **Get Screen** | The open inventory screen, if there is one. |
| **Get Player Inventory** | The inventory of the player who sees this widget. |

## Project settings

### Quartermaster

| Property | Type | Description |
| --- | --- | --- |
| **Set Up Players Automatically** | yes/no | Player-controlled actors that have an inventory automatically get interaction, input and the built-in UI. |
| **Player Profile** | Quartermaster Inventory Profile | Layout for player characters whose inventory component is set to Automatic. The built-in layout is used if empty. |
| **Storage Profile** | Quartermaster Inventory Profile | Layout for all other actors whose inventory component is set to Automatic. The built-in layout is used if empty. |
| **Preload Item Definitions** | yes/no | Load all item definitions when a game starts, so that looking at an item for the first time never causes a hitch. |
| **Interaction Distance** | number | How far away the player can target items and containers. |
| **Interaction Radius** | number | Radius of the targeting sweep. Larger values make small items easier to target. |
| **Proximity Distance** | number | If nothing is in the crosshair, offer the closest target within this distance that the player can see. What is in front of the character comes first. 0 disables it. |
| **Interaction Channel** | collision channel | Collision channel of the search. Actors are found if they block or overlap it. |
| **Access Distance** | number | Containers close automatically when the player is farther away than this. The server enforces the same limit for every request. |
| **Highlight Target** | yes/no | Outline the item or container the player is looking at. |
| **Highlight Material** | material | Overlay material that draws the outline. |
| **Use Built In Input** | yes/no | Let Quartermaster listen for the keys below. Disable this to call the functions of the interactor component yourself. |
| **Interact Key** | Key Binding | Picks up, opens, or uses what the player is looking at. |
| **Inventory Key** | Key Binding | Opens and closes the inventory. |
| **Alternate Key** | Key Binding | Hold this together with Interact to pick up a container instead of opening it. |
| **Quick Slot Keys** | list of key | Keys for the quick slots, in order. |
| **Next Quick Slot Key** | Key Binding | Selects the next quick slot that is not empty. Meant for gamepads and for the mouse wheel, where not every slot has a key. |
| **Previous Quick Slot Key** | Key Binding | Selects the previous quick slot that is not empty. |
| **Use Quick Slot Key** | Key Binding | Uses the quick slot that is selected. |
| **World Item Class** | World Item class | Actor used for items lying in the world. |
| **Parcel Mesh** | static mesh | Shown for items that have no mesh of their own. |
| **Loot Bag Mesh** | static mesh | Shown for loot bags that hold several items. |
| **Default Pickup Sound** | sound | Played when an item without its own sound is picked up. |
| **Default Drop Sound** | sound | Played when an item without its own sound is dropped. |
| **Drop Distance** | number | How far in front of the character items are dropped. |
| **Toss Duration** | number | Seconds a dropped item takes to fly to the ground. 0 places it there at once. |
| **Despawn Time** | number | Seconds until dropped items disappear. 0 keeps them forever. |
| **Merge Dropped Items** | yes/no | Combine equal items that are dropped close to each other into one pickup. |
| **Merge Radius** | number | How close dropped items have to be to each other in order to be combined. |
| **Auto Pickup Radius** | number | Distance at which auto-pickup items are collected, unless the inventory component overrides it. |
| **Auto Pickup Delay** | number | Seconds before a dropped item can be collected by auto-pickup, so it is not picked up again right away. |
| **Rarities** | list of Rarity | Rarity tiers, lowest first. |
| **Stats** | list of Stat Display | Names and formatting of stats. |
| **Weight Unit** | text | Unit shown behind weights. |
| **Default Currency** | name | Currency used by vendors and coins that do not name one themselves. |
| **Allow Player Trading** | yes/no | Players can offer each other items by interacting with another player. |
| **Marked Items Folder** | folder | Folder for the item definitions that are created when assets are marked. |
| **New Item Stack Size** | whole number | Maximum stack size given to newly marked items that can stack. |
| **Render Icons** | yes/no | Render an icon from the marked asset. If disabled, a generic icon for the item's category is used. |
| **Estimate Properties** | yes/no | Estimate weight, size, category and grid footprint of newly marked items from the asset. |
| **Grid Cell World Size** | number | Edge length of one grid cell in the world, used to estimate how many cells an item covers. |
| **Max Requests Per Second** | whole number | Requests a client may send per second before the server starts to ignore them. |
| **Predict Moves** | yes/no | Show moves within the player's own inventory immediately, without waiting for the server's confirmation. |
| **Default Save Slot** | text | Name of the save slot used when none is given. |
| **Keep Inventory Between Levels** | yes/no | Players keep their inventory when another level is opened, and every level is found again as it was left. |
| **Decay While Not Playing** | yes/no | Perishable items keep aging between saving and loading. |

### Quartermaster UI

| Property | Type | Description |
| --- | --- | --- |
| **Enabled** | yes/no | Shows the built-in UI. Turn this off if the project has its own. |
| **Theme** | Quartermaster UI Theme | Colors, fonts, icons and sounds. |
| **Scale** | number | Size of everything in the UI. |
| **Screen Class** | Quartermaster Screen class | The window that shows the inventory and everything the player opens. Choose your own Blueprint to change it. |
| **Hud Class** | Quartermaster HUD class | What is visible during the game: quick slots, prompts and notifications. |
| **Z Order** | whole number | Position among other widgets in the viewport. Higher values are in front. |
| **Show Quick Slots** | yes/no | Shows the quick slots at the bottom of the screen. |
| **Show Prompt** | yes/no | Shows what the interact key does while the player looks at something. |
| **Show Notifications** | yes/no | Lists received items, and explains why something is not possible. |
| **Notification Duration** | number | Seconds until a message disappears. |
| **Allow Movement** | yes/no | Lets the player keep walking while the screen is open. |
| **Pause Game** | yes/no | Pauses the game while the screen is open. Only works in single player games. |
| **Show Character** | yes/no | Shows the character with its equipment next to the inventory. |
| **Preview Stage Class** | Preview Stage class | Films the character. Choose your own Blueprint to change its light. |
| **Preview Material** | material | Turns what the stage has filmed into a picture for the UI. |
| **Show Hand Crafting** | yes/no | Offers crafting without a station if the character has a crafting component. |
| **Slots Per Row** | whole number | How many slots are next to each other in containers that are not grids. |
| **Confirm Destroying** | yes/no | Asks before an item is destroyed. |
| **Compare With Equipment** | yes/no | Shows what the player wears next to the item under the cursor. |
| **Show Key Hints** | yes/no | Shows which keys can be used at the bottom of the screen. |
| **Close Key** | Key Binding | Closes the screen. The inventory key works as well. |
| **Primary Key** | Key Binding | Uses or equips an item, takes it out of a container, or sells it. Double-clicking does the same. |
| **Transfer Key** | Key Binding | Moves an item to the other container. Clicking while holding Ctrl does the same. |
| **Menu Key** | Key Binding | Lists everything that can be done with an item. The right mouse button does the same. |
| **Move Key** | Key Binding | Picks an item up and puts it down again without a mouse. |
| **Rotate Key** | Key Binding | Turns the item that is being moved. |
| **Split Key** | Key Binding | Divides a stack. |
| **Drop Key** | Key Binding | Drops an item into the world. |
| **Favorite Key** | Key Binding | Marks an item as a favorite. |
| **Next Tab Key** | Key Binding | Changes between the tabs of the screen. |

### Quartermaster Abilities

| Property | Type | Description |
| --- | --- | --- |
| **Link Automatically** | yes/no | Connects every character that has both an inventory and an ability system component. No setup is needed then. |
| **Equipment Effect** | gameplay effect class | Turns the stat bonuses of the equipment into attributes. Create a Gameplay Effect with an infinite duration, add a modifier for each attribute, and use Set By Caller with these tags as magnitude:<br>`SetByCaller.Quartermaster.Stat.Attack` for the sum of all flat bonuses, with the operation Add. `SetByCaller.Quartermaster.Stat.Attack.Factor` for all percentages and multipliers, with the operation Multiply. It is 1 without any.<br>Stats of your own work the same way as soon as your project has tags with these names. |
| **Stat Change Effects** | map of gameplay tag to gameplay effect | Applied when an item changes a stat, for example Health when a potion is drunk. The amount is passed as Set By Caller with the tag `SetByCaller.Quartermaster.Stat.Health`. |

## Enumerations

### Result

Outcome of an inventory operation. Success and Partial are the only values that mean something changed.

| Value | Meaning |
| --- | --- |
| **Success** | Everything that was asked for was done. |
| **Partial** | Some of the requested quantity was processed; see FQMOperationResult::Processed. |
| **Pending** | The request was sent to the server. The final result arrives through OnRequestCompleted. |
| **Nothing To Do** | There was nothing to do. |
| **Invalid Request** | The arguments make no sense, for example a negative quantity. |
| **Not Authority** | The function changes state and was called on a machine that does not own that state. |
| **Incompatible Asset** | The asset or actor has not been marked as a Quartermaster item. |
| **Item Not Found** | The inventory does not contain this item. |
| **Container Not Found** | The inventory does not have this container. |
| **Invalid Slot** | The slot index does not exist, or the item would stick out of the grid. |
| **Slot Occupied** | Something else is in the way and cannot be moved. |
| **No Space** | There is not enough free space. |
| **Too Heavy** | The weight limit would be exceeded. |
| **Too Bulky** | The volume limit would be exceeded. |
| **Carry Limit** | The item limits how many may be carried and the limit is reached. |
| **Not Accepted** | The container, slot or one of its rules does not accept this item. |
| **Item Locked** | The item is protected by the player, reserved by a trade, or not allowed to leave its owner. |
| **Access Denied** | The caller may not use this inventory. |
| **Container Locked** | The container is locked and the caller has no matching key. |
| **Out Of Range** | The player is too far away. |
| **In Use** | Another player is using this container and it only allows a limited number of users. |
| **On Cooldown** | The item was used a moment ago. |
| **Requirements Not Met** | A condition is not met. |
| **Not Enough Items** | There are fewer units than needed. |
| **Not Enough Money** | The buyer cannot afford it. |
| **Rate Limited** | Too many requests arrived in a short time. |
| **Cancelled** | Somebody has cancelled it before it was finished. |

### Inventory Setup

Where an inventory gets its containers from.

| Value | Meaning |
| --- | --- |
| **Automatic** | Pawns get a full character inventory with equipment and wallet, everything else gets simple storage. |
| **Profile** | Uses the containers of a reusable inventory profile. |
| **Custom** | Uses the containers defined on this component. |

### Container Layout

How the space inside a container is organized.

| Value | Meaning |
| --- | --- |
| **Slots** | A fixed number of slots. Every stack uses exactly one slot, whatever its size. |
| **Grid** | A two-dimensional grid. Items cover as many cells as their footprint and can be rotated. |
| **List** | An open-ended list, limited only by weight, volume or an optional entry count. |

### Replication Mode

Which clients receive the contents of an inventory.

| Value | Meaning |
| --- | --- |
| **Automatic** | Owner Only for pawns, controllers and player states, Viewers Only for everything else. |
| **Everyone** | Every client that knows the actor. Needed when contents are visible in the world. |
| **Owner Only** | Only the player who owns the actor. |
| **Viewers Only** | Only players who currently have the container open. Prevents looking into chests with cheats and saves bandwidth. |

### Overflow Policy

What happens to items that no longer fit because a container shrank or was removed.

| Value | Meaning |
| --- | --- |
| **Hold In Overflow** | Keep the items in a holding area that the player can only take from. Nothing is lost. |
| **Drop To World** | Drop the items into the world. |

### Destroyed Policy

What happens to the contents when the owning actor is destroyed during play.

| Value | Meaning |
| --- | --- |
| **Destroy Contents** | The contents are gone. |
| **Drop Bag** | Everything is left behind in a single bag that can be opened. |
| **Drop Items** | Every stack is dropped as an item of its own. |
| **Keep For Player** | The player's next character starts with the same items. Characters without a player leave a bag. |

### Drop Mode

What appears in the world when the item is dropped.

| Value | Meaning |
| --- | --- |
| **Automatic** | The original actor if the item was marked from an actor Blueprint, otherwise a pickup that shows the item's mesh. |
| **Pickup** | Always a pickup that shows the item's mesh. |
| **Actor** | Always the actor class set in World Actor Class. |

### Bind Rule

When an item becomes bound to the player who has it. Bound items cannot be traded, sold or picked up by others.

| Value | Meaning |
| --- | --- |
| **Never** | Everybody can have it. |
| **On Pickup** | Belongs to whoever picks it up, buys it or makes it. |
| **On Equip** | Belongs to the first player who equips it. |

### Break Behavior

| Value | Meaning |
| --- | --- |
| **Keep Broken** | The item stays but grants nothing and cannot be used until it is repaired. |
| **Destroy** | The item is destroyed. |
| **Replace** | The item turns into another one, such as a broken sword. |

### Modifier Op

| Value | Meaning |
| --- | --- |
| **Add** | Added to the base value. |
| **Percent** | Added to a shared percentage: two +10% modifiers give +20%. 0.1 means +10%. |
| **Multiply** | Multiplies the final value. 1.1 means times 1.1. |

### Sort Mode

| Value | Meaning |
| --- | --- |
| **Name** | Alphabetically. |
| **Category** | By category, then by rarity and name. |
| **Rarity** | Rarest first. |
| **Value** | Most valuable first. |
| **Weight** | Heaviest first. |
| **Quantity** | Largest stacks first. |
| **Newest** | Most recently received first. |
| **Durability** | Best condition first. |

### Item Flags

Player-controlled and system-controlled markers on an item stack.

| Value | Meaning |
| --- | --- |
| **New** | Not looked at yet. Cleared by the UI. |
| **Favorite** | Marked by the player. Skipped by bulk transfer, bulk sell and salvage. |
| **Locked** | Protected by the player. Cannot be dropped, sold, traded, destroyed or moved by sorting. |
| **Junk** | Marked by the player to be sold with one click. |
| **Reserved** | Reserved by the system, for example while it is offered in a trade. |

### Acquire Reason

Why a player received an item. Used for notifications and audio.

| Value | Meaning |
| --- | --- |
| **Granted** | Given by your game, for example as a reward. |
| **Picked Up** | Picked up from the world. |
| **Looted** | Taken out of a container. |
| **Crafted** | Made from a recipe. |
| **Bought** | Bought from a vendor. |
| **Traded** | Received from another player. |
| **Refunded** | Given back, for example after an order was cancelled. |

### Access

What an operation on another inventory needs to be allowed to do.

| Value | Meaning |
| --- | --- |
| **View** | Look inside. |
| **Deposit** | Put something in. |
| **Withdraw** | Take something out. |

### Trade State

| Value | Meaning |
| --- | --- |
| **Invited** | Waiting for the second player to answer. |
| **Active** | Both players put items on the table. |
| **Completed** | The items have changed hands. |
| **Cancelled** | Nothing has changed. |

## Gameplay tags

These tags come with the plugin. Create your own for everything else, with any name.

| Tag | Meaning |
| --- | --- |
| `Quartermaster.Container` | Named compartments of an inventory. |
| `Quartermaster.Container.Main` | General storage. Every inventory has one by default. |
| `Quartermaster.Container.Equipment` | Worn and wielded items. |
| `Quartermaster.Container.Hotbar` | Items that physically sit on the hotbar. |
| `Quartermaster.Container.Wallet` | Currencies. |
| `Quartermaster.Container.KeyRing` | Keys. |
| `Quartermaster.Container.Overflow` | Holding area for items that no longer fit. |
| `Quartermaster.Container.Buyback` | Items recently sold to a vendor. |
| `Quartermaster.Container.Contents` | The inside of a bag or other container item. |
| `Quartermaster.Container.Sockets` | Gems and attachments mounted on an item. |
| `Quartermaster.Slot` | Equipment slots. |
| `Quartermaster.Slot.Head` |  |
| `Quartermaster.Slot.Neck` |  |
| `Quartermaster.Slot.Chest` |  |
| `Quartermaster.Slot.Back` |  |
| `Quartermaster.Slot.Hands` |  |
| `Quartermaster.Slot.Waist` |  |
| `Quartermaster.Slot.Legs` |  |
| `Quartermaster.Slot.Feet` |  |
| `Quartermaster.Slot.Ring` |  |
| `Quartermaster.Slot.MainHand` |  |
| `Quartermaster.Slot.OffHand` |  |
| `Quartermaster.Category` | Item categories. |
| `Quartermaster.Category.Weapon` |  |
| `Quartermaster.Category.Armor` |  |
| `Quartermaster.Category.Consumable` |  |
| `Quartermaster.Category.Material` |  |
| `Quartermaster.Category.Tool` |  |
| `Quartermaster.Category.Ammo` |  |
| `Quartermaster.Category.Container` |  |
| `Quartermaster.Category.Gem` |  |
| `Quartermaster.Category.Book` |  |
| `Quartermaster.Category.Key` |  |
| `Quartermaster.Category.Quest` |  |
| `Quartermaster.Category.Currency` |  |
| `Quartermaster.Category.Misc` |  |
| `Quartermaster.Rarity` | Item rarities. |
| `Quartermaster.Rarity.Common` |  |
| `Quartermaster.Rarity.Uncommon` |  |
| `Quartermaster.Rarity.Rare` |  |
| `Quartermaster.Rarity.Epic` |  |
| `Quartermaster.Rarity.Legendary` |  |
| `Quartermaster.Stat` | Item stats. |
| `Quartermaster.Stat.Durability` | Remaining durability of an item instance. |
| `Quartermaster.Stat.MaxDurability` | Maximum durability of an item instance. |
| `Quartermaster.Stat.Charges` | Remaining charges of an item instance. |
| `Quartermaster.Stat.Attack` |  |
| `Quartermaster.Stat.Armor` |  |
| `Quartermaster.Stat.Health` |  |
| `Quartermaster.Stat.Stamina` |  |
| `Quartermaster.Stat.Mana` |  |
| `Quartermaster.Stat.MoveSpeed` |  |
| `Quartermaster.Stat.CritChance` |  |
| `Quartermaster.Stat.Luck` |  |
| `Quartermaster.Station` | Crafting stations. |
| `Quartermaster.Station.Workbench` |  |
| `Quartermaster.Station.Forge` |  |
| `Quartermaster.Station.Campfire` |  |
| `Quartermaster.Station.Alchemy` |  |
| `Quartermaster.Cooldown` | Shared cooldown groups. |
| `Quartermaster.Cooldown.Potion` |  |
| `Quartermaster.Cooldown.Food` |  |
| `Quartermaster.Lock` | Locks that keys can open. |
| `Quartermaster.Lock.Chest` | Generic chest lock. |
| `Quartermaster.State.InfiniteStock` | Vendor stock that never runs out. |
