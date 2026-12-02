// HORIZON – Islands of Tomorrow
#pragma once

#include "GameFramework/Actor.h"
#include "GameFramework/PhysicsVolume.h"
#include "HorizonIsland.generated.h"

class UProceduralMeshComponent;
class UStaticMeshComponent;
class UDirectionalLightComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class UVolumetricCloudComponent;
class UPostProcessComponent;
class UHierarchicalInstancedStaticMeshComponent;

/** Water volume without brush. Characters use it while below SurfaceZ (see UHorizonCharacterMovementComponent). */
UCLASS(NotPlaceable)
class HORIZON_API AHorizonOceanVolume : public APhysicsVolume
{
	GENERATED_BODY()

public:
	AHorizonOceanVolume();

	UPROPERTY(EditAnywhere, Category = "Ocean")
	float SurfaceZ = 0.f;
};

/**
 * Deterministic home island in the art-direction look (Docs/ART_DIRECTION.md): terraced cliffs with
 * faceted rock, sand/grass bands, depth-colored water with a foam ring, sun, sky, clouds and grading.
 * Not replicated: every machine builds it locally from the replicated world seed, so the
 * terrain is identical for movement prediction and costs no bandwidth.
 */
UCLASS(NotPlaceable)
class HORIZON_API AHorizonIsland : public AActor
{
	GENERATED_BODY()

public:
	AHorizonIsland();

	void Build(int32 InSeed);

	/** Terrain height in cm (sea level = 0). Pure function of seed and position; used by server placement too. */
	static float SampleHeight(int32 Seed, const FVector2D& Position);

	/** Approximate slope in degrees at Position. */
	static float SampleSlopeDegrees(int32 Seed, const FVector2D& Position);

	/** Removes ground-cover instances inside WorldBox (under buildings). Local visuals only. */
	void ClearGroundCover(const FBox& WorldBox);

	/** A dry, flat beach point for player spawns. Index spreads multiple players. */
	static FVector FindSpawnPoint(int32 Seed, int32 Index);

	static constexpr float IslandRadius = 6500.f;
	static constexpr float TerrainExtent = 11500.f;
	static constexpr int32 GridResolution = 200;
	static constexpr float SeaLevel = 0.f;

private:
	void BuildTerrain();
	void BuildWater();
	void BuildGroundCover();
	void BuildEnvironment();

	/** Sun, moon, sky light, fog and exposure from the replicated time of day. Inactive without AHorizonGameState (menu). */
	void UpdateDayCycle();

	/** Height of the rendered terrain mesh (exact triangle interpolation of the grid). */
	float MeshHeight(const FVector2D& P) const;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> Terrain;

	/** Near-shore water surface, colored by depth (or one translucent material when available). */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> WaterSurface;

	/** Open ocean beyond the island grid. */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Water;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UDirectionalLightComponent> Sun;

	/** Second atmosphere light; only one of sun/moon is visible at a time, so one shadow-casting light is active. */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UDirectionalLightComponent> Moon;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkyAtmosphereComponent> Atmosphere;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UExponentialHeightFogComponent> Fog;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UVolumetricCloudComponent> Clouds;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPostProcessComponent> Grading;

	UPROPERTY(Transient)
	TObjectPtr<AHorizonOceanVolume> Ocean;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> GroundCover;

	FTimerHandle DayCycleTimer;

	/** Per-seed variation of the sun's compass heading. */
	float SunYawOffset = 0.f;

	/** Terrain grid heights (GridResolution²), kept for ground-cover placement. */
	TArray<float> Heights;

	int32 Seed = 0;
};
