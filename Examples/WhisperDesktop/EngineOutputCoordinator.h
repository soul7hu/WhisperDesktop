#pragma once

// Engine-neutral output/review coordinator shared by external transcription engines.
// Execution-specific command parsing stays in each engine host; this layer owns
// common transcript quality, fallback, VAD remapping, review/audit and writing.
#include "TranscriptionReviewPipeline.h"
#include "TranscriptQuality.h"
#include "TranscriptModel.h"
#include <Windows.h>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <deque>
#include <string>
#include <vector>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace WhisperDesktop { namespace EngineOutputCoordinator
{
	enum class OutputFormat
	{
		Text,
		TextTimestamps,
		SubRip,
		SubRipWords,
		WebVtt,
		None
	};

	enum class Backend { Vulkan, Cuda };
	enum class Disposition
	{
		Written,
		UseBuiltin,
		Cancelled,
		Failed
	};

	// Common result contract consumed by the output/review pipeline. Each engine
	// owns its command/result parser, then adapts its validated transcript here.
	struct ExecutionResult
	{
		std::int32_t modelReleaseCode = 0;
		std::int32_t processCode = 0;
		std::int32_t outputCode = -1;
		std::int32_t chunkCode = 0;
		std::int32_t restoreCode = 0;
		std::uint32_t exitCode = 0;
		bool chunkedInput = false, chunkStopped = false, stopped = false;
		std::deque<std::string> diagnosticTail;
		std::vector<TranscriptModel::Cue> cues;
		std::wstring notes, skipReason;
	};

	inline void appendDiagnostic( ExecutionResult& execution, std::string diagnostic )
	{
		if( !diagnostic.empty() ) execution.diagnosticTail.emplace_back( std::move( diagnostic ) );
	}
	inline void appendDiagnostics( ExecutionResult& execution, std::deque<std::string> diagnostics )
	{
		for( std::string& diagnostic : diagnostics )
			appendDiagnostic( execution, std::move( diagnostic ) );
	}

	struct Request
	{
		OutputFormat format = OutputFormat::None;
		bool verifyAudio = true;
		std::uint64_t sourceTicks = 0;
		std::int64_t mediaDuration = 0;
		std::wstring wavPath;
		const std::vector<VadPlan::Chunk>* vadTimeline = nullptr;
		const float* originalPcm = nullptr;
		std::size_t originalSampleCount = 0;
		const std::vector<SpeechRegion>* detectedSpeech = nullptr;
		std::wstring preparationNotes;
	};

	struct Services
	{
		std::function<HRESULT( const std::wstring&, std::vector<float>& )> loadWavSamples;
		std::function<HRESULT( const std::wstring&, std::vector<float>&, const CancellationToken& )>
			loadWavSamplesWithCancellation;
		CancellationToken cancellation;
		std::function<AudioVerify::Report( std::vector<TranscriptionReviewPipeline::Cue>&,
			const float*, std::size_t, const std::vector<SpeechRegion>* )> verifyWithBuiltinWhisper;
		// Keep the external engine's repeat policy distinct from AudioVerify's
		// audio-suspect analysis. Vulkan supplies its legacy VulkanCli::repeating
		// adapter; other engines may supply the same engine-neutral quality check.
		std::function<bool( const std::vector<TranscriptionReviewPipeline::Cue>& )> hasRepeatingSubtitles;
		std::function<bool()> cancellationRequested;
		std::function<void()> reportVerifyingStage;
		ITranscriptionReviewServices* reviewServices = nullptr;
		std::function<HRESULT( const std::vector<TranscriptionReviewPipeline::Cue>&, OutputFormat )> writeTranscript;
	};

	struct Result
	{
		Disposition disposition = Disposition::Failed;
		HRESULT code = E_FAIL;
		std::wstring skipReason;
		std::wstring notes;
		std::size_t outputUnits = 0;
		std::int64_t mediaDuration = 0;
		bool usedVulkan = false;
		bool usedCuda = false;
	};

	inline bool requiresBuiltinOutput( OutputFormat format ) noexcept
	{
		return format == OutputFormat::SubRipWords;
	}

	inline void appendNotes( std::wstring& target, const std::wstring& value )
	{
		if( value.empty() ) return;
		if( !target.empty() ) target += L"\n";
		target += value;
	}

	inline bool cancelled( const Services& services ) noexcept
	{
		if( services.cancellation.requested() )
			return true;
		try { return services.cancellationRequested && services.cancellationRequested(); }
		catch( ... ) { return true; }
	}

	inline bool repeating( const Services& services,
		const std::vector<TranscriptionReviewPipeline::Cue>& cues ) noexcept
	{
		try
		{
			return services.hasRepeatingSubtitles
				? services.hasRepeatingSubtitles( cues )
				: TranscriptQuality::hasRepeatingSubtitles( cues );
		}
		catch( ... ) { return true; }
	}

	inline HRESULT useBuiltin( Result& result, std::wstring reason )
	{
		result.disposition = Disposition::UseBuiltin;
		result.code = S_FALSE;
		result.skipReason = std::move( reason );
		appendNotes( result.skipReason, result.notes );
		return result.code;
	}

	inline HRESULT fail( Result& result, HRESULT hr ) noexcept
	{
		result.disposition = Disposition::Failed;
		result.code = FAILED( hr ) ? hr : E_FAIL;
		return result.code;
	}

	inline std::wstring diagnosticText( const std::string& utf8, Backend backend = Backend::Vulkan )
	{
		if( utf8.empty() ) return {};
		const wchar_t* const label = backend == Backend::Cuda ? L"CUDA" : L"Vulkan";
		const int count = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS,
			utf8.data(), static_cast<int>( utf8.size() ), nullptr, 0 );
		if( count <= 0 ) return std::wstring( label ) + L" engine reported additional diagnostic output.";
		std::wstring value( static_cast<std::size_t>( count ), L'\0' );
		if( MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(),
			static_cast<int>( utf8.size() ), value.data(), count ) != count )
			return std::wstring( label ) + L" engine reported additional diagnostic output.";
		return value;
	}

	// Synchronous by contract. Request pointers, service callbacks and the review
	// host are borrowed only during this call; any reloaded WAV PCM is owned by
	// the review pipeline until verification, clip publication and audit persistence
	// have all completed. No WTL, CString, dialog or COM model object is retained.
	template<class ExecutionResult>
	inline HRESULT run( ExecutionResult& execution, const Request& request,
		const Services& services, Result& result, Backend backend = Backend::Vulkan )
	{
		result = Result{};
		result.notes = request.preparationNotes;
		appendNotes( result.notes, execution.notes );

		const HRESULT releaseHr = static_cast<HRESULT>( execution.modelReleaseCode );
		const HRESULT restoreHr = static_cast<HRESULT>( execution.restoreCode );
		if( FAILED( releaseHr ) ) return fail( result, releaseHr );
		if( FAILED( restoreHr ) ) return fail( result, restoreHr );

		if( execution.chunkStopped || execution.stopped || cancelled( services ) )
		{
			result.disposition = Disposition::Cancelled;
			result.code = S_OK;
			result.usedVulkan = backend == Backend::Vulkan;
			result.usedCuda = backend == Backend::Cuda;
			return S_OK;
		}
		const HRESULT chunkHr = static_cast<HRESULT>( execution.chunkCode );
		if( execution.chunkedInput && chunkHr != S_OK )
		{
			if( SUCCEEDED( chunkHr ) )
				return useBuiltin( result, execution.skipReason.empty()
					? ( backend == Backend::Cuda ? L"CUDA chunk execution is unsupported" : L"Vulkan chunk execution is unsupported" ) : execution.skipReason );
			return fail( result, chunkHr );
		}

		const HRESULT processHr = static_cast<HRESULT>( execution.processCode );
		const HRESULT readHr = static_cast<HRESULT>( execution.outputCode );
		const DWORD exitCode = static_cast<DWORD>( execution.exitCode );

			// Process/runner failures are not evidence that the selected backend merely
			// declined this input. In particular, callback termination (S_FALSE) without a
		// requested cancellation must not be hidden by the built-in fallback.
		if( processHr == S_FALSE ) return fail( result, E_ABORT );
		if( FAILED( processHr ) ) return fail( result, processHr );
		if( processHr != S_OK || exitCode != 0 ) return fail( result, E_FAIL );
		// The engine process succeeded, but the engine-specific output reader or
		// parser did not. This is a real I/O/protocol failure, not unsupported
		// capability and must never be converted into built-in fallback.
		if( FAILED( readHr ) )
		{
			if( !execution.diagnosticTail.empty() )
				appendNotes( result.notes, diagnosticText( execution.diagnosticTail.back(), backend ) );
			return fail( result, readHr );
		}
			// transcribe.cpp deliberately emits a usable partial transcript for
			// OUTPUT_TRUNCATED / OUTPUT_REPETITION. Preserve its diagnostic, but do
			// not publish a partial CUDA transcript as a successful completion.
			// Vulkan's established S_FALSE handling is intentionally unchanged.
			if( backend == Backend::Cuda && readHr == S_FALSE )
				return useBuiltin( result, execution.skipReason.empty()
					? L"CUDA returned a partial transcript (truncated or repetition-limited)."
					: execution.skipReason );
			if( requiresBuiltinOutput( request.format ) )
				return useBuiltin( result, L"word alignment uses the built-in engine" );

		// Preserve the legacy audioVerify=0 repeat guard and missing-output guard.
		// These checks precede timeline remapping and never trigger a WAV reload.
		if( ( !request.verifyAudio && repeating( services, execution.cues ) ) ||
			( execution.cues.empty() && exitCode == 0 && processHr == S_OK ) )
		{
			return useBuiltin( result, execution.cues.empty()
					? ( backend == Backend::Cuda ? L"missing or invalid CUDA segments" : L"missing or invalid Vulkan segments" ) :
				( backend == Backend::Cuda ? L"repeating CUDA subtitles" : L"repeating Vulkan subtitles" ) );
		}

		TranscriptionReviewPipeline::Request reviewRequest;
		reviewRequest.enabled = request.verifyAudio;
		reviewRequest.cues = &execution.cues;
		reviewRequest.originalPcm = request.originalPcm;
		reviewRequest.originalSampleCount = request.originalSampleCount;
		reviewRequest.wavPath = &request.wavPath;
		reviewRequest.vadTimeline = request.vadTimeline;
		reviewRequest.sourceTicks = request.sourceTicks;
		reviewRequest.detectedSpeech = request.detectedSpeech;

		TranscriptionReviewPipeline::Services reviewServices;
		reviewServices.loadWavSamples = services.loadWavSamples;
		reviewServices.loadWavSamplesWithCancellation = services.loadWavSamplesWithCancellation;
		reviewServices.cancellation = services.cancellation;
		reviewServices.verifyWithBuiltinWhisper = services.verifyWithBuiltinWhisper;
		reviewServices.hasRepeatingSubtitles = [&services]( const std::vector<TranscriptionReviewPipeline::Cue>& cues )
		{
			return repeating( services, cues );
		};
		reviewServices.cancellationRequested = services.cancellationRequested;
			reviewServices.engineLabel = backend == Backend::Cuda ? L"CUDA" : L"Vulkan";
		reviewServices.reportVerifyingStage = services.reportVerifyingStage;
		reviewServices.reviewServices = services.reviewServices;

		const TranscriptionReviewPipeline::Result reviewResult =
			TranscriptionReviewPipeline::run( reviewRequest, reviewServices );
		if( FAILED( reviewResult.status ) ) return fail( result, reviewResult.status );
		if( reviewResult.cancelled || cancelled( services ) )
		{
			result.disposition = Disposition::Cancelled;
			result.code = S_OK;
			result.usedVulkan = backend == Backend::Vulkan;
			result.usedCuda = backend == Backend::Cuda;
			return S_OK;
		}

		if( !reviewResult.summaryUtf8.empty() )
			appendNotes( result.notes, diagnosticText( reviewResult.summaryUtf8, backend ) );
		if( FAILED( reviewResult.auditWriteResult ) )
			appendNotes( result.notes,
				L"Warning: audio-verification details could not be written to the report file." );
		if( reviewResult.requiresBuiltinFallback )
			return useBuiltin( result, reviewResult.fallbackReason );

		if( cancelled( services ) )
		{
			result.disposition = Disposition::Cancelled;
			result.code = S_OK;
			result.usedVulkan = backend == Backend::Vulkan;
			result.usedCuda = backend == Backend::Cuda;
			return S_OK;
		}
		if( request.format == OutputFormat::None )
		{
			// --no-output: the engine ran, but no transcript file is wanted.
			// Never call the writer with the None format (it maps to an invalid
			// serializer format and failed the whole job after transcription).
			result.usedVulkan = backend == Backend::Vulkan;
			result.usedCuda = backend == Backend::Cuda;
			result.outputUnits = execution.cues.size();
			result.mediaDuration = request.mediaDuration;
			result.disposition = Disposition::Written;
			result.code = S_OK;
			return S_OK;
		}
		if( !services.writeTranscript ) return fail( result, E_POINTER );
		// Match the old adapter contract: the external engine and output-unit count
		// are committed to the job result before serialization, so a writer HRESULT
		// remains visible without erasing which backend produced the transcript.
		result.usedVulkan = backend == Backend::Vulkan;
			result.usedCuda = backend == Backend::Cuda;
		result.outputUnits = execution.cues.size();
		result.mediaDuration = request.mediaDuration;
		const HRESULT writeHr = services.writeTranscript( execution.cues, request.format );
		if( FAILED( writeHr ) ) return fail( result, writeHr );

		result.disposition = Disposition::Written;
		result.code = writeHr;
		return writeHr;
	}
} }
