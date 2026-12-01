// HORIZON – Islands of Tomorrow
#include "Character/HorizonAppearanceComponent.h"

#include "Animation/AnimSequence.h"
#include "Character/HorizonCustomizationCatalog.h"
#include "Character/HorizonLocomotionAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/HorizonLog.h"
#include "Engine/CollisionProfile.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "Misc/PackageName.h"
#include "World/HorizonVisuals.h"

namespace
{
	// Mirrors UHorizonAppearanceComponent::EJoint (private).
	enum EJointIndex : int32 { JTorso, JHead, JArmL, JArmR, JLegL, JLegR, JCount };

	/** Proxy joint origins (component space, cm). The Blender rig puts its bones exactly here. */
	FVector JointOrigin(int32 Joint, float Build)
	{
		switch (Joint)
		{
		case JHead: return {0, 0, 30};
		case JArmL: return {0, -21.f * Build, 12};
		case JArmR: return {0, 21.f * Build, 12};
		case JLegL: return {0, -9.f * Build, -31};
		case JLegR: return {0, 9.f * Build, -31};
		default: return {0, 0, -30};
		}
	}

	FLinearColor ColorFrom(const FHorizonAppearance& A, EHorizonPartColor Source, const FLinearColor& Color)
	{
		switch (Source)
		{
		case EHorizonPartColor::Skin: return A.GetColor(EHorizonColorSlot::Skin) * Color;
		case EHorizonPartColor::Hair: return A.GetColor(EHorizonColorSlot::Hair) * Color;
		case EHorizonPartColor::Eyes: return A.GetColor(EHorizonColorSlot::Eyes) * Color;
		case EHorizonPartColor::Outfit: return A.GetColor(EHorizonColorSlot::Outfit) * Color;
		case EHorizonPartColor::Accent: return A.GetColor(EHorizonColorSlot::Accent) * Color;
		default: return Color;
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

	struct FPlacedPart
	{
		int32 Joint = JTorso;
		FName Bone;
		FHorizonMeshPart Mesh;
	};

	/** Expands catalog parts onto joints (both limbs for Arms/Legs, mirrored copies) and resolves bone names. */
	void PlaceParts(const FHorizonAppearance& A, TConstArrayView<FHorizonAppearancePart> Parts, float Build, TArray<FPlacedPart>& Out)
	{
		for (const FHorizonAppearancePart& P : Parts)
		{
			const FLinearColor Color = ColorFrom(A, P.ColorSource, P.Color);
			auto Add = [&](int32 Joint, const TCHAR* DefaultBone, const TCHAR* Side)
			{
				FString Bone = P.Bone.IsNone() ? FString(DefaultBone) : P.Bone.ToString();
				if (Side)
				{
					Bone += Side;
				}
				Out.Add({Joint, FName(*Bone), ToMeshPart(P, Color, Build, false)});
				if (P.bMirrorY)
				{
					Out.Add({Joint, FName(*Bone), ToMeshPart(P, Color, Build, true)});
				}
			};
			switch (P.Joint)
			{
			case EHorizonBodyJoint::Head: Add(JHead, TEXT("head"), nullptr); break;
			case EHorizonBodyJoint::Arms: Add(JArmL, TEXT("upperarm"), TEXT("_l")); Add(JArmR, TEXT("upperarm"), TEXT("_r")); break;
			case EHorizonBodyJoint::Legs: Add(JLegL, TEXT("thigh"), TEXT("_l")); Add(JLegR, TEXT("thigh"), TEXT("_r")); break;
			default: Add(JTorso, TEXT("spine_01"), nullptr); break;
			}
		}
	}

	/** Loads only if the package exists, so a missing optional asset does not spam load warnings. */
	template <typename T>
	T* LoadIfExists(const TSoftObjectPtr<T>& Ref)
	{
		if (Ref.IsNull())
		{
			return nullptr;
		}
		if (T* Loaded = Ref.Get())
		{
			return Loaded;
		}
		return FPackageName::DoesPackageExist(Ref.ToSoftObjectPath().GetLongPackageName()) ? Ref.LoadSynchronous() : nullptr;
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

void UHorizonAppearanceComponent::ClearBody()
{
	HorizonVisuals::DestroyParts(Parts);
	for (USceneComponent* J : Joints)
	{
		if (J)
		{
			J->DestroyComponent();
		}
	}
	Joints.Reset();
	if (BodyMesh)
	{
		BodyMesh->DestroyComponent();
		BodyMesh = nullptr;
	}
}

void UHorizonAppearanceComponent::Rebuild()
{
	if (!GetOwner())
	{
		return;
	}
	ClearBody();

	const float W = HorizonBody::BuildFactor(Appearance.BodyBuild);
	// Height scales the figure from the soles so feet stay on the ground.
	SetRelativeScale3D(FVector(Appearance.Height));
	SetRelativeLocation(FVector(0, 0, FootOffset * (Appearance.Height - 1.f)));

	const UHorizonCustomizationCatalog& Catalog = UHorizonCustomizationCatalog::Get();
	if (!BuildSkeletalBody(Catalog, W))
	{
		BuildProxyBody(Catalog, W);
	}
}

void UHorizonAppearanceComponent::BuildProxyBody(const UHorizonCustomizationCatalog& Catalog, float W)
{
	TArray<FHorizonAppearancePart> CatalogParts;
	Catalog.GatherParts(Appearance, CatalogParts, /*bIncludeBase*/ true);
	TArray<FPlacedPart> Placed;
	PlaceParts(Appearance, CatalogParts, W, Placed);

	Joints.Init(nullptr, int32(EJoint::Count));
	TArray<FHorizonMeshPart> PerJoint[JCount];
	for (const FPlacedPart& P : Placed)
	{
		PerJoint[P.Joint].Add(P.Mesh);
	}
	for (int32 J = 0; J < JCount; ++J)
	{
		TArray<TObjectPtr<UStaticMeshComponent>> Created;
		HorizonVisuals::BuildParts(GetOwner(), MakeJoint(EJoint(J), JointOrigin(J, W)), PerJoint[J], Created, HorizonVisuals::ECollisionMode::None);
		Parts.Append(Created);
	}
}

bool UHorizonAppearanceComponent::BuildSkeletalBody(const UHorizonCustomizationCatalog& Catalog, float W)
{
	const FHorizonBodyDef& Def = Catalog.Body;
	USkeletalMesh* Mesh = LoadIfExists(Def.Mesh);
	if (!Mesh)
	{
		return false;
	}

	BodyMesh = NewObject<USkeletalMeshComponent>(GetOwner());
	BodyMesh->SetupAttachment(this);
	BodyMesh->SetRelativeTransform(GetBodyMeshTransform());
	BodyMesh->SetSkeletalMeshAsset(Mesh);
	BodyMesh->SetAnimInstanceClass(UHorizonLocomotionAnimInstance::StaticClass());
	BodyMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	BodyMesh->SetGenerateOverlapEvents(false);
	BodyMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	BodyMesh->RegisterComponent();
	if (UHorizonLocomotionAnimInstance* Anim = Cast<UHorizonLocomotionAnimInstance>(BodyMesh->GetAnimInstance()))
	{
		Anim->Configure(LoadIfExists(Def.Idle), LoadIfExists(Def.Walk), LoadIfExists(Def.Run), Def.WalkSpeed, Def.RunSpeed, W);
	}

	UHorizonMaterialLibrary* Materials = UHorizonMaterialLibrary::Get(GetOwner());
	for (const FHorizonBodyMaterialSlot& Slot : Def.Materials)
	{
		const int32 Index = BodyMesh->GetMaterialIndex(Slot.SlotName);
		if (Index != INDEX_NONE && Materials)
		{
			BodyMesh->SetMaterial(Index, Materials->GetColorMaterial(ColorFrom(Appearance, Slot.ColorSource, Slot.Color)));
		}
	}
	BodyMesh->SetMorphTarget(Def.SlimMorph, W < 1.f ? (1.f - W) / 0.15f : 0.f);
	BodyMesh->SetMorphTarget(Def.SturdyMorph, W > 1.f ? (W - 1.f) / 0.2f : 0.f);

	// Reference pose in mesh space, with the same shoulder/hip spread the anim instance applies.
	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
	TArray<FTransform> BoneCS;
	BoneCS.SetNum(Ref.GetNum());
	for (int32 I = 0; I < Ref.GetNum(); ++I)
	{
		FTransform Local = Ref.GetRefBonePose()[I];
		if (HorizonBody::IsBuildBone(Ref.GetBoneName(I)))
		{
			Local.ScaleTranslation(W);
		}
		const int32 Parent = Ref.GetParentIndex(I);
		BoneCS[I] = Parent == INDEX_NONE ? Local : Local * BoneCS[Parent];
	}

	// Option parts (face, hair, outfit shells, shoes, …) ride on bones; base parts are replaced by the mesh.
	TArray<FHorizonAppearancePart> CatalogParts;
	Catalog.GatherParts(Appearance, CatalogParts, /*bIncludeBase*/ false);
	TArray<FPlacedPart> Placed;
	PlaceParts(Appearance, CatalogParts, W, Placed);
	const FTransform MeshInComponent = GetBodyMeshTransform();
	for (const FPlacedPart& P : Placed)
	{
		UStaticMesh* PartMesh = P.Mesh.Mesh.LoadSynchronous();
		if (!PartMesh)
		{
			continue;
		}
		const FTransform PartInComponent(P.Mesh.Rotation, JointOrigin(P.Joint, W) + P.Mesh.Location, P.Mesh.Scale);
		const int32 BoneIndex = Ref.FindBoneIndex(P.Bone);
		if (BoneIndex == INDEX_NONE)
		{
			UE_LOG(LogHorizon, Warning, TEXT("Appearance part bone '%s' not in %s - attached to the mesh root."), *P.Bone.ToString(), *Mesh->GetName());
		}
		const FTransform BoneInComponent = BoneIndex == INDEX_NONE ? MeshInComponent : BoneCS[BoneIndex] * MeshInComponent;

		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(GetOwner());
		Comp->SetStaticMesh(PartMesh);
		Comp->SetupAttachment(BodyMesh, BoneIndex == INDEX_NONE ? NAME_None : P.Bone);
		Comp->SetRelativeTransform(PartInComponent.GetRelativeTransform(BoneInComponent));
		Comp->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetCanEverAffectNavigation(false);
		if (Materials)
		{
			Comp->SetMaterial(0, Materials->GetColorMaterial(P.Mesh.Color));
		}
		Comp->RegisterComponent();
		Parts.Add(Comp);
	}
	return true;
}

void UHorizonAppearanceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	// The skeletal body animates itself (UHorizonLocomotionAnimInstance); only the proxy body swings here.
	if (BodyMesh || Joints.Num() != int32(EJoint::Count) || !GetOwner() || !GetOwner()->WasRecentlyRendered(0.25f))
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
