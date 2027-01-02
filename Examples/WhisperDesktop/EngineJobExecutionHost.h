#pragma once

// WTL-free preparation and dispatch boundary for one immutable engine job.
// Audio COM objects and callbacks are borrowed/owned by this prepared context
// only until the synchronous EngineJobHost::run call returns.

#include <atlbase.h>
#include <atlfile.h>
#include <cstdint>
#include <atomic>
#include <functional>
#include <string>

#include "../../Whisper/API/iContext.h"
#include "EngineJobHost.h"
#include "EngineJobRuntimeProbe.h"
#include "VulkanJobServices.h"

namespace WhisperDesktop
{
	class EngineJobExecutionHost final
	{
	public:
		struct Services
		{
			std::function<HRESULT( const std::wstring&, CComPtr<Whisper::iAudioReader>& )> openAudioFile;
			std::function<HRESULT( const std::wstring&, CComPtr<Whisper::iAudioBuffer>& )> loadAudioFile;
			std::function<bool()> cancellationRequested;
			const std::atomic<bool>* cancellationFlag = nullptr;
			std::function<void( CAtlFile& )> setTranscriptFile;
			std::function<void( std::uint64_t )> setProgressTicks;
			EngineJobRuntimeProbe::Services runtimeProbe;
		};

		struct Prepared
		{
			CComPtr<Whisper::iAudioReader> reader;
			CComPtr<Whisper::iAudioBuffer> fullBuffer;
			Whisper::eResultFlags resultFlags = static_cast<Whisper::eResultFlags>( 0 );
			std::int64_t durationTicks = 0;
			EngineExecutionRuntimeFacts runtimeFacts{};
			std::wstring vulkanSkipReason;
			bool cancelled = false;
		};

		struct Result
		{
			EngineJobResult job;
			std::wstring vulkanSkipReason;
		};

		static bool requiresFullAudioBuffer( const EngineExecutionConfiguration& configuration ) noexcept
		{
			return !configuration.useCrispAsr &&
				( configuration.useVad || configuration.outputFormat == EngineOutputFormat::SubRipWords );
		}

		static HRESULT prepare(
			const EngineExecutionConfiguration& configuration,
			CAtlFile& outputFile,
			const Services& services,
			Prepared& prepared )
		{
			if( !services.openAudioFile || !services.cancellationRequested ||
				!services.setTranscriptFile || !services.setProgressTicks )
				return E_POINTER;

			HRESULT hr = services.openAudioFile( configuration.inputPath, prepared.reader );
			if( FAILED( hr ) )
				return hr;
			if( services.cancellationRequested() )
			{
				prepared.cancelled = true;
				return S_OK;
			}
			if( !prepared.reader )
				return E_POINTER;

			if( requiresFullAudioBuffer( configuration ) )
			{
				if( !services.loadAudioFile )
					return E_POINTER;
				hr = services.loadAudioFile( configuration.inputPath, prepared.fullBuffer );
				if( FAILED( hr ) )
					return hr;
				if( services.cancellationRequested() )
				{
					prepared.cancelled = true;
					return S_OK;
				}
			}

			services.setTranscriptFile( outputFile );
			prepared.resultFlags = Whisper::eResultFlags::Timestamps | Whisper::eResultFlags::Tokens;
			const HRESULT durationHr = prepared.reader->getDuration( prepared.durationTicks );
			const bool durationKnown = SUCCEEDED( durationHr ) && prepared.durationTicks >= 0;
			services.setProgressTicks(
				prepared.durationTicks >= 0 ? static_cast<std::uint64_t>( prepared.durationTicks ) : 0 );

			EngineJobRuntimeProbe::Services runtimeServices;
			if( EngineJobRuntimeProbe::requestsExternalEngine( configuration ) )
			{
			runtimeServices = EngineJobRuntimeProbe::makeWindowsServices( configuration.cudaRuntimeRoot,
					configuration.classicCudaEngineRoot, configuration.ggufCudaEngineRoot, services.cancellationFlag );
				if( services.runtimeProbe.inspectModelFormat )
					runtimeServices.inspectModelFormat = services.runtimeProbe.inspectModelFormat;
				if( services.runtimeProbe.findEngine )
					runtimeServices.findEngine = services.runtimeProbe.findEngine;
			}
			const auto runtimeProbe = EngineJobRuntimeProbe::probe(
				configuration, durationKnown, prepared.durationTicks, runtimeServices );
			prepared.runtimeFacts = runtimeProbe.facts;
			prepared.vulkanSkipReason = runtimeProbe.vulkanSkipReason;
			if( services.cancellationRequested() )
			{
				prepared.cancelled = true;
				return S_OK;
			}
			return S_OK;
		}

		static Result run(
			const EngineExecutionConfiguration& configuration,
			const CancellationToken& cancellation,
			const Prepared& prepared,
			IEngineJobServices& engineServices,
			IEngineJobObserver& observer,
			ILegacyEngineJobServices* legacyServices = nullptr ) noexcept
		{
			Result result;
			result.vulkanSkipReason = prepared.vulkanSkipReason;
			if( prepared.cancelled )
			{
				result.job.cancelled = true;
				result.job.code = 0;
				return result;
			}
			result.job = EngineJobHost::run(
				configuration, prepared.runtimeFacts, cancellation,
				prepared.fullBuffer != nullptr, engineServices, observer, legacyServices );
			return result;
		}
	};
}
