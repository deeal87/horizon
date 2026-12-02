// HORIZON – Islands of Tomorrow
#include "Inventory/HorizonEconomy.h"

#include "Algo/AllOf.h"
#include "Core/HorizonGameState.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Inventory/HorizonInventoryComponent.h"

namespace
{
	FHorizonItemStack MakeStack(const FGameplayTag& Item, int32 Count)
	{
		FHorizonItemStack Stack;
		Stack.ItemId = Item;
		Stack.Count = Count;
		return Stack;
	}
}

namespace HorizonEconomy
{
	UHorizonInventoryComponent* GetStorage(const UObject* WorldContext)
	{
		const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		const AHorizonGameState* GS = World ? World->GetGameState<AHorizonGameState>() : nullptr;
		return GS ? GS->GetStorage() : nullptr;
	}

	UHorizonInventoryComponent* GetPouch(const APawn* Pawn)
	{
		return Pawn ? Pawn->FindComponentByClass<UHorizonInventoryComponent>() : nullptr;
	}

	int32 CountAvailable(const APawn* Pawn, const FGameplayTag& Item)
	{
		const UHorizonInventoryComponent* Pouch = GetPouch(Pawn);
		const UHorizonInventoryComponent* Storage = GetStorage(Pawn);
		return (Pouch ? Pouch->GetCount(Item) : 0) + (Storage ? Storage->GetCount(Item) : 0);
	}

	bool CanAfford(const APawn* Pawn, TConstArrayView<FHorizonItemStack> Cost)
	{
		return Algo::AllOf(Cost, [Pawn](const FHorizonItemStack& S) { return CountAvailable(Pawn, S.ItemId) >= S.Count; });
	}

	bool Pay(APawn* Pawn, TConstArrayView<FHorizonItemStack> Cost)
	{
		UHorizonInventoryComponent* Pouch = GetPouch(Pawn);
		UHorizonInventoryComponent* Storage = GetStorage(Pawn);
		if (!Pouch || !Pawn->HasAuthority() || !CanAfford(Pawn, Cost))
		{
			return false;
		}
		TArray<FHorizonItemStack> FromPouch, FromStorage;
		for (const FHorizonItemStack& S : Cost)
		{
			const int32 Own = FMath::Min(Pouch->GetCount(S.ItemId), S.Count);
			if (Own > 0)
			{
				FromPouch.Add(MakeStack(S.ItemId, Own));
			}
			if (S.Count - Own > 0)
			{
				FromStorage.Add(MakeStack(S.ItemId, S.Count - Own));
			}
		}
		const bool bOk = Pouch->RemoveItems(FromPouch) && (FromStorage.IsEmpty() || (Storage && Storage->RemoveItems(FromStorage)));
		ensureMsgf(bOk, TEXT("Pay failed after CanAfford succeeded"));
		return bOk;
	}

	int32 ToolBonus(const APawn* Pawn, const FGameplayTag& NodeId)
	{
		const UHorizonInventoryComponent* Pouch = GetPouch(Pawn);
		int32 Best = 0;
		for (const FHorizonInventoryEntry& Entry : Pouch ? Pouch->GetEntries() : TArray<FHorizonInventoryEntry>())
		{
			const FHorizonItemDef* Def = UHorizonGameData::Get().FindItem(Entry.ItemId);
			if (Def && Entry.Count > 0 && Def->BoostsNodes.IsValid() && NodeId.MatchesTag(Def->BoostsNodes))
			{
				Best = FMath::Max(Best, Def->BonusYield);
			}
		}
		return Best;
	}
}
