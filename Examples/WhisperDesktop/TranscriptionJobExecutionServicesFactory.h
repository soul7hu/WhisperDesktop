#pragma once

// WTL-free composition of the already-established engine execution services.
// The caller owns VulkanJobContext and must keep it alive until this service is destroyed.

#include <memory>
#include <utility>

#include "EngineJobExecutionServicesAdapter.h"
#include "TranscriptionJobExecutionServices.h"

namespace WhisperDesktop
{
	class TranscriptionJobExecutionServicesFactory final
	{
	public:
		static EngineJobExecutionHost::Services makePreparationServices( VulkanJobServices& jobServices )
		{
			EngineJobExecutionHost::Services services;
			services.openAudioFile = [&jobServices](
				const std::wstring& path, CComPtr<Whisper::iAudioReader>& reader )
			{
				return jobServices.openAudioFile( path, reader );
			};
			services.loadAudioFile = [&jobServices](
				const std::wstring& path, CComPtr<Whisper::iAudioBuffer>& buffer )
			{
				return jobServices.loadAudioFile( path, buffer );
			};
			services.cancellationRequested = [&jobServices]()
			{
				return jobServices.cancellationRequested();
			};
			services.cancellationFlag = &jobServices.cancellationFlag();
			services.setTranscriptFile = [&jobServices]( CAtlFile& file )
			{
				jobServices.setTranscriptFile( file );
			};
			services.setProgressTicks = [&jobServices]( std::uint64_t ticks )
			{
				jobServices.setProgressTicks( ticks );
			};
			return services;
		}

		static std::unique_ptr<TranscriptionJobExecutionServices> create(
			const EngineExecutionConfiguration& configuration,
			CancellationToken cancellation,
			VulkanExecutionHost& vulkanExecutionHost,
			CudaExecutionHost::Session& cudaExecutionSession,
			TranscribeCudaExecutionHost::Session& transcribeCudaExecutionSession,
			VulkanJobServices& jobServices,
			IEngineJobObserver& engineObserver,
			ITranscriptionJobExecutionObserver& executionObserver,
			TranscriptionJobExecutionServices::LegacyServicesFactory legacyServicesFactory = {},
			TranscriptionJobExecutionServices::EngineServicesFactory engineServicesFactory = {} )
		{
			auto preparationServices = makePreparationServices( jobServices );
			if( !engineServicesFactory )
					engineServicesFactory = [&vulkanExecutionHost, &cudaExecutionSession, &transcribeCudaExecutionSession, &jobServices, configuration](
					EngineJobExecutionHost::Prepared& prepared,
					IEngineJobObserver& observer )
				-> std::unique_ptr<IEngineJobServices>
			{
				return std::unique_ptr<IEngineJobServices>(
					new EngineJobExecutionServicesAdapter(
						prepared.reader, prepared.fullBuffer, configuration.outputFormat,
							prepared.resultFlags, prepared.durationTicks, vulkanExecutionHost, cudaExecutionSession,
							transcribeCudaExecutionSession,
						jobServices, configuration, observer ) );
			};
			return std::unique_ptr<TranscriptionJobExecutionServices>(
				new TranscriptionJobExecutionServices(
					configuration, std::move( cancellation ), std::move( preparationServices ),
					std::move( engineServicesFactory ), std::move( legacyServicesFactory ),
					engineObserver, executionObserver ) );
		}
	};
}
