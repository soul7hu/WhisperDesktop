#pragma once
// WTL-free owner for the model session, external execution hosts and per-job services.
#include "VulkanExecutionHost.h"
#include "VulkanJobServices.h"
#include "TranscribeCudaExecutionHost.h"
#include <memory>
#include <stdexcept>
#include <utility>

namespace WhisperDesktop
{
	class IVulkanModelSessionFactory
	{
	public:
		virtual std::unique_ptr<IVulkanModelSession> create() = 0;

	protected:
		virtual ~IVulkanModelSessionFactory() = default;
	};

	// Owns the model session before the services that borrow it. Member order is
	// intentional: jobServices_ is destroyed before modelSession_.
	class VulkanJobContext final
	{
		std::unique_ptr<IVulkanModelSession> modelSession_;
		VulkanExecutionHost executionHost_;
		std::unique_ptr<VulkanJobServices> jobServices_;
		CudaExecutionHost::Session cudaExecutionSession_;
		TranscribeCudaExecutionHost::Session transcribeCudaExecutionSession_;
		bool resourcesReleased_ = false;

	public:
		VulkanJobContext(
			IVulkanModelSessionFactory& modelSessionFactory,
			CancellationToken cancellation,
			IEngineExecutionEvents* events,
			std::uint64_t jobId,
			std::uint32_t language,
			bool translate,
			Whisper::iMediaFoundation* mediaFoundation )
			: modelSession_( modelSessionFactory.create() )
		{
			if( !modelSession_ )
				throw std::runtime_error( "The Vulkan model-session factory returned no session." );

			jobServices_.reset( new VulkanJobServices(
				*modelSession_, std::move( cancellation ), events, jobId, language, translate ) );
			jobServices_->setMediaFoundation( mediaFoundation );
		}

		VulkanJobContext( const VulkanJobContext& ) = delete;
		VulkanJobContext& operator=( const VulkanJobContext& ) = delete;

		void clearTranscriptFile() noexcept
		{
			if( jobServices_ ) jobServices_->clearTranscriptFile();
		}

		void releaseResources( bool transcriptPublished ) noexcept
		{
			if( resourcesReleased_ ) return;
			resourcesReleased_ = true;
			clearTranscriptFile();
				cudaExecutionSession_.releaseResources( transcriptPublished );
				transcribeCudaExecutionSession_.releaseResources( transcriptPublished );
			executionHost_.releaseResources( transcriptPublished );
		}

		~VulkanJobContext() { releaseResources( false ); }

		VulkanExecutionHost& executionHost() noexcept { return executionHost_; }
			CudaExecutionHost::Session& cudaExecutionSession() noexcept { return cudaExecutionSession_; }
			TranscribeCudaExecutionHost::Session& transcribeCudaExecutionSession() noexcept { return transcribeCudaExecutionSession_; }
		VulkanJobServices& jobServices() noexcept { return *jobServices_; }
	};
}
