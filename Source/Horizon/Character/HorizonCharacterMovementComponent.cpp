// HORIZON – Islands of Tomorrow
#include "Character/HorizonCharacterMovementComponent.h"

#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "World/HorizonIsland.h"

namespace
{
	class FHorizonSavedMove : public FSavedMove_Character
	{
	public:
		using Super = FSavedMove_Character;

		uint8 bSavedWantsToSprint : 1 = 0;

		virtual void Clear() override
		{
			Super::Clear();
			bSavedWantsToSprint = 0;
		}

		virtual uint8 GetCompressedFlags() const override
		{
			return static_cast<uint8>(Super::GetCompressedFlags() | (bSavedWantsToSprint ? FLAG_Custom_0 : 0));
		}

		virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override
		{
			return bSavedWantsToSprint == static_cast<const FHorizonSavedMove*>(NewMove.Get())->bSavedWantsToSprint
				&& Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
		}

		virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override
		{
			Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);
			bSavedWantsToSprint = CastChecked<UHorizonCharacterMovementComponent>(C->GetCharacterMovement())->bWantsToSprint;
		}

		virtual void PrepMoveFor(ACharacter* C) override
		{
			Super::PrepMoveFor(C);
			CastChecked<UHorizonCharacterMovementComponent>(C->GetCharacterMovement())->bWantsToSprint = bSavedWantsToSprint;
		}
	};

	class FHorizonPredictionData final : public FNetworkPredictionData_Client_Character
	{
	public:
		explicit FHorizonPredictionData(const UCharacterMovementComponent& Movement) : FNetworkPredictionData_Client_Character(Movement) {}

		virtual FSavedMovePtr AllocateNewMove() override { return FSavedMovePtr(new FHorizonSavedMove()); }
	};
}

UHorizonCharacterMovementComponent::UHorizonCharacterMovementComponent()
	: bWantsToSprint(false)
{
	MaxWalkSpeed = 460.f;
	MinAnalogWalkSpeed = 120.f;
	MaxSwimSpeed = 340.f;
	JumpZVelocity = 520.f;
	AirControl = 0.4f;
	BrakingDecelerationWalking = 1800.f;
	GroundFriction = 9.f;
	RotationRate = FRotator(0.f, 640.f, 0.f);
	bOrientRotationToMovement = true;
	Buoyancy = 1.3f; // floats with head above the surface (see ImmersionDepth)
	NavAgentProps.bCanSwim = true;
	NavAgentProps.bCanCrouch = false;
}

float UHorizonCharacterMovementComponent::GetMaxSpeed() const
{
	if (bWantsToSprint)
	{
		if (IsMovingOnGround())
		{
			return SprintSpeed;
		}
		if (IsSwimming())
		{
			return SprintSwimSpeed;
		}
	}
	return Super::GetMaxSpeed();
}

AHorizonOceanVolume* UHorizonCharacterMovementComponent::FindOcean() const
{
	if (!CachedOcean.IsValid() && GetWorld())
	{
		for (TActorIterator<AHorizonOceanVolume> It(GetWorld()); It; ++It)
		{
			CachedOcean = *It;
			break;
		}
	}
	return CachedOcean.Get();
}

APhysicsVolume* UHorizonCharacterMovementComponent::GetPhysicsVolume() const
{
	if (UpdatedComponent)
	{
		if (AHorizonOceanVolume* Ocean = FindOcean(); Ocean && UpdatedComponent->GetComponentLocation().Z < Ocean->SurfaceZ + SwimSurfaceTolerance)
		{
			return Ocean;
		}
	}
	return Super::GetPhysicsVolume();
}

float UHorizonCharacterMovementComponent::ImmersionDepth() const
{
	const AHorizonOceanVolume* Ocean = FindOcean();
	if (!Ocean || !CharacterOwner || !UpdatedComponent)
	{
		return Super::ImmersionDepth();
	}
	const float HalfHeight = CharacterOwner->GetSimpleCollisionHalfHeight();
	const float Bottom = UpdatedComponent->GetComponentLocation().Z - HalfHeight;
	return FMath::Clamp((Ocean->SurfaceZ - Bottom) / (2.f * HalfHeight), 0.f, 1.f);
}

void UHorizonCharacterMovementComponent::OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity)
{
	Super::OnMovementUpdated(DeltaSeconds, OldLocation, OldVelocity);
	// No volume overlap event fires for the brushless ocean, so enter swimming explicitly.
	if (!IsSwimming() && MovementMode != MOVE_None && IsInWater())
	{
		SetMovementMode(MOVE_Swimming);
	}
}

void UHorizonCharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
}

FNetworkPredictionData_Client* UHorizonCharacterMovementComponent::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		auto* MutableThis = const_cast<UHorizonCharacterMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FHorizonPredictionData(*this);
	}
	return ClientPredictionData;
}
