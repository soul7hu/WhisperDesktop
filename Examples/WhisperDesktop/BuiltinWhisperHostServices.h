#pragma once
// Host-neutral services needed by built-in Whisper execution.
// Implementations may use WTL/UI internally; the contract does not expose those types.
#include "EngineExecutionEvents.h"
#include "AudioVerify.h"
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

	// Review/report operations remain host-owned and expose no WTL or dialog types.
	// They are shared by built-in and Vulkan orchestration.
	class ITranscriptionReviewServices
	{
	public:
		virtual void publishVerificationReview(
			const AudioVerify::Report& report, const float* pcm, std::size_t sampleCount ) noexcept = 0;
		virtual void publishUncertainIntervals(
			const Whisper::sTimeInterval* intervals, std::uint32_t count,
			const float* pcm, std::size_t sampleCount ) noexcept = 0;
		virtual HRESULT persistAuditReport( const AudioVerify::Report& report ) noexcept = 0;

	protected:
		virtual ~ITranscriptionReviewServices() = default;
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
