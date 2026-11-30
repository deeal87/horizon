// HORIZON – Islands of Tomorrow
#pragma once

#include "Components/SceneComponent.h"
#include "Character/HorizonAppearance.h"
#include "HorizonAppearanceComponent.generated.h"

class UStaticMeshComponent;

/**
 * Builds the visible character from FHorizonAppearance. Used identically by player pawns,
 * the character-creator stage and (later) NPC residents.
 *
 * Parts come from UHorizonCustomizationCatalog (prototype: primitive shapes) with procedural limb swing.
 * Production: skeletal mesh slots driven by the same data (see TDD §6).
 */
UCLASS(ClassGroup = (Horizon), meta = (BlueprintSpawnableComponent))
class HORIZON_API UHorizonAppearanceComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UHorizonAppearanceComponent();

	void ApplyAppearance(const FHorizonAppearance& InAppearance);
	const FHorizonAppearance& GetAppearance() const { return Appearance; }

	/** Distance from component origin to the soles at Height = 1 (matches the default capsule). */
	static constexpr float FootOffset = 88.f;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	enum class EJoint : uint8 { Torso, Head, ArmL, ArmR, LegL, LegR, Count };

	USceneComponent* MakeJoint(EJoint Joint, const FVector& Location);
	void Rebuild();

	FHorizonAppearance Appearance;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Joints;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	float GaitPhase = 0.f;
};
