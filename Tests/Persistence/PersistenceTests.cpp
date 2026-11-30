// HORIZON – Islands of Tomorrow · HorizonPersistence test suite (no external framework).
#include "HorizonPersistence/SaveContainer.h"

#include <cstdio>
#include <fstream>
#include <functional>
#include <iostream>
#include <unistd.h>

namespace fs = std::filesystem;
using namespace horizon::persistence;

namespace
{
	int GFailures = 0;

#define EXPECT(Cond)                                                                    \
	do                                                                                  \
	{                                                                                   \
		if (!(Cond))                                                                    \
		{                                                                               \
			++GFailures;                                                                \
			std::cerr << "  FAILED " << __FILE__ << ":" << __LINE__ << "  " #Cond "\n"; \
		}                                                                               \
	} while (0)

	struct TempDir
	{
		fs::path Path;
		TempDir()
		{
			static int Counter = 0;
			Path = fs::temp_directory_path() / ("horizon_tests_" + std::to_string(::getpid()) + "_" + std::to_string(Counter++));
			fs::remove_all(Path);
			fs::create_directories(Path);
		}
		~TempDir() { fs::remove_all(Path); }
	};

	SaveDocument MakeDoc(uint32_t Schema, std::string_view Name, size_t PayloadSize = 256)
	{
		SaveDocument D;
		D.Header.Kind = SaveKind::World;
		D.Header.SchemaVersion = Schema;
		D.Meta.Set("WorldName", Name);
		D.Meta.Set("PlayTime", "42");
		for (size_t I = 0; I < PayloadSize; ++I)
		{
			D.Payload.push_back(static_cast<uint8_t>(I * 31 + Name.size()));
		}
		return D;
	}

	std::vector<uint8_t> ReadFile(const fs::path& P)
	{
		std::ifstream In(P, std::ios::binary);
		return {std::istreambuf_iterator<char>(In), {}};
	}

	void WriteFile(const fs::path& P, const std::vector<uint8_t>& Bytes)
	{
		std::ofstream Out(P, std::ios::binary | std::ios::trunc);
		Out.write(reinterpret_cast<const char*>(Bytes.data()), static_cast<std::streamsize>(Bytes.size()));
	}

	void FlipByte(const fs::path& P, size_t Offset)
	{
		auto Bytes = ReadFile(P);
		Bytes.at(Offset) ^= 0x5A;
		WriteFile(P, Bytes);
	}

	// ------------------------------------------------------------------ Tests

	void Crc32KnownVector()
	{
		const std::string S = "123456789";
		EXPECT(Crc32(std::span(reinterpret_cast<const uint8_t*>(S.data()), S.size())) == 0xCBF43926u);
	}

	void EncodeDecodeRoundtrip()
	{
		SaveDocument In = MakeDoc(7, "Lagune");
		In.Header.Flags = FlagCompressed;
		In.Header.RawPayloadSize = 1000;
		SaveDocument Out;
		EXPECT(Decode(Encode(In), Out) == ReadError::None);
		EXPECT(Out.Header.SchemaVersion == 7);
		EXPECT(Out.Header.Flags == FlagCompressed);
		EXPECT(Out.Header.RawPayloadSize == 1000);
		EXPECT(Out.Meta.Get("WorldName") == "Lagune");
		EXPECT(Out.Meta.Get("Missing", "x") == "x");
		EXPECT(Out.Payload == In.Payload);
	}

	void DecodeRejectsGarbage()
	{
		SaveDocument Out;
		const std::vector<uint8_t> Junk(100, 0x11);
		EXPECT(Decode(Junk, Out) == ReadError::BadMagic);

		auto Bytes = Encode(MakeDoc(1, "A"));
		auto Truncated = Bytes;
		Truncated.resize(Bytes.size() - 10);
		EXPECT(Decode(Truncated, Out) == ReadError::Truncated);
		EXPECT(Decode(Truncated, Out, true) == ReadError::None); // Header/meta still intact → listable.

		auto BadHeader = Bytes;
		BadHeader[20] ^= 1;
		EXPECT(Decode(BadHeader, Out) == ReadError::HeaderCorrupt);

		auto BadBody = Bytes;
		BadBody.back() ^= 1;
		EXPECT(Decode(BadBody, Out) == ReadError::BodyCorrupt);

		auto Trailing = Bytes;
		Trailing.push_back(0);
		EXPECT(Decode(Trailing, Out) == ReadError::BodyCorrupt);
	}

	void WriteLoadAndSequence()
	{
		TempDir Dir;
		const fs::path Target = Dir.Path / "Worlds" / "abc" / "world.hzs";
		const WriteResult W1 = Write(Target, MakeDoc(1, "One"));
		const WriteResult W2 = Write(Target, MakeDoc(1, "Two"));
		EXPECT(W1.bOk && W2.bOk);
		EXPECT(W2.Sequence == W1.Sequence + 1);
		EXPECT(!fs::exists(TempPath(Target)));
		EXPECT(fs::exists(BackupPath(Target, 1)));

		const LoadResult L = Load(Target, SaveKind::World);
		EXPECT(L.Ok() && L.Source == LoadSource::Primary);
		EXPECT(L.Document.Meta.Get("WorldName") == "Two");
		EXPECT(L.Document.Header.SavedUnixUtc > 0);
	}

	void BackupRotationKeepsN()
	{
		TempDir Dir;
		const fs::path Target = Dir.Path / "world.hzs";
		for (int I = 0; I < 6; ++I)
		{
			EXPECT(Write(Target, MakeDoc(1, "Gen" + std::to_string(I)), 3).bOk);
		}
		EXPECT(!fs::exists(BackupPath(Target, 4)));
		SaveDocument D;
		EXPECT(Decode(ReadFile(BackupPath(Target, 1)), D) == ReadError::None && D.Meta.Get("WorldName") == "Gen4");
		EXPECT(Decode(ReadFile(BackupPath(Target, 3)), D) == ReadError::None && D.Meta.Get("WorldName") == "Gen2");
	}

	void RecoversFromCorruptPrimary()
	{
		TempDir Dir;
		const fs::path Target = Dir.Path / "world.hzs";
		EXPECT(Write(Target, MakeDoc(1, "Good")).bOk);
		EXPECT(Write(Target, MakeDoc(1, "Latest")).bOk);
		FlipByte(Target, fs::file_size(Target) - 3);

		const LoadResult L = Load(Target, SaveKind::World);
		EXPECT(L.Ok() && L.Recovered() && L.BackupIndex == 1);
		EXPECT(L.Document.Meta.Get("WorldName") == "Good");
		EXPECT(!L.Diagnostics.empty());
	}

	void CorruptPrimaryDoesNotEvictGoodBackup()
	{
		TempDir Dir;
		const fs::path Target = Dir.Path / "world.hzs";
		EXPECT(Write(Target, MakeDoc(1, "A")).bOk);
		EXPECT(Write(Target, MakeDoc(1, "B")).bOk); // bak1 = A
		FlipByte(Target, 70);                        // primary B corrupt
		EXPECT(Write(Target, MakeDoc(1, "C")).bOk); // A shifts to bak2, corrupt B is not kept
		SaveDocument D;
		EXPECT(!fs::exists(BackupPath(Target, 1)));
		EXPECT(Decode(ReadFile(BackupPath(Target, 2)), D) == ReadError::None && D.Meta.Get("WorldName") == "A");
		EXPECT(Load(Target, SaveKind::World).Document.Meta.Get("WorldName") == "C");
	}

	void PrefersNewerCompleteTemp()
	{
		// Simulates a crash after tmp was flushed but before the rename.
		TempDir Dir;
		const fs::path Target = Dir.Path / "world.hzs";
		EXPECT(Write(Target, MakeDoc(1, "Old")).bOk);
		SaveDocument Newer = MakeDoc(1, "Crashed");
		Newer.Header.Sequence = 99;
		WriteFile(TempPath(Target), Encode(Newer));

		const LoadResult L = Load(Target, SaveKind::World);
		EXPECT(L.Ok() && L.Source == LoadSource::Temp);
		EXPECT(L.Document.Meta.Get("WorldName") == "Crashed");

		// Next write must continue after the highest sequence and clean up the tmp.
		const WriteResult W = Write(Target, MakeDoc(1, "After"));
		EXPECT(W.bOk && W.Sequence == 100);
		EXPECT(!fs::exists(TempPath(Target)));
	}

	void IgnoresTruncatedTemp()
	{
		TempDir Dir;
		const fs::path Target = Dir.Path / "world.hzs";
		EXPECT(Write(Target, MakeDoc(1, "Stable")).bOk);
		auto Partial = Encode(MakeDoc(1, "Partial", 4096));
		Partial.resize(Partial.size() / 2);
		WriteFile(TempPath(Target), Partial);

		const LoadResult L = Load(Target, SaveKind::World);
		EXPECT(L.Ok() && L.Source == LoadSource::Primary && L.Document.Meta.Get("WorldName") == "Stable");
	}

	void WrongKindRejected()
	{
		TempDir Dir;
		const fs::path Target = Dir.Path / "p.hzp";
		SaveDocument D = MakeDoc(1, "X");
		D.Header.Kind = SaveKind::Profile;
		EXPECT(Write(Target, D).bOk);
		EXPECT(Load(Target, SaveKind::World).Error == ReadError::WrongKind);
		EXPECT(Load(Target, SaveKind::Profile).Ok());
	}

	void MissingIsNotFound()
	{
		TempDir Dir;
		EXPECT(Load(Dir.Path / "none.hzs", SaveKind::World).Error == ReadError::NotFound);
	}

	void HeaderOnlyLoadForListing()
	{
		TempDir Dir;
		const fs::path Target = Dir.Path / "world.hzs";
		EXPECT(Write(Target, MakeDoc(3, "Listed", 10000)).bOk);
		const LoadResult L = Load(Target, SaveKind::World, kDefaultBackupCount, true);
		EXPECT(L.Ok() && L.Document.Payload.empty() && L.Document.Meta.Get("WorldName") == "Listed");
		EXPECT(L.Document.Header.SchemaVersion == 3);
	}

	void PromoteBackupRestoresOlderState()
	{
		TempDir Dir;
		const fs::path Target = Dir.Path / "world.hzs";
		EXPECT(Write(Target, MakeDoc(1, "A")).bOk);
		EXPECT(Write(Target, MakeDoc(1, "B")).bOk);
		EXPECT(PromoteBackup(Target, SaveKind::World, 1).bOk);
		EXPECT(Load(Target, SaveKind::World).Document.Meta.Get("WorldName") == "A");
		SaveDocument D;
		EXPECT(Decode(ReadFile(BackupPath(Target, 1)), D) == ReadError::None && D.Meta.Get("WorldName") == "B");
		EXPECT(!PromoteBackup(Target, SaveKind::World, 3).bOk);
	}

	void VersionEvaluation()
	{
		EXPECT(Evaluate(3, 3, 1) == Compatibility::UpToDate);
		EXPECT(Evaluate(2, 3, 1) == Compatibility::Migratable);
		EXPECT(Evaluate(0, 3, 1) == Compatibility::TooOld);
		EXPECT(Evaluate(4, 3, 1) == Compatibility::TooNew);
	}

	void PreMigrationCopyIsWrittenOnce()
	{
		TempDir Dir;
		const fs::path Target = Dir.Path / "world.hzs";
		EXPECT(Write(Target, MakeDoc(1, "V1")).bOk);
		EXPECT(PreserveBeforeMigration(Target, 1));
		EXPECT(Write(Target, MakeDoc(2, "V2")).bOk);
		EXPECT(PreserveBeforeMigration(Target, 1)); // must not overwrite the original copy
		SaveDocument D;
		EXPECT(Decode(ReadFile(PreMigrationPath(Target, 1)), D) == ReadError::None && D.Meta.Get("WorldName") == "V1");

		RemoveFamily(Target);
		EXPECT(!fs::exists(Target) && !fs::exists(BackupPath(Target, 1)) && !fs::exists(PreMigrationPath(Target, 1)));
	}

	void UnicodePaths()
	{
		TempDir Dir;
		const fs::path Target = Dir.Path / fs::path(u8"Welt Ünïcødé 🌴") / "world.hzs";
		EXPECT(Write(Target, MakeDoc(1, "Ü")).bOk);
		EXPECT(Load(Target, SaveKind::World).Ok());
	}
}

int main()
{
	const std::pair<const char*, std::function<void()>> Tests[] = {
		{"Crc32KnownVector", Crc32KnownVector},
		{"EncodeDecodeRoundtrip", EncodeDecodeRoundtrip},
		{"DecodeRejectsGarbage", DecodeRejectsGarbage},
		{"WriteLoadAndSequence", WriteLoadAndSequence},
		{"BackupRotationKeepsN", BackupRotationKeepsN},
		{"RecoversFromCorruptPrimary", RecoversFromCorruptPrimary},
		{"CorruptPrimaryDoesNotEvictGoodBackup", CorruptPrimaryDoesNotEvictGoodBackup},
		{"PrefersNewerCompleteTemp", PrefersNewerCompleteTemp},
		{"IgnoresTruncatedTemp", IgnoresTruncatedTemp},
		{"WrongKindRejected", WrongKindRejected},
		{"MissingIsNotFound", MissingIsNotFound},
		{"HeaderOnlyLoadForListing", HeaderOnlyLoadForListing},
		{"PromoteBackupRestoresOlderState", PromoteBackupRestoresOlderState},
		{"VersionEvaluation", VersionEvaluation},
		{"PreMigrationCopyIsWrittenOnce", PreMigrationCopyIsWrittenOnce},
		{"UnicodePaths", UnicodePaths},
	};
	for (const auto& [Name, Fn] : Tests)
	{
		const int Before = GFailures;
		Fn();
		std::cout << (GFailures == Before ? "[ OK ] " : "[FAIL] ") << Name << "\n";
	}
	std::cout << (GFailures ? "FAILED: " : "ALL PASSED ") << GFailures << " failure(s)\n";
	return GFailures ? 1 : 0;
}
