// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "QMTypes.h"

class UQMInventoryComponent;

/**
 * Money. Any item with a Currency fragment is a coin, so money can be carried, dropped, looted and traded like everything
 * else. Amounts are counted in the smallest denomination. An empty currency name stands for the project's default currency.
 */
namespace QMCurrency
{
	/** All coins of a currency, most valuable first. */
	QUARTERMASTER_API TArray<UQMItemDefinition*> GetCoins(FName Currency);

	/** Total worth of the coins in an inventory. */
	QUARTERMASTER_API int64 Count(const UQMInventoryComponent& Inventory, FName Currency);

	/** Splits an amount into as few coins as possible. Returns what is left because no coin is small enough. */
	QUARTERMASTER_API int64 MakeCoins(int64 Amount, FName Currency, TArray<FQMItemQuantity>& OutCoins);

	/**
	 * Takes coins worth an amount out of an inventory and returns the change. Takes nothing if the money is not enough or
	 * the change does not fit.
	 */
	QUARTERMASTER_API EQMResult Pay(UQMInventoryComponent& Inventory, int64 Amount, FName Currency);

	/** Adds coins worth an amount. Adds nothing if they do not fit. */
	QUARTERMASTER_API EQMResult Give(UQMInventoryComponent& Inventory, int64 Amount, FName Currency);

	/** For example "3 Gold, 25 Silver". */
	QUARTERMASTER_API FText Format(int64 Amount, FName Currency);

	/** Replaces an empty name with the default currency. */
	QUARTERMASTER_API FName Resolve(FName Currency);
}
