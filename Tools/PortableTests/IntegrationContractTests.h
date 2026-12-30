#pragma once
// Cross-engine job/output composition contract. This deliberately uses the real
// planner, engine host, coordinator and job runner with injected execution results.
// It validates lifecycle composition, not inference, Windows files or GPU behavior.
#include "../../Examples/WhisperDesktop/EngineJobHost.h"
#include "../../Examples/WhisperDesktop/TranscriptionJobRunner.h"
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <new>
#include <string>
#include <utility>
#ifdef _WIN32
#include <winerror.h>
#else
constexpr std::int32_t E_NOTIMPL = -2147467263;
constexpr std::int32_t E_ABORT = -2147467259;
constexpr std::int32_t E_UNEXPECTED = -2147418113;
constexpr std::int32_t E_ACCESSDENIED = -2147024891;
constexpr std::int32_t E_INVALIDARG = -2147024809;
constexpr std::int32_t E_FAIL = -2147467259;
#endif

namespace WhisperDesktop
{
	enum class IntegrationOutcome
	{
		Succeeded,
		NonzeroExit,
		MalformedOutput,
		EmptyOutput,
		Cancelled,
		Unsupported
	};

	struct IntegrationEngineContract
	{
		EngineKind kind;
		EngineChoice choice;
		bool vulkanRoute;
		bool cudaRoute;
	};

	// The three bundled engines plus their two explicit external CUDA execution
	// variants. CrispASR is not part of this product matrix.
	inline constexpr IntegrationEngineContract integrationEngineContracts[] = {
		{ EngineKind::BuiltinWhisper, EngineChoice::BuiltinWhisper, false, false },
		{ EngineKind::WhisperCppVulkan, EngineChoice::WhisperCppVulkan, true, false },
		{ EngineKind::TranscribeCppVulkan, EngineChoice::TranscribeCppVulkan, true, false },
		{ EngineKind::WhisperCppCuda, EngineChoice::WhisperCppCuda, false, true },
		{ EngineKind::TranscribeCppCuda, EngineChoice::TranscribeCppCuda, false, true }
	};

	class IntegrationExecutionEvents final : public IEngineExecutionEvents
	{
	public:
		std::size_t segments = 0;
		std::size_t progressNotifications = 0;
		std::uint32_t lastSegments = 0;
		double lastProgress = 0.0;
		EngineExecutionState state = EngineExecutionState::Running;
		EngineExecutionStage stage = EngineExecutionStage::Starting;
		std::uint64_t stageJobId = 0;

		std::int32_t onNewSegments( Whisper::iContext*, std::uint32_t count ) noexcept override
		{
			if( engineCallbackDecision( state ) != EngineCallbackDecision::Allow ) return 1;
			++const_cast<std::size_t&>( segments ); const_cast<std::uint32_t&>( lastSegments ) = count; return 0;
		}
		std::int32_t onProgress( double value ) noexcept override
		{
			if( engineCallbackDecision( state ) != EngineCallbackDecision::Allow ) return 1;
			++const_cast<std::size_t&>( progressNotifications ); const_cast<double&>( lastProgress ) = value; return 0;
		}
		EngineExecutionState executionState() const noexcept override { return state; }
		void onStage( EngineExecutionStage value, std::uint64_t jobId ) noexcept
		{
			if( engineCallbackDecision( state ) != EngineCallbackDecision::Allow ) return;
			const_cast<EngineExecutionStage&>( stage ) = value; const_cast<std::uint64_t&>( stageJobId ) = jobId;
		}
	};

	class IntegrationEngineServices final : public IEngineJobServices
	{
	public:
		struct Call
		{
			EngineKind selected;
			std::uint64_t jobId;
			bool cancellationRequested;
			bool audioReady;
			bool progressTicks;
		};

		struct Events final : public IEngineJobObserver
		{
			EnginePlan plan{};
			EngineJobUiResult result{};
			std::size_t plannedCalls = 0;
			std::size_t resultCalls = 0;
			void onPlanned( const EnginePlan& value ) override { plan = value; ++plannedCalls; }
			void onEngineResult( const EngineJobUiResult& value ) override { result = value; ++resultCalls; }
		};

		const IntegrationEngineContract contract;
		IntegrationOutcome outcome;
		std::size_t reportedUnits = 3;
		CancellationToken* cancellation;
		IEngineExecutionEvents* events;
		Events observer;
		Call builtin{}, vulkan{}, cuda{}, ggufCuda{};
		Call lastCall{};
		std::size_t calls = 0;
		std::size_t fallbackCalls = 0;
		std::size_t outputUnitQueries = 0;
		IntegrationExecutionEvents* eventSink;
		std::string failureDiagnostic;

		IntegrationEngineServices( const IntegrationEngineContract& value, IntegrationOutcome result,
			CancellationToken& token, IEngineExecutionEvents& sink ) noexcept
			: contract( value ), outcome( result ), cancellation( &token ), events( &sink ),
			eventSink( dynamic_cast<IntegrationExecutionEvents*>( &sink ) ) { }

	private:
		Call record( const EngineInvocation& invocation ) noexcept
		{
			const Call value{ invocation.plan.selected, invocation.jobId, cancellation->requested(),
				invocation.cancellation.nativeFlag() != nullptr, eventSink != nullptr };
			lastCall = value; ++calls;
			if( eventSink != nullptr )
			{
				eventSink->state = EngineExecutionState::Running;
				eventSink->onStage( EngineExecutionStage::RunningEngine, invocation.jobId );
				eventSink->onNewSegments( nullptr, 2 );
				eventSink->onProgress( 0.25 );
			}
			return value;
		}
		std::int32_t run( const EngineInvocation& invocation ) noexcept
		{
			if( invocation.plan.selected != contract.kind ) return E_NOTIMPL;
const Call call = record( invocation );
			if( contract.kind == EngineKind::BuiltinWhisper ) builtin = call;
			else if( contract.kind == EngineKind::WhisperCppVulkan || contract.kind == EngineKind::TranscribeCppVulkan ) vulkan = call;
			else if( contract.kind == EngineKind::WhisperCppCuda ) cuda = call;
			else ggufCuda = call;

			if( outcome == IntegrationOutcome::Cancelled )
			{
				cancellation->request();
				eventSink->state = EngineExecutionState::Stopping;
				// Simulate engine callbacks after its cancellation request is
				// observed: the shared execution gate must reject new work.
				const_cast<IntegrationExecutionEvents&>( *eventSink ).onNewSegments( nullptr, 9 );
				const_cast<IntegrationExecutionEvents&>( *eventSink ).onProgress( 0.9 );
				return 0;
			}
			if( outcome == IntegrationOutcome::NonzeroExit )
			{
				failureDiagnostic = "injected engine process failure";
				return static_cast<std::int32_t>( E_ABORT );
			}
			if( outcome == IntegrationOutcome::MalformedOutput || outcome == IntegrationOutcome::EmptyOutput )
			{
				failureDiagnostic = "injected unusable engine output";
				return static_cast<std::int32_t>( E_UNEXPECTED );
			}
			if( outcome == IntegrationOutcome::Unsupported ) return 1;
			eventSink->onProgress( 0.75 );
			return 0;
		}

	public:
		std::int32_t runBuiltinWhisper( const EngineInvocation& invocation ) override { return run( invocation ); }
		std::int32_t runVulkan( const EngineInvocation& invocation ) override { return run( invocation ); }
		std::int32_t runCuda( const EngineInvocation& invocation ) override { return run( invocation ); }
		std::int32_t runGgufCuda( const EngineInvocation& invocation ) override { return run( invocation ); }
		std::int32_t prepareBuiltinFallback() override { ++fallbackCalls; return 0; }
		std::size_t outputUnits() const noexcept override
		{
			++const_cast<std::size_t&>( outputUnitQueries );
			return outcome == IntegrationOutcome::Succeeded ? reportedUnits : 0;
		}
	};

	struct IntegrationOutputResult
	{
		RunnerResult runner{};
		EngineJobResult engine{};
		IntegrationEngineServices::Events engineObserver;
		IntegrationExecutionEvents events;
		JobCoordinator* coordinator = nullptr;
		std::uint64_t jobId = 0;
		std::unique_ptr<EngineExecutionContext> context;
		std::size_t beginCalls = 0;
		std::size_t executeCalls = 0;
		std::size_t outputQueries = 0;
		std::size_t publishCalls = 0;
		std::size_t auditCalls = 0;
		std::size_t commitCalls = 0;
		std::size_t releaseCalls = 0;
		bool replaceRequested = false;
		bool releasedAsPublished = false;
		bool releaseBeforeReturn = false;
		std::int32_t auditCode = 0;
		JobState state = JobState::Running;
		JobEventKind lastEvent = JobEventKind::StateChanged;

		IntegrationOutputResult( JobCoordinator& coordinatorValue, std::uint64_t id,
			CancellationToken token, EngineExecutionConfiguration configuration )
			: coordinator( &coordinatorValue ), jobId( id ),
			context( std::make_unique<EngineExecutionContext>( coordinatorValue, std::move( configuration ), token ) ) { }
	};

	// All five execution variants use the existing EngineJobHost, not five copies
	// of job orchestration. Output is injected only after the shared commit gate.
	inline IntegrationOutputResult runIntegrationJob(
		JobCoordinator& coordinator, std::uint64_t id, CancellationToken cancellation,
		EngineExecutionConfiguration configuration, const IntegrationEngineContract& contract,
		const EngineExecutionRuntimeFacts& runtime, IntegrationOutcome outcome,
		bool replaceOutput, std::int32_t publicationCode, std::int32_t auditCode )
	{
		IntegrationOutputResult result( coordinator, id, cancellation, std::move( configuration ) );
		result.auditCode = auditCode;
		IntegrationEngineServices engine( contract, outcome, cancellation, result.events );
		RunnerServices services;
		services.beginOutput = [&] { ++result.beginCalls; return 0; };
		services.execute = [&]
		{
			++result.executeCalls;
			const auto engineResult = EngineJobHost::run(
				result.context->configuration(), runtime, cancellation, true, engine, engine.observer );
			result.engine = engineResult;
			engine.observer.result = EngineJobUiResult{
				result.engine.execution.engine.engine,
				static_cast<std::int32_t>( result.engine.execution.engine.status ), 0,
				result.engine.outputUnits, false, false, contract.vulkanRoute, contract.cudaRoute,
				{}, {}, {} };
			result.engineObserver = engine.observer;
			return engineResult.code;
		};
		services.outputUnits = [&] { ++result.outputQueries; return result.engine.outputUnits; };
		services.publishOutput = [&]( bool replace )
		{
			// The engine host is a borrowed service inside this commit boundary;
			// its execution context must not be closed independently by the host.
			if( !result.context->mayPublishOutput() || replace != replaceOutput ) return E_UNEXPECTED;
			++result.publishCalls; result.replaceRequested = replace; return publicationCode;
		};
		services.publishAudit = [&]
		{
			if( !result.context->mayPublishOutput() || result.publishCalls != 1 || publicationCode < 0 )
				return E_UNEXPECTED;
			++result.auditCalls; return result.auditCode;
		};
		services.onCommitBoundary = [&]
		{
			if( !result.context->beginCommit() ) throw std::bad_alloc();
			++result.commitCalls;
		};
		services.releaseResources = [&]( bool published )
		{
			++result.releaseCalls; result.releasedAsPublished = published;
			// Mirror the release boundary: retain the borrowed context until
			// this callback returns; completion is finalized by the runner.
			result.context->onProgress( 1.0 );
		};
		services.onEvent = [&]( const JobEvent& event )
		{
			if( event.kind == JobEventKind::Diagnostic || event.kind == JobEventKind::Progress ) result.lastEvent = event.kind;
		if( isTerminal( event.state ) ) result.state = event.state;
		};
		const auto runnerResult = TranscriptionJobRunner::run( coordinator, id, cancellation, true, replaceOutput, services );
		result.runner.status = runnerResult.status;
		result.runner.code = runnerResult.code;
		result.runner.transcriptPublished = runnerResult.transcriptPublished;
		result.runner.auditWarning = runnerResult.auditWarning;
		result.releaseBeforeReturn = result.releaseCalls == 1;
		// Capture callback observations before release destroys the borrowed
		// context. This result owns an independent copy for post-run checks.
		if( !isTerminal( result.state ) )
		{
			const auto terminal = result.coordinator->snapshot( result.jobId );
			result.state = terminal.id == result.jobId ? terminal.state :
				( result.runner.status == RunnerStatus::Completed ? JobState::Completed :
				( result.runner.status == RunnerStatus::Stopped ? JobState::Stopped : JobState::Failed ) );
		}
		return result;
	}
}
