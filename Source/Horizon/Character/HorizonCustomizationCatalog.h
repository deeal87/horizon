// HORIZON – Islands of Tomorrow
#pragma once

#include "Character/HorizonAppearance.h"
#include "Engine/DataAsset.h"
#include "Subsystems/EngineSubsystem.h"
#include "HorizonCustomizationCatalog.generated.h"

class UAnimSequence;
class UStaticMesh;
class USkeletalMesh;

/** Body attachment point of a part. Arms/Legs place the same part on both limbs. */
UENUM()
enum class EHorizonBodyJoint : uint8
{
	Torso,
	Head,
	Arms,
	Legs,
};

/** Where a part takes its color from. Fixed uses Color as-is; all others multiply the slot color by Color. */
UENUM()
enum class EHorizonPartColor : uint8
{
	Skin,
	Hair,
	Eyes,
	Outfit,
	Accent,
	Fixed,
};

/** One proxy mesh piece. Engine shapes are 100 cm, so Size is in cm. */
USTRUCT()
struct HORIZON_API FHorizonAppearancePart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Part")
	TSoftObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, Category = "Part")
	EHorizonBodyJoint Joint = EHorizonBodyJoint::Torso;

	/** Joint-local, cm. */
	UPROPERTY(EditAnywhere, Category = "Part")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Part")
	FVector Size = FVector(10.f);

	UPROPERTY(EditAnywhere, Category = "Part")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, Category = "Part")
	EHorizonPartColor ColorSource = EHorizonPartColor::Fixed;

	/** Absolute color for Fixed, otherwise a tint multiplied onto the slot color. */
	UPROPERTY(EditAnywhere, Category = "Part")
	FLinearColor Color = FLinearColor::White;

	/** Scales X/Y of Location and Size with the body build (slim → sturdy). */
	UPROPERTY(EditAnywhere, Category = "Part")
	bool bScaleWithBuild = false;

	/** Adds a copy mirrored across the Y axis (eyes, earrings, …). */
	UPROPERTY(EditAnywhere, Category = "Part")
	bool bMirrorY = false;

	/**
	 * Skeletal body only: bone this part rides on. Empty = joint default (Torso → spine_01, Head → head,
	 * Arms → upperarm, Legs → thigh). For Arms/Legs the side suffix _l/_r is appended.
	 */
	UPROPERTY(EditAnywhere, Category = "Part")
	FName Bone;
};

/** Material slot of the skeletal body and where its color comes from. */
USTRUCT()
struct HORIZON_API FHorizonBodyMaterialSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Body")
	FName SlotName;

	UPROPERTY(EditAnywhere, Category = "Body")
	EHorizonPartColor ColorSource = EHorizonPartColor::Skin;

	UPROPERTY(EditAnywhere, Category = "Body")
	FLinearColor Color = FLinearColor::White;
};

/**
 * Skeletal base body (Tools/Blender/generate_character.py → Tools/Unreal/import_character.py).
 * When Mesh loads, it replaces BaseParts and the procedural limb swing; option parts attach to its bones.
 */
USTRUCT()
struct HORIZON_API FHorizonBodyDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Body")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	UPROPERTY(EditAnywhere, Category = "Body")
	TSoftObjectPtr<UAnimSequence> Idle;

	UPROPERTY(EditAnywhere, Category = "Body")
	TSoftObjectPtr<UAnimSequence> Walk;

	UPROPERTY(EditAnywhere, Category = "Body")
	TSoftObjectPtr<UAnimSequence> Run;

	/** Ground speed (cm/s) the walk / run cycles were authored for; playback rate follows the real speed. */
	UPROPERTY(EditAnywhere, Category = "Body", meta = (ClampMin = 10))
	float WalkSpeed = 230.f;

	UPROPERTY(EditAnywhere, Category = "Body", meta = (ClampMin = 10))
	float RunSpeed = 480.f;

	/** Morph targets driven by FHorizonAppearance::BodyBuild (below / above the neutral build). */
	UPROPERTY(EditAnywhere, Category = "Body")
	FName SlimMorph = TEXT("Slim");

	UPROPERTY(EditAnywhere, Category = "Body")
	FName SturdyMorph = TEXT("Sturdy");

	UPROPERTY(EditAnywhere, Category = "Body")
	TArray<FHorizonBodyMaterialSlot> Materials;
};

USTRUCT()
struct HORIZON_API FHorizonAppearanceOption
{
	GENERATED_BODY()

	/** Stable id for unlocks/analytics (UHorizonProfileSave::UnlockedCosmetics). Unique within the catalog. */
	UPROPERTY(EditAnywhere, Category = "Option")
	FName Id;

	UPROPERTY(EditAnywhere, Category = "Option")
	FText DisplayName;

	/** Prototype visuals. */
	UPROPERTY(EditAnywhere, Category = "Option")
	TArray<FHorizonAppearancePart> Parts;

	/** Production: modular skeletal part driven by the leader pose (TDD §6). Not used yet. */
	UPROPERTY(EditAnywhere, Category = "Option")
	TSoftObjectPtr<USkeletalMesh> SkeletalMesh;

	/** false → requires Id in the profile's UnlockedCosmetics (not enforced yet). */
	UPROPERTY(EditAnywhere, Category = "Option")
	bool bUnlockedByDefault = true;
};

USTRUCT()
struct HORIZON_API FHorizonAppearanceSlotDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Slot")
	EHorizonAppearanceSlot Slot = EHorizonAppearanceSlot::FaceShape;

	UPROPERTY(EditAnywhere, Category = "Slot")
	FText DisplayName;

	/** Saves store the index: only append, never reorder or remove. */
	UPROPERTY(EditAnywhere, Category = "Slot")
	TArray<FHorizonAppearanceOption> Options;
};

USTRUCT()
struct HORIZON_API FHorizonColorSlotDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Color")
	EHorizonColorSlot Slot = EHorizonColorSlot::Skin;

	UPROPERTY(EditAnywhere, Category = "Color")
	FText DisplayName;

	UPROPERTY(EditAnywhere, Category = "Color")
	TArray<FLinearColor> Palette;
};

/**
 * All character customization content: slots, options, palettes and the parts they are built from.
 * Single source for the creator UI, validation (server Sanitize) and UHorizonAppearanceComponent.
 * Asset: /Game/Horizon/Characters/DA_CustomizationCatalog (Tools/Unreal/create_customization_catalog.py),
 * configured in Project Settings → Horizon Game Data. Without the asset the built-in prototype defaults are used.
 */
UCLASS(BlueprintType)
class HORIZON_API UHorizonCustomizationCatalog : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Configured catalog, or the built-in defaults if it is missing or invalid. Never null. */
	static const UHorizonCustomizationCatalog& Get();

	int32 GetOptionCount(EHorizonAppearanceSlot Slot) const;
	const FHorizonAppearanceOption* GetOption(EHorizonAppearanceSlot Slot, int32 Index) const;
	FText GetSlotName(EHorizonAppearanceSlot Slot) const;
	FText GetColorSlotName(EHorizonColorSlot Slot) const;
	TConstArrayView<FLinearColor> GetPalette(EHorizonColorSlot Slot) const;

	/** Base body + the selected option of every slot. */
	void GatherParts(const FHorizonAppearance& Appearance, TArray<FHorizonAppearancePart>& Out, bool bIncludeBase = true) const;

	/** Every slot and color slot present exactly once, non-empty, unique ids, meshes set. */
	bool Validate(TArray<FText>& OutErrors) const;

	/** Replaces all content with the prototype proxy (primitive shapes). */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Catalog")
	void ResetToPrototypeDefaults();

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Neck, hips, hands, legs: parts every character has regardless of options. */
	UPROPERTY(EditAnywhere, Category = "Catalog")
	TArray<FHorizonAppearancePart> BaseParts;

	UPROPERTY(EditAnywhere, Category = "Catalog")
	TArray<FHorizonAppearanceSlotDef> Slots;

	UPROPERTY(EditAnywhere, Category = "Catalog")
	TArray<FHorizonColorSlotDef> ColorSlots;

	UPROPERTY(EditAnywhere, Category = "Catalog")
	FHorizonBodyDef Body;

private:
	const FHorizonAppearanceSlotDef* FindSlot(EHorizonAppearanceSlot Slot) const;
	const FHorizonColorSlotDef* FindColorSlot(EHorizonColorSlot Slot) const;
};

/** Keeps the active catalog loaded for the lifetime of the engine. */
UCLASS()
class HORIZON_API UHorizonCustomizationSubsystem : public UEngineSubsystem
{
	GENERATED_BODY()

public:
	const UHorizonCustomizationCatalog& GetCatalog();

	/** Drops the cached catalog (after editing the config or the asset was replaced). */
	void Reset() { Catalog = nullptr; }

private:
	UPROPERTY(Transient)
	TObjectPtr<UHorizonCustomizationCatalog> Catalog;
};

namespace HorizonCustomizationDefaults
{
	/** Default palettes; also used by FHorizonAppearance's constructor, which must not load assets. */
	HORIZON_API TConstArrayView<FLinearColor> GetPalette(EHorizonColorSlot Slot);
}
