#pragma once
// Per-job immutable configuration and callback forwarding. JobCoordinator is
// the sole authority for cancellation and commit state.
#include "EngineExecutionEvents.h"
#include "ManagementLayer.h"
#include <atomic>
#include <cstdint>
#include <string>
#include <utility>

namespace WhisperDesktop
{
	enum class EngineOutputFormat : std::uint8_t
	{
		None,
		Text,
		TextTimestamps,
		SubRip,
		WebVtt,
		SubRipWords
	};

	// Immutable after construction. A host builds one configuration per accepted job.
	struct EngineExecutionConfiguration
	{
		std::uint64_t jobId = 0;
		std::wstring inputPath;
		std::wstring modelPath;
		std::wstring vadModelPath;
		std::wstring cudaRuntimeRoot;
		std::wstring classicCudaEngineRoot;
		std::wstring ggufCudaEngineRoot;
		std::wstring outputPath;
		std::wstring finalOutputPath;
		std::uint32_t language = 0;
		EngineChoice engineChoice = EngineChoice::Legacy;
		EngineOutputFormat outputFormat = EngineOutputFormat::SubRip;
		VulkanEngineOptions vulkanOptions;
		bool useCrispAsr = false;
		// Snapshot taken when the job starts: whether a built-in model object
		// was loaded. Explicit external-only jobs set this to false so Auto /
		// runtime fallbacks never reload a rejected model file mid-job.
		bool hasLoadedBuiltinModel = true;
		bool useVulkan = false;
		bool translate = false;
		bool useVad = false;
		bool verifyAudio = true;
		bool replaceExistingOutput = false;
	};

	// Facts that are only available once the job has opened its input and probed
	// the installed engines. All user-selected settings remain in the immutable config.
	struct EngineExecutionRuntimeFacts
	{
		bool durationKnown = false;
		std::uint64_t durationTicks = 0;
		ModelFormat modelFormat = ModelFormat::Unknown;
		bool hasClassicVulkan = false;
		bool hasClassicCuda = false;
		bool hasGgufVulkan = false;
		bool hasGgufCuda = false;
	};

	inline EngineRequest buildEngineRequest(
		const EngineExecutionConfiguration& configuration,
		const EngineExecutionRuntimeFacts& runtime ) noexcept
	{
		EngineRequest request;
		request.choice = configuration.engineChoice;
		request.useCrispAsr = configuration.useCrispAsr;
		request.useVulkan = configuration.useVulkan;
		request.hasWhisperModel = !configuration.modelPath.empty();
		request.hasLoadedBuiltinModel = configuration.hasLoadedBuiltinModel;
		request.hasOutput = configuration.outputFormat != EngineOutputFormat::None;
		request.wordTimestamps = configuration.outputFormat == EngineOutputFormat::SubRipWords;
		request.durationKnown = runtime.durationKnown;
		request.durationTicks = runtime.durationKnown ? runtime.durationTicks : 0;
		request.modelFormat = runtime.modelFormat;
		request.hasClassicVulkan = runtime.hasClassicVulkan;
		request.hasClassicCuda = runtime.hasClassicCuda;
		request.hasGgufVulkan = runtime.hasGgufVulkan;
		request.hasGgufCuda = runtime.hasGgufCuda;
		request.vulkanOptions = configuration.vulkanOptions;
		return request;
	}

	// This object does not own a second state machine. All state queries and
	// transitions are job-ID-scoped operations against the shared coordinator.
	class EngineExecutionContext final : public IEngineExecutionEvents
	{
		JobCoordinator& coordinator_;
		const EngineExecutionConfiguration configuration_;
		CancellationToken cancellation_;
		IEngineExecutionEvents* const eventSink_;

		JobSnapshot snapshot() const noexcept
		{
			return coordinator_.snapshot( configuration_.jobId );
		}

		static EngineExecutionState mapState( const JobSnapshot& current ) noexcept
		{
			if( current.id == 0 ) return EngineExecutionState::Invalid;
			if( current.state == JobState::Committing ) return EngineExecutionState::Committing;
			if( current.state == JobState::Stopped ) return EngineExecutionState::Stopping;
			if( current.state == JobState::Running || current.state == JobState::Verifying )
				return current.cancellationRequested ? EngineExecutionState::Stopping : EngineExecutionState::Running;
			if( current.state == JobState::Preparing ) return EngineExecutionState::Idle;
			return EngineExecutionState::Invalid;
		}

	public:
		explicit EngineExecutionContext( JobCoordinator& coordinator,
			EngineExecutionConfiguration configuration, CancellationToken cancellation,
			IEngineExecutionEvents* eventSink = nullptr )
			: coordinator_( coordinator ), configuration_( std::move( configuration ) ),
				cancellation_( std::move( cancellation ) ), eventSink_( eventSink ) { }

		EngineExecutionContext( const EngineExecutionContext& ) = delete;
		EngineExecutionContext& operator=( const EngineExecutionContext& ) = delete;

		const EngineExecutionConfiguration& configuration() const noexcept
		{
			return configuration_;
		}

		EngineExecutionState state() const noexcept
		{
			return mapState( snapshot() );
		}

		bool requestCancellation() noexcept
		{
			return coordinator_.requestCancel( configuration_.jobId );
		}

		bool beginCommit() noexcept
		{
			return coordinator_.beginCommit( configuration_.jobId );
		}

		bool cancellationRequested() const noexcept
		{
			return snapshot().cancellationRequested;
		}

		bool mayPublishOutput() const noexcept
		{
			const JobSnapshot current = snapshot();
			return current.id != 0 && current.state == JobState::Committing &&
				!current.cancellationRequested;
		}

		const std::atomic<bool>& cancellationFlag() const noexcept
		{
			static const std::atomic<bool> noCancellation{ false };
			const auto* flag = cancellation_.nativeFlag();
			return flag != nullptr ? *flag : noCancellation;
		}

		CancellationToken cancellationToken() const noexcept { return cancellation_; }

		std::int32_t onNewSegments( Whisper::iContext* context, std::uint32_t count ) noexcept override
		{
			const auto decision = engineCallbackDecision( state() );
			if( decision == EngineCallbackDecision::Stop ) return 1;
			if( decision != EngineCallbackDecision::Allow ) return -1;
			return eventSink_ ? eventSink_->onNewSegments( context, count ) : -1;
		}

		std::int32_t onProgress( double fraction ) noexcept override
		{
			const auto decision = engineCallbackDecision( state() );
			if( decision == EngineCallbackDecision::Stop ) return 1;
			if( decision != EngineCallbackDecision::Allow ) return -1;
			return eventSink_ ? eventSink_->onProgress( fraction ) : -1;
		}

		void onStage( EngineExecutionStage stage, std::uint64_t jobId ) noexcept override
		{
			if( eventSink_ != nullptr ) eventSink_->onStage( stage, jobId );
		}

		EngineExecutionState executionState() const noexcept override { return state(); }
	};
}
