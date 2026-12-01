// HORIZON – Islands of Tomorrow
#include "Inventory/HorizonCraftingComponent.h"

#include "Building/HorizonBuildable.h"
#include "Core/HorizonGameData.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/HorizonCrafting.h"
#include "Inventory/HorizonInventoryComponent.h"
#include "UI/HorizonUISubsystem.h"

#define LOCTEXT_NAMESPACE "HorizonCrafting"

UHorizonCraftingComponent::UHorizonCraftingComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

UHorizonInventoryComponent* UHorizonCraftingComponent::GetPersonal() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UHorizonInventoryComponent>() : nullptr;
}

bool UHorizonCraftingComponent::IsInReach(const AHorizonBuildable* Station) const
{
	return Station && GetOwner() && FVector::DistSquared(Station->GetActorLocation(), GetOwner()->GetActorLocation()) <= FMath::Square(StationReach);
}

// ---------------------------------------------------------------- Rules (shared by UI, server and tests)

bool UHorizonCraftingComponent::CanCraft(const FHorizonRecipeDef& Recipe, const UHorizonInventoryComponent* Personal, const UHorizonInventoryComponent* Storage, FText& OutReason)
{
	if (!HorizonCrafting::CanAfford(Recipe.Inputs, Personal, Storage))
	{
		OutReason = LOCTEXT("Missing", "Nicht genug Material");
		return false;
	}
	if (!Personal || !Personal->CanAdd(HorizonCrafting::Normalize(Recipe.Outputs)))
	{
		OutReason = LOCTEXT("Full", "Kein Platz im Inventar");
		return false;
	}
	return true;
}

bool UHorizonCraftingComponent::ExecuteCraft(const FHorizonRecipeDef& Recipe, UHorizonInventoryComponent& Personal, UHorizonInventoryComponent* Storage, FText& OutReason)
{
	if (!CanCraft(Recipe, &Personal, Storage, OutReason) || !HorizonCrafting::Consume(Recipe.Inputs, &Personal, Storage))
	{
		return false;
	}
	for (const FHorizonItemStack& Out : HorizonCrafting::Normalize(Recipe.Outputs))
	{
		Personal.AddItem(Out.ItemId, Out.Count);
	}
	return true;
}

int32 UHorizonCraftingComponent::ExecuteTransfer(UHorizonInventoryComponent& From, UHorizonInventoryComponent& To, const FGameplayTag& ItemId, int32 Count)
{
	TArray<FHorizonItemStack> Candidates;
	if (ItemId.IsValid())
	{
		Candidates.Add({ItemId, FMath::Min(Count, From.GetCount(ItemId))});
	}
	else
	{
		Candidates = From.ToStacks();
	}
	int32 Moved = 0;
	for (const FHorizonItemStack& S : Candidates)
	{
		const int32 N = FMath::Min(S.Count, To.GetSpaceFor(S.ItemId));
		if (N > 0 && From.RemoveItems({{S.ItemId, N}}))
		{
			To.AddItem(S.ItemId, N, /*bNotifyOwner*/ false);
			Moved += N;
		}
	}
	return Moved;
}

// ---------------------------------------------------------------- Requests (owning client)

void UHorizonCraftingComponent::RequestCraft(AHorizonBuildable* Station, const FGameplayTag& RecipeId)
{
	ServerCraft(Station, RecipeId);
}

void UHorizonCraftingComponent::RequestTransfer(AHorizonBuildable* Station, const FGameplayTag& ItemId, int32 Count, bool bDeposit)
{
	ServerTransfer(Station, ItemId, Count, bDeposit);
}

void UHorizonCraftingComponent::RequestSetProduction(AHorizonBuildable* Station, bool bEnabled)
{
	ServerSetProduction(Station, bEnabled);
}

// ---------------------------------------------------------------- Server

void UHorizonCraftingComponent::ServerCraft_Implementation(AHorizonBuildable* Station, FGameplayTag RecipeId)
{
	const FHorizonBuildableDef* Def = Station ? Station->GetDef() : nullptr;
	const FHorizonRecipeDef* Recipe = UHorizonGameData::Get().FindRecipe(RecipeId);
	UHorizonInventoryComponent* Personal = GetPersonal();
	if (!Def || !Recipe || !Personal || !Def->Recipes.Contains(RecipeId) || !IsInReach(Station))
	{
		return;
	}
	FText Reason;
	if (ExecuteCraft(*Recipe, *Personal, HorizonCrafting::GetSettlementStorage(GetWorld()), Reason))
	{
		ClientResult(FText::Format(LOCTEXT("Crafted", "{0} hergestellt"), Recipe->DisplayName), true);
	}
	else
	{
		ClientResult(Reason, false);
	}
}

void UHorizonCraftingComponent::ServerTransfer_Implementation(AHorizonBuildable* Station, FGameplayTag ItemId, int32 Count, bool bDeposit)
{
	const FHorizonBuildableDef* Def = Station ? Station->GetDef() : nullptr;
	UHorizonInventoryComponent* Personal = GetPersonal();
	UHorizonInventoryComponent* Storage = HorizonCrafting::GetSettlementStorage(GetWorld());
	if (!Def || !Def->bSettlementStorage || !Personal || !Storage || !IsInReach(Station) || (ItemId.IsValid() && Count <= 0))
	{
		return;
	}
	const int32 Moved = bDeposit ? ExecuteTransfer(*Personal, *Storage, ItemId, ItemId.IsValid() ? Count : MAX_int32)
		: ExecuteTransfer(*Storage, *Personal, ItemId, Count);
	if (Moved == 0)
	{
		ClientResult(bDeposit ? LOCTEXT("NothingIn", "Nichts eingelagert") : LOCTEXT("NothingOut", "Kein Platz im Inventar"), false);
	}
}

void UHorizonCraftingComponent::ServerSetProduction_Implementation(AHorizonBuildable* Station, bool bEnabled)
{
	if (Station && Station->GetProductionRecipe() && IsInReach(Station))
	{
		Station->SetProductionEnabled(bEnabled);
	}
}

void UHorizonCraftingComponent::ClientResult_Implementation(const FText& Message, bool bSuccess)
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (UHorizonUISubsystem* UI = PC ? ULocalPlayer::GetSubsystem<UHorizonUISubsystem>(PC->GetLocalPlayer()) : nullptr)
	{
		UI->ShowToast(Message, !bSuccess);
	}
}

#undef LOCTEXT_NAMESPACE
