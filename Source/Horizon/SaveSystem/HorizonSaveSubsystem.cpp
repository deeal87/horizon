// HORIZON – Islands of Tomorrow
#include "SaveSystem/HorizonSaveSubsystem.h"

#include "Async/Async.h"
#include "Core/HorizonLog.h"
#include "HAL/FileManager.h"
#include "HorizonPersistence/SaveContainer.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "GeneralProjectSettings.h"
#include "Misc/Compression.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "SaveSystem/HorizonSaveCodec.h"
#include "SaveSystem/HorizonSaveGames.h"
#include "SaveSystem/HorizonSaveMigrations.h"

#define LOCTEXT_NAMESPACE "HorizonSave"

namespace hp = horizon::persistence;

namespace
{
	const FName CompressionFormat(TEXT("Oodle"));
	const TCHAR* const ConfigSection = TEXT("Horizon.Profiles");
	const TCHAR* const WorldFileName = TEXT("world.hzs");

	std::filesystem::path ToStd(const FString& Path)
	{
		const auto Utf16 = StringCast<UTF16CHAR>(*Path);
		return std::filesystem::path(std::u16string(reinterpret_cast<const char16_t*>(Utf16.Get()), Utf16.Length()));
	}

	FString FromUtf8(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
	std::string ToUtf8(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }

	FText ReadErrorText(hp::ReadError Error)
	{
		switch (Error)
		{
		case hp::ReadError::NotFound: return LOCTEXT("ErrNotFound", "Spielstand nicht gefunden.");
		case hp::ReadError::IoError: return LOCTEXT("ErrIo", "Datei konnte nicht gelesen werden.");
		case hp::ReadError::UnsupportedContainer: return LOCTEXT("ErrContainer", "Spielstand stammt aus einer neueren Spielversion.");
		default: return LOCTEXT("ErrCorrupt", "Spielstand und alle Backups sind beschädigt.");
		}
	}

	bool Encode(USaveGame* Object, hp::SaveDocument& Doc)
	{
		TArray<uint8> Raw;
		if (!UGameplayStatics::SaveGameToMemory(Object, Raw))
		{
			return false;
		}
		int32 CompressedSize = FCompression::CompressMemoryBound(CompressionFormat, Raw.Num());
		TArray<uint8> Compressed;
		Compressed.SetNumUninitialized(CompressedSize);
		const bool bCompressed = FCompression::CompressMemory(CompressionFormat, Compressed.GetData(), CompressedSize, Raw.GetData(), Raw.Num())
			&& CompressedSize < Raw.Num();
		const TArray<uint8>& Payload = bCompressed ? Compressed : Raw;
		Doc.Payload.assign(Payload.GetData(), Payload.GetData() + (bCompressed ? CompressedSize : Raw.Num()));
		Doc.Header.Flags = bCompressed ? hp::FlagCompressed : hp::FlagNone;
		Doc.Header.RawPayloadSize = static_cast<uint32>(Raw.Num());
		return true;
	}

	USaveGame* Decode(const hp::SaveDocument& Doc)
	{
		TArray<uint8> Raw;
		if (Doc.Header.Flags & hp::FlagCompressed)
		{
			Raw.SetNumUninitialized(int32(Doc.Header.RawPayloadSize));
			if (!FCompression::UncompressMemory(CompressionFormat, Raw.GetData(), Raw.Num(), Doc.Payload.data(), int32(Doc.Payload.size())))
			{
				return nullptr;
			}
		}
		else
		{
			Raw.Append(Doc.Payload.data(), int32(Doc.Payload.size()));
		}
		return UGameplayStatics::LoadGameFromMemory(Raw);
	}

	void LogDiagnostics(const hp::LoadResult& R, const FString& Path)
	{
		for (const std::string& Line : R.Diagnostics)
		{
			UE_LOG(LogHorizonSave, Warning, TEXT("%s: %s"), *Path, *FromUtf8(Line));
		}
	}

	FDateTime FromUnix(int64 Seconds) { return FDateTime::FromUnixTimestamp(Seconds); }
}

bool HorizonSaveCodec::Encode(USaveGame* Object, hp::SaveDocument& Doc) { return ::Encode(Object, Doc); }
USaveGame* HorizonSaveCodec::Decode(const hp::SaveDocument& Doc) { return ::Decode(Doc); }
std::filesystem::path HorizonSaveCodec::ToStdPath(const FString& Path) { return ToStd(Path); }

// ---------------------------------------------------------------- Lifecycle

void UHorizonSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	IFileManager::Get().MakeDirectory(*FPaths::Combine(GetSaveRoot(), TEXT("Worlds")), true);
	IFileManager::Get().MakeDirectory(*FPaths::Combine(GetSaveRoot(), TEXT("Profiles")), true);
	LoadOrCreateActiveProfile();
}

void UHorizonSaveSubsystem::Deinitialize()
{
	FlushPendingWrites();
	Super::Deinitialize();
}

void UHorizonSaveSubsystem::FlushPendingWrites()
{
	WritePipe.WaitUntilEmpty();
}

FString UHorizonSaveSubsystem::GetSaveRoot() const
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), TEXT("Horizon"));
}

FString UHorizonSaveSubsystem::WorldPath(const FGuid& WorldId) const
{
	return FPaths::Combine(GetSaveRoot(), TEXT("Worlds"), WorldId.ToString(EGuidFormats::Digits), WorldFileName);
}

FString UHorizonSaveSubsystem::ProfilePath(const FGuid& ProfileId) const
{
	return FPaths::Combine(GetSaveRoot(), TEXT("Profiles"), ProfileId.ToString(EGuidFormats::Digits) + TEXT(".hzp"));
}

// ---------------------------------------------------------------- Profiles

void UHorizonSaveSubsystem::LoadOrCreateActiveProfile()
{
	FString Stored;
	GConfig->GetString(ConfigSection, TEXT("Active"), Stored, GGameUserSettingsIni);
	FGuid Id;
	FText Error;
	if (FGuid::Parse(Stored, Id) && SelectProfile(Id, Error))
	{
		return;
	}
	for (const FHorizonProfileInfo& Info : ListProfiles())
	{
		if (SelectProfile(Info.ProfileId, Error))
		{
			return;
		}
	}
	CreateProfile();
}

UHorizonProfileSave& UHorizonSaveSubsystem::CreateProfile()
{
	UHorizonProfileSave* Profile = NewObject<UHorizonProfileSave>(this);
	Profile->ProfileId = FGuid::NewGuid();
	Profile->Appearance = FHorizonAppearance::MakeRandom(int32(GetTypeHash(Profile->ProfileId)));
	Profile->CreatedUtc = Profile->LastPlayedUtc = FDateTime::UtcNow();
	ActiveProfile = Profile;
	FText Error;
	SaveActiveProfile(Error);
	return *Profile;
}

bool UHorizonSaveSubsystem::SaveActiveProfile(FText& OutError)
{
	UHorizonProfileSave& Profile = *ActiveProfile;
	Profile.Appearance.Sanitize();
	Profile.LastPlayedUtc = FDateTime::UtcNow();

	hp::SaveDocument Doc;
	Doc.Header.Kind = hp::SaveKind::Profile;
	Doc.Header.SchemaVersion = uint32(Profile.SchemaVersion);
	Doc.Meta.Set("Name", ToUtf8(Profile.Appearance.Name));
	Doc.Meta.Set("Build", ToUtf8(GetDefault<UGeneralProjectSettings>()->ProjectVersion));
	if (!Encode(&Profile, Doc))
	{
		OutError = LOCTEXT("ProfileEncode", "Charakter konnte nicht serialisiert werden.");
		return false;
	}
	const hp::WriteResult W = hp::Write(ToStd(ProfilePath(Profile.ProfileId)), std::move(Doc));
	if (!W.bOk)
	{
		UE_LOG(LogHorizonSave, Error, TEXT("Profile save failed: %s"), *FromUtf8(W.Error));
		OutError = LOCTEXT("ProfileWrite", "Charakter konnte nicht gespeichert werden. Der vorherige Stand bleibt erhalten.");
		return false;
	}
	GConfig->SetString(ConfigSection, TEXT("Active"), *Profile.ProfileId.ToString(EGuidFormats::Digits), GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	return true;
}

TArray<FHorizonProfileInfo> UHorizonSaveSubsystem::ListProfiles() const
{
	TArray<FString> Files;
	const FString Dir = FPaths::Combine(GetSaveRoot(), TEXT("Profiles"));
	IFileManager::Get().FindFiles(Files, *FPaths::Combine(Dir, TEXT("*.hzp")), true, false);

	TArray<FHorizonProfileInfo> Result;
	for (const FString& File : Files)
	{
		FHorizonProfileInfo Info;
		if (!FGuid::Parse(FPaths::GetBaseFilename(File), Info.ProfileId))
		{
			continue;
		}
		const hp::LoadResult L = hp::Load(ToStd(FPaths::Combine(Dir, File)), hp::SaveKind::Profile, hp::kDefaultBackupCount, true);
		if (L.Ok())
		{
			Info.Name = FromUtf8(L.Document.Meta.Get("Name"));
			Info.LastPlayedUtc = FromUnix(L.Document.Header.SavedUnixUtc);
			Result.Add(MoveTemp(Info));
		}
	}
	Result.Sort([](const FHorizonProfileInfo& A, const FHorizonProfileInfo& B) { return A.LastPlayedUtc > B.LastPlayedUtc; });
	return Result;
}

bool UHorizonSaveSubsystem::SelectProfile(const FGuid& ProfileId, FText& OutError)
{
	const FString Path = ProfilePath(ProfileId);
	const hp::LoadResult L = hp::Load(ToStd(Path), hp::SaveKind::Profile);
	LogDiagnostics(L, Path);
	if (!L.Ok())
	{
		OutError = ReadErrorText(L.Error);
		return false;
	}
	const uint32 Schema = L.Document.Header.SchemaVersion;
	const hp::Compatibility Compat = hp::Evaluate(Schema, UHorizonProfileSave::CurrentSchema, UHorizonProfileSave::MinSupportedSchema);
	UHorizonProfileSave* Profile = Compat == hp::Compatibility::TooNew || Compat == hp::Compatibility::TooOld ? nullptr : Cast<UHorizonProfileSave>(Decode(L.Document));
	if (!Profile)
	{
		OutError = LOCTEXT("ProfileIncompatible", "Charakter ist mit dieser Spielversion nicht kompatibel.");
		return false;
	}
	if (Compat == hp::Compatibility::Migratable)
	{
		FString Log;
		if (!hp::PreserveBeforeMigration(ToStd(Path), Schema) || !HorizonSaveMigrations::MigrateProfile(*Profile, int32(Schema), Log))
		{
			OutError = LOCTEXT("ProfileMigrate", "Charakter konnte nicht aktualisiert werden.");
			return false;
		}
	}
	Profile->Appearance.Sanitize();
	ActiveProfile = Profile;
	GConfig->SetString(ConfigSection, TEXT("Active"), *ProfileId.ToString(EGuidFormats::Digits), GGameUserSettingsIni);
	return true;
}

bool UHorizonSaveSubsystem::DeleteProfile(const FGuid& ProfileId)
{
	hp::RemoveFamily(ToStd(ProfilePath(ProfileId)));
	if (ActiveProfile && ActiveProfile->ProfileId == ProfileId)
	{
		ActiveProfile = nullptr;
		LoadOrCreateActiveProfile();
	}
	return true;
}

// ---------------------------------------------------------------- Worlds

TArray<FHorizonWorldInfo> UHorizonSaveSubsystem::ListWorlds() const
{
	TArray<FString> Dirs;
	IFileManager::Get().FindFiles(Dirs, *FPaths::Combine(GetSaveRoot(), TEXT("Worlds"), TEXT("*")), false, true);

	TArray<FHorizonWorldInfo> Result;
	for (const FString& Dir : Dirs)
	{
		FHorizonWorldInfo Info;
		if (!FGuid::Parse(Dir, Info.WorldId))
		{
			continue;
		}
		const std::filesystem::path Path = ToStd(WorldPath(Info.WorldId));
		const hp::LoadResult L = hp::Load(Path, hp::SaveKind::World, hp::kDefaultBackupCount, true);
		for (int32 I = 1; I <= hp::kDefaultBackupCount; ++I)
		{
			std::error_code Ec;
			if (std::filesystem::exists(hp::BackupPath(Path, I), Ec))
			{
				Info.AvailableBackups.Add(I);
			}
		}
		if (!L.Ok())
		{
			Info.Name = Dir.Left(8);
			Info.Compatibility = EHorizonSaveCompatibility::Unreadable;
			Info.Problem = ReadErrorText(L.Error);
			Result.Add(MoveTemp(Info));
			continue;
		}
		const hp::SaveDocument& D = L.Document;
		Info.Name = FromUtf8(D.Meta.Get("Name", "?"));
		Info.LastSavedUtc = FromUnix(D.Header.SavedUnixUtc);
		LexFromString(Info.PlayTimeSeconds, *FromUtf8(D.Meta.Get("PlayTime", "0")));
		LexFromString(Info.PlayerCount, *FromUtf8(D.Meta.Get("Players", "0")));
		Info.bRecoveredFromBackup = L.Recovered();
		switch (hp::Evaluate(D.Header.SchemaVersion, UHorizonWorldSave::CurrentSchema, UHorizonWorldSave::MinSupportedSchema))
		{
		case hp::Compatibility::Migratable: Info.Compatibility = EHorizonSaveCompatibility::NeedsMigration; break;
		case hp::Compatibility::TooNew:
			Info.Compatibility = EHorizonSaveCompatibility::TooNew;
			Info.Problem = LOCTEXT("WorldTooNew", "Erstellt mit einer neueren Spielversion – bitte Spiel aktualisieren.");
			break;
		case hp::Compatibility::TooOld:
			Info.Compatibility = EHorizonSaveCompatibility::TooOld;
			Info.Problem = LOCTEXT("WorldTooOld", "Zu alte Version – wird nicht verändert.");
			break;
		default: break;
		}
		Result.Add(MoveTemp(Info));
	}
	Result.Sort([](const FHorizonWorldInfo& A, const FHorizonWorldInfo& B) { return A.LastSavedUtc > B.LastSavedUtc; });
	return Result;
}

FGuid UHorizonSaveSubsystem::CreateWorld(const FString& Name, int32 Seed, FText& OutError)
{
	UHorizonWorldSave* Save = NewObject<UHorizonWorldSave>(this);
	Save->WorldId = FGuid::NewGuid();
	Save->WorldName = Name.TrimStartAndEnd().Left(32);
	if (Save->WorldName.IsEmpty())
	{
		Save->WorldName = TEXT("Neue Insel");
	}
	Save->Seed = Seed;
	Save->CreatedUtc = FDateTime::UtcNow();
	if (!WriteWorld(*Save, /*bBlocking*/ true) || !IFileManager::Get().FileExists(*WorldPath(Save->WorldId)))
	{
		OutError = LOCTEXT("CreateFailed", "Welt konnte nicht angelegt werden (Speicherplatz/Rechte prüfen).");
		return FGuid();
	}
	return Save->WorldId;
}

UHorizonWorldSave* UHorizonSaveSubsystem::LoadWorld(const FGuid& WorldId, FHorizonLoadReport& Out)
{
	const FString Path = WorldPath(WorldId);
	const std::filesystem::path StdPath = ToStd(Path);
	const hp::LoadResult L = hp::Load(StdPath, hp::SaveKind::World);
	LogDiagnostics(L, Path);
	if (!L.Ok())
	{
		Out.Problem = ReadErrorText(L.Error);
		return nullptr;
	}

	const uint32 Schema = L.Document.Header.SchemaVersion;
	const hp::Compatibility Compat = hp::Evaluate(Schema, UHorizonWorldSave::CurrentSchema, UHorizonWorldSave::MinSupportedSchema);
	if (Compat == hp::Compatibility::TooNew || Compat == hp::Compatibility::TooOld)
	{
		Out.Problem = Compat == hp::Compatibility::TooNew
			? LOCTEXT("LoadTooNew", "Diese Welt wurde mit einer neueren Spielversion gespeichert. Sie wird nicht verändert.")
			: LOCTEXT("LoadTooOld", "Diese Welt ist zu alt für diese Version. Sie wird nicht verändert.");
		return nullptr;
	}

	UHorizonWorldSave* Save = Cast<UHorizonWorldSave>(Decode(L.Document));
	if (!Save)
	{
		Out.Problem = LOCTEXT("LoadDecode", "Weltdaten konnten nicht gelesen werden.");
		return nullptr;
	}
	if (Compat == hp::Compatibility::Migratable)
	{
		std::string CopyError;
		FString Log;
		if (!hp::PreserveBeforeMigration(StdPath, Schema, &CopyError) || !HorizonSaveMigrations::MigrateWorld(*Save, int32(Schema), Log))
		{
			UE_LOG(LogHorizonSave, Error, TEXT("Migration aborted: %s %s"), *FromUtf8(CopyError), *Log);
			Out.Problem = LOCTEXT("LoadMigrate", "Welt konnte nicht aktualisiert werden. Die Originaldatei bleibt unverändert.");
			return nullptr;
		}
		Out.bMigrated = true;
		Out.Notice = LOCTEXT("Migrated", "Welt wurde auf die aktuelle Version aktualisiert (Original gesichert).");
	}
	if (L.Recovered())
	{
		// Keep the damaged primary for diagnosis; the next save replaces it.
		IFileManager::Get().Copy(*(Path + TEXT(".corrupt")), *Path, true);
		Out.bRecovered = true;
		Out.Notice = FText::Format(LOCTEXT("Recovered", "Der letzte Spielstand war beschädigt. Backup {0} wurde geladen."), L.BackupIndex);
	}
	Save->WorldId = WorldId;
	Out.bOk = true;
	return Save;
}

bool UHorizonSaveSubsystem::WriteWorld(UHorizonWorldSave& Save, bool bBlocking)
{
	hp::SaveDocument Doc;
	Doc.Header.Kind = hp::SaveKind::World;
	Doc.Header.SchemaVersion = uint32(Save.SchemaVersion);
	Doc.Meta.Set("Name", ToUtf8(Save.WorldName));
	Doc.Meta.Set("PlayTime", ToUtf8(LexToString(FMath::FloorToInt64(Save.PlayTimeSeconds))));
	Doc.Meta.Set("Players", ToUtf8(LexToString(Save.Players.Num())));
	Doc.Meta.Set("Seed", ToUtf8(LexToString(Save.Seed)));
	Doc.Meta.Set("Build", ToUtf8(GetDefault<UGeneralProjectSettings>()->ProjectVersion));
	if (!Encode(&Save, Doc))
	{
		OnWorldSaved.Broadcast(false, LOCTEXT("EncodeFailed", "Speichern fehlgeschlagen (Serialisierung)."));
		return false;
	}

	++PendingWrites;
	TWeakObjectPtr<UHorizonSaveSubsystem> WeakThis(this);
	UE::Tasks::TTask<void> Task = WritePipe.Launch(TEXT("HorizonWriteWorld"), [WeakThis, Path = ToStd(WorldPath(Save.WorldId)), Doc = MoveTemp(Doc)]() mutable
	{
		const hp::WriteResult W = hp::Write(Path, std::move(Doc));
		AsyncTask(ENamedThreads::GameThread, [WeakThis, bOk = W.bOk, Error = FromUtf8(W.Error)]
		{
			UHorizonSaveSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}
			--Self->PendingWrites;
			if (!bOk)
			{
				UE_LOG(LogHorizonSave, Error, TEXT("World save failed: %s"), *Error);
			}
			Self->OnWorldSaved.Broadcast(bOk, bOk ? LOCTEXT("Saved", "Welt gespeichert")
				: LOCTEXT("WriteFailed", "Speichern fehlgeschlagen – letzter Spielstand bleibt erhalten."));
		});
	});
	if (bBlocking)
	{
		Task.Wait();
	}
	return true;
}

bool UHorizonSaveSubsystem::DeleteWorld(const FGuid& WorldId)
{
	FlushPendingWrites();
	return IFileManager::Get().DeleteDirectory(*FPaths::GetPath(WorldPath(WorldId)), false, true);
}

bool UHorizonSaveSubsystem::RestoreWorldBackup(const FGuid& WorldId, int32 BackupIndex, FText& OutError)
{
	FlushPendingWrites();
	const hp::WriteResult W = hp::PromoteBackup(ToStd(WorldPath(WorldId)), hp::SaveKind::World, BackupIndex);
	if (!W.bOk)
	{
		OutError = FText::Format(LOCTEXT("RestoreFailed", "Backup {0} ist nicht verwendbar."), BackupIndex);
	}
	return W.bOk;
}

#undef LOCTEXT_NAMESPACE
