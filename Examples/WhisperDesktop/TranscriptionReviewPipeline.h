#pragma once
// Engine-neutral review service for transcript verification, review publication
// and audit persistence. EngineOutputCoordinator owns the outer fallback policy.
#include "AudioVerify.h"
#include "ManagementLayer.h"
#include "SileroVad.h"
#include "TranscriptModel.h"
#include "TranscriptionReviewServices.h"
#include "TranscriptTimeline.h"
#include "VadPlan.h"
#include <Windows.h>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace WhisperDesktop { namespace TranscriptionReviewPipeline
{
	using Cue = TranscriptModel::Cue;

	struct Request
	{
		bool enabled = false;
		std::vector<Cue>* cues = nullptr;
		const float* originalPcm = nullptr;
		std::size_t originalSampleCount = 0;
		const std::wstring* wavPath = nullptr;
		const std::vector<VadPlan::Chunk>* vadTimeline = nullptr;
		std::uint64_t sourceTicks = 0;
		const std::vector<SpeechRegion>* detectedSpeech = nullptr;
	};

	struct Services
	{
		std::function<HRESULT( const std::wstring&, std::vector<float>& )> loadWavSamples;
		std::function<HRESULT( const std::wstring&, std::vector<float>&, const CancellationToken& )>
			loadWavSamplesWithCancellation;
		CancellationToken cancellation;
		std::function<AudioVerify::Report( std::vector<Cue>&, const float*, std::size_t,
			const std::vector<SpeechRegion>* )> verifyWithBuiltinWhisper;
		std::function<bool( const std::vector<Cue>& )> hasRepeatingSubtitles;
		std::function<bool()> cancellationRequested;
		std::function<void()> reportVerifyingStage;
		ITranscriptionReviewServices* reviewServices = nullptr;
		// Kept as Vulkan by default for exact legacy wording; shared CUDA output
		// calls supply CUDA without changing review or audit semantics.
		std::wstring engineLabel = L"Vulkan";
	};

	struct Result
	{
		HRESULT status = S_OK;
		bool cancelled = false;
		bool requiresBuiltinFallback = false;
		std::wstring fallbackReason;
		std::string summaryUtf8;
		HRESULT auditWriteResult = S_OK;
	};

	inline bool cancelled( const Services& services ) noexcept
	{
		if( services.cancellation.requested() )
			return true;
		try { return services.cancellationRequested && services.cancellationRequested(); }
		catch( ... ) { return true; }
	}

	inline bool repeating( const Services& services, const std::vector<Cue>& cues ) noexcept
	{
		try { return services.hasRepeatingSubtitles && services.hasRepeatingSubtitles( cues ); }
		catch( ... ) { return true; }
	}

	// Synchronous by contract: no callback, COM pointer, audio buffer or review
	// service is retained after return. The caller owns those lifetimes.
	inline Result run( const Request& request, const Services& services ) noexcept
	{
		Result result;
		if( request.cues == nullptr )
		{
			result.status = E_POINTER;
			return result;
		}
		if( request.vadTimeline != nullptr && !request.vadTimeline->empty() )
			TranscriptTimeline::remapCues( *request.cues, *request.vadTimeline, request.sourceTicks );
		if( !request.enabled )
			return result;
		if( cancelled( services ) )
		{
			result.cancelled = true;
			return result;
		}

		try
		{
			const auto suspects = AudioVerify::findSuspects(
				*request.cues, nullptr, request.sourceTicks );
			if( suspects.empty() )
				return result;

			std::vector<float> loadedPcm;
			const float* auditPcm = request.originalPcm;
			std::size_t auditSamples = request.originalSampleCount;
			if( auditPcm == nullptr || auditSamples == 0 )
			{
				if( ( services.loadWavSamplesWithCancellation || services.loadWavSamples ) &&
					request.wavPath != nullptr && !request.wavPath->empty() )
				{
					try
					{
						HRESULT loadHr = E_NOTIMPL;
						if( services.loadWavSamplesWithCancellation )
							loadHr = services.loadWavSamplesWithCancellation(
								*request.wavPath, loadedPcm, services.cancellation );
						else if( services.loadWavSamples )
							loadHr = services.loadWavSamples( *request.wavPath, loadedPcm );
						if( loadHr == HRESULT_FROM_WIN32( ERROR_CANCELLED ) || cancelled( services ) )
						{
							result.cancelled = true;
							return result;
						}
						if( SUCCEEDED( loadHr ) && !loadedPcm.empty() )
						{
							auditPcm = loadedPcm.data();
							auditSamples = loadedPcm.size();
						}
					}
					catch( ... ) { loadedPcm.clear(); }
					if( cancelled( services ) )
					{
						result.cancelled = true;
						return result;
					}
				}
			}
			if( cancelled( services ) )
			{
				result.cancelled = true;
				return result;
			}
			if( services.reviewServices == nullptr )
			{
				result.status = E_POINTER;
				return result;
			}

			if( auditPcm != nullptr && auditSamples > 0 )
			{
				if( !services.verifyWithBuiltinWhisper )
				{
					result.status = E_POINTER;
					return result;
				}
				if( services.reportVerifyingStage )
					services.reportVerifyingStage();
				const AudioVerify::Report report = services.verifyWithBuiltinWhisper(
					*request.cues, auditPcm, auditSamples, request.detectedSpeech );
				if( report.cancelled || cancelled( services ) )
				{
					result.cancelled = true;
					return result;
				}
				services.reviewServices->publishVerificationReview( report, auditPcm, auditSamples );
				result.summaryUtf8 = report.summary();
				if( !report.statusReason.empty() &&
					result.summaryUtf8.find( report.statusReason ) == std::string::npos )
				{
					if( !result.summaryUtf8.empty() ) result.summaryUtf8 += "\n";
					result.summaryUtf8 += report.statusReason;
				}
				// Persist the unresolved/decoder-failure evidence before returning a
				// fallback decision; the built-in retry must not erase the only audit.
				result.auditWriteResult = services.reviewServices->persistAuditReport( report );
				if( ( report.tooBroken || report.decoderUnavailable || report.unresolved ) &&
					repeating( services, *request.cues ) )
				{
					result.requiresBuiltinFallback = true;
					const std::wstring engine = services.engineLabel.empty() ? L"external" : services.engineLabel;
					result.fallbackReason = report.tooBroken ?
						L"repeating " + engine + L" subtitles, too many to repair from the audio" :
						L"repeating " + engine + L" subtitles, which could not be re-decoded from the audio";
					return result;
				}
				return result;
			}

			AudioVerify::Report skipped;
			skipped.audioNotChecked = true;
			skipped.statusReason = "the temporary source audio could not be loaded";
			services.reviewServices->publishVerificationReview( skipped, nullptr, 0 );
			result.summaryUtf8 = skipped.summary();
			result.auditWriteResult = services.reviewServices->persistAuditReport( skipped );
			if( repeating( services, *request.cues ) )
			{
				result.requiresBuiltinFallback = true;
				result.fallbackReason = L"repeating " +
					( services.engineLabel.empty() ? L"external" : services.engineLabel ) +
					L" subtitles, and the audio is unavailable to check them";
			}
			return result;
		}
		catch( ... )
		{
			result.status = E_FAIL;
			return result;
		}
	}
} }
