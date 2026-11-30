// HORIZON – Islands of Tomorrow
#pragma once

#include "Engine/GameInstance.h"
#include "HorizonGameInstance.generated.h"

/** Session flow glue: travel to worlds, network failure handling, menu messages. */
UCLASS()
class HORIZON_API UHorizonGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;

	/** Opens a world locally. bHost → listen server + advertised session (others may join). */
	void PlayWorld(const FGuid& WorldId, const FString& WorldName, bool bHost);

	/** Joins a host by address ("192.168.0.10" or "host:7777"). Remembered for reconnect. */
	void JoinAddress(const FString& Address);

	/** Re-joins the last remote host (after a disconnect). */
	bool Reconnect();
	bool CanReconnect() const { return !LastJoinAddress.IsEmpty(); }

	/** Saves (if hosting) and returns to the main menu. */
	void ReturnToMainMenu(const FText& Reason = FText::GetEmpty());

	void SetPendingMenuMessage(const FText& Message, bool bOfferReconnect);
	bool ConsumePendingMenuMessage(FText& OutMessage, bool& bOutOfferReconnect);

	/** Login option carrying the stable player id (see AHorizonGameMode::InitNewPlayer). */
	static constexpr const TCHAR* PlayerIdOption = TEXT("HorizonId");
	static constexpr const TCHAR* WorldOption = TEXT("World");

private:
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);
	void OpenWorldMap(const FGuid& WorldId, bool bListen);

	FString LastJoinAddress;
	FText PendingMenuMessage;
	bool bPendingOfferReconnect = false;
};
