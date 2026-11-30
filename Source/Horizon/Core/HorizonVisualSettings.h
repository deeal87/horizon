// HORIZON – Islands of Tomorrow
#pragma once

#include "Engine/DeveloperSettings.h"
#include "HorizonVisualSettings.generated.h"

class UMaterialInterface;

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

	// ------------------------------------------------------------ Post
	UPROPERTY(Config, EditAnywhere, Category = "Post", meta = (ClampMin = 0, ClampMax = 2)) float Saturation = 1.14f;
	UPROPERTY(Config, EditAnywhere, Category = "Post", meta = (ClampMin = 0, ClampMax = 2)) float Contrast = 1.05f;
	UPROPERTY(Config, EditAnywhere, Category = "Post", meta = (ClampMin = 0, ClampMax = 8)) float Bloom = 0.55f;
	UPROPERTY(Config, EditAnywhere, Category = "Post", meta = (ClampMin = 0, ClampMax = 1)) float Vignette = 0.25f;
	UPROPERTY(Config, EditAnywhere, Category = "Post") float ExposureBias = 0.35f;
	UPROPERTY(Config, EditAnywhere, Category = "Post") float WhiteTemperature = 6150.f;
};
