// HORIZON – Islands of Tomorrow
#pragma once

#include "GameFramework/PlayerController.h"
#include "Character/HorizonAppearance.h"
#include "GameplayTagContainer.h"
#include "HorizonPlayerController.generated.h"

class UHorizonInputSet;

UCLASS()
class HORIZON_API AHorizonPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	const UHorizonInputSet* GetInputSet() const { return InputSet; }

	/** Local feedback line (HUD toast). Safe to call on server for remote players: routes via RPC. */
	void ShowToast(const FText& Message, bool bError = false);

	UFUNCTION(Client, Reliable)
	void ClientShowToast(const FText& Message, bool bError);

	/** Host is closing the world: remembered so the menu can explain the disconnect. */
	UFUNCTION(Client, Reliable)
	void ClientWorldClosing(const FText& Reason);

	/** Any player may ask the host to save now (rate-limited on the server). */
	UFUNCTION(Server, Reliable)
	void ServerRequestSave();

	void TogglePauseMenu();

	/** Opens the crafting screen; Station = the workbench used, nullptr = hand crafting. */
	void OpenCrafting(AActor* Station);
	void OpenStorage(AActor* StorageActor);

	/** Server: crafts up to Count times (stops when resources run out). */
	UFUNCTION(Server, Reliable)
	void ServerCraft(FGameplayTag RecipeId, int32 Count, AActor* Station);

	/** Server: moves items between the pouch and the settlement storage at a storage building. */
	UFUNCTION(Server, Reliable)
	void ServerTransfer(FGameplayTag ItemId, int32 Count, bool bToStorage, AActor* StorageActor);

	static constexpr float StationRange = 600.f;

protected:
	/** Runs on the owning machine once the local player is attached (client and host). */
	virtual void ReceivedPlayer() override;
	virtual void SetupInputComponent() override;

private:
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerSubmitProfile(const FHorizonAppearance& Appearance);

	void OpenHandCrafting() { OpenCrafting(nullptr); }
	bool IsNearStation(const AActor* Station, const FGameplayTag& BuildableId) const;

	UPROPERTY(Transient)
	TObjectPtr<UHorizonInputSet> InputSet;

	float LastSaveRequestTime = -100.f;
};
