#pragma once
// WTL-free synchronous owner for one transcription output transaction and runner lifecycle.
#include "OutputTransaction.h"
#include "TranscriptionJobRunner.h"
#include <cstdint>
#include <string>
#include <utility>

namespace WhisperDesktop
{
	class ITranscriptionJobServices
	{
	public:
		virtual std::int32_t execute( CAtlFile& outputFile ) = 0;
		virtual std::size_t outputUnits() = 0;
		virtual void onFinalPathSnapshot( const std::wstring& finalPath ) = 0;
		virtual void onStagingPath( const std::wstring& stagingPath ) = 0;
		virtual void onBeginOutputFailed( std::int32_t code ) = 0;
		virtual void onPublishOutputFailed( std::int32_t code ) = 0;
		virtual void onAuditWarning( std::int32_t code ) = 0;
		virtual void onCommitBoundary() = 0;
		virtual void onResourcesReleased( bool transcriptPublished, const std::wstring& finalPath ) = 0;
		virtual void onEvent( const JobEvent& event ) = 0;

	protected:
		virtual ~ITranscriptionJobServices() = default;
	};

	// Single-use synchronous host. It owns the transaction and no-output file;
	// services are borrowed only while run() is executing.
	class TranscriptionJobHost final
	{
		JobCoordinator& coordinator_;
		std::uint64_t jobId_;
		CancellationToken cancellation_;
		bool hasOutput_;
		bool replaceExisting_;
		std::wstring finalPath_;
		ITranscriptionJobServices& services_;
		OutputTransaction transaction_;
		CAtlFile unusedOutput_;
		bool runStarted_ = false;
		bool resourcesReleased_ = false;

		void releaseResourcesOnce( bool transcriptPublished ) noexcept
		{
			if( resourcesReleased_ )
				return;
			resourcesReleased_ = true;
			try { services_.onResourcesReleased( transcriptPublished, finalPath_ ); }
			catch( ... ) { }
		}

	public:
		TranscriptionJobHost(
			JobCoordinator& coordinator,
			std::uint64_t jobId,
			CancellationToken cancellation,
			bool hasOutput,
			bool replaceExisting,
			std::wstring finalPath,
			ITranscriptionJobServices& services )
			: coordinator_( coordinator ), jobId_( jobId ), cancellation_( std::move( cancellation ) ),
			  hasOutput_( hasOutput ), replaceExisting_( replaceExisting ),
			  finalPath_( std::move( finalPath ) ), services_( services )
		{
		}

		TranscriptionJobHost( const TranscriptionJobHost& ) = delete;
		TranscriptionJobHost& operator=( const TranscriptionJobHost& ) = delete;

		RunnerResult run() noexcept
		{
			if( runStarted_ )
				return { RunnerStatus::Failed, static_cast<std::int32_t>( E_UNEXPECTED ), false, false };
			runStarted_ = true;
			if( jobId_ == 0 )
			{
				releaseResourcesOnce( false );
				return { RunnerStatus::Failed, static_cast<std::int32_t>( E_INVALIDARG ), false, false };
			}

			try
			{
				// Snapshot before Runner checks cancellation: beginOutput is skipped
				// for a pre-cancelled job, but releaseResources must still restore
				// the original destination rather than an empty staging-path variable.
				if( hasOutput_ )
					services_.onFinalPathSnapshot( finalPath_ );

				RunnerServices runnerServices;
				runnerServices.beginOutput = [this]() -> std::int32_t
				{
					if( !hasOutput_ )
						return static_cast<std::int32_t>( E_UNEXPECTED );
					const HRESULT hr = transaction_.begin( finalPath_ );
					if( SUCCEEDED( hr ) )
						services_.onStagingPath( transaction_.stagingPath() );
					else
						services_.onBeginOutputFailed( static_cast<std::int32_t>( hr ) );
					return static_cast<std::int32_t>( hr );
				};
				runnerServices.execute = [this]() -> std::int32_t
				{
					CAtlFile& outputFile = hasOutput_ ? transaction_.file() : unusedOutput_;
					return services_.execute( outputFile );
				};
				runnerServices.outputUnits = [this]()
				{
					return services_.outputUnits();
				};
				runnerServices.publishOutput = [this]( bool replaceExisting ) -> std::int32_t
				{
					const HRESULT hr = transaction_.publishTranscript( replaceExisting );
					if( FAILED( hr ) )
						services_.onPublishOutputFailed( static_cast<std::int32_t>( hr ) );
					return static_cast<std::int32_t>( hr );
				};
				runnerServices.publishAudit = [this]() -> std::int32_t
				{
					const HRESULT hr = transaction_.publishAuditReport();
					if( FAILED( hr ) )
						services_.onAuditWarning( static_cast<std::int32_t>( hr ) );
					return static_cast<std::int32_t>( hr );
				};
				runnerServices.onCommitBoundary = [this]()
				{
					services_.onCommitBoundary();
				};
				runnerServices.releaseResources = [this]( bool transcriptPublished )
				{
					releaseResourcesOnce( transcriptPublished );
				};
				runnerServices.onEvent = [this]( const JobEvent& event )
				{
					services_.onEvent( event );
				};

				const RunnerResult result = TranscriptionJobRunner::run(
					coordinator_, jobId_, cancellation_, hasOutput_, replaceExisting_, runnerServices );
				if( !resourcesReleased_ )
					releaseResourcesOnce( result.transcriptPublished );
				return result;
			}
			catch( ... )
			{
				coordinator_.finishJob( jobId_, JobState::Failed );
				releaseResourcesOnce( false );
				return { RunnerStatus::Failed, static_cast<std::int32_t>( E_FAIL ), false, false };
			}
		}
	};
}
