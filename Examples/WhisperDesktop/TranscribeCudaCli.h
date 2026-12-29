#pragma once

#include <cstdint>
#include <cmath>
#include <limits>
#include <string>
#include <vector>
#include "TranscriptModel.h"
#include "vendor/json.h"

namespace WhisperDesktop::TranscribeCudaCli
{
	struct Options
	{
		std::wstring executable, model, batchList;
		std::string language = "auto";
		bool translate = false;
		int device = 0; // global GGML registry index; set after CUDA-ordinal/UUID mapping
		int threads = 0;
	};

	inline std::string languageCode( std::uint32_t key )
	{
		if( key == UINT32_MAX ) return "auto";
		std::string value;
		for( int i = 0; i < 4; ++i )
		{
			const char c = static_cast<char>( ( key >> ( 8 * i ) ) & 0xFF );
			if( c == '\0' ) break;
			value.push_back( c );
		}
		return value.empty() ? "auto" : value;
	}

	inline std::wstring quote( const std::wstring& value )
	{
		std::wstring out = L"\"";
		unsigned slashes = 0;
		for( wchar_t c : value )
		{
			if( c == L'\\' ) { ++slashes; continue; }
			if( c == L'\"' )
			{
				out.append( slashes * 2 + 1, L'\\' );
				out.push_back( c );
			}
			else
			{
				out.append( slashes, L'\\' );
				out.push_back( c );
			}
			slashes = 0;
		}
		out.append( slashes * 2, L'\\' );
		out.push_back( L'\"' );
		return out;
	}

	inline bool valid( const Options& options ) noexcept
	{
		return !options.executable.empty() && !options.model.empty() &&
			!options.batchList.empty() && options.device >= 0 && options.device <= 127 && options.threads >= 0 &&
			options.threads <= 256 && !options.language.empty();
	}

	inline std::wstring buildCommandLine( const Options& options )
	{
		if( !valid( options ) ) return {};
		// -q is only a logging preference; the process adapter still separates
		// stdout JSONL from stderr diagnostics so a logger cannot corrupt results.
		std::wstring command = quote( options.executable ) + L" -q -m " + quote( options.model ) +
			L" --backend cuda --timestamps segment --batch " + quote( options.batchList ) +
			L" --batch-jsonl --device " + std::to_wstring( options.device );
		if( options.language != "auto" )
			command += L" -l " + quote( std::wstring( options.language.begin(), options.language.end() ) );
		if( options.translate ) command += L" --translate";
		if( options.threads > 0 ) command += L" --threads " + std::to_wstring( options.threads );
		return command;
	}

	// Independent parser for transcribe.cpp's JSONL result protocol. It does not
	// reuse VulkanCli::Batch or interpret ggml-vulkan diagnostics.
	struct Batch
	{
		bool header = false, failed = false, received = false;
			bool partial = false;
			std::string statusMessage;
		std::vector<TranscriptModel::Cue> cues;
		bool complete( bool allowEmpty = false ) const noexcept
		{ return header && received && !failed && ( allowEmpty || !cues.empty() ); }
		bool parse( const std::string& line, const std::string& expectedFile = "input.wav",
			bool allowEmptySegments = false )
		{
			if( failed || received ) { failed = true; return false; }
			failed = true;
			const auto row = nlohmann::json::parse( line, nullptr, false );
				if( !row.is_object() ) return false;
			if( !header )
			{
				if( !row.contains( "type" ) || row["type"] != "batch_header" ) return false;
					auto loadMs = row.find( "load_ms" );
					if( loadMs == row.end() || !loadMs->is_number() ||
						!std::isfinite( loadMs->get<double>() ) || loadMs->get<double>() < 0.0 ) return false;
				header = true;
			}
			else
			{
				if( !row.contains( "file" ) || !row["file"].is_string() ||
					row["file"].get<std::string>() != expectedFile ||
					!row.contains( "text" ) || !row["text"].is_string() ) return false;
				if( row.contains( "error" ) )
				{
					if( !row["error"].is_string() ) return false;
					statusMessage = row["error"].get<std::string>();
					const bool resultBearing = statusMessage.rfind( "output truncated:", 0 ) == 0 ||
						statusMessage.rfind( "output repetition:", 0 ) == 0;
					if( !resultBearing || row["text"].get<std::string>().empty() ) return false;
					partial = true;
				}
				if( !row.contains( "segments" ) )
				{
					// transcribe.cpp omits the segments field when it returned no
					// timed rows. An empty transcript is a quality fallback, not a
					// malformed JSONL protocol; non-empty text without timestamps is.
						if( !allowEmptySegments || !row["text"].get<std::string>().empty() || partial ) return false;
					received = true;
				}
				else
				{
						if( row["segments"].is_array() && row["segments"].empty() &&
							!row["text"].get<std::string>().empty() ) return false;
						if( !row["segments"].is_array() ||
							( !allowEmptySegments && row["segments"].empty() ) ||
							( partial && row["segments"].empty() ) ) return false;
					for( const auto& segment : row["segments"] )
					{
						if( !segment.contains( "t0_ms" ) || !segment.contains( "t1_ms" ) ||
							!segment.contains( "text" ) || !segment["text"].is_string() ) return false;
						const auto unsignedTime = []( const nlohmann::json& value, std::uint64_t& result )
						{
							if( value.is_number_unsigned() ) { result = value.get<std::uint64_t>(); return true; }
							if( value.is_number_integer() )
							{
								const auto signedValue = value.get<std::int64_t>();
								if( signedValue < 0 ) return false;
								result = static_cast<std::uint64_t>( signedValue ); return true;
							}
							return false;
						};
						std::uint64_t beginMs = 0, endMs = 0;
						if( !unsignedTime( segment["t0_ms"], beginMs ) ||
							!unsignedTime( segment["t1_ms"], endMs ) || endMs <= beginMs ||
							endMs > static_cast<std::uint64_t>( (std::numeric_limits<std::int64_t>::max)() / 10000 ) ) return false;
						const std::string text = segment["text"].get<std::string>();
						if( text.find_first_not_of( " \t\r\n" ) == std::string::npos ||
							text.find( '\0' ) != std::string::npos ||
							( !cues.empty() && beginMs * 10000 < static_cast<std::uint64_t>( cues.back().begin ) ) ) return false;
						cues.push_back( { static_cast<std::int64_t>( beginMs * 10000 ),
							static_cast<std::int64_t>( endMs * 10000 ), text } );
					}
						if( !cues.empty() && row["text"].get<std::string>().empty() ) return false;
					received = true;
				}
			}
			failed = false;
			return true;
		}
			bool parseData( const std::string& data, const std::string& expectedFile = "input.wav",
				bool allowEmptySegments = false )
			{
				if( data.empty() ) { failed = true; return false; }
				std::size_t offset = 0;
				while( offset < data.size() )
				{
					const std::size_t end = data.find( '\n', offset );
					std::string line = data.substr( offset,
						end == std::string::npos ? std::string::npos : end - offset );
					if( !line.empty() && line.back() == '\r' ) line.pop_back();
					if( !line.empty() && !parse( line, expectedFile, allowEmptySegments ) ) return false;
					if( end == std::string::npos ) break;
					offset = end + 1;
				}
				return complete( allowEmptySegments );
			}
	};
}
