#pragma once

// Notification-only sink for headless jobs. EngineExecutionContext remains the
// authority for lifecycle and cancellation; this sink deliberately performs no UI work.
#include "EngineExecutionEvents.h"

namespace WhisperDesktop
{
	class HeadlessEngineExecutionEvents final : public IEngineExecutionEvents
	{
	public:
		std::int32_t onNewSegments( Whisper::iContext*, std::uint32_t ) noexcept override
		{
			// Final transcript serialization is performed by the engine host, not this callback.
			return 0; // S_OK
		}
		std::int32_t onProgress( double ) noexcept override { return 0; } // S_OK
		void onStage( EngineExecutionStage, std::uint64_t ) noexcept override { }
		EngineExecutionState executionState() const noexcept override
		{
			// This is only a notification sink, never the job-state authority.
			return EngineExecutionState::Invalid;
		}
	};
}
