#pragma once

// WTL-free composition and execution entry for one headless transcription job.
// This reuses the same EngineExecutionContext, TranscriptionJobComposition,
// TranscriptionJobHost, TranscriptionJobRunner and OutputTransaction as the GUI.

#include <cstdint>
#include <new>
#include <string>
#include <utility>

#include "HeadlessEngineExecutionEvents.h"
#include "TranscriptionJobComposition.h"
#include "TranscriptionJobObserver.h"
#include "TranscriptionJobHost.h"
#include "HeadlessCancellationRegistration.h"

namespace WhisperDesktop
{
	class HeadlessJobExecutionObserver final :
		public IEngineJobObserver,
		public ITranscriptionJobExecutionObserver
	{
	public:
		EnginePlan plan{};
		EngineJobUiResult engineResult{};
		bool hasPlan = false;
		bool hasEngineResult = false;
		bool prepared = false;
		bool preparationFailed = false;
		HRESULT preparationStatus = S_OK;
		bool hasExecutionResult = false;
		EngineJobExecutionHost::Result executionResult{};
		std::size_t outputUnits = 0;
		HRESULT exceptionStatus = S_OK;
		std::wstring exceptionMessage;

		void onPlanned( const EnginePlan& value ) override
		{
			plan = value;
			hasPlan = true;
		}

		void onEngineResult( const EngineJobUiResult& value ) override
		{
			engineResult = value;
			hasEngineResult = true;
		}

		void onPrepared( const EngineJobExecutionHost::Prepared& ) override { prepared = true; }
		void onPreparationFailed( HRESULT status ) override
		{
			preparationFailed = true;
			preparationStatus = status;
		}
		void onExecutionResult( const EngineJobExecutionHost::Result& value, std::size_t units ) override
		{
			executionResult = value;
			outputUnits = units;
			hasExecutionResult = true;
		}
		void onExecutionException( HRESULT status, const wchar_t* message ) override
		{
			exceptionStatus = status;
			try { exceptionMessage = message != nullptr ? message : L""; }
			catch( ... ) { exceptionMessage.clear(); }
		}
	};

	class HeadlessTranscriptionJobObserver final : public ITranscriptionJobObserver
	{
		EngineExecutionContext& executionContext_;
		TranscriptionJobComposition& composition_;
		HeadlessEngineExecutionEvents& events_;

	public:
		std::wstring finalPath;
		std::wstring stagingPath;
		std::wstring errorMessage;
		bool auditWarning = false;
		bool resourcesReleased = false;
		bool transcriptPublished = false;
		std::int32_t lastError = 0;

		HeadlessTranscriptionJobObserver(
			EngineExecutionContext& executionContext,
			TranscriptionJobComposition& composition,
			HeadlessEngineExecutionEvents& events ) noexcept
			: executionContext_( executionContext ), composition_( composition ), events_( events ) { }

		void onFinalPathSnapshot( const std::wstring& value ) override { finalPath = value; }
		void onStagingPath( const std::wstring& value ) override
		{
			stagingPath = value;
			composition_.jobServices().setAuditOutputPath( value );
		}
		void onBeginOutputFailed( std::int32_t code ) override
		{
			lastError = code;
			errorMessage = L"Could not create a unique temporary output file.";
		}
		void onPublishOutputFailed( std::int32_t code ) override
		{
			lastError = code;
			errorMessage = L"The completed transcript could not be published.";
		}
		void onAuditWarning( std::int32_t code ) override
		{
			lastError = code;
			auditWarning = true;
		}
		void onCommitBoundary() override
		{
			(void)executionContext_.beginCommit();
			composition_.clearTranscriptFile();
		}
		void onResourcesReleased( bool published, const std::wstring& path ) override
		{
			if( !path.empty() ) finalPath = path;
			transcriptPublished = published;
			resourcesReleased = true;
			composition_.releaseResources( published );
		}
		void onEvent( const JobEvent& event ) override
		{
			events_.emitJobEvent( event );
			if( event.kind == JobEventKind::Diagnostic && errorMessage.empty() &&
				event.message == "transcription produced no output cues" )
				errorMessage = L"No transcript cues were produced; no output was published.";
		}
	};

	class HeadlessTranscriptionJobExecution final : public IHeadlessCancellationTarget
	{
		JobCoordinator& coordinator_;
		const EngineExecutionConfiguration configuration_;
		const CancellationToken cancellation_;
		HeadlessEngineExecutionEvents eventSink_;
		HeadlessJobExecutionObserver executionObserver_;
		EngineExecutionContext executionContext_;
		TranscriptionJobComposition composition_;
		HeadlessTranscriptionJobObserver transactionObserver_;
		bool runStarted_ = false;

	public:
		HeadlessTranscriptionJobExecution(
			JobCoordinator& coordinator,
			EngineExecutionConfiguration configuration,
			CancellationToken cancellation,
			IVulkanModelSessionFactory& modelSessionFactory,
			Whisper::iMediaFoundation* mediaFoundation,
			TranscriptionJobComposition::LegacyServicesFactory legacyServicesFactory = {},
			TranscriptionJobExecutionServices::EngineServicesFactory engineServicesFactory = {} )
			: coordinator_( coordinator ), configuration_( std::move( configuration ) ),
			  cancellation_( std::move( cancellation ) ),
			  executionContext_( coordinator_, configuration_, cancellation_, &eventSink_ ),
			  composition_( modelSessionFactory, executionContext_, executionObserver_, executionObserver_,
				mediaFoundation, std::move( legacyServicesFactory ), std::move( engineServicesFactory ) ),
			  transactionObserver_( executionContext_, composition_, eventSink_ )
		{
		}

		HeadlessTranscriptionJobExecution( const HeadlessTranscriptionJobExecution& ) = delete;
		HeadlessTranscriptionJobExecution& operator=( const HeadlessTranscriptionJobExecution& ) = delete;

		RunnerResult run() noexcept
		{
			if( runStarted_ )
				return { RunnerStatus::Failed, static_cast<std::int32_t>( E_UNEXPECTED ), false, false };
			runStarted_ = true;
			try
			{
				const bool hasOutput = configuration_.outputFormat != EngineOutputFormat::None;
				const std::wstring finalPath = !configuration_.finalOutputPath.empty()
					? configuration_.finalOutputPath : configuration_.outputPath;
				TranscriptionJobHost host( coordinator_, configuration_.jobId, cancellation_,
					hasOutput, configuration_.replaceExistingOutput, finalPath,
					composition_.services(), transactionObserver_ );
				const RunnerResult result = host.run();
				eventSink_.emitResult( configuration_.jobId, static_cast<unsigned>( result.status ),
					result.code, result.transcriptPublished, result.auditWarning,
					transactionObserver_.finalPath, transactionObserver_.errorMessage );
				return result;
			}
			catch( const std::bad_alloc& )
			{
				coordinator_.finishJob( configuration_.jobId, JobState::Failed );
				composition_.releaseResources( false );
				return { RunnerStatus::Failed, static_cast<std::int32_t>( E_OUTOFMEMORY ), false, false };
			}
			catch( ... )
			{
				coordinator_.finishJob( configuration_.jobId, JobState::Failed );
				composition_.releaseResources( false );
				return { RunnerStatus::Failed, static_cast<std::int32_t>( E_FAIL ), false, false };
			}
		}

		bool requestCancellation() noexcept override { return executionContext_.requestCancellation(); }
		HeadlessEngineExecutionEvents& events() noexcept { return eventSink_; }
		const HeadlessJobExecutionObserver& executionResult() const noexcept { return executionObserver_; }
		const HeadlessTranscriptionJobObserver& transactionResult() const noexcept { return transactionObserver_; }
		std::shared_ptr<TranscriptionReviewHost> reviewSnapshot() noexcept { return composition_.reviewSnapshot(); }
	};
}
