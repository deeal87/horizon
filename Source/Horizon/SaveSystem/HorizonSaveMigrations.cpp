// HORIZON – Islands of Tomorrow
#include "SaveSystem/HorizonSaveMigrations.h"

#include "SaveSystem/HorizonSaveGames.h"

namespace
{
	template <typename TSave>
	using TStep = bool (*)(TSave&, FString&);

	/**
	 * Steps[i] upgrades schema (i + 1) → (i + 2). Example for a future v2:
	 *   +[](UHorizonWorldSave& S, FString& Log) { for (auto& R : S.Players) { ... } Log += TEXT("v1→v2 "); return true; }
	 */
	const TArray<TStep<UHorizonWorldSave>> WorldSteps = {};
	const TArray<TStep<UHorizonProfileSave>> ProfileSteps = {};

	template <typename TSave>
	bool Run(TSave& Save, int32 From, const TArray<TStep<TSave>>& Steps, FString& OutLog)
	{
		for (int32 V = From; V < TSave::CurrentSchema; ++V)
		{
			const int32 Index = V - 1;
			if (!Steps.IsValidIndex(Index) || !Steps[Index](Save, OutLog))
			{
				OutLog += FString::Printf(TEXT("no migration step %d→%d"), V, V + 1);
				return false;
			}
			Save.SchemaVersion = V + 1;
		}
		return true;
	}
}

namespace HorizonSaveMigrations
{
	bool MigrateWorld(UHorizonWorldSave& Save, int32 FromVersion, FString& OutLog) { return Run(Save, FromVersion, WorldSteps, OutLog); }
	bool MigrateProfile(UHorizonProfileSave& Save, int32 FromVersion, FString& OutLog) { return Run(Save, FromVersion, ProfileSteps, OutLog); }
}
