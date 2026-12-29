#pragma once

// WTL-free owner for the job-scoped Vulkan context and its transcription services.
// Destruction order is deliberate: executionServices_ is destroyed before jobContext_.
// The model-session factory is borrowed only while constructing jobContext_;
// executionContext_ and both observers must outlive this composition.

#include <functional>
#include <memory>
#include <new>
#include <utility>

#include "EngineExecutionContext.h"
#include "VulkanJobContext.h"
#include "TranscriptionJobExecutionServicesFactory.h"

namespace WhisperDesktop
{
	class TranscriptionJobComposition final
	{
	public:
		using LegacyServicesFactory = std::function<std::unique_ptr<ILegacyEngineJobServices>(
			VulkanJobServices&, EngineJobExecutionHost::Prepared&, CAtlFile&)>;

	private:
		EngineExecutionContext& executionContext_;
		VulkanJobContext jobContext_;
		std::unique_ptr<TranscriptionJobExecutionServices> executionServices_;

	public:
		TranscriptionJobComposition(
			IVulkanModelSessionFactory& modelSessionFactory,
			EngineExecutionContext& executionContext,
			IEngineJobObserver& engineObserver,
			ITranscriptionJobExecutionObserver& executionObserver,
			Whisper::iMediaFoundation* mediaFoundation,
			LegacyServicesFactory legacyServicesFactory = {},
			TranscriptionJobExecutionServices::EngineServicesFactory engineServicesFactory = {} )
			: executionContext_( executionContext ),
			  jobContext_( modelSessionFactory, executionContext_.cancellationToken(), &executionContext_,
				executionContext_.configuration().jobId, executionContext_.configuration().language,
				executionContext_.configuration().translate, mediaFoundation )
		{
			TranscriptionJobExecutionServices::LegacyServicesFactory adaptedLegacyFactory;
			if( legacyServicesFactory )
			{
				adaptedLegacyFactory = [this, factory = std::move( legacyServicesFactory )](
					EngineJobExecutionHost::Prepared& prepared, CAtlFile& outputFile )
					-> std::unique_ptr<ILegacyEngineJobServices>
				{
					return factory( jobContext_.jobServices(), prepared, outputFile );
				};
			}
			executionServices_ = TranscriptionJobExecutionServicesFactory::create(
				executionContext_.configuration(), jobContext_.jobServices().cancellationToken(),
					jobContext_.executionHost(), jobContext_.cudaExecutionSession(),
					jobContext_.transcribeCudaExecutionSession(),
					jobContext_.jobServices(),
				engineObserver, executionObserver, std::move( adaptedLegacyFactory ),
				std::move( engineServicesFactory ) );
			if( !executionServices_ )
				throw std::bad_alloc();
		}

		TranscriptionJobComposition( const TranscriptionJobComposition& ) = delete;
		TranscriptionJobComposition& operator=( const TranscriptionJobComposition& ) = delete;

		ITranscriptionJobServices& services() noexcept { return *executionServices_; }
		VulkanExecutionHost& executionHost() noexcept { return jobContext_.executionHost(); }
		VulkanJobServices& jobServices() noexcept { return jobContext_.jobServices(); }
		void clearTranscriptFile() noexcept { jobContext_.clearTranscriptFile(); }
		void releaseResources( bool transcriptPublished ) noexcept { jobContext_.releaseResources( transcriptPublished ); }
		std::shared_ptr<TranscriptionReviewHost> reviewSnapshot() noexcept
		{
			return jobContext_.jobServices().reviewSnapshot();
		}
	};
}
