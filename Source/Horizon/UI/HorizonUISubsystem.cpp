// HORIZON – Islands of Tomorrow
#include "UI/HorizonUISubsystem.h"

#include "Core/HorizonGameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "UI/HorizonScreens.h"
#include "UI/HorizonStyle.h"
#include "UI/SHorizonScreen.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "HorizonUI"

APlayerController* UHorizonUISubsystem::GetPlayerController() const
{
	const ULocalPlayer* LP = GetLocalPlayer();
	return LP ? LP->GetPlayerController(LP->GetWorld()) : nullptr;
}

UGameInstance* UHorizonUISubsystem::GetGameInstance() const
{
	const ULocalPlayer* LP = GetLocalPlayer();
	return LP ? LP->GetGameInstance() : nullptr;
}

void UHorizonUISubsystem::Deinitialize()
{
	if (Root.IsValid())
	{
		if (ULocalPlayer* LP = GetLocalPlayer(); LP && LP->ViewportClient)
		{
			LP->ViewportClient->RemoveViewportWidgetForPlayer(LP, Root.ToSharedRef());
		}
	}
	Screens.Reset();
	Root.Reset();
	Super::Deinitialize();
}

void UHorizonUISubsystem::EnsureAttached()
{
	ULocalPlayer* LP = GetLocalPlayer();
	if (!LP || !LP->ViewportClient)
	{
		return;
	}
	if (!Root.IsValid())
	{
		SAssignNew(Root, SOverlay)
		+ SOverlay::Slot()[SAssignNew(HUDLayer, SOverlay).Visibility(EVisibility::SelfHitTestInvisible)]
		+ SOverlay::Slot()[SAssignNew(ScreenLayer, SOverlay)]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 120.f)
		[
			SAssignNew(ToastLayer, SVerticalBox).Visibility(EVisibility::HitTestInvisible)
		];
	}
	// Map loads clear viewport widgets; re-adding is idempotent.
	LP->ViewportClient->RemoveViewportWidgetForPlayer(LP, Root.ToSharedRef());
	LP->ViewportClient->AddViewportWidgetForPlayer(LP, Root.ToSharedRef(), 10);
}

void UHorizonUISubsystem::ResetLayers()
{
	Screens.Reset();
	HUDLayer->ClearChildren();
	ScreenLayer->ClearChildren();
	ToastLayer->ClearChildren();
}

void UHorizonUISubsystem::ShowMainMenu()
{
	bInGame = false;
	EnsureAttached();
	if (!Root.IsValid())
	{
		return;
	}
	ResetLayers();
	PushScreen(HorizonScreens::MainMenu(*this));

	FText Message;
	bool bOfferReconnect = false;
	UHorizonGameInstance* GI = Cast<UHorizonGameInstance>(GetGameInstance());
	if (GI && GI->ConsumePendingMenuMessage(Message, bOfferReconnect))
	{
		ShowMessage(LOCTEXT("Notice", "Hinweis"), Message,
			bOfferReconnect ? LOCTEXT("Reconnect", "Erneut verbinden") : FText::GetEmpty(),
			bOfferReconnect ? TFunction<void()>([GI] { GI->Reconnect(); }) : nullptr);
	}
}

void UHorizonUISubsystem::ShowGameHUD()
{
	bInGame = true;
	EnsureAttached();
	if (!Root.IsValid())
	{
		return;
	}
	ResetLayers();
	HUDLayer->AddSlot()[HorizonScreens::HUD(*this)];
	ApplyInputMode();
}

void UHorizonUISubsystem::PushScreen(const TSharedRef<SHorizonScreen>& Screen)
{
	EnsureAttached();
	if (!ScreenLayer.IsValid())
	{
		return;
	}
	for (const TSharedRef<SHorizonScreen>& Existing : Screens)
	{
		Existing->SetVisibility(EVisibility::Collapsed);
	}
	Screens.Add(Screen);
	ScreenLayer->AddSlot()[Screen];
	Screen->PlayIntro();
	ApplyInputMode();
}

void UHorizonUISubsystem::PopScreen()
{
	const int32 Keep = bInGame ? 0 : 1; // the main menu is the menu's root
	if (Screens.Num() <= Keep)
	{
		return;
	}
	ScreenLayer->RemoveSlot(Screens.Pop());
	if (Screens.Num() > 0)
	{
		Screens.Last()->SetVisibility(EVisibility::Visible);
		Screens.Last()->PlayIntro();
	}
	ApplyInputMode();
}

void UHorizonUISubsystem::ClearScreens()
{
	while (Screens.Num() > (bInGame ? 0 : 1))
	{
		PopScreen();
	}
}

void UHorizonUISubsystem::TogglePauseMenu()
{
	if (!bInGame)
	{
		return;
	}
	if (Screens.Num() > 0)
	{
		PopScreen();
	}
	else
	{
		PushScreen(HorizonScreens::Pause(*this));
	}
}

namespace
{
	TSharedPtr<SWidget> FindFocusable(const TSharedRef<SWidget>& Widget, bool bIncludeSelf = true)
	{
		if (bIncludeSelf && Widget->SupportsKeyboardFocus() && Widget->GetVisibility().IsVisible())
		{
			return Widget;
		}
		FChildren* Children = Widget->GetChildren();
		for (int32 I = 0; Children && I < Children->Num(); ++I)
		{
			if (TSharedPtr<SWidget> Found = FindFocusable(Children->GetChildAt(I)))
			{
				return Found;
			}
		}
		return nullptr;
	}
}

void UHorizonUISubsystem::ApplyInputMode()
{
	APlayerController* PC = GetPlayerController();
	if (!PC)
	{
		return;
	}
	if (Screens.Num() > 0)
	{
		// Screens hand out layout wrappers; gamepad navigation needs the actual focusable widget inside.
		const TSharedPtr<SWidget> Preferred = Screens.Last()->GetInitialFocus();
		TSharedPtr<SWidget> Focus = Preferred.IsValid() ? FindFocusable(Preferred.ToSharedRef()) : nullptr;
		if (!Focus.IsValid())
		{
			Focus = FindFocusable(Screens.Last(), /*bIncludeSelf*/ false);
		}
		if (!Focus.IsValid())
		{
			Focus = Screens.Last();
		}
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(Focus);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(true);
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
}

void UHorizonUISubsystem::ShowToast(const FText& Message, bool bError)
{
	if (!ToastLayer.IsValid())
	{
		return;
	}
	const HorizonUI::FStyle& S = HorizonUI::FStyle::Get();
	if (ToastLayer->NumSlots() >= 4)
	{
		ToastLayer->RemoveSlot(ToastLayer->GetChildren()->GetChildAt(0));
	}
	TSharedRef<SBorder> Toast = SNew(SBorder)
		.BorderImage(&S.PillBrush)
		.BorderBackgroundColor(bError ? S.Colors.Danger * FLinearColor(0.6f, 0.6f, 0.6f, 0.95f) : S.Colors.Panel)
		.Padding(FMargin(18.f, 10.f))
		[
			SNew(STextBlock).Text(Message).Font(HorizonUI::FStyle::Font(15, true)).ColorAndOpacity(S.Colors.Text)
		];
	ToastLayer->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f)[Toast];

	const TWeakPtr<SVerticalBox> WeakLayer = ToastLayer;
	const TWeakPtr<SBorder> WeakToast = Toast;
	Toast->RegisterActiveTimer(3.2f, FWidgetActiveTimerDelegate::CreateLambda([WeakLayer, WeakToast](double, float)
	{
		if (const TSharedPtr<SVerticalBox> Layer = WeakLayer.Pin(); Layer && WeakToast.IsValid())
		{
			Layer->RemoveSlot(WeakToast.Pin().ToSharedRef());
		}
		return EActiveTimerReturnType::Stop;
	}));
}

void UHorizonUISubsystem::ShowMessage(const FText& Title, const FText& Body, const FText& ActionLabel, TFunction<void()> Action)
{
	PushScreen(HorizonScreens::Message(*this, Title, Body, ActionLabel, MoveTemp(Action)));
}

#undef LOCTEXT_NAMESPACE
