#pragma once
// Small, WTL-free review service contract shared by built-in, Vulkan and CUDA execution.
// Keep this separate from BuiltinWhisperHostServices: review does not need iContext COM declarations.
#include "AudioVerify.h"
#include "../../Whisper/API/TranscribeStructs.h"
#include <Windows.h>
#include <cstddef>
#include <cstdint>

namespace WhisperDesktop
{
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
}
