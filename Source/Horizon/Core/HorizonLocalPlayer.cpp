// HORIZON – Islands of Tomorrow
#include "Core/HorizonLocalPlayer.h"

#include "Core/HorizonGameInstance.h"
#include "Engine/GameInstance.h"
#include "SaveSystem/HorizonSaveGames.h"
#include "SaveSystem/HorizonSaveSubsystem.h"

namespace
{
	const UHorizonProfileSave* GetProfile(const ULocalPlayer* Player)
	{
		const UGameInstance* GI = Player->GetGameInstance();
		const UHorizonSaveSubsystem* Saves = GI ? GI->GetSubsystem<UHorizonSaveSubsystem>() : nullptr;
		return Saves ? &Saves->GetActiveProfile() : nullptr;
	}
}

FString UHorizonLocalPlayer::GetNickname() const
{
	const UHorizonProfileSave* Profile = GetProfile(this);
	return Profile ? Profile->Appearance.Name : Super::GetNickname();
}

FString UHorizonLocalPlayer::GetGameLoginOptions() const
{
	const UHorizonProfileSave* Profile = GetProfile(this);
	return Profile ? FString::Printf(TEXT("%s=%s"), UHorizonGameInstance::PlayerIdOption, *Profile->ProfileId.ToString(EGuidFormats::Digits)) : FString();
}
