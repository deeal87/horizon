// HORIZON – Islands of Tomorrow
#pragma once

#include "GameFramework/Character.h"
#include "HorizonCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UHorizonAppearanceComponent;
class UHorizonInventoryComponent;
class UHorizonBuildComponent;
class UHorizonCharacterMovementComponent;
struct FInputActionValue;
struct FHorizonAppearance;

/** Third-person player avatar. Gameplay features live in components; this class wires input and camera. */
UCLASS()
class HORIZON_API AHorizonCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	explicit AHorizonCharacter(const FObjectInitializer& ObjectInitializer);

	UHorizonInventoryComponent* GetInventory() const { return Inventory; }
	UHorizonBuildComponent* GetBuild() const { return Build; }
	UHorizonCharacterMovementComponent* GetHorizonMovement() const;
	UCameraComponent* GetCamera() const { return Camera; }

	/** Interactable currently under the crosshair (local player only). */
	AActor* GetFocusedActor() const { return FocusedActor.Get(); }

	void ApplyAppearance(const FHorizonAppearance& Appearance);
	void RefreshAppearanceFromPlayerState();

	/** Server: plays a body action (Harvest, Hammer, Wave…) on every machine. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayAction(FName Action);

	/** Smoothly blends camera distance/offset (build mode uses a higher overview). */
	void SetCameraMode(bool bOverview);

	static constexpr float InteractRange = 450.f;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;

private:
	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnSprintStarted();
	void OnSprintCompleted();
	void OnInteract();
	void OnEmote();

	UFUNCTION(Server, Reliable)
	void ServerEmote();
	void UpdateFocus();
	void HandleWorldReady();

	UFUNCTION(Server, Reliable)
	void ServerInteract(AActor* Target);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UHorizonAppearanceComponent> Appearance;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UHorizonInventoryComponent> Inventory;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UHorizonBuildComponent> Build;

	TWeakObjectPtr<AActor> FocusedActor;
	FTimerHandle FocusTimer;
	float LastServerInteractTime = -1.f;
	float LastEmoteTime = -10.f;

	float TargetArmLength = 380.f;
	FVector TargetSocketOffset = FVector(0.f, 55.f, 55.f);
};
