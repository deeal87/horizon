// HORIZON – Islands of Tomorrow
#pragma once

#include "UObject/Interface.h"
#include "HorizonInteractable.generated.h"

UINTERFACE(MinimalAPI, NotBlueprintable)
class UHorizonInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Anything the player can focus and use. Interact() runs on the server (gameplay);
 * local interactions (opening a crafting or storage screen) run on the owning client instead.
 */
class HORIZON_API IHorizonInteractable
{
	GENERATED_BODY()

public:
	virtual FText GetInteractionText() const = 0;
	virtual bool CanInteract(const APawn* Instigator) const { return true; }
	virtual void Interact(APawn* Instigator) {}

	virtual bool IsLocalInteraction() const { return false; }
	virtual void InteractLocal(APawn* Instigator) {}
};
