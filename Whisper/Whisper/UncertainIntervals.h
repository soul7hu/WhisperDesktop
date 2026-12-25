#pragma once
// Compact, ordered record of audio intervals which Whisper could not decode confidently.
// Times are expressed in 100-nanosecond media ticks.
#include <cstdint>
#include <vector>

namespace Whisper
{
namespace UncertainIntervals
{
	struct Interval
	{
		uint64_t beginTicks = 0;
		uint64_t endTicks = 0;
	};

	// The decode loop visits audio in chronological order. Merge overlapping or
	// adjacent skips so one prolonged problem appears as one review interval.
	inline void record( std::vector<Interval>& intervals, uint64_t beginTicks, uint64_t endTicks )
	{
		if( endTicks <= beginTicks )
			return;
		if( !intervals.empty() && beginTicks <= intervals.back().endTicks )
		{
			if( endTicks > intervals.back().endTicks )
				intervals.back().endTicks = endTicks;
			return;
		}
		intervals.push_back( { beginTicks, endTicks } );
	}
}
}
