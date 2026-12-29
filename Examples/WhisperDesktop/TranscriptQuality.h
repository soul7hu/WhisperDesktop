#pragma once

#include "TranscriptModel.h"
#include <cstddef>
#include <vector>

// Engine-neutral transcript-shape checks. This deliberately remains separate
// from AudioVerify::findSuspects: it detects mechanically repeated subtitle
// text and does not claim that a cue is acoustically wrong.
namespace WhisperDesktop::TranscriptQuality
{
	inline bool hasRepeatingSubtitles( const std::vector<TranscriptModel::Cue>& cues )
	{
		std::size_t run = 1;
		for( std::size_t i = 1; i < cues.size(); ++i )
		{
			const auto& a = cues[i - 1].text;
			const auto& b = cues[i].text;
			std::size_t diff = 0;
			if( a.size() == b.size() && a.size() >= 12 )
			{
				for( std::size_t j = 0; j < a.size(); ++j )
					if( a[j] != b[j] ) ++diff;
			}
			else diff = b.size() + 1;
			run = diff <= b.size() / 16 ? run + 1 : 1;
			if( run >= 4 ) return true;
			for( std::size_t period = 1; period <= 6 && period * 5 <= i + 1; ++period )
			{
				std::size_t j = 0;
				while( j < period * 4 && cues[i - j].text == cues[i - j - period].text ) ++j;
				if( j == period * 4 ) return true;
			}
		}
		return false;
	}
}
