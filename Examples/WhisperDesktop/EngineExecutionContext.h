#pragma once
// Per-job execution configuration and lifecycle state shared by GUI and non-GUI hosts.
// This contract intentionally contains no WTL, HWND, CString, AppState, or dialog types.
#include "EngineExecutionEvents.h"
#include <atomic>
#include <cstdint>
#include <string>
#include <utility>

namespace WhisperDesktop
{
	enum class EngineExecutionBackend : std::uint8_t
	{
		BuiltinWhisper,
		WhisperCppVulkan,
		TranscribeCppVulkan
	};

	enum class EngineOutputFormat : std::uint8_t
	{
		None,
		Text,
		TextTimestamps,
		SubRip,
		WebVtt,
		SubRipWords
	};

	// Immutable after construction. A host builds one configuration per accepted job;
	// mutable progress/cancellation data lives separately in EngineExecutionContext.
	struct EngineExecutionConfiguration
	{
		std::uint64_t jobId = 0;
		std::wstring inputPath;
		std::wstring modelPath;
		std::wstring vadModelPath;
		std::wstring outputPath;
		std::wstring finalOutputPath;
		std::uint32_t language = 0;
		EngineExecutionBackend backend = EngineExecutionBackend::BuiltinWhisper;
		EngineOutputFormat outputFormat = EngineOutputFormat::SubRip;
		bool translate = false;
		bool useVad = false;
		bool verifyAudio = true;
		bool replaceExistingOutput = false;
	};

	// Owns the execution state used by engine callbacks. Cancellation and commit race
	// through one atomic state transition: exactly one of Stopping or Committing wins.
	class EngineExecutionContext final : public IEngineExecutionEvents
	{
		const EngineExecutionConfiguration configuration_;
		std::atomic<EngineExecutionState> state_{ EngineExecutionState::Idle };
		std::atomic<bool> cancellationRequested_{ false };
		IEngineExecutionEvents* const eventSink_;

	public:
		explicit EngineExecutionContext( EngineExecutionConfiguration configuration, IEngineExecutionEvents* eventSink = nullptr )
			: configuration_( std::move( configuration ) ), eventSink_( eventSink ) { }

		EngineExecutionContext( const EngineExecutionContext& ) = delete;
		EngineExecutionContext& operator=( const EngineExecutionContext& ) = delete;

		const EngineExecutionConfiguration& configuration() const noexcept
		{
			return configuration_;
		}

		EngineExecutionState state() const noexcept
		{
			return state_.load( std::memory_order_acquire );
		}

		bool start() noexcept
		{
			auto expected = EngineExecutionState::Idle;
			return state_.compare_exchange_strong( expected, EngineExecutionState::Running,
				std::memory_order_acq_rel, std::memory_order_acquire );
		}

		bool requestCancellation() noexcept
		{
			auto current = state_.load( std::memory_order_acquire );
			for( ;; )
			{
				if( current == EngineExecutionState::Stopping )
					return true;
				if( current != EngineExecutionState::Running )
					return false;
				if( state_.compare_exchange_weak( current, EngineExecutionState::Stopping,
					std::memory_order_acq_rel, std::memory_order_acquire ) )
				{
					cancellationRequested_.store( true, std::memory_order_release );
					return true;
				}
			}
		}

		bool beginCommit() noexcept
		{
			auto expected = EngineExecutionState::Running;
			return state_.compare_exchange_strong( expected, EngineExecutionState::Committing,
				std::memory_order_acq_rel, std::memory_order_acquire );
		}

		bool cancellationRequested() const noexcept
		{
			return cancellationRequested_.load( std::memory_order_acquire );
		}

		bool mayPublishOutput() const noexcept
		{
			return state() == EngineExecutionState::Committing && !cancellationRequested();
		}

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

		EngineExecutionState executionState() const noexcept override { return state(); }
	};
}
