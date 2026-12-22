#pragma once

#include <cstdint>
#include <string>

namespace WhisperDesktop { namespace TranscriptModel
{
	// Engine-neutral segment-level cue used by subtitle verification and external
	// engines. Word/token timing remains engine-specific and is not flattened here.
	struct Cue
	{
		std::uint64_t begin = 0;
		std::uint64_t end = 0;
		std::string text;
	};
} }
