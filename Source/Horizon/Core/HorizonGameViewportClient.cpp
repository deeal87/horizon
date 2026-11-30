// HORIZON – Islands of Tomorrow
#include "Core/HorizonGameViewportClient.h"

#include "Core/HorizonGameMode.h"
#include "Engine/World.h"
#include "SaveSystem/HorizonSaveSubsystem.h"

void UHorizonGameViewportClient::CloseRequested(FViewport* InViewport)
{
	if (UWorld* MyWorld = GetWorld())
	{
		if (AHorizonGameMode* GM = MyWorld->GetAuthGameMode<AHorizonGameMode>())
		{
			GM->SaveWorld(EHorizonSaveReason::AppClose, /*bBlocking*/ true);
		}
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UHorizonSaveSubsystem* Saves = GI->GetSubsystem<UHorizonSaveSubsystem>())
		{
			Saves->FlushPendingWrites();
		}
	}
	Super::CloseRequested(InViewport);
}
