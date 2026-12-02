// HORIZON – Islands of Tomorrow
#include "Character/HorizonAppearanceComponent.h"

#include "Character/HorizonAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/HorizonCharacterSettings.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "World/HorizonVisuals.h"

namespace
{
	using ESlot = EHorizonAppearanceSlot;
	using EColor = EHorizonColorSlot;

	const TCHAR* const Cube = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const Sphere = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const TCHAR* const Cylinder = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* const Cone = TEXT("/Engine/BasicShapes/Cone.Cone");

	/** Shapes are 100 cm primitives; Size is in cm for readability. */
	FHorizonMeshPart Part(const TCHAR* Mesh, const FVector& Location, const FVector& Size, const FLinearColor& Color, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		FHorizonMeshPart P;
		P.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(Mesh));
		P.Location = Location;
		P.Scale = Size / 100.f;
		P.Rotation = Rotation;
		P.Color = Color;
		P.bCollision = false;
		return P;
	}

	const FLinearColor White(0.95f, 0.95f, 0.93f);
	const FLinearColor Dark(0.08f, 0.08f, 0.1f);
	const FLinearColor Gold(0.95f, 0.75f, 0.3f);
	const FLinearColor Lip(0.62f, 0.28f, 0.27f);

	void TorsoParts(const FHorizonAppearance& A, float W, TArray<FHorizonMeshPart>& Out)
	{
		const FLinearColor Outfit = A.GetColor(EColor::Outfit);
		const FLinearColor Accent = A.GetColor(EColor::Accent);
		switch (A.GetOption(ESlot::Outfit))
		{
		case 1: // Hoodie
			Out.Add(Part(Cylinder, {0, 0, 22}, {28 * W, 38 * W, 46}, Outfit));
			Out.Add(Part(Sphere, {-13, 0, 47}, {18, 28, 18}, Outfit));
			Out.Add(Part(Cube, {13 * W, 0, 12}, {6, 20 * W, 10}, Outfit * 0.85f));
			break;
		case 2: // Explorer jacket
			Out.Add(Part(Cube, {0, 0, 22}, {26 * W, 36 * W, 45}, Outfit));
			Out.Add(Part(Cube, {13 * W, 0, 22}, {2, 3, 44}, Accent));
			Out.Add(Part(Cube, {0, 0, 45}, {24 * W, 30 * W, 5}, Accent));
			break;
		case 3: // Tunic
			Out.Add(Part(Cone, {0, 0, 16}, {40 * W, 44 * W, 58}, Outfit));
			Out.Add(Part(Cylinder, {0, 0, 6}, {29 * W, 33 * W, 5}, Accent));
			break;
		default: // Shirt
			Out.Add(Part(Cylinder, {0, 0, 22}, {26 * W, 36 * W, 45}, Outfit));
			break;
		}
		Out.Add(Part(Cylinder, {0, 0, -4}, {24 * W, 32 * W, 14}, Accent)); // hips / waistband
		Out.Add(Part(Cylinder, {0, 0, 49}, {10, 10, 10}, A.GetColor(EColor::Skin)));
		if (A.GetOption(ESlot::Accessory) == 3) // Scarf
		{
			Out.Add(Part(Cylinder, {0, 0, 48}, {20, 22, 8}, Accent));
			Out.Add(Part(Cube, {9, 6, 36}, {3, 7, 20}, Accent));
		}
	}

	void HeadParts(const FHorizonAppearance& A, TArray<FHorizonMeshPart>& Out)
	{
		const FLinearColor Skin = A.GetColor(EColor::Skin);
		const FLinearColor Hair = A.GetColor(EColor::Hair);
		const FLinearColor Accent = A.GetColor(EColor::Accent);

		static const FVector FaceScale[] = {{32, 32, 32}, {30, 30, 35}, {33, 33, 31}, {31, 32, 33}};
		Out.Add(Part(Sphere, {0, 0, 8}, FaceScale[A.GetOption(ESlot::FaceShape)], Skin));
		if (A.GetOption(ESlot::FaceShape) == 3) // heart: soft chin
		{
			Out.Add(Part(Sphere, {6, 0, -4}, {14, 16, 10}, Skin));
		}

		static const FVector EyeScale[] = {{1, 1, 1}, {1, 1.1f, 0.65f}, {1.3f, 1.3f, 1.3f}, {1, 1.1f, 0.45f}};
		const FVector Es = EyeScale[A.GetOption(ESlot::Eyes)];
		for (const float Side : {-1.f, 1.f})
		{
			Out.Add(Part(Sphere, {12.5f, Side * 5.8f, 11}, FVector(5, 6.5f, 6.5f) * Es, White));
			Out.Add(Part(Sphere, {14.8f, Side * 5.8f, 11}, FVector(2.5f, 3.8f, 3.8f) * Es, A.GetColor(EColor::Eyes)));
			Out.Add(Part(Cube, {14.f, Side * 6.f, 16.f + 2.f * Es.Z}, {1.5f, 6, 1.2f}, Hair * 0.8f)); // brows
		}

		switch (A.GetOption(ESlot::Nose))
		{
		case 1: Out.Add(Part(Cone, {15.5f, 0, 6.5f}, {4.5f, 4.5f, 7}, Skin * 0.95f, FRotator(-90, 0, 0))); break;
		case 2: Out.Add(Part(Sphere, {15, 0, 6}, {5, 8, 4.5f}, Skin * 0.95f)); break;
		case 3: Out.Add(Part(Sphere, {15.5f, 0, 6}, {3, 3.2f, 3}, Skin * 0.95f)); break;
		default: Out.Add(Part(Sphere, {15.5f, 0, 6}, {4.5f, 4.8f, 4.5f}, Skin * 0.95f)); break;
		}

		static const FVector MouthScale[] = {{2, 7, 1.4f}, {2, 11, 1.4f}, {2.4f, 8.5f, 2.8f}, {2, 4.5f, 1.4f}};
		Out.Add(Part(Cube, {13.6f, 0, 0.5f}, MouthScale[A.GetOption(ESlot::Mouth)], Lip));

		auto Cap = [&](float Thickness) { Out.Add(Part(Sphere, {-2.5f, 0, 14}, {34.5f, 34.5f, Thickness}, Hair)); };
		switch (A.GetOption(ESlot::HairStyle))
		{
		case 0: Cap(22); break;
		case 1: Cap(27); Out.Add(Part(Sphere, {6, 0, 19}, {16, 26, 9}, Hair)); break;
		case 2: Cap(28); Out.Add(Part(Cylinder, {-6, 0, 3}, {24, 35, 22}, Hair)); break;
		case 3: Cap(28); Out.Add(Part(Cube, {-11, 0, -10}, {12, 30, 46}, Hair)); break;
		case 4: Cap(27); Out.Add(Part(Sphere, {-17, 0, 13}, {11, 11, 11}, Hair)); Out.Add(Part(Cylinder, {-20, 0, -2}, {7, 7, 26}, Hair, FRotator(10, 0, 0))); break;
		case 5: Cap(27); Out.Add(Part(Sphere, {-5, 0, 29}, {15, 15, 15}, Hair)); break;
		case 6: Out.Add(Part(Cube, {-2, 0, 25}, {30, 5, 14}, Hair)); break;
		case 7:
			Cap(26);
			for (int32 I = 0; I < 7; ++I)
			{
				const float Ang = 2.f * UE_PI * float(I) / 7.f;
				Out.Add(Part(Sphere, {-3 + 9.f * FMath::Cos(Ang), 13.f * FMath::Sin(Ang), 21}, {14, 14, 14}, Hair));
			}
			break;
		default: break;
		}

		switch (A.GetOption(ESlot::Accessory))
		{
		case 1: // Glasses
			for (const float Side : {-1.f, 1.f})
			{
				Out.Add(Part(Cylinder, {16.5f, Side * 5.8f, 11}, {9, 9, 1}, Dark, FRotator(90, 0, 0)));
			}
			Out.Add(Part(Cube, {16.8f, 0, 11.5f}, {1, 3, 1}, Dark));
			break;
		case 2: // Sun hat
			Out.Add(Part(Cylinder, {0, 0, 22}, {56, 56, 2}, Accent));
			Out.Add(Part(Cylinder, {0, 0, 28}, {30, 30, 12}, Accent));
			break;
		case 4: // Earrings
			for (const float Side : {-1.f, 1.f})
			{
				Out.Add(Part(Sphere, {0, Side * 16.f, 2}, {3, 3, 3}, Gold));
			}
			break;
		case 5: // Headband
			Out.Add(Part(Cylinder, {-1, 0, 16}, {35, 35, 3.5f}, Accent));
			break;
		default: break;
		}
	}

	void ArmParts(const FHorizonAppearance& A, float W, TArray<FHorizonMeshPart>& Out)
	{
		const uint8 Outfit = A.GetOption(ESlot::Outfit);
		const bool bLongSleeves = Outfit == 1 || Outfit == 2;
		const FLinearColor Sleeve = A.GetColor(EColor::Outfit);
		const FLinearColor Skin = A.GetColor(EColor::Skin);
		Out.Add(Part(Cylinder, {0, 0, -10}, {11 * W, 11 * W, 22}, Sleeve));
		Out.Add(Part(Cylinder, {0, 0, -31}, {9 * W, 9 * W, 24}, bLongSleeves ? Sleeve : Skin));
		Out.Add(Part(Sphere, {0, 0, -46}, {10, 10, 10}, Skin));
	}

	void LegParts(const FHorizonAppearance& A, float W, TArray<FHorizonMeshPart>& Out)
	{
		const FLinearColor Accent = A.GetColor(EColor::Accent);
		Out.Add(Part(Cylinder, {0, 0, -24}, {14 * W, 14 * W, 48}, Accent * 0.8f));
		switch (A.GetOption(ESlot::Shoes))
		{
		case 1: // Boots
			Out.Add(Part(Cylinder, {0, 0, -46}, {15 * W, 15 * W, 16}, FLinearColor(0.35f, 0.22f, 0.13f)));
			Out.Add(Part(Cube, {5, 0, -54}, {24, 14, 6}, FLinearColor(0.3f, 0.18f, 0.1f)));
			break;
		case 2: // Sandals
			Out.Add(Part(Cube, {4, 0, -53}, {22, 11, 6}, A.GetColor(EColor::Skin)));
			Out.Add(Part(Cube, {4, 0, -56.5f}, {24, 12, 2}, FLinearColor(0.45f, 0.3f, 0.18f)));
			break;
		default: // Sneaker
			Out.Add(Part(Cube, {4, 0, -52}, {24, 13, 8}, Accent));
			Out.Add(Part(Cube, {4, 0, -56.5f}, {25, 14, 2.5f}, White));
			break;
		}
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

void UHorizonAppearanceComponent::ClearSkeletal()
{
	for (USkeletalMeshComponent* Follower : Followers)
	{
		if (Follower)
		{
			Follower->DestroyComponent();
		}
	}
	Followers.Reset();
	if (Leader)
	{
		Leader->DestroyComponent();
		Leader = nullptr;
	}
}

bool UHorizonAppearanceComponent::BuildSkeletal()
{
	const UHorizonCharacterSettings& Settings = UHorizonCharacterSettings::Get();
	USkeletalMesh* BodyMesh = Settings.Body.LoadSynchronous();
	if (!BodyMesh)
	{
		return false;
	}

	// Colours per material slot of the Blender parts (see Tools/Blender/horizon_assets/character_parts.py).
	const FLinearColor Skin = Appearance.GetColor(EColor::Skin);
	const FLinearColor Accent = Appearance.GetColor(EColor::Accent);
	auto C = [](const TCHAR* Slot, const FLinearColor& Color)
	{
		FHorizonSlotColor Entry;
		Entry.Slot = Slot;
		Entry.Color = Color;
		return Entry;
	};
	const TArray<FHorizonSlotColor> Colors = {
		C(TEXT("Skin"), Skin), C(TEXT("Hair"), Appearance.GetColor(EColor::Hair)), C(TEXT("Iris"), Appearance.GetColor(EColor::Eyes)),
		C(TEXT("Outfit"), Appearance.GetColor(EColor::Outfit)), C(TEXT("Accent"), Accent),
		C(TEXT("EyeWhite"), FLinearColor(0.9f, 0.9f, 0.88f)), C(TEXT("Pupil"), FLinearColor(0.01f, 0.01f, 0.012f)),
		C(TEXT("Lip"), Skin * FLinearColor(0.72f, 0.42f, 0.4f)), C(TEXT("Shoes"), Accent * FLinearColor(0.6f, 0.6f, 0.6f)),
		C(TEXT("Sole"), FLinearColor(0.85f, 0.82f, 0.76f)), C(TEXT("Detail"), FLinearColor(0.05f, 0.045f, 0.04f)),
		C(TEXT("Gold"), FLinearColor(0.9f, 0.6f, 0.15f)),
	};
	auto Make = [&](USkeletalMesh* Mesh, USceneComponent* Parent)
	{
		USkeletalMeshComponent* Comp = NewObject<USkeletalMeshComponent>(GetOwner());
		Comp->SetupAttachment(Parent);
		Comp->SetSkeletalMeshAsset(Mesh);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetGenerateOverlapEvents(false);
		Comp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		HorizonVisuals::ApplyColors(Comp, Skin, Colors);
		return Comp;
	};

	Leader = Make(BodyMesh, this);
	Leader->SetRelativeLocationAndRotation(FVector(0.f, 0.f, Settings.MeshZ), FRotator(0.f, Settings.MeshYaw, 0.f));
	Leader->SetAnimInstanceClass(UHorizonAnimInstance::StaticClass());
	Leader->RegisterComponent();
	Leader->SetMorphTarget(TEXT("Build"), Appearance.BodyBuild);

	struct FFamilySlot
	{
		const TCHAR* Family;
		EHorizonAppearanceSlot Slot;
	};
	static const FFamilySlot FamilySlots[] = {
		{TEXT("Head"), ESlot::FaceShape}, {TEXT("Eyes"), ESlot::Eyes}, {TEXT("Nose"), ESlot::Nose}, {TEXT("Mouth"), ESlot::Mouth},
		{TEXT("Hair"), ESlot::HairStyle}, {TEXT("Outfit"), ESlot::Outfit}, {TEXT("Shoes"), ESlot::Shoes}, {TEXT("Accessory"), ESlot::Accessory},
	};
	for (const FFamilySlot& Family : FamilySlots)
	{
		const FHorizonPartFamily* Options = Settings.FindFamily(Family.Family);
		const int32 Option = Appearance.GetOption(Family.Slot);
		USkeletalMesh* Mesh = Options && Options->Meshes.IsValidIndex(Option) ? Options->Meshes[Option].LoadSynchronous() : nullptr;
		if (!Mesh)
		{
			continue; // e.g. accessory "none"
		}
		USkeletalMeshComponent* Follower = Make(Mesh, Leader);
		Follower->SetLeaderPoseComponent(Leader);
		Follower->RegisterComponent();
		Follower->SetMorphTarget(TEXT("Build"), Appearance.BodyBuild);
		Followers.Add(Follower);
	}
	return true;
}

void UHorizonAppearanceComponent::PlayAction(FName Action)
{
	if (UHorizonAnimInstance* Anim = Leader ? Cast<UHorizonAnimInstance>(Leader->GetAnimInstance()) : nullptr)
	{
		Anim->PlayAction(Action);
	}
}

void UHorizonAppearanceComponent::Rebuild()
{
	if (!GetOwner())
	{
		return;
	}
	ClearSkeletal();
	HorizonVisuals::DestroyParts(Parts);
	for (USceneComponent* J : Joints)
	{
		if (J)
		{
			J->DestroyComponent();
		}
	}
	Joints.Init(nullptr, int32(EJoint::Count));

	// Height scales the figure from the soles so feet stay on the ground.
	SetRelativeScale3D(FVector(Appearance.Height));
	SetRelativeLocation(FVector(0, 0, FootOffset * (Appearance.Height - 1.f)));

	const bool bSkeletal = BuildSkeletal();
	SetComponentTickEnabled(!bSkeletal); // the proxy animates its joints in TickComponent
	if (bSkeletal)
	{
		return;
	}

	const float W = FMath::Lerp(0.85f, 1.2f, Appearance.BodyBuild);

	auto Build = [&](EJoint Joint, const FVector& Location, auto&& Fill)
	{
		TArray<FHorizonMeshPart> Defs;
		Fill(Defs);
		TArray<TObjectPtr<UStaticMeshComponent>> Created;
		HorizonVisuals::BuildParts(GetOwner(), MakeJoint(Joint, Location), Defs, Created, HorizonVisuals::ECollisionMode::None);
		Parts.Append(Created);
	};

	Build(EJoint::Torso, {0, 0, -30}, [&](auto& D) { TorsoParts(Appearance, W, D); });
	Build(EJoint::Head, {0, 0, 30}, [&](auto& D) { HeadParts(Appearance, D); });
	Build(EJoint::ArmL, {0, -21.f * W, 12}, [&](auto& D) { ArmParts(Appearance, W, D); });
	Build(EJoint::ArmR, {0, 21.f * W, 12}, [&](auto& D) { ArmParts(Appearance, W, D); });
	Build(EJoint::LegL, {0, -9.f * W, -31}, [&](auto& D) { LegParts(Appearance, W, D); });
	Build(EJoint::LegR, {0, 9.f * W, -31}, [&](auto& D) { LegParts(Appearance, W, D); });
}

void UHorizonAppearanceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Joints.Num() != int32(EJoint::Count) || !Joints[0] || !GetOwner() || !GetOwner()->WasRecentlyRendered(0.25f))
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
