// HORIZON – Islands of Tomorrow
#include "Core/HorizonGameState.h"

#include "Net/UnrealNetwork.h"
#include "World/HorizonIsland.h"

void AHorizonGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AHorizonGameState, World);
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
