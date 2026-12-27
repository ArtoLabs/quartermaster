// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Trade/QMCurrency.h"

#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemFragments.h"
#include "Items/QMItemRegistry.h"
#include "QMSettings.h"
#include "QuartermasterModule.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	const UQMFragment_Currency* GetCoin(const UQMItemDefinition* Item, FName Currency)
	{
		const UQMFragment_Currency* Coin = Item ? Item->FindFragment<UQMFragment_Currency>() : nullptr;
		return Coin && QMCurrency::Resolve(Coin->CurrencyName) == Currency ? Coin : nullptr;
	}

	/** Coins that somebody has set aside or put into a trade are not spent. */
	bool CanSpend(const FQMItemInstance& Item)
	{
		return !Item.HasFlag(EQMItemFlags::Locked | EQMItemFlags::Reserved);
	}
}

FName QMCurrency::Resolve(FName Currency)
{
	return Currency.IsNone() ? UQMSettings::Get().DefaultCurrency : Currency;
}

TArray<UQMItemDefinition*> QMCurrency::GetCoins(FName Currency)
{
	Currency = Resolve(Currency);
	TArray<UQMItemDefinition*> Coins;
	if (UQMItemRegistry* Registry = UQMItemRegistry::Get())
	{
		// The list of coins hardly ever changes, while prices are calculated all the time.
		static TMap<FName, TArray<TWeakObjectPtr<UQMItemDefinition>>> CoinsByCurrency;
		static bool bListening = false;
		if (!bListening)
		{
			bListening = true;
			Registry->OnRegistryChanged.AddLambda([] { CoinsByCurrency.Reset(); });
		}
		if (const TArray<TWeakObjectPtr<UQMItemDefinition>>* Known = CoinsByCurrency.Find(Currency))
		{
			for (const TWeakObjectPtr<UQMItemDefinition>& Coin : *Known)
			{
				if (Coin.IsValid())
				{
					Coins.Add(Coin.Get());
				}
			}
			if (Coins.Num() == Known->Num())
			{
				return Coins;
			}
			Coins.Reset();
		}

		for (UQMItemDefinition* Item : Registry->GetAllItems())
		{
			if (Item->bInventoryCompatible && GetCoin(Item, Currency))
			{
				Coins.Add(Item);
			}
		}
		Coins.Sort([Currency](const UQMItemDefinition& A, const UQMItemDefinition& B) { return GetCoin(&A, Currency)->UnitValue > GetCoin(&B, Currency)->UnitValue; });
		TArray<TWeakObjectPtr<UQMItemDefinition>>& Known = CoinsByCurrency.FindOrAdd(Currency);
		for (UQMItemDefinition* Coin : Coins)
		{
			Known.Add(Coin);
		}
	}
	return Coins;
}

int64 QMCurrency::Count(const UQMInventoryComponent& Inventory, FName Currency)
{
	Currency = Resolve(Currency);
	int64 Total = 0;
	for (const FQMInventoryEntry& Entry : Inventory.GetEntries())
	{
		const UQMFragment_Currency* Coin = GetCoin(Entry.Item.Definition, Currency);
		Total += Coin && CanSpend(Entry.Item) ? static_cast<int64>(Coin->UnitValue) * Entry.Item.Quantity : 0;
	}
	return Total;
}

int64 QMCurrency::MakeCoins(int64 Amount, FName Currency, TArray<FQMItemQuantity>& OutCoins)
{
	Currency = Resolve(Currency);
	for (UQMItemDefinition* Coin : GetCoins(Currency))
	{
		const int64 UnitValue = FMath::Max(1, GetCoin(Coin, Currency)->UnitValue);
		const int64 Units = FMath::Min<int64>(Amount / UnitValue, MAX_int32);
		if (Units > 0)
		{
			OutCoins.Emplace(Coin, static_cast<int32>(Units));
			Amount -= Units * UnitValue;
		}
	}
	return Amount;
}

EQMResult QMCurrency::Give(UQMInventoryComponent& Inventory, int64 Amount, FName Currency)
{
	if (Amount <= 0)
	{
		return Amount == 0 ? EQMResult::Success : EQMResult::InvalidRequest;
	}
	TArray<FQMItemQuantity> Coins;
	if (MakeCoins(Amount, Currency, Coins) > 0)
	{
		UE_LOG(LogQuartermaster, Warning, TEXT("The currency '%s' has no coin that is small enough to pay out %lld."), *Resolve(Currency).ToString(), Amount);
		return EQMResult::InvalidRequest;
	}
	FRandomStream Random(0);
	FQMInventoryTransaction Transaction({ &Inventory });
	for (const FQMItemQuantity& Coin : Coins)
	{
		const FQMOperationResult Added = Inventory.AddItemQuietly(Coin.Item->CreateInstance(Coin.Quantity, 0, Random));
		if (Added.Code != EQMResult::Success)
		{
			return Added.Code == EQMResult::Partial ? EQMResult::NoSpace : Added.Code;
		}
	}
	Transaction.Commit();
	return EQMResult::Success;
}

EQMResult QMCurrency::Pay(UQMInventoryComponent& Inventory, int64 Amount, FName Currency)
{
	Currency = Resolve(Currency);
	if (Amount <= 0)
	{
		return Amount == 0 ? EQMResult::Success : EQMResult::InvalidRequest;
	}
	if (Count(Inventory, Currency) < Amount)
	{
		return EQMResult::NotEnoughMoney;
	}

	struct FStack
	{
		FGuid Id;
		int64 UnitValue;
		int32 Quantity;
	};
	TArray<FStack> Stacks;
	for (const FQMInventoryEntry& Entry : Inventory.GetEntries())
	{
		if (const UQMFragment_Currency* Coin = GetCoin(Entry.Item.Definition, Currency); Coin && CanSpend(Entry.Item))
		{
			Stacks.Add({ Entry.Item.Id, FMath::Max(1, Coin->UnitValue), Entry.Item.Quantity });
		}
	}

	// Pay as exactly as possible with large coins, then cover the rest with one more coin and take the change.
	Stacks.Sort([](const FStack& A, const FStack& B) { return A.UnitValue != B.UnitValue ? A.UnitValue > B.UnitValue : A.Quantity < B.Quantity; });
	FQMInventoryTransaction Transaction({ &Inventory });
	int64 Remaining = Amount;
	for (FStack& Stack : Stacks)
	{
		const int32 Units = static_cast<int32>(FMath::Min<int64>(Remaining / Stack.UnitValue, Stack.Quantity));
		if (Units > 0)
		{
			Inventory.RemoveItem(Stack.Id, Units);
			Stack.Quantity -= Units;
			Remaining -= Units * Stack.UnitValue;
		}
	}
	for (int32 Index = Stacks.Num() - 1; Index >= 0 && Remaining > 0; --Index)
	{
		// The smallest coin that is worth more than the rest.
		if (Stacks[Index].Quantity > 0 && Stacks[Index].UnitValue >= Remaining)
		{
			Inventory.RemoveItem(Stacks[Index].Id, 1);
			Remaining -= Stacks[Index].UnitValue;
		}
	}
	if (Remaining > 0)
	{
		return EQMResult::NotEnoughMoney;
	}
	const EQMResult Change = Give(Inventory, -Remaining, Currency);
	if (Change == EQMResult::Success)
	{
		Transaction.Commit();
	}
	return Change;
}

FText QMCurrency::Format(int64 Amount, FName Currency)
{
	TArray<FQMItemQuantity> Coins;
	MakeCoins(FMath::Max<int64>(0, Amount), Currency, Coins);
	if (Coins.Num() == 0)
	{
		const TArray<UQMItemDefinition*> Known = GetCoins(Currency);
		if (Known.Num() == 0)
		{
			return FText::AsNumber(Amount);
		}
		Coins.Emplace(Known.Last(), 0);
	}
	TArray<FText> Parts;
	for (const FQMItemQuantity& Coin : Coins)
	{
		const FText& ShortName = Coin.Item->FindFragment<UQMFragment_Currency>()->ShortName;
		Parts.Add(FText::Format(LOCTEXT("CoinAmount", "{0} {1}"), FText::AsNumber(Coin.Quantity), ShortName.IsEmpty() ? Coin.Item->DisplayName : ShortName));
	}
	return FText::Join(FText::AsCultureInvariant(TEXT(", ")), Parts);
}

#undef LOCTEXT_NAMESPACE
