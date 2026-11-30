// HORIZON – Islands of Tomorrow
#pragma once

#include "GameFramework/PlayerState.h"
#include "Character/HorizonAppearance.h"
#include "HorizonPlayerState.generated.h"

UCLASS()
class HORIZON_API AHorizonPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	/** Server only: key into the world save's player records (platform id or profile GUID). */
	const FString& GetPersistentPlayerId() const { return PersistentPlayerId; }
	void SetPersistentPlayerId(const FString& Id) { PersistentPlayerId = Id; }

	const FHorizonAppearance& GetAppearance() const { return Appearance; }

	/** Server: validates and replicates a new look to everyone. */
	void SetAppearance(const FHorizonAppearance& InAppearance);

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void CopyProperties(APlayerState* PlayerState) override;

private:
	UFUNCTION()
	void OnRep_Appearance();

	UPROPERTY(ReplicatedUsing = OnRep_Appearance)
	FHorizonAppearance Appearance;

	FString PersistentPlayerId;
};
