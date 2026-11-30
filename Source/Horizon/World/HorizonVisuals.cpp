// HORIZON – Islands of Tomorrow
#include "World/HorizonVisuals.h"

#include "Components/StaticMeshComponent.h"
#include "Core/HorizonVisualSettings.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

UHorizonMaterialLibrary* UHorizonMaterialLibrary::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UHorizonMaterialLibrary>() : nullptr;
}

UMaterialInstanceDynamic* UHorizonMaterialLibrary::GetColorMaterial(const FLinearColor& Color)
{
	const uint32 Key = Color.ToFColor(true).ToPackedRGBA();
	if (TObjectPtr<UMaterialInstanceDynamic>* Found = Cache.Find(Key))
	{
		return *Found;
	}
	if (!BaseMaterial)
	{
		BaseMaterial = UHorizonVisualSettings::Get().SurfaceMaterial.LoadSynchronous();
	}
	if (!BaseMaterial)
	{
		BaseMaterial = LoadObject<UMaterialInterface>(nullptr, HorizonVisuals::BaseMaterialPath);
	}
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	Mid->SetVectorParameterValue(TEXT("Color"), Color);
	Cache.Add(Key, Mid);
	return Mid;
}

UMaterialInstanceDynamic* UHorizonMaterialLibrary::GetWaterMaterial()
{
	if (!bWaterResolved)
	{
		bWaterResolved = true;
		const UHorizonVisualSettings& Look = UHorizonVisualSettings::Get();
		if (UMaterialInterface* Base = Look.WaterMaterial.LoadSynchronous())
		{
			Water = UMaterialInstanceDynamic::Create(Base, this);
			Water->SetVectorParameterValue(TEXT("ShallowColor"), Look.Shallow);
			Water->SetVectorParameterValue(TEXT("DeepColor"), Look.Deep);
			Water->SetVectorParameterValue(TEXT("FoamColor"), Look.Foam);
		}
	}
	return Water;
}

namespace HorizonVisuals
{
	void BuildParts(AActor* Owner, USceneComponent* Parent, TConstArrayView<FHorizonMeshPart> Parts,
		TArray<TObjectPtr<UStaticMeshComponent>>& InOutComponents, ECollisionMode Collision)
	{
		DestroyParts(InOutComponents);
		UHorizonMaterialLibrary* Materials = UHorizonMaterialLibrary::Get(Owner);
		for (const FHorizonMeshPart& Part : Parts)
		{
			UStaticMesh* Mesh = Part.Mesh.LoadSynchronous();
			if (!Mesh)
			{
				continue;
			}
			UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Owner);
			Comp->SetStaticMesh(Mesh);
			Comp->SetupAttachment(Parent);
			Comp->SetRelativeTransform(FTransform(Part.Rotation, Part.Location, Part.Scale));
			const bool bCollide = Collision == ECollisionMode::FromPart && Part.bCollision;
			Comp->SetCollisionProfileName(bCollide ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
			Comp->SetCanEverAffectNavigation(bCollide);
			Comp->SetGenerateOverlapEvents(false);
			if (Materials)
			{
				Comp->SetMaterial(0, Materials->GetColorMaterial(Part.Color));
			}
			Comp->RegisterComponent();
			InOutComponents.Add(Comp);
		}
	}

	void DestroyParts(TArray<TObjectPtr<UStaticMeshComponent>>& InOutComponents)
	{
		for (UStaticMeshComponent* Comp : InOutComponents)
		{
			if (Comp)
			{
				Comp->DestroyComponent();
			}
		}
		InOutComponents.Reset();
	}

	void TintParts(TConstArrayView<TObjectPtr<UStaticMeshComponent>> Components, const FLinearColor& Color)
	{
		UMaterialInstanceDynamic* Mid = nullptr;
		for (UStaticMeshComponent* Comp : Components)
		{
			if (!Comp)
			{
				continue;
			}
			Mid = Mid ? Mid : UHorizonMaterialLibrary::Get(Comp)->GetColorMaterial(Color);
			for (int32 I = 0; I < Comp->GetNumMaterials(); ++I)
			{
				Comp->SetMaterial(I, Mid);
			}
		}
	}
}
