// HORIZON – Islands of Tomorrow · Character creator
#include "Character/HorizonAppearance.h"
#include "Menu/HorizonMenuStage.h"
#include "SaveSystem/HorizonSaveGames.h"
#include "SaveSystem/HorizonSaveSubsystem.h"
#include "UI/HorizonScreens.h"
#include "UI/HorizonStyle.h"
#include "UI/HorizonUISubsystem.h"
#include "UI/SHorizonScreen.h"
#include "Widgets/SBoxPanel.h"

#define LOCTEXT_NAMESPACE "HorizonCreator"

using namespace HorizonUI;

namespace
{
	class SCharacterCreator final : public SHorizonScreen
	{
	public:
		SLATE_BEGIN_ARGS(SCharacterCreator) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, UHorizonUISubsystem* InUI)
		{
			SHorizonScreen::Construct(SHorizonScreen::FArguments(), InUI);
			Saves = UI->GetGameInstance()->GetSubsystem<UHorizonSaveSubsystem>();
			Working = Saves->GetActiveProfile().Appearance;
			if (AHorizonMenuStage* Stage = Stage_())
			{
				Stage->SetCloseUp(true);
			}
			Rebuild();
		}

		virtual bool OnBack() override
		{
			Leave(false);
			return true;
		}

	private:
		AHorizonMenuStage* Stage_() const { return AHorizonMenuStage::Find(UI->GetPlayerController()); }

		void Changed()
		{
			Working.Sanitize();
			if (AHorizonMenuStage* Stage = Stage_())
			{
				Stage->PreviewAppearance(Working);
			}
		}

		void Leave(bool bSave)
		{
			if (bSave)
			{
				Saves->GetActiveProfile().Appearance = Working;
				FText Error;
				if (!Saves->SaveActiveProfile(Error))
				{
					UI->ShowMessage(LOCTEXT("SaveFailed", "Speichern fehlgeschlagen"), Error);
					return;
				}
				UI->ShowToast(LOCTEXT("Saved", "Charakter gespeichert"));
			}
			if (AHorizonMenuStage* Stage = Stage_())
			{
				Stage->SetCloseUp(false);
				Stage->PreviewAppearance(Saves->GetActiveProfile().Appearance);
			}
			UI->PopScreen();
		}

		/** Switch to another stored character or create a new one. */
		void CycleProfile(int32 Direction)
		{
			const TArray<FHorizonProfileInfo> Profiles = Saves->ListProfiles();
			if (Profiles.Num() < 2)
			{
				return;
			}
			const FGuid Current = Saves->GetActiveProfile().ProfileId;
			const int32 Index = FMath::Max(0, Profiles.IndexOfByPredicate([&](const FHorizonProfileInfo& P) { return P.ProfileId == Current; }));
			FText Error;
			Saves->SelectProfile(Profiles[(Index + Direction + Profiles.Num()) % Profiles.Num()].ProfileId, Error);
			Working = Saves->GetActiveProfile().Appearance;
			Changed();
			Rebuild();
		}

		TSharedRef<SWidget> OptionStepper(EHorizonAppearanceSlot Slot)
		{
			return Stepper(HorizonAppearanceCatalog::GetSlotName(Slot),
				TAttribute<FText>::CreateLambda([this, Slot] { return HorizonAppearanceCatalog::GetOptionName(Slot, Working.GetOption(Slot)); }),
				FSimpleDelegate::CreateLambda([this, Slot] { Working.SetOption(Slot, Working.GetOption(Slot) - 1); Changed(); }),
				FSimpleDelegate::CreateLambda([this, Slot] { Working.SetOption(Slot, Working.GetOption(Slot) + 1); Changed(); }));
		}

		TSharedRef<SWidget> ColorRow(EHorizonColorSlot Slot)
		{
			return Swatches(HorizonAppearanceCatalog::GetColorSlotName(Slot), HorizonAppearanceCatalog::GetPalette(Slot),
				[this, Slot] { return Working.GetColor(Slot); },
				[this, Slot](const FLinearColor& C) { Working.SetColor(Slot, C); Changed(); });
		}

		void Rebuild()
		{
			using ESlot = EHorizonAppearanceSlot;
			using EColor = EHorizonColorSlot;
			const TSharedRef<SVerticalBox> Body = Stack();
			auto Add = [&](const TSharedRef<SWidget>& W, float Gap = 10.f) { AddToStack(Body, W, Gap); };

			Add(Stepper(LOCTEXT("Profile", "Gespeicherter Charakter"),
				TAttribute<FText>::CreateLambda([this] { return FText::FromString(Saves->GetActiveProfile().Appearance.Name); }),
				FSimpleDelegate::CreateLambda([this] { CycleProfile(-1); }),
				FSimpleDelegate::CreateLambda([this] { CycleProfile(+1); })));

			Add(Section(LOCTEXT("Identity", "IDENTITÄT")), 18.f);
			Add(TextField(LOCTEXT("NameHint", "Name"), TAttribute<FText>::CreateLambda([this] { return FText::FromString(Working.Name); }),
				[this](const FText& T) { Working.Name = T.ToString(); }, FHorizonAppearance::MaxNameLength));
			Add(Stepper(LOCTEXT("Gender", "Geschlecht"),
				TAttribute<FText>::CreateLambda([this] { return HorizonAppearanceCatalog::GetGenderName(Working.Gender); }),
				FSimpleDelegate::CreateLambda([this] { Working.Gender = EHorizonGender((int32(Working.Gender) + 2) % 3); }),
				FSimpleDelegate::CreateLambda([this] { Working.Gender = EHorizonGender((int32(Working.Gender) + 1) % 3); })));
			Add(Label(LOCTEXT("GenderNote", "Nur für Anrede und Texte – keine Auswirkung auf Aussehen oder Spielwerte."), 13, true));
			Add(OptionStepper(ESlot::Voice));
			Add(Slider(LOCTEXT("Pitch", "Stimmlage"), TAttribute<float>::CreateLambda([this] { return Working.VoicePitch; }),
				[this](float V) { Working.VoicePitch = V; }, 0.85f, 1.15f));

			Add(Section(LOCTEXT("Body", "KÖRPER")), 18.f);
			Add(Slider(LOCTEXT("Height", "Größe"), TAttribute<float>::CreateLambda([this] { return Working.Height; }),
				[this](float V) { Working.Height = V; Changed(); }, FHorizonAppearance::MinHeight, FHorizonAppearance::MaxHeight));
			Add(Slider(LOCTEXT("Build", "Statur"), TAttribute<float>::CreateLambda([this] { return Working.BodyBuild; }),
				[this](float V) { Working.BodyBuild = V; Changed(); }, 0.f, 1.f));
			Add(ColorRow(EColor::Skin));

			Add(Section(LOCTEXT("Face", "GESICHT")), 18.f);
			Add(OptionStepper(ESlot::FaceShape));
			Add(OptionStepper(ESlot::Eyes));
			Add(OptionStepper(ESlot::Nose));
			Add(OptionStepper(ESlot::Mouth));
			Add(ColorRow(EColor::Eyes));

			Add(Section(LOCTEXT("Hair", "HAARE")), 18.f);
			Add(OptionStepper(ESlot::HairStyle));
			Add(ColorRow(EColor::Hair));

			Add(Section(LOCTEXT("Clothes", "KLEIDUNG")), 18.f);
			Add(OptionStepper(ESlot::Outfit));
			Add(OptionStepper(ESlot::Shoes));
			Add(OptionStepper(ESlot::Accessory));
			Add(ColorRow(EColor::Outfit));
			Add(ColorRow(EColor::Accent));

			TSharedRef<SWidget> SaveButton = Button(LOCTEXT("Save", "Speichern"), FSimpleDelegate::CreateLambda([this] { Leave(true); }), EButtonKind::Primary, true, 180.f);
			InitialFocus = SaveButton;
			const TSharedRef<SWidget> Footer = SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 10.f, 0.f)
				[
					Button(LOCTEXT("Random", "Zufällig"), FSimpleDelegate::CreateLambda([this]
					{
						const FString Name = Working.Name;
						const EHorizonGender Gender = Working.Gender;
						Working = FHorizonAppearance::MakeRandom(FMath::Rand());
						Working.Name = Name;     // randomize looks, keep identity
						Working.Gender = Gender;
						Changed();
					}), EButtonKind::Secondary, true, 150.f)
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 10.f, 0.f)
				[
					Button(LOCTEXT("New", "Neuer Charakter"), FSimpleDelegate::CreateLambda([this]
					{
						Saves->CreateProfile();
						Working = Saves->GetActiveProfile().Appearance;
						Changed();
						Rebuild();
					}), EButtonKind::Ghost, true, 170.f)
				]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				+ SHorizontalBox::Slot().AutoWidth()[SaveButton];

			SetContent(Frame(LOCTEXT("Title", "Charakter gestalten"), Body, Footer, HAlign_Left, 600.f, false));
			Changed();
		}

		UHorizonSaveSubsystem* Saves = nullptr;
		FHorizonAppearance Working;
	};
}

namespace HorizonScreens
{
	TSharedRef<SHorizonScreen> CharacterCreator(UHorizonUISubsystem& UI) { return SNew(SCharacterCreator, &UI); }
}

#undef LOCTEXT_NAMESPACE
