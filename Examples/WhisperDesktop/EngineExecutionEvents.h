#pragma once
// Host-neutral callbacks used by Whisper engine execution. This contract deliberately
// contains no WTL, HWND, CString, or dialog types so GUI and console hosts can implement it.
#include <cstdint>

namespace Whisper
{
	struct iContext;
}

namespace WhisperDesktop
{
	enum class EngineExecutionState : std::uint8_t
	{
		Idle, Running, Stopping, Committing, Invalid
	};

	enum class EngineCallbackDecision : std::uint8_t
	{
		Allow, Stop, Reject
	};

	constexpr EngineCallbackDecision engineCallbackDecision( EngineExecutionState state ) noexcept
	{
		switch( state )
		{
		case EngineExecutionState::Running: return EngineCallbackDecision::Allow;
		case EngineExecutionState::Stopping: return EngineCallbackDecision::Stop;
		default: return EngineCallbackDecision::Reject;
		}
	}

	enum class EngineExecutionStage : std::uint8_t
	{
		Starting, PreparingAudio, LoadingEngine, RunningEngine, RestoringModel, VerifyingAudio, Committing
	};

	class IEngineExecutionEvents
	{
	public:
		virtual std::int32_t onNewSegments( Whisper::iContext* context, std::uint32_t count ) noexcept = 0;
		virtual std::int32_t onProgress( double fraction ) noexcept = 0;
		virtual void onStage( EngineExecutionStage stage, std::uint64_t jobId ) noexcept
		{
			(void)stage;
			(void)jobId;
		}
		virtual EngineExecutionState executionState() const noexcept = 0;
	protected:
		virtual ~IEngineExecutionEvents() = default;
	};
}
