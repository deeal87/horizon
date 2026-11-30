// HORIZON – Islands of Tomorrow
#pragma once

#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "HorizonMenuGameMode.generated.h"

/** Main menu: builds a small island backdrop, the character stage and opens the menu UI. */
UCLASS()
class HORIZON_API AHorizonMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AHorizonMenuGameMode();

protected:
	/** Backdrop is spawned before any BeginPlay so the controller always finds the stage. */
	virtual void InitGameState() override;

	/** Menu players get no pawn. */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override {}
};

UCLASS()
class HORIZON_API AHorizonMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AHorizonMenuPlayerController() { bAutoManageActiveCameraTarget = false; }

protected:
	virtual void BeginPlay() override;
};
