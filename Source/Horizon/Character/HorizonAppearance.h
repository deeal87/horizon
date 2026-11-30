// HORIZON – Islands of Tomorrow
#pragma once

#include "CoreMinimal.h"
#include "HorizonAppearance.generated.h"

/** Identity only (pronouns/forms of address in text). Never affects body, voice, clothing or gameplay. */
UENUM(BlueprintType)
enum class EHorizonGender : uint8
{
	Female,
	Male,
	NonBinary,
};

/** Discrete customization slots. UI and validation iterate these generically. */
UENUM()
enum class EHorizonAppearanceSlot : uint8
{
	FaceShape,
	Eyes,
	Nose,
	Mouth,
	HairStyle,
	Outfit,
	Shoes,
	Accessory,
	Voice,
	Count UMETA(Hidden)
};

UENUM()
enum class EHorizonColorSlot : uint8
{
	Skin,
	Hair,
	Eyes,
	Outfit,
	Accent,
	Count UMETA(Hidden)
};

/**
 * Complete, compact character look. Replicated (PlayerState) and persisted (profile).
 * Indices refer to catalog entries; production swaps the primitive proxy for skeletal parts
 * without changing this struct, so saves stay compatible.
 */
USTRUCT(BlueprintType)
struct HORIZON_API FHorizonAppearance
{
	GENERATED_BODY()

	static constexpr int32 MaxNameLength = 24;
	static constexpr float MinHeight = 0.9f;
	static constexpr float MaxHeight = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FString Name = TEXT("Nova");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	EHorizonGender Gender = EHorizonGender::NonBinary;

	/** 0..1, slim → sturdy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	float BodyBuild = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	float Height = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	float VoicePitch = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	TArray<uint8> Options;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	TArray<FLinearColor> Colors;

	FHorizonAppearance();

	uint8 GetOption(EHorizonAppearanceSlot Slot) const;
	void SetOption(EHorizonAppearanceSlot Slot, int32 Value);
	FLinearColor GetColor(EHorizonColorSlot Slot) const;
	void SetColor(EHorizonColorSlot Slot, const FLinearColor& Value);

	/** Clamps every value into the valid catalog range. Server calls this on untrusted client data. */
	void Sanitize();

	/** Random but tasteful look (palette-based). */
	static FHorizonAppearance MakeRandom(int32 Seed);

	bool operator==(const FHorizonAppearance& Other) const;
};

namespace HorizonAppearanceCatalog
{
	HORIZON_API int32 GetOptionCount(EHorizonAppearanceSlot Slot);
	HORIZON_API FText GetOptionName(EHorizonAppearanceSlot Slot, int32 Index);
	HORIZON_API FText GetSlotName(EHorizonAppearanceSlot Slot);
	HORIZON_API FText GetColorSlotName(EHorizonColorSlot Slot);
	HORIZON_API FText GetGenderName(EHorizonGender Gender);
	HORIZON_API TConstArrayView<FLinearColor> GetPalette(EHorizonColorSlot Slot);
}
