// HORIZON – Islands of Tomorrow · Settings (shared by main menu and pause menu)
#include "Core/HorizonGameMode.h"
#include "Core/HorizonGameUserSettings.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UI/HorizonScreens.h"
#include "UI/HorizonStyle.h"
#include "UI/HorizonUISubsystem.h"
#include "UI/SHorizonScreen.h"
#include "Widgets/SBoxPanel.h"

#define LOCTEXT_NAMESPACE "HorizonSettings"

using namespace HorizonUI;

namespace
{
	FText QualityName(int32 Level)
	{
		switch (Level)
		{
		case 0: return LOCTEXT("Low", "Niedrig");
		case 1: return LOCTEXT("Medium", "Mittel");
		case 2: return LOCTEXT("High", "Hoch");
		case 3: return LOCTEXT("Ultra", "Ultra");
		case 4: return LOCTEXT("Cinematic", "Kino");
		default: return LOCTEXT("Custom", "Benutzerdefiniert");
		}
	}

	/** One scalability group: getter/setter pair on UGameUserSettings. */
	struct FQualityRow
	{
		FText Name;
		int32 (UGameUserSettings::*Get)() const;
		void (UGameUserSettings::*Set)(int32);
	};

	class SSettings final : public SHorizonScreen
	{
	public:
		SLATE_BEGIN_ARGS(SSettings) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, UHorizonUISubsystem* InUI)
		{
			SHorizonScreen::Construct(SHorizonScreen::FArguments(), InUI);
			Settings = UHorizonGameUserSettings::Get();
			UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
			Rebuild();
		}

		virtual bool OnBack() override
		{
			Settings->LoadSettings(true); // discard unapplied changes
			return SHorizonScreen::OnBack();
		}

	private:
		TSharedRef<SWidget> Cycle(const FText& Name, TFunction<FText()> Value, TFunction<void(int32)> Step)
		{
			return Stepper(Name, TAttribute<FText>::CreateLambda(MoveTemp(Value)),
				FSimpleDelegate::CreateLambda([Step] { Step(-1); }), FSimpleDelegate::CreateLambda([Step] { Step(+1); }));
		}

		void Rebuild()
		{
			UHorizonGameUserSettings* S = Settings;
			const TSharedRef<SVerticalBox> Body = Stack();
			auto Add = [&](const TSharedRef<SWidget>& W, float Gap = 10.f) { AddToStack(Body, W, Gap); };

			Add(Section(LOCTEXT("Game", "SPIEL")));
			Add(Cycle(LOCTEXT("Autosave", "Automatisch speichern"),
				[S] { return S->AutosaveMinutes > 0 ? FText::Format(LOCTEXT("Every", "Alle {0} Minuten"), S->AutosaveMinutes) : LOCTEXT("Off", "Aus"); },
				[S](int32 Dir)
				{
					static const int32 Options[] = {0, 5, 10, 15};
					int32 Current = 2;
					for (int32 I = 0; I < int32(UE_ARRAY_COUNT(Options)); ++I)
					{
						if (Options[I] == S->AutosaveMinutes)
						{
							Current = I;
						}
					}
					S->AutosaveMinutes = Options[(Current + Dir + int32(UE_ARRAY_COUNT(Options))) % int32(UE_ARRAY_COUNT(Options))];
				}));

			Add(Section(LOCTEXT("Display", "ANZEIGE")), 18.f);
			Add(Cycle(LOCTEXT("WindowMode", "Fenstermodus"),
				[S]
				{
					switch (S->GetFullscreenMode())
					{
					case EWindowMode::Fullscreen: return LOCTEXT("Fullscreen", "Vollbild");
					case EWindowMode::WindowedFullscreen: return LOCTEXT("Borderless", "Randloses Fenster");
					default: return LOCTEXT("Windowed", "Fenster");
					}
				},
				[S](int32 Dir) { S->SetFullscreenMode(EWindowMode::ConvertIntToWindowMode((int32(S->GetFullscreenMode()) + Dir + 3) % 3)); }));
			if (!Resolutions.IsEmpty())
			{
				Add(Cycle(LOCTEXT("Resolution", "Auflösung"),
					[S] { const FIntPoint R = S->GetScreenResolution(); return FText::FromString(FString::Printf(TEXT("%d × %d"), R.X, R.Y)); },
					[this, S](int32 Dir)
					{
						const int32 Current = Resolutions.IndexOfByKey(S->GetScreenResolution());
						S->SetScreenResolution(Resolutions[(FMath::Max(Current, 0) + Dir + Resolutions.Num()) % Resolutions.Num()]);
					}));
			}
			Add(Slider(LOCTEXT("ResScale", "Auflösungsskalierung"), TAttribute<float>::CreateLambda([S] { return S->GetResolutionScaleNormalized(); }),
				[S](float V) { S->SetResolutionScaleNormalized(V); }, 0.f, 1.f));
			Add(Cycle(LOCTEXT("VSync", "VSync"), [S] { return S->IsVSyncEnabled() ? LOCTEXT("On", "Ein") : LOCTEXT("Off", "Aus"); },
				[S](int32) { S->SetVSyncEnabled(!S->IsVSyncEnabled()); }));
			Add(Cycle(LOCTEXT("FpsLimit", "FPS-Limit"),
				[S] { return S->GetFrameRateLimit() > 0.f ? FText::AsNumber(FMath::RoundToInt32(S->GetFrameRateLimit())) : LOCTEXT("Unlimited", "Unbegrenzt"); },
				[S](int32 Dir)
				{
					static const float Limits[] = {0.f, 30.f, 60.f, 120.f, 144.f, 165.f, 240.f};
					int32 Current = 0;
					for (int32 I = 0; I < int32(UE_ARRAY_COUNT(Limits)); ++I) { if (FMath::IsNearlyEqual(Limits[I], S->GetFrameRateLimit())) { Current = I; } }
					S->SetFrameRateLimit(Limits[(Current + Dir + int32(UE_ARRAY_COUNT(Limits))) % int32(UE_ARRAY_COUNT(Limits))]);
				}));

			Add(Section(LOCTEXT("Graphics", "GRAFIK")), 18.f);
			Add(Cycle(LOCTEXT("Preset", "Voreinstellung"), [S] { return QualityName(S->GetOverallScalabilityLevel()); },
				[S](int32 Dir) { S->SetOverallScalabilityLevel(FMath::Clamp(FMath::Max(S->GetOverallScalabilityLevel(), 0) + Dir, 0, 3)); }));

			static const FQualityRow Rows[] = {
				{LOCTEXT("Shadows", "Schatten"), &UGameUserSettings::GetShadowQuality, &UGameUserSettings::SetShadowQuality},
				{LOCTEXT("Textures", "Texturen"), &UGameUserSettings::GetTextureQuality, &UGameUserSettings::SetTextureQuality},
				{LOCTEXT("ViewDistance", "Sichtweite"), &UGameUserSettings::GetViewDistanceQuality, &UGameUserSettings::SetViewDistanceQuality},
				{LOCTEXT("Foliage", "Vegetationsdichte"), &UGameUserSettings::GetFoliageQuality, &UGameUserSettings::SetFoliageQuality},
				{LOCTEXT("Shading", "Wasser & Materialien"), &UGameUserSettings::GetShadingQuality, &UGameUserSettings::SetShadingQuality},
				{LOCTEXT("AA", "Anti-Aliasing"), &UGameUserSettings::GetAntiAliasingQuality, &UGameUserSettings::SetAntiAliasingQuality},
				{LOCTEXT("Post", "Post-Processing & AO"), &UGameUserSettings::GetPostProcessingQuality, &UGameUserSettings::SetPostProcessingQuality},
				{LOCTEXT("GI", "Beleuchtung"), &UGameUserSettings::GetGlobalIlluminationQuality, &UGameUserSettings::SetGlobalIlluminationQuality},
				{LOCTEXT("Reflections", "Reflexionen"), &UGameUserSettings::GetReflectionQuality, &UGameUserSettings::SetReflectionQuality},
				{LOCTEXT("Effects", "Effekte"), &UGameUserSettings::GetVisualEffectQuality, &UGameUserSettings::SetVisualEffectQuality},
			};
			for (const FQualityRow& Row : Rows)
			{
				Add(Cycle(Row.Name, [S, &Row] { return QualityName((S->*Row.Get)()); },
					[S, &Row](int32 Dir) { (S->*Row.Set)(FMath::Clamp((S->*Row.Get)() + Dir, 0, 3)); }));
			}
			Add(Button(LOCTEXT("Detect", "Hardware erkennen & empfehlen"), FSimpleDelegate::CreateLambda([this, S]
			{
				S->AutoDetectIfNeeded(true);
				UI->ShowToast(FText::Format(LOCTEXT("Detected", "Empfohlen: {0}"), QualityName(S->GetOverallScalabilityLevel())));
			}), EButtonKind::Secondary, true, 320.f), 16.f);

			UHorizonUISubsystem* LocalUI = UI;
			TSharedRef<SWidget> Apply = Button(LOCTEXT("Apply", "Übernehmen"), FSimpleDelegate::CreateLambda([LocalUI, S]
			{
				S->ApplySettings(false);
				S->SaveSettings();
				const APlayerController* PC = LocalUI->GetPlayerController();
				if (AHorizonGameMode* GM = PC && PC->GetWorld() ? PC->GetWorld()->GetAuthGameMode<AHorizonGameMode>() : nullptr)
				{
					GM->RefreshAutosave();
				}
				LocalUI->ShowToast(LOCTEXT("Applied", "Einstellungen übernommen"));
			}), EButtonKind::Primary, true, 180.f);
			InitialFocus = Apply;
			const TSharedRef<SWidget> Footer = SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[Button(LOCTEXT("Back", "Zurück"), FSimpleDelegate::CreateLambda([this] { OnBack(); }), EButtonKind::Ghost, true, 140.f)]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				+ SHorizontalBox::Slot().AutoWidth()[Apply];
			SetContent(Frame(LOCTEXT("Title", "Einstellungen"), Body, Footer, HAlign_Center, 760.f));
		}

		UHorizonGameUserSettings* Settings = nullptr;
		TArray<FIntPoint> Resolutions;
	};
}

namespace HorizonScreens
{
	TSharedRef<SHorizonScreen> Settings(UHorizonUISubsystem& UI) { return SNew(SSettings, &UI); }
}

#undef LOCTEXT_NAMESPACE
