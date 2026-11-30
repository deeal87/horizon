// HORIZON – Islands of Tomorrow · Main menu + message dialog
#include "Core/HorizonGameInstance.h"
#include "GenericPlatform/GenericPlatformMisc.h"
#include "Misc/App.h"
#include "GeneralProjectSettings.h"
#include "SaveSystem/HorizonSaveGames.h"
#include "SaveSystem/HorizonSaveSubsystem.h"
#include "UI/HorizonScreens.h"
#include "UI/HorizonStyle.h"
#include "UI/HorizonUISubsystem.h"
#include "UI/SHorizonScreen.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "HorizonMainMenu"

using namespace HorizonUI;

namespace
{
	class SMainMenu final : public SHorizonScreen
	{
	public:
		SLATE_BEGIN_ARGS(SMainMenu) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, UHorizonUISubsystem* InUI)
		{
			SHorizonScreen::Construct(SHorizonScreen::FArguments(), InUI);
			UHorizonGameInstance* GI = Cast<UHorizonGameInstance>(UI->GetGameInstance());
			UHorizonSaveSubsystem* Saves = GI->GetSubsystem<UHorizonSaveSubsystem>();
			UHorizonUISubsystem* LocalUI = UI;

			// "Continue" targets the last world this character played, if it is still loadable.
			const FGuid LastWorld = Saves->GetActiveProfile().LastWorldId;
			const FHorizonWorldInfo* Continue = nullptr;
			const TArray<FHorizonWorldInfo> Worlds = Saves->ListWorlds();
			for (const FHorizonWorldInfo& W : Worlds)
			{
				if (W.WorldId == LastWorld && (W.Compatibility == EHorizonSaveCompatibility::Ok || W.Compatibility == EHorizonSaveCompatibility::NeedsMigration))
				{
					Continue = &W;
				}
			}

			const TSharedRef<SVerticalBox> Buttons = Stack();
			auto Add = [&](const TSharedRef<SWidget>& W) { AddToStack(Buttons, W, 10.f); };
			if (Continue)
			{
				const FGuid Id = Continue->WorldId;
				const FString Name = Continue->Name;
				TSharedRef<SWidget> ContinueButton = Button(FText::Format(LOCTEXT("Continue", "Weiterspielen · {0}"), FText::FromString(Name)),
					FSimpleDelegate::CreateLambda([GI, Id, Name] { GI->PlayWorld(Id, Name, false); }), EButtonKind::Primary, true, 320.f);
				InitialFocus = ContinueButton;
				Add(ContinueButton);
			}
			TSharedRef<SWidget> NewWorld = Button(LOCTEXT("NewWorld", "Neue Welt"),
				FSimpleDelegate::CreateLambda([LocalUI] { LocalUI->PushScreen(HorizonScreens::NewWorld(*LocalUI, false)); }),
				Continue ? EButtonKind::Secondary : EButtonKind::Primary, true, 320.f);
			if (!InitialFocus)
			{
				InitialFocus = NewWorld;
			}
			Add(NewWorld);
			Add(Button(LOCTEXT("LoadWorld", "Welt laden"), FSimpleDelegate::CreateLambda([LocalUI] { LocalUI->PushScreen(HorizonScreens::WorldBrowser(*LocalUI, false)); }), EButtonKind::Secondary, !Worlds.IsEmpty(), 320.f));
			Add(Button(LOCTEXT("Host", "Mehrspieler: Welt hosten"), FSimpleDelegate::CreateLambda([LocalUI] { LocalUI->PushScreen(HorizonScreens::WorldBrowser(*LocalUI, true)); }), EButtonKind::Secondary, true, 320.f));
			Add(Button(LOCTEXT("Join", "Mehrspieler: Beitreten"), FSimpleDelegate::CreateLambda([LocalUI] { LocalUI->PushScreen(HorizonScreens::Join(*LocalUI)); }), EButtonKind::Secondary, true, 320.f));
			Add(Button(LOCTEXT("Character", "Charakter gestalten"), FSimpleDelegate::CreateLambda([LocalUI] { LocalUI->PushScreen(HorizonScreens::CharacterCreator(*LocalUI)); }), EButtonKind::Secondary, true, 320.f));
			Add(Button(LOCTEXT("Settings", "Einstellungen"), FSimpleDelegate::CreateLambda([LocalUI] { LocalUI->PushScreen(HorizonScreens::Settings(*LocalUI)); }), EButtonKind::Secondary, true, 320.f));
			Add(Button(LOCTEXT("Quit", "Beenden"), FSimpleDelegate::CreateLambda([] { FPlatformMisc::RequestExit(false); }), EButtonKind::Ghost, true, 320.f));

			const FStyle& S = FStyle::Get();
			SetContent(
				SNew(SBorder)
				.BorderImage(&S.WhiteBrush)
				.BorderBackgroundColor(FLinearColor(0.f, 0.02f, 0.04f, 0.35f))
				.Padding(FMargin(88.f, 72.f))
				.HAlign(HAlign_Left)
				.VAlign(VAlign_Fill)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Title(LOCTEXT("Logo", "HORIZON"), 64)]
					+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f, 0.f, 36.f)
					[
						SNew(STextBlock).Text(LOCTEXT("Tagline", "Islands of Tomorrow")).Font(FStyle::Font(22)).ColorAndOpacity(S.Colors.Accent)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 24.f)
					[
						Label(TAttribute<FText>::CreateLambda([Saves]
						{
							return FText::Format(LOCTEXT("ActiveChar", "Charakter: {0}"), FText::FromString(Saves->GetActiveProfile().Appearance.Name));
						}), 16, true)
					]
					+ SVerticalBox::Slot().AutoHeight()[Buttons]
					+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SBox)]
					+ SVerticalBox::Slot().AutoHeight()
					[
						Label(FText::Format(LOCTEXT("Version", "Version {0} · Prototyp"), FText::FromString(GetDefault<UGeneralProjectSettings>()->ProjectVersion)), 12, true)
					]
				]);
		}

		virtual bool OnBack() override { return true; } // root screen
	};

	class SMessage final : public SHorizonScreen
	{
	public:
		SLATE_BEGIN_ARGS(SMessage) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, UHorizonUISubsystem* InUI, const FText& InTitle, const FText& Body, const FText& ActionLabel, TFunction<void()> Action)
		{
			SHorizonScreen::Construct(SHorizonScreen::FArguments(), InUI);
			UHorizonUISubsystem* LocalUI = UI;
			TSharedRef<SWidget> Ok = Button(LOCTEXT("Ok", "OK"), FSimpleDelegate::CreateLambda([LocalUI] { LocalUI->PopScreen(); }),
				ActionLabel.IsEmpty() ? EButtonKind::Primary : EButtonKind::Secondary, true, 160.f);
			TSharedRef<SHorizontalBox> Footer = SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1.f);
			if (!ActionLabel.IsEmpty() && Action)
			{
				TSharedRef<SWidget> ActionButton = Button(ActionLabel, FSimpleDelegate::CreateLambda([LocalUI, Action]
				{
					LocalUI->PopScreen();
					Action();
				}), EButtonKind::Primary, true, 200.f);
				Footer->AddSlot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)[ActionButton];
				InitialFocus = ActionButton;
			}
			Footer->AddSlot().AutoWidth()[Ok];
			if (!InitialFocus)
			{
				InitialFocus = Ok;
			}
			SetContent(Frame(InTitle, Label(Body, 17), Footer, HAlign_Center, 560.f));
		}
	};
}

namespace HorizonScreens
{
	TSharedRef<SHorizonScreen> MainMenu(UHorizonUISubsystem& UI) { return SNew(SMainMenu, &UI); }

	TSharedRef<SHorizonScreen> Message(UHorizonUISubsystem& UI, const FText& Title, const FText& Body, const FText& ActionLabel, TFunction<void()> Action)
	{
		return SNew(SMessage, &UI, Title, Body, ActionLabel, MoveTemp(Action));
	}
}

#undef LOCTEXT_NAMESPACE
