#include "IntegrationContractTests.h"
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <thread>


using namespace WhisperDesktop;
static int failures = 0;
#define CHECK(x) do { if(!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while(0)

static void testEngineIntegrationMatrix()
{
	for( const auto& contract : integrationEngineContracts )
	{
		EngineExecutionConfiguration configuration;
		configuration.engineChoice = contract.choice;
		configuration.useVulkan = contract.vulkanRoute;
		configuration.outputFormat = EngineOutputFormat::SubRip;
		configuration.inputPath = L"local-input.wav";
		configuration.modelPath = L"local-model.bin";
		EngineExecutionRuntimeFacts runtime;
		runtime.durationKnown = true;
		runtime.durationTicks = 600'000'000;
		runtime.modelFormat = contract.kind == EngineKind::TranscribeCppVulkan ||
			contract.kind == EngineKind::TranscribeCppCuda ? ModelFormat::Gguf : ModelFormat::ClassicGgml;
		runtime.hasClassicVulkan = contract.kind == EngineKind::WhisperCppVulkan;
		runtime.hasGgufVulkan = contract.kind == EngineKind::TranscribeCppVulkan;
		runtime.hasClassicCuda = contract.kind == EngineKind::WhisperCppCuda || contract.kind == EngineKind::TranscribeCppCuda;
		runtime.hasGgufCuda = contract.kind == EngineKind::TranscribeCppCuda;
		if( contract.kind == EngineKind::BuiltinWhisper ) runtime.modelFormat = ModelFormat::Unknown;

		JobCoordinator coordinator;
		const JobHandle job = coordinator.beginJob();
		CHECK( job && coordinator.transition( job.id, JobState::Running ) );
		configuration.jobId = job.id;
		auto result = runIntegrationJob( coordinator, job.id, job.cancellation,
			configuration, contract, runtime, IntegrationOutcome::Succeeded, false, 0, 0 );
		CHECK( result.beginCalls == 1 && result.executeCalls == 1 );
		CHECK( result.engine.execution.disposition == EngineExecutionDisposition::Dispatched );
		CHECK( result.engineObserver.plan.selected == contract.kind );
		CHECK( result.engineObserver.result.engine == contract.kind );
		CHECK( result.engineObserver.result.usedVulkan == contract.vulkanRoute );
		CHECK( result.engineObserver.result.usedCuda == contract.cudaRoute );
		CHECK( !result.engine.execution.runtimeBuiltinFallback );
		CHECK( result.runner.status == RunnerStatus::Completed && result.runner.code == 0 );
		CHECK( result.runner.transcriptPublished && !result.runner.auditWarning );
		CHECK( result.publishCalls == 1 && result.auditCalls == 1 && result.releaseCalls == 1 );
		CHECK( result.engine.execution.disposition == EngineExecutionDisposition::Dispatched );
		CHECK( result.engineObserver.plan.selected == contract.kind );
		CHECK( result.engineObserver.result.engine == contract.kind );
		CHECK( result.engineObserver.result.usedVulkan == contract.vulkanRoute );
		CHECK( result.engineObserver.result.usedCuda == contract.cudaRoute );
		CHECK( !result.engine.execution.runtimeBuiltinFallback );
		CHECK( result.runner.status == RunnerStatus::Completed && result.runner.code == 0 );
		CHECK( result.runner.transcriptPublished && !result.runner.auditWarning );
		CHECK( result.beginCalls == 1 && result.executeCalls == 1 && result.outputQueries == 1 );
		CHECK( result.publishCalls == 1 && result.auditCalls == 1 && result.commitCalls == 1 );
		CHECK( result.releaseCalls == 1 && result.releaseBeforeReturn && result.releasedAsPublished );
		CHECK( !result.replaceRequested && result.state == JobState::Completed );
		CHECK( result.events.segments == 1 && result.events.lastSegments == 2 );
		CHECK( result.events.progressNotifications == 2 && result.events.lastProgress == 0.75 );
		CHECK( result.events.stageJobId == job.id );

		// Malformed or empty engine output never becomes a published transcript.
		for( const IntegrationOutcome outcome : { IntegrationOutcome::MalformedOutput,
			IntegrationOutcome::EmptyOutput } )
		{
			JobCoordinator badCoordinator;
			const JobHandle badJob = badCoordinator.beginJob();
			CHECK( badJob && badCoordinator.transition( badJob.id, JobState::Running ) );
			configuration.jobId = badJob.id;
			auto bad = runIntegrationJob( badCoordinator, badJob.id, badJob.cancellation,
				configuration, contract, runtime, outcome, false, 0, 0 );
			CHECK( bad.runner.status == RunnerStatus::Failed && bad.runner.code < 0 );
			CHECK( !bad.runner.transcriptPublished && bad.state == JobState::Failed );
			CHECK( bad.executeCalls == 1 && bad.publishCalls == 0 && bad.auditCalls == 0 );
			CHECK( bad.releaseCalls == 1 && !bad.releasedAsPublished );
		}

		// A nonzero engine exit bypasses commit and output-unit queries entirely.
		JobCoordinator failedCoordinator;
		const JobHandle failedJob = failedCoordinator.beginJob();
		CHECK( failedJob && failedCoordinator.transition( failedJob.id, JobState::Running ) );
		configuration.jobId = failedJob.id;
		auto failed = runIntegrationJob( failedCoordinator, failedJob.id, failedJob.cancellation,
			configuration, contract, runtime, IntegrationOutcome::NonzeroExit, false, 0, 0 );
		CHECK( failed.runner.status == RunnerStatus::Failed && failed.runner.code == IntegrationAborted );
		CHECK( failed.commitCalls == 0 && failed.outputQueries == 0 );
		CHECK( failed.publishCalls == 0 && failed.auditCalls == 0 );
		CHECK( failed.releaseCalls == 1 && failed.state == JobState::Failed );

		// Cancellation during the selected callback suppresses fallback and output.
		JobCoordinator stoppedCoordinator;
		const JobHandle stoppedJob = stoppedCoordinator.beginJob();
		CHECK( stoppedJob && stoppedCoordinator.transition( stoppedJob.id, JobState::Running ) );
		configuration.jobId = stoppedJob.id;
		auto stopped = runIntegrationJob( stoppedCoordinator, stoppedJob.id, stoppedJob.cancellation,
			configuration, contract, runtime, IntegrationOutcome::Cancelled, false, 0, 0 );
		CHECK( stopped.runner.status == RunnerStatus::Stopped && stopped.runner.code == 0 );
		CHECK( stopped.engine.cancelled && stopped.state == JobState::Stopped );
		CHECK( stopped.commitCalls == 0 && stopped.publishCalls == 0 && stopped.auditCalls == 0 );
		CHECK( stopped.releaseCalls == 1 && !stopped.releasedAsPublished );
		CHECK( stopped.events.segments == 1 && stopped.events.progressNotifications == 1 );

		// Publication failure never turns into success or publishes the audit.
		JobCoordinator collisionCoordinator;
		const JobHandle collisionJob = collisionCoordinator.beginJob();
		CHECK( collisionJob && collisionCoordinator.transition( collisionJob.id, JobState::Running ) );
		configuration.jobId = collisionJob.id;
		auto collision = runIntegrationJob( collisionCoordinator, collisionJob.id, collisionJob.cancellation,
			configuration, contract, runtime, IntegrationOutcome::Succeeded, false,
			static_cast<std::int32_t>( 0x80070050 ), 0 );
		CHECK( collision.runner.status == RunnerStatus::Failed );
		CHECK( collision.runner.code == static_cast<std::int32_t>( 0x80070050 ) );
		CHECK( collision.publishCalls == 1 && collision.auditCalls == 0 );
		CHECK( collision.releaseCalls == 1 && collision.state == JobState::Failed );

		// Audit failure is a warning after a committed transcript; replace policy
		// and review snapshot retention remain explicit on the same path.
		JobCoordinator auditCoordinator;
		const JobHandle auditJob = auditCoordinator.beginJob();
		CHECK( auditJob && auditCoordinator.transition( auditJob.id, JobState::Running ) );
		configuration.jobId = auditJob.id;
		auto audit = runIntegrationJob( auditCoordinator, auditJob.id, auditJob.cancellation,
			configuration, contract, runtime, IntegrationOutcome::Succeeded, true, 0, IntegrationAccessDenied );
		CHECK( audit.runner.status == RunnerStatus::Completed && audit.runner.transcriptPublished );
		CHECK( audit.runner.auditWarning && audit.replaceRequested );
		CHECK( audit.publishCalls == 1 && audit.auditCalls == 1 );
		CHECK( audit.releaseCalls == 1 && audit.releasedAsPublished && audit.state == JobState::Completed );
		CHECK( audit.lastEvent == JobEventKind::Diagnostic );
	}
}

static void testCancellationBeforeAndAfterBoundary()
{
	for( const auto& contract : integrationEngineContracts )
	{
		EngineExecutionConfiguration configuration;
		configuration.engineChoice = contract.choice;
		configuration.useVulkan = contract.vulkanRoute;
		configuration.modelPath = L"local-model.bin";
		EngineExecutionRuntimeFacts runtime;
		runtime.durationKnown = true;
		runtime.durationTicks = 600'000'000;
		runtime.modelFormat = contract.kind == EngineKind::TranscribeCppVulkan ||
			contract.kind == EngineKind::TranscribeCppCuda ? ModelFormat::Gguf : ModelFormat::ClassicGgml;
		runtime.hasClassicVulkan = contract.kind == EngineKind::WhisperCppVulkan;
		runtime.hasGgufVulkan = contract.kind == EngineKind::TranscribeCppVulkan;
		runtime.hasClassicCuda = contract.kind == EngineKind::WhisperCppCuda || contract.kind == EngineKind::TranscribeCppCuda;
		runtime.hasGgufCuda = contract.kind == EngineKind::TranscribeCppCuda;

		JobCoordinator coordinator;
		const JobHandle job = coordinator.beginJob();
		CHECK( job && coordinator.transition( job.id, JobState::Running ) );
		CHECK( coordinator.requestCancel( job.id ) );
		configuration.jobId = job.id;
		auto stopped = runIntegrationJob( coordinator, job.id, job.cancellation,
			configuration, contract, runtime, IntegrationOutcome::Succeeded, false, 0, 0 );
		CHECK( stopped.runner.status == RunnerStatus::Stopped );
		CHECK( stopped.executeCalls == 0 && stopped.publishCalls == 0 && stopped.auditCalls == 0 );
		CHECK( stopped.releaseCalls == 1 && stopped.state == JobState::Stopped );

		JobCoordinator committing;
		const JobHandle committedJob = committing.beginJob();
		CHECK( committedJob && committing.transition( committedJob.id, JobState::Running ) );
		configuration.jobId = committedJob.id;
		auto committed = runIntegrationJob( committing, committedJob.id, committedJob.cancellation,
			configuration, contract, runtime, IntegrationOutcome::Succeeded, false, 0, 0 );
		CHECK( committed.runner.status == RunnerStatus::Completed && committed.runner.transcriptPublished );
		CHECK( !committing.requestCancel( committedJob.id ) );
		CHECK( committed.state == JobState::Completed );
	}
}

static void testCommitRaceAcrossVariants()
{
	for( const auto& contract : integrationEngineContracts )
	{
		for( int iteration = 0; iteration < 20; ++iteration )
		{
			JobCoordinator coordinator;
			const JobHandle job = coordinator.beginJob();
			CHECK( job && coordinator.transition( job.id, JobState::Running ) );
			EngineExecutionConfiguration configuration;
			configuration.jobId = job.id;
			configuration.engineChoice = contract.choice;
			configuration.useVulkan = contract.vulkanRoute;
			configuration.modelPath = L"local-model.bin";
			EngineExecutionContext context( coordinator, configuration, job.cancellation );
			std::atomic<int> ready{ 0 };
			bool cancelled = false, committed = false;
			std::thread stopThread( [&]
			{
				ready.fetch_add( 1, std::memory_order_release );
				while( ready.load( std::memory_order_acquire ) != 2 ) std::this_thread::yield();
				cancelled = context.requestCancellation();
			} );
			std::thread commitThread( [&]
			{
				ready.fetch_add( 1, std::memory_order_release );
				while( ready.load( std::memory_order_acquire ) != 2 ) std::this_thread::yield();
				committed = context.beginCommit();
			} );
			stopThread.join(); commitThread.join();
			CHECK( cancelled != committed );
			if( cancelled )
			{
				CHECK( !context.mayPublishOutput() && !context.beginCommit() );
				CHECK( coordinator.finishJob( job.id, JobState::Stopped ) );
			}
			else
			{
				CHECK( context.mayPublishOutput() && !context.requestCancellation() );
				CHECK( coordinator.finishJob( job.id, JobState::Completed ) );
			}
		}
	}
}

static EngineExecutionConfiguration integrationConfiguration(
	const JobHandle& job, const IntegrationEngineContract& contract )
{
	EngineExecutionConfiguration configuration;
	configuration.jobId = job.id;
	configuration.engineChoice = contract.choice;
	configuration.useVulkan = contract.vulkanRoute;
	configuration.outputFormat = EngineOutputFormat::SubRip;
	configuration.inputPath = L"local-input.wav";
	configuration.modelPath = L"local-model.bin";
	return configuration;
}

static EngineExecutionRuntimeFacts integrationRuntime( const IntegrationEngineContract& contract )
{
	EngineExecutionRuntimeFacts runtime;
	runtime.durationKnown = true;
	runtime.durationTicks = 600'000'000;
	runtime.modelFormat = contract.kind == EngineKind::TranscribeCppVulkan ||
		contract.kind == EngineKind::TranscribeCppCuda ? ModelFormat::Gguf : ModelFormat::ClassicGgml;
	runtime.hasClassicVulkan = contract.kind == EngineKind::WhisperCppVulkan;
	runtime.hasGgufVulkan = contract.kind == EngineKind::TranscribeCppVulkan;
	runtime.hasClassicCuda = contract.kind == EngineKind::WhisperCppCuda || contract.kind == EngineKind::TranscribeCppCuda;
	runtime.hasGgufCuda = contract.kind == EngineKind::TranscribeCppCuda;
	if( contract.kind == EngineKind::BuiltinWhisper ) runtime.modelFormat = ModelFormat::Unknown;
	return runtime;
}

// An explicit engine choice never falls back at runtime: an Unsupported result
// fails closed before publication for every external engine, and the builtin
// engine itself surfaces the runner's no-output failure after the commit gate.
static void testExplicitUnsupportedFailsClosed()
{
	for( const auto& contract : integrationEngineContracts )
	{
		JobCoordinator coordinator;
		const JobHandle job = coordinator.beginJob();
		CHECK( job && coordinator.transition( job.id, JobState::Running ) );
		auto result = runIntegrationJob( coordinator, job.id, job.cancellation,
			integrationConfiguration( job, contract ), contract, integrationRuntime( contract ),
			IntegrationOutcome::Unsupported, false, 0, 0 );
		CHECK( result.runner.status == RunnerStatus::Failed && !result.runner.transcriptPublished );
		CHECK( result.state == JobState::Failed );
		CHECK( result.engine.execution.engine.status == EngineRunStatus::Unsupported );
		CHECK( !result.engine.execution.runtimeBuiltinFallback );
		CHECK( result.engineCalls == 1 && result.fallbackPrepares == 0 );
		CHECK( result.publishCalls == 0 && result.auditCalls == 0 );
		CHECK( result.releaseCalls == 1 && !result.releasedAsPublished );
		if( contract.kind == EngineKind::BuiltinWhisper )
		{
			// The host passes the builtin decline (native code 1) through, so the
			// runner crosses the commit boundary and then finds no output units.
			CHECK( result.runner.code == static_cast<std::int32_t>( 0x800700E8u ) );
			CHECK( result.commitCalls == 1 && result.outputQueries == 1 );
		}
		else
		{
			CHECK( result.runner.code == EngineExecutionCoordinator::unsupportedPlanCode );
			CHECK( result.commitCalls == 0 && result.outputQueries == 0 );
		}
	}
}

// AutoVulkan plans allow the runtime builtin fallback: when the selected Vulkan
// engine declines the input, the builtin engine runs and its output is still
// published through the shared commit boundary. Without a reusable PCM buffer
// the fallback first re-prepares the audio input exactly once.
static void testAutoVulkanUnsupportedFallsBackToBuiltin()
{
	struct FallbackCase
	{
		std::size_t contractIndex;
		bool hasReusableAudioBuffer;
		std::size_t expectedPrepares;
	};
	for( const FallbackCase fallbackCase : { FallbackCase{ 1, true, 0 },
		FallbackCase{ 2, true, 0 }, FallbackCase{ 1, false, 1 } } )
	{
		const auto& contract = integrationEngineContracts[ fallbackCase.contractIndex ];
		CHECK( contract.vulkanRoute );
		JobCoordinator coordinator;
		const JobHandle job = coordinator.beginJob();
		CHECK( job && coordinator.transition( job.id, JobState::Running ) );
		EngineExecutionConfiguration configuration = integrationConfiguration( job, contract );
		configuration.engineChoice = EngineChoice::AutoVulkan;
		configuration.useVulkan = true;
		EngineExecutionRuntimeFacts runtime = integrationRuntime( contract );
		runtime.durationTicks = 3'600'000'000ULL;
		auto result = runIntegrationJob( coordinator, job.id, job.cancellation,
			configuration, contract, runtime, IntegrationOutcome::Unsupported, false, 0, 0,
			fallbackCase.hasReusableAudioBuffer );
		CHECK( result.engineObserver.plan.selected == contract.kind );
		CHECK( result.engine.execution.runtimeBuiltinFallback );
		CHECK( result.engine.execution.engine.engine == EngineKind::BuiltinWhisper );
		CHECK( result.engine.execution.engine.status == EngineRunStatus::Completed );
		CHECK( result.engineCalls == 2 && result.lastDispatched == EngineKind::BuiltinWhisper );
		CHECK( result.fallbackPrepares == fallbackCase.expectedPrepares );
		CHECK( result.runner.status == RunnerStatus::Completed && result.runner.code == 0 );
		CHECK( result.runner.transcriptPublished && !result.runner.auditWarning );
		CHECK( result.publishCalls == 1 && result.auditCalls == 1 && result.commitCalls == 1 );
		CHECK( result.outputQueries == 1 );
		CHECK( result.releaseCalls == 1 && result.releasedAsPublished && result.state == JobState::Completed );
		CHECK( result.events.segments == 2 );
	}
}

int main()
{
	testEngineIntegrationMatrix();
	testCancellationBeforeAndAfterBoundary();
	testCommitRaceAcrossVariants();
	testExplicitUnsupportedFailsClosed();
	testAutoVulkanUnsupportedFallsBackToBuiltin();
	if( failures == 0 ) std::puts( "Cross-engine integration lifecycle contracts passed." );
	else std::printf( "%d integration lifecycle assertion(s) failed.\n", failures );
	return failures == 0 ? 0 : 1;
}
