// HORIZON – Islands of Tomorrow
#include "Player/HorizonPlayerController.h"

#include "Character/HorizonInputSet.h"
#include "Core/HorizonGameInstance.h"
#include "Core/HorizonGameMode.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Player/HorizonPlayerState.h"
#include "SaveSystem/HorizonSaveSubsystem.h"
#include "UI/HorizonUISubsystem.h"

#define LOCTEXT_NAMESPACE "HorizonPlayerController"

void AHorizonPlayerController::ReceivedPlayer()
{
	Super::ReceivedPlayer();
	if (!IsLocalPlayerController())
	{
		return;
	}
	if (!InputSet)
	{
		InputSet = UHorizonInputSet::CreateDefault(this);
	}

	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Input->AddMappingContext(InputSet->Context, 0);
	}
	if (UHorizonSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<UHorizonSaveSubsystem>())
	{
		ServerSubmitProfile(Saves->GetActiveProfile().Appearance);
	}
	if (UHorizonUISubsystem* UI = ULocalPlayer::GetSubsystem<UHorizonUISubsystem>(GetLocalPlayer()))
	{
		UI->ShowGameHUD();
	}
}

void AHorizonPlayerController::SetupInputComponent()
{
	// Input set must exist before the pawn binds its actions.
	if (!InputSet)
	{
		InputSet = UHorizonInputSet::CreateDefault(this);
	}
	Super::SetupInputComponent();
	if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent))
	{
		Input->BindAction(InputSet->Pause, ETriggerEvent::Started, this, &AHorizonPlayerController::TogglePauseMenu);
	}
}

bool AHorizonPlayerController::ServerSubmitProfile_Validate(const FHorizonAppearance& Appearance)
{
	return Appearance.Name.Len() <= 256 && Appearance.Options.Num() <= 64 && Appearance.Colors.Num() <= 64;
}

void AHorizonPlayerController::ServerSubmitProfile_Implementation(const FHorizonAppearance& Appearance)
{
	if (AHorizonPlayerState* PS = GetPlayerState<AHorizonPlayerState>())
	{
		PS->SetAppearance(Appearance);
	}
}

void AHorizonPlayerController::ShowToast(const FText& Message, bool bError)
{
	if (IsLocalController())
	{
		if (UHorizonUISubsystem* UI = ULocalPlayer::GetSubsystem<UHorizonUISubsystem>(GetLocalPlayer()))
		{
			UI->ShowToast(Message, bError);
		}
	}
	else
	{
		ClientShowToast(Message, bError);
	}
}

void AHorizonPlayerController::ClientShowToast_Implementation(const FText& Message, bool bError)
{
	ShowToast(Message, bError);
}

void AHorizonPlayerController::ClientWorldClosing_Implementation(const FText& Reason)
{
	if (UHorizonGameInstance* GI = GetGameInstance<UHorizonGameInstance>())
	{
		GI->SetPendingMenuMessage(Reason, /*bOfferReconnect*/ false);
	}
}

void AHorizonPlayerController::ServerRequestSave_Implementation()
{
	const float Now = GetWorld()->GetRealTimeSeconds();
	if (Now - LastSaveRequestTime < 10.f)
	{
		ShowToast(LOCTEXT("SaveCooldown", "Bitte kurz warten…"), true);
		return;
	}
	LastSaveRequestTime = Now;
	if (AHorizonGameMode* GM = GetWorld()->GetAuthGameMode<AHorizonGameMode>())
	{
		GM->SaveWorld(EHorizonSaveReason::Manual);
	}
}

void AHorizonPlayerController::TogglePauseMenu()
{
	if (UHorizonUISubsystem* UI = ULocalPlayer::GetSubsystem<UHorizonUISubsystem>(GetLocalPlayer()))
	{
		UI->TogglePauseMenu();
	}
}

#undef LOCTEXT_NAMESPACE
