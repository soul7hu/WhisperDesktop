#pragma once

#include "VadPlan.h"
#include "TranscriptModel.h"
#include <algorithm>
#include <cstdint>
#include <vector>

namespace WhisperDesktop::TranscriptTimeline
{
	inline void remapCues( std::vector<TranscriptModel::Cue>& cues,
		const std::vector<VadPlan::Chunk>& plan, std::uint64_t sourceDurationTicks )
	{
		for( auto& cue : cues )
		{
			cue.begin = (std::min)( VadPlan::toSourceTicks( plan, cue.begin, false ), sourceDurationTicks );
			cue.end = (std::min)( VadPlan::toSourceTicks( plan, cue.end, true ), sourceDurationTicks );
			if( cue.end < cue.begin ) cue.end = cue.begin;
		}
	}
}
