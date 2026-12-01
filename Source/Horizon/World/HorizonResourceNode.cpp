// HORIZON – Islands of Tomorrow
#include "World/HorizonResourceNode.h"

#include "Components/StaticMeshComponent.h"
#include "Core/HorizonGameData.h"
#include "Inventory/HorizonInventoryComponent.h"
#include "Net/UnrealNetwork.h"
#include "SaveSystem/HorizonWorldStateSubsystem.h"
#include "TimerManager.h"
#include "World/HorizonVisuals.h"

#define LOCTEXT_NAMESPACE "HorizonResourceNode"

AHorizonResourceNode::AHorizonResourceNode()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	NetDormancy = DORM_DormantAll;
	SetNetUpdateFrequency(2.f);
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Visual"));
	VisualRoot->SetupAttachment(Root);
}

void AHorizonResourceNode::InitNode(const FGameplayTag& InNodeType, const FGuid& InId)
{
	NodeType = InNodeType;
	PersistentId = InId;
	const FHorizonResourceNodeDef* Def = GetDef();
	RemainingHits = Def ? Def->Hits : 0;
}

const FHorizonResourceNodeDef* AHorizonResourceNode::GetDef() const
{
	return UHorizonGameData::Get().FindNode(NodeType);
}

void AHorizonResourceNode::BeginPlay()
{
	Super::BeginPlay();
	RefreshVisuals();
	if (HasAuthority())
	{
		UHorizonWorldStateSubsystem::Register(this);
	}
}

void AHorizonResourceNode::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AHorizonResourceNode, NodeType);
	DOREPLIFETIME(AHorizonResourceNode, RemainingHits);
}

FText AHorizonResourceNode::GetInteractionText() const
{
	const FHorizonResourceNodeDef* Def = GetDef();
	return FText::Format(LOCTEXT("Harvest", "{0} abbauen"), Def ? Def->DisplayName : FText::GetEmpty());
}

bool AHorizonResourceNode::CanInteract(const APawn*) const
{
	return !IsDepleted();
}

void AHorizonResourceNode::Interact(APawn* InstigatorPawn)
{
	const FHorizonResourceNodeDef* Def = GetDef();
	UHorizonInventoryComponent* Inventory = InstigatorPawn ? InstigatorPawn->FindComponentByClass<UHorizonInventoryComponent>() : nullptr;
	if (!HasAuthority() || !Def || !Inventory || IsDepleted())
	{
		return;
	}
	// Carrying the matching tool (e.g. axe for trees) adds bonus yield.
	const int32 Yield = Def->YieldPerHit + (Def->ToolItem.IsValid() && Inventory->GetCount(Def->ToolItem) > 0 ? Def->ToolBonusYield : 0);
	if (Inventory->AddItem(Def->YieldItem, Yield) <= 0)
	{
		return; // Inventory full: node keeps its resources.
	}
	--RemainingHits;
	if (IsDepleted())
	{
		RegrowRemaining = Def->RegrowSeconds;
		ScheduleRegrow();
	}
	FlushNetDormancy();
	RefreshVisuals();
}

void AHorizonResourceNode::OnPreSave()
{
	if (!IsDepleted())
	{
		RegrowRemaining = 0.f;
	}
	else if (GetWorldTimerManager().IsTimerActive(RegrowTimer))
	{
		RegrowRemaining = GetWorldTimerManager().GetTimerRemaining(RegrowTimer);
	}
}

void AHorizonResourceNode::OnStateRestored()
{
	if (IsDepleted())
	{
		ScheduleRegrow();
	}
	FlushNetDormancy();
	RefreshVisuals();
}

void AHorizonResourceNode::ScheduleRegrow()
{
	GetWorldTimerManager().SetTimer(RegrowTimer, this, &AHorizonResourceNode::Regrow, FMath::Max(RegrowRemaining, 0.1f), false);
}

void AHorizonResourceNode::Regrow()
{
	const FHorizonResourceNodeDef* Def = GetDef();
	RemainingHits = Def ? Def->Hits : 1;
	RegrowRemaining = 0.f;
	FlushNetDormancy();
	RefreshVisuals();
}

void AHorizonResourceNode::OnRep_State()
{
	RefreshVisuals();
}

void AHorizonResourceNode::RefreshVisuals()
{
	const FHorizonResourceNodeDef* Def = GetDef();
	if (!Def)
	{
		return;
	}
	if (!bVisualsBuilt)
	{
		HorizonVisuals::BuildParts(this, VisualRoot, Def->Parts, Parts);
		bVisualsBuilt = true;
	}
	// Depleted nodes shrink to a stump: readable state without extra assets.
	const float Fill = Def->Hits > 0 ? float(RemainingHits) / float(Def->Hits) : 1.f;
	VisualRoot->SetRelativeScale3D(IsDepleted() ? FVector(0.6f, 0.6f, 0.18f) : FVector(FMath::Lerp(0.8f, 1.f, Fill)));
}

#undef LOCTEXT_NAMESPACE
