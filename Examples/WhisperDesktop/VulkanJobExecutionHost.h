#pragma once

// WTL-free request mapping and service wiring for one Vulkan engine invocation.
// VulkanJobExecutor and VulkanOutputCoordinator remain the execution/output authorities.

#include "EngineBackendSelection.h"
#include "EngineExecutionContext.h"
#include "EngineOutputFormatMapping.h"
#include "EngineAudioPreparation.h"
#include "VulkanJobExecutor.h"

namespace WhisperDesktop
{
	class VulkanJobExecutionHost final
	{
	public:
		static VulkanOutputCoordinator::OutputFormat mapOutputFormat(
			EngineOutputFormat format ) noexcept
		{
				return EngineOutputFormatMapping::map( format );
		}

		// The reader and decoded PCM are borrowed from the job-scoped audio owner.
		// The caller keeps both COM objects alive until run() returns.
		static VulkanJobExecutor::Request buildRequest(
			const EngineExecutionConfiguration& configuration,
			std::int64_t durationTicks,
			Whisper::iAudioReader* audioReader,
			Whisper::iAudioBuffer* fullBuffer )
		{
			VulkanJobExecutor::Request request;
			request.modelPath = configuration.modelPath;
			request.sourcePath = configuration.inputPath;
			request.finalOutputPath = configuration.finalOutputPath;
			request.vadModelPath = configuration.vadModelPath;
			request.durationTicks = durationTicks;
			request.originalPcm = fullBuffer != nullptr ? fullBuffer->getPcmMono() : nullptr;
			request.originalSampleCount = fullBuffer != nullptr ? fullBuffer->countSamples() : 0;
			request.audioReader = audioReader;
			request.vadEnabled = configuration.useVad;
			request.verifyAudio = configuration.verifyAudio;
			request.translate = configuration.translate;
			request.language = configuration.language;
			request.format = mapOutputFormat( configuration.outputFormat );
			request.outputFormatValue = static_cast<int>( configuration.outputFormat );
			request.classicThreads = configuration.vulkanOptions.classicThreads;
			request.classicDevice = configuration.vulkanOptions.classicDevice;
			const auto backendMapping = EngineBackendSelection::mapEngineChoice( configuration.engineChoice );
			if( backendMapping.status == EngineBackendSelection::MappingStatus::Mapped )
				request.backend = backendMapping.backend;
			request.ggufThreads = configuration.vulkanOptions.ggufThreads;
			request.ggufDevice = configuration.vulkanOptions.ggufDevice;
			request.jobId = configuration.jobId;
			// applicationDirectory intentionally remains empty; VulkanJobExecutor
			// resolves the running application's directory using its existing policy.
			return request;
		}

		static VulkanJobExecutor::Services makeServices()
		{
			VulkanJobExecutor::Services services;
				services.audioPreparation = EngineAudioPreparation::makeSileroServices();
			return services;
		}

		static HRESULT run(
			const VulkanJobExecutor::Request& request,
			VulkanExecutionHost& executionHost,
			VulkanJobServices& jobServices,
			VulkanJobExecutor::Result& result )
		{
			const VulkanJobExecutor::Services services = makeServices();
			return VulkanJobExecutor::run( request, executionHost, jobServices, services, result );
		}
	};
}
