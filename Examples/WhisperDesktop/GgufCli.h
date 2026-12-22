#pragma once
#include "VulkanCli.h"
#include "vendor/json.h"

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
				header = true;
			}
			else
			{
				if( !row.contains( "file" ) || row["file"] != expectedFile ||
					!row.contains( "segments" ) || !row["segments"].is_array() ||
					( !allowEmptySegments && row["segments"].empty() ) ) return false;
				for( const auto& seg : row["segments"] )
				{
					if( !seg.contains( "t0_ms" ) || !seg["t0_ms"].is_number_unsigned() ||
						!seg.contains( "t1_ms" ) || !seg["t1_ms"].is_number_unsigned() ||
						!seg.contains( "text" ) || !seg["text"].is_string() ) return false;
					const auto a = seg["t0_ms"].get<uint64_t>(), b = seg["t1_ms"].get<uint64_t>();
					const auto text = seg["text"].get<std::string>();
					if( b <= a || b > INT64_MAX / 10000 || text.find_first_not_of( " \t\r\n" ) == std::string::npos ||
						text.find( '\0' ) != std::string::npos || ( !cues.empty() && a * 10000 < cues.back().begin ) ) return false;
					cues.push_back( { a * 10000, b * 10000, text } );
				}
				received = true;
			}
			failed = false;
			return true;
		}
	};

	// With no token probabilities, prefer a new built-in pass to deleting any subtitles.
	inline bool repeating( const std::vector<Cue>& cues )
	{
		size_t run = 1;
		for( size_t i = 1; i < cues.size(); ++i )
		{
			const auto& a = cues[i-1].text;
			const auto& b = cues[i].text;
			size_t diff = 0;
			if( a.size() == b.size() && a.size() >= 12 )
			{
				for( size_t j = 0; j < a.size(); ++j ) if( a[j] != b[j] ) ++diff;
			}
			else diff = b.size() + 1;
			run = diff <= b.size() / 16 ? run + 1 : 1;
			if( run >= 4 ) return true;
			for( size_t period = 1; period <= 6 && period * 5 <= i + 1; ++period )
			{
				size_t j = 0;
				while( j < period * 4 && cues[i-j].text == cues[i-j-period].text ) ++j;
				if( j == period * 4 ) return true;
			}
		}
		return false;
	}
}
