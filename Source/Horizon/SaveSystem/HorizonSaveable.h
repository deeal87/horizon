// HORIZON – Islands of Tomorrow
#pragma once

#include "UObject/Interface.h"
#include "HorizonSaveable.generated.h"

UINTERFACE(MinimalAPI, NotBlueprintable)
class UHorizonSaveable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Opt-in world persistence. All UPROPERTY(SaveGame) members are stored generically by
 * UHorizonWorldStateSubsystem. Actors register themselves in BeginPlay (server only).
 */
class HORIZON_API IHorizonSaveable
{
	GENERATED_BODY()

public:
	/** Stable identity across sessions. Generated actors derive it from seed + index, spawned ones use a new GUID. */
	virtual FGuid GetPersistentId() const = 0;

	/** True: recreated from class + transform on load (buildings). False: exists already, only state is applied (generated nodes). */
	virtual bool IsRuntimeSpawned() const = 0;

	/** Called on the server right before SaveGame properties are captured (e.g. store remaining timer time). */
	virtual void OnPreSave() {}

	/** Called on the server after SaveGame properties were restored. Refresh visuals/derived state here. */
	virtual void OnStateRestored() {}
};
