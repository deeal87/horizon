// HORIZON – Islands of Tomorrow
#pragma once

#include "GameFramework/CharacterMovementComponent.h"
#include "HorizonCharacterMovementComponent.generated.h"

class AHorizonOceanVolume;

/**
 * Adds network-predicted sprinting (saved-move flag) and brushless ocean swimming
 * driven by the island's sea level instead of a placed water volume.
 */
UCLASS()
class HORIZON_API UHorizonCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UHorizonCharacterMovementComponent();

	void SetSprinting(bool bInSprint) { bWantsToSprint = bInSprint; }
	bool IsSprinting() const { return bWantsToSprint && (IsMovingOnGround() || IsSwimming()) && Velocity.SizeSquared2D() > 100.f; }

	// UCharacterMovementComponent
	virtual float GetMaxSpeed() const override;
	virtual APhysicsVolume* GetPhysicsVolume() const override;
	virtual float ImmersionDepth() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;

	UPROPERTY(EditAnywhere, Category = "Horizon")
	float SprintSpeed = 780.f;

	UPROPERTY(EditAnywhere, Category = "Horizon")
	float SprintSwimSpeed = 520.f;

	/** Character center may be this far above the surface and still count as swimming. */
	UPROPERTY(EditAnywhere, Category = "Horizon")
	float SwimSurfaceTolerance = 15.f;

	uint8 bWantsToSprint : 1;

protected:
	virtual void OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity) override;

private:
	AHorizonOceanVolume* FindOcean() const;

	mutable TWeakObjectPtr<AHorizonOceanVolume> CachedOcean;
};
