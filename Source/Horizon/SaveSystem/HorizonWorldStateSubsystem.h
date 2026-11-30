// HORIZON – Islands of Tomorrow
#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "SaveSystem/HorizonSaveGames.h"
#include "HorizonWorldStateSubsystem.generated.h"


/**
 * Server-side registry of IHorizonSaveable actors. Converts the live world into records and back.
 * Knows nothing about files; UHorizonSaveSubsystem handles IO.
 */
UCLASS()
class HORIZON_API UHorizonWorldStateSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Called by saveable actors in BeginPlay (authority only). */
	static void Register(AActor* Actor);

	void Capture(UHorizonWorldSave& Save);

	/** Generated actors must already exist. Runtime-spawned actors are recreated with state applied before BeginPlay. */
	void Restore(const UHorizonWorldSave& Save);

	int32 GetRegisteredCount() const { return Registry.Num(); }

	static TArray<uint8> SerializeSaveGameProperties(UObject* Object);
	static void DeserializeSaveGameProperties(UObject* Object, const TArray<uint8>& Bytes);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UFUNCTION()
	void HandleActorEndPlay(AActor* Actor, EEndPlayReason::Type Reason);

	static bool MakeRecord(AActor* Actor, FHorizonActorRecord& OutRecord, bool& bOutRuntimeSpawned);

	TMap<FGuid, TWeakObjectPtr<AActor>> Registry;
	TSet<FGuid> DestroyedIds;

	/** Snapshot of actors removed by world teardown (not destroyed by gameplay). */
	TMap<FGuid, TPair<FHorizonActorRecord, bool>> TornDownRecords;
};
