// HORIZON – Islands of Tomorrow
#include "World/HorizonIsland.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "GameFramework/GameUserSettings.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Core/HorizonGameState.h"
#include "Core/HorizonVisualSettings.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "World/HorizonVisuals.h"

namespace
{
	/** Fractal noise in [-1, 1]. Seed shifts the sample domain so different worlds differ. */
	float Fbm(int32 Seed, FVector2D P, int32 Octaves)
	{
		const FVector2D Offset(float(Seed % 9973) * 13.37f, float((Seed / 9973) % 9973) * 7.31f);
		float Sum = 0.f, Amp = 0.5f, Norm = 0.f;
		for (int32 I = 0; I < Octaves; ++I)
		{
			Sum += Amp * FMath::PerlinNoise2D(P + Offset);
			Norm += Amp;
			P *= 2.03f;
			Amp *= 0.5f;
		}
		return Sum / Norm;
	}

	enum ETerrainBand : int32 { Seabed, Sand, Grass, GrassDark, Rock, TerrainBandCount };
	enum EWaterBand : int32 { Foam, Shallow, Mid, Deep, WaterBandCount };

	/** Mesh section builder that shares vertices (smooth) or duplicates them per triangle (faceted). */
	struct FSection
	{
		TArray<FVector> Vertices;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<int32> Triangles;
		TMap<int32, int32> Remap;

		void AddShared(int32 Key, const FVector& Pos, const FVector& Normal)
		{
			if (const int32* Existing = Remap.Find(Key))
			{
				Triangles.Add(*Existing);
				return;
			}
			const int32 Index = Vertices.Add(Pos);
			Normals.Add(Normal);
			UVs.Add(FVector2D(Pos) / 400.f);
			Remap.Add(Key, Index);
			Triangles.Add(Index);
		}

		void AddFaceted(const FVector& A, const FVector& B, const FVector& C)
		{
			const FVector N = FVector::CrossProduct(C - A, B - A).GetSafeNormal();
			for (const FVector& P : {A, B, C})
			{
				Triangles.Add(Vertices.Add(P));
				Normals.Add(N);
				UVs.Add(FVector2D(P) / 400.f);
			}
		}
	};

	/** Shared grid: the terrain and water meshes use the same lattice so shorelines line up. */
	struct FGrid
	{
		static constexpr int32 Res = AHorizonIsland::GridResolution;
		static constexpr float Step = (2.f * AHorizonIsland::TerrainExtent) / float(Res - 1);

		static FVector2D At(int32 X, int32 Y) { return FVector2D(-AHorizonIsland::TerrainExtent + X * Step, -AHorizonIsland::TerrainExtent + Y * Step); }

		template <typename TFunc>
		static void ForEachTriangle(TFunc&& Func)
		{
			for (int32 Y = 0; Y < Res - 1; ++Y)
			{
				for (int32 X = 0; X < Res - 1; ++X)
				{
					const int32 I00 = Y * Res + X, I10 = I00 + 1, I01 = I00 + Res, I11 = I01 + 1;
					Func(I00, I01, I11);
					Func(I00, I11, I10);
				}
			}
		}
	};
}

AHorizonOceanVolume::AHorizonOceanVolume()
{
	bWaterVolume = true;
	FluidFriction = 0.35f;
	Priority = 10;
	SetReplicates(false);
}

AHorizonIsland::AHorizonIsland()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	Terrain = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Terrain"));
	Terrain->bUseAsyncCooking = false; // Collision must exist before pawns spawn on it.
	Terrain->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	SetRootComponent(Terrain);

	WaterSurface = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("WaterSurface"));
	WaterSurface->SetupAttachment(Terrain);
	WaterSurface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WaterSurface->SetCastShadow(false);

	Water = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Water"));
	Water->SetupAttachment(Terrain);
	Water->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Water->SetCastShadow(false);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Terrain);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetAtmosphereSunLight(true);
	Sun->SetDynamicShadowCascades(3);
	Sun->ContactShadowLength = 0.04f;   // grounds small props and grass
	Sun->LightSourceAngle = 1.2f;       // slightly softer stylized shadows

	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(Terrain);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetAtmosphereSunLight(true);
	Moon->SetAtmosphereSunLightIndex(1);
	Moon->SetDynamicShadowCascades(2);
	Moon->LightSourceAngle = 2.5f;
	Moon->SetVisibility(false);

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(Terrain);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Terrain);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Terrain);
	Fog->SetFogHeightFalloff(0.12f);

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(Terrain);

	Grading = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Grading"));
	Grading->SetupAttachment(Terrain);
	Grading->bUnbound = true;
}

float AHorizonIsland::SampleHeight(int32 InSeed, const FVector2D& P)
{
	const uint32 USeed = uint32(InSeed);

	// Main island: strongly warped coastline (bays, headlands), sand shelf, seabed.
	const float Coast = IslandRadius * (1.f + 0.42f * Fbm(InSeed, P * 0.0001f, 3) + 0.14f * Fbm(InSeed + 5, P * 0.0005f, 2));
	float Land = 1.f - FMath::SmoothStep(0.45f, 1.05f, float(P.Size()) / FMath::Max(Coast, 1.f));

	// A few small lagoon islets around the main island.
	for (uint32 K = 0; K < 3; ++K)
	{
		const float A = FMath::DegreesToRadians(float((USeed * 37u + K * 131u) % 360u));
		const float Dist = IslandRadius * (1.15f + 0.08f * float((USeed >> K) & 3u));
		const float Radius = IslandRadius * (0.16f + 0.04f * float((USeed >> (K + 2)) & 3u));
		const FVector2D C(FMath::Cos(A) * Dist, FMath::Sin(A) * Dist);
		Land = FMath::Max(Land, (1.f - FMath::SmoothStep(0.25f, 1.f, float(FVector2D::Distance(P, C)) / Radius)) * 0.86f);
	}

	// Deep sea → shallow sandy lagoon shelf (~1 m deep) → beach: the bright turquoise ring of the reference.
	const float Base = -750.f + 640.f * FMath::SmoothStep(0.f, 0.32f, Land) + 340.f * FMath::SmoothStep(0.38f, 0.8f, Land);
	const float Hills = FMath::Max(0.f, Fbm(InSeed + 17, P * 0.00042f, 4) + 0.15f) * 800.f * Land * Land;

	// Elongated cliff massif reaching the coast, terraced into stylized steps (grassy tops, faceted rock faces).
	const float Angle = FMath::DegreesToRadians(float(USeed % 360u));
	const FVector2D Delta = P - FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * IslandRadius * 0.5f;
	const float Ca = FMath::Cos(Angle + 0.9f), Sa = FMath::Sin(Angle + 0.9f);
	const float U = float(Delta.X * Ca + Delta.Y * Sa);
	const float V = float(-Delta.X * Sa + Delta.Y * Ca) * 1.7f;
	const float Warp = 1.f + 0.3f * Fbm(InSeed + 41, P * 0.0006f, 2);
	const float M = 1.f - FMath::SmoothStep(0.f, IslandRadius * 0.62f * Warp, FMath::Sqrt(U * U + V * V));
	constexpr float Terrace = 650.f;
	const float Raw = (FMath::Pow(M, 1.3f) * 3000.f * Land + 450.f * Fbm(InSeed + 53, P * 0.0012f, 2) * M) / Terrace;
	const float Massif = FMath::Max(0.f, (FMath::FloorToFloat(Raw) + FMath::SmoothStep(0.6f, 1.f, FMath::Frac(Raw))) * Terrace);

	const float Ripple = 30.f * Fbm(InSeed + 3, P * 0.0025f, 2);
	return Base + Hills + Massif + Ripple;
}

float AHorizonIsland::SampleSlopeDegrees(int32 InSeed, const FVector2D& P)
{
	constexpr float Step = 50.f;
	const float Dx = SampleHeight(InSeed, P + FVector2D(Step, 0)) - SampleHeight(InSeed, P - FVector2D(Step, 0));
	const float Dy = SampleHeight(InSeed, P + FVector2D(0, Step)) - SampleHeight(InSeed, P - FVector2D(0, Step));
	const FVector Normal = FVector(-Dx, -Dy, 2.f * Step).GetSafeNormal();
	return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(Normal.Z), -1.f, 1.f)));
}

FVector AHorizonIsland::FindSpawnPoint(int32 InSeed, int32 Index)
{
	// Walk inward along a ray (away from the cliff side) until dry, gentle ground near the coast.
	const float Angle = FMath::DegreesToRadians(float(InSeed % 360) + 180.f + 25.f * float(Index));
	const FVector2D Dir(FMath::Cos(Angle), FMath::Sin(Angle));
	FVector2D Best = FVector2D::ZeroVector;
	for (float R = IslandRadius * 1.2f; R > 0.f; R -= 100.f)
	{
		const FVector2D P = Dir * R;
		if (SampleHeight(InSeed, P) > 120.f && SampleSlopeDegrees(InSeed, P) < 20.f)
		{
			Best = Dir * FMath::Max(R - 400.f, 0.f);
			break;
		}
	}
	return FVector(Best, SampleHeight(InSeed, Best) + 120.f);
}

void AHorizonIsland::Build(int32 InSeed)
{
	Seed = InSeed;
	BuildTerrain();
	BuildWater();
	BuildGroundCover();
	BuildEnvironment();
}

void AHorizonIsland::BuildTerrain()
{
	const UHorizonVisualSettings& Look = UHorizonVisualSettings::Get();
	constexpr int32 Res = FGrid::Res;

	TArray<FVector> Pos;
	Pos.SetNumUninitialized(Res * Res);
	for (int32 Y = 0; Y < Res; ++Y)
	{
		for (int32 X = 0; X < Res; ++X)
		{
			const FVector2D P = FGrid::At(X, Y);
			Pos[Y * Res + X] = FVector(P, SampleHeight(Seed, P));
		}
	}
	Heights.SetNumUninitialized(Res * Res);
	for (int32 I = 0; I < Res * Res; ++I)
	{
		Heights[I] = float(Pos[I].Z);
	}
	auto SmoothNormal = [&](int32 Index)
	{
		const int32 X = Index % Res, Y = Index / Res;
		const FVector& L = Pos[Y * Res + FMath::Max(X - 1, 0)];
		const FVector& R = Pos[Y * Res + FMath::Min(X + 1, Res - 1)];
		const FVector& D = Pos[FMath::Max(Y - 1, 0) * Res + X];
		const FVector& U = Pos[FMath::Min(Y + 1, Res - 1) * Res + X];
		const FVector N = FVector::CrossProduct(R - L, U - D).GetSafeNormal();
		return N.Z < 0.f ? -N : N;
	};

	FSection Sections[TerrainBandCount];
	FGrid::ForEachTriangle([&](int32 A, int32 B, int32 C)
	{
		const FVector Center = (Pos[A] + Pos[B] + Pos[C]) / 3.f;
		const float Up = float(FMath::Abs(FVector::CrossProduct(Pos[B] - Pos[A], Pos[C] - Pos[A]).GetSafeNormal().Z));
		ETerrainBand Band = Grass;
		if (Center.Z < -50.f)
		{
			Band = Seabed;
		}
		else if ((Up < 0.74f && Center.Z > 60.f) || Center.Z > 2700.f)
		{
			Band = Rock;
		}
		else if (Center.Z < 120.f)
		{
			Band = Sand;
		}
		else if (Fbm(Seed + 29, FVector2D(Center) * 0.0009f, 2) > 0.08f)
		{
			Band = GrassDark;
		}

		FSection& S = Sections[Band];
		if (Band == Rock)
		{
			S.AddFaceted(Pos[A], Pos[B], Pos[C]); // low-poly cliff facets
		}
		else
		{
			for (const int32 I : {A, B, C})
			{
				S.AddShared(I, Pos[I], SmoothNormal(I));
			}
		}
	});

	const FLinearColor Colors[TerrainBandCount] = {Look.Seabed, Look.Sand, Look.Grass, Look.GrassDark, Look.Rock};
	UHorizonMaterialLibrary* Materials = UHorizonMaterialLibrary::Get(this);
	Terrain->ClearAllMeshSections();
	for (int32 Band = 0; Band < TerrainBandCount; ++Band)
	{
		FSection& S = Sections[Band];
		Terrain->CreateMeshSection(Band, S.Vertices, S.Triangles, S.Normals, S.UVs, {}, {}, /*bCreateCollision*/ true);
		Terrain->SetMaterial(Band, Materials->GetColorMaterial(Colors[Band]));
	}
}

void AHorizonIsland::BuildWater()
{
	const UHorizonVisualSettings& Look = UHorizonVisualSettings::Get();
	UHorizonMaterialLibrary* Materials = UHorizonMaterialLibrary::Get(this);
	UMaterialInstanceDynamic* DepthWater = Materials->GetWaterMaterial();

	if (UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")))
	{
		Water->SetStaticMesh(Plane);
		Water->SetWorldScale3D(FVector(TerrainExtent * 4.4f / 100.f));
		Water->SetMaterial(0, DepthWater ? static_cast<UMaterialInterface*>(DepthWater) : Materials->GetColorMaterial(Look.Deep));
	}

	// Translucent depth material: one surface everywhere; the material derives depth color and foam itself.
	if (DepthWater)
	{
		Water->SetWorldLocation(FVector(0, 0, SeaLevel));
		WaterSurface->ClearAllMeshSections();
		return;
	}

	// Opaque fallback: color the surface by the depth of the seabed below (lagoon → deep) with a foam ring.
	Water->SetWorldLocation(FVector(0, 0, SeaLevel - 3.f));
	constexpr int32 Res = FGrid::Res;
	TArray<float> Depth;
	Depth.SetNumUninitialized(Res * Res);
	for (int32 I = 0; I < Res * Res; ++I)
	{
		Depth[I] = SeaLevel - SampleHeight(Seed, FGrid::At(I % Res, I / Res));
	}

	FSection Sections[WaterBandCount];
	FGrid::ForEachTriangle([&](int32 A, int32 B, int32 C)
	{
		const float MinDepth = FMath::Min3(Depth[A], Depth[B], Depth[C]);
		if (MinDepth < -15.f && FMath::Max3(Depth[A], Depth[B], Depth[C]) < 0.f)
		{
			return; // fully under dry land
		}
		const float Avg = (Depth[A] + Depth[B] + Depth[C]) / 3.f;
		const EWaterBand Band = MinDepth < Look.Bands.X ? Foam : Avg < Look.Bands.Y ? Shallow : Avg < Look.Bands.Z ? Mid : Deep;
		for (const int32 I : {A, B, C})
		{
			const FVector2D P = FGrid::At(I % Res, I / Res);
			Sections[Band].AddShared(I, FVector(P, SeaLevel), FVector::UpVector);
		}
	});

	const FLinearColor Colors[WaterBandCount] = {Look.Foam, Look.Shallow, Look.MidWater, Look.Deep};
	WaterSurface->ClearAllMeshSections();
	for (int32 Band = 0; Band < WaterBandCount; ++Band)
	{
		FSection& S = Sections[Band];
		WaterSurface->CreateMeshSection(Band, S.Vertices, S.Triangles, S.Normals, S.UVs, {}, {}, false);
		WaterSurface->SetMaterial(Band, Materials->GetColorMaterial(Colors[Band]));
	}
}

float AHorizonIsland::MeshHeight(const FVector2D& P) const
{
	constexpr int32 Res = FGrid::Res;
	const float GX = float((P.X + TerrainExtent) / FGrid::Step);
	const float GY = float((P.Y + TerrainExtent) / FGrid::Step);
	const int32 X = FMath::Clamp(FMath::FloorToInt32(GX), 0, Res - 2);
	const int32 Y = FMath::Clamp(FMath::FloorToInt32(GY), 0, Res - 2);
	const float FX = FMath::Clamp(GX - float(X), 0.f, 1.f), FY = FMath::Clamp(GY - float(Y), 0.f, 1.f);
	const float H00 = Heights[Y * Res + X], H10 = Heights[Y * Res + X + 1];
	const float H01 = Heights[(Y + 1) * Res + X], H11 = Heights[(Y + 1) * Res + X + 1];
	// Same diagonal split as FGrid::ForEachTriangle: (00, 01, 11) and (00, 11, 10).
	return FY > FX ? H00 + FY * (H01 - H00) + FX * (H11 - H01) : H00 + FX * (H10 - H00) + FY * (H11 - H10);
}

void AHorizonIsland::BuildGroundCover()
{
	for (UHierarchicalInstancedStaticMeshComponent* Existing : GroundCover)
	{
		if (Existing)
		{
			Existing->DestroyComponent();
		}
	}
	GroundCover.Reset();
	if (Heights.IsEmpty() || GetNetMode() == NM_DedicatedServer)
	{
		return; // purely visual
	}

	// Density follows the player's foliage quality (Low → Epic).
	static constexpr float QualityScale[] = {0.15f, 0.4f, 0.75f, 1.f, 1.f};
	const UGameUserSettings* UserSettings = UGameUserSettings::GetGameUserSettings();
	const float Quality = QualityScale[FMath::Clamp(UserSettings ? UserSettings->GetFoliageQuality() : 2, 0, 4)];

	const TArray<FHorizonGroundCover>& Entries = UHorizonVisualSettings::Get().GroundCover;
	const float Range = IslandRadius * 1.5f;
	for (int32 EntryIndex = 0; EntryIndex < Entries.Num(); ++EntryIndex)
	{
		const FHorizonGroundCover& Entry = Entries[EntryIndex];
		UStaticMesh* Mesh = Entry.Mesh.LoadSynchronous();
		const float Density = Entry.Density * Quality;
		if (!Mesh || Density <= 0.f)
		{
			continue;
		}
		const float Spacing = 100.f / FMath::Sqrt(Density); // cm between instances on a jittered grid
		FRandomStream Rng(Seed * 131 + EntryIndex * 7919);
		TArray<FTransform> Instances;
		for (float Y = -Range; Y < Range; Y += Spacing)
		{
			for (float X = -Range; X < Range; X += Spacing)
			{
				const FVector2D P(X + Rng.FRandRange(0.f, Spacing), Y + Rng.FRandRange(0.f, Spacing));
				const float Height = MeshHeight(P);
				if (Height < Entry.HeightRange.X || Height > Entry.HeightRange.Y
					|| Fbm(Seed + 71 + EntryIndex, P * Entry.NoiseScale, 2) < Entry.NoiseThreshold)
				{
					continue;
				}
				const float Rise = FMath::Abs(MeshHeight(P + FVector2D(60.f, 0.f)) - Height) + FMath::Abs(MeshHeight(P + FVector2D(0.f, 60.f)) - Height);
				if (FMath::RadiansToDegrees(FMath::Atan(Rise / 60.f)) > Entry.MaxSlopeDegrees)
				{
					continue;
				}
				const float Tilt = Entry.MaxTiltDegrees;
				Instances.Emplace(FRotator(Rng.FRandRange(-Tilt, Tilt), Rng.FRandRange(0.f, 360.f), Rng.FRandRange(-Tilt, Tilt)),
					FVector(P, Height + Entry.ZOffset), FVector(Rng.FRandRange(Entry.ScaleRange.X, Entry.ScaleRange.Y)));
			}
		}

		UHierarchicalInstancedStaticMeshComponent* Cover = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Cover->SetupAttachment(Terrain);
		Cover->SetStaticMesh(Mesh);
		if (Entry.bCollision)
		{
			Cover->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		}
		else
		{
			Cover->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		Cover->SetCastShadow(Entry.bCastShadow);
		Cover->SetCullDistances(int32(Entry.CullDistance * 0.75f), int32(Entry.CullDistance));
		Cover->bAffectDistanceFieldLighting = false;
		HorizonVisuals::ApplyColors(Cover, FLinearColor::White, Entry.SlotColors);
		Cover->RegisterComponent();
		Cover->AddInstances(Instances, /*bShouldReturnIndices*/ false, /*bWorldSpace*/ true);
		GroundCover.Add(Cover);
	}
}

void AHorizonIsland::ClearGroundCover(const FBox& WorldBox)
{
	for (UHierarchicalInstancedStaticMeshComponent* Cover : GroundCover)
	{
		if (Cover)
		{
			const TArray<int32> Inside = Cover->GetInstancesOverlappingBox(WorldBox, /*bBoxInWorldSpace*/ true);
			if (!Inside.IsEmpty())
			{
				Cover->RemoveInstances(Inside);
			}
		}
	}
}

void AHorizonIsland::BuildEnvironment()
{
	const UHorizonVisualSettings& Look = UHorizonVisualSettings::Get();

	Sun->SetIntensity(Look.SunIntensity);
	Sun->SetLightColor(Look.SunColor);
	SunYawOffset = float(Seed % 60) - 30.f;
	Sun->SetWorldRotation(Look.SunRotation + FRotator(0.f, SunYawOffset, 0.f));
	Moon->SetLightColor(Look.MoonColor);
	SkyLight->SetIntensity(Look.SkyLightIntensity);
	SkyLight->RecaptureSky();

	Fog->SetFogDensity(Look.FogDensity);
	Fog->SetFogInscatteringColor(Look.FogColor);

	UMaterialInterface* CloudMaterial = Look.bVolumetricClouds ? Look.CloudMaterial.LoadSynchronous() : nullptr;
	Clouds->SetMaterial(CloudMaterial);
	Clouds->SetVisibility(CloudMaterial != nullptr);

	FPostProcessSettings& PP = Grading->Settings;
	PP.bOverride_ColorSaturation = true;
	PP.ColorSaturation = FVector4(Look.Saturation, Look.Saturation, Look.Saturation, 1.f);
	PP.bOverride_ColorContrast = true;
	PP.ColorContrast = FVector4(Look.Contrast, Look.Contrast, Look.Contrast, 1.f);
	PP.bOverride_BloomIntensity = true;
	PP.BloomIntensity = Look.Bloom;
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = Look.Vignette;
	PP.bOverride_AutoExposureBias = true;
	PP.AutoExposureBias = Look.ExposureBias;
	PP.bOverride_WhiteTemp = true;
	PP.WhiteTemp = Look.WhiteTemperature;
	PP.bOverride_MotionBlurAmount = true;
	PP.MotionBlurAmount = 0.f;

	if (GetWorld()->GetGameState<AHorizonGameState>())
	{
		UpdateDayCycle();
		GetWorldTimerManager().SetTimer(DayCycleTimer, this, &AHorizonIsland::UpdateDayCycle, 0.25f, true);
	}

	if (!Ocean)
	{
		FActorSpawnParameters Params;
		Params.Owner = this;
		Ocean = GetWorld()->SpawnActor<AHorizonOceanVolume>(Params);
		Ocean->SurfaceZ = SeaLevel;
	}
}

void AHorizonIsland::UpdateDayCycle()
{
	const AHorizonGameState* GS = GetWorld()->GetGameState<AHorizonGameState>();
	if (!GS)
	{
		return;
	}
	const UHorizonVisualSettings& Look = UHorizonVisualSettings::Get();
	const float Hours = GS->GetTimeOfDay();
	const float Daylight = GS->GetDaylight();

	// Sun rises at 6:00, peaks at noon at the art-directed elevation, sets at 18:00 (15° heading per hour).
	const float Elevation = FMath::Sin((Hours - 6.f) / 12.f * UE_PI) * FMath::Abs(Look.SunRotation.Pitch);
	const float Yaw = Look.SunRotation.Yaw + SunYawOffset + (Hours - 12.f) * 15.f;
	constexpr float Horizon = -3.f; // sun hands over to the moon slightly below the horizon

	Sun->SetVisibility(Elevation > Horizon);
	Sun->SetWorldRotation(FRotator(-Elevation, Yaw, 0.f));
	Sun->SetIntensity(Look.SunIntensity * FMath::SmoothStep(Horizon, 10.f, Elevation));
	Sun->SetLightColor(FMath::Lerp(Look.SunsetColor, Look.SunColor, FMath::SmoothStep(2.f, 30.f, Elevation)));

	Moon->SetVisibility(Elevation <= Horizon);
	Moon->SetWorldRotation(FRotator(-FMath::Max(-Elevation * 0.8f, 8.f), Yaw + 180.f, 0.f));
	Moon->SetIntensity(Look.MoonIntensity * FMath::SmoothStep(-Horizon, 12.f, -Elevation));

	SkyLight->SetIntensity(FMath::Lerp(Look.NightSkyLightIntensity, Look.SkyLightIntensity, Daylight));
	Fog->SetFogInscatteringColor(FMath::Lerp(Look.NightFogColor, Look.FogColor, Daylight));
	Grading->Settings.AutoExposureBias = FMath::Lerp(Look.NightExposureBias, Look.ExposureBias, Daylight);
}
