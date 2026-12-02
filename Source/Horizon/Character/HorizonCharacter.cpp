// HORIZON – Islands of Tomorrow
#include "Character/HorizonCharacter.h"

#include "Building/HorizonBuildComponent.h"
#include "Camera/CameraComponent.h"
#include "Character/HorizonAppearanceComponent.h"
#include "Character/HorizonCharacterMovementComponent.h"
#include "Character/HorizonInputSet.h"
#include "Components/CapsuleComponent.h"
#include "Core/HorizonGameState.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Interaction/HorizonInteractable.h"
#include "Inventory/HorizonInventoryComponent.h"
#include "Player/HorizonPlayerController.h"
#include "Player/HorizonPlayerState.h"
#include "TimerManager.h"

namespace
{
	IHorizonInteractable* AsInteractable(AActor* Actor)
	{
		return Actor ? Cast<IHorizonInteractable>(Actor) : nullptr;
	}
}

AHorizonCharacter::AHorizonCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UHorizonCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // enabled only for the local player (camera blend)

	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
	bUseControllerRotationYaw = false;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(GetRootComponent());
	CameraBoom->TargetArmLength = TargetArmLength;
	CameraBoom->SocketOffset = TargetSocketOffset;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 14.f;
	CameraBoom->ProbeSize = 14.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;
	Camera->SetFieldOfView(80.f);

	Appearance = CreateDefaultSubobject<UHorizonAppearanceComponent>(TEXT("Appearance"));
	Appearance->SetupAttachment(GetRootComponent());

	Inventory = CreateDefaultSubobject<UHorizonInventoryComponent>(TEXT("Inventory"));
	Build = CreateDefaultSubobject<UHorizonBuildComponent>(TEXT("Build"));
}

UHorizonCharacterMovementComponent* AHorizonCharacter::GetHorizonMovement() const
{
	return CastChecked<UHorizonCharacterMovementComponent>(GetCharacterMovement());
}

void AHorizonCharacter::BeginPlay()
{
	Super::BeginPlay();
	RefreshAppearanceFromPlayerState();
	// A client can receive its pawn before the island is built locally: hold movement until it exists.
	if (AHorizonGameState* GS = GetWorld()->GetGameState<AHorizonGameState>(); GS && !GS->IsWorldReady())
	{
		GetCharacterMovement()->DisableMovement();
		GS->OnWorldReady.AddUObject(this, &AHorizonCharacter::HandleWorldReady);
	}
	if (IsLocallyControlled())
	{
		GetWorldTimerManager().SetTimer(FocusTimer, this, &AHorizonCharacter::UpdateFocus, 1.f / 15.f, true);
		SetActorTickEnabled(true);
	}
}

void AHorizonCharacter::HandleWorldReady()
{
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
}

void AHorizonCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Alpha = FMath::Clamp(DeltaSeconds * 6.f, 0.f, 1.f);
	CameraBoom->TargetArmLength = FMath::Lerp(CameraBoom->TargetArmLength, TargetArmLength, Alpha);
	CameraBoom->SocketOffset = FMath::Lerp(CameraBoom->SocketOffset, TargetSocketOffset, Alpha);
}

void AHorizonCharacter::SetCameraMode(bool bOverview)
{
	TargetArmLength = bOverview ? 720.f : 380.f;
	TargetSocketOffset = bOverview ? FVector(0.f, 40.f, 220.f) : FVector(0.f, 55.f, 55.f);
}

void AHorizonCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	RefreshAppearanceFromPlayerState();
}

void AHorizonCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	RefreshAppearanceFromPlayerState();
}

void AHorizonCharacter::RefreshAppearanceFromPlayerState()
{
	if (const AHorizonPlayerState* PS = GetPlayerState<AHorizonPlayerState>())
	{
		ApplyAppearance(PS->GetAppearance());
	}
}

void AHorizonCharacter::ApplyAppearance(const FHorizonAppearance& InAppearance)
{
	Appearance->ApplyAppearance(InAppearance);
}

void AHorizonCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	const AHorizonPlayerController* PC = Cast<AHorizonPlayerController>(GetController());
	const UHorizonInputSet* S = PC ? PC->GetInputSet() : nullptr;
	if (!S)
	{
		return;
	}

	Input->BindAction(S->Move, ETriggerEvent::Triggered, this, &AHorizonCharacter::OnMove);
	Input->BindAction(S->Look, ETriggerEvent::Triggered, this, &AHorizonCharacter::OnLook);
	Input->BindAction(S->Jump, ETriggerEvent::Started, this, &ACharacter::Jump);
	Input->BindAction(S->Jump, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	Input->BindAction(S->Sprint, ETriggerEvent::Started, this, &AHorizonCharacter::OnSprintStarted);
	Input->BindAction(S->Sprint, ETriggerEvent::Completed, this, &AHorizonCharacter::OnSprintCompleted);
	Input->BindAction(S->Interact, ETriggerEvent::Started, this, &AHorizonCharacter::OnInteract);
	Input->BindAction(S->Emote, ETriggerEvent::Started, this, &AHorizonCharacter::OnEmote);
	Build->BindInput(*Input, *S);
}

void AHorizonCharacter::OnMove(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (!Controller || Axis.IsNearlyZero())
	{
		return;
	}
	const FRotator Yaw(0.f, Controller->GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Axis.X);
}

void AHorizonCharacter::OnLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(-Axis.Y);
}

void AHorizonCharacter::OnSprintStarted() { GetHorizonMovement()->SetSprinting(true); }
void AHorizonCharacter::OnSprintCompleted() { GetHorizonMovement()->SetSprinting(false); }

void AHorizonCharacter::UpdateFocus()
{
	AActor* NewFocus = nullptr;
	if (!Build->IsBuildModeActive())
	{
		const FVector Start = Camera->GetComponentLocation();
		const FVector Dir = Camera->GetForwardVector();
		// Start the probe at the character so objects between camera and player are ignored.
		const float ToPawn = FVector::DotProduct(GetActorLocation() - Start, Dir);
		const FVector From = Start + Dir * FMath::Max(ToPawn, 0.f);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(HorizonFocus), false, this);
		if (GetWorld()->SweepSingleByChannel(Hit, From, From + Dir * InteractRange, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(18.f), Params))
		{
			IHorizonInteractable* Target = AsInteractable(Hit.GetActor());
			NewFocus = Target && Target->CanInteract(this) ? Hit.GetActor() : nullptr;
		}
	}
	FocusedActor = NewFocus;
}

void AHorizonCharacter::OnInteract()
{
	AActor* Target = FocusedActor.Get();
	IHorizonInteractable* Interactable = AsInteractable(Target);
	if (!Interactable || Build->IsBuildModeActive())
	{
		return;
	}
	if (Interactable->IsLocalInteraction())
	{
		Interactable->InteractLocal(this); // e.g. opens the workbench or storage screen
	}
	else
	{
		ServerInteract(Target);
	}
}

void AHorizonCharacter::ServerInteract_Implementation(AActor* Target)
{
	// Server-side validation: range, rate limit, capability.
	constexpr float MinInterval = 0.22f;
	const float Now = GetWorld()->GetTimeSeconds();
	IHorizonInteractable* Interactable = AsInteractable(Target);
	if (!Interactable || Interactable->IsLocalInteraction() || Now - LastServerInteractTime < MinInterval)
	{
		return;
	}
	const float Reach = InteractRange + Target->GetSimpleCollisionRadius() + 150.f;
	if (FVector::DistSquared(Target->GetActorLocation(), GetActorLocation()) > FMath::Square(Reach) || !Interactable->CanInteract(this))
	{
		return;
	}
	LastServerInteractTime = Now;
	Interactable->Interact(this);
	MulticastPlayAction(TEXT("Harvest"));
}

void AHorizonCharacter::MulticastPlayAction_Implementation(FName Action)
{
	Appearance->PlayAction(Action);
}

void AHorizonCharacter::OnEmote()
{
	ServerEmote();
}

void AHorizonCharacter::ServerEmote_Implementation()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastEmoteTime > 1.5f)
	{
		LastEmoteTime = Now;
		MulticastPlayAction(TEXT("Wave"));
	}
}
