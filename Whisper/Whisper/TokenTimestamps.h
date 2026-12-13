#pragma once
#include "sModelParams.h"
#include <stdint.h>
#include <utility>
#include <vector>

namespace Whisper
{
	// [EXPERIMENTAL] Token-level timestamps with DTW.
	// The alignment heads of every model, ported from whisper.cpp v1.7.6 (g_aheads_*),
	// which ported them from OpenAI whisper.timing.

	// Fills `heads` with the sorted ( n_text_layer, n_head ) pairs of the alignment-heads
	// preset which matches the model, or with an empty list for English-only models.
	// Returns false when the model dimensions match no preset.
	bool alignmentHeads( const sModelParams& mp, std::vector<std::pair<uint32_t, uint32_t>>& heads );

	namespace dtw
	{
		// Width of the median filter over the audio-frame axis; upstream hard-codes 7.
		constexpr uint32_t medianFilterWidth = 7;
	}
}
