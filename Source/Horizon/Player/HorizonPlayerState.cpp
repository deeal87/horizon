// HORIZON – Islands of Tomorrow
#include "Player/HorizonPlayerState.h"

#include "Character/HorizonCharacter.h"
#include "Net/UnrealNetwork.h"

void AHorizonPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AHorizonPlayerState, Appearance);
}

void AHorizonPlayerState::SetAppearance(const FHorizonAppearance& InAppearance)
{
	Appearance = InAppearance;
	Appearance.Sanitize();
	SetPlayerName(Appearance.Name);
	ForceNetUpdate();
	OnRep_Appearance(); // server-side visuals (listen host / standalone)
}

void AHorizonPlayerState::OnRep_Appearance()
{
	if (AHorizonCharacter* Character = GetPawn<AHorizonCharacter>())
	{
		Character->ApplyAppearance(Appearance);
	}
}

void AHorizonPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);
	if (AHorizonPlayerState* Target = Cast<AHorizonPlayerState>(PlayerState))
	{
		Target->Appearance = Appearance;
		Target->PersistentPlayerId = PersistentPlayerId;
	}
}
