// HORIZON – Islands of Tomorrow
// Engine-independent save container: format, integrity, atomic writes, backups, recovery, versioning.
// Pure C++20 so it is unit-tested outside Unreal (Tests/Persistence) and compiled unchanged by UBT.
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// UBT defines HORIZONPERSISTENCE_API as DLLEXPORT/DLLIMPORT for modular (editor) builds. This module includes no
// engine headers, so provide those two macros ourselves. Empty API macro for CMake/monolithic builds.
#ifndef DLLEXPORT
	#if defined(_MSC_VER)
		#define DLLEXPORT __declspec(dllexport)
		#define DLLIMPORT __declspec(dllimport)
	#else
		#define DLLEXPORT __attribute__((visibility("default")))
		#define DLLIMPORT __attribute__((visibility("default")))
	#endif
#endif
#ifndef HORIZONPERSISTENCE_API
	#define HORIZONPERSISTENCE_API
#endif

namespace horizon::persistence
{
	constexpr uint32_t FourCC(char A, char B, char C, char D)
	{
		return uint32_t(uint8_t(A)) | (uint32_t(uint8_t(B)) << 8) | (uint32_t(uint8_t(C)) << 16) | (uint32_t(uint8_t(D)) << 24);
	}

	constexpr uint32_t kMagic = FourCC('H', 'Z', 'S', 'V');
	constexpr uint16_t kContainerVersion = 1;
	constexpr size_t kHeaderSize = 64;
	constexpr int kDefaultBackupCount = 3;

	enum class SaveKind : uint32_t
	{
		World = FourCC('W', 'R', 'L', 'D'),
		Profile = FourCC('P', 'R', 'O', 'F'),
	};

	/** Header flag bits. Payload transforms are applied by the caller (e.g. Oodle in UE). */
	enum SaveFlags : uint16_t
	{
		FlagNone = 0,
		FlagCompressed = 1 << 0,
	};

	struct SaveHeader
	{
		uint16_t ContainerVersion = kContainerVersion;
		uint16_t Flags = FlagNone;
		SaveKind Kind = SaveKind::World;
		uint32_t SchemaVersion = 0;
		uint64_t Sequence = 0;       // Monotonic per file family; assigned by Write().
		int64_t SavedUnixUtc = 0;    // 0 → filled with current time by Write().
		uint32_t MetaSize = 0;       // Filled by Encode().
		uint32_t PayloadSize = 0;    // Filled by Encode().
		uint32_t RawPayloadSize = 0; // Uncompressed size (== PayloadSize when not compressed).
		uint32_t BodyCrc = 0;        // CRC32 over meta + payload; filled by Encode().
	};

	/** Small ordered key/value block readable without decoding the payload (slot lists, UI). */
	class SaveMeta
	{
	public:
		void Set(std::string_view Key, std::string_view Value)
		{
			for (auto& [K, V] : EntryList)
			{
				if (K == Key)
				{
					V = Value;
					return;
				}
			}
			EntryList.emplace_back(Key, Value);
		}

		[[nodiscard]] std::string Get(std::string_view Key, std::string_view Fallback = {}) const
		{
			for (const auto& [K, V] : EntryList)
			{
				if (K == Key)
				{
					return V;
				}
			}
			return std::string(Fallback);
		}

		[[nodiscard]] const std::vector<std::pair<std::string, std::string>>& Entries() const { return EntryList; }

	private:
		std::vector<std::pair<std::string, std::string>> EntryList;
	};

	struct SaveDocument
	{
		SaveHeader Header;
		SaveMeta Meta;
		std::vector<uint8_t> Payload;
	};

	enum class ReadError
	{
		None,
		NotFound,
		IoError,
		BadMagic,
		UnsupportedContainer,
		HeaderCorrupt,
		Truncated,
		BodyCorrupt,
		WrongKind,
	};

	HORIZONPERSISTENCE_API std::string_view ToString(ReadError Error);

	HORIZONPERSISTENCE_API uint32_t Crc32(std::span<const uint8_t> Data, uint32_t Seed = 0);

	/** Serializes a document. Header sizes and CRC are computed from the content. */
	HORIZONPERSISTENCE_API std::vector<uint8_t> Encode(const SaveDocument& Document);

	/** Validates and parses a document. With bHeaderAndMetaOnly the payload is skipped (and not CRC-checked). */
	HORIZONPERSISTENCE_API ReadError Decode(std::span<const uint8_t> Bytes, SaveDocument& Out, bool bHeaderAndMetaOnly = false);

	// ---------------------------------------------------------------- File family layout
	// <file>          primary
	// <file>.tmp      in-flight write (may be newer than primary after a crash)
	// <file>.bak1..N  rotated copies of previous primaries
	// <file>.v<N>.premigration  untouched original before a schema migration

	HORIZONPERSISTENCE_API std::filesystem::path TempPath(const std::filesystem::path& Target);
	HORIZONPERSISTENCE_API std::filesystem::path BackupPath(const std::filesystem::path& Target, int Index);
	HORIZONPERSISTENCE_API std::filesystem::path PreMigrationPath(const std::filesystem::path& Target, uint32_t FromVersion);

	struct WriteResult
	{
		bool bOk = false;
		uint64_t Sequence = 0;
		std::string Error;
	};

	/**
	 * Durable atomic write: tmp + fsync → rotate backups (primary is copied, never moved) → rename tmp over primary.
	 * On any failure the previous primary stays intact. Sequence is assigned as (highest valid sequence in family) + 1.
	 */
	HORIZONPERSISTENCE_API WriteResult Write(const std::filesystem::path& Target, SaveDocument Document, int BackupCount = kDefaultBackupCount);

	enum class LoadSource
	{
		None,
		Primary,
		Temp,
		Backup,
	};

	struct LoadResult
	{
		ReadError Error = ReadError::NotFound;
		LoadSource Source = LoadSource::None;
		int BackupIndex = 0;
		SaveDocument Document;
		std::vector<std::string> Diagnostics; // One line per rejected candidate.

		[[nodiscard]] bool Ok() const { return Error == ReadError::None; }
		[[nodiscard]] bool Recovered() const { return Ok() && Source == LoadSource::Backup; }
	};

	/**
	 * Loads the newest valid candidate: max(sequence) of {primary, tmp}, then bak1..N in order.
	 * Never modifies files.
	 */
	HORIZONPERSISTENCE_API LoadResult Load(const std::filesystem::path& Target, SaveKind ExpectedKind, int BackupCount = kDefaultBackupCount, bool bHeaderAndMetaOnly = false);

	/** Re-writes backup <Index> as the new primary (current primary becomes bak1). */
	HORIZONPERSISTENCE_API WriteResult PromoteBackup(const std::filesystem::path& Target, SaveKind Kind, int Index, int BackupCount = kDefaultBackupCount);

	/** Removes primary, tmp, backups and pre-migration copies of a family. */
	HORIZONPERSISTENCE_API void RemoveFamily(const std::filesystem::path& Target, int BackupCount = kDefaultBackupCount);

	// ---------------------------------------------------------------- Versioning

	enum class Compatibility
	{
		UpToDate,
		Migratable,
		TooOld,
		TooNew,
	};

	HORIZONPERSISTENCE_API Compatibility Evaluate(uint32_t FileVersion, uint32_t CurrentVersion, uint32_t MinSupportedVersion);

	/** Copies the primary to <file>.v<From>.premigration once. Must succeed before a migrated save may overwrite it. */
	HORIZONPERSISTENCE_API bool PreserveBeforeMigration(const std::filesystem::path& Target, uint32_t FromVersion, std::string* OutError = nullptr);
}
