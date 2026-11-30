// HORIZON – Islands of Tomorrow
#pragma once

#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "HorizonBuildComponent.generated.h"

class AHorizonBuildable;
class AHorizonBuildPreview;
class UEnhancedInputComponent;
class UHorizonInputSet;
struct FHorizonBuildableDef;
struct FInputActionValue;

/**
 * Build mode: preview, grid/free placement, rotation, collision + cost checks, relocate, demolish.
 * Client computes and previews; the server re-validates every request with the same function.
 */
UCLASS(ClassGroup = (Horizon))
class HORIZON_API UHorizonBuildComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHorizonBuildComponent();

	void BindInput(UEnhancedInputComponent& Input, const UHorizonInputSet& Actions);

	bool IsBuildModeActive() const { return bBuildMode; }
	bool IsGridEnabled() const { return bGrid; }
	bool IsRelocating() const { return RelocateTarget.IsValid(); }
	bool IsPlacementValid() const { return bPlacementValid; }
	const FText& GetInvalidReason() const { return InvalidReason; }
	const FHorizonBuildableDef* GetSelectedDef() const;

	void SetBuildMode(bool bEnabled);

	/** Shared client/server validation. Snaps Transform to the ground found under it. */
	static bool ValidatePlacement(const UWorld* World, const FHorizonBuildableDef& Def, FTransform& InOutTransform,
		const AActor* Builder, const AActor* Ignore, FText& OutReason);

	static constexpr float MaxBuildDistance = 1600.f;
	static constexpr float RefundFraction = 0.5f;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void OnToggle();
	void OnConfirm();
	void OnCancel();
	void OnRotate(const FInputActionValue& Value);
	void OnCycle(const FInputActionValue& Value);
	void OnToggleGrid();
	void OnDemolish();
	void OnRelocate();

	void UpdatePreview();
	AHorizonBuildable* TraceBuildable() const;
	bool TraceAim(FHitResult& OutHit, const AActor* ExtraIgnore) const;

	UFUNCTION(Server, Reliable)
	void ServerPlace(FGameplayTag BuildableId, FTransform Transform);

	UFUNCTION(Server, Reliable)
	void ServerRelocate(AHorizonBuildable* Target, FTransform Transform);

	UFUNCTION(Server, Reliable)
	void ServerDemolish(AHorizonBuildable* Target);

	UFUNCTION(Client, Reliable)
	void ClientBuildFeedback(const FText& Message, bool bSuccess);

	bool bBuildMode = false;
	bool bGrid = true;
	bool bPlacementValid = false;
	int32 SelectedIndex = 0;
	float PreviewYaw = 0.f;
	float LastRotateInputTime = 0.f;
	FTransform PreviewTransform;
	FText InvalidReason;
	TWeakObjectPtr<AHorizonBuildable> RelocateTarget;

	UPROPERTY(Transient)
	TObjectPtr<AHorizonBuildPreview> Preview;
};
