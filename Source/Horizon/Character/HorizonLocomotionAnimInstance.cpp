// HORIZON – Islands of Tomorrow
#include "Character/HorizonLocomotionAnimInstance.h"

#include "Animation/AnimSequence.h"
#include "Algo/Find.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "GameFramework/Actor.h"

namespace HorizonBody
{
	bool IsBuildBone(FName Bone)
	{
		static const FName Names[] = {TEXT("upperarm_l"), TEXT("upperarm_r"), TEXT("thigh_l"), TEXT("thigh_r")};
		return Algo::Find(Names, Bone) != nullptr;
	}

	float BuildFactor(float BodyBuild) { return FMath::Lerp(0.85f, 1.2f, FMath::Clamp(BodyBuild, 0.f, 1.f)); }
}

// ---------------------------------------------------------------- Instance (game thread)

void UHorizonLocomotionAnimInstance::Configure(UAnimSequence* InIdle, UAnimSequence* InWalk, UAnimSequence* InRun, float InWalkSpeed, float InRunSpeed, float InBuild)
{
	Idle = InIdle;
	Walk = InWalk;
	Run = InRun;
	WalkSpeed = FMath::Max(InWalkSpeed, 10.f);
	RunSpeed = FMath::Max(InRunSpeed, WalkSpeed + 10.f);
	Build = InBuild;
}

void UHorizonLocomotionAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	const AActor* Owner = GetOwningActor();
	const float Target = Owner ? float(Owner->GetVelocity().Size2D()) : 0.f;
	GroundSpeed = FMath::FInterpTo(GroundSpeed, Target, DeltaSeconds, 12.f);
}

FAnimInstanceProxy* UHorizonLocomotionAnimInstance::CreateAnimInstanceProxy()
{
	return new FHorizonLocomotionProxy(this);
}

void UHorizonLocomotionAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}

// ---------------------------------------------------------------- Proxy (anim thread)

void FHorizonLocomotionProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	const UHorizonLocomotionAnimInstance* Instance = CastChecked<UHorizonLocomotionAnimInstance>(InAnimInstance);
	Idle = Instance->Idle;
	Walk = Instance->Walk;
	Run = Instance->Run;
	WalkSpeed = Instance->WalkSpeed;
	RunSpeed = Instance->RunSpeed;
	Build = Instance->Build;
	Speed = Instance->GroundSpeed;
}

void FHorizonLocomotionProxy::Update(float DeltaSeconds)
{
	FAnimInstanceProxy::Update(DeltaSeconds);

	MoveWeight = FMath::Clamp(Speed / (0.5f * WalkSpeed), 0.f, 1.f);
	RunWeight = FMath::Clamp((Speed - WalkSpeed) / (RunSpeed - WalkSpeed), 0.f, 1.f);
	IdleTime += DeltaSeconds;

	// Gait frequency: each cycle plays at the rate that matches its authored ground speed (clamped to avoid
	// slow-motion or frantic legs), blended like the poses so walk and run stay in phase.
	auto CycleHz = [](const UAnimSequence* Seq, float Rate)
	{
		const float Length = Seq ? float(Seq->GetPlayLength()) : 1.f;
		return FMath::Clamp(Rate, 0.6f, 1.45f) / FMath::Max(Length, 0.1f);
	};
	const float Hz = FMath::Lerp(CycleHz(Walk, Speed / WalkSpeed), CycleHz(Run, Speed / RunSpeed), RunWeight);
	if (MoveWeight > 0.f)
	{
		GaitPhase = FMath::Fmod(GaitPhase + DeltaSeconds * Hz, 1.f);
	}
}

namespace
{
	void Extract(const UAnimSequence* Seq, float Time, FPoseContext& Pose)
	{
		if (!Seq)
		{
			Pose.ResetToRefPose();
			return;
		}
		FAnimationPoseData Data(Pose);
		const double Length = Seq->GetPlayLength();
		const FAnimExtractContext Context(Length > 0.0 ? FMath::Fmod(double(Time), Length) : 0.0, /*bExtractRootMotion*/ false, FDeltaTimeRecord(), /*bLooping*/ true);
		Seq->GetAnimationPose(Data, Context);
	}

	void Blend(FPoseContext& A, FPoseContext& B, float WeightOfB, FPoseContext& Out)
	{
		const FAnimationPoseData DataA(A);
		const FAnimationPoseData DataB(B);
		FAnimationPoseData DataOut(Out);
		FAnimationRuntime::BlendTwoPosesTogether(DataA, DataB, 1.f - WeightOfB, DataOut);
	}
}

bool FHorizonLocomotionProxy::Evaluate(FPoseContext& Output)
{
	if (MoveWeight <= KINDA_SMALL_NUMBER)
	{
		Extract(Idle, IdleTime, Output);
	}
	else
	{
		FPoseContext Move(Output);
		if (RunWeight <= KINDA_SMALL_NUMBER || !Run)
		{
			Extract(Walk, GaitPhase * (Walk ? Walk->GetPlayLength() : 0.f), Move);
		}
		else if (RunWeight >= 1.f - KINDA_SMALL_NUMBER || !Walk)
		{
			Extract(Run, GaitPhase * Run->GetPlayLength(), Move);
		}
		else
		{
			FPoseContext WalkPose(Output);
			FPoseContext RunPose(Output);
			Extract(Walk, GaitPhase * Walk->GetPlayLength(), WalkPose);
			Extract(Run, GaitPhase * Run->GetPlayLength(), RunPose);
			Blend(WalkPose, RunPose, RunWeight, Move);
		}

		if (MoveWeight >= 1.f - KINDA_SMALL_NUMBER)
		{
			Output = Move;
		}
		else
		{
			FPoseContext IdlePose(Output);
			Extract(Idle, IdleTime, IdlePose);
			Blend(IdlePose, Move, MoveWeight, Output);
		}
	}

	// Body build: spread shoulders and hips. Their local translation from the parent is purely lateral.
	if (!FMath::IsNearlyEqual(Build, 1.f))
	{
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		const FReferenceSkeleton& RefSkeleton = Bones.GetReferenceSkeleton();
		for (const FCompactPoseBoneIndex Index : Output.Pose.ForEachBoneIndex())
		{
			const int32 MeshIndex = Bones.MakeMeshPoseIndex(Index).GetInt();
			if (HorizonBody::IsBuildBone(RefSkeleton.GetBoneName(MeshIndex)))
			{
				Output.Pose[Index].ScaleTranslation(Build);
			}
		}
	}
	return true;
}
