// HORIZON – Islands of Tomorrow
#include "Core/HorizonVisualSettings.h"

#include "Materials/MaterialInterface.h"

namespace
{
	FLinearColor Srgb(const TCHAR* Hex) { return FLinearColor(FColor::FromHex(Hex)); }
}

UHorizonVisualSettings::UHorizonVisualSettings()
{
	// Defaults mirror the palette in Docs/ART_DIRECTION.md; DefaultGame.ini may override.
	CloudMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst")));
	Seabed = Srgb(TEXT("D9C48E"));
	Sand = Srgb(TEXT("EED9A6"));
	Grass = Srgb(TEXT("6CA83F"));     // calmer than pure lime: ground cover adds the detail
	GrassDark = Srgb(TEXT("3F8A36"));
	Rock = Srgb(TEXT("6F6A66"));
	Foam = Srgb(TEXT("F3FBF9"));
	Shallow = Srgb(TEXT("3FD0D6"));
	MidWater = Srgb(TEXT("1FA3D3"));
	Deep = Srgb(TEXT("1E6FB8"));
	SunColor = Srgb(TEXT("FFF2DC"));
	FogColor = Srgb(TEXT("CFE9FA"));
}
