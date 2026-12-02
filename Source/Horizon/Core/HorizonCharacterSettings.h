// HORIZON – Islands of Tomorrow
#pragma once

#include "Engine/DeveloperSettings.h"
#include "HorizonCharacterSettings.generated.h"

class UAnimSequence;
class USkeletalMesh;

/** Skeletal parts for one customization slot (index = FHorizonAppearance option; empty entry = nothing). */
USTRUCT()
struct FHorizonPartFamily
{
	GENERATED_BODY()

	/** Head, Eyes, Nose, Mouth, Hair, Outfit, Shoes or Accessory. */
	UPROPERTY(EditAnywhere)
	FName Name;

	UPROPERTY(EditAnywhere)
	TArray<TSoftObjectPtr<USkeletalMesh>> Meshes;
};

USTRUCT()
struct FHorizonActionClip
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere)
	FName Name;

	UPROPERTY(EditAnywhere)
	TSoftObjectPtr<UAnimSequence> Clip;
};

/**
 * Player character assets (Tools/Blender/build_character.py → Tools/Unreal/import_horizon_character.py).
 * Project Settings → Game → Horizon Character. Without a body mesh the primitive proxy is used.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Horizon Character"))
class HORIZON_API UHorizonCharacterSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const UHorizonCharacterSettings& Get() { return *GetDefault<UHorizonCharacterSettings>(); }

	UPROPERTY(Config, EditAnywhere, Category = "Parts")
	TSoftObjectPtr<USkeletalMesh> Body;

	UPROPERTY(Config, EditAnywhere, Category = "Parts")
	TArray<FHorizonPartFamily> Families;

	const FHorizonPartFamily* FindFamily(FName Name) const { return Families.FindByPredicate([Name](const auto& F) { return F.Name == Name; }); }

	/** Rotation/offset so the mesh faces the actor's forward and stands on the capsule bottom. */
	UPROPERTY(Config, EditAnywhere, Category = "Parts")
	float MeshYaw = -90.f;

	UPROPERTY(Config, EditAnywhere, Category = "Parts")
	float MeshZ = -88.f;

	// ------------------------------------------------------------ Animations (in place)
	UPROPERTY(Config, EditAnywhere, Category = "Animation") TSoftObjectPtr<UAnimSequence> Idle;
	UPROPERTY(Config, EditAnywhere, Category = "Animation") TSoftObjectPtr<UAnimSequence> Walk;
	UPROPERTY(Config, EditAnywhere, Category = "Animation") TSoftObjectPtr<UAnimSequence> Run;
	UPROPERTY(Config, EditAnywhere, Category = "Animation") TSoftObjectPtr<UAnimSequence> Sprint;
	UPROPERTY(Config, EditAnywhere, Category = "Animation") TSoftObjectPtr<UAnimSequence> Jump;
	UPROPERTY(Config, EditAnywhere, Category = "Animation") TSoftObjectPtr<UAnimSequence> Fall;
	UPROPERTY(Config, EditAnywhere, Category = "Animation") TSoftObjectPtr<UAnimSequence> Land;
	UPROPERTY(Config, EditAnywhere, Category = "Animation") TSoftObjectPtr<UAnimSequence> Swim;

	/** One-shot actions by name (Harvest, Hammer, Wave…), triggered via AHorizonCharacter::PlayAction. */
	UPROPERTY(Config, EditAnywhere, Category = "Animation")
	TArray<FHorizonActionClip> Actions;

	/** Ground speeds (cm/s) at which walk/run/sprint clips play at rate 1. */
	UPROPERTY(Config, EditAnywhere, Category = "Animation") float WalkSpeed = 150.f;
	UPROPERTY(Config, EditAnywhere, Category = "Animation") float RunSpeed = 440.f;
	UPROPERTY(Config, EditAnywhere, Category = "Animation") float SprintSpeed = 760.f;
};
