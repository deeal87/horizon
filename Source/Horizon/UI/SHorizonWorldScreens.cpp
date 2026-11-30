// HORIZON – Islands of Tomorrow · World browser, new world, join
#include "Core/HorizonGameInstance.h"
#include "Multiplayer/HorizonSessionSubsystem.h"
#include "SaveSystem/HorizonSaveSubsystem.h"
#include "UI/HorizonScreens.h"
#include "UI/HorizonStyle.h"
#include "UI/HorizonUISubsystem.h"
#include "UI/SHorizonScreen.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"

#define LOCTEXT_NAMESPACE "HorizonWorlds"

using namespace HorizonUI;

namespace
{
	UHorizonGameInstance* GetGI(UHorizonUISubsystem* UI) { return Cast<UHorizonGameInstance>(UI->GetGameInstance()); }

	TSharedRef<SWidget> Card(const TSharedRef<SWidget>& Content)
	{
		const FStyle& S = FStyle::Get();
		return SNew(SBorder).BorderImage(&S.SurfaceBrush).BorderBackgroundColor(S.Colors.Surface).Padding(FMargin(18.f, 14.f))[Content];
	}

	// ------------------------------------------------------------ World browser

	class SWorldBrowser final : public SHorizonScreen
	{
	public:
		SLATE_BEGIN_ARGS(SWorldBrowser) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, UHorizonUISubsystem* InUI, bool bInHost)
		{
			SHorizonScreen::Construct(SHorizonScreen::FArguments(), InUI);
			bHost = bInHost;
			List = Stack();
			UHorizonUISubsystem* LocalUI = UI;
			const bool bHostCopy = bHost;
			TSharedRef<SWidget> NewButton = Button(bHost ? LOCTEXT("NewHosted", "Neue Welt hosten") : LOCTEXT("New", "Neue Welt"),
				FSimpleDelegate::CreateLambda([LocalUI, bHostCopy] { LocalUI->PushScreen(HorizonScreens::NewWorld(*LocalUI, bHostCopy)); }),
				EButtonKind::Secondary, true, 220.f);
			const TSharedRef<SWidget> Footer = SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[Button(LOCTEXT("Back", "Zurück"), FSimpleDelegate::CreateLambda([LocalUI] { LocalUI->PopScreen(); }), EButtonKind::Ghost, true, 140.f)]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				+ SHorizontalBox::Slot().AutoWidth()[NewButton];
			InitialFocus = NewButton;
			SetContent(Frame(bHost ? LOCTEXT("TitleHost", "Welt hosten") : LOCTEXT("TitleLoad", "Welt laden"), List.ToSharedRef(), Footer, HAlign_Center, 820.f));
			Refresh();
		}

	private:
		void Refresh()
		{
			List->ClearChildren();
			UHorizonSaveSubsystem* Saves = UI->GetGameInstance()->GetSubsystem<UHorizonSaveSubsystem>();
			const TArray<FHorizonWorldInfo> Worlds = Saves->ListWorlds();
			if (Worlds.IsEmpty())
			{
				AddToStack(List.ToSharedRef(), Label(LOCTEXT("Empty", "Noch keine Welten. Erstelle deine erste Insel!"), 16, true));
				return;
			}
			if (bHost)
			{
				AddToStack(List.ToSharedRef(), Label(LOCTEXT("HostHint", "Freunde treten über „Mehrspieler: Beitreten“ bei. Ihre Charaktere und Inventare werden in dieser Welt gespeichert."), 14, true));
			}
			for (const FHorizonWorldInfo& W : Worlds)
			{
				AddToStack(List.ToSharedRef(), Row(W), 10.f);
			}
		}

		TSharedRef<SWidget> Row(const FHorizonWorldInfo& W)
		{
			const bool bPlayable = W.Compatibility == EHorizonSaveCompatibility::Ok || W.Compatibility == EHorizonSaveCompatibility::NeedsMigration;
			FText Status = FText::Format(LOCTEXT("Meta", "Zuletzt gespeichert {0} · Spielzeit {1} · {2} Spieler"),
				FText::AsDateTime(W.LastSavedUtc, EDateTimeStyle::Medium, EDateTimeStyle::Short), FormatPlayTime(W.PlayTimeSeconds), W.PlayerCount);
			if (!W.Problem.IsEmpty())
			{
				Status = W.Problem;
			}
			else if (W.bRecoveredFromBackup)
			{
				Status = LOCTEXT("Recovered", "Letzter Spielstand beschädigt – Backup wird geladen.");
			}
			else if (W.Compatibility == EHorizonSaveCompatibility::NeedsMigration)
			{
				Status = LOCTEXT("Migrate", "Wird beim Laden aktualisiert (Original bleibt gesichert).");
			}

			UHorizonUISubsystem* LocalUI = UI;
			const FGuid Id = W.WorldId;
			const FString Name = W.Name;
			const bool bHostCopy = bHost;
			TSharedRef<SHorizontalBox> Actions = SNew(SHorizontalBox);
			Actions->AddSlot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
			[
				Button(bHost ? LOCTEXT("HostIt", "Hosten") : LOCTEXT("Play", "Spielen"),
					FSimpleDelegate::CreateLambda([LocalUI, Id, Name, bHostCopy] { GetGI(LocalUI)->PlayWorld(Id, Name, bHostCopy); }),
					EButtonKind::Primary, bPlayable, 130.f)
			];
			if (!W.AvailableBackups.IsEmpty())
			{
				const int32 Backup = W.AvailableBackups[0];
				Actions->AddSlot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
				[
					Button(LOCTEXT("Restore", "Backup"), FSimpleDelegate::CreateLambda([this, LocalUI, Id, Backup]
					{
						LocalUI->ShowMessage(LOCTEXT("RestoreTitle", "Backup wiederherstellen?"),
							LOCTEXT("RestoreBody", "Der vorherige Spielstand wird zur aktuellen Welt. Der jetzige Stand bleibt als Backup erhalten."),
							LOCTEXT("RestoreConfirm", "Wiederherstellen"), [this, LocalUI, Id, Backup]
							{
								FText Error;
								UHorizonSaveSubsystem* Saves = LocalUI->GetGameInstance()->GetSubsystem<UHorizonSaveSubsystem>();
								Saves->RestoreWorldBackup(Id, Backup, Error) ? LocalUI->ShowToast(LOCTEXT("Restored", "Backup wiederhergestellt")) : LocalUI->ShowToast(Error, true);
								Refresh();
							});
					}), EButtonKind::Ghost, true, 110.f)
				];
			}
			Actions->AddSlot().AutoWidth()
			[
				Button(LOCTEXT("Delete", "Löschen"), FSimpleDelegate::CreateLambda([this, LocalUI, Id, Name]
				{
					LocalUI->ShowMessage(LOCTEXT("DeleteTitle", "Welt löschen?"),
						FText::Format(LOCTEXT("DeleteBody", "„{0}“ und alle Backups werden dauerhaft gelöscht."), FText::FromString(Name)),
						LOCTEXT("DeleteConfirm", "Endgültig löschen"), [this, LocalUI, Id]
						{
							LocalUI->GetGameInstance()->GetSubsystem<UHorizonSaveSubsystem>()->DeleteWorld(Id);
							Refresh();
						});
				}), EButtonKind::Danger, true, 110.f)
			];

			return Card(
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Label(FText::FromString(W.Name), 19, false, true)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 12.f, 0.f)[Label(Status, 13, true)]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Actions]);
		}

		TSharedPtr<SVerticalBox> List;
		bool bHost = false;
	};

	// ------------------------------------------------------------ New world

	class SNewWorld final : public SHorizonScreen
	{
	public:
		SLATE_BEGIN_ARGS(SNewWorld) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, UHorizonUISubsystem* InUI, bool bInHost)
		{
			SHorizonScreen::Construct(SHorizonScreen::FArguments(), InUI);
			bHost = bInHost;
			Seed = FMath::RandRange(1, 999999);
			WorldName = TEXT("Heimatinsel");

			const TSharedRef<SVerticalBox> Body = Stack();
			TSharedRef<SWidget> NameField = TextField(LOCTEXT("NameHint", "Name der Welt"),
				TAttribute<FText>::CreateLambda([this] { return FText::FromString(WorldName); }),
				[this](const FText& T) { WorldName = T.ToString(); }, 32);
			InitialFocus = NameField;
			AddToStack(Body, Label(LOCTEXT("NameLabel", "Name"), 15, true));
			AddToStack(Body, NameField, 6.f);
			AddToStack(Body, Stepper(LOCTEXT("Seed", "Insel-Seed"),
				TAttribute<FText>::CreateLambda([this] { return FText::AsNumber(Seed, &FNumberFormattingOptions::DefaultNoGrouping()); }),
				FSimpleDelegate::CreateLambda([this] { Seed = FMath::Max(1, Seed - 1); }),
				FSimpleDelegate::CreateLambda([this] { Seed = FMath::RandRange(1, 999999); })), 18.f);
			AddToStack(Body, Label(bHost
				? LOCTEXT("ModeHost", "Mehrspieler: Du hostest die Welt für bis zu 3 Freunde. Alles wird bei dir gespeichert.")
				: LOCTEXT("ModeSolo", "Einzelspieler. Du kannst die Welt später jederzeit für Freunde hosten."), 14, true), 18.f);

			UHorizonUISubsystem* LocalUI = UI;
			const TSharedRef<SWidget> Footer = SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[Button(LOCTEXT("Back", "Zurück"), FSimpleDelegate::CreateLambda([LocalUI] { LocalUI->PopScreen(); }), EButtonKind::Ghost, true, 140.f)]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					Button(LOCTEXT("Create", "Erstellen & spielen"), FSimpleDelegate::CreateLambda([this] { Create(); }), EButtonKind::Primary, true, 240.f)
				];
			SetContent(Frame(bHost ? LOCTEXT("TitleHost", "Neue Welt hosten") : LOCTEXT("Title", "Neue Welt"), Body, Footer, HAlign_Center, 620.f));
		}

	private:
		void Create()
		{
			FText Error;
			UHorizonSaveSubsystem* Saves = UI->GetGameInstance()->GetSubsystem<UHorizonSaveSubsystem>();
			const FGuid Id = Saves->CreateWorld(WorldName, Seed, Error);
			if (!Id.IsValid())
			{
				UI->ShowMessage(LOCTEXT("CreateFailed", "Welt konnte nicht erstellt werden"), Error);
				return;
			}
			GetGI(UI)->PlayWorld(Id, WorldName, bHost);
		}

		FString WorldName;
		int32 Seed = 1;
		bool bHost = false;
	};

	// ------------------------------------------------------------ Join

	class SJoin final : public SHorizonScreen
	{
	public:
		SLATE_BEGIN_ARGS(SJoin) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, UHorizonUISubsystem* InUI)
		{
			SHorizonScreen::Construct(SHorizonScreen::FArguments(), InUI);
			Address = TEXT("127.0.0.1");
			Results = Stack();
			UHorizonGameInstance* GI = GetGI(UI);
			UHorizonUISubsystem* LocalUI = UI;

			const TSharedRef<SVerticalBox> Body = Stack();
			if (GI->CanReconnect())
			{
				AddToStack(Body, Button(LOCTEXT("Reconnect", "Letzter Welt erneut beitreten"), FSimpleDelegate::CreateLambda([GI] { GI->Reconnect(); }), EButtonKind::Primary, true, 320.f));
			}
			AddToStack(Body, Section(LOCTEXT("Direct", "DIREKT VERBINDEN")), 18.f);
			TSharedRef<SWidget> Field = TextField(LOCTEXT("AddressHint", "IP-Adresse des Hosts, z. B. 192.168.0.12"),
				TAttribute<FText>::CreateLambda([this] { return FText::FromString(Address); }), [this](const FText& T) { Address = T.ToString(); }, 64);
			InitialFocus = Field;
			AddToStack(Body, SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 10.f, 0.f)[Field]
				+ SHorizontalBox::Slot().AutoWidth()[Button(LOCTEXT("Connect", "Verbinden"), FSimpleDelegate::CreateLambda([this, GI] { GI->JoinAddress(Address); }), EButtonKind::Primary, true, 160.f)]);

			AddToStack(Body, Section(LOCTEXT("Found", "GEFUNDENE WELTEN")), 18.f);
			AddToStack(Body, Label(TAttribute<FText>::CreateLambda([this] { return Status; }), 14, true));
			AddToStack(Body, Results.ToSharedRef());

			const TSharedRef<SWidget> Footer = SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[Button(LOCTEXT("Back", "Zurück"), FSimpleDelegate::CreateLambda([LocalUI] { LocalUI->PopScreen(); }), EButtonKind::Ghost, true, 140.f)]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				+ SHorizontalBox::Slot().AutoWidth()[Button(LOCTEXT("Search", "Suchen"), FSimpleDelegate::CreateLambda([this] { Search(); }), EButtonKind::Secondary, true, 160.f)];
			SetContent(Frame(LOCTEXT("Title", "Mehrspieler: Beitreten"), Body, Footer, HAlign_Center, 720.f));
			Search();
		}

	private:
		void Search()
		{
			UHorizonSessionSubsystem* Sessions = UI->GetGameInstance()->GetSubsystem<UHorizonSessionSubsystem>();
			Status = Sessions->IsLanOnly() ? LOCTEXT("SearchingLan", "Suche im lokalen Netzwerk…") : LOCTEXT("Searching", "Suche…");
			Results->ClearChildren();
			TWeakPtr<SWidget> Weak = AsShared();
			Sessions->FindSessions([this, Weak](const TArray<FHorizonSessionResult>& Found)
			{
				if (!Weak.IsValid())
				{
					return;
				}
				Status = Found.IsEmpty() ? LOCTEXT("None", "Keine Welten gefunden. Direktverbindung per IP ist immer möglich.") : FText::GetEmpty();
				for (const FHorizonSessionResult& R : Found)
				{
					const int32 Index = R.SearchIndex;
					AddToStack(Results.ToSharedRef(), Card(
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
						[
							Label(FText::Format(LOCTEXT("Result", "{0} · Host {1} · {2}/{3} frei · {4} ms"), FText::FromString(R.WorldName),
								FText::FromString(R.HostName), R.OpenSlots, R.MaxSlots, R.PingMs), 15)
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							Button(LOCTEXT("JoinIt", "Beitreten"), FSimpleDelegate::CreateLambda([this, Index] { JoinResult(Index); }), EButtonKind::Primary, true, 140.f)
						]), 8.f);
				}
			});
		}

		void JoinResult(int32 Index)
		{
			Status = LOCTEXT("Joining", "Verbinde…");
			UHorizonGameInstance* GI = GetGI(UI);
			TWeakPtr<SWidget> Weak = AsShared();
			UI->GetGameInstance()->GetSubsystem<UHorizonSessionSubsystem>()->JoinSession(Index, [this, Weak, GI](bool bOk, const FString& Connect)
			{
				if (bOk)
				{
					GI->JoinAddress(Connect);
				}
				else if (Weak.IsValid())
				{
					Status = LOCTEXT("JoinFailed", "Beitritt fehlgeschlagen. Die Welt ist evtl. voll oder geschlossen.");
				}
			});
		}

		FString Address;
		FText Status;
		TSharedPtr<SVerticalBox> Results;
	};
}

namespace HorizonScreens
{
	TSharedRef<SHorizonScreen> WorldBrowser(UHorizonUISubsystem& UI, bool bHost) { return SNew(SWorldBrowser, &UI, bHost); }
	TSharedRef<SHorizonScreen> NewWorld(UHorizonUISubsystem& UI, bool bHost) { return SNew(SNewWorld, &UI, bHost); }
	TSharedRef<SHorizonScreen> Join(UHorizonUISubsystem& UI) { return SNew(SJoin, &UI); }
}

#undef LOCTEXT_NAMESPACE
