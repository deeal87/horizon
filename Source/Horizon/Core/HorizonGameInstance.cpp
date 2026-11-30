// HORIZON – Islands of Tomorrow
#include "Core/HorizonGameInstance.h"

#include "Core/HorizonGameData.h"
#include "Core/HorizonGameMode.h"
#include "Core/HorizonGameUserSettings.h"
#include "Core/HorizonLog.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "Kismet/GameplayStatics.h"
#include "Multiplayer/HorizonSessionSubsystem.h"
#include "SaveSystem/HorizonSaveSubsystem.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "HorizonGameInstance"

void UHorizonGameInstance::Init()
{
	Super::Init();
	GEngine->OnNetworkFailure().AddUObject(this, &UHorizonGameInstance::HandleNetworkFailure);
	GEngine->OnTravelFailure().AddUObject(this, &UHorizonGameInstance::HandleTravelFailure);
	if (UHorizonGameUserSettings* Settings = UHorizonGameUserSettings::Get())
	{
		Settings->AutoDetectIfNeeded();
	}
}

void UHorizonGameInstance::Shutdown()
{
	if (UHorizonSaveSubsystem* Saves = GetSubsystem<UHorizonSaveSubsystem>())
	{
		Saves->FlushPendingWrites();
	}
	GEngine->OnNetworkFailure().RemoveAll(this);
	GEngine->OnTravelFailure().RemoveAll(this);
	Super::Shutdown();
}

void UHorizonGameInstance::OpenWorldMap(const FGuid& WorldId, bool bListen)
{
	const FString Map = UHorizonGameData::Get().GameplayMap.GetLongPackageName();
	FString Options = FString::Printf(TEXT("game=Island?%s=%s"), WorldOption, *WorldId.ToString(EGuidFormats::Digits));
	if (bListen)
	{
		Options += TEXT("?listen");
	}
	UGameplayStatics::OpenLevel(this, FName(*Map), true, Options);
}

void UHorizonGameInstance::PlayWorld(const FGuid& WorldId, const FString& WorldName, bool bHost)
{
	LastJoinAddress.Reset();
	if (!bHost)
	{
		OpenWorldMap(WorldId, false);
		return;
	}
	UHorizonSessionSubsystem* Sessions = GetSubsystem<UHorizonSessionSubsystem>();
	Sessions->HostSession(WorldName, UHorizonGameData::Get().MaxPlayers, [this, WorldId](bool)
	{
		OpenWorldMap(WorldId, true);
	});
}

void UHorizonGameInstance::JoinAddress(const FString& Address)
{
	const FString Trimmed = Address.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return;
	}
	LastJoinAddress = Trimmed;
	if (APlayerController* PC = GetFirstLocalPlayerController())
	{
		// Login options (HorizonId, Name) are appended by UHorizonLocalPlayer.
		PC->ClientTravel(Trimmed, TRAVEL_Absolute);
	}
}

bool UHorizonGameInstance::Reconnect()
{
	if (LastJoinAddress.IsEmpty())
	{
		return false;
	}
	JoinAddress(LastJoinAddress);
	return true;
}

void UHorizonGameInstance::ReturnToMainMenu(const FText& Reason)
{
	if (!Reason.IsEmpty())
	{
		SetPendingMenuMessage(Reason, false);
	}
	UWorld* World = GetWorld();
	const FString MenuMap = UHorizonGameData::Get().MenuMap.GetLongPackageName();
	AHorizonGameMode* GM = World ? World->GetAuthGameMode<AHorizonGameMode>() : nullptr;
	if (!GM)
	{
		LastJoinAddress.Reset(); // leaving voluntarily: no reconnect offer
		UGameplayStatics::OpenLevel(this, FName(*MenuMap), true);
		return;
	}
	const bool bHasRemotePlayers = World->GetNetMode() == NM_ListenServer && GM->GetNumPlayers() > 1;
	GM->CloseWorld();
	if (!bHasRemotePlayers)
	{
		UGameplayStatics::OpenLevel(this, FName(*MenuMap), true);
		return;
	}
	// Give the "host closed the world" RPC time to reach clients before the net driver shuts down.
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, MenuMap]
	{
		UGameplayStatics::OpenLevel(this, FName(*MenuMap), true);
	}), 0.6f, false);
}

void UHorizonGameInstance::SetPendingMenuMessage(const FText& Message, bool bOfferReconnect)
{
	PendingMenuMessage = Message;
	bPendingOfferReconnect = bOfferReconnect;
}

bool UHorizonGameInstance::ConsumePendingMenuMessage(FText& OutMessage, bool& bOutOfferReconnect)
{
	if (PendingMenuMessage.IsEmpty())
	{
		return false;
	}
	OutMessage = PendingMenuMessage;
	bOutOfferReconnect = bPendingOfferReconnect && CanReconnect();
	PendingMenuMessage = FText::GetEmpty();
	bPendingOfferReconnect = false;
	return true;
}

void UHorizonGameInstance::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	UE_LOG(LogHorizonNet, Warning, TEXT("Network failure %s: %s"), ENetworkFailure::ToString(FailureType), *ErrorString);
	if (World && World->GetNetMode() == NM_Client && PendingMenuMessage.IsEmpty())
	{
		SetPendingMenuMessage(LOCTEXT("ConnectionLost", "Die Verbindung zum Host wurde unterbrochen. Dein Charakter und Inventar sind beim Host gespeichert."), true);
	}
	// The engine travels back to the default (menu) map on its own.
}

void UHorizonGameInstance::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString)
{
	UE_LOG(LogHorizonNet, Warning, TEXT("Travel failure %s: %s"), ETravelFailure::ToString(FailureType), *ErrorString);
	SetPendingMenuMessage(LOCTEXT("TravelFailed", "Verbindung fehlgeschlagen. Adresse prüfen oder später erneut versuchen."), CanReconnect());
}

#undef LOCTEXT_NAMESPACE
