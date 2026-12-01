// HORIZON – Islands of Tomorrow
#include "Character/HorizonCustomizationCatalog.h"

#include "Core/HorizonGameData.h"
#include "Core/HorizonLog.h"
#include "Engine/Engine.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Misc/PackageName.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "HorizonAppearance"

// ---------------------------------------------------------------- Lookup

const UHorizonCustomizationCatalog& UHorizonCustomizationCatalog::Get()
{
	if (GEngine)
	{
		if (UHorizonCustomizationSubsystem* Subsystem = GEngine->GetEngineSubsystem<UHorizonCustomizationSubsystem>())
		{
			return Subsystem->GetCatalog();
		}
	}
	// Before the engine exists (early startup, some commandlets): built-in defaults, kept alive for the process.
	static UHorizonCustomizationCatalog* Fallback = []
	{
		UHorizonCustomizationCatalog* C = NewObject<UHorizonCustomizationCatalog>(GetTransientPackage(), TEXT("HorizonDefaultCatalog_Early"));
		C->AddToRoot();
		C->ResetToPrototypeDefaults();
		return C;
	}();
	return *Fallback;
}

const UHorizonCustomizationCatalog& UHorizonCustomizationSubsystem::GetCatalog()
{
	if (!Catalog)
	{
		const TSoftObjectPtr<UHorizonCustomizationCatalog>& Ref = UHorizonGameData::Get().CustomizationCatalog;
		UHorizonCustomizationCatalog* Loaded = nullptr;
		if (!Ref.IsNull() && FPackageName::DoesPackageExist(Ref.ToSoftObjectPath().GetLongPackageName()))
		{
			Loaded = Ref.LoadSynchronous();
		}

		TArray<FText> Errors;
		if (Loaded && Loaded->Validate(Errors))
		{
			Catalog = Loaded;
		}
		else
		{
			if (Loaded)
			{
				for (const FText& E : Errors)
				{
					UE_LOG(LogHorizon, Error, TEXT("%s: %s"), *Loaded->GetPathName(), *E.ToString());
				}
			}
			UE_LOG(LogHorizon, Log, TEXT("Customization catalog %s not usable – using built-in prototype defaults."), *Ref.ToString());
			Catalog = NewObject<UHorizonCustomizationCatalog>(this, TEXT("HorizonDefaultCatalog"));
			Catalog->ResetToPrototypeDefaults();
		}
	}
	return *Catalog;
}

const FHorizonAppearanceSlotDef* UHorizonCustomizationCatalog::FindSlot(EHorizonAppearanceSlot Slot) const
{
	return Slots.FindByPredicate([Slot](const FHorizonAppearanceSlotDef& D) { return D.Slot == Slot; });
}

const FHorizonColorSlotDef* UHorizonCustomizationCatalog::FindColorSlot(EHorizonColorSlot Slot) const
{
	return ColorSlots.FindByPredicate([Slot](const FHorizonColorSlotDef& D) { return D.Slot == Slot; });
}

int32 UHorizonCustomizationCatalog::GetOptionCount(EHorizonAppearanceSlot Slot) const
{
	const FHorizonAppearanceSlotDef* Def = FindSlot(Slot);
	return Def ? Def->Options.Num() : 0;
}

const FHorizonAppearanceOption* UHorizonCustomizationCatalog::GetOption(EHorizonAppearanceSlot Slot, int32 Index) const
{
	const FHorizonAppearanceSlotDef* Def = FindSlot(Slot);
	return Def && Def->Options.IsValidIndex(Index) ? &Def->Options[Index] : nullptr;
}

FText UHorizonCustomizationCatalog::GetSlotName(EHorizonAppearanceSlot Slot) const
{
	const FHorizonAppearanceSlotDef* Def = FindSlot(Slot);
	return Def ? Def->DisplayName : FText::GetEmpty();
}

FText UHorizonCustomizationCatalog::GetColorSlotName(EHorizonColorSlot Slot) const
{
	const FHorizonColorSlotDef* Def = FindColorSlot(Slot);
	return Def ? Def->DisplayName : FText::GetEmpty();
}

TConstArrayView<FLinearColor> UHorizonCustomizationCatalog::GetPalette(EHorizonColorSlot Slot) const
{
	const FHorizonColorSlotDef* Def = FindColorSlot(Slot);
	return Def ? TConstArrayView<FLinearColor>(Def->Palette) : TConstArrayView<FLinearColor>();
}

void UHorizonCustomizationCatalog::GatherParts(const FHorizonAppearance& Appearance, TArray<FHorizonAppearancePart>& Out, bool bIncludeBase) const
{
	if (bIncludeBase)
	{
		Out.Append(BaseParts);
	}
	for (int32 I = 0; I < int32(EHorizonAppearanceSlot::Count); ++I)
	{
		const EHorizonAppearanceSlot Slot = EHorizonAppearanceSlot(I);
		if (const FHorizonAppearanceOption* Option = GetOption(Slot, Appearance.GetOption(Slot)))
		{
			Out.Append(Option->Parts);
		}
	}
}

// ---------------------------------------------------------------- Validation

bool UHorizonCustomizationCatalog::Validate(TArray<FText>& OutErrors) const
{
	const int32 Before = OutErrors.Num();
	TSet<FName> Ids;
	auto CheckParts = [&](TConstArrayView<FHorizonAppearancePart> Parts, const FString& Where)
	{
		for (int32 P = 0; P < Parts.Num(); ++P)
		{
			if (Parts[P].Mesh.IsNull())
			{
				OutErrors.Add(FText::Format(LOCTEXT("ErrMesh", "{0}: part {1} has no mesh."), FText::FromString(Where), P));
			}
		}
	};
	CheckParts(BaseParts, TEXT("BaseParts"));

	for (int32 I = 0; I < int32(EHorizonAppearanceSlot::Count); ++I)
	{
		const EHorizonAppearanceSlot Slot = EHorizonAppearanceSlot(I);
		const FString SlotName = StaticEnum<EHorizonAppearanceSlot>()->GetNameStringByValue(I);
		const int32 Defs = Slots.FilterByPredicate([Slot](const FHorizonAppearanceSlotDef& D) { return D.Slot == Slot; }).Num();
		if (Defs != 1)
		{
			OutErrors.Add(FText::Format(LOCTEXT("ErrSlotCount", "Slot {0} must be defined exactly once (found {1})."), FText::FromString(SlotName), Defs));
			continue;
		}
		const FHorizonAppearanceSlotDef& Def = *FindSlot(Slot);
		if (Def.Options.IsEmpty() || Def.Options.Num() > 256)
		{
			OutErrors.Add(FText::Format(LOCTEXT("ErrOptions", "Slot {0} needs 1–256 options (found {1})."), FText::FromString(SlotName), Def.Options.Num()));
		}
		for (const FHorizonAppearanceOption& Option : Def.Options)
		{
			bool bDuplicate = false;
			Ids.Add(Option.Id, &bDuplicate);
			if (Option.Id.IsNone() || bDuplicate)
			{
				OutErrors.Add(FText::Format(LOCTEXT("ErrId", "Slot {0}: option id '{1}' is empty or not unique."), FText::FromString(SlotName), FText::FromName(Option.Id)));
			}
			CheckParts(Option.Parts, SlotName + TEXT(".") + Option.Id.ToString());
		}
	}

	for (int32 I = 0; I < int32(EHorizonColorSlot::Count); ++I)
	{
		const EHorizonColorSlot Slot = EHorizonColorSlot(I);
		const FString SlotName = StaticEnum<EHorizonColorSlot>()->GetNameStringByValue(I);
		const int32 Defs = ColorSlots.FilterByPredicate([Slot](const FHorizonColorSlotDef& D) { return D.Slot == Slot; }).Num();
		if (Defs != 1 || FindColorSlot(Slot)->Palette.IsEmpty())
		{
			OutErrors.Add(FText::Format(LOCTEXT("ErrPalette", "Color slot {0} must be defined exactly once with a non-empty palette."), FText::FromString(SlotName)));
		}
	}
	return OutErrors.Num() == Before;
}

#if WITH_EDITOR
EDataValidationResult UHorizonCustomizationCatalog::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	TArray<FText> Errors;
	if (!Validate(Errors))
	{
		for (const FText& E : Errors)
		{
			Context.AddError(E);
		}
		return EDataValidationResult::Invalid;
	}
	return Result == EDataValidationResult::NotValidated ? EDataValidationResult::Valid : Result;
}
#endif

// ---------------------------------------------------------------- Prototype defaults (primitive proxy)

namespace
{
	using ESlot = EHorizonAppearanceSlot;
	using EColor = EHorizonColorSlot;
	using EJoint = EHorizonBodyJoint;
	using ESrc = EHorizonPartColor;

	const TCHAR* const Cube = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const Sphere = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const TCHAR* const Cylinder = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* const Cone = TEXT("/Engine/BasicShapes/Cone.Cone");

	const FLinearColor White(0.95f, 0.95f, 0.93f);
	const FLinearColor Dark(0.08f, 0.08f, 0.1f);
	const FLinearColor Gold(0.95f, 0.75f, 0.3f);
	const FLinearColor Lip(0.62f, 0.28f, 0.27f);

	FLinearColor Shade(float F) { return FLinearColor(F, F, F, 1.f); }

	/** Fluent helper so the tables below stay readable. */
	struct FPart
	{
		FHorizonAppearancePart P;

		FPart(EJoint Joint, const TCHAR* Mesh, const FVector& Location, const FVector& Size, ESrc Source, const FLinearColor& Color = FLinearColor::White)
		{
			P.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(Mesh));
			P.Joint = Joint;
			P.Location = Location;
			P.Size = Size;
			P.ColorSource = Source;
			P.Color = Color;
		}
		FPart& Rot(const FRotator& R) { P.Rotation = R; return *this; }
		FPart& Build() { P.bScaleWithBuild = true; return *this; }
		FPart& Mirror() { P.bMirrorY = true; return *this; }
		FPart& On(const TCHAR* Bone) { P.Bone = FName(Bone); return *this; }
		operator FHorizonAppearancePart() const { return P; }
	};

	FPart Fixed(EJoint Joint, const TCHAR* Mesh, const FVector& Location, const FVector& Size, const FLinearColor& Color)
	{
		return FPart(Joint, Mesh, Location, Size, ESrc::Fixed, Color);
	}

	FHorizonAppearanceOption& AddOption(FHorizonAppearanceSlotDef& Slot, const TCHAR* Id, const FText& Name, TArray<FHorizonAppearancePart> Parts = {})
	{
		FHorizonAppearanceOption& O = Slot.Options.AddDefaulted_GetRef();
		O.Id = FName(Id);
		O.DisplayName = Name;
		O.Parts = MoveTemp(Parts);
		return O;
	}

	FLinearColor Hex(const TCHAR* H) { return FLinearColor(FColor::FromHex(H)); }

	const TArray<FLinearColor>& DefaultPalette(EColor Slot)
	{
		static const TArray<FLinearColor> Table[int32(EColor::Count)] = {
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
		return Table[FMath::Clamp(int32(Slot), 0, int32(EColor::Count) - 1)];
	}
}

TConstArrayView<FLinearColor> HorizonCustomizationDefaults::GetPalette(EHorizonColorSlot Slot)
{
	return DefaultPalette(Slot);
}

void UHorizonCustomizationCatalog::ResetToPrototypeDefaults()
{
	Modify();
	BaseParts.Reset();
	Slots.Reset();
	ColorSlots.Reset();

	// Base body. Arm/leg parts are placed on both limbs.
	BaseParts = {
		FPart(EJoint::Torso, Cylinder, {0, 0, -4}, {24, 32, 14}, ESrc::Accent).Build(),    // hips / waistband
		FPart(EJoint::Torso, Cylinder, {0, 0, 49}, {10, 10, 10}, ESrc::Skin),              // neck
		FPart(EJoint::Arms, Cylinder, {0, 0, -10}, {11, 11, 22}, ESrc::Outfit).Build(),    // upper sleeve
		FPart(EJoint::Arms, Cylinder, {0, 0, -31}, {9, 9, 24}, ESrc::Skin).Build(),        // forearm
		FPart(EJoint::Arms, Sphere, {0, 0, -46}, {10, 10, 10}, ESrc::Skin),                // hand
		FPart(EJoint::Legs, Cylinder, {0, 0, -24}, {14, 14, 48}, ESrc::Accent, Shade(0.8f)).Build(),
	};

	auto NewSlot = [this](ESlot Slot, const FText& Name) -> FHorizonAppearanceSlotDef&
	{
		FHorizonAppearanceSlotDef& S = Slots.AddDefaulted_GetRef();
		S.Slot = Slot;
		S.DisplayName = Name;
		return S;
	};

	// Face shape
	{
		FHorizonAppearanceSlotDef& S = NewSlot(ESlot::FaceShape, LOCTEXT("SlotFace", "Gesichtsform"));
		auto Head = [](const FVector& Size) { return FPart(EJoint::Head, Sphere, {0, 0, 8}, Size, ESrc::Skin); };
		AddOption(S, TEXT("Face.Round"), LOCTEXT("FaceRound", "Rund"), {Head({32, 32, 32})});
		AddOption(S, TEXT("Face.Oval"), LOCTEXT("FaceOval", "Oval"), {Head({30, 30, 35})});
		AddOption(S, TEXT("Face.Square"), LOCTEXT("FaceSquare", "Kantig"), {Head({33, 33, 31})});
		AddOption(S, TEXT("Face.Heart"), LOCTEXT("FaceHeart", "Herzförmig"), {Head({31, 32, 33}), FPart(EJoint::Head, Sphere, {6, 0, -4}, {14, 16, 10}, ESrc::Skin)});
	}

	// Eyes: white, iris, brow – mirrored pairs scaled per style.
	{
		FHorizonAppearanceSlotDef& S = NewSlot(ESlot::Eyes, LOCTEXT("SlotEyes", "Augen"));
		auto Eyes = [](const FVector& Es) -> TArray<FHorizonAppearancePart>
		{
			return {
				Fixed(EJoint::Head, Sphere, {12.5f, 5.8f, 11}, FVector(5, 6.5f, 6.5f) * Es, White).Mirror(),
				FPart(EJoint::Head, Sphere, {14.8f, 5.8f, 11}, FVector(2.5f, 3.8f, 3.8f) * Es, ESrc::Eyes).Mirror(),
				FPart(EJoint::Head, Cube, {14.f, 6.f, 16.f + 2.f * float(Es.Z)}, {1.5f, 6, 1.2f}, ESrc::Hair, Shade(0.8f)).Mirror(),
			};
		};
		AddOption(S, TEXT("Eyes.Round"), LOCTEXT("EyesRound", "Rund"), Eyes({1, 1, 1}));
		AddOption(S, TEXT("Eyes.Almond"), LOCTEXT("EyesAlmond", "Mandel"), Eyes({1, 1.1f, 0.65f}));
		AddOption(S, TEXT("Eyes.Big"), LOCTEXT("EyesBig", "Groß"), Eyes({1.3f, 1.3f, 1.3f}));
		AddOption(S, TEXT("Eyes.Narrow"), LOCTEXT("EyesNarrow", "Schmal"), Eyes({1, 1.1f, 0.45f}));
	}

	// Nose
	{
		FHorizonAppearanceSlotDef& S = NewSlot(ESlot::Nose, LOCTEXT("SlotNose", "Nase"));
		const FLinearColor T = Shade(0.95f);
		AddOption(S, TEXT("Nose.Button"), LOCTEXT("NoseButton", "Stupsnase"), {FPart(EJoint::Head, Sphere, {15.5f, 0, 6}, {4.5f, 4.8f, 4.5f}, ESrc::Skin, T)});
		AddOption(S, TEXT("Nose.Straight"), LOCTEXT("NoseStraight", "Gerade"), {FPart(EJoint::Head, Cone, {15.5f, 0, 6.5f}, {4.5f, 4.5f, 7}, ESrc::Skin, T).Rot(FRotator(-90, 0, 0))});
		AddOption(S, TEXT("Nose.Wide"), LOCTEXT("NoseWide", "Breit"), {FPart(EJoint::Head, Sphere, {15, 0, 6}, {5, 8, 4.5f}, ESrc::Skin, T)});
		AddOption(S, TEXT("Nose.Small"), LOCTEXT("NoseSmall", "Klein"), {FPart(EJoint::Head, Sphere, {15.5f, 0, 6}, {3, 3.2f, 3}, ESrc::Skin, T)});
	}

	// Mouth
	{
		FHorizonAppearanceSlotDef& S = NewSlot(ESlot::Mouth, LOCTEXT("SlotMouth", "Mund"));
		auto Mouth = [](const FVector& Size) { return Fixed(EJoint::Head, Cube, {13.6f, 0, 0.5f}, Size, Lip); };
		AddOption(S, TEXT("Mouth.Soft"), LOCTEXT("MouthSoft", "Sanft"), {Mouth({2, 7, 1.4f})});
		AddOption(S, TEXT("Mouth.Wide"), LOCTEXT("MouthWide", "Breit"), {Mouth({2, 11, 1.4f})});
		AddOption(S, TEXT("Mouth.Full"), LOCTEXT("MouthFull", "Voll"), {Mouth({2.4f, 8.5f, 2.8f})});
		AddOption(S, TEXT("Mouth.Small"), LOCTEXT("MouthSmall", "Klein"), {Mouth({2, 4.5f, 1.4f})});
	}

	// Hair
	{
		FHorizonAppearanceSlotDef& S = NewSlot(ESlot::HairStyle, LOCTEXT("SlotHair", "Frisur"));
		auto Cap = [](float Thickness) { return FPart(EJoint::Head, Sphere, {-2.5f, 0, 14}, {34.5f, 34.5f, Thickness}, ESrc::Hair); };
		auto H = [](const TCHAR* Mesh, const FVector& Location, const FVector& Size) { return FPart(EJoint::Head, Mesh, Location, Size, ESrc::Hair); };
		AddOption(S, TEXT("Hair.Buzz"), LOCTEXT("HairBuzz", "Kurzschnitt"), {Cap(22)});
		AddOption(S, TEXT("Hair.Short"), LOCTEXT("HairShort", "Kurz"), {Cap(27), H(Sphere, {6, 0, 19}, {16, 26, 9})});
		AddOption(S, TEXT("Hair.Bob"), LOCTEXT("HairBob", "Bob"), {Cap(28), H(Cylinder, {-6, 0, 3}, {24, 35, 22})});
		AddOption(S, TEXT("Hair.Long"), LOCTEXT("HairLong", "Lang"), {Cap(28), H(Cube, {-11, 0, -10}, {12, 30, 46})});
		AddOption(S, TEXT("Hair.Pony"), LOCTEXT("HairPony", "Pferdeschwanz"),
			{Cap(27), H(Sphere, {-17, 0, 13}, {11, 11, 11}), H(Cylinder, {-20, 0, -2}, {7, 7, 26}).Rot(FRotator(10, 0, 0))});
		AddOption(S, TEXT("Hair.Bun"), LOCTEXT("HairBun", "Dutt"), {Cap(27), H(Sphere, {-5, 0, 29}, {15, 15, 15})});
		AddOption(S, TEXT("Hair.Mohawk"), LOCTEXT("HairMohawk", "Irokese"), {H(Cube, {-2, 0, 25}, {30, 5, 14})});
		TArray<FHorizonAppearancePart> Curls = {Cap(26)};
		for (int32 I = 0; I < 7; ++I)
		{
			const float Ang = 2.f * UE_PI * float(I) / 7.f;
			Curls.Add(H(Sphere, {-3 + 9.f * FMath::Cos(Ang), 13.f * FMath::Sin(Ang), 21}, {14, 14, 14}));
		}
		AddOption(S, TEXT("Hair.Curly"), LOCTEXT("HairCurly", "Locken"), MoveTemp(Curls));
	}

	// Outfit (torso; jacket and hoodie add long sleeves over the forearm)
	{
		FHorizonAppearanceSlotDef& S = NewSlot(ESlot::Outfit, LOCTEXT("SlotOutfit", "Kleidung"));
		const FHorizonAppearancePart LongSleeve = FPart(EJoint::Arms, Cylinder, {0, 0, -31}, {9.5f, 9.5f, 24.2f}, ESrc::Outfit).Build().On(TEXT("lowerarm"));
		AddOption(S, TEXT("Outfit.Shirt"), LOCTEXT("OutfitShirt", "Shirt"), {FPart(EJoint::Torso, Cylinder, {0, 0, 22}, {26, 36, 45}, ESrc::Outfit).Build()});
		AddOption(S, TEXT("Outfit.Hoodie"), LOCTEXT("OutfitHoodie", "Hoodie"), {
			FPart(EJoint::Torso, Cylinder, {0, 0, 22}, {28, 38, 46}, ESrc::Outfit).Build(),
			FPart(EJoint::Torso, Sphere, {-13, 0, 47}, {18, 28, 18}, ESrc::Outfit),
			FPart(EJoint::Torso, Cube, {13, 0, 12}, {6, 20, 10}, ESrc::Outfit, Shade(0.85f)).Build(),
			LongSleeve});
		AddOption(S, TEXT("Outfit.Jacket"), LOCTEXT("OutfitJacket", "Forscherjacke"), {
			FPart(EJoint::Torso, Cube, {0, 0, 22}, {26, 36, 45}, ESrc::Outfit).Build(),
			FPart(EJoint::Torso, Cube, {13, 0, 22}, {2, 3, 44}, ESrc::Accent).Build(),
			FPart(EJoint::Torso, Cube, {0, 0, 45}, {24, 30, 5}, ESrc::Accent).Build(),
			LongSleeve});
		AddOption(S, TEXT("Outfit.Tunic"), LOCTEXT("OutfitTunic", "Tunika"), {
			FPart(EJoint::Torso, Cone, {0, 0, 16}, {40, 44, 58}, ESrc::Outfit).Build(),
			FPart(EJoint::Torso, Cylinder, {0, 0, 6}, {29, 33, 5}, ESrc::Accent).Build()});
	}

	// Shoes (both legs)
	{
		FHorizonAppearanceSlotDef& S = NewSlot(ESlot::Shoes, LOCTEXT("SlotShoes", "Schuhe"));
		AddOption(S, TEXT("Shoes.Sneaker"), LOCTEXT("ShoesSneaker", "Sneaker"), {
			FPart(EJoint::Legs, Cube, {4, 0, -52}, {24, 13, 8}, ESrc::Accent).On(TEXT("foot")),
			Fixed(EJoint::Legs, Cube, {4, 0, -56.5f}, {25, 14, 2.5f}, White).On(TEXT("foot"))});
		AddOption(S, TEXT("Shoes.Boots"), LOCTEXT("ShoesBoots", "Stiefel"), {
			Fixed(EJoint::Legs, Cylinder, {0, 0, -46}, {15, 15, 16}, FLinearColor(0.35f, 0.22f, 0.13f)).Build().On(TEXT("foot")),
			Fixed(EJoint::Legs, Cube, {5, 0, -54}, {24, 14, 6}, FLinearColor(0.3f, 0.18f, 0.1f)).On(TEXT("foot"))});
		AddOption(S, TEXT("Shoes.Sandals"), LOCTEXT("ShoesSandals", "Sandalen"), {
			FPart(EJoint::Legs, Cube, {4, 0, -53}, {22, 11, 6}, ESrc::Skin).On(TEXT("foot")),
			Fixed(EJoint::Legs, Cube, {4, 0, -56.5f}, {24, 12, 2}, FLinearColor(0.45f, 0.3f, 0.18f)).On(TEXT("foot"))});
	}

	// Accessory
	{
		FHorizonAppearanceSlotDef& S = NewSlot(ESlot::Accessory, LOCTEXT("SlotAccessory", "Accessoire"));
		AddOption(S, TEXT("Acc.None"), LOCTEXT("AccNone", "Keins"));
		AddOption(S, TEXT("Acc.Glasses"), LOCTEXT("AccGlasses", "Brille"), {
			Fixed(EJoint::Head, Cylinder, {16.5f, 5.8f, 11}, {9, 9, 1}, Dark).Rot(FRotator(90, 0, 0)).Mirror(),
			Fixed(EJoint::Head, Cube, {16.8f, 0, 11.5f}, {1, 3, 1}, Dark)});
		AddOption(S, TEXT("Acc.SunHat"), LOCTEXT("AccHat", "Sonnenhut"), {
			FPart(EJoint::Head, Cylinder, {0, 0, 22}, {56, 56, 2}, ESrc::Accent),
			FPart(EJoint::Head, Cylinder, {0, 0, 28}, {30, 30, 12}, ESrc::Accent)});
		AddOption(S, TEXT("Acc.Scarf"), LOCTEXT("AccScarf", "Schal"), {
			FPart(EJoint::Torso, Cylinder, {0, 0, 48}, {20, 22, 8}, ESrc::Accent),
			FPart(EJoint::Torso, Cube, {9, 6, 36}, {3, 7, 20}, ESrc::Accent)});
		AddOption(S, TEXT("Acc.Earrings"), LOCTEXT("AccEarrings", "Ohrringe"), {Fixed(EJoint::Head, Sphere, {0, 16, 2}, {3, 3, 3}, Gold).Mirror()});
		AddOption(S, TEXT("Acc.Headband"), LOCTEXT("AccHeadband", "Stirnband"), {FPart(EJoint::Head, Cylinder, {-1, 0, 16}, {35, 35, 3.5f}, ESrc::Accent)});
	}

	// Voice (audio only)
	{
		FHorizonAppearanceSlotDef& S = NewSlot(ESlot::Voice, LOCTEXT("SlotVoice", "Stimme"));
		AddOption(S, TEXT("Voice.Soft"), LOCTEXT("VoiceSoft", "Sanft"));
		AddOption(S, TEXT("Voice.Warm"), LOCTEXT("VoiceWarm", "Warm"));
		AddOption(S, TEXT("Voice.Bright"), LOCTEXT("VoiceBright", "Hell"));
		AddOption(S, TEXT("Voice.Deep"), LOCTEXT("VoiceDeep", "Tief"));
	}

	// Skeletal body from Tools/Unreal/import_character.py. Missing assets → primitive proxy body.
	Body = FHorizonBodyDef();
	Body.Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Horizon/Characters/Body/SK_HorizonBody.SK_HorizonBody")));
	Body.Idle = TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(TEXT("/Game/Horizon/Characters/Body/SK_HorizonBodyArmature_Idle.SK_HorizonBodyArmature_Idle")));
	Body.Walk = TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(TEXT("/Game/Horizon/Characters/Body/SK_HorizonBodyArmature_Walk.SK_HorizonBodyArmature_Walk")));
	Body.Run = TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(TEXT("/Game/Horizon/Characters/Body/SK_HorizonBodyArmature_Run.SK_HorizonBodyArmature_Run")));
	Body.Materials = {
		{TEXT("Skin"), ESrc::Skin, FLinearColor::White},
		{TEXT("Outfit"), ESrc::Outfit, FLinearColor::White},
		{TEXT("Accent"), ESrc::Accent, FLinearColor::White},
		{TEXT("Legs"), ESrc::Accent, Shade(0.8f)},
	};

	const TPair<EColor, FText> ColorNames[] = {
		{EColor::Skin, LOCTEXT("ColorSkin", "Hautton")},
		{EColor::Hair, LOCTEXT("ColorHair", "Haarfarbe")},
		{EColor::Eyes, LOCTEXT("ColorEyes", "Augenfarbe")},
		{EColor::Outfit, LOCTEXT("ColorOutfit", "Kleidungsfarbe")},
		{EColor::Accent, LOCTEXT("ColorAccent", "Akzentfarbe")},
	};
	for (const auto& [Slot, Name] : ColorNames)
	{
		FHorizonColorSlotDef& C = ColorSlots.AddDefaulted_GetRef();
		C.Slot = Slot;
		C.DisplayName = Name;
		C.Palette = DefaultPalette(Slot);
	}
}

#undef LOCTEXT_NAMESPACE
