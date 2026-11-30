// HORIZON – Islands of Tomorrow
#pragma once

#include "CoreMinimal.h"

class UHorizonWorldSave;
class UHorizonProfileSave;

/**
 * Ordered schema upgrade steps (N → N+1). The loader preserves the original file before any step runs
 * and refuses to load saves without a complete path, so they are never overwritten.
 */
namespace HorizonSaveMigrations
{
	bool MigrateWorld(UHorizonWorldSave& Save, int32 FromVersion, FString& OutLog);
	bool MigrateProfile(UHorizonProfileSave& Save, int32 FromVersion, FString& OutLog);
}
