// HORIZON – Islands of Tomorrow
#pragma once

#include "Animation/AnimInstance.h"
#include "HorizonAnimInstance.generated.h"

class UAnimSequence;

/**
 * Code-only animation logic for the player rig (no Animation Blueprint required):
 * speed-matched Idle/Walk/Run/Sprint blend with shared phase, jump → fall → land, swimming,
 * and full-body one-shot actions (Harvest, Hammer, Wave) with cross-fades.
 * The game thread computes weighted clip samples; the proxy blends them in Evaluate().
 */
UCLASS(Transient, NotBlueprintable)
class HORIZON_API UHorizonAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	struct FSample
	{
		UAnimSequence* Sequence = nullptr;
		float Time = 0.f;
		float Weight = 0.f;
		bool bLoop = true;
	};

	/** Plays a one-shot action clip from Horizon Character → Actions (unknown names are ignored). */
	void PlayAction(FName Action);

	const TArray<FSample>& GetSamples() const { return Samples; }

protected:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	enum EClip : uint8 { Idle, Walk, Run, Sprint, Jump, Fall, Land, Swim, ClipCount };

	float Length(EClip Clip) const;
	void AddSample(EClip Clip, float Time, float Weight, bool bLoop = true);

	/** Hard references keep the clips alive while the proxy samples them on worker threads. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Clips;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> ActionClip;

	TArray<FSample> Samples;
	float IdleTime = 0.f;
	float Phase = 0.f;
	float SwimTime = 0.f;
	float FallTime = 0.f;
	float FallWeight = 0.f;
	float SwimWeight = 0.f;
	float JumpTime = -1.f;
	float LandTime = -1.f;
	float ActionTime = -1.f;
	bool bWasFalling = false;
};
