// HORIZON – Islands of Tomorrow
#pragma once

#include "GameFramework/SaveGame.h"
#include "Character/HorizonAppearance.h"
#include "Core/HorizonGameData.h"
#include "HorizonSaveGames.generated.h"

UENUM()
enum class EHorizonSaveReason : uint8
{
	Created,
	Manual,
	Autosave,
	PlayerLeft,
	ExitToMenu,
	AppClose,
};

/** Generic persisted actor: SaveGame properties + (for runtime-spawned actors) class and transform. */
USTRUCT()
struct FHorizonActorRecord
{
	GENERATED_BODY()

	UPROPERTY() FGuid Id;
	UPROPERTY() FSoftClassPath Class;
	UPROPERTY() FTransform Transform;
	UPROPERTY() TArray<uint8> Data;
};

/** World-bound player state (ADR-01): position and inventory live with the world, keyed by PersistentPlayerId. */
USTRUCT()
struct FHorizonPlayerRecord
{
	GENERATED_BODY()

	UPROPERTY() FString PlayerId;
	UPROPERTY() FString DisplayName;
	UPROPERTY() bool bHasTransform = false;
	UPROPERTY() FTransform Transform;
	UPROPERTY() FRotator ControlRotation = FRotator::ZeroRotator;
	UPROPERTY() TArray<FHorizonItemStack> Inventory;
	UPROPERTY() bool bReceivedStartingItems = false;
	UPROPERTY() FDateTime LastSeenUtc;
};

UCLASS()
class HORIZON_API UHorizonWorldSave : public USaveGame
{
	GENERATED_BODY()

public:
	/** Bump on semantic changes and add a step in HorizonSaveMigrations.cpp. Additive fields need no bump. */
	static constexpr int32 CurrentSchema = 1;
	static constexpr int32 MinSupportedSchema = 1;

	UPROPERTY() int32 SchemaVersion = CurrentSchema;
	UPROPERTY() FGuid WorldId;
	UPROPERTY() FString WorldName;
	UPROPERTY() int32 Seed = 0;
	UPROPERTY() FDateTime CreatedUtc;
	UPROPERTY() double PlayTimeSeconds = 0.0;

	UPROPERTY() TArray<FHorizonActorRecord> SpawnedActors;
	UPROPERTY() TArray<FHorizonActorRecord> ActorStates;
	UPROPERTY() TArray<FGuid> DestroyedActors;
	UPROPERTY() TMap<FString, FHorizonPlayerRecord> Players;
	UPROPERTY() TArray<FHorizonItemStack> SettlementStorage;
	UPROPERTY() float TimeOfDayHours = -1.f; // < 0: new world, use HorizonGameData::StartHour
};

UCLASS()
class HORIZON_API UHorizonProfileSave : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentSchema = 1;
	static constexpr int32 MinSupportedSchema = 1;

	UPROPERTY() int32 SchemaVersion = CurrentSchema;
	UPROPERTY() FGuid ProfileId;
	UPROPERTY() FHorizonAppearance Appearance;
	UPROPERTY() TArray<FName> UnlockedCosmetics;
	UPROPERTY() TArray<FName> CompletedPersonalQuests;
	UPROPERTY() FDateTime CreatedUtc;
	UPROPERTY() FDateTime LastPlayedUtc;
	UPROPERTY() double TotalPlaySeconds = 0.0;
	UPROPERTY() FGuid LastWorldId;
};
