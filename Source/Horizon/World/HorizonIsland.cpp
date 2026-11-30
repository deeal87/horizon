// HORIZON – Islands of Tomorrow
#include "World/HorizonIsland.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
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

	enum ETerrainBand : int32 { Seabed, Sand, Grass, Rock, BandCount };

	const FLinearColor BandColors[BandCount] = {
		FLinearColor(0.62f, 0.55f, 0.40f), // seabed
		FLinearColor(0.93f, 0.82f, 0.58f), // sand
		FLinearColor(0.33f, 0.64f, 0.30f), // grass
		FLinearColor(0.52f, 0.50f, 0.49f), // rock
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

	Water = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Water"));
	Water->SetupAttachment(Terrain);
	Water->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Water->SetCastShadow(false);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Terrain);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetAtmosphereSunLight(true);
	Sun->SetIntensity(8.f);
	Sun->SetLightColor(FLinearColor(1.f, 0.95f, 0.86f));
	Sun->SetDynamicShadowCascades(3);

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(Terrain);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Terrain);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	SkyLight->SetIntensity(1.2f);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Terrain);
	Fog->SetFogDensity(0.008f);
	Fog->SetFogHeightFalloff(0.15f);
}

float AHorizonIsland::SampleHeight(int32 InSeed, const FVector2D& P)
{
	const float Dist = P.Size();
	// Warp the coastline so the island is not a circle.
	const float Coast = IslandRadius * (1.f + 0.22f * Fbm(InSeed, P * 0.00018f, 3));
	const float D = Dist / FMath::Max(Coast, 1.f);
	const float Land = 1.f - FMath::SmoothStep(0.45f, 1.05f, D);        // 1 inland, 0 at sea
	const float Hills = FMath::Max(0.f, Fbm(InSeed + 17, P * 0.00042f, 4) + 0.15f) * 1500.f * Land * Land;
	const float Base = FMath::Lerp(-700.f, 260.f, Land);
	const float Ripple = 40.f * Fbm(InSeed + 3, P * 0.0025f, 2);
	return Base + Hills + Ripple;
}

float AHorizonIsland::SampleSlopeDegrees(int32 InSeed, const FVector2D& P)
{
	constexpr float Step = 50.f;
	const float Dx = SampleHeight(InSeed, P + FVector2D(Step, 0)) - SampleHeight(InSeed, P - FVector2D(Step, 0));
	const float Dy = SampleHeight(InSeed, P + FVector2D(0, Step)) - SampleHeight(InSeed, P - FVector2D(0, Step));
	const FVector Normal = FVector(-Dx, -Dy, 2.f * Step).GetSafeNormal();
	return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Normal.Z, -1.f, 1.f)));
}

FVector AHorizonIsland::FindSpawnPoint(int32 InSeed, int32 Index)
{
	// Walk outward along a ray until we reach dry, gentle ground near the coast.
	const float Angle = FMath::DegreesToRadians(20.f + 25.f * float(Index));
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
	BuildEnvironment();
}

void AHorizonIsland::BuildTerrain()
{
	constexpr int32 Res = 160;
	constexpr float Step = (2.f * TerrainExtent) / float(Res - 1);

	TArray<FVector> GridPos;
	GridPos.SetNumUninitialized(Res * Res);
	for (int32 Y = 0; Y < Res; ++Y)
	{
		for (int32 X = 0; X < Res; ++X)
		{
			const FVector2D P(-TerrainExtent + X * Step, -TerrainExtent + Y * Step);
			GridPos[Y * Res + X] = FVector(P, SampleHeight(Seed, P));
		}
	}

	auto GridNormal = [&](int32 X, int32 Y)
	{
		const FVector& L = GridPos[Y * Res + FMath::Max(X - 1, 0)];
		const FVector& R = GridPos[Y * Res + FMath::Min(X + 1, Res - 1)];
		const FVector& D = GridPos[FMath::Max(Y - 1, 0) * Res + X];
		const FVector& U = GridPos[FMath::Min(Y + 1, Res - 1) * Res + X];
		return FVector::CrossProduct(U - D, R - L).GetSafeNormal() * -1.f;
	};

	struct FSection
	{
		TArray<FVector> Vertices;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<int32> Triangles;
		TMap<int32, int32> Remap;
	};
	FSection Sections[BandCount];

	auto AddVertex = [&](FSection& S, int32 GridIndex)
	{
		if (const int32* Existing = S.Remap.Find(GridIndex))
		{
			return *Existing;
		}
		const int32 X = GridIndex % Res, Y = GridIndex / Res;
		const int32 New = S.Vertices.Add(GridPos[GridIndex]);
		FVector N = GridNormal(X, Y);
		S.Normals.Add(N.Z < 0.f ? -N : N);
		S.UVs.Add(FVector2D(GridPos[GridIndex]) / 400.f);
		S.Remap.Add(GridIndex, New);
		return New;
	};

	auto Classify = [](float Height, float NormalZ)
	{
		if (Height < -60.f) return Seabed;
		if (NormalZ < 0.78f && Height > 150.f) return Rock;
		if (Height < 110.f) return Sand;
		return Height > 1250.f ? Rock : Grass;
	};

	for (int32 Y = 0; Y < Res - 1; ++Y)
	{
		for (int32 X = 0; X < Res - 1; ++X)
		{
			const int32 I00 = Y * Res + X, I10 = I00 + 1, I01 = I00 + Res, I11 = I01 + 1;
			const int32 Quads[2][3] = {{I00, I01, I11}, {I00, I11, I10}};
			for (const auto& Tri : Quads)
			{
				const FVector& A = GridPos[Tri[0]];
				const FVector& B = GridPos[Tri[1]];
				const FVector& C = GridPos[Tri[2]];
				const float NormalZ = FMath::Abs(FVector::CrossProduct(B - A, C - A).GetSafeNormal().Z);
				FSection& S = Sections[Classify((A.Z + B.Z + C.Z) / 3.f, NormalZ)];
				S.Triangles.Add(AddVertex(S, Tri[0]));
				S.Triangles.Add(AddVertex(S, Tri[1]));
				S.Triangles.Add(AddVertex(S, Tri[2]));
			}
		}
	}

	UHorizonMaterialLibrary* Materials = UHorizonMaterialLibrary::Get(this);
	Terrain->ClearAllMeshSections();
	for (int32 Band = 0; Band < BandCount; ++Band)
	{
		FSection& S = Sections[Band];
		Terrain->CreateMeshSection(Band, S.Vertices, S.Triangles, S.Normals, S.UVs, {}, {}, /*bCreateCollision*/ true);
		Terrain->SetMaterial(Band, Materials->GetColorMaterial(BandColors[Band]));
	}
}

void AHorizonIsland::BuildEnvironment()
{
	if (UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")))
	{
		Water->SetStaticMesh(Plane);
		Water->SetWorldLocation(FVector(0, 0, SeaLevel));
		Water->SetWorldScale3D(FVector(TerrainExtent * 2.2f / 100.f));
		Water->SetMaterial(0, UHorizonMaterialLibrary::Get(this)->GetColorMaterial(FLinearColor(0.05f, 0.42f, 0.55f)));
	}

	Sun->SetWorldRotation(FRotator(-42.f, 35.f + float(Seed % 90), 0.f));
	SkyLight->RecaptureSky();

	if (!Ocean)
	{
		FActorSpawnParameters Params;
		Params.Owner = this;
		Ocean = GetWorld()->SpawnActor<AHorizonOceanVolume>(Params);
		Ocean->SurfaceZ = SeaLevel;
	}
}
