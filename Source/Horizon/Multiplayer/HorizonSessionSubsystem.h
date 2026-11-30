// HORIZON – Islands of Tomorrow
#pragma once

#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "HorizonSessionSubsystem.generated.h"

class FOnlineSessionSearch;

struct FHorizonSessionResult
{
	FString WorldName;
	FString HostName;
	int32 OpenSlots = 0;
	int32 MaxSlots = 0;
	int32 PingMs = 0;
	int32 SearchIndex = INDEX_NONE;
};

/**
 * Thin wrapper over the active OnlineSubsystem (Null = LAN/direct IP, Steam = lobbies + invites).
 * Gameplay never talks to the OSS directly, so switching to Online Services / EOS later is local to this class.
 */
UCLASS()
class HORIZON_API UHorizonSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	using FOnDone = TFunction<void(bool /*bSuccess*/)>;
	using FOnFound = TFunction<void(const TArray<FHorizonSessionResult>&)>;
	using FOnJoined = TFunction<void(bool /*bSuccess*/, const FString& /*ConnectString*/)>;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Advertises the hosted world. Succeeds without OSS too (direct IP joins still work). */
	void HostSession(const FString& WorldName, int32 MaxPlayers, FOnDone OnDone);
	void FindSessions(FOnFound OnFound);
	void JoinSession(int32 SearchIndex, FOnJoined OnJoined);
	void DestroySession();

	FName GetPlatformName() const;
	bool IsLanOnly() const;

private:
	IOnlineSessionPtr GetSessions() const;
	void HandleInviteAccepted(bool bWasSuccessful, int32 ControllerId, FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult& Invite);

	TSharedPtr<FOnlineSessionSearch> LastSearch;
	FDelegateHandle InviteHandle;
};
