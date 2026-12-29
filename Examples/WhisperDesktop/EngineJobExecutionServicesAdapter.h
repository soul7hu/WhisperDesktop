#pragma once

// WTL-free mapping from an immutable engine invocation to the existing built-in
// and external-engine execution hosts. All referenced job objects and the observer are
// borrowed for the synchronous EngineJobHost::run() call only.

#include <atlbase.h>
#include <cstdint>
#include <functional>
#include <utility>

#include "../../Whisper/API/iContext.h"
#include "BuiltinWhisperExecutionHost.h"
#include "EngineExecutionContext.h"
#include "EngineJobHost.h"
#include "EngineJobObserver.h"
#include "EngineJobRuntimeProbe.h"
#include "EngineOutputFormatMapping.h"
#include "EngineAudioPreparation.h"
#include "TranscribeCudaExecutionHost.h"
#include "VulkanExecutionHost.h"
#include "VulkanJobExecutionHost.h"
#include "VulkanJobExecutor.h"
#include "VulkanJobServices.h"

namespace WhisperDesktop
{
	class EngineJobExecutionServicesAdapter final : public IEngineJobServices
	{
	public:
		using ClassicCudaRunner = std::function<HRESULT(
			const CudaExecutionHost::Request&, const CancellationToken&, CudaExecutionHost::Session&,
			const CudaExecutionHost::Services&, CudaExecutionHost::Result& )>;
		using GgufCudaRunner = std::function<HRESULT(
			const TranscribeCudaExecutionHost::Request&, const CancellationToken&, TranscribeCudaExecutionHost::Session&,
			const TranscribeCudaExecutionHost::Services&, TranscribeCudaExecutionHost::Result& )>;

	private:
		CComPtr<Whisper::iAudioReader>& reader_;
		CComPtr<Whisper::iAudioBuffer>& fullBuffer_;
		EngineOutputFormat outputFormat_;
		Whisper::eResultFlags resultFlags_;
		std::int64_t durationTicks_;
		VulkanExecutionHost& vulkanExecutionHost_;
		CudaExecutionHost::Session& cudaExecutionSession_;
		TranscribeCudaExecutionHost::Session& transcribeCudaExecutionSession_;
		VulkanJobServices& jobServices_;
		const EngineExecutionConfiguration& configuration_;
		IEngineJobObserver& observer_;
		ClassicCudaRunner classicCudaRunner_;
		GgufCudaRunner ggufCudaRunner_;
		std::size_t outputUnits_ = 0;

	public:
		EngineJobExecutionServicesAdapter(
			CComPtr<Whisper::iAudioReader>& reader,
			CComPtr<Whisper::iAudioBuffer>& fullBuffer,
			EngineOutputFormat outputFormat,
			Whisper::eResultFlags resultFlags,
			std::int64_t durationTicks,
			VulkanExecutionHost& vulkanExecutionHost,
				CudaExecutionHost::Session& cudaExecutionSession,
				TranscribeCudaExecutionHost::Session& transcribeCudaExecutionSession,
			VulkanJobServices& jobServices,
			const EngineExecutionConfiguration& configuration,
			IEngineJobObserver& observer,
			ClassicCudaRunner classicCudaRunner = {},
			GgufCudaRunner ggufCudaRunner = {} ) noexcept
			: reader_( reader ), fullBuffer_( fullBuffer ), outputFormat_( outputFormat ),
			  resultFlags_( resultFlags ), durationTicks_( durationTicks ),
				  vulkanExecutionHost_( vulkanExecutionHost ), cudaExecutionSession_( cudaExecutionSession ),
				  transcribeCudaExecutionSession_( transcribeCudaExecutionSession ), jobServices_( jobServices ),
			  configuration_( configuration ), observer_( observer ),
			  classicCudaRunner_( std::move( classicCudaRunner ) ), ggufCudaRunner_( std::move( ggufCudaRunner ) )
		{
		}

		std::int32_t runBuiltinWhisper( const EngineInvocation& invocation ) override
		{
			if( invocation.jobId != configuration_.jobId ||
				invocation.plan.selected != EngineKind::BuiltinWhisper )
				return E_UNEXPECTED;

			const auto result = BuiltinWhisperExecutionHost::run(
				configuration_, resultFlags_, reader_, fullBuffer_, jobServices_ );
			outputUnits_ = result.outputUnits;
			EngineJobUiResult update;
			update.engine = invocation.plan.selected;
			update.status = static_cast<std::int32_t>( result.status );
			update.mediaDuration = result.mediaDuration;
			update.outputUnits = result.outputUnits;
			update.shortAudio = result.shortAudio;
			update.readThreadError = result.readThreadError;
			update.note = result.note;
			observer_.onEngineResult( update );
			return static_cast<std::int32_t>( result.status );
		}

		std::int32_t runVulkan( const EngineInvocation& invocation ) override
		{
			if( invocation.jobId != configuration_.jobId ||
				!EngineDispatch::isVulkanEngine( invocation.plan.selected ) )
				return E_UNEXPECTED;
			if( outputFormat_ != configuration_.outputFormat )
				return E_INVALIDARG;

			const auto request = VulkanJobExecutionHost::buildRequest(
				configuration_, durationTicks_, reader_.p, fullBuffer_.p );
			VulkanJobExecutor::Result result;
			const HRESULT hr = VulkanJobExecutionHost::run(
				request, vulkanExecutionHost_, jobServices_, result );
			outputUnits_ = result.outputUnits;
			EngineJobUiResult update;
			update.engine = invocation.plan.selected;
			update.status = static_cast<std::int32_t>( hr );
			update.mediaDuration = result.mediaDuration;
			update.outputUnits = result.outputUnits;
			update.usedVulkan = result.usedVulkan;
			update.skipReason = result.skipReason;
			update.note = result.notes;
			update.errorMessage = result.errorMessage;
			observer_.onEngineResult( update );
			return static_cast<std::int32_t>( hr );
		}

		std::int32_t runCuda( const EngineInvocation& invocation ) override
		{
			if( invocation.jobId != configuration_.jobId ||
				invocation.plan.selected != EngineKind::WhisperCppCuda )
				return E_UNEXPECTED;
			if( outputFormat_ != configuration_.outputFormat )
				return E_INVALIDARG;

				CudaExecutionHost::Request request;
				request.modelPath = configuration_.modelPath;
				request.sourcePath = configuration_.inputPath;
				request.finalOutputPath = configuration_.finalOutputPath;
				request.vadModelPath = EngineJobRuntimeProbe::bundledSileroVadPath();
			request.cudaRuntimeRoot = configuration_.cudaRuntimeRoot;
				request.cudaEngineRoot = configuration_.classicCudaEngineRoot;
				request.durationTicks = durationTicks_;
				request.originalPcm = fullBuffer_ ? fullBuffer_->getPcmMono() : nullptr;
				request.originalSampleCount = fullBuffer_ ? fullBuffer_->countSamples() : 0;
				request.audioReader = reader_.p;
				request.vadEnabled = configuration_.useVad;
				request.verifyAudio = configuration_.verifyAudio;
				request.translate = configuration_.translate;
				request.language = configuration_.language;
					request.format = EngineOutputFormatMapping::map( configuration_.outputFormat );
				request.outputFormatValue = static_cast<int>( configuration_.outputFormat );
				request.threads = configuration_.vulkanOptions.classicCudaThreads;
				request.device = configuration_.vulkanOptions.classicCudaDevice;
				request.jobId = configuration_.jobId;
				CudaExecutionHost::Services services = jobServices_.cudaExecutionServices();
					services.audioPreparation = EngineAudioPreparation::makeSileroServices();
				CudaExecutionHost::Result result;
				const CancellationToken& cancellation = jobServices_.cancellationToken();
				const HRESULT hr = classicCudaRunner_
					? classicCudaRunner_( request, cancellation, cudaExecutionSession_, services, result )
					: CudaExecutionHost::run( request, cancellation, cudaExecutionSession_, services, result );
				outputUnits_ = result.outputUnits;
			EngineJobUiResult update;
			update.engine = invocation.plan.selected;
				update.status = hr;
				update.usedCuda = result.usedCuda;
				update.outputUnits = result.outputUnits;
				update.mediaDuration = result.mediaDuration;
				update.skipReason = result.skipReason;
				update.note = result.notes;
				update.errorMessage = result.errorMessage;
			observer_.onEngineResult( update );
				return static_cast<std::int32_t>( hr );
		}

			std::int32_t runGgufCuda( const EngineInvocation& invocation ) override
			{
				if( invocation.jobId != configuration_.jobId ||
					invocation.plan.selected != EngineKind::TranscribeCppCuda )
					return E_UNEXPECTED;
				if( outputFormat_ != configuration_.outputFormat ) return E_INVALIDARG;

				TranscribeCudaExecutionHost::Request request;
				request.modelPath = configuration_.modelPath;
				request.sourcePath = configuration_.inputPath;
				request.finalOutputPath = configuration_.finalOutputPath;
				request.vadModelPath = EngineJobRuntimeProbe::bundledSileroVadPath();
			request.cudaRuntimeRoot = configuration_.cudaRuntimeRoot;
				request.cudaEngineRoot = configuration_.ggufCudaEngineRoot;
				request.durationTicks = durationTicks_;
				request.originalPcm = fullBuffer_ ? fullBuffer_->getPcmMono() : nullptr;
				request.originalSampleCount = fullBuffer_ ? fullBuffer_->countSamples() : 0;
				request.audioReader = reader_.p;
				request.vadEnabled = configuration_.useVad;
				request.verifyAudio = configuration_.verifyAudio;
				request.translate = configuration_.translate;
				request.language = configuration_.language;
					request.format = EngineOutputFormatMapping::map( configuration_.outputFormat );
				request.threads = configuration_.vulkanOptions.ggufCudaThreads;
				request.device = configuration_.vulkanOptions.ggufCudaDevice;
				request.jobId = configuration_.jobId;
				TranscribeCudaExecutionHost::Services services = jobServices_.transcribeCudaExecutionServices();
					services.audioPreparation = EngineAudioPreparation::makeSileroServices();
				TranscribeCudaExecutionHost::Result result;
				const CancellationToken& cancellation = jobServices_.cancellationToken();
				const HRESULT hr = ggufCudaRunner_
					? ggufCudaRunner_( request, cancellation, transcribeCudaExecutionSession_, services, result )
					: TranscribeCudaExecutionHost::run( request, cancellation, transcribeCudaExecutionSession_, services, result );
				outputUnits_ = result.outputUnits;
				EngineJobUiResult update;
				update.engine = invocation.plan.selected;
				update.status = hr;
				update.usedCuda = result.usedCuda;
				update.outputUnits = result.outputUnits;
				update.mediaDuration = result.mediaDuration;
				update.skipReason = result.skipReason;
				update.note = result.notes;
				update.errorMessage = result.errorMessage;
				observer_.onEngineResult( update );
				return static_cast<std::int32_t>( hr );
			}

		std::int32_t prepareBuiltinFallback() override
		{
			outputUnits_ = 0;
			reader_.Release();
			const HRESULT reopenHr = jobServices_.openAudioFile( configuration_.inputPath, reader_ );
			return static_cast<std::int32_t>( reopenHr );
		}

		std::size_t outputUnits() const noexcept override { return outputUnits_; }
	};
}
