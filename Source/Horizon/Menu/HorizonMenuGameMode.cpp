// HORIZON – Islands of Tomorrow
#include "Menu/HorizonMenuGameMode.h"

#include "Engine/LocalPlayer.h"
#include "Menu/HorizonMenuStage.h"
#include "SaveSystem/HorizonSaveGames.h"
#include "SaveSystem/HorizonSaveSubsystem.h"
#include "UI/HorizonUISubsystem.h"
#include "World/HorizonIsland.h"

namespace
{
	constexpr int32 MenuSeed = 20261129;
}

AHorizonMenuGameMode::AHorizonMenuGameMode()
{
	PlayerControllerClass = AHorizonMenuPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
}

void AHorizonMenuGameMode::InitGameState()
{
	Super::InitGameState();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	GetWorld()->SpawnActor<AHorizonIsland>(Params)->Build(MenuSeed);

	// Stage on the beach of the backdrop island.
	const FVector Spot = AHorizonIsland::FindSpawnPoint(MenuSeed, 0) - FVector(0.f, 0.f, 120.f);
	const FRotator Facing = (-FVector(Spot.X, Spot.Y, 0.f)).Rotation();
	GetWorld()->SpawnActor<AHorizonMenuStage>(Spot, FRotator(0.f, Facing.Yaw + 180.f, 0.f), Params);
}

void AHorizonMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalPlayerController())
	{
		return;
	}
	if (AHorizonMenuStage* Stage = AHorizonMenuStage::Find(this))
	{
		SetViewTarget(Stage);
		if (const UHorizonSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<UHorizonSaveSubsystem>())
		{
			Stage->PreviewAppearance(Saves->GetActiveProfile().Appearance);
		}
	}
	if (UHorizonUISubsystem* UI = ULocalPlayer::GetSubsystem<UHorizonUISubsystem>(GetLocalPlayer()))
	{
		UI->ShowMainMenu();
	}
}
