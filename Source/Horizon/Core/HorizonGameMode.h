// HORIZON – Islands of Tomorrow
#pragma once

#include "GameFramework/GameModeBase.h"
#include "SaveSystem/HorizonSaveGames.h"
#include "SaveSystem/HorizonSaveSubsystem.h"
#include "HorizonGameMode.generated.h"

class AHorizonPlayerState;

/**
 * Server-side world session: loads the world save, builds the world, restores players by
 * persistent id, autosaves and saves on every exit path. Identical for singleplayer (standalone)
 * and coop (listen server) — and dedicated-server ready.
 */
UCLASS()
class HORIZON_API AHorizonGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AHorizonGameMode();

	/** Captures world + players and writes the save. bBlocking for exit paths. */
	void SaveWorld(EHorizonSaveReason Reason, bool bBlocking = false);

	/** Re-reads the autosave interval from user settings. */
	void RefreshAutosave();

	/** Saves, tells clients the world is closing and ends the session. */
	void CloseWorld();

	const UHorizonWorldSave* GetWorldSave() const { return WorldSave; }

protected:
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual FString InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal) override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform) override;
	virtual void Logout(AController* Exiting) override;

private:
	void SpawnResourceNodes(int32 Seed);
	void CapturePlayer(AController* Controller);
	void CaptureAllPlayers();
	void OnAutosave();
	void HandleWorldSaved(bool bSuccess, const FText& Message);
	void BroadcastToast(const FText& Message, bool bError);

	UPROPERTY(Transient)
	TObjectPtr<UHorizonWorldSave> WorldSave;

	FHorizonLoadReport LoadReport;
	FTimerHandle AutosaveTimer;
	FDelegateHandle SavedHandle;
	double PlayTimeAnchor = 0.0;
	EHorizonSaveReason LastReason = EHorizonSaveReason::Manual;
	bool bFinalSaveDone = false;
};
