#pragma once
#include "ManagementLayer.h"
#include "ChunkPlan.h"
#include <charconv>
#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace WhisperDesktop::Journal
{
	constexpr std::uint32_t schemaVersion = 1;

	struct FileFingerprint
	{
		std::string path;
		std::uint64_t sizeBytes = 0;
		std::uint64_t lastWriteTicks = 0;
		std::string sha256;
	};

	struct ChunkCheckpoint
	{
		Chunking::Chunk range;
		bool complete = false;
		std::string resultFile;
		std::string resultSha256;
	};

	struct Record
	{
		std::uint32_t schema = schemaVersion;
		std::uint64_t jobId = 0;
		EngineKind engine = EngineKind::BuiltinWhisper;
		FileFingerprint input;
		FileFingerprint model;
		std::string outputPath;
		std::string language = "auto";
		std::string profile;
		bool translate = false;
		std::vector<ChunkCheckpoint> chunks;
	};

	inline std::string encodeHex( const std::string& input )
	{
		static constexpr char digits[] = "0123456789abcdef";
		std::string output;
		output.reserve( input.size() * 2 );
		for( unsigned char c : input )
		{
			output.push_back( digits[ c >> 4 ] );
			output.push_back( digits[ c & 15 ] );
		}
		return output;
	}

	inline bool decodeHex( const std::string& input, std::string& output )
	{
		if( input.size() % 2 != 0 )
			return false;
		auto nibble = []( char c ) -> int
		{
			if( c >= '0' && c <= '9' ) return c - '0';
			if( c >= 'a' && c <= 'f' ) return c - 'a' + 10;
			if( c >= 'A' && c <= 'F' ) return c - 'A' + 10;
			return -1;
		};
		output.clear();
		output.reserve( input.size() / 2 );
		for( std::size_t index = 0; index < input.size(); index += 2 )
		{
			const int high = nibble( input[ index ] );
			const int low = nibble( input[ index + 1 ] );
			if( high < 0 || low < 0 )
				return false;
			output.push_back( static_cast<char>( ( high << 4 ) | low ) );
		}
		return true;
	}

	inline bool validSha256( const std::string& value )
	{
		if( value.empty() )
			return true;
		if( value.size() != 64 )
			return false;
		for( char c : value )
			if( !( ( c >= '0' && c <= '9' ) || ( c >= 'a' && c <= 'f' ) ||
				( c >= 'A' && c <= 'F' ) ) )
				return false;
		return true;
	}

	inline bool safeText( const std::string& value )
	{
		for( unsigned char c : value )
			if( c == 0 || c == '\r' || c == '\n' || c == '\t' )
				return false;
		return true;
	}

	inline bool safeResultName( const std::string& value )
	{
		if( value.empty() || value == "." || value == ".." )
			return false;
		for( unsigned char c : value )
			if( !( ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ) ||
				( c >= '0' && c <= '9' ) || c == '.' || c == '_' || c == '-' ) )
				return false;
		return true;
	}

	inline bool valid( const Record& record )
	{
		if( record.schema != schemaVersion || record.jobId == 0 ||
			static_cast<std::size_t>( record.engine ) >= static_cast<std::size_t>( EngineKind::Count ) ||
			record.input.path.empty() || record.model.path.empty() || record.outputPath.empty() ||
			!safeText( record.input.path ) || !safeText( record.model.path ) ||
			!safeText( record.outputPath ) || !safeText( record.language ) ||
			!safeText( record.profile ) || !validSha256( record.input.sha256 ) ||
			!validSha256( record.model.sha256 ) || record.chunks.empty() )
			return false;

		std::vector<Chunking::Chunk> plan;
		plan.reserve( record.chunks.size() );
		std::set<std::string> completedFiles;
		for( const ChunkCheckpoint& checkpoint : record.chunks )
		{
			plan.push_back( checkpoint.range );
			if( checkpoint.complete )
			{
				if( !safeResultName( checkpoint.resultFile ) ||
					checkpoint.resultSha256.size() != 64 ||
					!validSha256( checkpoint.resultSha256 ) ||
					!completedFiles.insert( checkpoint.resultFile ).second )
					return false;
			}
			else if( !checkpoint.resultFile.empty() || !checkpoint.resultSha256.empty() )
				return false;
		}
		return Chunking::validPlan( plan, plan.back().inputEndTicks );
	}

	inline bool sameFingerprint( const FileFingerprint& left, const FileFingerprint& right )
	{
		return left.path == right.path && left.sizeBytes == right.sizeBytes &&
			left.lastWriteTicks == right.lastWriteTicks &&
			( left.sha256.empty() == right.sha256.empty() ) &&
			( left.sha256.empty() || left.sha256 == right.sha256 );
	}

	inline bool matchesRequest( const Record& stored, const Record& requested )
	{
		if( !valid( stored ) || !valid( requested ) || stored.engine != requested.engine ||
			!sameFingerprint( stored.input, requested.input ) ||
			!sameFingerprint( stored.model, requested.model ) ||
			stored.outputPath != requested.outputPath || stored.language != requested.language ||
			stored.profile != requested.profile || stored.translate != requested.translate ||
			stored.chunks.size() != requested.chunks.size() )
			return false;

		for( std::size_t index = 0; index < stored.chunks.size(); ++index )
		{
			const auto& left = stored.chunks[ index ].range;
			const auto& right = requested.chunks[ index ].range;
			if( left.inputBeginTicks != right.inputBeginTicks || left.inputEndTicks != right.inputEndTicks ||
				left.coreBeginTicks != right.coreBeginTicks || left.coreEndTicks != right.coreEndTicks )
				return false;
		}
		return true;
	}

	inline bool parseUnsigned( const std::string& input, std::uint64_t& value )
	{
		if( input.empty() )
			return false;
		const auto parsed = std::from_chars( input.data(), input.data() + input.size(), value );
		return parsed.ec == std::errc{} && parsed.ptr == input.data() + input.size();
	}

	inline std::vector<std::string> splitFields( const std::string& line )
	{
		std::vector<std::string> fields;
		std::size_t begin = 0;
		for( std::size_t index = 0; index <= line.size(); ++index )
			if( index == line.size() || line[ index ] == '\t' )
			{
				fields.emplace_back( line.substr( begin, index - begin ) );
				begin = index + 1;
			}
		return fields;
	}

	inline std::string serialize( const Record& record )
	{
		if( !valid( record ) )
			return {};
		std::string output = "WHDJ\t1\n";
		output += "job\t" + std::to_string( record.jobId ) + "\n";
		output += "engine\t" + std::to_string( static_cast<unsigned>( record.engine ) ) + "\n";
		output += "translate\t" + std::string( record.translate ? "1" : "0" ) + "\n";
		output += "language\t" + encodeHex( record.language ) + "\n";
		output += "profile\t" + encodeHex( record.profile ) + "\n";
		output += "input\t" + encodeHex( record.input.path ) + "\t" +
			std::to_string( record.input.sizeBytes ) + "\t" +
			std::to_string( record.input.lastWriteTicks ) + "\t" + record.input.sha256 + "\n";
		output += "model\t" + encodeHex( record.model.path ) + "\t" +
			std::to_string( record.model.sizeBytes ) + "\t" +
			std::to_string( record.model.lastWriteTicks ) + "\t" + record.model.sha256 + "\n";
		output += "output\t" + encodeHex( record.outputPath ) + "\n";
		for( const auto& checkpoint : record.chunks )
			output += "chunk\t" + std::to_string( checkpoint.range.inputBeginTicks ) + "\t" +
				std::to_string( checkpoint.range.inputEndTicks ) + "\t" +
				std::to_string( checkpoint.range.coreBeginTicks ) + "\t" +
				std::to_string( checkpoint.range.coreEndTicks ) + "\t" +
				( checkpoint.complete ? "1" : "0" ) + "\t" +
				encodeHex( checkpoint.resultFile ) + "\t" + checkpoint.resultSha256 + "\n";
		return output;
	}

	inline bool parse( const std::string& content, Record& record )
	{
		Record parsed;
		bool haveJob = false, haveEngine = false, haveTranslate = false,
			haveLanguage = false, haveProfile = false, haveInput = false,
			haveModel = false, haveOutput = false;
		std::size_t position = 0, lineNumber = 0;

		while( position < content.size() )
		{
			const std::size_t end = content.find( '\n', position );
			const std::size_t length = end == std::string::npos ? content.size() - position : end - position;
			std::string line = content.substr( position, length );
			if( !line.empty() && line.back() == '\r' )
				line.pop_back();
			position = end == std::string::npos ? content.size() : end + 1;
			++lineNumber;

			if( lineNumber == 1 )
			{
				if( line != "WHDJ\t1" )
					return false;
				continue;
			}
			if( line.empty() )
				return false;

			const auto fields = splitFields( line );
			std::uint64_t number = 0;
			if( fields[ 0 ] == "job" && fields.size() == 2 && !haveJob )
			{
				if( !parseUnsigned( fields[ 1 ], parsed.jobId ) ) return false;
				haveJob = true;
			}
			else if( fields[ 0 ] == "engine" && fields.size() == 2 && !haveEngine )
			{
				if( !parseUnsigned( fields[ 1 ], number ) ||
					number >= static_cast<std::uint64_t>( EngineKind::Count ) ) return false;
				parsed.engine = static_cast<EngineKind>( number );
				haveEngine = true;
			}
			else if( fields[ 0 ] == "translate" && fields.size() == 2 && !haveTranslate )
			{
				if( fields[ 1 ] != "0" && fields[ 1 ] != "1" ) return false;
				parsed.translate = fields[ 1 ] == "1";
				haveTranslate = true;
			}
			else if( fields[ 0 ] == "language" && fields.size() == 2 && !haveLanguage )
			{
				if( !decodeHex( fields[ 1 ], parsed.language ) ) return false;
				haveLanguage = true;
			}
			else if( fields[ 0 ] == "profile" && fields.size() == 2 && !haveProfile )
			{
				if( !decodeHex( fields[ 1 ], parsed.profile ) ) return false;
				haveProfile = true;
			}
			else if( ( fields[ 0 ] == "input" || fields[ 0 ] == "model" ) && fields.size() == 5 )
			{
				FileFingerprint* file = fields[ 0 ] == "input" ? &parsed.input : &parsed.model;
				bool& have = fields[ 0 ] == "input" ? haveInput : haveModel;
				if( have || !decodeHex( fields[ 1 ], file->path ) ||
					!parseUnsigned( fields[ 2 ], file->sizeBytes ) ||
					!parseUnsigned( fields[ 3 ], file->lastWriteTicks ) ||
					!validSha256( fields[ 4 ] ) )
					return false;
				file->sha256 = fields[ 4 ];
				have = true;
			}
			else if( fields[ 0 ] == "output" && fields.size() == 2 && !haveOutput )
			{
				if( !decodeHex( fields[ 1 ], parsed.outputPath ) ) return false;
				haveOutput = true;
			}
			else if( fields[ 0 ] == "chunk" && fields.size() == 8 )
			{
				ChunkCheckpoint checkpoint;
				std::uint64_t complete = 0;
				if( !parseUnsigned( fields[ 1 ], checkpoint.range.inputBeginTicks ) ||
					!parseUnsigned( fields[ 2 ], checkpoint.range.inputEndTicks ) ||
					!parseUnsigned( fields[ 3 ], checkpoint.range.coreBeginTicks ) ||
					!parseUnsigned( fields[ 4 ], checkpoint.range.coreEndTicks ) ||
					!parseUnsigned( fields[ 5 ], complete ) || complete > 1 ||
					!decodeHex( fields[ 6 ], checkpoint.resultFile ) ||
					!validSha256( fields[ 7 ] ) )
					return false;
				checkpoint.complete = complete == 1;
				checkpoint.resultSha256 = fields[ 7 ];
				parsed.chunks.push_back( std::move( checkpoint ) );
				if( parsed.chunks.size() > Chunking::maximumChunks )
					return false;
			}
			else
				return false;
		}

		if( lineNumber == 0 || !haveJob || !haveEngine || !haveTranslate ||
			!haveLanguage || !haveProfile || !haveInput || !haveModel || !haveOutput ||
			!valid( parsed ) )
			return false;
		record = std::move( parsed );
		return true;
	}
}
