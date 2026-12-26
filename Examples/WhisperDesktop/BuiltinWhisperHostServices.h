#pragma once
// Host-neutral services needed by built-in Whisper execution.
// Implementations must be job-scoped and independent of WTL controls, dialog state, and dialog-capturing callbacks. UI code receives only the generic execution-event stream.
#include "EngineExecutionEvents.h"
#include "TranscriptionReviewServices.h"
#include "../../Whisper/API/iContext.h"
#include "../../Whisper/API/sFullParams.h"
#include <Windows.h>
#include <atomic>
#include <cstdint>
#include <cstddef>

namespace WhisperDesktop
{
	enum class BuiltinWhisperHostStage : std::uint8_t
	{
		Starting,
		VerifyingAudio,
		PreparingAudio
	};

	class IBuiltinWhisperHostServices
	{
	public:
		// Reload the selected model and return an owned COM reference to it.
		virtual HRESULT reloadModel( Whisper::iModel** model ) noexcept = 0;
		virtual bool cancellationRequested() const noexcept = 0;
		virtual const std::atomic<bool>& cancellationFlag() const noexcept = 0;
		virtual IEngineExecutionEvents* executionEvents() noexcept = 0;
		virtual HRESULT reportProgress( double fraction ) noexcept = 0;
		virtual Whisper::pfnReportProgress progressCallback() noexcept = 0;
		virtual std::uint64_t& progressTicks() noexcept = 0;
		virtual void reportStage( BuiltinWhisperHostStage stage ) noexcept = 0;

	protected:
		virtual ~IBuiltinWhisperHostServices() = default;
	};
}
