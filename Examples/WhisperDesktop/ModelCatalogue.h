#pragma once
// Immutable metadata for identifying and verifying known, already-local Whisper models.
// This catalogue contains no model download endpoints and never loads or fetches weights.
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace WhisperDesktop::ModelCatalogue
{
	enum class FileFormat : std::uint8_t { ClassicGgml, Gguf };
	enum class Verification : std::uint8_t
	{
		Verified, InvalidCatalogueEntry, FileTooSmall, FileTooLarge,
		FormatMismatch, HashMismatch
	};
	struct Record
	{
		const char* id;
		const char* displayName;
		const char* fileName;
		const char* formatLabel;
		FileFormat format;
		const char* sourceRevision;
		const char* sourcePageUrl;
		const char* licenseId;
		const char* licenseUrl;
		const char* sha256;
		std::uint64_t minimumBytes;
		std::uint64_t maximumBytes;
	};

	inline constexpr char sourceRevision[] = "0b364b566045a405be7225ee1e415a073e04da77";
	inline constexpr char repositoryPage[] = "https://huggingface.co/ggerganov/whisper.cpp/tree/0b364b566045a405be7225ee1e415a073e04da77";
	inline constexpr char licensePage[] = "https://huggingface.co/ggerganov/whisper.cpp";
	inline constexpr std::uint64_t MiB = 1024ULL * 1024ULL;
	inline constexpr std::uint32_t classicGgmlMagic = 0x67676d6c;
	inline constexpr std::uint32_t ggufMagic = 0x46554747;

	// These immutable source and licence fields describe known local models.
	// A file is accepted only when its byte range, format magic and full SHA-256 match.
	inline constexpr std::array<Record, 7> records{{
		{ "whisper.tiny.en", "Whisper Tiny (English only)", "ggml-tiny.en.bin", "GGML", FileFormat::ClassicGgml, sourceRevision,
		  repositoryPage, "MIT", licensePage, "921e4cf8686fdd993dcd081a5da5b6c365bfde1162e72b08d75ac75289920b1f", 64ULL*MiB, 100ULL*MiB },
		{ "whisper.base", "Whisper Base (multilingual)", "ggml-base.bin", "GGML", FileFormat::ClassicGgml, sourceRevision,
		  repositoryPage, "MIT", licensePage, "60ed5bc3dd14eea856493d334349b405782ddcaf0028d4b5df4088345fba2efe", 120ULL*MiB, 180ULL*MiB },
		{ "whisper.base.q5_1", "Whisper Base Q5_1 (multilingual)", "ggml-base-q5_1.bin", "GGML", FileFormat::ClassicGgml, sourceRevision,
		  repositoryPage, "MIT", licensePage, "422f1ae452ade6f30a004d7e5c6a43195e4433bc370bf23fac9cc591f01a8898", 50ULL*MiB, 80ULL*MiB },
		{ "whisper.small", "Whisper Small (multilingual)", "ggml-small.bin", "GGML", FileFormat::ClassicGgml, sourceRevision,
		  repositoryPage, "MIT", licensePage, "1be3a9b2063867b937e64e2ec7483364a79917e157fa98c5d94b5c1fffea987b", 450ULL*MiB, 550ULL*MiB },
		{ "whisper.small.q8_0", "Whisper Small Q8_0 (multilingual)", "ggml-small-q8_0.bin", "GGML", FileFormat::ClassicGgml, sourceRevision,
		  repositoryPage, "MIT", licensePage, "49c8fb02b65e6049d5fa6c04f81f53b867b5ec9540406812c643f177317f779f", 240ULL*MiB, 320ULL*MiB },
		{ "whisper.medium", "Whisper Medium (multilingual)", "ggml-medium.bin", "GGML", FileFormat::ClassicGgml, sourceRevision,
		  repositoryPage, "MIT", licensePage, "6c14d5adee5f86394037b4e4e8b59f1673b6cee10e3cf0b11bbdbee79c156208", 1400ULL*MiB, 1700ULL*MiB },
		{ "whisper.medium.q5_0", "Whisper Medium Q5_0 (multilingual)", "ggml-medium-q5_0.bin", "GGML", FileFormat::ClassicGgml, sourceRevision,
		  repositoryPage, "MIT", licensePage, "19fea4b380c3a618ec4723c3eef2eb785ffba0d0538cf43f8f235e7b3b34220f", 500ULL*MiB, 620ULL*MiB }
	}};

	inline bool nonEmpty( const char* value ) noexcept { return value != nullptr && value[0] != '\0'; }

	inline bool isHex( std::string_view value, std::size_t exactLength ) noexcept
	{
		if( value.size() != exactLength ) return false;
		for( char c : value )
			if( !( (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F') ) )
				return false;
		return true;
	}

	inline bool isSafeLeafFileName( std::string_view value ) noexcept
	{
		if( value.empty() || value == "." || value == ".." || value.find("..") != std::string_view::npos )
			return false;
		for( char c : value )
			if( c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' )
				return false;
		return true;
	}

	inline bool isValidRecord( const Record& record ) noexcept
	{
		if( !nonEmpty(record.id) || !nonEmpty(record.displayName) || !nonEmpty(record.fileName) ||
			!nonEmpty(record.formatLabel) || !nonEmpty(record.sourceRevision) ||
			!nonEmpty(record.sourcePageUrl) || !nonEmpty(record.licenseId) || !nonEmpty(record.licenseUrl) ||
			!nonEmpty(record.sha256) )
			return false;
		if( !isSafeLeafFileName(record.id) || !isSafeLeafFileName(record.fileName) ||
			!isHex(record.sourceRevision, 40) || !isHex(record.sha256, 64) ||
			record.minimumBytes == 0 || record.maximumBytes <= record.minimumBytes ||
			(record.format != FileFormat::ClassicGgml && record.format != FileFormat::Gguf) )
			return false;
		if( std::string_view(record.sourceRevision) != sourceRevision ||
			std::string_view(record.sourcePageUrl) != repositoryPage ||
			std::string_view(record.licenseId) != "MIT" ||
			std::string_view(record.licenseUrl) != licensePage )
			return false;
		const std::string_view fileName(record.fileName);
		const std::size_t extensionAt = fileName.find_last_of('.');
		if( extensionAt == std::string_view::npos ) return false;
		const std::string_view extension = fileName.substr(extensionAt);
		if( record.format == FileFormat::ClassicGgml && extension != ".bin" ) return false;
		if( record.format == FileFormat::Gguf && extension != ".gguf" ) return false;
		return true;
	}

	inline const Record* findById( std::string_view id ) noexcept
	{
		for( const auto& record : records ) if( id == record.id ) return &record;
		return nullptr;
	}

	inline bool isRecognizedMagic( std::uint32_t magic ) noexcept
	{
		return magic == classicGgmlMagic || magic == ggufMagic;
	}
	inline FileFormat formatFromMagic( std::uint32_t magic ) noexcept
	{
		return magic == classicGgmlMagic ? FileFormat::ClassicGgml : FileFormat::Gguf;
	}

	inline bool equalsHexNoCase( std::string_view left, std::string_view right ) noexcept
	{
		if( left.size() != right.size() ) return false;
		for( std::size_t i = 0; i < left.size(); ++i )
		{
			char a=left[i], b=right[i];
			if( a >= 'A' && a <= 'F' ) a=static_cast<char>(a-'A'+'a');
			if( b >= 'A' && b <= 'F' ) b=static_cast<char>(b-'A'+'a');
			if( a != b ) return false;
		}
		return true;
	}

	inline Verification verifyCatalogueFile( const Record& record, std::uint64_t actualBytes,
		std::uint32_t magic, std::string_view actualSha256 ) noexcept
	{
		if( !isValidRecord(record) ) return Verification::InvalidCatalogueEntry;
		if( actualBytes < record.minimumBytes ) return Verification::FileTooSmall;
		if( actualBytes > record.maximumBytes ) return Verification::FileTooLarge;
		if( !isRecognizedMagic(magic) || formatFromMagic(magic) != record.format )
			return Verification::FormatMismatch;
		if( !equalsHexNoCase(record.sha256, actualSha256) ) return Verification::HashMismatch;
		return Verification::Verified;
	}

	inline std::string managedFileName( const Record& record )
	{
		if( !isValidRecord(record) ) return {};
		const std::string_view fileName(record.fileName);
		const std::size_t extensionAt = fileName.find_last_of('.');
		return std::string(record.id) + "-" + std::string(record.sha256, 64) +
			std::string(fileName.substr(extensionAt));
	}

	// Earlier releases used a 12-hex suffix. Keep this form for compatibility.
	inline std::string legacyManagedFileName( const Record& record )
	{
		if( !isValidRecord(record) ) return {};
		const std::string_view fileName(record.fileName);
		const std::size_t extensionAt = fileName.find_last_of('.');
		return std::string(record.id) + "-" + std::string(record.sha256, 12) +
			std::string(fileName.substr(extensionAt));
	}

	inline bool parseManagedRevisionFileName( std::string_view leaf, std::string_view modelId,
		std::string& digestPrefix, FileFormat& format ) noexcept
	{
		digestPrefix.clear();
		if( modelId.empty() || !isSafeLeafFileName(modelId) ) return false;
		const std::string prefix = std::string(modelId) + "-";
		if( leaf.substr(0, prefix.size()) != prefix ) return false;
		const std::size_t extensionAt = leaf.find_last_of('.');
		if( extensionAt == std::string_view::npos || extensionAt <= prefix.size() ) return false;
		const std::string_view extension = leaf.substr(extensionAt);
		if( extension == ".bin" ) format = FileFormat::ClassicGgml;
		else if( extension == ".gguf" ) format = FileFormat::Gguf;
		else return false;
		const std::string_view digest = leaf.substr(prefix.size(), extensionAt - prefix.size());
		if( (digest.size() != 12 && digest.size() != 64) || !isHex(digest, digest.size()) ) return false;
		try { digestPrefix.assign(digest); }
		catch(...) { digestPrefix.clear(); return false; }
		return true;
	}

	inline bool validateCatalogue() noexcept
	{
		for( std::size_t i=0; i<records.size(); ++i )
		{
			if( !isValidRecord(records[i]) ) return false;
			for( std::size_t j=i+1; j<records.size(); ++j )
				if( std::string_view(records[i].id)==records[j].id ||
					std::string_view(records[i].sha256)==records[j].sha256 ||
					std::string_view(records[i].fileName)==records[j].fileName )
					return false;
		}
		return true;
	}
}
