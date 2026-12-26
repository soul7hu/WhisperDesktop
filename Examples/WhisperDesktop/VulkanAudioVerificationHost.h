#pragma once
// WTL-free orchestration for Vulkan subtitle verification and fallback decisions.
// Review/audit storage is supplied by the job-owned ITranscriptionReviewServices host.
#include "AudioVerify.h"
#include "TranscriptionReviewServices.h"
#include "SileroVad.h"
#include "VulkanCli.h"
#include <climits>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace WhisperDesktop { namespace VulkanAudioVerification
{
	struct Request
	{
		bool enabled = false;
		std::uint64_t sourceTicks = 0;
		std::wstring wavPath;
		const float* originalPcm = nullptr;
		std::size_t originalSampleCount = 0;
		const std::vector<SpeechRegion>* detectedSpeech = nullptr;
	};

	struct Services
	{
		std::function<HRESULT( const std::wstring&, std::vector<float>& )> readWavSamples;
		std::function<AudioVerify::Report( std::vector<VulkanCli::Cue>&, const float*,
			std::size_t, const std::vector<SpeechRegion>* )> verify;
		std::function<bool( const std::vector<VulkanCli::Cue>& )> hasRepeatingCues;
		std::function<bool()> cancellationRequested;
		std::function<void()> onVerifying;
		ITranscriptionReviewServices* review = nullptr;
	};

	struct Result
	{
		bool cancelled = false;
		bool fallback = false;
		std::wstring fallbackReason;
		std::wstring notes;
	};

	inline std::wstring toWide( const std::string& value )
	{
		if( value.empty() || value.size() > static_cast<std::size_t>( INT_MAX ) )
			return {};
		const int required = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS,
			value.data(), static_cast<int>( value.size() ), nullptr, 0 );
		if( required <= 0 ) return {};
		std::wstring result( static_cast<std::size_t>( required ), L'\0' );
		if( MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
			static_cast<int>( value.size() ), result.data(), required ) != required )
			return {};
		return result;
	}

	inline void appendSummary( Result& result, const AudioVerify::Report& report )
	{
		const std::string summary = report.summary();
		if( summary.empty() ) return;
		if( !result.notes.empty() ) result.notes += L"\n";
		result.notes += toWide( summary );
	}

	inline HRESULT run( std::vector<VulkanCli::Cue>& cues, const Request& request,
		const Services& services, Result& result )
	{
		result = Result{};
		if( !request.enabled ) return S_OK;

		// Keep the cheap text-only scan ahead of any second audio read.
		const auto suspects = AudioVerify::findSuspects( cues, nullptr, request.sourceTicks );
		if( suspects.empty() ) return S_OK;
		if( services.cancellationRequested && services.cancellationRequested() )
		{
			result.cancelled = true;
			return S_OK;
		}

		const float* auditPcm = request.originalPcm;
		std::size_t auditSamples = request.originalSampleCount;
		std::vector<float> loadedPcm;
		if( auditPcm == nullptr || auditSamples == 0 )
		{
			const HRESULT readHr = services.readWavSamples
				? services.readWavSamples( request.wavPath, loadedPcm ) : E_NOTIMPL;
			if( SUCCEEDED( readHr ) && !loadedPcm.empty() )
			{
				auditPcm = loadedPcm.data();
				auditSamples = loadedPcm.size();
			}
		}

		// A cancel that arrived during the WAV reload must stop before re-decode
		// or review publication.
		if( services.cancellationRequested && services.cancellationRequested() )
		{
			result.cancelled = true;
			return S_OK;
		}

		if( auditPcm == nullptr || auditSamples == 0 )
		{
			AudioVerify::Report skipped;
			skipped.audioNotChecked = true;
			skipped.statusReason = "the temporary source audio could not be loaded";
			if( services.review != nullptr )
				services.review->publishVerificationReview( skipped, nullptr, 0 );
			appendSummary( result, skipped );
			if( services.review != nullptr )
			{
				const HRESULT persistHr = services.review->persistAuditReport( skipped );
				if( FAILED( persistHr ) )
				{
					if( !result.notes.empty() ) result.notes += L"\n";
					result.notes += L"Warning: audio-verification details could not be written to the report file.";
				}
			}
			if( services.hasRepeatingCues && services.hasRepeatingCues( cues ) )
			{
				result.fallback = true;
				result.fallbackReason = L"repeating Vulkan subtitles, and the audio is unavailable to check them";
			}
			return S_OK;
		}

		if( services.onVerifying ) services.onVerifying();
		if( !services.verify ) return E_POINTER;
		const AudioVerify::Report report = services.verify(
			cues, auditPcm, auditSamples, request.detectedSpeech );
		if( report.cancelled || ( services.cancellationRequested && services.cancellationRequested() ) )
		{
			result.cancelled = true;
			return S_OK;
		}

		if( services.review != nullptr )
			services.review->publishVerificationReview( report, auditPcm, auditSamples );

		if( ( report.tooBroken || report.decoderUnavailable || report.unresolved ) &&
			services.hasRepeatingCues && services.hasRepeatingCues( cues ) )
		{
			// Preserve the existing fallback boundary: publish the review evidence,
			// then let the built-in engine own the final audit sidecar for this job.
			result.fallback = true;
			result.fallbackReason = report.tooBroken
				? L"repeating Vulkan subtitles, too many to repair from the audio"
				: L"repeating Vulkan subtitles, which could not be re-decoded from the audio";
			return S_OK;
		}

		appendSummary( result, report );
		if( services.review != nullptr )
		{
			const HRESULT persistHr = services.review->persistAuditReport( report );
			if( FAILED( persistHr ) )
			{
				if( !result.notes.empty() ) result.notes += L"\n";
				result.notes += L"Warning: audio-verification details could not be written to the report file.";
			}
		}
		return S_OK;
	}
} }
