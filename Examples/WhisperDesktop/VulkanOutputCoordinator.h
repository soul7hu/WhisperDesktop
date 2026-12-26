#pragma once

// WTL-free coordinator for the complete Vulkan output decision path. The
// dialog supplies job-scoped callbacks; this class owns result interpretation,
// repeat/fallback policy, timeline remapping, verification/review and writing.
#include "VulkanExecutionHost.h"
#include "VulkanOutputReview.h"
#include <Windows.h>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace WhisperDesktop { namespace VulkanOutputCoordinator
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

	enum class Disposition
	{
		Written,
		UseBuiltin,
		Cancelled,
		Failed
	};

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
		std::function<AudioVerify::Report( std::vector<VulkanOutputReview::Cue>&,
			const float*, std::size_t, const std::vector<SpeechRegion>* )> verifyWithBuiltinWhisper;
		std::function<bool()> cancellationRequested;
		std::function<void()> reportVerifyingStage;
		ITranscriptionReviewServices* reviewServices = nullptr;
		std::function<HRESULT( const std::vector<VulkanOutputReview::Cue>&, OutputFormat )> writeTranscript;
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

	inline std::wstring diagnosticText( const std::string& utf8 )
	{
		if( utf8.empty() ) return {};
		const int count = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS,
			utf8.data(), static_cast<int>( utf8.size() ), nullptr, 0 );
		if( count <= 0 ) return L"Vulkan engine reported additional diagnostic output.";
		std::wstring value( static_cast<std::size_t>( count ), L'\0' );
		if( MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(),
			static_cast<int>( utf8.size() ), value.data(), count ) != count )
			return L"Vulkan engine reported additional diagnostic output.";
		return value;
	}

	// Synchronous by contract. Request pointers, service callbacks and the review
	// host are borrowed only during this call; any reloaded WAV PCM is owned by
	// VulkanOutputReview until verification, clip publication and audit persistence
	// have all completed. No WTL, CString, dialog or COM model object is retained.
	inline HRESULT run( VulkanExecutionResult& execution, const Request& request,
		const Services& services, Result& result )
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
			result.usedVulkan = true;
			return S_OK;
		}
		if( requiresBuiltinOutput( request.format ) )
			return useBuiltin( result, L"word alignment uses the built-in engine" );

		const HRESULT chunkHr = static_cast<HRESULT>( execution.chunkCode );
		if( execution.chunkedInput && chunkHr != S_OK )
		{
			if( SUCCEEDED( chunkHr ) )
				return useBuiltin( result, execution.skipReason.empty()
					? L"Vulkan chunk execution is unsupported" : execution.skipReason );
			return fail( result, chunkHr );
		}

		const HRESULT processHr = static_cast<HRESULT>( execution.processCode );
		const HRESULT readHr = static_cast<HRESULT>( execution.outputCode );
		const DWORD exitCode = static_cast<DWORD>( execution.exitCode );

		// Process/runner failures are not evidence that Vulkan merely declined
		// this input. In particular, callback termination (S_FALSE) without a
		// requested cancellation must not be hidden by the built-in fallback.
		if( processHr == S_FALSE ) return fail( result, E_ABORT );
		if( FAILED( processHr ) ) return fail( result, processHr );
		if( processHr != S_OK || exitCode != 0 ) return fail( result, E_FAIL );

		// Preserve the legacy audioVerify=0 repeat guard and missing-output guard.
		// These checks precede timeline remapping and never trigger a WAV reload.
		if( ( !request.verifyAudio && VulkanCli::repeating( execution.cues ) ) ||
			( execution.cues.empty() && exitCode == 0 && processHr == S_OK ) )
		{
			return useBuiltin( result, execution.cues.empty()
				? L"missing or invalid Vulkan segments" : L"repeating Vulkan subtitles" );
		}

		if( FAILED( readHr ) )
		{
			std::wstring reason;
			if( !execution.skipReason.empty() )
				reason = execution.skipReason;
			else if( FAILED( processHr ) )
			{
				wchar_t text[ 96 ]{};
				swprintf_s( text, L"the Vulkan tool could not be started (error 0x%08X)",
					static_cast<unsigned>( processHr ) );
				reason = text;
			}
			else
			{
				wchar_t text[ 96 ]{};
				swprintf_s( text, L"the Vulkan engine failed (exit code %u)",
					static_cast<unsigned>( exitCode ) );
				reason = text;
			}
			if( !execution.diagnosticTail.empty() )
			{
				if( !reason.empty() ) reason += L": ";
				reason += diagnosticText( execution.diagnosticTail.back() );
			}
			return useBuiltin( result, std::move( reason ) );
		}

		VulkanOutputReview::Request reviewRequest;
		reviewRequest.enabled = request.verifyAudio;
		reviewRequest.cues = &execution.cues;
		reviewRequest.originalPcm = request.originalPcm;
		reviewRequest.originalSampleCount = request.originalSampleCount;
		reviewRequest.wavPath = &request.wavPath;
		reviewRequest.vadTimeline = request.vadTimeline;
		reviewRequest.sourceTicks = request.sourceTicks;
		reviewRequest.detectedSpeech = request.detectedSpeech;

		VulkanOutputReview::Services reviewServices;
		reviewServices.loadWavSamples = services.loadWavSamples;
		reviewServices.loadWavSamplesWithCancellation = services.loadWavSamplesWithCancellation;
		reviewServices.cancellation = services.cancellation;
		reviewServices.verifyWithBuiltinWhisper = services.verifyWithBuiltinWhisper;
		reviewServices.hasRepeatingSubtitles = []( const std::vector<VulkanOutputReview::Cue>& cues )
		{
			return VulkanCli::repeating( cues );
		};
		reviewServices.cancellationRequested = services.cancellationRequested;
		reviewServices.reportVerifyingStage = services.reportVerifyingStage;
		reviewServices.reviewServices = services.reviewServices;

		const VulkanOutputReview::Result reviewResult =
			VulkanOutputReview::run( reviewRequest, reviewServices );
		if( FAILED( reviewResult.status ) ) return fail( result, reviewResult.status );
		if( reviewResult.cancelled || cancelled( services ) )
		{
			result.disposition = Disposition::Cancelled;
			result.code = S_OK;
			result.usedVulkan = true;
			return S_OK;
		}

		if( !reviewResult.summaryUtf8.empty() )
			appendNotes( result.notes, diagnosticText( reviewResult.summaryUtf8 ) );
		if( FAILED( reviewResult.auditWriteResult ) )
			appendNotes( result.notes,
				L"Warning: audio-verification details could not be written to the report file." );
		if( reviewResult.requiresBuiltinFallback )
			return useBuiltin( result, reviewResult.fallbackReason );

		if( cancelled( services ) )
		{
			result.disposition = Disposition::Cancelled;
			result.code = S_OK;
			result.usedVulkan = true;
			return S_OK;
		}
		if( !services.writeTranscript ) return fail( result, E_POINTER );
		// Match the old adapter contract: the Vulkan engine and output-unit count
		// are committed to the job result before serialization, so a writer HRESULT
		// remains visible without erasing which backend produced the transcript.
		result.usedVulkan = true;
		result.outputUnits = execution.cues.size();
		result.mediaDuration = request.mediaDuration;
		const HRESULT writeHr = services.writeTranscript( execution.cues, request.format );
		if( FAILED( writeHr ) ) return fail( result, writeHr );

		result.disposition = Disposition::Written;
		result.code = writeHr;
		return writeHr;
	}
} }
