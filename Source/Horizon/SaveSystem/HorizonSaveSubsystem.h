// HORIZON – Islands of Tomorrow
#pragma once

#include "Subsystems/GameInstanceSubsystem.h"
#include "Tasks/Pipe.h"
#include <atomic>
#include "HorizonSaveSubsystem.generated.h"

class USaveGame;
class UHorizonProfileSave;
class UHorizonWorldSave;

enum class EHorizonSaveCompatibility : uint8
{
	Ok,
	NeedsMigration,
	TooNew,
	TooOld,
	Unreadable,
};

/** Slot list entry (read from header + meta only). */
struct FHorizonWorldInfo
{
	FGuid WorldId;
	FString Name;
	FDateTime LastSavedUtc;
	double PlayTimeSeconds = 0.0;
	int32 PlayerCount = 0;
	EHorizonSaveCompatibility Compatibility = EHorizonSaveCompatibility::Ok;
	bool bRecoveredFromBackup = false;
	FText Problem;
	TArray<int32> AvailableBackups;
};

struct FHorizonProfileInfo
{
	FGuid ProfileId;
	FString Name;
	FDateTime LastPlayedUtc;
};

/** Outcome of loading a world; Problem/Notice are user-facing. */
struct FHorizonLoadReport
{
	bool bOk = false;
	bool bRecovered = false;
	bool bMigrated = false;
	FText Problem;
	FText Notice;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnHorizonWorldSaved, bool /*bSuccess*/, const FText& /*Message*/);

/**
 * All save IO: profiles (per local user), worlds (host), slot listing, backups, migration.
 * Uses HorizonPersistence for the container format and atomic, verified writes.
 * World writes run on a serial background pipe; the game thread only serializes.
 */
UCLASS()
class HORIZON_API UHorizonSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ------------------------------------------------------------ Profiles (character)
	UHorizonProfileSave& GetActiveProfile() const { return *ActiveProfile; }
	bool SaveActiveProfile(FText& OutError);
	TArray<FHorizonProfileInfo> ListProfiles() const;
	bool SelectProfile(const FGuid& ProfileId, FText& OutError);
	UHorizonProfileSave& CreateProfile();
	bool DeleteProfile(const FGuid& ProfileId);

	// ------------------------------------------------------------ Worlds
	TArray<FHorizonWorldInfo> ListWorlds() const;
	FGuid CreateWorld(const FString& Name, int32 Seed, FText& OutError);
	UHorizonWorldSave* LoadWorld(const FGuid& WorldId, FHorizonLoadReport& OutReport);

	/** Serializes now, writes in background unless bBlocking. Result is broadcast via OnWorldSaved. */
	bool WriteWorld(UHorizonWorldSave& Save, bool bBlocking);
	bool DeleteWorld(const FGuid& WorldId);
	bool RestoreWorldBackup(const FGuid& WorldId, int32 BackupIndex, FText& OutError);

	/** Blocks until queued writes are on disk (application exit). */
	void FlushPendingWrites();

	FOnHorizonWorldSaved OnWorldSaved;

	FString GetSaveRoot() const;

private:
	FString WorldPath(const FGuid& WorldId) const;
	FString ProfilePath(const FGuid& ProfileId) const;
	void LoadOrCreateActiveProfile();

	UPROPERTY(Transient)
	TObjectPtr<UHorizonProfileSave> ActiveProfile;

	UE::Tasks::FPipe WritePipe{TEXT("HorizonSaveWrites")};
	std::atomic<int32> PendingWrites{0};
};
