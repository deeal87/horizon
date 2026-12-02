// HORIZON – Islands of Tomorrow
#pragma once

#include "GameFramework/GameStateBase.h"
#include "HorizonGameState.generated.h"

class AHorizonIsland;
class UHorizonInventoryComponent;

USTRUCT()
struct FHorizonReplicatedWorld
{
	GENERATED_BODY()

	UPROPERTY() int32 Seed = 0;
	UPROPERTY() FString Name;
	UPROPERTY() bool bValid = false;
};

DECLARE_MULTICAST_DELEGATE(FOnHorizonWorldReady);

/** Replicates the world identity; every machine builds the static island locally from it. */
UCLASS()
class HORIZON_API AHorizonGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AHorizonGameState();

	/** Server: sets world identity and builds the local island immediately. */
	void SetWorld(int32 Seed, const FString& Name);

	bool IsWorldReady() const { return Island != nullptr; }
	AHorizonIsland* GetIsland() const { return Island; }
	const FString& GetWorldName() const { return World.Name; }
	int32 GetWorldSeed() const { return World.Seed; }

	FOnHorizonWorldReady OnWorldReady;

	/** Shared settlement storage (Lagerkiste), saved with the world. */
	UHorizonInventoryComponent* GetStorage() const { return SettlementStorage; }

	/** In-game hour 0..24, identical on every machine (derived from the replicated server clock). */
	float GetTimeOfDay() const;

	/** 0 at night … 1 at full day. */
	float GetDaylight() const;

	/** Server. */
	void SetTimeOfDay(float Hours);

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_World();

	void BuildLocalWorld();

	UPROPERTY(ReplicatedUsing = OnRep_World)
	FHorizonReplicatedWorld World;

	UPROPERTY(Transient)
	TObjectPtr<AHorizonIsland> Island;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UHorizonInventoryComponent> SettlementStorage;

	UPROPERTY(Replicated)
	float TimeBaseHours = 9.f;

	UPROPERTY(Replicated)
	double TimeBaseServerSeconds = 0.0;
};
