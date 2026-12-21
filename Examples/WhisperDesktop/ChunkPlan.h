#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <vector>

namespace WhisperDesktop::Chunking
{
	constexpr std::uint64_t ticksPerSecond = 10'000'000ULL;
	constexpr std::uint64_t defaultChunkTicks = 45ULL * 60ULL * ticksPerSecond;
	constexpr std::uint64_t defaultOverlapTicks = 5ULL * ticksPerSecond;
	constexpr std::size_t maximumChunks = 4096;

	struct Chunk
	{
		std::uint64_t inputBeginTicks = 0;
		std::uint64_t inputEndTicks = 0;
		std::uint64_t coreBeginTicks = 0;
		std::uint64_t coreEndTicks = 0;
	};

	inline std::vector<Chunk> makePlan( std::uint64_t durationTicks,
		std::uint64_t maximumChunkTicks = defaultChunkTicks,
		std::uint64_t overlapTicks = defaultOverlapTicks )
	{
		std::vector<Chunk> plan;
		if( durationTicks == 0 || maximumChunkTicks == 0 || overlapTicks >= maximumChunkTicks )
			return plan;

		const std::uint64_t step = maximumChunkTicks - overlapTicks;
		const std::uint64_t leftOverlap = overlapTicks / 2;
		const std::uint64_t rightOverlap = overlapTicks - leftOverlap;
		std::uint64_t begin = 0;

		for( std::size_t index = 0; index < maximumChunks; ++index )
		{
			const std::uint64_t remaining = durationTicks - begin;
			const std::uint64_t end = maximumChunkTicks >= remaining ? durationTicks : begin + maximumChunkTicks;
			const bool last = end == durationTicks;
			const std::uint64_t coreBegin = index == 0 ? 0 : begin + leftOverlap;
			const std::uint64_t coreEnd = last ? durationTicks : end - rightOverlap;

			if( coreBegin >= coreEnd || ( index != 0 && coreBegin != plan.back().coreEndTicks ) )
				return {};
			plan.push_back( { begin, end, coreBegin, coreEnd } );
			if( last )
				return plan;
			if( step >= durationTicks - begin )
				return {};
			begin += step;
		}
		return {};
	}

	inline bool validPlan( const std::vector<Chunk>& plan, std::uint64_t durationTicks )
	{
		if( plan.empty() || plan.size() > maximumChunks || durationTicks == 0 )
			return false;

		std::uint64_t previousInputBegin = 0;
		std::uint64_t previousInputEnd = 0;
		std::uint64_t previousCoreEnd = 0;
		for( std::size_t index = 0; index < plan.size(); ++index )
		{
			const Chunk& chunk = plan[ index ];
			if( chunk.inputEndTicks <= chunk.inputBeginTicks ||
				chunk.inputEndTicks > durationTicks ||
				chunk.coreEndTicks <= chunk.coreBeginTicks ||
				chunk.coreBeginTicks < chunk.inputBeginTicks ||
				chunk.coreEndTicks > chunk.inputEndTicks )
				return false;

			if( index == 0 )
			{
				if( chunk.inputBeginTicks != 0 || chunk.coreBeginTicks != 0 )
					return false;
			}
			else if( chunk.inputBeginTicks <= previousInputBegin ||
				chunk.inputBeginTicks > previousInputEnd ||
				chunk.coreBeginTicks != previousCoreEnd )
				return false;

			if( index + 1 == plan.size() && chunk.coreEndTicks != durationTicks )
				return false;

			previousInputBegin = chunk.inputBeginTicks;
			previousInputEnd = chunk.inputEndTicks;
			previousCoreEnd = chunk.coreEndTicks;
		}
		return true;
	}

	struct Cue
	{
		std::uint64_t begin = 0;
		std::uint64_t end = 0;
		std::string text;
	};

	struct ChunkResult
	{
		bool successful = false;
		std::vector<Cue> cues;
	};

	struct MergeResult
	{
		bool complete = false;
		std::vector<Cue> cues;
	};

	inline std::string normalizeText( const std::string& value )
	{
		std::string normalized;
		normalized.reserve( value.size() );
		for( unsigned char c : value )
		{
			if( c < 0x80 )
			{
				if( std::isspace( c ) || std::ispunct( c ) )
					continue;
				normalized.push_back( static_cast<char>( std::tolower( c ) ) );
			}
			else
				normalized.push_back( static_cast<char>( c ) );
		}
		return normalized;
	}

	inline bool duplicateAtSameTime( const Cue& left, const Cue& right )
	{
		const std::string leftText = normalizeText( left.text );
		if( leftText.empty() || leftText != normalizeText( right.text ) )
			return false;

		const std::uint64_t leftLength = left.end >= left.begin ? left.end - left.begin : 0;
		const std::uint64_t rightLength = right.end >= right.begin ? right.end - right.begin : 0;
		const std::uint64_t shorter = std::min( leftLength, rightLength );
		if( shorter == 0 )
			return left.begin == right.begin && left.end == right.end;

		const std::uint64_t overlapBegin = std::max( left.begin, right.begin );
		const std::uint64_t overlapEnd = std::min( left.end, right.end );
		if( overlapEnd <= overlapBegin )
			return false;
		const std::uint64_t intersection = overlapEnd - overlapBegin;
		return intersection >= shorter - shorter / 10;
	}

	inline MergeResult merge( const std::vector<Chunk>& plan,
		const std::vector<ChunkResult>& results, std::uint64_t durationTicks )
	{
		MergeResult merged;
		if( !validPlan( plan, durationTicks ) || plan.size() != results.size() )
			return merged;

		std::vector<Cue> mapped;
		for( std::size_t index = 0; index < plan.size(); ++index )
		{
			if( !results[ index ].successful )
				return {};
			const Chunk& chunk = plan[ index ];
			const std::uint64_t inputLength = chunk.inputEndTicks - chunk.inputBeginTicks;

			for( const Cue& local : results[ index ].cues )
			{
				if( local.end <= local.begin || local.begin >= inputLength ||
					local.end > inputLength || local.end > durationTicks - chunk.inputBeginTicks )
					return {};

				const std::uint64_t absoluteBegin = chunk.inputBeginTicks + local.begin;
				const std::uint64_t absoluteEnd = chunk.inputBeginTicks + local.end;
				const std::uint64_t midpoint = absoluteBegin + ( absoluteEnd - absoluteBegin ) / 2;
				const bool owned = midpoint >= chunk.coreBeginTicks &&
					( midpoint < chunk.coreEndTicks ||
						( index + 1 == plan.size() && midpoint == chunk.coreEndTicks ) );
				if( !owned || local.text.find_first_not_of( " \t\r\n" ) == std::string::npos )
					continue;

				mapped.push_back( { absoluteBegin, absoluteEnd, local.text } );
			}
		}

		std::stable_sort( mapped.begin(), mapped.end(), []( const Cue& left, const Cue& right )
		{
			return left.begin == right.begin ? left.end < right.end : left.begin < right.begin;
		} );

		for( const Cue& cue : mapped )
		{
			bool duplicate = false;
			for( auto it = merged.cues.rbegin(); it != merged.cues.rend(); ++it )
			{
				if( it->end <= cue.begin )
					break;
				if( duplicateAtSameTime( *it, cue ) )
				{
					duplicate = true;
					if( cue.end - cue.begin > it->end - it->begin )
						*it = cue;
					break;
				}
			}
			if( !duplicate )
				merged.cues.push_back( cue );
		}

		std::stable_sort( merged.cues.begin(), merged.cues.end(), []( const Cue& left, const Cue& right )
		{
			return left.begin == right.begin ? left.end < right.end : left.begin < right.begin;
		} );
		merged.complete = true;
		return merged;
	}
}
