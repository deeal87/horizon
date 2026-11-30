// HORIZON – Islands of Tomorrow
#include "HorizonPersistence/SaveContainer.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <system_error>

#if defined(_WIN32)
	#include <io.h>
#else
	#include <fcntl.h>
	#include <unistd.h>
#endif

namespace horizon::persistence
{
	namespace fs = std::filesystem;

	namespace
	{
		// ------------------------------------------------------------ Little-endian helpers
		class ByteWriter
		{
		public:
			explicit ByteWriter(std::vector<uint8_t>& InOut) : Out(InOut) {}

			template <typename T>
			void Put(T Value)
			{
				using U = std::make_unsigned_t<T>;
				U Bits = static_cast<U>(Value);
				for (size_t I = 0; I < sizeof(T); ++I)
				{
					Out.push_back(static_cast<uint8_t>(Bits >> (8 * I)));
				}
			}

			void PutBytes(std::span<const uint8_t> Bytes) { Out.insert(Out.end(), Bytes.begin(), Bytes.end()); }

			void PutString(std::string_view S)
			{
				Put<uint32_t>(static_cast<uint32_t>(S.size()));
				Out.insert(Out.end(), S.begin(), S.end());
			}

		private:
			std::vector<uint8_t>& Out;
		};

		class ByteReader
		{
		public:
			explicit ByteReader(std::span<const uint8_t> InData) : Data(InData) {}

			template <typename T>
			bool Get(T& OutValue)
			{
				if (Remaining() < sizeof(T))
				{
					return false;
				}
				using U = std::make_unsigned_t<T>;
				U Bits = 0;
				for (size_t I = 0; I < sizeof(T); ++I)
				{
					Bits |= static_cast<U>(static_cast<U>(Data[Pos + I]) << (8 * I));
				}
				Pos += sizeof(T);
				OutValue = static_cast<T>(Bits);
				return true;
			}

			bool GetString(std::string& OutString)
			{
				uint32_t Size = 0;
				if (!Get(Size) || Remaining() < Size)
				{
					return false;
				}
				OutString.assign(reinterpret_cast<const char*>(Data.data() + Pos), Size);
				Pos += Size;
				return true;
			}

			[[nodiscard]] size_t Remaining() const { return Data.size() - Pos; }

		private:
			std::span<const uint8_t> Data;
			size_t Pos = 0;
		};

		constexpr std::array<uint32_t, 256> MakeCrcTable()
		{
			std::array<uint32_t, 256> Table{};
			for (uint32_t I = 0; I < 256; ++I)
			{
				uint32_t C = I;
				for (int K = 0; K < 8; ++K)
				{
					C = (C & 1u) ? (0xEDB88320u ^ (C >> 1)) : (C >> 1);
				}
				Table[I] = C;
			}
			return Table;
		}

		constexpr auto kCrcTable = MakeCrcTable();
		constexpr size_t kHeaderCrcOffset = kHeaderSize - sizeof(uint32_t);

		std::vector<uint8_t> EncodeMeta(const SaveMeta& Meta)
		{
			std::vector<uint8_t> Bytes;
			ByteWriter W(Bytes);
			W.Put<uint32_t>(static_cast<uint32_t>(Meta.Entries().size()));
			for (const auto& [Key, Value] : Meta.Entries())
			{
				W.PutString(Key);
				W.PutString(Value);
			}
			return Bytes;
		}

		bool DecodeMeta(std::span<const uint8_t> Bytes, SaveMeta& Out)
		{
			ByteReader R(Bytes);
			uint32_t Count = 0;
			if (!R.Get(Count))
			{
				return false;
			}
			for (uint32_t I = 0; I < Count; ++I)
			{
				std::string Key, Value;
				if (!R.GetString(Key) || !R.GetString(Value))
				{
					return false;
				}
				Out.Set(Key, Value);
			}
			return R.Remaining() == 0;
		}

		// ------------------------------------------------------------ File IO
		std::FILE* OpenFile(const fs::path& Path, const char* Mode)
		{
#if defined(_WIN32)
			const std::wstring WideMode(Mode, Mode + std::char_traits<char>::length(Mode));
			std::FILE* File = nullptr;
			return _wfopen_s(&File, Path.c_str(), WideMode.c_str()) == 0 ? File : nullptr;
#else
			return std::fopen(Path.c_str(), Mode);
#endif
		}

		bool ReadAll(const fs::path& Path, std::vector<uint8_t>& Out, ReadError& OutError)
		{
			std::error_code Ec;
			if (!fs::exists(Path, Ec))
			{
				OutError = ReadError::NotFound;
				return false;
			}
			std::FILE* File = OpenFile(Path, "rb");
			if (!File)
			{
				OutError = ReadError::IoError;
				return false;
			}
			const auto Size = fs::file_size(Path, Ec);
			Out.resize(Ec ? 0 : static_cast<size_t>(Size));
			const size_t Read = Out.empty() ? 0 : std::fread(Out.data(), 1, Out.size(), File);
			std::fclose(File);
			if (Ec || Read != Out.size())
			{
				OutError = ReadError::IoError;
				return false;
			}
			return true;
		}

		/** Writes and flushes to stable storage before returning. */
		bool WriteDurable(const fs::path& Path, std::span<const uint8_t> Bytes, std::string& OutError)
		{
			std::FILE* File = OpenFile(Path, "wb");
			if (!File)
			{
				OutError = "cannot open " + Path.string();
				return false;
			}
			bool bOk = std::fwrite(Bytes.data(), 1, Bytes.size(), File) == Bytes.size();
			bOk = bOk && std::fflush(File) == 0;
#if defined(_WIN32)
			bOk = bOk && _commit(_fileno(File)) == 0;
#else
			bOk = bOk && ::fsync(fileno(File)) == 0;
#endif
			bOk = (std::fclose(File) == 0) && bOk;
			if (!bOk)
			{
				OutError = "write failed for " + Path.string();
			}
			return bOk;
		}

		void SyncDirectory([[maybe_unused]] const fs::path& Dir)
		{
#if !defined(_WIN32)
			const int Fd = ::open(Dir.c_str(), O_RDONLY);
			if (Fd >= 0)
			{
				::fsync(Fd);
				::close(Fd);
			}
#endif
		}

		struct Candidate
		{
			ReadError Error = ReadError::NotFound;
			SaveDocument Document;
		};

		Candidate ReadCandidate(const fs::path& Path, SaveKind Kind, bool bHeaderOnly)
		{
			Candidate C;
			std::vector<uint8_t> Bytes;
			if (!ReadAll(Path, Bytes, C.Error))
			{
				return C;
			}
			C.Error = Decode(Bytes, C.Document, bHeaderOnly);
			if (C.Error == ReadError::None && C.Document.Header.Kind != Kind)
			{
				C.Error = ReadError::WrongKind;
			}
			return C;
		}

		uint64_t HighestSequence(const fs::path& Target, SaveKind Kind, int BackupCount)
		{
			uint64_t Highest = 0;
			auto Consider = [&](const fs::path& P)
			{
				if (const Candidate C = ReadCandidate(P, Kind, true); C.Error == ReadError::None)
				{
					Highest = std::max(Highest, C.Document.Header.Sequence);
				}
			};
			Consider(Target);
			Consider(TempPath(Target));
			for (int I = 1; I <= BackupCount; ++I)
			{
				Consider(BackupPath(Target, I));
			}
			return Highest;
		}

		fs::path WithSuffix(const fs::path& Target, std::string_view Suffix)
		{
			fs::path P = Target;
			P += std::string(Suffix);
			return P;
		}
	}

	// ---------------------------------------------------------------- Encoding

	std::string_view ToString(ReadError Error)
	{
		switch (Error)
		{
		case ReadError::None: return "ok";
		case ReadError::NotFound: return "not found";
		case ReadError::IoError: return "io error";
		case ReadError::BadMagic: return "not a Horizon save";
		case ReadError::UnsupportedContainer: return "unsupported container version";
		case ReadError::HeaderCorrupt: return "header corrupt";
		case ReadError::Truncated: return "file truncated";
		case ReadError::BodyCorrupt: return "content corrupt";
		case ReadError::WrongKind: return "wrong save type";
		}
		return "unknown";
	}

	uint32_t Crc32(std::span<const uint8_t> Data, uint32_t Seed)
	{
		uint32_t C = ~Seed;
		for (const uint8_t B : Data)
		{
			C = kCrcTable[(C ^ B) & 0xFFu] ^ (C >> 8);
		}
		return ~C;
	}

	std::vector<uint8_t> Encode(const SaveDocument& Document)
	{
		const std::vector<uint8_t> Meta = EncodeMeta(Document.Meta);
		const uint32_t MetaCrc = Crc32(Meta);
		const uint32_t BodyCrc = Crc32(Document.Payload, MetaCrc);

		std::vector<uint8_t> Bytes;
		Bytes.reserve(kHeaderSize + Meta.size() + Document.Payload.size());
		ByteWriter W(Bytes);
		const SaveHeader& H = Document.Header;
		W.Put<uint32_t>(kMagic);
		W.Put<uint16_t>(kContainerVersion);
		W.Put<uint16_t>(H.Flags);
		W.Put<uint32_t>(static_cast<uint32_t>(H.Kind));
		W.Put<uint32_t>(H.SchemaVersion);
		W.Put<uint64_t>(H.Sequence);
		W.Put<int64_t>(H.SavedUnixUtc);
		W.Put<uint32_t>(static_cast<uint32_t>(Meta.size()));
		W.Put<uint32_t>(static_cast<uint32_t>(Document.Payload.size()));
		W.Put<uint32_t>(H.RawPayloadSize ? H.RawPayloadSize : static_cast<uint32_t>(Document.Payload.size()));
		W.Put<uint32_t>(BodyCrc);
		Bytes.resize(kHeaderCrcOffset, 0); // reserved
		W.Put<uint32_t>(Crc32(std::span(Bytes.data(), kHeaderCrcOffset)));
		W.PutBytes(Meta);
		W.PutBytes(Document.Payload);
		return Bytes;
	}

	ReadError Decode(std::span<const uint8_t> Bytes, SaveDocument& Out, bool bHeaderAndMetaOnly)
	{
		if (Bytes.size() < kHeaderSize)
		{
			return Bytes.size() >= 4 && Bytes[0] == 'H' && Bytes[1] == 'Z' ? ReadError::Truncated : ReadError::BadMagic;
		}
		ByteReader R(Bytes);
		uint32_t Magic = 0, Kind = 0;
		SaveHeader H;
		R.Get(Magic);
		if (Magic != kMagic)
		{
			return ReadError::BadMagic;
		}
		R.Get(H.ContainerVersion);
		R.Get(H.Flags);
		R.Get(Kind);
		R.Get(H.SchemaVersion);
		R.Get(H.Sequence);
		R.Get(H.SavedUnixUtc);
		R.Get(H.MetaSize);
		R.Get(H.PayloadSize);
		R.Get(H.RawPayloadSize);
		R.Get(H.BodyCrc);
		H.Kind = static_cast<SaveKind>(Kind);

		uint32_t StoredHeaderCrc = 0;
		ByteReader(Bytes.subspan(kHeaderCrcOffset)).Get(StoredHeaderCrc);
		if (StoredHeaderCrc != Crc32(Bytes.first(kHeaderCrcOffset)))
		{
			return ReadError::HeaderCorrupt;
		}
		if (H.ContainerVersion > kContainerVersion)
		{
			return ReadError::UnsupportedContainer;
		}
		const uint64_t BodyEnd = uint64_t(kHeaderSize) + H.MetaSize + H.PayloadSize;
		if (Bytes.size() < (bHeaderAndMetaOnly ? kHeaderSize + H.MetaSize : BodyEnd))
		{
			return ReadError::Truncated;
		}

		const auto MetaBytes = Bytes.subspan(kHeaderSize, H.MetaSize);
		SaveDocument Doc;
		Doc.Header = H;
		if (!bHeaderAndMetaOnly)
		{
			const auto PayloadBytes = Bytes.subspan(kHeaderSize + H.MetaSize, H.PayloadSize);
			if (Crc32(PayloadBytes, Crc32(MetaBytes)) != H.BodyCrc || Bytes.size() != BodyEnd)
			{
				return ReadError::BodyCorrupt;
			}
			Doc.Payload.assign(PayloadBytes.begin(), PayloadBytes.end());
		}
		if (!DecodeMeta(MetaBytes, Doc.Meta))
		{
			return ReadError::BodyCorrupt;
		}
		Out = std::move(Doc);
		return ReadError::None;
	}

	// ---------------------------------------------------------------- Paths

	fs::path TempPath(const fs::path& Target) { return WithSuffix(Target, ".tmp"); }
	fs::path BackupPath(const fs::path& Target, int Index) { return WithSuffix(Target, ".bak" + std::to_string(Index)); }
	fs::path PreMigrationPath(const fs::path& Target, uint32_t FromVersion) { return WithSuffix(Target, ".v" + std::to_string(FromVersion) + ".premigration"); }

	// ---------------------------------------------------------------- Write / Load

	WriteResult Write(const fs::path& Target, SaveDocument Document, int BackupCount)
	{
		WriteResult Result;
		std::error_code Ec;
		if (Target.has_parent_path())
		{
			fs::create_directories(Target.parent_path(), Ec);
			if (Ec)
			{
				Result.Error = "cannot create directory: " + Ec.message();
				return Result;
			}
		}

		SaveHeader& H = Document.Header;
		H.Sequence = HighestSequence(Target, H.Kind, BackupCount) + 1;
		if (H.SavedUnixUtc == 0)
		{
			H.SavedUnixUtc = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
		}

		const fs::path Tmp = TempPath(Target);
		if (!WriteDurable(Tmp, Encode(Document), Result.Error))
		{
			fs::remove(Tmp, Ec);
			return Result;
		}

		// Verify what actually landed on disk before it may replace anything.
		if (const Candidate Check = ReadCandidate(Tmp, H.Kind, false); Check.Error != ReadError::None)
		{
			Result.Error = "verification failed: " + std::string(ToString(Check.Error));
			fs::remove(Tmp, Ec);
			return Result;
		}

		if (fs::exists(Target, Ec) && BackupCount > 0)
		{
			for (int I = BackupCount; I > 1; --I)
			{
				if (fs::exists(BackupPath(Target, I - 1), Ec))
				{
					fs::rename(BackupPath(Target, I - 1), BackupPath(Target, I), Ec);
				}
			}
			// Only keep valid primaries as backups; a corrupt primary must not push out a good backup chain.
			if (ReadCandidate(Target, H.Kind, false).Error == ReadError::None)
			{
				fs::copy_file(Target, BackupPath(Target, 1), fs::copy_options::overwrite_existing, Ec);
			}
		}

		fs::rename(Tmp, Target, Ec);
		if (Ec)
		{
			Result.Error = "atomic replace failed: " + Ec.message();
			return Result; // tmp stays and is still picked up by Load() via its higher sequence.
		}
		SyncDirectory(Target.parent_path());

		Result.bOk = true;
		Result.Sequence = H.Sequence;
		return Result;
	}

	LoadResult Load(const fs::path& Target, SaveKind ExpectedKind, int BackupCount, bool bHeaderAndMetaOnly)
	{
		LoadResult Result;
		auto Reject = [&Result](const fs::path& P, ReadError E)
		{
			if (E != ReadError::NotFound)
			{
				Result.Diagnostics.push_back(P.filename().string() + ": " + std::string(ToString(E)));
			}
		};

		Candidate Primary = ReadCandidate(Target, ExpectedKind, bHeaderAndMetaOnly);
		Candidate Temp = ReadCandidate(TempPath(Target), ExpectedKind, bHeaderAndMetaOnly);
		Reject(Target, Primary.Error);
		Reject(TempPath(Target), Temp.Error);

		const bool bPrimaryOk = Primary.Error == ReadError::None;
		const bool bTempOk = Temp.Error == ReadError::None;
		if (bPrimaryOk || bTempOk)
		{
			const bool bUseTemp = bTempOk && (!bPrimaryOk || Temp.Document.Header.Sequence > Primary.Document.Header.Sequence);
			Result.Error = ReadError::None;
			Result.Source = bUseTemp ? LoadSource::Temp : LoadSource::Primary;
			Result.Document = std::move(bUseTemp ? Temp.Document : Primary.Document);
			return Result;
		}

		for (int I = 1; I <= BackupCount; ++I)
		{
			Candidate Backup = ReadCandidate(BackupPath(Target, I), ExpectedKind, bHeaderAndMetaOnly);
			if (Backup.Error == ReadError::None)
			{
				Result.Error = ReadError::None;
				Result.Source = LoadSource::Backup;
				Result.BackupIndex = I;
				Result.Document = std::move(Backup.Document);
				return Result;
			}
			Reject(BackupPath(Target, I), Backup.Error);
		}

		Result.Error = Primary.Error;
		if (Result.Error == ReadError::NotFound && !Result.Diagnostics.empty())
		{
			Result.Error = ReadError::BodyCorrupt;
		}
		return Result;
	}

	WriteResult PromoteBackup(const fs::path& Target, SaveKind Kind, int Index, int BackupCount)
	{
		Candidate Backup = ReadCandidate(BackupPath(Target, Index), Kind, false);
		if (Backup.Error != ReadError::None)
		{
			return {false, 0, "backup " + std::to_string(Index) + ": " + std::string(ToString(Backup.Error))};
		}
		Backup.Document.Header.SavedUnixUtc = 0;
		return Write(Target, std::move(Backup.Document), BackupCount);
	}

	void RemoveFamily(const fs::path& Target, int BackupCount)
	{
		std::error_code Ec;
		fs::remove(Target, Ec);
		fs::remove(TempPath(Target), Ec);
		for (int I = 1; I <= BackupCount; ++I)
		{
			fs::remove(BackupPath(Target, I), Ec);
		}
		if (!Target.has_parent_path() || !fs::is_directory(Target.parent_path(), Ec))
		{
			return;
		}
		const std::string Prefix = Target.filename().string() + ".v";
		for (const auto& Entry : fs::directory_iterator(Target.parent_path(), Ec))
		{
			const std::string Name = Entry.path().filename().string();
			if (Name.starts_with(Prefix) && Name.ends_with(".premigration"))
			{
				fs::remove(Entry.path(), Ec);
			}
		}
	}

	// ---------------------------------------------------------------- Versioning

	Compatibility Evaluate(uint32_t FileVersion, uint32_t CurrentVersion, uint32_t MinSupportedVersion)
	{
		if (FileVersion > CurrentVersion)
		{
			return Compatibility::TooNew;
		}
		if (FileVersion < MinSupportedVersion)
		{
			return Compatibility::TooOld;
		}
		return FileVersion == CurrentVersion ? Compatibility::UpToDate : Compatibility::Migratable;
	}

	bool PreserveBeforeMigration(const fs::path& Target, uint32_t FromVersion, std::string* OutError)
	{
		std::error_code Ec;
		const fs::path Dest = PreMigrationPath(Target, FromVersion);
		if (fs::exists(Dest, Ec))
		{
			return true;
		}
		if (!fs::exists(Target, Ec))
		{
			return true; // Nothing on disk that could be lost (e.g. loaded from tmp/backup only).
		}
		fs::copy_file(Target, Dest, fs::copy_options::none, Ec);
		if (Ec && OutError)
		{
			*OutError = Ec.message();
		}
		return !Ec;
	}
}
