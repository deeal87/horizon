// HORIZON – Islands of Tomorrow
#pragma once

#include "UObject/Interface.h"
#include "HorizonInteractable.generated.h"

UINTERFACE(MinimalAPI, NotBlueprintable)
class UHorizonInteractable : public UInterface
{
	GENERATED_BODY()
};

/** Anything the player can focus and use. Interact() is only ever called on the server. */
class HORIZON_API IHorizonInteractable
{
	GENERATED_BODY()

public:
	virtual FText GetInteractionText() const = 0;
	virtual bool CanInteract(const APawn* InstigatorPawn) const { return true; }
	virtual void Interact(APawn* InstigatorPawn) = 0;
};
