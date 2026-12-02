// HORIZON – Islands of Tomorrow
#pragma once

#include "Engine/DeveloperSettings.h"
#include "Core/HorizonGameData.h"
#include "HorizonVisualSettings.generated.h"

class UMaterialInterface;
class UStaticMesh;

/** Instanced ground cover (grass, flowers) scattered on the grass band of an island. */
USTRUCT()
struct FHorizonGroundCover
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere)
	TSoftObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere)
	TArray<FHorizonSlotColor> SlotColors;

	/** Instances per square metre at the highest foliage quality. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = 0))
	float Density = 0.3f;

	UPROPERTY(EditAnywhere)
	FVector2D ScaleRange = FVector2D(0.8f, 1.3f);

	/** Terrain height window in cm. */
	UPROPERTY(EditAnywhere)
	FVector2D HeightRange = FVector2D(140.f, 2600.f);

	UPROPERTY(EditAnywhere, meta = (ClampMin = 0, ClampMax = 90))
	float MaxSlopeDegrees = 30.f;

	/** Noise mask: patches where fbm(position * NoiseScale) > Threshold. */
	UPROPERTY(EditAnywhere)
	float NoiseScale = 0.0011f;

	UPROPERTY(EditAnywhere)
	float NoiseThreshold = -0.15f;

	UPROPERTY(EditAnywhere, meta = (ClampMin = 500))
	float CullDistance = 6000.f;

	UPROPERTY(EditAnywhere)
	bool bCastShadow = false;

	/** Blocks movement (decorative boulders) instead of being purely visual. */
	UPROPERTY(EditAnywhere)
	bool bCollision = false;

	/** Random pitch/roll for natural rock placement. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = 0, ClampMax = 45))
	float MaxTiltDegrees = 0.f;

	/** Vertical offset in cm (negative sinks rocks into sand or water). */
	UPROPERTY(EditAnywhere)
	float ZOffset = -2.f;
};

/**
 * Art-direction values (Docs/ART_DIRECTION.md) in one place: Project Settings → Game → Horizon Look.
 * Colors are linear. Optional material assets are used when present, otherwise engine fallbacks.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Horizon Look"))
class HORIZON_API UHorizonVisualSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UHorizonVisualSettings();

	static const UHorizonVisualSettings& Get() { return *GetDefault<UHorizonVisualSettings>(); }

	// ------------------------------------------------------------ Materials
	/** Opaque stylized master with vector parameter "Color". Falls back to the engine basic shape material. */
	UPROPERTY(Config, EditAnywhere, Category = "Materials")
	TSoftObjectPtr<UMaterialInterface> SurfaceMaterial;

	/** Translucent depth water with "ShallowColor", "DeepColor", "FoamColor". Falls back to colored depth bands. */
	UPROPERTY(Config, EditAnywhere, Category = "Materials")
	TSoftObjectPtr<UMaterialInterface> WaterMaterial;

	UPROPERTY(Config, EditAnywhere, Category = "Materials")
	TSoftObjectPtr<UMaterialInterface> CloudMaterial;

	/** Two-sided, wind-animated variant of the surface material (vertex alpha = wind weight). */
	UPROPERTY(Config, EditAnywhere, Category = "Materials")
	TSoftObjectPtr<UMaterialInterface> FoliageMaterial;

	/** Material slot names rendered with FoliageMaterial. */
	UPROPERTY(Config, EditAnywhere, Category = "Materials")
	TArray<FName> FoliageSlots = {TEXT("Leaf"), TEXT("Grass"), TEXT("Reed"), TEXT("Stem"), TEXT("Petal")};

	/** Self-lit variant (vector "Color", scalar "Glow") for lantern glass and flames. */
	UPROPERTY(Config, EditAnywhere, Category = "Materials")
	TSoftObjectPtr<UMaterialInterface> EmissiveMaterial;

	/** Material slot names rendered with EmissiveMaterial. */
	UPROPERTY(Config, EditAnywhere, Category = "Materials")
	TArray<FName> EmissiveSlots = {TEXT("Glow"), TEXT("Flame"), TEXT("FlameCore")};

	// ------------------------------------------------------------ Ground cover
	UPROPERTY(Config, EditAnywhere, Category = "Ground Cover")
	TArray<FHorizonGroundCover> GroundCover;

	// ------------------------------------------------------------ Terrain
	UPROPERTY(Config, EditAnywhere, Category = "Terrain") FLinearColor Seabed;
	UPROPERTY(Config, EditAnywhere, Category = "Terrain") FLinearColor Sand;
	UPROPERTY(Config, EditAnywhere, Category = "Terrain") FLinearColor Grass;
	UPROPERTY(Config, EditAnywhere, Category = "Terrain") FLinearColor GrassDark;
	UPROPERTY(Config, EditAnywhere, Category = "Terrain") FLinearColor Rock;

	// ------------------------------------------------------------ Water
	UPROPERTY(Config, EditAnywhere, Category = "Water") FLinearColor Foam;
	UPROPERTY(Config, EditAnywhere, Category = "Water") FLinearColor Shallow;
	UPROPERTY(Config, EditAnywhere, Category = "Water") FLinearColor MidWater;
	UPROPERTY(Config, EditAnywhere, Category = "Water") FLinearColor Deep;

	/** Water depth (cm) thresholds for foam / shallow / mid bands. */
	UPROPERTY(Config, EditAnywhere, Category = "Water") FVector Bands = FVector(45.f, 260.f, 560.f);

	// ------------------------------------------------------------ Light
	UPROPERTY(Config, EditAnywhere, Category = "Light") FRotator SunRotation = FRotator(-52.f, 35.f, 0.f);
	UPROPERTY(Config, EditAnywhere, Category = "Light") float SunIntensity = 10.f;
	UPROPERTY(Config, EditAnywhere, Category = "Light") FLinearColor SunColor;
	UPROPERTY(Config, EditAnywhere, Category = "Light") float SkyLightIntensity = 1.35f;
	UPROPERTY(Config, EditAnywhere, Category = "Light") bool bVolumetricClouds = true;
	UPROPERTY(Config, EditAnywhere, Category = "Light") float FogDensity = 0.004f;
	UPROPERTY(Config, EditAnywhere, Category = "Light") FLinearColor FogColor;

	// ------------------------------------------------------------ Day / night (driven by AHorizonGameState time)
	/** Sun tint near the horizon (sunrise/sunset); the atmosphere adds its own scattering on top. */
	UPROPERTY(Config, EditAnywhere, Category = "Night") FLinearColor SunsetColor = FLinearColor(1.f, 0.62f, 0.36f);
	UPROPERTY(Config, EditAnywhere, Category = "Night") float MoonIntensity = 0.9f;
	UPROPERTY(Config, EditAnywhere, Category = "Night") FLinearColor MoonColor = FLinearColor(0.62f, 0.72f, 1.f);
	UPROPERTY(Config, EditAnywhere, Category = "Night") float NightSkyLightIntensity = 0.45f;
	UPROPERTY(Config, EditAnywhere, Category = "Night") FLinearColor NightFogColor = FLinearColor(0.08f, 0.12f, 0.24f);
	/** Cozy, readable nights: extra exposure instead of pitch black. */
	UPROPERTY(Config, EditAnywhere, Category = "Night") float NightExposureBias = 1.1f;

	// ------------------------------------------------------------ Post
	UPROPERTY(Config, EditAnywhere, Category = "Post", meta = (ClampMin = 0, ClampMax = 2)) float Saturation = 1.06f;
	UPROPERTY(Config, EditAnywhere, Category = "Post", meta = (ClampMin = 0, ClampMax = 2)) float Contrast = 1.05f;
	UPROPERTY(Config, EditAnywhere, Category = "Post", meta = (ClampMin = 0, ClampMax = 8)) float Bloom = 0.55f;
	UPROPERTY(Config, EditAnywhere, Category = "Post", meta = (ClampMin = 0, ClampMax = 1)) float Vignette = 0.25f;
	UPROPERTY(Config, EditAnywhere, Category = "Post") float ExposureBias = 0.35f;
	UPROPERTY(Config, EditAnywhere, Category = "Post") float WhiteTemperature = 6150.f;
};
