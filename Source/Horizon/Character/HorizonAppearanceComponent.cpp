// HORIZON – Islands of Tomorrow
#include "Character/HorizonAppearanceComponent.h"

#include "Character/HorizonCustomizationCatalog.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "World/HorizonVisuals.h"

namespace
{
	FLinearColor ResolveColor(const FHorizonAppearance& A, const FHorizonAppearancePart& P)
	{
		switch (P.ColorSource)
		{
		case EHorizonPartColor::Skin: return A.GetColor(EHorizonColorSlot::Skin) * P.Color;
		case EHorizonPartColor::Hair: return A.GetColor(EHorizonColorSlot::Hair) * P.Color;
		case EHorizonPartColor::Eyes: return A.GetColor(EHorizonColorSlot::Eyes) * P.Color;
		case EHorizonPartColor::Outfit: return A.GetColor(EHorizonColorSlot::Outfit) * P.Color;
		case EHorizonPartColor::Accent: return A.GetColor(EHorizonColorSlot::Accent) * P.Color;
		default: return P.Color;
		}
	}

	FHorizonMeshPart ToMeshPart(const FHorizonAppearancePart& P, const FLinearColor& Color, float Build, bool bMirrored)
	{
		const FVector BuildScale = P.bScaleWithBuild ? FVector(Build, Build, 1.f) : FVector::OneVector;
		FHorizonMeshPart M;
		M.Mesh = P.Mesh;
		M.Location = P.Location * BuildScale;
		M.Scale = P.Size * BuildScale / 100.f;
		M.Rotation = P.Rotation;
		M.Color = Color;
		M.bCollision = false;
		if (bMirrored)
		{
			M.Location.Y = -M.Location.Y;
			M.Rotation.Yaw = -M.Rotation.Yaw;
			M.Rotation.Roll = -M.Rotation.Roll;
		}
		return M;
	}
}

UHorizonAppearanceComponent::UHorizonAppearanceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.f;
	SetIsReplicatedByDefault(false); // Appearance data replicates via PlayerState; visuals are local.
}

USceneComponent* UHorizonAppearanceComponent::MakeJoint(EJoint Joint, const FVector& Location)
{
	USceneComponent* J = NewObject<USceneComponent>(GetOwner());
	J->SetupAttachment(this);
	J->SetRelativeLocation(Location);
	J->RegisterComponent();
	Joints[int32(Joint)] = J;
	return J;
}

void UHorizonAppearanceComponent::ApplyAppearance(const FHorizonAppearance& InAppearance)
{
	Appearance = InAppearance;
	Appearance.Sanitize();
	Rebuild();
}

void UHorizonAppearanceComponent::Rebuild()
{
	if (!GetOwner())
	{
		return;
	}
	HorizonVisuals::DestroyParts(Parts);
	for (USceneComponent* J : Joints)
	{
		if (J)
		{
			J->DestroyComponent();
		}
	}
	Joints.Init(nullptr, int32(EJoint::Count));

	const float W = FMath::Lerp(0.85f, 1.2f, Appearance.BodyBuild);
	// Height scales the figure from the soles so feet stay on the ground.
	SetRelativeScale3D(FVector(Appearance.Height));
	SetRelativeLocation(FVector(0, 0, FootOffset * (Appearance.Height - 1.f)));

	// Sort catalog parts onto the rig. Arms/Legs parts go onto both limbs.
	TArray<FHorizonAppearancePart> CatalogParts;
	UHorizonCustomizationCatalog::Get().GatherParts(Appearance, CatalogParts);
	TArray<FHorizonMeshPart> PerJoint[int32(EJoint::Count)];
	for (const FHorizonAppearancePart& P : CatalogParts)
	{
		const FLinearColor Color = ResolveColor(Appearance, P);
		auto AddTo = [&](EJoint Joint)
		{
			PerJoint[int32(Joint)].Add(ToMeshPart(P, Color, W, false));
			if (P.bMirrorY)
			{
				PerJoint[int32(Joint)].Add(ToMeshPart(P, Color, W, true));
			}
		};
		switch (P.Joint)
		{
		case EHorizonBodyJoint::Head: AddTo(EJoint::Head); break;
		case EHorizonBodyJoint::Arms: AddTo(EJoint::ArmL); AddTo(EJoint::ArmR); break;
		case EHorizonBodyJoint::Legs: AddTo(EJoint::LegL); AddTo(EJoint::LegR); break;
		default: AddTo(EJoint::Torso); break;
		}
	}

	const FVector JointLocations[int32(EJoint::Count)] = {
		/* Torso */ {0, 0, -30}, /* Head */ {0, 0, 30},
		/* ArmL */ {0, -21.f * W, 12}, /* ArmR */ {0, 21.f * W, 12},
		/* LegL */ {0, -9.f * W, -31}, /* LegR */ {0, 9.f * W, -31},
	};
	for (int32 J = 0; J < int32(EJoint::Count); ++J)
	{
		TArray<TObjectPtr<UStaticMeshComponent>> Created;
		HorizonVisuals::BuildParts(GetOwner(), MakeJoint(EJoint(J), JointLocations[J]), PerJoint[J], Created, HorizonVisuals::ECollisionMode::None);
		Parts.Append(Created);
	}
}

void UHorizonAppearanceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Joints.Num() != int32(EJoint::Count) || !GetOwner() || !GetOwner()->WasRecentlyRendered(0.25f))
	{
		return;
	}

	const float Speed = GetOwner()->GetVelocity().Size2D();
	const float Blend = FMath::Clamp(Speed / 450.f, 0.f, 1.6f);
	GaitPhase = FMath::Fmod(GaitPhase + DeltaTime * FMath::Lerp(1.2f, 9.f, FMath::Min(Blend, 1.f)), 2.f * UE_PI);

	const float Swing = FMath::Sin(GaitPhase) * 38.f * Blend;
	const float Breath = FMath::Sin(GaitPhase) * 0.6f * (1.f - FMath::Min(Blend, 1.f));
	Joints[int32(EJoint::LegL)]->SetRelativeRotation(FRotator(Swing, 0, 0));
	Joints[int32(EJoint::LegR)]->SetRelativeRotation(FRotator(-Swing, 0, 0));
	Joints[int32(EJoint::ArmL)]->SetRelativeRotation(FRotator(-Swing * 0.8f, 0, -4.f));
	Joints[int32(EJoint::ArmR)]->SetRelativeRotation(FRotator(Swing * 0.8f, 0, 4.f));
	Joints[int32(EJoint::Torso)]->SetRelativeLocation(FVector(0, 0, -30.f + Breath + FMath::Abs(FMath::Sin(GaitPhase)) * 2.5f * Blend));
	Joints[int32(EJoint::Head)]->SetRelativeRotation(FRotator(Breath, 0, 0));
}
