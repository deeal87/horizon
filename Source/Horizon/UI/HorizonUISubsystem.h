// HORIZON – Islands of Tomorrow
#pragma once

#include "Subsystems/LocalPlayerSubsystem.h"
#include "HorizonUISubsystem.generated.h"

class SHorizonScreen;
class SOverlay;
class SVerticalBox;
class SWidget;

/**
 * Per-local-player UI host: HUD layer, screen stack, toasts and dialogs on one viewport overlay.
 * Owns input mode switching (game vs. UI) so screens never fiddle with the controller.
 */
UCLASS()
class HORIZON_API UHorizonUISubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	void ShowMainMenu();
	void ShowGameHUD();

	void PushScreen(const TSharedRef<SHorizonScreen>& Screen);
	void PopScreen();
	void ClearScreens();
	bool HasScreens() const { return Screens.Num() > 0; }

	void TogglePauseMenu();
	void ShowToast(const FText& Message, bool bError = false);

	/** Modal message with an optional secondary action. */
	void ShowMessage(const FText& Title, const FText& Body, const FText& ActionLabel = FText::GetEmpty(), TFunction<void()> Action = nullptr);

	APlayerController* GetPlayerController() const;
	UGameInstance* GetGameInstance() const;

	virtual void Deinitialize() override;

private:
	void EnsureAttached();
	void ApplyInputMode();
	void ResetLayers();

	TSharedPtr<SOverlay> Root;
	TSharedPtr<SOverlay> HUDLayer;
	TSharedPtr<SOverlay> ScreenLayer;
	TSharedPtr<SVerticalBox> ToastLayer;
	TArray<TSharedRef<SHorizonScreen>> Screens;
	bool bInGame = false;
};
