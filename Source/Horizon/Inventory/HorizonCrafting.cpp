// HORIZON – Islands of Tomorrow
#include "Inventory/HorizonCrafting.h"

#include "Core/HorizonGameState.h"
#include "Engine/World.h"
#include "Inventory/HorizonInventoryComponent.h"

namespace HorizonCrafting
{
	UHorizonInventoryComponent* GetSettlementStorage(const UWorld* World)
	{
		const AHorizonGameState* GS = World ? World->GetGameState<AHorizonGameState>() : nullptr;
		return GS ? GS->GetSettlementStorage() : nullptr;
	}

	int32 CountAvailable(const FGameplayTag& ItemId, const UHorizonInventoryComponent* Personal, const UHorizonInventoryComponent* Storage)
	{
		return (Personal ? Personal->GetCount(ItemId) : 0) + (Storage ? Storage->GetCount(ItemId) : 0);
	}

	TArray<FHorizonItemStack> Normalize(TConstArrayView<FHorizonItemStack> Stacks)
	{
		TArray<FHorizonItemStack> Out;
		for (const FHorizonItemStack& S : Stacks)
		{
			if (!S.ItemId.IsValid() || S.Count <= 0)
			{
				continue;
			}
			if (FHorizonItemStack* Existing = Out.FindByPredicate([&](const FHorizonItemStack& E) { return E.ItemId == S.ItemId; }))
			{
				Existing->Count += S.Count;
			}
			else
			{
				Out.Add(S);
			}
		}
		return Out;
	}

	bool CanAfford(TConstArrayView<FHorizonItemStack> Cost, const UHorizonInventoryComponent* Personal, const UHorizonInventoryComponent* Storage)
	{
		for (const FHorizonItemStack& S : Normalize(Cost))
		{
			if (CountAvailable(S.ItemId, Personal, Storage) < S.Count)
			{
				return false;
			}
		}
		return true;
	}

	bool Consume(TConstArrayView<FHorizonItemStack> Cost, UHorizonInventoryComponent* Personal, UHorizonInventoryComponent* Storage)
	{
		if (!CanAfford(Cost, Personal, Storage))
		{
			return false;
		}
		TArray<FHorizonItemStack> FromPersonal;
		TArray<FHorizonItemStack> FromStorage;
		for (const FHorizonItemStack& S : Normalize(Cost))
		{
			const int32 Own = Personal ? FMath::Min(Personal->GetCount(S.ItemId), S.Count) : 0;
			if (Own > 0)
			{
				FromPersonal.Add({S.ItemId, Own});
			}
			if (S.Count - Own > 0)
			{
				FromStorage.Add({S.ItemId, S.Count - Own});
			}
		}
		// Both splits were verified above; each RemoveItems is itself all-or-nothing.
		if (!FromPersonal.IsEmpty() && !Personal->RemoveItems(FromPersonal))
		{
			return false;
		}
		if (!FromStorage.IsEmpty() && !Storage->RemoveItems(FromStorage))
		{
			// Unreachable after CanAfford; refund so a bug never destroys items.
			for (const FHorizonItemStack& S : FromPersonal)
			{
				Personal->AddItem(S.ItemId, S.Count, false);
			}
			return false;
		}
		return true;
	}
}
