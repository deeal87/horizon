// HORIZON – Islands of Tomorrow
#pragma once

#include "Core/HorizonGameData.h"

class UHorizonInventoryComponent;
class UWorld;

/**
 * Shared rules for spending items from a player's pouch plus the settlement storage.
 * Used by crafting, building and the UI, so client previews and server checks agree.
 * Either inventory may be null (e.g. no storage before the game state exists).
 */
namespace HorizonCrafting
{
	/** Settlement storage of the world (AHorizonGameState), or nullptr. */
	HORIZON_API UHorizonInventoryComponent* GetSettlementStorage(const UWorld* World);

	HORIZON_API int32 CountAvailable(const FGameplayTag& ItemId, const UHorizonInventoryComponent* Personal, const UHorizonInventoryComponent* Storage);

	HORIZON_API bool CanAfford(TConstArrayView<FHorizonItemStack> Cost, const UHorizonInventoryComponent* Personal, const UHorizonInventoryComponent* Storage);

	/**
	 * Authority only. Takes Cost from Personal first, the remainder from Storage. All-or-nothing:
	 * returns false and changes nothing if the combined amount is not enough.
	 */
	HORIZON_API bool Consume(TConstArrayView<FHorizonItemStack> Cost, UHorizonInventoryComponent* Personal, UHorizonInventoryComponent* Storage);

	/** Merges duplicate item ids (recipes may list an item twice). */
	HORIZON_API TArray<FHorizonItemStack> Normalize(TConstArrayView<FHorizonItemStack> Stacks);
}
