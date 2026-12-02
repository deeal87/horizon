// HORIZON – Islands of Tomorrow
#pragma once

#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Interaction/HorizonInteractable.h"
#include "SaveSystem/HorizonSaveable.h"
#include "HorizonBuildable.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;
struct FHorizonBuildableDef;

/** A placed building. Replicated, dormant after spawn, persisted with its transform and SaveGame state. */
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

	// IHorizonInteractable: stations open their screen on the using client
	virtual FText GetInteractionText() const override;
	virtual bool CanInteract(const APawn* Instigator) const override;
	virtual bool IsLocalInteraction() const override { return true; }
	virtual void InteractLocal(APawn* Instigator) override;

	// IHorizonSaveable
	virtual FGuid GetPersistentId() const override { return PersistentId; }
	virtual bool IsRuntimeSpawned() const override { return true; }
	virtual void OnStateRestored() override { RebuildVisuals(); }

protected:
	virtual void BeginPlay() override;
	virtual void OnRep_ReplicatedMovement() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	void RebuildVisuals();

	/** Removes grass/flowers poking through the building (local visuals on every machine). */
	void ClearGroundCover() const;

	UFUNCTION()
	void OnRep_BuildableId() { RebuildVisuals(); }

	UPROPERTY(ReplicatedUsing = OnRep_BuildableId, SaveGame)
	FGameplayTag BuildableId;

	UPROPERTY(SaveGame)
	FGuid PersistentId;

	UPROPERTY(SaveGame)
	FString OwnerPlayerId;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Light;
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
