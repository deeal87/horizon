// HORIZON – Islands of Tomorrow
#include "Character/HorizonAppearance.h"

#include "Character/HorizonCustomizationCatalog.h"

#define LOCTEXT_NAMESPACE "HorizonAppearance"

namespace
{
	constexpr int32 NumSlots = int32(EHorizonAppearanceSlot::Count);
	constexpr int32 NumColors = int32(EHorizonColorSlot::Count);

	/** Never 0, so index math stays safe even with a broken catalog. */
	int32 OptionCount(EHorizonAppearanceSlot Slot) { return FMath::Max(1, UHorizonCustomizationCatalog::Get().GetOptionCount(Slot)); }
}

FHorizonAppearance::FHorizonAppearance()
{
	// Runs during CDO/struct construction: must not touch the (asset-backed) catalog.
	Options.Init(0, NumSlots);
	Colors.SetNum(NumColors);
	for (int32 I = 0; I < NumColors; ++I)
	{
		const TConstArrayView<FLinearColor> P = HorizonCustomizationDefaults::GetPalette(EHorizonColorSlot(I));
		Colors[I] = P[I % P.Num()];
	}
}

uint8 FHorizonAppearance::GetOption(EHorizonAppearanceSlot Slot) const
{
	return Options.IsValidIndex(int32(Slot)) ? Options[int32(Slot)] : 0;
}

void FHorizonAppearance::SetOption(EHorizonAppearanceSlot Slot, int32 Value)
{
	const int32 Count = OptionCount(Slot);
	if (Options.Num() < NumSlots)
	{
		Options.SetNumZeroed(NumSlots);
	}
	Options[int32(Slot)] = uint8(((Value % Count) + Count) % Count); // wraps for stepper UI
}

FLinearColor FHorizonAppearance::GetColor(EHorizonColorSlot Slot) const
{
	return Colors.IsValidIndex(int32(Slot)) ? Colors[int32(Slot)] : FLinearColor::White;
}

void FHorizonAppearance::SetColor(EHorizonColorSlot Slot, const FLinearColor& Value)
{
	if (Colors.Num() < NumColors)
	{
		Colors.SetNum(NumColors);
	}
	Colors[int32(Slot)] = Value;
}

void FHorizonAppearance::Sanitize()
{
	// Names travel in login URLs and UI: strip URL separators and control characters.
	FString Clean;
	for (const TCHAR C : Name)
	{
		if (C >= 32 && !FCString::Strchr(TEXT("?=#&/\\:\"<>|"), C))
		{
			Clean.AppendChar(C);
		}
	}
	Name = Clean.TrimStartAndEnd().Left(MaxNameLength);
	if (Name.IsEmpty())
	{
		Name = TEXT("Nova");
	}
	Gender = EHorizonGender(FMath::Clamp(int32(Gender), 0, int32(EHorizonGender::NonBinary)));
	BodyBuild = FMath::Clamp(BodyBuild, 0.f, 1.f);
	Height = FMath::Clamp(Height, MinHeight, MaxHeight);
	VoicePitch = FMath::Clamp(VoicePitch, 0.85f, 1.15f);

	const TArray<uint8> Old = Options; // also upgrades saves that predate newer slots
	Options.Init(0, NumSlots);
	for (int32 I = 0; I < NumSlots; ++I)
	{
		Options[I] = uint8(FMath::Clamp(Old.IsValidIndex(I) ? int32(Old[I]) : 0, 0, OptionCount(EHorizonAppearanceSlot(I)) - 1));
	}
	Colors.SetNum(NumColors);
	for (FLinearColor& C : Colors)
	{
		C = FLinearColor(FMath::Clamp(C.R, 0.f, 1.f), FMath::Clamp(C.G, 0.f, 1.f), FMath::Clamp(C.B, 0.f, 1.f), 1.f);
	}
}

FHorizonAppearance FHorizonAppearance::MakeRandom(int32 Seed)
{
	FRandomStream Rng(Seed);
	FHorizonAppearance A;
	for (int32 I = 0; I < NumSlots; ++I)
	{
		const EHorizonAppearanceSlot Slot = EHorizonAppearanceSlot(I);
		A.SetOption(Slot, Rng.RandRange(0, OptionCount(Slot) - 1));
	}
	for (int32 I = 0; I < NumColors; ++I)
	{
		const TConstArrayView<FLinearColor> P = UHorizonCustomizationCatalog::Get().GetPalette(EHorizonColorSlot(I));
		if (!P.IsEmpty())
		{
			A.Colors[I] = P[Rng.RandRange(0, P.Num() - 1)];
		}
	}
	A.BodyBuild = Rng.FRandRange(0.2f, 0.8f);
	A.Height = Rng.FRandRange(0.95f, 1.05f);
	A.VoicePitch = Rng.FRandRange(0.92f, 1.08f);
	return A;
}

bool FHorizonAppearance::operator==(const FHorizonAppearance& O) const
{
	return Name == O.Name && Gender == O.Gender && BodyBuild == O.BodyBuild && Height == O.Height && VoicePitch == O.VoicePitch
		&& Options == O.Options && Colors == O.Colors;
}

namespace HorizonAppearanceCatalog
{
	int32 GetOptionCount(EHorizonAppearanceSlot Slot) { return UHorizonCustomizationCatalog::Get().GetOptionCount(Slot); }

	FText GetOptionName(EHorizonAppearanceSlot Slot, int32 Index)
	{
		const FHorizonAppearanceOption* Option = UHorizonCustomizationCatalog::Get().GetOption(Slot, Index);
		return Option ? Option->DisplayName : FText::GetEmpty();
	}

	FText GetSlotName(EHorizonAppearanceSlot Slot) { return UHorizonCustomizationCatalog::Get().GetSlotName(Slot); }

	FText GetColorSlotName(EHorizonColorSlot Slot) { return UHorizonCustomizationCatalog::Get().GetColorSlotName(Slot); }

	FText GetGenderName(EHorizonGender Gender)
	{
		switch (Gender)
		{
		case EHorizonGender::Female: return LOCTEXT("GenderFemale", "Weiblich");
		case EHorizonGender::Male: return LOCTEXT("GenderMale", "Männlich");
		default: return LOCTEXT("GenderNonBinary", "Divers / Nicht-binär");
		}
	}

	TConstArrayView<FLinearColor> GetPalette(EHorizonColorSlot Slot) { return UHorizonCustomizationCatalog::Get().GetPalette(Slot); }
}

#undef LOCTEXT_NAMESPACE
