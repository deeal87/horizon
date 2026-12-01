// HORIZON – Islands of Tomorrow
#pragma once

#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "HorizonLocomotionAnimInstance.generated.h"

class UAnimSequence;

/**
 * Native locomotion without an Anim Blueprint: blends Idle ↔ (Walk ↔ Run) by ground speed with a shared
 * gait phase, and applies the body build by spreading the shoulders/hips (see HorizonBody::ApplyBuild).
 * Works for any pawn or actor (player, menu preview, later NPC residents).
 */
UCLASS(Transient, NotBlueprintable)
class HORIZON_API UHorizonLocomotionAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	void Configure(UAnimSequence* InIdle, UAnimSequence* InWalk, UAnimSequence* InRun, float InWalkSpeed, float InRunSpeed, float InBuild);

	float GetGroundSpeed() const { return GroundSpeed; }

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	friend struct FHorizonLocomotionProxy;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Idle;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Walk;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Run;

	float WalkSpeed = 230.f;
	float RunSpeed = 480.f;
	float Build = 1.f;
	float GroundSpeed = 0.f;
};

struct FHorizonLocomotionProxy : public FAnimInstanceProxy
{
	explicit FHorizonLocomotionProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void Update(float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	// Copied on the game thread in PreUpdate, read on the anim thread.
	UAnimSequence* Idle = nullptr;
	UAnimSequence* Walk = nullptr;
	UAnimSequence* Run = nullptr;
	float WalkSpeed = 230.f;
	float RunSpeed = 480.f;
	float Build = 1.f;
	float Speed = 0.f;

	// Anim-thread state.
	float IdleTime = 0.f;
	float GaitPhase = 0.f; // 0..1, shared by walk and run (both authored with the same foot timing)
	float MoveWeight = 0.f;
	float RunWeight = 0.f;
};

namespace HorizonBody
{
	/** Bones whose local translation is scaled by the body build (limb spacing). */
	HORIZON_API bool IsBuildBone(FName Bone);

	/** Body build factor (0.85 slim … 1.2 sturdy) from FHorizonAppearance::BodyBuild (0..1). */
	HORIZON_API float BuildFactor(float BodyBuild);
}
