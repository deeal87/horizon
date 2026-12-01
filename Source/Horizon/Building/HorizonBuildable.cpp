// HORIZON – Islands of Tomorrow
#include "Building/HorizonBuildable.h"

#include "Components/StaticMeshComponent.h"
#include "Core/HorizonGameData.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/HorizonCrafting.h"
#include "Inventory/HorizonInventoryComponent.h"
#include "TimerManager.h"
#include "UI/HorizonScreens.h"
#include "UI/HorizonUISubsystem.h"
#include "Net/UnrealNetwork.h"
#include "SaveSystem/HorizonWorldStateSubsystem.h"
#include "World/HorizonVisuals.h"

AHorizonBuildable::AHorizonBuildable()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(true);
	NetDormancy = DORM_DormantAll;
	SetNetUpdateFrequency(5.f);
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void AHorizonBuildable::InitBuildable(const FGameplayTag& InId, const FString& InOwnerPlayerId)
{
	BuildableId = InId;
	OwnerPlayerId = InOwnerPlayerId;
	PersistentId = FGuid::NewGuid();
}

const FHorizonBuildableDef* AHorizonBuildable::GetDef() const
{
	return UHorizonGameData::Get().FindBuildable(BuildableId);
}

const FHorizonRecipeDef* AHorizonBuildable::GetProductionRecipe() const
{
	const FHorizonBuildableDef* Def = GetDef();
	return Def && Def->ProductionRecipe.IsValid() ? UHorizonGameData::Get().FindRecipe(Def->ProductionRecipe) : nullptr;
}

void AHorizonBuildable::BeginPlay()
{
	Super::BeginPlay();
	RebuildVisuals();
	if (HasAuthority())
	{
		UHorizonWorldStateSubsystem::Register(this);
		if (GetProductionRecipe())
		{
			GetWorldTimerManager().SetTimer(ProductionTimer, FTimerDelegate::CreateWeakLambda(this, [this] { TickProduction(ProductionTickInterval); }),
				ProductionTickInterval, true);
			TickProduction(0.f);
		}
	}
}

void AHorizonBuildable::OnStateRestored()
{
	RebuildVisuals();
}

void AHorizonBuildable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AHorizonBuildable, BuildableId);
	DOREPLIFETIME(AHorizonBuildable, bProductionEnabled);
	DOREPLIFETIME(AHorizonBuildable, ProductionState);
	DOREPLIFETIME(AHorizonBuildable, CycleEndServerTime);
}

// ---------------------------------------------------------------- Station interaction

#define LOCTEXT_NAMESPACE "HorizonBuildable"

FText AHorizonBuildable::GetInteractionText() const
{
	const FHorizonBuildableDef* Def = GetDef();
	return Def ? FText::Format(LOCTEXT("Use", "{0} benutzen"), Def->DisplayName) : FText::GetEmpty();
}

#undef LOCTEXT_NAMESPACE

bool AHorizonBuildable::CanInteract(const APawn*) const
{
	const FHorizonBuildableDef* Def = GetDef();
	return Def && Def->IsStation();
}

bool AHorizonBuildable::InteractLocally(APawn* InstigatorPawn)
{
	const APlayerController* PC = InstigatorPawn ? Cast<APlayerController>(InstigatorPawn->GetController()) : nullptr;
	UHorizonUISubsystem* UI = PC && PC->IsLocalController() ? ULocalPlayer::GetSubsystem<UHorizonUISubsystem>(PC->GetLocalPlayer()) : nullptr;
	if (!UI || !CanInteract(InstigatorPawn))
	{
		return false;
	}
	UI->PushScreen(HorizonScreens::Station(*UI, this));
	return true;
}

// ---------------------------------------------------------------- Production (server)

namespace
{
	double ServerNow(const UWorld* World)
	{
		const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
		return GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	}

	void AddAll(UHorizonInventoryComponent& Storage, TConstArrayView<FHorizonItemStack> Stacks)
	{
		for (const FHorizonItemStack& S : Stacks)
		{
			Storage.AddItem(S.ItemId, S.Count, /*bNotifyOwner*/ false);
		}
	}
}

float AHorizonBuildable::GetProductionProgress() const
{
	const FHorizonRecipeDef* Recipe = GetProductionRecipe();
	if (!Recipe || ProductionState != EHorizonProductionState::Working)
	{
		return 0.f;
	}
	const double Remaining = CycleEndServerTime - ServerNow(GetWorld());
	return FMath::Clamp(1.f - float(Remaining / Recipe->Seconds), 0.f, 1.f);
}

void AHorizonBuildable::SetProductionEnabled(bool bEnabled)
{
	if (!HasAuthority() || bProductionEnabled == bEnabled)
	{
		return;
	}
	FlushNetDormancy();
	bProductionEnabled = bEnabled;
	TickProduction(0.f);
}

void AHorizonBuildable::SetProductionState(EHorizonProductionState NewState)
{
	if (ProductionState != NewState)
	{
		FlushNetDormancy();
		ProductionState = NewState;
		if (NewState == EHorizonProductionState::Working)
		{
			CycleEndServerTime = ServerNow(GetWorld()) + CycleRemaining; // also correct after pause / load
		}
	}
}

void AHorizonBuildable::StartProduction()
{
	const FHorizonRecipeDef* Recipe = GetProductionRecipe();
	UHorizonInventoryComponent* Storage = HorizonCrafting::GetSettlementStorage(GetWorld());
	if (!Recipe || !Storage || !Storage->RemoveItems(HorizonCrafting::Normalize(Recipe->Inputs)))
	{
		SetProductionState(EHorizonProductionState::WaitingForInput);
		return;
	}
	CycleRemaining = Recipe->Seconds;
	if (ProductionState == EHorizonProductionState::Working)
	{
		FlushNetDormancy();
		CycleEndServerTime = ServerNow(GetWorld()) + CycleRemaining; // back-to-back cycle
	}
	SetProductionState(EHorizonProductionState::Working);
}

void AHorizonBuildable::TickProduction(float DeltaSeconds)
{
	const FHorizonRecipeDef* Recipe = GetProductionRecipe();
	UHorizonInventoryComponent* Storage = HorizonCrafting::GetSettlementStorage(GetWorld());
	if (!HasAuthority() || !Recipe || !Storage)
	{
		return;
	}
	if (!bProductionEnabled)
	{
		SetProductionState(EHorizonProductionState::Paused); // a running cycle keeps its remaining time
		return;
	}
	if (bOutputPending)
	{
		if (!Storage->CanAdd(Recipe->Outputs))
		{
			SetProductionState(EHorizonProductionState::StorageFull);
			return;
		}
		AddAll(*Storage, Recipe->Outputs);
		bOutputPending = false;
	}
	if (CycleRemaining > 0.f)
	{
		CycleRemaining -= DeltaSeconds;
		if (CycleRemaining > 0.f)
		{
			SetProductionState(EHorizonProductionState::Working);
			return;
		}
		CycleRemaining = 0.f;
		if (!Storage->CanAdd(Recipe->Outputs))
		{
			bOutputPending = true;
			SetProductionState(EHorizonProductionState::StorageFull);
			return;
		}
		AddAll(*Storage, Recipe->Outputs);
	}
	StartProduction();
}

void AHorizonBuildable::Relocate(const FTransform& NewTransform)
{
	FlushNetDormancy();
	SetActorTransform(NewTransform, false, nullptr, ETeleportType::TeleportPhysics);
}

void AHorizonBuildable::RebuildVisuals()
{
	if (const FHorizonBuildableDef* Def = GetDef())
	{
		HorizonVisuals::BuildParts(this, Root, Def->Parts, Parts);
	}
}

AHorizonBuildPreview::AHorizonBuildPreview()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetActorEnableCollision(false);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AHorizonBuildPreview::ShowBuildable(const FHorizonBuildableDef& Def)
{
	if (ShownId == Def.Id)
	{
		return;
	}
	ShownId = Def.Id;
	ValidState = -1;
	HorizonVisuals::BuildParts(this, GetRootComponent(), Def.Parts, Parts, HorizonVisuals::ECollisionMode::None);
	for (UStaticMeshComponent* Part : Parts)
	{
		Part->SetCastShadow(false);
	}
}

void AHorizonBuildPreview::SetValid(bool bValid)
{
	if (ValidState != int8(bValid))
	{
		ValidState = int8(bValid);
		HorizonVisuals::TintParts(Parts, bValid ? FLinearColor(0.25f, 0.95f, 0.55f) : FLinearColor(1.f, 0.3f, 0.25f));
	}
}
