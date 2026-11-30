// HORIZON – Islands of Tomorrow
#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "Core/HorizonGameData.h"
#include "HorizonVisuals.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMeshComponent;

/** Shares one dynamic material per color across all actors in a world (keeps MID count bounded). */
UCLASS()
class HORIZON_API UHorizonMaterialLibrary : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UHorizonMaterialLibrary* Get(const UObject* WorldContext);

	UMaterialInstanceDynamic* GetColorMaterial(const FLinearColor& Color);

	/** Translucent depth water if the asset exists (see Horizon Look); nullptr otherwise. */
	UMaterialInstanceDynamic* GetWaterMaterial();

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Water;

	bool bWaterResolved = false;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY(Transient)
	TMap<uint32, TObjectPtr<UMaterialInstanceDynamic>> Cache;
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

	/** Overrides the material of all components with a single color (build preview). */
	HORIZON_API void TintParts(TConstArrayView<TObjectPtr<UStaticMeshComponent>> Components, const FLinearColor& Color);
}
