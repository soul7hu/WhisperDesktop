#pragma once
// Executes the built-in Whisper VAD accelerator without depending on WTL or dialog state.
// The host retains audio review, verification, transcript serialization and output commits.
#include "BuiltinWhisperSession.h"
#include "BuiltinWhisperAudioBuffer.h"
#include "BuiltinVadPolicy.h"
#include "BuiltinVadTimeline.h"
#include "SileroVad.h"
#include "VadPlan.h"
#include <atomic>
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace WhisperDesktop { namespace BuiltinVadExecutor
{
	enum class Status : std::uint8_t { FullFileFallback, PackedCompleted, Cancelled };
	enum class Note : std::uint8_t
	{
		None, DetectionFailed, NoSpeechDetected, SavingsTooSmall,
		PackedTranscriptionFailed, NoWordsInPackedAudio
	};

	struct Result
	{
		Status status = Status::FullFileFallback;
		Note note = Note::None;
		std::wstring detectionError;
		double skippedPercent = 0.0;
		std::vector<SpeechRegion> detectedSpeech;
		std::vector<Whisper::sSegment> segments;
		std::vector<Whisper::sToken> tokens;
		std::vector<Whisper::sTimeInterval> uncertainIntervals;
		// Keeps the COM-owned strings referenced by copied segments/tokens alive.
		CComPtr<Whisper::iTranscribeResult> transcription;
	};

	inline HRESULT run(
		BuiltinWhisperSession& session,
		Whisper::iAudioBuffer* fullBuffer,
		Whisper::eResultFlags resultFlags,
		const wchar_t* vadModelPath,
		const std::atomic<bool>& cancelRequested,
		std::uint64_t& progressTicks,
		Result& result )
	{
		result = Result{};
		if( fullBuffer == nullptr )
			return E_POINTER;
		const float* const pcm = fullBuffer->getPcmMono();
		const size_t sampleCount = fullBuffer->countSamples();
		if( pcm == nullptr || sampleCount == 0 )
			return E_INVALIDARG;

		std::wstring vadError;
		const HRESULT detectionHr = detectSileroSpeech(
			vadModelPath, pcm, sampleCount, result.detectedSpeech, vadError, &cancelRequested );
		const auto detectionDecision = BuiltinVadPolicy::afterDetection(
			cancelRequested.load( std::memory_order_relaxed ) ||
				detectionHr == HRESULT_FROM_WIN32( ERROR_CANCELLED ),
			!FAILED( detectionHr ) );
		if( detectionDecision.action == BuiltinVadPolicy::Action::Cancelled )
		{
			result.status = Status::Cancelled;
			return S_OK;
		}
		if( detectionDecision.reason == BuiltinVadPolicy::Reason::DetectionFailed )
		{
			result.status = Status::FullFileFallback;
			result.note = Note::DetectionFailed;
			result.detectionError = std::move( vadError );
			return S_OK;
		}

		const std::vector<VadPlan::Chunk> plan = VadPlan::makePlan( result.detectedSpeech, sampleCount );
		const auto planDecision = BuiltinVadPolicy::afterPlan(
			!result.detectedSpeech.empty(), VadPlan::worthUsing( plan, sampleCount ) );
		if( planDecision.reason == BuiltinVadPolicy::Reason::NoSpeechDetected )
		{
			result.status = Status::FullFileFallback;
			result.note = Note::NoSpeechDetected;
			return S_OK;
		}
		if( planDecision.reason == BuiltinVadPolicy::Reason::SavingsTooSmall )
		{
			result.status = Status::FullFileFallback;
			result.note = Note::SavingsTooSmall;
			return S_OK;
		}

		const std::vector<float> packed = VadPlan::packAudio( plan, pcm );
		CComPtr<Whisper::iAudioBuffer> speechBuffer;
		HRESULT hr = BuiltinWhisperAudioBuffer::create( packed.data(), packed.size(), 0, speechBuffer );
		if( FAILED( hr ) )
			return hr;

		Whisper::iContext* const context = session.context();
		if( context == nullptr )
			return E_POINTER;
		progressTicks = static_cast<std::uint64_t>( packed.size() ) *
			BuiltinWhisperAudioBuffer::ticksPerSecond / BuiltinWhisperAudioBuffer::sampleRate;
		const HRESULT runHr = context->runFull( session.params(), speechBuffer );
		progressTicks = 0;
		const auto packedRunDecision = BuiltinVadPolicy::afterPackedRun(
			cancelRequested.load( std::memory_order_relaxed ),
			runHr != S_FALSE && SUCCEEDED( runHr ) );
		if( packedRunDecision.reason == BuiltinVadPolicy::Reason::Cancelled )
		{
			result.status = Status::Cancelled;
			return S_OK;
		}
		if( packedRunDecision.reason == BuiltinVadPolicy::Reason::PackedTranscriptionFailed )
		{
			result.status = Status::FullFileFallback;
			result.note = Note::PackedTranscriptionFailed;
			return session.reset();
		}

		hr = context->getResults( resultFlags | Whisper::eResultFlags::NewObject, &result.transcription );
		if( FAILED( hr ) )
			return hr;
		Whisper::sTranscribeLength length{};
		hr = result.transcription->getSize( length );
		if( FAILED( hr ) )
			return hr;
		const bool stopped = cancelRequested.load( std::memory_order_relaxed );
		const auto packedResultDecision = BuiltinVadPolicy::afterPackedResult(
			stopped, length.countSegments > 0 );
		if( packedResultDecision.reason == BuiltinVadPolicy::Reason::NoWordsInPackedAudio )
		{
			result.status = Status::FullFileFallback;
			result.note = Note::NoWordsInPackedAudio;
			return session.reset();
		}

		if( length.countSegments > 0 )
			result.segments.assign(
				result.transcription->getSegments(),
				result.transcription->getSegments() + length.countSegments );
		if( length.countTokens > 0 && result.transcription->getTokens() != nullptr )
			result.tokens.assign(
				result.transcription->getTokens(),
				result.transcription->getTokens() + length.countTokens );

		const std::uint64_t sourceDurationTicks =
			static_cast<std::uint64_t>( sampleCount ) *
			BuiltinWhisperAudioBuffer::ticksPerSecond /
			BuiltinWhisperAudioBuffer::sampleRate;
		BuiltinVadTimeline::remapSegments( result.segments, plan, sourceDurationTicks );
		BuiltinVadTimeline::remapTokens( result.tokens, plan, sourceDurationTicks );

		const size_t removed = sampleCount -
			(std::min)( sampleCount, VadPlan::packedLength( plan ) );
		result.skippedPercent = 100.0 * static_cast<double>( removed ) /
			static_cast<double>( sampleCount );

		const Whisper::sTimeInterval* uncertain = nullptr;
		std::uint32_t uncertainCount = 0;
		hr = context->getUncertainIntervals( uncertain, uncertainCount );
		if( FAILED( hr ) )
			return hr;
		if( uncertain != nullptr && uncertainCount != 0 )
			result.uncertainIntervals.assign( uncertain, uncertain + uncertainCount );
		BuiltinVadTimeline::remapIntervals( result.uncertainIntervals, plan, sourceDurationTicks );

		result.status = Status::PackedCompleted;
		return S_OK;
	}
} }
