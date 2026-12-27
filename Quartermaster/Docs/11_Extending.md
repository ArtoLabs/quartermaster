# Extending

Quartermaster is made to be extended without changing its source code. Almost everything in this chapter is possible in Blueprint and in C++.

## Reacting to items

The inventory component has events for everything that happens:

| Event | When | Where |
| --- | --- | --- |
| **On Item Added, On Item Removed** | The total amount of an item has changed. Moving things around does not trigger them | Server and clients |
| **On Inventory Changed** | Anything has changed. Called once per action | Server and clients |
| **On Item Received** | The player received something, with the reason: picked up, bought, crafted and so on | Server and owner |
| **On Item Equipped, On Item Unequipped** | | Server and clients |
| **On Item Used, On Item Broken, On Item Spoiled** | | Server and owner |
| **On Opened, On Closed** | Somebody opens or closes the container | Server |
| **On Open State Changed** | The first user has opened it, or the last one has closed it | Server and clients |
| **On Recipe Learned** | | Server and owner |

A quest that asks for ten apples binds *On Item Added* on the server and checks **Count Item**. To take them away, call **Consume Item**: it removes either all ten or none.

## Data of single items

Every copy of an item can carry its own data. It is replicated, saved, and taken along when the item is moved, dropped or sold.

| Function | For |
| --- | --- |
| **Set Item Stat, Get Item Stat** | Numbers, identified by a gameplay tag: kills, fuel, quality |
| **Set Item Custom Value, Get Item Custom Value** | Text, identified by a name: the author of a letter, the destination of a ticket |
| **Rename Item** | A name of its own |
| **Set Item Flag** | New, favorite, locked, junk |

Items with different data do not stack.

## Effects of usable items

Create a Blueprint with the parent class **QMItemEffect** and override:

- **Apply**: what happens. The context contains the user, the inventory, the item, and the target item if there is one.
- **Can Apply** (optional): return *false* if using the item would have no effect at the moment. Nothing is used up then.
- **Get Description** (optional): the text in the tooltip.

It appears in the list of effects of the fragment *Usable*. In C++:

```cpp
// TeleportEffect.h
#pragma once

#include "GameFramework/Actor.h"
#include "Items/QMItemEffect.h"
#include "TeleportEffect.generated.h"

/** Brings the user to a fixed place. */
UCLASS(meta = (DisplayName = "Teleport"))
class UTeleportEffect : public UQMItemEffect
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Effect")
	FVector Destination = FVector::ZeroVector;

	virtual void Apply_Implementation(const FQMUseContext& Context) const override
	{
		if (Context.User)
		{
			Context.User->TeleportTo(Destination, Context.User->GetActorRotation());
		}
	}

	virtual FText GetDescription_Implementation() const override
	{
		return NSLOCTEXT("MyGame", "TeleportDescription", "Brings you home");
	}
};
```

## Conditions

Conditions decide whether something can be used, worn, crafted, bought, opened or found. Create a Blueprint with the parent class **QMItemCondition** and override:

- **Is Met**: return whether the actor fulfills the condition.
- **Get Requirement Text**: what the player reads, for example *Level 10*.

It can be used in all lists of conditions, also together with *Any Of* and *None Of*.

## Rules for containers

Create a Blueprint with the parent class **QMContainerRule** and override **Can Insert**, **Can Remove** or **Can Access**. Add it to the **Rules** of a container. A safe that only opens at night, a scale that only accepts a certain weight, or a chest that only a guild can use are each a few nodes.

*Can Insert* and *Can Remove* are also asked on the client, to show in advance what is possible. They should only depend on values that the client knows.

## Who may open something

To add a check for a whole type of container, create a Blueprint with the parent class **Quartermaster Inventory** and override **Check Access**. Call the parent function first, and return *Access Denied* if your own condition is not met. Use this Blueprint component instead of the original one.

## Fragments

A fragment is a property of an item that you define yourself. In Blueprint, create a class with the parent **QMItemFragment**, add variables, and override **On Equipped**, **On Unequipped** or **Get Tooltip Lines**. To read it elsewhere, call **Find Fragment** on the item definition.

In C++, fragments can do more. This one gives every copy of a lantern its own amount of fuel:

```cpp
// FuelFragment.h
#pragma once

#include "Items/QMItemFragment.h"
#include "NativeGameplayTags.h"
#include "FuelFragment.generated.h"

UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Stat_Fuel);

/** Fuel that is used up. */
UCLASS(meta = (DisplayName = "Fuel"))
class UFuelFragment : public UQMItemFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Fuel", meta = (ClampMin = "1"))
	float Capacity = 100.f;

	virtual void InitializeInstance(FQMItemInstance& Instance, FRandomStream& Random) const override;
	virtual void AppendTooltip(const FQMItemInstance& Instance, TArray<FQMTooltipLine>& OutLines) const override;
};
```

```cpp
// FuelFragment.cpp
#include "FuelFragment.h"

UE_DEFINE_GAMEPLAY_TAG(TAG_Stat_Fuel, "Stat.Fuel");

void UFuelFragment::InitializeInstance(FQMItemInstance& Instance, FRandomStream& Random) const
{
	Instance.State.SetStat(TAG_Stat_Fuel, Capacity);
}

void UFuelFragment::AppendTooltip(const FQMItemInstance& Instance, TArray<FQMTooltipLine>& OutLines) const
{
	Super::AppendTooltip(Instance, OutLines);
	OutLines.Emplace(NSLOCTEXT("MyGame", "Fuel", "Fuel"), FText::AsPercent(Instance.State.GetStat(TAG_Stat_Fuel) / Capacity));
}
```

The lantern consumes it with **Set Item Stat** on the server. Further functions that can be overridden are described in `QMItemFragment.h`: additional containers, stat modifiers, the value, and how copies are stacked.

## Prices

Create a Blueprint with the parent class **Quartermaster Vendor** and override **Get Price Multiplier**. It receives the item, the customer, and whether the customer is buying or selling.

## Pickups with effects

Create a Blueprint with the parent class **QMWorldItem**, and select it as **World Item Class** in the project settings. Override **Update Appearance** to add, for example, a light in the color of the rarity. Call the parent function, so that the mesh is still shown.

## Adding items from code

```cpp
#include "GameFramework/Pawn.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemRegistry.h"

void GiveReward(APawn& Winner)
{
	UQMInventoryComponent* Inventory = UQMInventoryComponent::FindOn(&Winner);
	UQMItemDefinition* Trophy = UQMItemRegistry::Get()->FindItemById(TEXT("Trophy"));
	if (Inventory && Trophy)
	{
		const FQMOperationResult Result = Inventory->AddItem(Trophy, 1);
		if (!Result.Succeeded())
		{
			UE_LOG(LogTemp, Display, TEXT("No trophy: %s"), *UEnum::GetValueAsString(Result.Code));
		}
	}
}
```

Add `"Quartermaster"` to the dependencies in the `Build.cs` file of your module, and `"QuartermasterUI"` if you use classes of the interface.

All functions that change something return a **result** with a code, the requested and the processed quantity. *Partial* means that only a part was possible, for example because the inventory was full.

## Searching

**Find Items** and **Count Matching** take a query: an item, tags, a minimum rarity, a part of the name, or a combination. The category and the rarity of an item count as tags. **Consume Matching** removes what matches the query, for example any five pieces of wood.
