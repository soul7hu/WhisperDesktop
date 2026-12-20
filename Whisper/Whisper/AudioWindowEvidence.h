#pragma once
// Conservative, allocation-free measurements for one decoded PCM window.
// This deliberately recognizes only near-digital-zero input. It is not a VAD and
// must not be used to classify quiet speech, music, or background noise.
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace Whisper
{
namespace AudioWindowEvidence
{
	constexpr size_t sampleRate = 16000;
	constexpr float digitalSilencePeakThreshold = 1.0e-7f;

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
