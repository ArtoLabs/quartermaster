// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Inventory/QMContainerTypes.h"
#include "Items/QMItemInstance.h"
#include "QMUITypes.generated.h"

class UQMInventoryComponent;
class UQMVendorComponent;
struct FKey;

/** Short texts that several widgets need. */
namespace QMUIText
{
	QUARTERMASTERUI_API FText GetCategoryName(const FGameplayTag& Category);
	/** Short enough for an item slot, for example 12.5k. */
	QUARTERMASTERUI_API FText GetQuantity(int32 Quantity);
	QUARTERMASTERUI_API FText GetDuration(float Seconds);
	QUARTERMASTERUI_API FText GetKey(const FKey& Key);
}

/** The fonts of a theme. */
UENUM(BlueprintType)
enum class EQMTextStyle : uint8
{
	Title,
	Heading,
	Body,
	Small,
	/** Quantities on item icons. */
	Number
};

/** The symbols of a theme. */
UENUM(BlueprintType)
enum class EQMUIIcon : uint8
{
	None,
	Backpack,
	Chest,
	Hammer,
	Cart,
	Handshake,
	Search,
	Sort,
	Weight,
	Coins,
	Clock,
	Star,
	Lock,
	Junk,
	Bag,
	Hand,
	Shield,
	Swap,
	TakeAll,
	StoreAll,
	StoreMatching,
	Split,
	Move,
	Drop,
	Trash,
	Pencil,
	Wrench,
	Recycle,
	Eye,
	Book,
	Broken,
	Check,
	Close,
	Plus,
	Minus,
	ArrowLeft,
	ArrowRight,
	ArrowDown,
	Info,
	Warning
};

UENUM(BlueprintType)
enum class EQMButtonStyle : uint8
{
	Normal,
	/** The main action of a panel. */
	Primary,
	/** Has no background until the mouse is over it. */
	Quiet,
	/** Destroys something. */
	Danger
};

/** Everything a player can do with an item. */
UENUM(BlueprintType)
enum class EQMItemCommand : uint8
{
	/** Whatever makes the most sense in the current situation: take, sell, offer, use, equip or open. */
	Primary,
	Use,
	Equip,
	Unequip,
	/** Moves the item to the other open container. */
	Transfer,
	Buy,
	BuyAmount,
	BuyBack,
	Sell,
	SellAmount,
	Offer,
	OfferAmount,
	Withdraw,
	OpenContainer,
	Move,
	Split,
	Drop,
	DropAmount,
	Inspect,
	Read,
	Favorite,
	Lock,
	Junk,
	Rename,
	Repair,
	Salvage,
	Destroy,
	/** An entry that a Blueprint has added. */
	Custom
};

/** An item together with the place where it is shown. */
USTRUCT(BlueprintType)
struct QUARTERMASTERUI_API FQMItemContext
{
	GENERATED_BODY()

	/** The stack. */
	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	FQMItemInstance Item;

	/** The inventory that contains the item. Not set for things that are only shown, such as the results of a recipe. */
	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	TObjectPtr<UQMInventoryComponent> Inventory;

	/** Where the stack is. */
	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	FQMSlotRef Slot;

	/** Set if the item is for sale. */
	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	TObjectPtr<UQMVendorComponent> Vendor;

	/** The player has sold this item and can have it back. */
	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	bool bBuyback = false;

	/** The player has offered this item in a trade. */
	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	bool bOffered = false;

	/** Price of one unit, or of everything in case of a buyback. */
	UPROPERTY(BlueprintReadWrite, Category = "Quartermaster")
	int64 Price = 0;

	bool IsValid() const { return Item.IsValid(); }
};

/** An additional entry for the menu of an item. */
USTRUCT(BlueprintType)
struct QUARTERMASTERUI_API FQMCustomCommand
{
	GENERATED_BODY()

	/** Passed to On Custom Command when the player chooses the entry. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	FName Name;

	/** Text of the entry. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	FText Label;

	/** Symbol of the entry. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	EQMUIIcon Icon = EQMUIIcon::None;

	/** Disable to show the entry grayed out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	bool bEnabled = true;
};

/** Which items of a container are highlighted. */
USTRUCT(BlueprintType)
struct QUARTERMASTERUI_API FQMItemFilter
{
	GENERATED_BODY()

	/** Matches names, categories and descriptions. Several words all have to match. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	FString Text;

	/** Only items of this category. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster", meta = (Categories = "Quartermaster.Category"))
	FGameplayTag Category;

	bool IsActive() const { return !Text.IsEmpty() || Category.IsValid(); }
	bool Matches(const FQMItemInstance& Item) const;

	/** True if every word of the search text occurs in the given text. */
	static bool MatchesText(const FString& SearchText, const FString& Text);

	bool operator==(const FQMItemFilter& Other) const { return Text == Other.Text && Category == Other.Category; }
	bool operator!=(const FQMItemFilter& Other) const { return !(*this == Other); }
};
