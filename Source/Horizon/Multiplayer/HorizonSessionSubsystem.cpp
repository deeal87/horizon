// HORIZON – Islands of Tomorrow
#include "Multiplayer/HorizonSessionSubsystem.h"

#include "Core/HorizonGameInstance.h"
#include "Core/HorizonLog.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"

namespace
{
	const FName WorldNameKey(TEXT("HZ_WORLD"));
}

void UHorizonSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (IOnlineSessionPtr Sessions = GetSessions())
	{
		InviteHandle = Sessions->AddOnSessionUserInviteAcceptedDelegate_Handle(
			FOnSessionUserInviteAcceptedDelegate::CreateUObject(this, &UHorizonSessionSubsystem::HandleInviteAccepted));
	}
}

void UHorizonSessionSubsystem::Deinitialize()
{
	if (IOnlineSessionPtr Sessions = GetSessions())
	{
		Sessions->ClearOnSessionUserInviteAcceptedDelegate_Handle(InviteHandle);
	}
	Super::Deinitialize();
}

IOnlineSessionPtr UHorizonSessionSubsystem::GetSessions() const
{
	const IOnlineSubsystem* Oss = Online::GetSubsystem(GetWorld());
	return Oss ? Oss->GetSessionInterface() : nullptr;
}

FName UHorizonSessionSubsystem::GetPlatformName() const
{
	const IOnlineSubsystem* Oss = Online::GetSubsystem(GetWorld());
	return Oss ? Oss->GetSubsystemName() : NAME_None;
}

bool UHorizonSessionSubsystem::IsLanOnly() const
{
	return GetPlatformName() == NAME_None || GetPlatformName() == FName(TEXT("NULL"));
}

void UHorizonSessionSubsystem::HostSession(const FString& WorldName, int32 MaxPlayers, FOnDone OnDone)
{
	IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions)
	{
		OnDone(true);
		return;
	}
	if (Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
	}

	FOnlineSessionSettings Settings;
	Settings.bIsLANMatch = IsLanOnly();
	Settings.NumPublicConnections = MaxPlayers;
	Settings.bShouldAdvertise = true;
	Settings.bAllowJoinInProgress = true;
	Settings.bAllowJoinViaPresence = true;
	Settings.bUsesPresence = true;
	Settings.bUseLobbiesIfAvailable = true;
	Settings.Set(WorldNameKey, WorldName, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);

	auto Handle = MakeShared<FDelegateHandle>();
	*Handle = Sessions->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateWeakLambda(this,
		[this, Handle, OnDone](FName, bool bOk)
		{
			if (IOnlineSessionPtr S = GetSessions())
			{
				S->ClearOnCreateSessionCompleteDelegate_Handle(*Handle);
			}
			UE_LOG(LogHorizonNet, Log, TEXT("Session create %s (%s)"), bOk ? TEXT("ok") : TEXT("failed"), *GetPlatformName().ToString());
			OnDone(true); // A failed advertisement must not block hosting; direct IP remains available.
		}));
	if (!Sessions->CreateSession(0, NAME_GameSession, Settings))
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(*Handle);
		OnDone(true);
	}
}

void UHorizonSessionSubsystem::FindSessions(FOnFound OnFound)
{
	IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions)
	{
		OnFound({});
		return;
	}
	LastSearch = MakeShared<FOnlineSessionSearch>();
	LastSearch->bIsLanQuery = IsLanOnly();
	LastSearch->MaxSearchResults = 32;
#ifdef SEARCH_LOBBIES
	LastSearch->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
#else
	LastSearch->QuerySettings.Set(SEARCH_PRESENCE, true, EOnlineComparisonOp::Equals);
#endif

	auto Handle = MakeShared<FDelegateHandle>();
	*Handle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(FOnFindSessionsCompleteDelegate::CreateWeakLambda(this,
		[this, Handle, OnFound](bool bOk)
		{
			if (IOnlineSessionPtr S = GetSessions())
			{
				S->ClearOnFindSessionsCompleteDelegate_Handle(*Handle);
			}
			TArray<FHorizonSessionResult> Results;
			for (int32 I = 0; bOk && LastSearch && I < LastSearch->SearchResults.Num(); ++I)
			{
				const FOnlineSessionSearchResult& R = LastSearch->SearchResults[I];
				FHorizonSessionResult& Out = Results.AddDefaulted_GetRef();
				R.Session.SessionSettings.Get(WorldNameKey, Out.WorldName);
				Out.HostName = R.Session.OwningUserName;
				Out.MaxSlots = R.Session.SessionSettings.NumPublicConnections;
				Out.OpenSlots = R.Session.NumOpenPublicConnections;
				Out.PingMs = R.PingInMs;
				Out.SearchIndex = I;
			}
			OnFound(Results);
		}));
	if (!Sessions->FindSessions(0, LastSearch.ToSharedRef()))
	{
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(*Handle);
		OnFound({});
	}
}

void UHorizonSessionSubsystem::JoinSession(int32 SearchIndex, FOnJoined OnJoined)
{
	IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions || !LastSearch || !LastSearch->SearchResults.IsValidIndex(SearchIndex))
	{
		OnJoined(false, FString());
		return;
	}
	if (Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
	}
	auto Handle = MakeShared<FDelegateHandle>();
	*Handle = Sessions->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateWeakLambda(this,
		[this, Handle, OnJoined](FName Name, EOnJoinSessionCompleteResult::Type Result)
		{
			IOnlineSessionPtr S = GetSessions();
			FString Connect;
			const bool bOk = S && Result == EOnJoinSessionCompleteResult::Success && S->GetResolvedConnectString(Name, Connect);
			if (S)
			{
				S->ClearOnJoinSessionCompleteDelegate_Handle(*Handle);
			}
			OnJoined(bOk, Connect);
		}));
	if (!Sessions->JoinSession(0, NAME_GameSession, LastSearch->SearchResults[SearchIndex]))
	{
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(*Handle);
		OnJoined(false, FString());
	}
}

void UHorizonSessionSubsystem::DestroySession()
{
	if (IOnlineSessionPtr Sessions = GetSessions(); Sessions && Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
	}
}

void UHorizonSessionSubsystem::HandleInviteAccepted(bool bWasSuccessful, int32, FUniqueNetIdPtr, const FOnlineSessionSearchResult& Invite)
{
	IOnlineSessionPtr Sessions = GetSessions();
	if (!bWasSuccessful || !Sessions)
	{
		return;
	}
	// Overlay invite (Steam): join and travel like a browser join.
	LastSearch = MakeShared<FOnlineSessionSearch>();
	LastSearch->SearchResults.Add(Invite);
	JoinSession(0, [this](bool bOk, const FString& Connect)
	{
		if (bOk)
		{
			GetGameInstance<UHorizonGameInstance>()->JoinAddress(Connect);
		}
	});
}
