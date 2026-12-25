#pragma once
#include <cstddef>
#include <cstdint>
namespace WhisperDesktop
{
	enum class TranscriptionOutcome : std::uint8_t { Failed, Stopped, Completed };
	struct TranscriptionResult { TranscriptionOutcome outcome = TranscriptionOutcome::Failed; std::size_t contentUnits = 0; };
	constexpr TranscriptionOutcome classifyTranscriptionOutcome( bool succeeded, bool cancellationRequested ) noexcept
	{
		if( cancellationRequested ) return TranscriptionOutcome::Stopped;
		return succeeded ? TranscriptionOutcome::Completed : TranscriptionOutcome::Failed;
	}
	constexpr bool shouldPublish( const TranscriptionResult& result ) noexcept
	{
		return result.outcome == TranscriptionOutcome::Completed && result.contentUnits > 0;
	}
}
