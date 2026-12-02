// HORIZON – Islands of Tomorrow · In-game HUD and pause menu
#include "Building/HorizonBuildComponent.h"
#include "Character/HorizonCharacter.h"
#include "Core/HorizonGameData.h"
#include "Core/HorizonGameInstance.h"
#include "Core/HorizonGameMode.h"
#include "Core/HorizonGameState.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformMisc.h"
#include "Interaction/HorizonInteractable.h"
#include "Inventory/HorizonEconomy.h"
#include "Inventory/HorizonInventoryComponent.h"
#include "Player/HorizonPlayerController.h"
#include "SaveSystem/HorizonSaveSubsystem.h"
#include "SocketSubsystem.h"
#include "UI/HorizonScreens.h"
#include "UI/HorizonStyle.h"
#include "UI/HorizonUISubsystem.h"
#include "UI/SHorizonScreen.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "HorizonGameUI"

using namespace HorizonUI;

namespace
{
	/** Weak accessors so HUD lambdas never dereference stale pawns after travel/death. */
	struct FHudContext
	{
		TWeakObjectPtr<UHorizonUISubsystem> UI;

		AHorizonCharacter* Character() const
		{
			const APlayerController* PC = UI.IsValid() ? UI->GetPlayerController() : nullptr;
			return PC ? Cast<AHorizonCharacter>(PC->GetPawn()) : nullptr;
		}

		UHorizonBuildComponent* Build() const
		{
			const AHorizonCharacter* C = Character();
			return C ? C->GetBuild() : nullptr;
		}

		bool IsBuilding() const
		{
			const UHorizonBuildComponent* B = Build();
			return B && B->IsBuildModeActive();
		}
	};

	TSharedRef<SWidget> HudChip(const TSharedRef<SWidget>& Content)
	{
		const FStyle& S = FStyle::Get();
		return SNew(SBorder).BorderImage(&S.SurfaceBrush).BorderBackgroundColor(S.Colors.Panel).Padding(FMargin(14.f, 8.f))[Content];
	}

	TSharedRef<SWidget> InventoryBar(const FHudContext& Ctx)
	{
		const FStyle& S = FStyle::Get();
		TSharedRef<SHorizontalBox> Bar = SNew(SHorizontalBox);
		for (const FHorizonItemDef& Def : UHorizonGameData::Get().Items)
		{
			const FGameplayTag Id = Def.Id;
			auto Count = [Ctx, Id] { const AHorizonCharacter* C = Ctx.Character(); return C ? C->GetInventory()->GetCount(Id) : 0; };
			Bar->AddSlot().AutoWidth().Padding(4.f, 0.f)
			[
				SNew(SBox)
				.Visibility_Lambda([Count] { return Count() > 0 ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
				[
					HudChip(
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
						[
							SNew(SBox).WidthOverride(14.f).HeightOverride(14.f)[SNew(SBorder).BorderImage(&S.CircleBrush).BorderBackgroundColor(Def.IconColor)]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text_Lambda([Count, Name = Def.DisplayName] { return FText::Format(LOCTEXT("ItemCount", "{0}  {1}"), Name, Count()); })
							.Font(FStyle::Font(14, true))
							.ColorAndOpacity(S.Colors.Text)
						])
				]
			];
		}
		return Bar;
	}

	TSharedRef<SWidget> BuildPanel(const FHudContext& Ctx)
	{
		const FStyle& S = FStyle::Get();
		auto Def = [Ctx]() -> const FHorizonBuildableDef* { const UHorizonBuildComponent* B = Ctx.Build(); return B ? B->GetSelectedDef() : nullptr; };
		return SNew(SBox)
			.WidthOverride(380.f)
			.Visibility_Lambda([Ctx] { return Ctx.IsBuilding() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			[
				Panel(
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(FStyle::Font(12, true)).ColorAndOpacity(S.Colors.Accent)
						.Text_Lambda([Ctx]
						{
							const UHorizonBuildComponent* B = Ctx.Build();
							return B && B->IsRelocating() ? LOCTEXT("Relocating", "VERSETZEN") : LOCTEXT("BuildMode", "BAUMODUS");
						})
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)
					[
						SNew(STextBlock).Font(FStyle::Font(22, true)).ColorAndOpacity(S.Colors.Text)
						.Text_Lambda([Def] { const FHorizonBuildableDef* D = Def(); return D ? D->DisplayName : FText::GetEmpty(); })
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(FStyle::Font(14)).ColorAndOpacity(S.Colors.TextDim)
						.Text_Lambda([Def, Ctx]
						{
							const FHorizonBuildableDef* D = Def();
							const AHorizonCharacter* C = Ctx.Character();
							if (!D || !C)
							{
								return FText::GetEmpty();
							}
							TArray<FString> Parts;
							for (const FHorizonItemStack& Cost : D->Cost)
							{
								Parts.Add(FString::Printf(TEXT("%s %d/%d"), *UHorizonGameData::Get().GetItemName(Cost.ItemId).ToString(), HorizonEconomy::CountAvailable(C, Cost.ItemId), Cost.Count));
							}
							return FText::FromString(FString::Join(Parts, TEXT("  ·  ")));
						})
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f)
					[
						SNew(STextBlock).Font(FStyle::Font(14, true))
						.Text_Lambda([Ctx]
						{
							const UHorizonBuildComponent* B = Ctx.Build();
							return !B ? FText::GetEmpty() : B->IsPlacementValid() ? LOCTEXT("Valid", "Platzierung möglich") : B->GetInvalidReason();
						})
						.ColorAndOpacity_Lambda([Ctx, &S]
						{
							const UHorizonBuildComponent* B = Ctx.Build();
							return FSlateColor(B && B->IsPlacementValid() ? S.Colors.Success : S.Colors.Danger);
						})
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth()[KeyHint(LOCTEXT("KLmb", "LMT"), LOCTEXT("Place", "Bauen"))]
							+ SHorizontalBox::Slot().AutoWidth()[KeyHint(LOCTEXT("KRot", "Q/R"), LOCTEXT("Rotate", "Drehen"))]
							+ SHorizontalBox::Slot().AutoWidth()[KeyHint(LOCTEXT("KWheel", "Rad"), LOCTEXT("Cycle", "Wechseln"))]]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth()[KeyHint(LOCTEXT("KG", "G"), TAttribute<FText>::CreateLambda([Ctx]
								{
									const UHorizonBuildComponent* B = Ctx.Build();
									return B && B->IsGridEnabled() ? LOCTEXT("GridOn", "Raster: an") : LOCTEXT("GridOff", "Raster: frei");
								}))]
							+ SHorizontalBox::Slot().AutoWidth()[KeyHint(LOCTEXT("KF", "F"), LOCTEXT("Move", "Versetzen"))]
							+ SHorizontalBox::Slot().AutoWidth()[KeyHint(LOCTEXT("KX", "X"), LOCTEXT("Demolish", "Abreißen"))]]
						+ SVerticalBox::Slot().AutoHeight()[KeyHint(LOCTEXT("KB", "B / RMT"), LOCTEXT("Exit", "Baumodus beenden"))]
					],
					FMargin(22.f, 18.f))
			];
	}

	TSharedRef<SWidget> MakeHUD(UHorizonUISubsystem& InUI)
	{
		const FStyle& S = FStyle::Get();
		const FHudContext Ctx{&InUI};
		return SNew(SOverlay)
			// Crosshair + interaction prompt
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				.Visibility_Lambda([Ctx] { return Ctx.IsBuilding() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(SBox).WidthOverride(8.f).HeightOverride(8.f)[SNew(SBorder).BorderImage(&S.CircleBrush).BorderBackgroundColor(FLinearColor(1.f, 1.f, 1.f, 0.85f))]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 26.f, 0.f, 0.f)
				[
					SNew(SBox)
					.Visibility_Lambda([Ctx] { const AHorizonCharacter* C = Ctx.Character(); return C && C->GetFocusedActor() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
					[
						KeyHint(LOCTEXT("KE", "E"), TAttribute<FText>::CreateLambda([Ctx]
						{
							const AHorizonCharacter* C = Ctx.Character();
							const IHorizonInteractable* I = C ? Cast<IHorizonInteractable>(C->GetFocusedActor()) : nullptr;
							return I ? I->GetInteractionText() : FText::GetEmpty();
						}))
					]
				]
			]
			// World / session info
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(28.f)
			[
				HudChip(SNew(STextBlock).Font(FStyle::Font(14, true)).ColorAndOpacity(S.Colors.Text)
					.Text_Lambda([Ctx]
					{
						const APlayerController* PC = Ctx.UI.IsValid() ? Ctx.UI->GetPlayerController() : nullptr;
						const UWorld* World = PC ? PC->GetWorld() : nullptr;
						const AHorizonGameState* GS = World ? World->GetGameState<AHorizonGameState>() : nullptr;
						if (!GS)
						{
							return FText::GetEmpty();
						}
						const float Hours = GS->GetTimeOfDay();
						const int32 Minutes = FMath::FloorToInt32(Hours * 60.f);
						return FText::Format(LOCTEXT("WorldInfo", "{0}  ·  {1} Spieler  ·  {2}"), FText::FromString(GS->GetWorldName()), GS->PlayerArray.Num(),
							FText::FromString(FString::Printf(TEXT("%s %02d:%02d"), GS->GetDaylight() > 0.5f ? TEXT("Tag") : TEXT("Nacht"), Minutes / 60 % 24, Minutes % 60)));
					}))
			]
			// Inventory
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 32.f)[InventoryBar(Ctx)]
			// Build panel
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(28.f)[BuildPanel(Ctx)]
			// Controls
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(28.f)
			[
				SNew(SHorizontalBox)
				.Visibility_Lambda([Ctx] { return Ctx.IsBuilding() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
				+ SHorizontalBox::Slot().AutoWidth()[KeyHint(LOCTEXT("KBuild", "B"), LOCTEXT("Build", "Bauen"))]
				+ SHorizontalBox::Slot().AutoWidth()[KeyHint(LOCTEXT("KCraft", "C"), LOCTEXT("Craft", "Herstellen"))]
				+ SHorizontalBox::Slot().AutoWidth()[KeyHint(LOCTEXT("KShift", "Shift"), LOCTEXT("Sprint", "Sprinten"))]
				+ SHorizontalBox::Slot().AutoWidth()[KeyHint(LOCTEXT("KV", "V"), LOCTEXT("Wave", "Winken"))]
				+ SHorizontalBox::Slot().AutoWidth()[KeyHint(LOCTEXT("KEsc", "Esc"), LOCTEXT("Menu", "Menü"))]
			];
	}

	// ------------------------------------------------------------ Pause

	class SPause final : public SHorizonScreen
	{
	public:
		SLATE_BEGIN_ARGS(SPause) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, UHorizonUISubsystem* InUI)
		{
			SHorizonScreen::Construct(SHorizonScreen::FArguments(), InUI);
			UHorizonUISubsystem* LocalUI = UI;
			UHorizonGameInstance* GI = Cast<UHorizonGameInstance>(UI->GetGameInstance());
			APlayerController* PC = UI->GetPlayerController();
			UWorld* World = PC ? PC->GetWorld() : nullptr;
			const ENetMode NetMode = World ? World->GetNetMode() : NM_Standalone;

			FText Mode = LOCTEXT("Solo", "Einzelspieler");
			if (NetMode == NM_ListenServer)
			{
				bool bCanBindAll = false;
				const TSharedRef<FInternetAddr> Addr = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->GetLocalHostAddr(*GLog, bCanBindAll);
				Mode = FText::Format(LOCTEXT("Hosting", "Du hostest · Freunde verbinden sich mit {0}:{1}"),
					FText::FromString(Addr->ToString(false)), World->URL.Port);
			}
			else if (NetMode == NM_Client)
			{
				Mode = LOCTEXT("Client", "Verbunden mit Host · Der Host speichert die Welt");
			}

			const TSharedRef<SVerticalBox> Body = Stack();
			TSharedRef<SWidget> Resume = Button(LOCTEXT("Resume", "Fortsetzen"), FSimpleDelegate::CreateLambda([LocalUI] { LocalUI->PopScreen(); }), EButtonKind::Primary);
			InitialFocus = Resume;
			AddToStack(Body, Label(Mode, 14, true));
			AddToStack(Body, Resume, 18.f);
			AddToStack(Body, Button(LOCTEXT("Save", "Jetzt speichern"), FSimpleDelegate::CreateLambda([LocalUI]
			{
				if (AHorizonPlayerController* HPC = Cast<AHorizonPlayerController>(LocalUI->GetPlayerController()))
				{
					HPC->ServerRequestSave();
				}
			})), 10.f);
			AddToStack(Body, Button(LOCTEXT("Settings", "Einstellungen"), FSimpleDelegate::CreateLambda([LocalUI] { LocalUI->PushScreen(HorizonScreens::Settings(*LocalUI)); })), 10.f);
			AddToStack(Body, Button(NetMode == NM_Client ? LOCTEXT("Leave", "Welt verlassen") : LOCTEXT("ToMenu", "Speichern & Hauptmenü"),
				FSimpleDelegate::CreateLambda([GI] { GI->ReturnToMainMenu(); })), 10.f);
			AddToStack(Body, Button(LOCTEXT("Quit", "Speichern & Spiel beenden"), FSimpleDelegate::CreateLambda([World, GI]
			{
				if (AHorizonGameMode* GM = World ? World->GetAuthGameMode<AHorizonGameMode>() : nullptr)
				{
					GM->CloseWorld();
				}
				GI->GetSubsystem<UHorizonSaveSubsystem>()->FlushPendingWrites();
				FPlatformMisc::RequestExit(false);
			}), EButtonKind::Danger), 10.f);

			SetContent(Frame(LOCTEXT("Title", "Pause"), Body, SNew(SBox), HAlign_Center, 460.f));
		}
	};
}

namespace HorizonScreens
{
	TSharedRef<SWidget> HUD(UHorizonUISubsystem& UI) { return MakeHUD(UI); }
	TSharedRef<SHorizonScreen> Pause(UHorizonUISubsystem& UI) { return SNew(SPause, &UI); }
}

#undef LOCTEXT_NAMESPACE
