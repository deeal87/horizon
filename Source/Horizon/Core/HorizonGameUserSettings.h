// HORIZON – Islands of Tomorrow
#pragma once

#include "GameFramework/GameUserSettings.h"
#include "HorizonGameUserSettings.generated.h"

/** Per-machine options (GameUserSettings.ini). Graphics use the engine scalability groups. */
UCLASS(Config = GameUserSettings, ConfigDoNotCheckDefaults)
class HORIZON_API UHorizonGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	static UHorizonGameUserSettings* Get() { return Cast<UHorizonGameUserSettings>(UGameUserSettings::GetGameUserSettings()); }

	/** 0 disables autosave. UI offers 0/5/10/15. */
	UPROPERTY(Config)
	int32 AutosaveMinutes = 10;

	UPROPERTY(Config)
	bool bHardwareBenchmarkDone = false;

	/** Runs the engine GPU/CPU benchmark once and applies the recommended scalability level. */
	void AutoDetectIfNeeded(bool bForce = false);

	virtual void SetToDefaults() override;
};
