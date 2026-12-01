// HORIZON – Islands of Tomorrow
#include "Building/HorizonBuildComponent.h"

#include "Building/HorizonBuildable.h"
#include "Camera/CameraComponent.h"
#include "Character/HorizonCharacter.h"
#include "Character/HorizonInputSet.h"
#include "Core/HorizonGameData.h"
#include "EnhancedInputComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Inventory/HorizonCrafting.h"
#include "Inventory/HorizonInventoryComponent.h"
#include "Player/HorizonPlayerController.h"
#include "Player/HorizonPlayerState.h"
#include "World/HorizonIsland.h"

#define LOCTEXT_NAMESPACE "HorizonBuild"

namespace
{
	AHorizonCharacter* GetCharacter(const UActorComponent* C) { return Cast<AHorizonCharacter>(C->GetOwner()); }

	TArray<FHorizonItemStack> Refund(const FHorizonBuildableDef& Def)
	{
		TArray<FHorizonItemStack> Out;
		for (const FHorizonItemStack& S : Def.Cost)
		{
			if (const int32 N = FMath::FloorToInt32(S.Count * UHorizonBuildComponent::RefundFraction); N > 0)
			{
				Out.Add({S.ItemId, N});
			}
		}
		return Out;
	}
}

UHorizonBuildComponent::UHorizonBuildComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true);
}

void UHorizonBuildComponent::BindInput(UEnhancedInputComponent& Input, const UHorizonInputSet& A)
{
	Input.BindAction(A.ToggleBuild, ETriggerEvent::Started, this, &UHorizonBuildComponent::OnToggle);
	Input.BindAction(A.BuildConfirm, ETriggerEvent::Started, this, &UHorizonBuildComponent::OnConfirm);
	Input.BindAction(A.BuildCancel, ETriggerEvent::Started, this, &UHorizonBuildComponent::OnCancel);
	Input.BindAction(A.BuildRotate, ETriggerEvent::Triggered, this, &UHorizonBuildComponent::OnRotate);
	Input.BindAction(A.BuildCycle, ETriggerEvent::Started, this, &UHorizonBuildComponent::OnCycle);
	Input.BindAction(A.BuildGrid, ETriggerEvent::Started, this, &UHorizonBuildComponent::OnToggleGrid);
	Input.BindAction(A.BuildDemolish, ETriggerEvent::Started, this, &UHorizonBuildComponent::OnDemolish);
	Input.BindAction(A.BuildRelocate, ETriggerEvent::Started, this, &UHorizonBuildComponent::OnRelocate);
}

const FHorizonBuildableDef* UHorizonBuildComponent::GetSelectedDef() const
{
	if (const AHorizonBuildable* Target = RelocateTarget.Get())
	{
		return Target->GetDef();
	}
	const TArray<FHorizonBuildableDef>& All = UHorizonGameData::Get().Buildables;
	return All.IsValidIndex(SelectedIndex) ? &All[SelectedIndex] : nullptr;
}

void UHorizonBuildComponent::SetBuildMode(bool bEnabled)
{
	bBuildMode = bEnabled;
	RelocateTarget.Reset();
	SetComponentTickEnabled(bEnabled);
	if (AHorizonCharacter* Character = GetCharacter(this))
	{
		Character->SetCameraMode(bEnabled);
	}
	if (bEnabled && !Preview)
	{
		FActorSpawnParameters Params;
		Params.Owner = GetOwner();
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Preview = GetWorld()->SpawnActor<AHorizonBuildPreview>(Params);
	}
	if (Preview)
	{
		Preview->SetActorHiddenInGame(!bEnabled);
	}
}

void UHorizonBuildComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Preview)
	{
		Preview->Destroy();
		Preview = nullptr;
	}
	Super::EndPlay(Reason);
}

void UHorizonBuildComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UpdatePreview();
}

bool UHorizonBuildComponent::TraceAim(FHitResult& OutHit, const AActor* ExtraIgnore) const
{
	const AHorizonCharacter* Character = GetCharacter(this);
	if (!Character)
	{
		return false;
	}
	const UCameraComponent* Camera = Character->GetCamera();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HorizonBuildAim), false, Character);
	Params.AddIgnoredActor(Preview);
	Params.AddIgnoredActor(ExtraIgnore);
	const FVector Start = Camera->GetComponentLocation();
	return GetWorld()->LineTraceSingleByChannel(OutHit, Start, Start + Camera->GetForwardVector() * (MaxBuildDistance + 800.f), ECC_Visibility, Params);
}

AHorizonBuildable* UHorizonBuildComponent::TraceBuildable() const
{
	FHitResult Hit;
	return TraceAim(Hit, nullptr) ? Cast<AHorizonBuildable>(Hit.GetActor()) : nullptr;
}

bool UHorizonBuildComponent::ValidatePlacement(const UWorld* World, const FHorizonBuildableDef& Def, FTransform& InOut,
	const AActor* Builder, const AActor* Ignore, FText& OutReason)
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HorizonBuildValidate), false, Builder);
	Params.AddIgnoredActor(Ignore);

	// Ground: trace down through the requested location.
	const FVector Loc = InOut.GetLocation();
	FHitResult Ground;
	if (!World->LineTraceSingleByChannel(Ground, Loc + FVector(0, 0, 400), Loc - FVector(0, 0, 600), ECC_Visibility, Params)
		|| !Cast<AHorizonIsland>(Ground.GetActor()))
	{
		OutReason = LOCTEXT("NoGround", "Kein fester Untergrund");
		return false;
	}
	InOut.SetLocation(Ground.ImpactPoint);
	if (FMath::RadiansToDegrees(FMath::Acos(Ground.ImpactNormal.Z)) > Def.MaxSlopeDegrees)
	{
		OutReason = LOCTEXT("TooSteep", "Zu steil");
		return false;
	}
	if (Ground.ImpactPoint.Z < AHorizonIsland::SeaLevel + 25.f)
	{
		OutReason = LOCTEXT("Water", "Zu nah am Wasser");
		return false;
	}
	if (Builder && FVector::Dist(Builder->GetActorLocation(), Ground.ImpactPoint) > MaxBuildDistance)
	{
		OutReason = LOCTEXT("TooFar", "Zu weit entfernt");
		return false;
	}

	// Footprint: slightly lifted and shrunk so touching neighbours and terrain bumps are allowed.
	const FVector Half = Def.HalfExtent * FVector(0.95f, 0.95f, 1.f) - FVector(0, 0, 10.f);
	const FVector Center = InOut.TransformPosition(FVector(0, 0, Def.HalfExtent.Z + 10.f));
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams OverlapParams(SCENE_QUERY_STAT(HorizonBuildOverlap), false);
	OverlapParams.AddIgnoredActor(Ignore);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Center, InOut.GetRotation(), Objects, FCollisionShape::MakeBox(Half), OverlapParams);
	for (const FOverlapResult& O : Overlaps)
	{
		if (O.GetActor() && !O.GetActor()->IsA<AHorizonIsland>())
		{
			OutReason = O.GetActor()->IsA<APawn>() ? LOCTEXT("Blocked", "Spieler im Weg") : LOCTEXT("Occupied", "Platz ist belegt");
			return false;
		}
	}
	return true;
}

void UHorizonBuildComponent::UpdatePreview()
{
	const FHorizonBuildableDef* Def = GetSelectedDef();
	AHorizonCharacter* Character = GetCharacter(this);
	FHitResult Hit;
	if (!Def || !Preview || !Character || !TraceAim(Hit, RelocateTarget.Get()))
	{
		bPlacementValid = false;
		InvalidReason = LOCTEXT("NoTarget", "Ziel auswählen");
		if (Preview)
		{
			Preview->SetActorHiddenInGame(true);
		}
		return;
	}

	FVector Loc = Hit.ImpactPoint;
	float Yaw = PreviewYaw;
	if (bGrid)
	{
		Loc.X = FMath::GridSnap(Loc.X, double(Def->GridSize));
		Loc.Y = FMath::GridSnap(Loc.Y, double(Def->GridSize));
		Yaw = FMath::GridSnap(Yaw, 90.f);
	}
	PreviewTransform = FTransform(FRotator(0, Yaw, 0), Loc);
	bPlacementValid = ValidatePlacement(GetWorld(), *Def, PreviewTransform, Character, RelocateTarget.Get(), InvalidReason);
	if (bPlacementValid && !IsRelocating() && !HorizonCrafting::CanAfford(Def->Cost, Character->GetInventory(), HorizonCrafting::GetSettlementStorage(GetWorld())))
	{
		bPlacementValid = false;
		InvalidReason = LOCTEXT("NoResources", "Nicht genug Ressourcen");
	}

	Preview->SetActorHiddenInGame(false);
	Preview->ShowBuildable(*Def);
	Preview->SetActorTransform(PreviewTransform);
	Preview->SetValid(bPlacementValid);
}

// ---------------------------------------------------------------- Input

void UHorizonBuildComponent::OnToggle() { SetBuildMode(!bBuildMode); }
void UHorizonBuildComponent::OnToggleGrid() { bGrid = !bGrid; }

void UHorizonBuildComponent::OnCancel()
{
	if (IsRelocating())
	{
		RelocateTarget.Reset();
	}
	else if (bBuildMode)
	{
		SetBuildMode(false);
	}
}

void UHorizonBuildComponent::OnRotate(const FInputActionValue& Value)
{
	if (!bBuildMode)
	{
		return;
	}
	// Discrete steps with key-repeat feel for held keys/bumpers.
	const float Now = GetWorld()->GetRealTimeSeconds();
	if (Now - LastRotateInputTime < 0.15f)
	{
		return;
	}
	LastRotateInputTime = Now;
	PreviewYaw = FRotator::NormalizeAxis(PreviewYaw + FMath::Sign(Value.Get<float>()) * (bGrid ? 90.f : 15.f));
}

void UHorizonBuildComponent::OnCycle(const FInputActionValue& Value)
{
	const int32 Num = UHorizonGameData::Get().Buildables.Num();
	if (!bBuildMode || IsRelocating() || Num == 0)
	{
		return;
	}
	SelectedIndex = (SelectedIndex + (Value.Get<float>() > 0.f ? 1 : -1) + Num) % Num;
}

void UHorizonBuildComponent::OnConfirm()
{
	if (!bBuildMode || !bPlacementValid)
	{
		return;
	}
	if (AHorizonBuildable* Target = RelocateTarget.Get())
	{
		ServerRelocate(Target, PreviewTransform);
		RelocateTarget.Reset();
	}
	else if (const FHorizonBuildableDef* Def = GetSelectedDef())
	{
		ServerPlace(Def->Id, PreviewTransform);
	}
}

void UHorizonBuildComponent::OnDemolish()
{
	if (AHorizonBuildable* Target = bBuildMode ? TraceBuildable() : nullptr)
	{
		ServerDemolish(Target);
	}
}

void UHorizonBuildComponent::OnRelocate()
{
	if (AHorizonBuildable* Target = bBuildMode ? TraceBuildable() : nullptr)
	{
		RelocateTarget = Target;
		PreviewYaw = Target->GetActorRotation().Yaw;
	}
}

// ---------------------------------------------------------------- Server

void UHorizonBuildComponent::ServerPlace_Implementation(FGameplayTag BuildableId, FTransform Transform)
{
	AHorizonCharacter* Character = GetCharacter(this);
	const FHorizonBuildableDef* Def = UHorizonGameData::Get().FindBuildable(BuildableId);
	FText Reason;
	if (!Character || !Def)
	{
		return;
	}
	Transform.SetScale3D(FVector::OneVector);
	if (!ValidatePlacement(GetWorld(), *Def, Transform, Character, nullptr, Reason))
	{
		ClientBuildFeedback(Reason, false);
		return;
	}
	if (!HorizonCrafting::Consume(Def->Cost, Character->GetInventory(), HorizonCrafting::GetSettlementStorage(GetWorld())))
	{
		ClientBuildFeedback(LOCTEXT("NoResources", "Nicht genug Ressourcen"), false);
		return;
	}

	const AHorizonPlayerState* PS = Character->GetPlayerState<AHorizonPlayerState>();
	AHorizonBuildable* Building = GetWorld()->SpawnActorDeferred<AHorizonBuildable>(AHorizonBuildable::StaticClass(), Transform,
		nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	Building->InitBuildable(BuildableId, PS ? PS->GetPersistentPlayerId() : FString());
	Building->FinishSpawning(Transform);
	ClientBuildFeedback(FText::Format(LOCTEXT("Placed", "{0} gebaut"), Def->DisplayName), true);
}

void UHorizonBuildComponent::ServerRelocate_Implementation(AHorizonBuildable* Target, FTransform Transform)
{
	AHorizonCharacter* Character = GetCharacter(this);
	const FHorizonBuildableDef* Def = Target ? Target->GetDef() : nullptr;
	FText Reason;
	if (!Character || !Def)
	{
		return;
	}
	Transform.SetScale3D(FVector::OneVector);
	if (FVector::Dist(Character->GetActorLocation(), Target->GetActorLocation()) > MaxBuildDistance + 500.f
		|| !ValidatePlacement(GetWorld(), *Def, Transform, Character, Target, Reason))
	{
		ClientBuildFeedback(Reason.IsEmpty() ? LOCTEXT("TooFar", "Zu weit entfernt") : Reason, false);
		return;
	}
	Target->Relocate(Transform);
	ClientBuildFeedback(FText::Format(LOCTEXT("Moved", "{0} versetzt"), Def->DisplayName), true);
}

void UHorizonBuildComponent::ServerDemolish_Implementation(AHorizonBuildable* Target)
{
	AHorizonCharacter* Character = GetCharacter(this);
	const FHorizonBuildableDef* Def = Target ? Target->GetDef() : nullptr;
	if (!Character || !Def || FVector::Dist(Character->GetActorLocation(), Target->GetActorLocation()) > MaxBuildDistance + 500.f)
	{
		return;
	}
	for (const FHorizonItemStack& S : Refund(*Def))
	{
		Character->GetInventory()->AddItem(S.ItemId, S.Count);
	}
	Target->Destroy();
	ClientBuildFeedback(FText::Format(LOCTEXT("Demolished", "{0} abgerissen"), Def->DisplayName), true);
}

void UHorizonBuildComponent::ClientBuildFeedback_Implementation(const FText& Message, bool bSuccess)
{
	if (AHorizonPlayerController* PC = Cast<AHorizonPlayerController>(GetCharacter(this) ? GetCharacter(this)->GetController() : nullptr))
	{
		PC->ShowToast(Message, !bSuccess);
	}
}

#undef LOCTEXT_NAMESPACE
