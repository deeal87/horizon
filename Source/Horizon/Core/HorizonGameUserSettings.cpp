// HORIZON – Islands of Tomorrow
#include "Core/HorizonGameUserSettings.h"

void UHorizonGameUserSettings::AutoDetectIfNeeded(bool bForce)
{
	if (bHardwareBenchmarkDone && !bForce)
	{
		return;
	}
	RunHardwareBenchmark();
	ApplyHardwareBenchmarkResults();
	bHardwareBenchmarkDone = true;
	SaveSettings();
}

void UHorizonGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	AutosaveMinutes = 10;
	FrameRateLimit = 0.f;
}
