// HORIZON – Islands of Tomorrow
#pragma once

#include "Engine/LocalPlayer.h"
#include "HorizonLocalPlayer.generated.h"

/** Appends the stable profile id and character name to every login (host and client). */
UCLASS()
class HORIZON_API UHorizonLocalPlayer : public ULocalPlayer
{
	GENERATED_BODY()

public:
	virtual FString GetNickname() const override;
	virtual FString GetGameLoginOptions() const override;
};
