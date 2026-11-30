// HORIZON – Islands of Tomorrow
#include "Character/HorizonAppearance.h"

#define LOCTEXT_NAMESPACE "HorizonAppearance"

namespace
{
	constexpr int32 NumSlots = int32(EHorizonAppearanceSlot::Count);
	constexpr int32 NumColors = int32(EHorizonColorSlot::Count);

	const TArray<FText>& OptionNames(EHorizonAppearanceSlot Slot)
	{
		static const TArray<FText> Table[NumSlots] = {
			/* FaceShape */ {LOCTEXT("FaceRound", "Rund"), LOCTEXT("FaceOval", "Oval"), LOCTEXT("FaceSquare", "Kantig"), LOCTEXT("FaceHeart", "Herzförmig")},
			/* Eyes      */ {LOCTEXT("EyesRound", "Rund"), LOCTEXT("EyesAlmond", "Mandel"), LOCTEXT("EyesBig", "Groß"), LOCTEXT("EyesNarrow", "Schmal")},
			/* Nose      */ {LOCTEXT("NoseButton", "Stupsnase"), LOCTEXT("NoseStraight", "Gerade"), LOCTEXT("NoseWide", "Breit"), LOCTEXT("NoseSmall", "Klein")},
			/* Mouth     */ {LOCTEXT("MouthSoft", "Sanft"), LOCTEXT("MouthWide", "Breit"), LOCTEXT("MouthFull", "Voll"), LOCTEXT("MouthSmall", "Klein")},
			/* HairStyle */ {LOCTEXT("HairBuzz", "Kurzschnitt"), LOCTEXT("HairShort", "Kurz"), LOCTEXT("HairBob", "Bob"), LOCTEXT("HairLong", "Lang"),
			                 LOCTEXT("HairPony", "Pferdeschwanz"), LOCTEXT("HairBun", "Dutt"), LOCTEXT("HairMohawk", "Irokese"), LOCTEXT("HairCurly", "Locken")},
			/* Outfit    */ {LOCTEXT("OutfitShirt", "Shirt"), LOCTEXT("OutfitHoodie", "Hoodie"), LOCTEXT("OutfitJacket", "Forscherjacke"), LOCTEXT("OutfitTunic", "Tunika")},
			/* Shoes     */ {LOCTEXT("ShoesSneaker", "Sneaker"), LOCTEXT("ShoesBoots", "Stiefel"), LOCTEXT("ShoesSandals", "Sandalen")},
			/* Accessory */ {LOCTEXT("AccNone", "Keins"), LOCTEXT("AccGlasses", "Brille"), LOCTEXT("AccHat", "Sonnenhut"), LOCTEXT("AccScarf", "Schal"),
			                 LOCTEXT("AccEarrings", "Ohrringe"), LOCTEXT("AccHeadband", "Stirnband")},
			/* Voice     */ {LOCTEXT("VoiceSoft", "Sanft"), LOCTEXT("VoiceWarm", "Warm"), LOCTEXT("VoiceBright", "Hell"), LOCTEXT("VoiceDeep", "Tief")},
		};
		return Table[FMath::Clamp(int32(Slot), 0, NumSlots - 1)];
	}

	const TArray<FLinearColor>& Palette(EHorizonColorSlot Slot)
	{
		auto Hex = [](const TCHAR* H) { return FLinearColor(FColor::FromHex(H)); };
		static const TArray<FLinearColor> Table[NumColors] = {
			/* Skin   */ {Hex(TEXT("FFE3CF")), Hex(TEXT("F6CBA8")), Hex(TEXT("E8B48E")), Hex(TEXT("D49A6A")), Hex(TEXT("B97D52")),
			              Hex(TEXT("9C6440")), Hex(TEXT("7E4C2E")), Hex(TEXT("5E3820")), Hex(TEXT("472815")), Hex(TEXT("33200F"))},
			/* Hair   */ {Hex(TEXT("1E1A18")), Hex(TEXT("3B2A20")), Hex(TEXT("6B4430")), Hex(TEXT("A8693E")), Hex(TEXT("D9A35B")), Hex(TEXT("F0D79A")),
			              Hex(TEXT("B8B8B8")), Hex(TEXT("F2F2F2")), Hex(TEXT("C2413A")), Hex(TEXT("3FA7A0")), Hex(TEXT("7B5CD6")), Hex(TEXT("F07FB0"))},
			/* Eyes   */ {Hex(TEXT("3B2A1E")), Hex(TEXT("6B4A2B")), Hex(TEXT("4F7A3A")), Hex(TEXT("3E7FB8")), Hex(TEXT("7D8C99")), Hex(TEXT("B8862E")),
			              Hex(TEXT("2CB3A8")), Hex(TEXT("8E5AC8"))},
			/* Outfit */ {Hex(TEXT("2FB5AE")), Hex(TEXT("F26B5B")), Hex(TEXT("F2C14E")), Hex(TEXT("6C5CE7")), Hex(TEXT("3D8BD9")), Hex(TEXT("5DBB63")),
			              Hex(TEXT("F4F1EA")), Hex(TEXT("2D3142")), Hex(TEXT("E86FA0")), Hex(TEXT("A0522D")), Hex(TEXT("FF9F43")), Hex(TEXT("8395A7"))},
			/* Accent */ {Hex(TEXT("2D3142")), Hex(TEXT("4A4E69")), Hex(TEXT("6D4C41")), Hex(TEXT("F4F1EA")), Hex(TEXT("1B6CA8")), Hex(TEXT("2E7D32")),
			              Hex(TEXT("C0392B")), Hex(TEXT("F2C14E")), Hex(TEXT("8E44AD")), Hex(TEXT("D35400"))},
		};
		return Table[FMath::Clamp(int32(Slot), 0, NumColors - 1)];
	}
}

FHorizonAppearance::FHorizonAppearance()
{
	Options.Init(0, NumSlots);
	Colors.SetNum(NumColors);
	for (int32 I = 0; I < NumColors; ++I)
	{
		Colors[I] = Palette(EHorizonColorSlot(I))[I % 3];
	}
}

uint8 FHorizonAppearance::GetOption(EHorizonAppearanceSlot Slot) const
{
	return Options.IsValidIndex(int32(Slot)) ? Options[int32(Slot)] : 0;
}

void FHorizonAppearance::SetOption(EHorizonAppearanceSlot Slot, int32 Value)
{
	const int32 Count = HorizonAppearanceCatalog::GetOptionCount(Slot);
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
		Options[I] = uint8(FMath::Clamp(Old.IsValidIndex(I) ? int32(Old[I]) : 0, 0, HorizonAppearanceCatalog::GetOptionCount(EHorizonAppearanceSlot(I)) - 1));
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
		A.SetOption(Slot, Rng.RandRange(0, HorizonAppearanceCatalog::GetOptionCount(Slot) - 1));
	}
	for (int32 I = 0; I < NumColors; ++I)
	{
		const auto& P = Palette(EHorizonColorSlot(I));
		A.Colors[I] = P[Rng.RandRange(0, P.Num() - 1)];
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
	int32 GetOptionCount(EHorizonAppearanceSlot Slot) { return OptionNames(Slot).Num(); }

	FText GetOptionName(EHorizonAppearanceSlot Slot, int32 Index)
	{
		const TArray<FText>& Names = OptionNames(Slot);
		return Names.IsValidIndex(Index) ? Names[Index] : FText::GetEmpty();
	}

	FText GetSlotName(EHorizonAppearanceSlot Slot)
	{
		switch (Slot)
		{
		case EHorizonAppearanceSlot::FaceShape: return LOCTEXT("SlotFace", "Gesichtsform");
		case EHorizonAppearanceSlot::Eyes: return LOCTEXT("SlotEyes", "Augen");
		case EHorizonAppearanceSlot::Nose: return LOCTEXT("SlotNose", "Nase");
		case EHorizonAppearanceSlot::Mouth: return LOCTEXT("SlotMouth", "Mund");
		case EHorizonAppearanceSlot::HairStyle: return LOCTEXT("SlotHair", "Frisur");
		case EHorizonAppearanceSlot::Outfit: return LOCTEXT("SlotOutfit", "Kleidung");
		case EHorizonAppearanceSlot::Shoes: return LOCTEXT("SlotShoes", "Schuhe");
		case EHorizonAppearanceSlot::Accessory: return LOCTEXT("SlotAccessory", "Accessoire");
		case EHorizonAppearanceSlot::Voice: return LOCTEXT("SlotVoice", "Stimme");
		default: return FText::GetEmpty();
		}
	}

	FText GetColorSlotName(EHorizonColorSlot Slot)
	{
		switch (Slot)
		{
		case EHorizonColorSlot::Skin: return LOCTEXT("ColorSkin", "Hautton");
		case EHorizonColorSlot::Hair: return LOCTEXT("ColorHair", "Haarfarbe");
		case EHorizonColorSlot::Eyes: return LOCTEXT("ColorEyes", "Augenfarbe");
		case EHorizonColorSlot::Outfit: return LOCTEXT("ColorOutfit", "Kleidungsfarbe");
		case EHorizonColorSlot::Accent: return LOCTEXT("ColorAccent", "Akzentfarbe");
		default: return FText::GetEmpty();
		}
	}

	FText GetGenderName(EHorizonGender Gender)
	{
		switch (Gender)
		{
		case EHorizonGender::Female: return LOCTEXT("GenderFemale", "Weiblich");
		case EHorizonGender::Male: return LOCTEXT("GenderMale", "Männlich");
		default: return LOCTEXT("GenderNonBinary", "Divers / Nicht-binär");
		}
	}

	TConstArrayView<FLinearColor> GetPalette(EHorizonColorSlot Slot) { return Palette(Slot); }
}

#undef LOCTEXT_NAMESPACE
