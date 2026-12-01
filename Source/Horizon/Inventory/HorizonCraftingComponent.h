// HORIZON – Islands of Tomorrow
#pragma once

#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "HorizonCraftingComponent.generated.h"

class AHorizonBuildable;
class UHorizonInventoryComponent;
struct FHorizonRecipeDef;

/**
 * Player-side station actions: hand crafting, settlement storage transfers, production on/off.
 * The UI calls Request*; the server re-validates station, reach and resources before changing anything.
 */
UCLASS(ClassGroup = (Horizon))
class HORIZON_API UHorizonCraftingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHorizonCraftingComponent();

	void RequestCraft(AHorizonBuildable* Station, const FGameplayTag& RecipeId);
	/** ItemId empty + bDeposit → deposit everything. */
	void RequestTransfer(AHorizonBuildable* Station, const FGameplayTag& ItemId, int32 Count, bool bDeposit);
	void RequestSetProduction(AHorizonBuildable* Station, bool bEnabled);

	/** Shared check (UI + server): inputs affordable from pouch + storage and outputs fit into the pouch. */
	static bool CanCraft(const FHorizonRecipeDef& Recipe, const UHorizonInventoryComponent* Personal, const UHorizonInventoryComponent* Storage, FText& OutReason);

	/** Authority: performs the craft (used by the RPC and tests). */
	static bool ExecuteCraft(const FHorizonRecipeDef& Recipe, UHorizonInventoryComponent& Personal, UHorizonInventoryComponent* Storage, FText& OutReason);

	/** Authority: moves up to Count (all item types if ItemId is empty). Returns the number of items moved. */
	static int32 ExecuteTransfer(UHorizonInventoryComponent& From, UHorizonInventoryComponent& To, const FGameplayTag& ItemId, int32 Count);

	static constexpr float StationReach = 650.f;

private:
	UFUNCTION(Server, Reliable)
	void ServerCraft(AHorizonBuildable* Station, FGameplayTag RecipeId);

	UFUNCTION(Server, Reliable)
	void ServerTransfer(AHorizonBuildable* Station, FGameplayTag ItemId, int32 Count, bool bDeposit);

	UFUNCTION(Server, Reliable)
	void ServerSetProduction(AHorizonBuildable* Station, bool bEnabled);

	UFUNCTION(Client, Reliable)
	void ClientResult(const FText& Message, bool bSuccess);

	bool IsInReach(const AHorizonBuildable* Station) const;
	UHorizonInventoryComponent* GetPersonal() const;
};
