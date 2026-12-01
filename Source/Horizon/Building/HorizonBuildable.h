// HORIZON – Islands of Tomorrow
#pragma once

#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Interaction/HorizonInteractable.h"
#include "SaveSystem/HorizonSaveable.h"
#include "HorizonBuildable.generated.h"

class UStaticMeshComponent;
struct FHorizonBuildableDef;
struct FHorizonRecipeDef;

UENUM()
enum class EHorizonProductionState : uint8
{
	None,           // not a production building
	Working,
	WaitingForInput,
	StorageFull,
	Paused,
};

/**
 * A placed building. Replicated, dormant after spawn, persisted with its transform and SaveGame state.
 * Stations (FHorizonBuildableDef::IsStation) open the station screen on interaction; production
 * buildings run their recipe in cycles from and into the settlement storage (server only).
 */
UCLASS(NotPlaceable)
class HORIZON_API AHorizonBuildable : public AActor, public IHorizonInteractable, public IHorizonSaveable
{
	GENERATED_BODY()

public:
	AHorizonBuildable();

	/** Server: call between SpawnActorDeferred and FinishSpawning. */
	void InitBuildable(const FGameplayTag& InId, const FString& InOwnerPlayerId);

	/** Server: moves the building and wakes it on the network. */
	void Relocate(const FTransform& NewTransform);

	const FGameplayTag& GetBuildableId() const { return BuildableId; }
	const FHorizonBuildableDef* GetDef() const;
	const FHorizonRecipeDef* GetProductionRecipe() const;

	// Production (state replicated; progress derived from the server clock)
	EHorizonProductionState GetProductionState() const { return ProductionState; }
	bool IsProductionEnabled() const { return bProductionEnabled; }
	/** 0..1 progress of the running cycle (client-safe). */
	float GetProductionProgress() const;
	/** Server. */
	void SetProductionEnabled(bool bEnabled);
	/** Server: advances the production state machine. Driven by a timer; public for tests. */
	void TickProduction(float DeltaSeconds);

	static constexpr float ProductionTickInterval = 0.5f;

	// IHorizonInteractable
	virtual FText GetInteractionText() const override;
	virtual bool CanInteract(const APawn* InstigatorPawn) const override;
	virtual void Interact(APawn* InstigatorPawn) override {}
	virtual bool InteractLocally(APawn* InstigatorPawn) override;

	// IHorizonSaveable
	virtual FGuid GetPersistentId() const override { return PersistentId; }
	virtual bool IsRuntimeSpawned() const override { return true; }
	virtual void OnStateRestored() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	void RebuildVisuals();
	void StartProduction();
	void SetProductionState(EHorizonProductionState NewState);

	UFUNCTION()
	void OnRep_BuildableId() { RebuildVisuals(); }

	UPROPERTY(ReplicatedUsing = OnRep_BuildableId, SaveGame)
	FGameplayTag BuildableId;

	UPROPERTY(SaveGame)
	FGuid PersistentId;

	UPROPERTY(SaveGame)
	FString OwnerPlayerId;

	UPROPERTY(Replicated, SaveGame)
	bool bProductionEnabled = true;

	/** Seconds left in the running cycle; > 0 means its inputs were already taken from storage. */
	UPROPERTY(SaveGame)
	float CycleRemaining = 0.f;

	/** Cycle finished but the storage had no room for the output yet. */
	UPROPERTY(SaveGame)
	bool bOutputPending = false;

	UPROPERTY(Replicated)
	EHorizonProductionState ProductionState = EHorizonProductionState::None;

	/** Server world time (AGameStateBase::GetServerWorldTimeSeconds) when the running cycle ends. */
	UPROPERTY(Replicated)
	double CycleEndServerTime = 0.0;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	FTimerHandle ProductionTimer;
};

/** Local-only ghost shown while placing. Never replicated or saved. */
UCLASS(NotPlaceable, Transient)
class HORIZON_API AHorizonBuildPreview : public AActor
{
	GENERATED_BODY()

public:
	AHorizonBuildPreview();

	void ShowBuildable(const FHorizonBuildableDef& Def);
	void SetValid(bool bValid);

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	FGameplayTag ShownId;
	int8 ValidState = -1;
};
