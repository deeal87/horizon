// HORIZON – Islands of Tomorrow
#pragma once

#include "Core/HorizonGameData.h"

class APawn;
class UHorizonInventoryComponent;

/**
 * Shared resource rules for coop: costs are paid from the player's pouch first, then from the
 * settlement storage (GameState). Tools in the pouch boost harvesting.
 */
namespace HorizonEconomy
{
	HORIZON_API UHorizonInventoryComponent* GetStorage(const UObject* WorldContext);
	HORIZON_API UHorizonInventoryComponent* GetPouch(const APawn* Pawn);

	/** Pouch + settlement storage. */
	HORIZON_API int32 CountAvailable(const APawn* Pawn, const FGameplayTag& Item);
	HORIZON_API bool CanAfford(const APawn* Pawn, TConstArrayView<FHorizonItemStack> Cost);

	/** Server only. All-or-nothing. */
	HORIZON_API bool Pay(APawn* Pawn, TConstArrayView<FHorizonItemStack> Cost);

	/** Best tool bonus in the pawn's pouch for a node id (e.g. Steinaxt → Node.Tree.*). */
	HORIZON_API int32 ToolBonus(const APawn* Pawn, const FGameplayTag& NodeId);
}
