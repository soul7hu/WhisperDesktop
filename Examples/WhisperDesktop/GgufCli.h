#pragma once
#include "VulkanCli.h"
#include "TranscriptQuality.h"
#include "vendor/json.h"
#include <cmath>
#include <limits>

namespace WhisperDesktop::VulkanCli
{
	enum class Route { Builtin, Classic, Gguf };
	inline Route route( uint32_t magic, bool wordLevel )
	{
		if( wordLevel ) return Route::Builtin; // use DTW rather than splitting text
		if( magic == 0x67676d6c ) return Route::Classic;
		if( magic == 0x46554747 ) return Route::Gguf;
		return Route::Builtin;
	}

	inline std::wstring batchCommand( const Options& o )
	{
		std::wstring cmd = quoteArgument( o.executable ) + L" -q -m " + quoteArgument( o.model );
		cmd += L" --backend vulkan --timestamps segment --batch " + quoteArgument( o.batchList ) + L" --batch-jsonl";
		if( o.language != "auto" ) cmd += L" -l " + quoteArgument( std::wstring( o.language.begin(), o.language.end() ) );
		if( o.translate ) cmd += L" --translate";
		if( o.threads > 0 ) cmd += L" --threads " + std::to_wstring( o.threads );
		if( o.device >= 0 ) cmd += L" --device " + std::to_wstring( o.device );
		return cmd;
	}

	// One header and exactly one WAV result. Never substitute the joined transcript.
	struct Batch
	{
		bool header = false, failed = false, received = false;
		std::vector<Cue> cues;
		bool complete( bool allowEmpty = false ) const
		{
			return header && received && !failed && ( allowEmpty || !cues.empty() );
		}
		bool parse( const std::string& line, const std::string& expectedFile = "input.wav",
			bool allowEmptySegments = false )
		{
			if( failed || received ) { failed = true; return false; }
			failed = true;
			const auto row = nlohmann::json::parse( line, nullptr, false );
			if( !row.is_object() || row.contains( "error" ) ) return false;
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
					if( !row.contains( "segments" ) )
					{
						if( !allowEmptySegments || !row["text"].get<std::string>().empty() ) return false;
						received = true;
						failed = false;
						return true;
					}
					if( !row["segments"].is_array() ||
						( !allowEmptySegments && row["segments"].empty() ) ||
						( row["segments"].empty() && !row["text"].get<std::string>().empty() ) ) return false;
				for( const auto& seg : row["segments"] )
				{
						if( !seg.contains( "t0_ms" ) || !seg.contains( "t1_ms" ) ||
						!seg.contains( "text" ) || !seg["text"].is_string() ) return false;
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
						std::uint64_t a = 0, b = 0;
						if( !unsignedTime( seg["t0_ms"], a ) || !unsignedTime( seg["t1_ms"], b ) ) return false;
					const auto text = seg["text"].get<std::string>();
						if( b <= a || b > static_cast<std::uint64_t>( (std::numeric_limits<std::int64_t>::max)() / 10000 ) || text.find_first_not_of( " \t\r\n" ) == std::string::npos ||
						text.find( '\0' ) != std::string::npos || ( !cues.empty() && a * 10000 < cues.back().begin ) ) return false;
					cues.push_back( { a * 10000, b * 10000, text } );
				}
					if( !cues.empty() && row["text"].get<std::string>().empty() ) return false;
				received = true;
			}
			failed = false;
			return true;
		}
	};

	// With no token probabilities, prefer a new built-in pass to deleting any subtitles.
	inline bool repeating( const std::vector<Cue>& cues )
	{
		return TranscriptQuality::hasRepeatingSubtitles( cues );
	}
}
