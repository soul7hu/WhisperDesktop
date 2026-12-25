#pragma once
#include <cstddef>
#include <string>
#include <utility>
#include <vector>
#include "GgufCli.h"

namespace WhisperDesktop { namespace VulkanChunkResult
{
	// One validated JSONL batch. The same parser handles live child output and
	// persisted checkpoints so resume cannot accept data the live path rejects.
	struct GgufJsonlBatch
	{
		VulkanCli::Batch batch;

		void reset()
		{
			batch = VulkanCli::Batch{};
		}

		bool consumeLine( const std::string& line, const std::string& expectedFile )
		{
			return batch.parse( line, expectedFile, true );
		}

		bool parseData( const std::string& data, const std::string& expectedFile )
		{
			reset();
			std::size_t position = 0;
			while( position < data.size() )
			{
				const std::size_t end = data.find( '\n', position );
				const std::size_t length = end == std::string::npos ? data.size() - position : end - position;
				const std::string line = data.substr( position, length );
				position = end == std::string::npos ? data.size() : end + 1;
				if( !line.empty() && !consumeLine( line, expectedFile ) )
					return false;
			}
			return complete( true );
		}

		bool complete( bool allowEmpty = true ) const
		{
			return batch.complete( allowEmpty );
		}

		bool received() const noexcept { return batch.received; }
		const std::vector<VulkanCli::Cue>& cues() const noexcept { return batch.cues; }
		std::vector<VulkanCli::Cue> takeCues() { return std::move( batch.cues ); }
	};

	// Preserve the existing SRT policy: empty/whitespace output is a valid
	// no-speech result; non-empty output must contain at least one parsed cue.
	inline bool parseSrtResult( const std::string& data, std::vector<VulkanCli::Cue>& cues )
	{
		cues = VulkanCli::parseSrt( data );
		if( data.find_first_not_of( " \t\r\n" ) != std::string::npos && cues.empty() )
		{
			cues.clear();
			return false;
		}
		return true;
	}
} }
