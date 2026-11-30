// HORIZON – Islands of Tomorrow
#include "Menu/HorizonMenuStage.h"

#include "Camera/CameraComponent.h"
#include "Character/HorizonAppearanceComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "World/HorizonVisuals.h"

namespace
{
	const FVector WideCamera(-520.f, 180.f, 80.f);
	const FVector CloseCamera(-260.f, 70.f, 40.f);
}

AHorizonMenuStage::AHorizonMenuStage()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Turntable = CreateDefaultSubobject<USceneComponent>(TEXT("Turntable"));
	Turntable->SetupAttachment(GetRootComponent());
	Turntable->SetRelativeLocation(FVector(0.f, 0.f, 88.f));

	Preview = CreateDefaultSubobject<UHorizonAppearanceComponent>(TEXT("Preview"));
	Preview->SetupAttachment(Turntable);

	Pedestal = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pedestal"));
	Pedestal->SetupAttachment(GetRootComponent());
	Pedestal->SetRelativeLocation(FVector(0.f, 0.f, -6.f));
	Pedestal->SetRelativeScale3D(FVector(2.4f, 2.4f, 0.12f));
	Pedestal->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetRootComponent());
	Camera->SetRelativeLocation(WideCamera);
	Camera->SetFieldOfView(45.f);
	CameraTarget = WideCamera;
}

AHorizonMenuStage* AHorizonMenuStage::Find(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AHorizonMenuStage> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void AHorizonMenuStage::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* PedestalMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
	{
		Pedestal->SetStaticMesh(PedestalMesh);
		Pedestal->SetMaterial(0, UHorizonMaterialLibrary::Get(this)->GetColorMaterial(FLinearColor(0.93f, 0.82f, 0.58f)));
	}
}

void AHorizonMenuStage::PreviewAppearance(const FHorizonAppearance& Appearance)
{
	Preview->ApplyAppearance(Appearance);
}

void AHorizonMenuStage::SetCloseUp(bool bInCloseUp)
{
	bCloseUp = bInCloseUp;
	CameraTarget = bCloseUp ? CloseCamera : WideCamera;
}

void AHorizonMenuStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Alpha = FMath::Clamp(DeltaSeconds * 4.f, 0.f, 1.f);
	Camera->SetRelativeLocation(FMath::Lerp(Camera->GetRelativeLocation(), CameraTarget, Alpha));
	const FVector LookAt(0.f, bCloseUp ? -60.f : -150.f, bCloseUp ? 110.f : 90.f);
	Camera->SetRelativeRotation((LookAt - Camera->GetRelativeLocation()).Rotation());
	const float AutoSpin = bCloseUp ? 0.f : 14.f * DeltaSeconds;
	TurnOffset += AutoSpin;
	Turntable->SetRelativeRotation(FRotator(0.f, 200.f + TurnOffset, 0.f));
}
