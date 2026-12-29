#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <atomic>
#include <cstddef>
#include <cwchar>
#include <functional>
#include <string>
#include <vector>
#include "ManagementLayer.h"
#include "SileroVad.h"
#include "VadPlan.h"

namespace WhisperDesktop { namespace EngineAudioPreparation
{
	struct Request
	{
		bool enabled = false;
		std::wstring modelPath;
		const float* samples = nullptr;
		std::size_t sampleCount = 0;
	};

	struct Services
	{
		std::function<HRESULT( const std::wstring&, const float*, std::size_t,
			std::vector<SpeechRegion>&, std::wstring&, const CancellationToken& )> detectSpeech;
	};

	inline Services makeSileroServices()
	{
		Services services;
		services.detectSpeech = []( const std::wstring& modelPath, const float* samples,
			std::size_t count, std::vector<SpeechRegion>& regions, std::wstring& error,
			const CancellationToken& cancellation ) -> HRESULT
		{
			return detectSileroSpeech( modelPath.c_str(), samples, count, regions, error,
				cancellation.nativeFlag() );
		};
		return services;
	}

	// Shared VAD decision, packed PCM and source-timeline map for external engines.
	// The caller keeps this result alive until the temporary WAV has been written.
	struct Result
	{
		bool cancelled = false;
		bool usesPackedAudio = false;
		std::vector<VadPlan::Chunk> timeline;
		std::vector<float> packedPcm;
		std::vector<SpeechRegion> detectedSpeech;
		std::wstring notes;

		const float* sampleData( const float* original ) const noexcept
		{
			return usesPackedAudio ? packedPcm.data() : original;
		}

		std::size_t sampleCount( std::size_t original ) const noexcept
		{
			return usesPackedAudio ? packedPcm.size() : original;
		}
	};

	inline HRESULT prepare( const Request& request, const CancellationToken& cancellation,
		const Services& services, Result& result )
	{
		result = Result{};
		if( !request.enabled )
			return S_OK;
		if( request.samples == nullptr || request.sampleCount == 0 )
			return E_INVALIDARG;
		if( cancellation.requested() )
		{
			result.cancelled = true;
			return S_OK;
		}
		if( !services.detectSpeech )
		{
			result.notes = L"\nSpeech detection failed, the whole recording was transcribed.";
			return S_OK;
		}

		std::wstring error;
		const HRESULT vadResult = services.detectSpeech(
			request.modelPath, request.samples, request.sampleCount,
			result.detectedSpeech, error, cancellation );
		if( cancellation.requested() || vadResult == HRESULT_FROM_WIN32( ERROR_CANCELLED ) )
		{
			result.cancelled = true;
			return S_OK;
		}

		if( FAILED( vadResult ) )
		{
			result.notes = L"\nSpeech detection failed, the whole recording was transcribed.";
			return S_OK;
		}

		result.timeline = VadPlan::makePlan( result.detectedSpeech, request.sampleCount );
		if( VadPlan::worthUsing( result.timeline, request.sampleCount ) )
		{
			result.packedPcm = VadPlan::packAudio( result.timeline, request.samples );
			result.usesPackedAudio = true;
			const double skippedPercent = 100.0 *
				static_cast<double>( request.sampleCount - result.packedPcm.size() ) /
				static_cast<double>( request.sampleCount );
			wchar_t summary[128]{};
			std::swprintf( summary, sizeof( summary ) / sizeof( summary[0] ),
				L"\nSpeech detection skipped %.0f%% of the recording.", skippedPercent );
			result.notes = summary;
		}
		else
		{
			result.notes = result.detectedSpeech.empty() ?
				L"\nNo speech was detected, the whole recording was transcribed." :
				L"\nSilence is under 10% of the recording, it was transcribed whole.";
			result.timeline.clear();
		}
		return S_OK;
	}
} }
