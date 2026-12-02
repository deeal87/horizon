// HORIZON – Islands of Tomorrow
#pragma once

#include "Components/SceneComponent.h"
#include "Character/HorizonAppearance.h"
#include "HorizonAppearanceComponent.generated.h"

class UStaticMeshComponent;
class USkeletalMeshComponent;

/**
 * Builds the visible character from FHorizonAppearance. Used identically by player pawns,
 * the character-creator stage and (later) NPC residents.
 *
 * Preferred: modular skeletal parts on one skeleton (Horizon Character settings, Tools/Blender/build_character.py),
 * animated by UHorizonAnimInstance. Fallback when the assets are not imported: stylized primitive proxy.
 */
UCLASS(ClassGroup = (Horizon), meta = (BlueprintSpawnableComponent))
class HORIZON_API UHorizonAppearanceComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UHorizonAppearanceComponent();

	void ApplyAppearance(const FHorizonAppearance& InAppearance);
	const FHorizonAppearance& GetAppearance() const { return Appearance; }

	/** One-shot body action (Harvest, Hammer, Wave…). No-op for the primitive proxy. */
	void PlayAction(FName Action);

	bool IsSkeletal() const { return Leader != nullptr; }

	/** Distance from component origin to the soles at Height = 1 (matches the default capsule). */
	static constexpr float FootOffset = 88.f;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	enum class EJoint : uint8 { Torso, Head, ArmL, ArmR, LegL, LegR, Count };

	USceneComponent* MakeJoint(EJoint Joint, const FVector& Location);
	void Rebuild();
	bool BuildSkeletal();
	void ClearSkeletal();

	FHorizonAppearance Appearance;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Joints;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Leader;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> Followers;

	float GaitPhase = 0.f;
};
