#pragma once
#include <cstdint>

namespace WhisperDesktop { namespace BuiltinVadPolicy
{
	enum class Action : std::uint8_t { Continue, FullFileFallback, Cancelled };
	enum class Reason : std::uint8_t
	{
		None, DetectionFailed, NoSpeechDetected, SavingsTooSmall,
		PackedTranscriptionFailed, NoWordsInPackedAudio, Cancelled
	};

	struct Decision
	{
		Action action = Action::Continue;
		Reason reason = Reason::None;
	};

	inline Decision afterDetection( bool cancelled, bool succeeded ) noexcept
	{
		if( cancelled )
			return { Action::Cancelled, Reason::Cancelled };
		if( !succeeded )
			return { Action::FullFileFallback, Reason::DetectionFailed };
		return {};
	}

	inline Decision afterPlan( bool hasSpeechRegions, bool worthUsing ) noexcept
	{
		if( !hasSpeechRegions )
			return { Action::FullFileFallback, Reason::NoSpeechDetected };
		if( !worthUsing )
			return { Action::FullFileFallback, Reason::SavingsTooSmall };
		return {};
	}

	inline Decision afterPackedRun( bool cancelled, bool succeeded ) noexcept
	{
		if( !succeeded )
		{
			if( cancelled )
				return { Action::Cancelled, Reason::Cancelled };
			return { Action::FullFileFallback, Reason::PackedTranscriptionFailed };
		}
		// Preserve legacy successful-Stop behavior: the host may inspect a partial
		// result, but the outer job transaction sees cancellation and never publishes it.
		return {};
	}

	inline Decision afterPackedResult( bool stopped, bool hasSegments ) noexcept
	{
		if( !hasSegments && !stopped )
			return { Action::FullFileFallback, Reason::NoWordsInPackedAudio };
		return {};
	}
} }
