// HORIZON – Islands of Tomorrow
#include "Player/HorizonPlayerController.h"

#include "Building/HorizonBuildable.h"
#include "Character/HorizonCharacter.h"
#include "Character/HorizonInputSet.h"
#include "Inventory/HorizonEconomy.h"
#include "Inventory/HorizonInventoryComponent.h"
#include "UI/HorizonScreens.h"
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
		Input->BindAction(InputSet->Crafting, ETriggerEvent::Started, this, &AHorizonPlayerController::OpenHandCrafting);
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

void AHorizonPlayerController::OpenCrafting(AActor* Station)
{
	if (UHorizonUISubsystem* UI = ULocalPlayer::GetSubsystem<UHorizonUISubsystem>(GetLocalPlayer()); UI && !UI->HasScreens())
	{
		UI->PushScreen(HorizonScreens::Crafting(*UI, Station));
	}
}

void AHorizonPlayerController::OpenStorage(AActor* StorageActor)
{
	if (UHorizonUISubsystem* UI = ULocalPlayer::GetSubsystem<UHorizonUISubsystem>(GetLocalPlayer()); UI && !UI->HasScreens())
	{
		UI->PushScreen(HorizonScreens::Storage(*UI, StorageActor));
	}
}

bool AHorizonPlayerController::IsNearStation(const AActor* Station, const FGameplayTag& BuildableId) const
{
	const AHorizonBuildable* Building = Cast<AHorizonBuildable>(Station);
	const APawn* MyPawn = GetPawn();
	return Building && MyPawn && Building->GetBuildableId() == BuildableId
		&& FVector::Dist(Building->GetActorLocation(), MyPawn->GetActorLocation()) <= StationRange;
}

void AHorizonPlayerController::ServerCraft_Implementation(FGameplayTag RecipeId, int32 Count, AActor* Station)
{
	const FHorizonRecipeDef* Recipe = UHorizonGameData::Get().FindRecipe(RecipeId);
	AHorizonCharacter* Character = GetPawn<AHorizonCharacter>();
	if (!Recipe || !Character || (Recipe->Station.IsValid() && !IsNearStation(Station, Recipe->Station)))
	{
		return;
	}
	int32 Crafted = 0;
	for (int32 I = 0; I < FMath::Clamp(Count, 1, 20) && HorizonEconomy::Pay(Character, Recipe->Inputs); ++I)
	{
		Character->GetInventory()->AddItem(Recipe->Output.ItemId, Recipe->Output.Count, false);
		++Crafted;
	}
	if (Crafted == 0)
	{
		ShowToast(LOCTEXT("CraftMissing", "Nicht genug Material"), true);
		return;
	}
	Character->MulticastPlayAction(TEXT("Hammer"));
	ShowToast(FText::Format(LOCTEXT("Crafted", "{0}× {1} hergestellt"), Crafted * Recipe->Output.Count,
		UHorizonGameData::Get().GetItemName(Recipe->Output.ItemId)));
}

void AHorizonPlayerController::ServerTransfer_Implementation(FGameplayTag ItemId, int32 Count, bool bToStorage, AActor* StorageActor)
{
	const AHorizonBuildable* Building = Cast<AHorizonBuildable>(StorageActor);
	const FHorizonBuildableDef* Def = Building ? Building->GetDef() : nullptr;
	UHorizonInventoryComponent* Pouch = HorizonEconomy::GetPouch(GetPawn());
	UHorizonInventoryComponent* Storage = HorizonEconomy::GetStorage(this);
	if (!Def || Def->Use != EHorizonBuildableUse::Storage || !IsNearStation(Building, Building->GetBuildableId()) || !Pouch || !Storage)
	{
		return;
	}
	UHorizonInventoryComponent* From = bToStorage ? Pouch : Storage;
	UHorizonInventoryComponent* To = bToStorage ? Storage : Pouch;
	const int32 Moving = FMath::Min(FMath::Max(Count, 1), From->GetCount(ItemId));
	if (Moving <= 0)
	{
		return;
	}
	const int32 Added = To->AddItem(ItemId, Moving, false); // respects MaxStack
	if (Added > 0)
	{
		FHorizonItemStack Moved;
		Moved.ItemId = ItemId;
		Moved.Count = Added;
		From->RemoveItems(MakeArrayView(&Moved, 1));
	}
}

#undef LOCTEXT_NAMESPACE
