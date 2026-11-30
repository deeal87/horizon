// HORIZON – Islands of Tomorrow
#pragma once

#include "Engine/GameViewportClient.h"
#include "HorizonGameViewportClient.generated.h"

/** Saves the running world before the window closes (Alt+F4, title-bar close). */
UCLASS()
class HORIZON_API UHorizonGameViewportClient : public UGameViewportClient
{
	GENERATED_BODY()

public:
	virtual void CloseRequested(FViewport* InViewport) override;
};
