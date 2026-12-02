// HORIZON – Islands of Tomorrow
#include "Core/HorizonGameMode.h"

#include "Character/HorizonCharacter.h"
#include "Core/HorizonGameData.h"
#include "Core/HorizonGameInstance.h"
#include "Core/HorizonGameState.h"
#include "Core/HorizonGameUserSettings.h"
#include "Core/HorizonLog.h"
#include "Engine/World.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/HorizonInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Multiplayer/HorizonSessionSubsystem.h"
#include "Player/HorizonPlayerController.h"
#include "Player/HorizonPlayerState.h"
#include "SaveSystem/HorizonWorldStateSubsystem.h"
#include "TimerManager.h"
#include "World/HorizonIsland.h"
#include "World/HorizonResourceNode.h"

#define LOCTEXT_NAMESPACE "HorizonGameMode"

AHorizonGameMode::AHorizonGameMode()
{
	DefaultPawnClass = AHorizonCharacter::StaticClass();
	PlayerControllerClass = AHorizonPlayerController::StaticClass();
	PlayerStateClass = AHorizonPlayerState::StaticClass();
	GameStateClass = AHorizonGameState::StaticClass();
	bUseSeamlessTravel = false;
}

// ---------------------------------------------------------------- World lifecycle

void AHorizonGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	if (GameSession)
	{
		GameSession->MaxPlayers = UHorizonGameData::Get().MaxPlayers;
	}

	FGuid WorldId;
	FGuid::Parse(UGameplayStatics::ParseOption(Options, UHorizonGameInstance::WorldOption), WorldId);
	UHorizonSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<UHorizonSaveSubsystem>();
	WorldSave = WorldId.IsValid() && Saves ? Saves->LoadWorld(WorldId, LoadReport) : nullptr;
	if (!WorldSave && LoadReport.Problem.IsEmpty())
	{
		LoadReport.Problem = LOCTEXT("NoWorld", "Keine Welt ausgewählt.");
	}
	if (Saves)
	{
		SavedHandle = Saves->OnWorldSaved.AddUObject(this, &AHorizonGameMode::HandleWorldSaved);
	}
	PlayTimeAnchor = FPlatformTime::Seconds();
}

void AHorizonGameMode::InitGameState()
{
	Super::InitGameState();
	// Runs before players log in: the world must exist before their pawns spawn on it.
	if (!WorldSave)
	{
		return;
	}
	AHorizonGameState* GS = GetGameState<AHorizonGameState>();
	GS->SetWorld(WorldSave->Seed, WorldSave->WorldName);
	GS->SetTimeOfDay(WorldSave->TimeOfDayHours >= 0.f ? WorldSave->TimeOfDayHours : UHorizonGameData::Get().StartHour);
	GS->GetStorage()->FromStacks(WorldSave->SettlementStorage);
	SpawnResourceNodes(WorldSave->Seed);
	GetWorld()->GetSubsystem<UHorizonWorldStateSubsystem>()->Restore(*WorldSave);
}

void AHorizonGameMode::BeginPlay()
{
	Super::BeginPlay();
	UHorizonGameInstance* GI = GetGameInstance<UHorizonGameInstance>();
	if (!WorldSave)
	{
		GI->SetPendingMenuMessage(LoadReport.Problem, false);
		GetWorldTimerManager().SetTimerForNextTick([GI] { GI->ReturnToMainMenu(); });
		return;
	}
	if (UHorizonSaveSubsystem* Saves = GI->GetSubsystem<UHorizonSaveSubsystem>())
	{
		UHorizonProfileSave& Profile = Saves->GetActiveProfile();
		Profile.LastWorldId = WorldSave->WorldId;
		FText Ignored;
		Saves->SaveActiveProfile(Ignored);
	}
	RefreshAutosave();
	if (!LoadReport.Notice.IsEmpty())
	{
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateUObject(this, &AHorizonGameMode::BroadcastToast, LoadReport.Notice, LoadReport.bRecovered), 2.f, false);
	}
}

void AHorizonGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	if (WorldSave && !bFinalSaveDone)
	{
		SaveWorld(EHorizonSaveReason::ExitToMenu, /*bBlocking*/ true);
	}
	if (UHorizonSaveSubsystem* Saves = GetGameInstance() ? GetGameInstance()->GetSubsystem<UHorizonSaveSubsystem>() : nullptr)
	{
		Saves->OnWorldSaved.Remove(SavedHandle);
	}
	Super::EndPlay(Reason);
}

void AHorizonGameMode::SpawnResourceNodes(int32 Seed)
{
	const UHorizonGameData& Data = UHorizonGameData::Get();
	float TotalWeight = 0.f;
	for (const FHorizonResourceNodeDef& Def : Data.ResourceNodes)
	{
		TotalWeight += Def.SpawnWeight;
	}
	if (TotalWeight <= 0.f)
	{
		return;
	}

	TArray<FVector2D> Reserved;
	for (int32 I = 0; I < 4; ++I)
	{
		Reserved.Add(FVector2D(AHorizonIsland::FindSpawnPoint(Seed, I)));
	}

	FRandomStream Rng(Seed * 7919 + 13);
	TArray<FVector2D> Placed;
	const float Radius = AHorizonIsland::IslandRadius * 1.5f; // includes the lagoon islets
	for (int32 Attempt = 0, Index = 0; Placed.Num() < Data.ResourceNodeCount && Attempt < Data.ResourceNodeCount * 15; ++Attempt)
	{
		const FVector2D P(Rng.FRandRange(-Radius, Radius), Rng.FRandRange(-Radius, Radius));
		float Pick = Rng.FRandRange(0.f, TotalWeight);
		const FHorizonResourceNodeDef* Def = &Data.ResourceNodes.Last();
		for (const FHorizonResourceNodeDef& D : Data.ResourceNodes)
		{
			if ((Pick -= D.SpawnWeight) <= 0.f)
			{
				Def = &D;
				break;
			}
		}
		const float Height = AHorizonIsland::SampleHeight(Seed, P);
		const auto TooClose = [&P](const TArray<FVector2D>& Points, float MinDist)
		{
			return Points.ContainsByPredicate([&](const FVector2D& O) { return FVector2D::DistSquared(O, P) < MinDist * MinDist; });
		};
		if (Height < Def->SpawnHeightRange.X || Height > Def->SpawnHeightRange.Y || AHorizonIsland::SampleSlopeDegrees(Seed, P) > 28.f
			|| TooClose(Placed, 280.f) || TooClose(Reserved, 700.f))
		{
			continue;
		}

		const FTransform Transform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), FVector(P, Height - 6.f), FVector(Rng.FRandRange(0.85f, 1.2f)));
		AHorizonResourceNode* Node = GetWorld()->SpawnActorDeferred<AHorizonResourceNode>(AHorizonResourceNode::StaticClass(), Transform,
			nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		// Stable identity: seed + generation index (content changes can re-map ids; state then simply resets).
		Node->InitNode(Def->Id, FGuid(uint32(Seed), uint32(Index++), 0x484F5249u, 0x4E4F4445u));
		Node->FinishSpawning(Transform);
		UHorizonWorldStateSubsystem::Register(Node);
		Placed.Add(P);
	}
	UE_LOG(LogHorizon, Log, TEXT("Spawned %d resource nodes (seed %d)"), Placed.Num(), Seed);
}

// ---------------------------------------------------------------- Players

FString AHorizonGameMode::InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal)
{
	const FString Result = Super::InitNewPlayer(NewPlayerController, UniqueId, Options, Portal);
	AHorizonPlayerState* PS = NewPlayerController->GetPlayerState<AHorizonPlayerState>();
	if (!PS)
	{
		return Result;
	}

	// Platform identity wins (cannot be spoofed via URL); profile GUID covers LAN / Null OSS.
	FString Id = UGameplayStatics::ParseOption(Options, UHorizonGameInstance::PlayerIdOption).Left(64);
	if (UniqueId.IsValid() && UniqueId.GetType() != FName(TEXT("NULL")))
	{
		Id = UniqueId.GetType().ToString() + TEXT("_") + UniqueId.ToString();
	}
	if (Id.IsEmpty())
	{
		Id = TEXT("Guest_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	}
	// Same profile twice (e.g. two PIE clients on one machine): keep ids unique and deterministic.
	const FString BaseId = Id;
	for (int32 Suffix = 2; GameState && GameState->PlayerArray.ContainsByPredicate([&](const APlayerState* Other)
		{ const auto* O = Cast<AHorizonPlayerState>(Other); return O && O != PS && O->GetPersistentPlayerId() == Id; }); ++Suffix)
	{
		Id = FString::Printf(TEXT("%s#%d"), *BaseId, Suffix);
	}
	PS->SetPersistentPlayerId(Id);
	UE_LOG(LogHorizonNet, Log, TEXT("Player joined with persistent id %s"), *Id);
	return Result;
}

void AHorizonGameMode::RestartPlayer(AController* NewPlayer)
{
	const AHorizonPlayerState* PS = NewPlayer ? NewPlayer->GetPlayerState<AHorizonPlayerState>() : nullptr;
	if (!PS || !WorldSave)
	{
		return;
	}
	FHorizonPlayerRecord& Record = WorldSave->Players.FindOrAdd(PS->GetPersistentPlayerId());
	Record.PlayerId = PS->GetPersistentPlayerId();

	FTransform Spawn;
	if (Record.bHasTransform)
	{
		Spawn = Record.Transform;
	}
	else
	{
		const FVector Loc = AHorizonIsland::FindSpawnPoint(WorldSave->Seed, int32(GetTypeHash(Record.PlayerId) % 4));
		Spawn = FTransform((-FVector(Loc.X, Loc.Y, 0.f)).Rotation(), Loc);
	}
	RestartPlayerAtTransform(NewPlayer, Spawn);

	AHorizonCharacter* Character = Cast<AHorizonCharacter>(NewPlayer->GetPawn());
	if (!Character)
	{
		return;
	}
	NewPlayer->SetControlRotation(Record.bHasTransform ? Record.ControlRotation : Spawn.Rotator());
	if (!Record.bReceivedStartingItems)
	{
		Record.Inventory = UHorizonGameData::Get().StartingItems;
		Record.bReceivedStartingItems = true;
	}
	Character->GetInventory()->FromStacks(Record.Inventory);
}

APawn* AHorizonGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform)
{
	// Never fail to spawn a returning player because something was built on their saved spot.
	FActorSpawnParameters Params;
	Params.Instigator = GetInstigator();
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	return GetWorld()->SpawnActor<APawn>(GetDefaultPawnClassForController(NewPlayer), SpawnTransform, Params);
}

void AHorizonGameMode::CapturePlayer(AController* Controller)
{
	const AHorizonPlayerState* PS = Controller ? Controller->GetPlayerState<AHorizonPlayerState>() : nullptr;
	if (!PS || !WorldSave || PS->GetPersistentPlayerId().IsEmpty())
	{
		return;
	}
	FHorizonPlayerRecord& Record = WorldSave->Players.FindOrAdd(PS->GetPersistentPlayerId());
	Record.PlayerId = PS->GetPersistentPlayerId();
	Record.DisplayName = PS->GetPlayerName();
	Record.LastSeenUtc = FDateTime::UtcNow();
	if (const AHorizonCharacter* Character = Cast<AHorizonCharacter>(Controller->GetPawn()))
	{
		Record.bHasTransform = true;
		Record.Transform = Character->GetActorTransform();
		Record.ControlRotation = Controller->GetControlRotation();
		Record.Inventory = Character->GetInventory()->ToStacks();
	}
}

void AHorizonGameMode::CaptureAllPlayers()
{
	for (FConstControllerIterator It = GetWorld()->GetControllerIterator(); It; ++It)
	{
		CapturePlayer(It->Get());
	}
}

void AHorizonGameMode::Logout(AController* Exiting)
{
	CapturePlayer(Exiting);
	// A remote player leaving (or dropping) is persisted right away so a host crash cannot lose it.
	if (const APlayerController* PC = Cast<APlayerController>(Exiting); PC && !PC->IsLocalController() && WorldSave && !bFinalSaveDone)
	{
		SaveWorld(EHorizonSaveReason::PlayerLeft);
	}
	Super::Logout(Exiting);
}

// ---------------------------------------------------------------- Saving

void AHorizonGameMode::SaveWorld(EHorizonSaveReason Reason, bool bBlocking)
{
	UHorizonSaveSubsystem* Saves = GetGameInstance() ? GetGameInstance()->GetSubsystem<UHorizonSaveSubsystem>() : nullptr;
	if (!WorldSave || !Saves || bFinalSaveDone)
	{
		return;
	}
	if (UHorizonWorldStateSubsystem* State = GetWorld()->GetSubsystem<UHorizonWorldStateSubsystem>())
	{
		State->Capture(*WorldSave);
	}
	CaptureAllPlayers();
	if (const AHorizonGameState* GS = GetGameState<AHorizonGameState>())
	{
		WorldSave->SettlementStorage = GS->GetStorage()->ToStacks();
		WorldSave->TimeOfDayHours = GS->GetTimeOfDay();
	}

	const double Now = FPlatformTime::Seconds();
	WorldSave->PlayTimeSeconds += Now - PlayTimeAnchor;
	PlayTimeAnchor = Now;
	LastReason = Reason;
	bFinalSaveDone = Reason == EHorizonSaveReason::ExitToMenu || Reason == EHorizonSaveReason::AppClose;
	Saves->WriteWorld(*WorldSave, bBlocking || bFinalSaveDone);
}

void AHorizonGameMode::HandleWorldSaved(bool bSuccess, const FText& Message)
{
	if (!bSuccess || LastReason == EHorizonSaveReason::Manual)
	{
		BroadcastToast(Message, !bSuccess);
	}
	else if (LastReason == EHorizonSaveReason::Autosave)
	{
		BroadcastToast(LOCTEXT("Autosaved", "Automatisch gespeichert"), false);
	}
}

void AHorizonGameMode::RefreshAutosave()
{
	const UHorizonGameUserSettings* Settings = UHorizonGameUserSettings::Get();
	const int32 Minutes = Settings ? Settings->AutosaveMinutes : 10;
	GetWorldTimerManager().ClearTimer(AutosaveTimer);
	if (Minutes > 0)
	{
		GetWorldTimerManager().SetTimer(AutosaveTimer, this, &AHorizonGameMode::OnAutosave, Minutes * 60.f, true);
	}
}

void AHorizonGameMode::OnAutosave()
{
	SaveWorld(EHorizonSaveReason::Autosave);
}

void AHorizonGameMode::CloseWorld()
{
	const FText Reason = LOCTEXT("HostClosed", "Der Host hat die Welt gespeichert und geschlossen.");
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AHorizonPlayerController* PC = Cast<AHorizonPlayerController>(It->Get()); PC && !PC->IsLocalController())
		{
			PC->ClientWorldClosing(Reason);
		}
	}
	SaveWorld(EHorizonSaveReason::ExitToMenu, true);
	if (UHorizonSessionSubsystem* Sessions = GetGameInstance()->GetSubsystem<UHorizonSessionSubsystem>())
	{
		Sessions->DestroySession();
	}
}

void AHorizonGameMode::BroadcastToast(const FText& Message, bool bError)
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AHorizonPlayerController* PC = Cast<AHorizonPlayerController>(It->Get()))
		{
			PC->ShowToast(Message, bError);
		}
	}
}

#undef LOCTEXT_NAMESPACE
