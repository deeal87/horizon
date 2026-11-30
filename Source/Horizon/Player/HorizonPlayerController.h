// HORIZON – Islands of Tomorrow
#pragma once

#include "GameFramework/PlayerController.h"
#include "Character/HorizonAppearance.h"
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

protected:
	/** Runs on the owning machine once the local player is attached (client and host). */
	virtual void ReceivedPlayer() override;
	virtual void SetupInputComponent() override;

private:
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerSubmitProfile(const FHorizonAppearance& Appearance);

	UPROPERTY(Transient)
	TObjectPtr<UHorizonInputSet> InputSet;

	float LastSaveRequestTime = -100.f;
};
