#pragma once
// WTL-free orchestration for a single transcription job. Platform-specific
// engine execution and output transactions are supplied by the host.
#include "ManagementLayer.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

namespace WhisperDesktop
{
	enum class RunnerStatus : std::uint8_t { Completed, Stopped, Failed };

	struct RunnerResult
	{
		RunnerStatus status = RunnerStatus::Failed;
		std::int32_t code = static_cast<std::int32_t>( 0x80004005u );
		bool transcriptPublished = false;
		bool auditWarning = false;
	};

	struct RunnerServices
	{
		std::function<std::int32_t()> beginOutput;
		std::function<std::int32_t()> execute;
		std::function<std::size_t()> outputUnits;
		std::function<std::int32_t( bool replaceExisting )> publishOutput;
		std::function<std::int32_t()> publishAudit;
		std::function<void()> onCommitBoundary;
		std::function<void( bool transcriptPublished )> releaseResources;
		std::function<void( const JobEvent& )> onEvent;
	};

	class TranscriptionJobRunner final
	{
		static constexpr std::int32_t ok = 0;
		static constexpr std::int32_t fail = static_cast<std::int32_t>( 0x80004005u );
		static constexpr std::int32_t abort = static_cast<std::int32_t>( 0x80004004u );
		static constexpr std::int32_t notImplemented = static_cast<std::int32_t>( 0x80004001u );
		static constexpr std::int32_t noData = static_cast<std::int32_t>( 0x800700E8u );

		static void emit( const RunnerServices& services, std::uint64_t id,
			JobState state, JobEventKind kind, const char* message ) noexcept
		{
			if( !services.onEvent ) return;
			try
			{
				JobEvent event;
				event.jobId = id;
				event.kind = kind;
				event.state = state;
				if( message != nullptr ) event.message = message;
				services.onEvent( event );
			}
			catch( ... ) { }
		}

		static void release( const RunnerServices& services, bool published ) noexcept
		{
			if( services.releaseResources )
				try { services.releaseResources( published ); }
				catch( ... ) { }
		}

	public:
		// The caller starts the JobCoordinator entry before dispatch. This method
		// owns the rest of the lifecycle, including the serialized commit boundary.
		static RunnerResult run( JobCoordinator& coordinator, std::uint64_t jobId,
			const CancellationToken& cancellation, bool hasOutput, bool replaceExisting,
			const RunnerServices& services ) noexcept
		{
			bool resourcesReleased = false;
			const auto complete = [&]( RunnerStatus status, std::int32_t code,
				bool published, bool auditWarning ) noexcept -> RunnerResult
			{
				const JobState terminal = status == RunnerStatus::Completed ? JobState::Completed :
					( status == RunnerStatus::Stopped ? JobState::Stopped : JobState::Failed );
				coordinator.finishJob( jobId, terminal );
				emit( services, jobId, terminal, JobEventKind::StateChanged,
					status == RunnerStatus::Completed ? "completed" :
					( status == RunnerStatus::Stopped ? "stopped" : "failed" ) );
				if( !resourcesReleased )
				{
					release( services, published );
					resourcesReleased = true;
				}
				return { status, code, published, auditWarning };
			};

			if( jobId == 0 )
				return { RunnerStatus::Failed, abort, false, false };
			if( cancellation.requested() )
				return complete( RunnerStatus::Stopped, ok, false, false );

			std::int32_t code = ok;
			try
			{
				if( hasOutput )
				{
					if( !services.beginOutput ) code = notImplemented;
					else code = services.beginOutput();
				}
				if( code >= 0 )
				{
					if( !services.execute ) code = notImplemented;
					else code = services.execute();
				}
			}
			catch( ... ) { code = fail; }

			// A cancellation accepted before beginCommit always wins and leaves
			// the destination untouched, even if execution returned successfully.
			if( cancellation.requested() )
				return complete( RunnerStatus::Stopped, ok, false, false );
			if( code < 0 )
			{
				emit( services, jobId, JobState::Failed, JobEventKind::Diagnostic,
					"transcription execution failed" );
				return complete( RunnerStatus::Failed, code, false, false );
			}

			if( !coordinator.beginCommit( jobId ) )
			{
				if( cancellation.requested() )
					return complete( RunnerStatus::Stopped, ok, false, false );
				return complete( RunnerStatus::Failed, abort, false, false );
			}
			emit( services, jobId, JobState::Committing, JobEventKind::StateChanged, "committing" );
			try
			{
				if( services.onCommitBoundary ) services.onCommitBoundary();
			}
			catch( ... ) { return complete( RunnerStatus::Failed, fail, false, false ); }

			if( !hasOutput )
				return complete( RunnerStatus::Completed, ok, false, false );

			std::size_t units = 0;
			try { if( services.outputUnits ) units = services.outputUnits(); }
			catch( ... ) { return complete( RunnerStatus::Failed, fail, false, false ); }
			if( units == 0 )
			{
				emit( services, jobId, JobState::Failed, JobEventKind::Diagnostic,
					"transcription produced no output cues" );
				return complete( RunnerStatus::Failed, noData, false, false );
			}

			try
			{
				if( !services.publishOutput ) code = notImplemented;
				else code = services.publishOutput( replaceExisting );
			}
			catch( ... ) { code = fail; }
			if( code < 0 )
			{
				emit( services, jobId, JobState::Failed, JobEventKind::Diagnostic,
					"transactional output publication failed" );
				return complete( RunnerStatus::Failed, code, false, false );
			}

			bool auditWarning = false;
			if( services.publishAudit )
			{
				try { auditWarning = services.publishAudit() < 0; }
				catch( ... ) { auditWarning = true; }
			}
			if( auditWarning )
				emit( services, jobId, JobState::Completed, JobEventKind::Diagnostic,
					"transcript published but audit report publication failed" );
			return complete( RunnerStatus::Completed, ok, true, auditWarning );
		}
	};
}
