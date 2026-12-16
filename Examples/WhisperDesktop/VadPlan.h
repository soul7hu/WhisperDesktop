#pragma once
// Turns speech regions into one packed buffer for Whisper, plus a map back to the original timeline.
// Only long silences are removed, so a detector which misses a short word doesn't drop it.
// Portable C++17, tested by Tools/PortableTests
#include <cstddef>
#include <cstdint>
#include <vector>
#include <algorithm>

namespace WhisperDesktop { namespace VadPlan
{
	constexpr size_t sampleRate = 16000;
	// Silences shorter than this stay in the audio
	constexpr size_t keepGap = sampleRate * 2;
	// Audio kept before and after every detection
	constexpr size_t pad = sampleRate * 4 / 10;
	// Silence inserted where a long pause was cut out
	constexpr size_t joinSilence = sampleRate / 5;

	struct Chunk { size_t source, packed, length; };

	// `regions` are sorted [ startSample, endSample ) detections
	template<class Region>
	inline std::vector<Chunk> makePlan( const std::vector<Region>& regions, size_t totalSamples )
	{
		std::vector<Chunk> res;
		for( const Region& r : regions )
		{
			if( r.endSample <= r.startSample || r.startSample >= totalSamples )
				continue;
			const size_t start = r.startSample > pad ? r.startSample - pad : 0;
			const size_t end = std::min( totalSamples, r.endSample + pad );
			if( !res.empty() && start < res.back().source + res.back().length + keepGap )
			{
				Chunk& c = res.back();
				c.length = std::max( c.source + c.length, end ) - c.source;
				continue;
			}
			res.push_back( { start, 0, end - start } );
		}
		size_t packed = 0;
		for( Chunk& c : res )
		{
			c.packed = packed;
			packed += c.length + joinSilence;
		}
		return res;
	}

	inline size_t packedLength( const std::vector<Chunk>& plan )
	{
		return plan.empty() ? 0 : plan.back().packed + plan.back().length;
	}

	// VAD is only worth it when it removes a noticeable part of the recording
	inline bool worthUsing( const std::vector<Chunk>& plan, size_t totalSamples )
	{
		return !plan.empty() && packedLength( plan ) < totalSamples - totalSamples / 10;
	}

	inline std::vector<float> packAudio( const std::vector<Chunk>& plan, const float* pcm )
	{
		std::vector<float> res( packedLength( plan ), 0.0f );
		for( const Chunk& c : plan )
			std::copy( pcm + c.source, pcm + c.source + c.length, res.begin() + c.packed );
		return res;
	}

	// Convert a time in the packed audio, in 100 ns ticks, to the original timeline.
	// `isEnd` makes a boundary between two chunks belong to the earlier one.
	inline uint64_t toSourceTicks( const std::vector<Chunk>& plan, uint64_t ticks, bool isEnd )
	{
		constexpr uint64_t ticksPerSample = 10'000'000 / sampleRate;
		if( plan.empty() )
			return ticks;
		size_t i = 0;
		while( i + 1 < plan.size() )
		{
			const uint64_t next = plan[ i + 1 ].packed * ticksPerSample;
			if( isEnd ? ticks <= next : ticks < next )
				break;
			i++;
		}
		const Chunk& c = plan[ i ];
		const uint64_t begin = c.packed * ticksPerSample;
		const uint64_t offset = ticks > begin ? ticks - begin : 0;
		return c.source * ticksPerSample + std::min<uint64_t>( offset, c.length * ticksPerSample );
	}
} }
