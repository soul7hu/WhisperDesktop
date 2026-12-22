#pragma once
#include "VadPlan.h"
#include <algorithm>
#include <cstdint>
#include <limits>
#include <vector>

namespace WhisperDesktop { namespace BuiltinVadTimeline
{
	using Plan = std::vector<VadPlan::Chunk>;
	inline std::uint64_t toSourceTicks( const Plan& plan, std::uint64_t ticks, bool isEnd, std::uint64_t sourceDurationTicks ) noexcept
	{
		return ( std::min )( VadPlan::toSourceTicks( plan, ticks, isEnd ), sourceDurationTicks );
	}
	template<class Segment>
	inline void remapSegment( Segment& segment, const Plan& plan, std::uint64_t sourceDurationTicks ) noexcept
	{
		segment.time.begin.ticks = toSourceTicks( plan, segment.time.begin.ticks, false, sourceDurationTicks );
		segment.time.end.ticks = toSourceTicks( plan, segment.time.end.ticks, true, sourceDurationTicks );
		if( segment.time.end.ticks < segment.time.begin.ticks ) segment.time.end.ticks = segment.time.begin.ticks;
	}
	template<class Token>
	inline void remapToken( Token& token, const Plan& plan, std::uint64_t sourceDurationTicks ) noexcept
	{
		token.time.begin.ticks = toSourceTicks( plan, token.time.begin.ticks, false, sourceDurationTicks );
		token.time.end.ticks = toSourceTicks( plan, token.time.end.ticks, true, sourceDurationTicks );
		if( token.timeDtw.ticks > 0 ) token.timeDtw.ticks = toSourceTicks( plan, token.timeDtw.ticks, true, sourceDurationTicks );
		// Zero is a valid DTW start; UINT64_MAX is the "no start" sentinel.
		if( token.timeDtwStart.ticks != ( std::numeric_limits<std::uint64_t>::max )() )
			token.timeDtwStart.ticks = toSourceTicks( plan, token.timeDtwStart.ticks, false, sourceDurationTicks );
	}
	template<class Interval>
	inline void remapInterval( Interval& interval, const Plan& plan, std::uint64_t sourceDurationTicks ) noexcept
	{
		interval.begin.ticks = toSourceTicks( plan, interval.begin.ticks, false, sourceDurationTicks );
		interval.end.ticks = toSourceTicks( plan, interval.end.ticks, true, sourceDurationTicks );
		if( interval.end.ticks < interval.begin.ticks ) interval.end.ticks = interval.begin.ticks;
	}
	template<class Range>
	inline void remapSegments( Range& segments, const Plan& plan, std::uint64_t sourceDurationTicks ) noexcept
	{ for( auto& segment : segments ) remapSegment( segment, plan, sourceDurationTicks ); }
	template<class Range>
	inline void remapTokens( Range& tokens, const Plan& plan, std::uint64_t sourceDurationTicks ) noexcept
	{ for( auto& token : tokens ) remapToken( token, plan, sourceDurationTicks ); }
	template<class Range>
	inline void remapIntervals( Range& intervals, const Plan& plan, std::uint64_t sourceDurationTicks ) noexcept
	{ for( auto& interval : intervals ) remapInterval( interval, plan, sourceDurationTicks ); }
} }
