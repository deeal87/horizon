// HORIZON – Islands of Tomorrow
#include "World/HorizonVisuals.h"

#include "Components/MeshComponent.h"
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

UMaterialInstanceDynamic* UHorizonMaterialLibrary::GetColorMaterial(const FLinearColor& Color, EHorizonMaterialKind Kind)
{
	if (Masters.IsEmpty())
	{
		const UHorizonVisualSettings& Look = UHorizonVisualSettings::Get();
		UMaterialInterface* Surface = Look.SurfaceMaterial.LoadSynchronous();
		Surface = Surface ? Surface : LoadObject<UMaterialInterface>(nullptr, HorizonVisuals::BaseMaterialPath);
		UMaterialInterface* Foliage = Look.FoliageMaterial.LoadSynchronous();
		UMaterialInterface* Emissive = Look.EmissiveMaterial.LoadSynchronous();
		Masters = {Surface, Foliage ? Foliage : Surface, Emissive ? Emissive : Surface};
	}
	UMaterialInterface* Base = Masters[uint8(Kind)];
	const uint64 Key = (uint64(Kind) << 32) | Color.ToFColor(true).ToPackedRGBA();
	if (TObjectPtr<UMaterialInstanceDynamic>* Found = Cache.Find(Key))
	{
		return *Found;
	}
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this);
	Mid->SetVectorParameterValue(TEXT("Color"), Color);
	Cache.Add(Key, Mid);
	return Mid;
}

EHorizonMaterialKind UHorizonMaterialLibrary::KindForSlot(FName Slot)
{
	const UHorizonVisualSettings& Look = UHorizonVisualSettings::Get();
	return Look.EmissiveSlots.Contains(Slot) ? EHorizonMaterialKind::Emissive
		: Look.FoliageSlots.Contains(Slot) ? EHorizonMaterialKind::Foliage : EHorizonMaterialKind::Surface;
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
			ApplyColors(Comp, Part.Color, Part.SlotColors);
			Comp->RegisterComponent();
			InOutComponents.Add(Comp);
		}
	}

	TArray<FHorizonMeshPart> SelectParts(TConstArrayView<FHorizonMeshPart> AssetParts, TConstArrayView<FHorizonMeshPart> Fallback, int32 Variant)
	{
		// Missing assets are remembered so hundreds of nodes do not retry the same failed load.
		static TSet<FSoftObjectPath> Missing;
		TArray<FHorizonMeshPart> Chosen;
		for (const FHorizonMeshPart& Part : AssetParts)
		{
			if (Part.Variant != 0 && Part.Variant != Variant)
			{
				continue;
			}
			const FSoftObjectPath& Path = Part.Mesh.ToSoftObjectPath();
			if (Missing.Contains(Path) || !Part.Mesh.LoadSynchronous())
			{
				Missing.Add(Path);
				return TArray<FHorizonMeshPart>(Fallback.GetData(), Fallback.Num());
			}
			Chosen.Add(Part);
		}
		return Chosen.IsEmpty() ? TArray<FHorizonMeshPart>(Fallback.GetData(), Fallback.Num()) : Chosen;
	}

	void ApplyColors(UMeshComponent* Component, const FLinearColor& Default, TConstArrayView<FHorizonSlotColor> SlotColors)
	{
		UHorizonMaterialLibrary* Materials = Component ? UHorizonMaterialLibrary::Get(Component) : nullptr;
		if (!Materials)
		{
			return;
		}
		const TArray<FName> SlotNames = Component->GetMaterialSlotNames();
		for (int32 Index = 0; Index < Component->GetNumMaterials(); ++Index)
		{
			const FName Slot = SlotNames.IsValidIndex(Index) ? SlotNames[Index] : NAME_None;
			const FHorizonSlotColor* Override = SlotColors.FindByPredicate([&](const FHorizonSlotColor& C) { return C.Slot == Slot; });
			Component->SetMaterial(Index, Materials->GetColorMaterial(Override ? Override->Color : Default, UHorizonMaterialLibrary::KindForSlot(Slot)));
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
