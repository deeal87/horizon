// HORIZON – Islands of Tomorrow
#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "Core/HorizonGameData.h"
#include "HorizonVisuals.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMeshComponent;
class UStaticMeshComponent;

/** Which master a color material derives from (Horizon Look → Surface/Foliage/EmissiveMaterial). */
enum class EHorizonMaterialKind : uint8 { Surface, Foliage, Emissive };

/** Shares one dynamic material per color and kind across all actors in a world (keeps MID count bounded). */
UCLASS()
class HORIZON_API UHorizonMaterialLibrary : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UHorizonMaterialLibrary* Get(const UObject* WorldContext);

	/** Falls back to the surface material when the requested master is not configured. */
	UMaterialInstanceDynamic* GetColorMaterial(const FLinearColor& Color, EHorizonMaterialKind Kind = EHorizonMaterialKind::Surface);

	/** Kind for a mesh material slot name (FoliageSlots / EmissiveSlots). */
	static EHorizonMaterialKind KindForSlot(FName Slot);

	/** Translucent depth water if the asset exists (see Horizon Look); nullptr otherwise. */
	UMaterialInstanceDynamic* GetWaterMaterial();

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Water;

	bool bWaterResolved = false;

	/** Indexed by EHorizonMaterialKind. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> Masters;

	UPROPERTY(Transient)
	TMap<uint64, TObjectPtr<UMaterialInstanceDynamic>> Cache;
};

namespace HorizonVisuals
{
	/** Fallback when Horizon Look has no SurfaceMaterial: engine material with a "Color" vector parameter. */
	inline const TCHAR* BaseMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");

	enum class ECollisionMode : uint8 { FromPart, None };

	/** Creates static mesh components for Parts under Parent (replacing previous ones in InOutComponents). */
	HORIZON_API void BuildParts(AActor* Owner, USceneComponent* Parent, TConstArrayView<FHorizonMeshPart> Parts,
		TArray<TObjectPtr<UStaticMeshComponent>>& InOutComponents, ECollisionMode Collision = ECollisionMode::FromPart);

	HORIZON_API void DestroyParts(TArray<TObjectPtr<UStaticMeshComponent>>& InOutComponents);

	/** Authored mesh parts if every mesh of the chosen variant loads, otherwise the primitive fallback. */
	HORIZON_API TArray<FHorizonMeshPart> SelectParts(TConstArrayView<FHorizonMeshPart> AssetParts,
		TConstArrayView<FHorizonMeshPart> Fallback, int32 Variant = 1);

	/** Colours every material slot: Default, overridden per named slot; foliage slots get the wind material. */
	HORIZON_API void ApplyColors(UMeshComponent* Component, const FLinearColor& Default, TConstArrayView<FHorizonSlotColor> SlotColors);

	/** Overrides the material of all components with a single color (build preview). */
	HORIZON_API void TintParts(TConstArrayView<TObjectPtr<UStaticMeshComponent>> Components, const FLinearColor& Color);
}
