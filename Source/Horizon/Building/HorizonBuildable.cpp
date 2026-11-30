// HORIZON – Islands of Tomorrow
#include "Building/HorizonBuildable.h"

#include "Components/StaticMeshComponent.h"
#include "Core/HorizonGameData.h"
#include "Net/UnrealNetwork.h"
#include "SaveSystem/HorizonWorldStateSubsystem.h"
#include "World/HorizonVisuals.h"

AHorizonBuildable::AHorizonBuildable()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(true);
	NetDormancy = DORM_DormantAll;
	SetNetUpdateFrequency(5.f);
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void AHorizonBuildable::InitBuildable(const FGameplayTag& InId, const FString& InOwnerPlayerId)
{
	BuildableId = InId;
	OwnerPlayerId = InOwnerPlayerId;
	PersistentId = FGuid::NewGuid();
}

const FHorizonBuildableDef* AHorizonBuildable::GetDef() const
{
	return UHorizonGameData::Get().FindBuildable(BuildableId);
}

void AHorizonBuildable::BeginPlay()
{
	Super::BeginPlay();
	RebuildVisuals();
	if (HasAuthority())
	{
		UHorizonWorldStateSubsystem::Register(this);
	}
}

void AHorizonBuildable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AHorizonBuildable, BuildableId);
}

void AHorizonBuildable::Relocate(const FTransform& NewTransform)
{
	FlushNetDormancy();
	SetActorTransform(NewTransform, false, nullptr, ETeleportType::TeleportPhysics);
}

void AHorizonBuildable::RebuildVisuals()
{
	if (const FHorizonBuildableDef* Def = GetDef())
	{
		HorizonVisuals::BuildParts(this, Root, Def->Parts, Parts);
	}
}

AHorizonBuildPreview::AHorizonBuildPreview()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetActorEnableCollision(false);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AHorizonBuildPreview::ShowBuildable(const FHorizonBuildableDef& Def)
{
	if (ShownId == Def.Id)
	{
		return;
	}
	ShownId = Def.Id;
	ValidState = -1;
	HorizonVisuals::BuildParts(this, GetRootComponent(), Def.Parts, Parts, HorizonVisuals::ECollisionMode::None);
	for (UStaticMeshComponent* Part : Parts)
	{
		Part->SetCastShadow(false);
	}
}

void AHorizonBuildPreview::SetValid(bool bValid)
{
	if (ValidState != int8(bValid))
	{
		ValidState = int8(bValid);
		HorizonVisuals::TintParts(Parts, bValid ? FLinearColor(0.25f, 0.95f, 0.55f) : FLinearColor(1.f, 0.3f, 0.25f));
	}
}
