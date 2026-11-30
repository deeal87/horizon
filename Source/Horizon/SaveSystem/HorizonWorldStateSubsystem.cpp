// HORIZON – Islands of Tomorrow
#include "SaveSystem/HorizonWorldStateSubsystem.h"

#include "Core/HorizonLog.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "SaveSystem/HorizonSaveable.h"
#include "SaveSystem/HorizonSaveGames.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

bool UHorizonWorldStateSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UHorizonWorldStateSubsystem::Register(AActor* Actor)
{
	IHorizonSaveable* Saveable = Cast<IHorizonSaveable>(Actor);
	UHorizonWorldStateSubsystem* Self = Actor && Actor->GetWorld() ? Actor->GetWorld()->GetSubsystem<UHorizonWorldStateSubsystem>() : nullptr;
	if (!Saveable || !Self || !Actor->HasAuthority())
	{
		return;
	}
	const FGuid Id = Saveable->GetPersistentId();
	if (!Id.IsValid())
	{
		UE_LOG(LogHorizonSave, Warning, TEXT("%s has no persistent id and will not be saved"), *Actor->GetName());
		return;
	}
	Self->Registry.Add(Id, Actor);
	Actor->OnEndPlay.AddUniqueDynamic(Self, &UHorizonWorldStateSubsystem::HandleActorEndPlay);
}

void UHorizonWorldStateSubsystem::HandleActorEndPlay(AActor* Actor, EEndPlayReason::Type Reason)
{
	const IHorizonSaveable* Saveable = Cast<IHorizonSaveable>(Actor);
	if (!Saveable)
	{
		return;
	}
	const FGuid Id = Saveable->GetPersistentId();
	Registry.Remove(Id);
	if (Reason == EEndPlayReason::Destroyed)
	{
		if (!Saveable->IsRuntimeSpawned())
		{
			DestroyedIds.Add(Id);
		}
		return;
	}
	FHorizonActorRecord Record;
	bool bRuntime = false;
	if (MakeRecord(Actor, Record, bRuntime))
	{
		TornDownRecords.Add(Id, {MoveTemp(Record), bRuntime});
	}
}

bool UHorizonWorldStateSubsystem::MakeRecord(AActor* Actor, FHorizonActorRecord& Out, bool& bOutRuntimeSpawned)
{
	IHorizonSaveable* Saveable = Cast<IHorizonSaveable>(Actor);
	if (!Saveable)
	{
		return false;
	}
	Saveable->OnPreSave();
	Out.Id = Saveable->GetPersistentId();
	Out.Data = SerializeSaveGameProperties(Actor);
	bOutRuntimeSpawned = Saveable->IsRuntimeSpawned();
	if (bOutRuntimeSpawned)
	{
		Out.Class = FSoftClassPath(Actor->GetClass());
		Out.Transform = Actor->GetActorTransform();
	}
	return true;
}

TArray<uint8> UHorizonWorldStateSubsystem::SerializeSaveGameProperties(UObject* Object)
{
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	FObjectAndNameAsStringProxyArchive Ar(Writer, true);
	Ar.ArIsSaveGame = true;
	Ar.ArNoDelta = true; // values equal to class defaults must be stored too (e.g. a depleted node at 0)
	Object->Serialize(Ar);
	return Bytes;
}

void UHorizonWorldStateSubsystem::DeserializeSaveGameProperties(UObject* Object, const TArray<uint8>& Bytes)
{
	if (Bytes.IsEmpty())
	{
		return;
	}
	FMemoryReader Reader(Bytes, true);
	FObjectAndNameAsStringProxyArchive Ar(Reader, true);
	Ar.ArIsSaveGame = true;
	Ar.ArNoDelta = true;
	Object->Serialize(Ar);
}

void UHorizonWorldStateSubsystem::Capture(UHorizonWorldSave& Save)
{
	Save.SpawnedActors.Reset();
	Save.ActorStates.Reset();
	auto Store = [&Save](FHorizonActorRecord&& Record, bool bRuntime)
	{
		(bRuntime ? Save.SpawnedActors : Save.ActorStates).Add(MoveTemp(Record));
	};
	for (const TPair<FGuid, TWeakObjectPtr<AActor>>& Entry : Registry)
	{
		AActor* Actor = Entry.Value.Get();
		FHorizonActorRecord Record;
		bool bRuntime = false;
		if (Actor && !Actor->IsActorBeingDestroyed() && MakeRecord(Actor, Record, bRuntime))
		{
			Store(MoveTemp(Record), bRuntime);
		}
	}
	for (const TPair<FGuid, TPair<FHorizonActorRecord, bool>>& Entry : TornDownRecords)
	{
		if (!Registry.Contains(Entry.Key))
		{
			FHorizonActorRecord Copy = Entry.Value.Key;
			Store(MoveTemp(Copy), Entry.Value.Value);
		}
	}
	Save.DestroyedActors = DestroyedIds.Array();
}

void UHorizonWorldStateSubsystem::Restore(const UHorizonWorldSave& Save)
{
	UWorld* World = GetWorld();

	for (const FGuid& Id : Save.DestroyedActors)
	{
		DestroyedIds.Add(Id);
		if (const TWeakObjectPtr<AActor>* Found = Registry.Find(Id); Found && Found->IsValid())
		{
			(*Found)->Destroy();
		}
	}

	for (const FHorizonActorRecord& Record : Save.ActorStates)
	{
		const TWeakObjectPtr<AActor>* Found = Registry.Find(Record.Id);
		if (AActor* Actor = Found ? Found->Get() : nullptr)
		{
			DeserializeSaveGameProperties(Actor, Record.Data);
			Cast<IHorizonSaveable>(Actor)->OnStateRestored();
		}
	}

	int32 Spawned = 0;
	for (const FHorizonActorRecord& Record : Save.SpawnedActors)
	{
		UClass* Class = Record.Class.TryLoadClass<AActor>();
		if (!Class || !Class->ImplementsInterface(UHorizonSaveable::StaticClass()))
		{
			UE_LOG(LogHorizonSave, Warning, TEXT("Skipping record %s: class %s unavailable"), *Record.Id.ToString(), *Record.Class.ToString());
			continue;
		}
		AActor* Actor = World->SpawnActorDeferred<AActor>(Class, Record.Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		DeserializeSaveGameProperties(Actor, Record.Data);
		Actor->FinishSpawning(Record.Transform);
		++Spawned;
	}
	UE_LOG(LogHorizonSave, Log, TEXT("World state restored: %d states, %d spawned, %d destroyed"), Save.ActorStates.Num(), Spawned, Save.DestroyedActors.Num());
}
