// HORIZON – Islands of Tomorrow
#pragma once

#include "UObject/Object.h"
#include "HorizonInputSet.generated.h"

class UInputAction;
class UInputMappingContext;

/**
 * All Enhanced Input actions + default bindings (keyboard/mouse and gamepad).
 * Created in code so the project runs without binary assets; a designer-authored
 * UInputMappingContext can replace Context later without touching gameplay code.
 */
UCLASS()
class HORIZON_API UHorizonInputSet : public UObject
{
	GENERATED_BODY()

public:
	static UHorizonInputSet* CreateDefault(UObject* Outer);

	UPROPERTY() TObjectPtr<UInputMappingContext> Context;

	UPROPERTY() TObjectPtr<UInputAction> Move;
	UPROPERTY() TObjectPtr<UInputAction> Look;
	UPROPERTY() TObjectPtr<UInputAction> Jump;
	UPROPERTY() TObjectPtr<UInputAction> Sprint;
	UPROPERTY() TObjectPtr<UInputAction> Interact;
	UPROPERTY() TObjectPtr<UInputAction> ToggleBuild;
	UPROPERTY() TObjectPtr<UInputAction> BuildConfirm;
	UPROPERTY() TObjectPtr<UInputAction> BuildCancel;
	UPROPERTY() TObjectPtr<UInputAction> BuildRotate;
	UPROPERTY() TObjectPtr<UInputAction> BuildCycle;
	UPROPERTY() TObjectPtr<UInputAction> BuildGrid;
	UPROPERTY() TObjectPtr<UInputAction> BuildDemolish;
	UPROPERTY() TObjectPtr<UInputAction> BuildRelocate;
	UPROPERTY() TObjectPtr<UInputAction> Pause;
	UPROPERTY() TObjectPtr<UInputAction> Emote;
	UPROPERTY() TObjectPtr<UInputAction> Crafting;
};
