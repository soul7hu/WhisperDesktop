#pragma once
// Conservative, allocation-free measurements for one decoded PCM window.
// This deliberately recognizes only near-digital-zero input. It is not a VAD and
// must not be used to classify quiet speech, music, or background noise.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace Whisper
{
namespace AudioWindowEvidence
{
	constexpr size_t sampleRate = 16000;
	constexpr float digitalSilencePeakThreshold = 1.0e-7f;

	struct WindowRange
	{
		size_t sampleStart = 0;
		size_t sampleCount = 0;
		int advanceCentiseconds = 0;
		bool valid = false;
	};

	// Return a range only when the complete corresponding PCM interval is resident.
	// A partial or mismatched buffer fails open and is decoded normally.
	inline WindowRange range( int seekCentiseconds, int seekEndCentiseconds, size_t pcmSamples, int maxWindowSeconds = 30 ) noexcept
	{
		WindowRange result;
		if( seekCentiseconds < 0 || seekEndCentiseconds <= seekCentiseconds || pcmSamples == 0 || maxWindowSeconds <= 0 )
			return result;

		const std::int64_t remaining = static_cast<std::int64_t>( seekEndCentiseconds ) - seekCentiseconds;
		const std::int64_t advance = std::min<std::int64_t>( 100ll * maxWindowSeconds, remaining );
		const std::uint64_t start = static_cast<std::uint64_t>( seekCentiseconds ) * sampleRate / 100u;
		const std::uint64_t count = static_cast<std::uint64_t>( advance ) * sampleRate / 100u;
		const std::uint64_t available = static_cast<std::uint64_t>( pcmSamples );

		if( advance <= 0 || count == 0 || start > available || count > available - start )
			return result;

		result.sampleStart = static_cast<size_t>( start );
		result.sampleCount = static_cast<size_t>( count );
		result.advanceCentiseconds = static_cast<int>( advance );
		result.valid = true;
		return result;
	}

	struct WindowStats
	{
		float peak = 0.0f;
		double rms = 0.0;
		size_t samples = 0;
		bool valid = false;

		bool nearDigitalSilence( float threshold = digitalSilencePeakThreshold ) const noexcept
		{
			return valid && std::isfinite( threshold ) && threshold >= 0.0f && peak <= threshold;
		}
	};

	inline WindowStats measure( const float* pcm, size_t samples ) noexcept
	{
		WindowStats result;
		if( pcm == nullptr || samples == 0 )
			return result;

		double sumSquares = 0.0;
		float peak = 0.0f;
		for( size_t i = 0; i < samples; i++ )
		{
			const float value = pcm[ i ];
			// Invalid samples are not silence. Fail open so corrupted audio is still decoded.
			if( !std::isfinite( value ) )
				return result;

			const float magnitude = std::fabs( value );
			peak = std::max( peak, magnitude );
			sumSquares += static_cast<double>( value ) * value;
		}

		result.peak = peak;
		result.rms = std::sqrt( sumSquares / static_cast<double>( samples ) );
		result.samples = samples;
		result.valid = std::isfinite( result.rms );
		return result;
	}
}
}
