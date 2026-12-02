// HORIZON – Islands of Tomorrow
#include "Character/HorizonAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/AttributesRuntime.h"
#include "BonePose.h"
#include "Core/HorizonCharacterSettings.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"

namespace
{
	constexpr float ActionBlend = 0.15f;

	/** Copies the game-thread samples and blends them into the output pose on the animation worker. */
	struct FHorizonAnimProxy final : public FAnimInstanceProxy
	{
		explicit FHorizonAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

		TArray<UHorizonAnimInstance::FSample> Samples;

		virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override
		{
			FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
			Samples = CastChecked<UHorizonAnimInstance>(InAnimInstance)->GetSamples();
		}

		virtual bool Evaluate(FPoseContext& Output) override
		{
			bool bFirst = true;
			for (const UHorizonAnimInstance::FSample& Sample : Samples)
			{
				if (!Sample.Sequence || Sample.Weight <= KINDA_SMALL_NUMBER)
				{
					continue;
				}
				FCompactPose Pose;
				Pose.SetBoneContainer(&Output.Pose.GetBoneContainer());
				FBlendedCurve Curve;
				Curve.InitFrom(Output.Curve);
				UE::Anim::FStackAttributeContainer Attributes;
				FAnimationPoseData PoseData(Pose, Curve, Attributes);
				Sample.Sequence->GetAnimationPose(PoseData, FAnimExtractContext(double(Sample.Time), false, FDeltaTimeRecord(), Sample.bLoop));

				const ScalarRegister Weight(Sample.Weight);
				for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex())
				{
					if (bFirst)
					{
						Output.Pose[Bone] = Pose[Bone] * Weight;
					}
					else
					{
						Output.Pose[Bone].AccumulateWithShortestRotation(Pose[Bone], Weight);
					}
				}
				bFirst = false;
			}
			if (bFirst)
			{
				Output.ResetToRefPose();
			}
			else
			{
				Output.Pose.NormalizeRotations();
			}
			return true;
		}
	};
}

FAnimInstanceProxy* UHorizonAnimInstance::CreateAnimInstanceProxy()
{
	return new FHorizonAnimProxy(this);
}

void UHorizonAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}

void UHorizonAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	const UHorizonCharacterSettings& S = UHorizonCharacterSettings::Get();
	const TSoftObjectPtr<UAnimSequence>* Sources[ClipCount] = {&S.Idle, &S.Walk, &S.Run, &S.Sprint, &S.Jump, &S.Fall, &S.Land, &S.Swim};
	Clips.SetNum(ClipCount);
	for (int32 I = 0; I < ClipCount; ++I)
	{
		Clips[I] = Sources[I]->LoadSynchronous();
	}
}

float UHorizonAnimInstance::Length(EClip Clip) const
{
	const UAnimSequence* Sequence = Clips.IsValidIndex(Clip) ? Clips[Clip].Get() : nullptr;
	return Sequence ? FMath::Max(Sequence->GetPlayLength(), 0.01f) : 1.f;
}

void UHorizonAnimInstance::AddSample(EClip Clip, float Time, float Weight, bool bLoop)
{
	if (Weight > KINDA_SMALL_NUMBER && Clips.IsValidIndex(Clip) && Clips[Clip])
	{
		const float L = Length(Clip);
		Samples.Add({Clips[Clip].Get(), bLoop ? FMath::Fmod(Time, L) : FMath::Clamp(Time, 0.f, L), Weight, bLoop});
	}
}

void UHorizonAnimInstance::PlayAction(FName Action)
{
	const FHorizonActionClip* Found = UHorizonCharacterSettings::Get().Actions.FindByPredicate([Action](const FHorizonActionClip& C) { return C.Name == Action; });
	if (UAnimSequence* Clip = Found ? Found->Clip.LoadSynchronous() : nullptr)
	{
		ActionClip = Clip;
		ActionTime = 0.f;
	}
}

void UHorizonAnimInstance::NativeUpdateAnimation(float Dt)
{
	Super::NativeUpdateAnimation(Dt);
	Samples.Reset();
	const UHorizonCharacterSettings& S = UHorizonCharacterSettings::Get();

	const APawn* Pawn = TryGetPawnOwner();
	const UCharacterMovementComponent* Movement = Pawn ? Cast<UCharacterMovementComponent>(Pawn->GetMovementComponent()) : nullptr;
	const FVector Velocity = Pawn ? Pawn->GetVelocity() : FVector::ZeroVector;
	const float Speed = float(Velocity.Size2D());
	const bool bFalling = Movement && Movement->IsFalling();
	const bool bSwimming = Movement && Movement->IsSwimming();

	// ---- events
	if (bFalling && !bWasFalling && Velocity.Z > 100.f)
	{
		JumpTime = 0.f;
	}
	if (!bFalling && bWasFalling && !bSwimming)
	{
		LandTime = 0.f;
	}
	bWasFalling = bFalling;
	JumpTime = JumpTime >= 0.f && JumpTime + Dt < Length(Jump) ? JumpTime + Dt : -1.f;
	LandTime = LandTime >= 0.f && LandTime + Dt < Length(Land) ? LandTime + Dt : -1.f;
	FallTime = bFalling ? FallTime + Dt : 0.f;
	FallWeight = FMath::FInterpTo(FallWeight, bFalling ? 1.f : 0.f, Dt, 12.f);
	SwimWeight = FMath::FInterpTo(SwimWeight, bSwimming ? 1.f : 0.f, Dt, 6.f);

	// ---- locomotion: speed-matched blend, shared normalized phase keeps feet in sync across clips
	const float Speeds[4] = {0.f, S.WalkSpeed, S.RunSpeed, S.SprintSpeed};
	float Loco[4] = {0.f, 0.f, 0.f, 0.f};
	if (Speed <= Speeds[1])
	{
		const float A = Speed / FMath::Max(Speeds[1], 1.f);
		Loco[0] = 1.f - A;
		Loco[1] = A;
	}
	else
	{
		for (int32 I = 1; I < 3; ++I)
		{
			if (Speed <= Speeds[I + 1] || I == 2)
			{
				const float A = FMath::Clamp((Speed - Speeds[I]) / FMath::Max(Speeds[I + 1] - Speeds[I], 1.f), 0.f, 1.f);
				Loco[I] = 1.f - A;
				Loco[I + 1] = A;
				break;
			}
		}
	}
	float PhaseRate = 0.f, MovingWeight = 0.f;
	for (int32 I = 1; I < 4; ++I)
	{
		const float Rate = FMath::Clamp(Speed / FMath::Max(Speeds[I], 1.f), 0.6f, 1.5f);
		PhaseRate += Loco[I] * Rate / Length(EClip(I));
		MovingWeight += Loco[I];
	}
	Phase = FMath::Frac(Phase + Dt * (MovingWeight > 0.f ? PhaseRate / MovingWeight : 0.f));
	IdleTime += Dt;
	SwimTime += Dt * FMath::Clamp(Speed / 200.f, 0.6f, 1.4f);

	// ---- layer weights: action > swim > air > (land) > locomotion
	float ActionWeight = 0.f;
	if (ActionClip && ActionTime >= 0.f)
	{
		const float L = FMath::Max(ActionClip->GetPlayLength(), 0.01f);
		ActionTime += Dt;
		ActionWeight = FMath::Min(FMath::Min(ActionTime / ActionBlend, 1.f), FMath::Max((L - ActionTime) / ActionBlend, 0.f));
		if (ActionTime >= L)
		{
			ActionTime = -1.f;
			ActionClip = nullptr;
		}
	}
	const float Rest = 1.f - ActionWeight;
	const float SwimW = Rest * SwimWeight;
	const float AirW = Rest * (1.f - SwimWeight) * FallWeight;
	const float GroundW = Rest - SwimW - AirW;
	const float LandW = LandTime >= 0.f ? GroundW * (1.f - LandTime / Length(Land)) * (Speed < S.RunSpeed ? 1.f : 0.35f) : 0.f;
	const float LocoW = GroundW - LandW;

	for (int32 I = 0; I < 4; ++I)
	{
		AddSample(EClip(I), I == 0 ? IdleTime : Phase * Length(EClip(I)), LocoW * Loco[I]);
	}
	AddSample(Land, LandTime, LandW, false);
	const float JumpW = JumpTime >= 0.f ? 1.f - JumpTime / Length(Jump) : 0.f;
	AddSample(Jump, JumpTime, AirW * JumpW, false);
	AddSample(Fall, FallTime, AirW * (1.f - JumpW));
	AddSample(Swim, SwimTime, SwimW);
	if (ActionClip && ActionWeight > 0.f)
	{
		Samples.Add({ActionClip.Get(), ActionTime, ActionWeight, false});
	}

	// Normalize (missing clips must not shrink the pose).
	float Total = 0.f;
	for (const FSample& Sample : Samples)
	{
		Total += Sample.Weight;
	}
	for (FSample& Sample : Samples)
	{
		Sample.Weight /= FMath::Max(Total, KINDA_SMALL_NUMBER);
	}
}
