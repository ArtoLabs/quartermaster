// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Components/ActorComponent.h"
#include "Inventory/QMInventoryRequest.h"
#include "Items/QMItemInstance.h"
#include "World/QMInteractable.h"
#include "QMVendorComponent.generated.h"

class UQMInventoryComponent;
class UQMItemCondition;
class UQMLootTable;
class UQMVendorComponent;

/** An item that a vendor regularly has for sale. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMVendorGood
{
	GENERATED_BODY()

	/** What is for sale. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vendor")
	TObjectPtr<UQMItemDefinition> Item;

	/** Units in stock after each delivery. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vendor", meta = (ClampMin = "1", EditCondition = "!bUnlimited"))
	int32 Quantity = 1;

	/** Never runs out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vendor")
	bool bUnlimited = false;

	/** Fixed price per unit. 0 calculates the price from the value of the item. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vendor", meta = (ClampMin = "0"))
	int32 FixedPrice = 0;

	/** What a customer must fulfill to buy it, for example a reputation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Instanced, NotReplicated, Category = "Vendor")
	TArray<TObjectPtr<UQMItemCondition>> Conditions;
};

/** Something a customer sold recently and can have back for the same price. */
USTRUCT(BlueprintType)
struct QUARTERMASTER_API FQMBuybackItem
{
	GENERATED_BODY()

	/** Only this customer can have it back. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	TObjectPtr<UQMInventoryComponent> Customer;

	/** What was sold. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	FQMItemInstance Item;

	/** Price of the whole stack. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster")
	int64 Price = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQMVendorEvent, UQMVendorComponent*, Vendor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_SixParams(FQMVendorTradeEvent, UQMVendorComponent*, Vendor, UQMInventoryComponent*, Customer, UQMItemDefinition*, Item, int32, Quantity, int64, Price, bool, bCustomerBought);

/**
 * Turns an actor into a shop. Players open it by interacting with the actor. The goods are kept in an inventory of their
 * own, so a merchant can still have equipment and pockets. Prices are paid with items that have a Currency fragment.
 */
UCLASS(Blueprintable, ClassGroup = (Quartermaster), HideCategories = (Activation, Cooking, AssetUserData, ComponentReplication, Navigation, Tags, Variable),
	meta = (BlueprintSpawnableComponent, DisplayName = "Quartermaster Vendor"))
class QUARTERMASTER_API UQMVendorComponent : public UActorComponent, public IQMInteractable, public IQMRequestHandler
{
	GENERATED_BODY()

public:
	UQMVendorComponent();

	/** Name shown to players, for example "Old Tom's Smithy". Uses the actor's name if empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Vendor")
	FText DisplayName;

	/** Close the shop for the moment, for example at night. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Vendor")
	bool bOpenForBusiness = true;

	// ------------------------------------------------------------------------------------------------------- Goods

	/** Items that are always for sale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Goods", meta = (TitleProperty = "Item"))
	TArray<FQMVendorGood> Goods;

	/** Random goods in addition to the regular ones. They change with every delivery. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Goods")
	TObjectPtr<UQMLootTable> RandomGoods;

	/** Level of the goods. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Goods", meta = (ClampMin = "0"))
	int32 GoodsLevel = 0;

	/** Seconds between deliveries that fill up the stock. 0 never delivers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Goods", meta = (ClampMin = "0", Units = "s"))
	float DeliveryInterval = 600.f;

	// ------------------------------------------------------------------------------------------------------ Prices

	/** Currency this vendor accepts. Leave empty for the default currency of the project. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prices")
	FName Currency;

	/** Price of an item for sale, relative to its value. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Prices", meta = (ClampMin = "0"))
	float Markup = 1.f;

	/** What the vendor pays for an item, relative to its value. Never more than what it would cost here. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Prices", meta = (ClampMin = "0"))
	float BuyRatio = 0.25f;

	/**
	 * How strongly prices react to supply. At 0.5, an item that is almost sold out costs up to 50% more, and one the vendor
	 * has far too many of costs 50% less. 0 keeps prices fixed.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Prices", meta = (ClampMin = "0", ClampMax = "0.9"))
	float SupplyEffect = 0.f;

	/** The vendor only has a certain amount of money and cannot buy more than that. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Prices")
	bool bLimitedMoney = false;

	/** Money the vendor has after each delivery, in the smallest denomination. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prices", meta = (ClampMin = "0", EditCondition = "bLimitedMoney"))
	int32 StartingMoney = 1000;

	// ------------------------------------------------------------------------------------------------ Buying from players

	/** Players can sell something here. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Buying from Players")
	bool bBuysItems = true;

	/** Only buy items that match this query. Leave empty to buy everything that can be sold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Buying from Players", meta = (EditCondition = "bBuysItems"))
	FGameplayTagQuery BuysOnly;

	/** How many of the last stacks a player sold can be bought back for the same price. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buying from Players", meta = (ClampMin = "0", ClampMax = "50", EditCondition = "bBuysItems"))
	int32 BuybackSlots = 8;

	/** Offer what players sold to other players once it can no longer be bought back, until the next delivery. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buying from Players", meta = (EditCondition = "bBuysItems"))
	bool bResellsItems = true;

	// ------------------------------------------------------------------------------------------------------ Events

	/** Goods, prices or the list of items to buy back have changed. Raised everywhere. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMVendorEvent OnVendorChanged;

	/** Something was sold or bought. Raised on the server. */
	UPROPERTY(BlueprintAssignable, Category = "Quartermaster|Events")
	FQMVendorTradeEvent OnTraded;

	// --------------------------------------------------------------------------------------------------- Information

	/** The inventory that holds the goods. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Vendor")
	UQMInventoryComponent* GetStock() const { return Stock; }

	/** Name shown to players. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Vendor")
	FText GetVendorName() const;

	/** Everything that is for sale right now. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Vendor")
	TArray<FQMInventoryEntry> GetItemsForSale() const;

	/** What a customer has to pay for units of an item. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Vendor")
	int64 GetBuyPrice(const FQMItemInstance& Item, const UQMInventoryComponent* Customer, int32 Quantity = 1) const;

	/** What a customer gets for units of an item. 0 if the vendor does not want it. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Vendor")
	int64 GetSellPrice(const FQMItemInstance& Item, const UQMInventoryComponent* Customer, int32 Quantity = 1) const;

	/** Changes prices for certain customers, for example depending on their reputation. Override it in a Blueprint child. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quartermaster|Vendor")
	float GetPriceMultiplier(const FQMItemInstance& Item, const UQMInventoryComponent* Customer, bool bCustomerBuys) const;

	/** Whether the vendor would buy a stack, and if not, why. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Vendor")
	FQMOperationResult CanSell(UQMInventoryComponent* Customer, FGuid ItemId) const;

	/** Whether a customer fulfills the conditions for buying an item. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Vendor")
	FQMOperationResult CanBuy(UQMInventoryComponent* Customer, FGuid ItemId, int32 Quantity = 1) const;

	/** True if the vendor never runs out of an item. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Vendor")
	bool HasUnlimitedStock(const UQMItemDefinition* Item) const;

	/** What a customer can buy back, most recent first. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Vendor")
	TArray<FQMBuybackItem> GetBuybackItems(const UQMInventoryComponent* Customer) const;

	/** Money the vendor has. Only meaningful if it is limited. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|Vendor")
	int64 GetMoney() const;

	// ------------------------------------------------------------------------------------------------- Trading (server)

	/** Sells units of an item to a customer. Refused if it costs more than ExpectedPrice. Server only; clients use Request Buy. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Vendor")
	FQMOperationResult Buy(UQMInventoryComponent* Customer, FGuid ItemId, int32 Quantity = 1, int64 ExpectedPrice = -1);

	/** Buys units of an item from a customer. Refused if it pays less than ExpectedPrice. Server only; clients use Request Sell. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Vendor")
	FQMOperationResult Sell(UQMInventoryComponent* Customer, FGuid ItemId, int32 Quantity = 0, int64 ExpectedPrice = -1);

	/** Sells everything the customer has marked as junk. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Vendor")
	FQMOperationResult SellJunk(UQMInventoryComponent* Customer);

	/** Returns something a customer has sold for the same price. Server only; clients use Request Buy Back. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Vendor")
	FQMOperationResult BuyBack(UQMInventoryComponent* Customer, FGuid ItemId);

	/** Brings the regular goods and the money back to their normal amount and replaces everything else that is for sale. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Vendor")
	void Restock();

	/** Replaces the regular goods. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|Vendor")
	void SetGoods(const TArray<FQMVendorGood>& NewGoods);

	// IQMInteractable
	virtual bool GetInteraction_Implementation(UQMInventoryComponent* User, FQMInteractionInfo& Info) const override;
	virtual FQMOperationResult Interact_Implementation(UQMInventoryComponent* User, bool bAlternate) override;

	// IQMRequestHandler
	virtual FQMOperationResult HandleRequest(UQMInventoryComponent& Requester, const FQMRequest& Request) override;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_Vendor();
	UFUNCTION()
	void HandleStockChanged(UQMInventoryComponent* Inventory);

	const FQMVendorGood* FindGood(const UQMItemDefinition* Item) const;
	double GetUnitPrice(const FQMItemInstance& Item, const UQMInventoryComponent* Customer) const;
	EQMResult CheckCustomer(const UQMInventoryComponent* Customer) const;
	void PutOnShelf(const FQMItemInstance& Item);
	void AddToBuyback(UQMInventoryComponent& Customer, const FQMItemInstance& Item, int64 Price);
	void NotifyChanged();

	/** Exists on the server and is replicated from there. */
	UPROPERTY(ReplicatedUsing = OnRep_Vendor, Transient)
	TObjectPtr<UQMInventoryComponent> Stock;

	UPROPERTY(ReplicatedUsing = OnRep_Vendor, Transient)
	TArray<FQMBuybackItem> SoldItems;

	FTimerHandle DeliveryTimer;
};
