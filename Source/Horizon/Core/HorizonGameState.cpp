// HORIZON – Islands of Tomorrow
#include "Core/HorizonGameState.h"

#include "Core/HorizonGameData.h"
#include "Inventory/HorizonInventoryComponent.h"
#include "Net/UnrealNetwork.h"
#include "World/HorizonIsland.h"

AHorizonGameState::AHorizonGameState()
{
	SettlementStorage = CreateDefaultSubobject<UHorizonInventoryComponent>(TEXT("SettlementStorage"));
}

void AHorizonGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AHorizonGameState, World);
	DOREPLIFETIME(AHorizonGameState, TimeBaseHours);
	DOREPLIFETIME(AHorizonGameState, TimeBaseServerSeconds);
}

float AHorizonGameState::GetTimeOfDay() const
{
	const float DayMinutes = UHorizonGameData::Get().DayLengthMinutes;
	const double Elapsed = GetServerWorldTimeSeconds() - TimeBaseServerSeconds;
	const double Hours = TimeBaseHours + (DayMinutes > 0.f ? Elapsed / (DayMinutes * 60.0) * 24.0 : 0.0);
	return float(FMath::Fmod(FMath::Fmod(Hours, 24.0) + 24.0, 24.0));
}

float AHorizonGameState::GetDaylight() const
{
	// Sunrise 6:00, sunset 18:00, soft twilight of about an hour.
	const float Sun = FMath::Sin((GetTimeOfDay() - 6.f) / 12.f * UE_PI);
	return FMath::SmoothStep(-0.12f, 0.25f, Sun);
}

void AHorizonGameState::SetTimeOfDay(float Hours)
{
	TimeBaseHours = Hours;
	TimeBaseServerSeconds = GetServerWorldTimeSeconds();
	ForceNetUpdate();
}

void AHorizonGameState::SetWorld(int32 Seed, const FString& Name)
{
	World.Seed = Seed;
	World.Name = Name;
	World.bValid = true;
	BuildLocalWorld();
}

void AHorizonGameState::OnRep_World()
{
	BuildLocalWorld();
}

void AHorizonGameState::BuildLocalWorld()
{
	if (Island || !World.bValid)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Island = GetWorld()->SpawnActor<AHorizonIsland>(Params);
	Island->Build(World.Seed);
	OnWorldReady.Broadcast();
}
