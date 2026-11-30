// HORIZON – Islands of Tomorrow
#pragma once

#include "GameFramework/Actor.h"
#include "HorizonMenuStage.generated.h"

class UCameraComponent;
class UHorizonAppearanceComponent;
class UStaticMeshComponent;
struct FHorizonAppearance;

/** Main-menu backdrop: island diorama with a live character preview for the creator. */
UCLASS(NotPlaceable)
class HORIZON_API AHorizonMenuStage : public AActor
{
	GENERATED_BODY()

public:
	AHorizonMenuStage();

	static AHorizonMenuStage* Find(const UObject* WorldContext);

	void PreviewAppearance(const FHorizonAppearance& Appearance);

	/** Moves the camera closer for the creator (true) or to the wide menu shot (false). */
	void SetCloseUp(bool bCloseUp);

	/** Manual turntable input from the creator (degrees). */
	void AddTurn(float Degrees) { TurnOffset += Degrees; }

	UCameraComponent* GetCamera() const { return Camera; }

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Turntable;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UHorizonAppearanceComponent> Preview;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Pedestal;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

	FVector CameraTarget = FVector::ZeroVector;
	float TurnOffset = 0.f;
	bool bCloseUp = false;
};
