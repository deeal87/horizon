// HORIZON – Islands of Tomorrow
#pragma once

#include "Components/SceneComponent.h"
#include "Character/HorizonAppearance.h"
#include "HorizonAppearanceComponent.generated.h"

class UHorizonCustomizationCatalog;
class USkeletalMeshComponent;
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

	/** Skeletal body if the catalog provides one (nullptr → primitive proxy body). */
	USkeletalMeshComponent* GetBodyMesh() const { return BodyMesh; }

	/** Placement of the skeletal body under this component: soles at -FootOffset, Blender -Y forward → +X. */
	static FTransform GetBodyMeshTransform() { return FTransform(FRotator(0, -90, 0), FVector(0, 0, -FootOffset)); }

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	enum class EJoint : uint8 { Torso, Head, ArmL, ArmR, LegL, LegR, Count };

	USceneComponent* MakeJoint(EJoint Joint, const FVector& Location);
	void Rebuild();
	void BuildProxyBody(const UHorizonCustomizationCatalog& Catalog, float Build);
	bool BuildSkeletalBody(const UHorizonCustomizationCatalog& Catalog, float Build);
	void ClearBody();

	FHorizonAppearance Appearance;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Joints;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> BodyMesh;

	float GaitPhase = 0.f;
};
