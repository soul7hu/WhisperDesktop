#include "../../Examples/WhisperDesktop/ManagementLayer.h"
#include "../../Examples/WhisperDesktop/EngineDispatcher.h"
#include "../../Examples/WhisperDesktop/CrispAsrCommand.h"
#include <atomic>
#include <cstdio>
#include <string>

using namespace WhisperDesktop;
static int failures = 0;
#define CHECK(x) do { if(!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while(0)

class TestAdapter final : public IEngineAdapter
{
	EngineKind kind_;
public:
	explicit TestAdapter( EngineKind kind ) : kind_( kind ) { }
	EngineKind kind() const noexcept override { return kind_; }
	EngineResult execute( const EngineInvocation& invocation ) noexcept override
	{
		return { kind_, invocation.cancellation.requested() ? EngineRunStatus::Cancelled : EngineRunStatus::Completed, {} };
	}
};

class ScriptedAdapter final : public IEngineAdapter
{
	EngineKind kind_;
public:
	EngineRunStatus status = EngineRunStatus::Completed;
	std::int32_t nativeCode = 0;
	unsigned calls = 0;
	EnginePlan lastPlan{};

	explicit ScriptedAdapter( EngineKind kind ) : kind_( kind ) { }
	EngineKind kind() const noexcept override { return kind_; }

	EngineResult execute( const EngineInvocation& invocation ) noexcept override
	{
		++calls;
		lastPlan = invocation.plan;
		if( invocation.cancellation.requested() )
			return { kind_, EngineRunStatus::Cancelled, "cancelled", 0 };
		return { kind_, status, {}, nativeCode };
	}
};

int main()
{
	int scopeExitCalls = 0;
	{
		auto cleanup = makeScopeExit( [&] { ++scopeExitCalls; } );
	}
	CHECK( scopeExitCalls == 1 );
	{
		auto cleanup = makeScopeExit( [&] { ++scopeExitCalls; } );
		cleanup.dismiss();
	}
	CHECK( scopeExitCalls == 1 );
	{
		auto callback = [&] { ++scopeExitCalls; };
		auto cleanup = makeScopeExit( callback );
	}
	CHECK( scopeExitCalls == 2 );
	{
		auto cleanup = makeScopeExit( [&] { ++scopeExitCalls; } );
		auto moved = std::move( cleanup );
	}
	CHECK( scopeExitCalls == 3 );
	try
	{
		auto cleanup = makeScopeExit( [&] { ++scopeExitCalls; } );
		throw 7;
	}
	catch( ... ) { }
	CHECK( scopeExitCalls == 4 );

	// Mirrors CrispASR's model-release guard: exceptions trigger one restore attempt,
	// while the normal path can restore explicitly and dismiss the guard.
	int modelRestoreCalls = 0;
	bool modelReleased = false;
	bool modelRestoreAttempted = false;
	auto restoreModelOnce = [&]() noexcept
	{
		if( !modelReleased || modelRestoreAttempted )
			return;
		modelRestoreAttempted = true;
		++modelRestoreCalls;
	};
	try
	{
		auto restoreOnExit = makeScopeExit( [&] { restoreModelOnce(); } );
		modelReleased = true;
		throw 9;
	}
	catch( ... ) { }
	CHECK( modelRestoreCalls == 1 );
	CHECK( modelRestoreAttempted );

	modelRestoreAttempted = false;
	{
		auto restoreOnExit = makeScopeExit( [&] { restoreModelOnce(); } );
		restoreModelOnce();
		restoreOnExit.dismiss();
	}
	CHECK( modelRestoreCalls == 2 );


	JobCoordinator jobs;
	std::atomic<bool> cancel{ true };
	const JobHandle first = jobs.beginJob( cancel );
	CHECK( first && first.id != 0 );
	CHECK( !cancel.load() );
	CHECK( jobs.snapshot().state == JobState::Preparing );
	CHECK( jobs.transition( first.id, JobState::Running ) );
	JobEvent event = jobs.progressEvent( first.id, 4, 0.45, "transcribing" );
	CHECK( event.jobId == first.id && event.stage == 4 && event.fraction == 0.45 );
	CHECK( jobs.requestCancel( first.id ) );
	CHECK( first.cancellation.requested() );
	CHECK( !jobs.beginCommit( first.id ) );
	CHECK( jobs.finishJob( first.id, JobState::Stopped ) );
	CHECK( jobs.snapshot().state == JobState::Stopped );

	const JobHandle second = jobs.beginJob( cancel );
	CHECK( second && second.id > first.id );
	CHECK( jobs.transition( second.id, JobState::Running ) );
	CHECK( jobs.transition( second.id, JobState::Verifying ) );
	CHECK( jobs.beginCommit( second.id ) );
	CHECK( !jobs.requestCancel( second.id ) );
	CHECK( jobs.finishJob( second.id, JobState::Completed ) );
	CHECK( jobs.snapshot().state == JobState::Completed );
	CHECK( !jobs.transition( first.id, JobState::Running ) ); // stale events cannot change a newer job

	EngineRequest request;
	request.useVulkan = true;
	request.hasWhisperModel = true;
	request.hasOutput = true;
	request.durationKnown = true;
	request.durationTicks = minimumVulkanDuration;
	request.modelFormat = ModelFormat::ClassicGgml;
	request.hasClassicVulkan = true;
	CHECK( planEngine( request ).selected == EngineKind::WhisperCppVulkan );
	request.modelFormat = ModelFormat::Gguf;
	request.hasGgufVulkan = true;
	CHECK( planEngine( request ).selected == EngineKind::TranscribeCppVulkan );
	request.wordTimestamps = true;
	CHECK( planEngine( request ).selected == EngineKind::BuiltinWhisper );
	CHECK( planEngine( request ).fallback == EngineFallback::WordTimestampsRequireBuiltin );
	request.wordTimestamps = false;
	request.durationTicks = minimumVulkanDuration - 1;
	CHECK( planEngine( request ).fallback == EngineFallback::RecordingTooShort );
	request.useCrispAsr = true;
	CHECK( planEngine( request ).selected == EngineKind::CrispAsr );

	TestAdapter builtIn( EngineKind::BuiltinWhisper );
	TestAdapter crisp( EngineKind::CrispAsr );
	EngineAdapterRegistry registry;
	CHECK( registry.add( builtIn ) );
	CHECK( registry.add( crisp ) );
	CHECK( !registry.add( crisp ) );
	CHECK( registry.find( EngineKind::BuiltinWhisper ) == &builtIn );
	CHECK( registry.find( EngineKind::CrispAsr ) == &crisp );
	CHECK( registry.find( EngineKind::TranscribeCppVulkan ) == nullptr );
	EngineInvocation invocation{ second.id, second.cancellation, { EngineKind::CrispAsr, EngineFallback::None } };
	CHECK( crisp.execute( invocation ).status == EngineRunStatus::Completed );
	int crispCallbackCalls = 0;
	CallbackEngineAdapter callbackCrisp( EngineKind::CrispAsr, [&] { ++crispCallbackCalls; return 0; } );
	EngineInvocation crispCallbackInvocation{ second.id, second.cancellation, { EngineKind::CrispAsr, EngineFallback::None } };
	CHECK( callbackCrisp.execute( crispCallbackInvocation ).status == EngineRunStatus::Completed );
	CHECK( crispCallbackCalls == 1 );
	WhisperDesktop::CrispAsrCommand::StoredSettings defaultSettings;
	auto defaultResolution = WhisperDesktop::CrispAsrCommand::resolveSettings( defaultSettings );
	CHECK( defaultResolution.error == WhisperDesktop::CrispAsrCommand::SettingsError::AutomaticModelDownloadDisabled );
	CHECK( defaultResolution.options.model == L"auto" );
	CHECK( defaultResolution.options.backend == L"parakeet" );
	CHECK( defaultResolution.options.language == L"auto" );
	CHECK( defaultResolution.options.threads == L"4" );
	CHECK( defaultResolution.options.gpuBackend == L"auto" );
	CHECK( defaultResolution.options.includeBackend );

	WhisperDesktop::CrispAsrCommand::StoredSettings autoSettings;
	autoSettings.model = L"AUTO";
	autoSettings.backend = L"aUtO";
	autoSettings.autoDownload = true;
	autoSettings.gpuBackend = L"vulkan";
	autoSettings.quantization = L"Q8_0";
	autoSettings.language = L"fa";
	autoSettings.extraFlags = L"  --alpha\r\n--beta \t";
	autoSettings.hotwords = L"\u0633\u0644\u0627\u0645";
	auto autoResolution = WhisperDesktop::CrispAsrCommand::resolveSettings( autoSettings );
	CHECK( autoResolution.error == WhisperDesktop::CrispAsrCommand::SettingsError::None );
	CHECK( autoResolution.options.model == L"AUTO" );
	CHECK( autoResolution.options.backend == L"parakeet" );
	CHECK( autoResolution.options.includeBackend );
	CHECK( autoResolution.options.autoDownload );
	CHECK( autoResolution.options.gpuBackend == L"vulkan" );
	CHECK( autoResolution.options.quantization == L"Q8_0" );
	CHECK( autoResolution.options.language == L"fa" );
	CHECK( autoResolution.options.extraFlags == L"--alpha  --beta" );
	CHECK( autoResolution.hotwordsText == L"\u0633\u0644\u0627\u0645" );

	WhisperDesktop::CrispAsrCommand::StoredSettings explicitModelSettings;
	explicitModelSettings.model = L"custom-model.gguf";
	explicitModelSettings.backend = L"AuTo";
	auto explicitModelResolution = WhisperDesktop::CrispAsrCommand::resolveSettings( explicitModelSettings );
	CHECK( explicitModelResolution.error == WhisperDesktop::CrispAsrCommand::SettingsError::None );
	CHECK( !explicitModelResolution.options.includeBackend );
	CHECK( explicitModelResolution.options.model == L"custom-model.gguf" );
	CHECK( explicitModelResolution.options.backend == L"AuTo" );

	std::vector<std::string> processTail{ "model diagnostic", "backend diagnostic" };
	auto successfulProcess = WhisperDesktop::CrispAsrCommand::classifyProcessResult(
		false, false, 0u, processTail );
	CHECK( successfulProcess.kind == WhisperDesktop::CrispAsrCommand::ProcessResultKind::Completed );
	CHECK( successfulProcess.exitCode == 0u );
	CHECK( successfulProcess.diagnostic.empty() );

	auto stoppedProcess = WhisperDesktop::CrispAsrCommand::classifyProcessResult(
		true, true, 1u, processTail );
	CHECK( stoppedProcess.kind == WhisperDesktop::CrispAsrCommand::ProcessResultKind::Stopped );

	auto launchFailure = WhisperDesktop::CrispAsrCommand::classifyProcessResult(
		false, true, 1u, processTail );
	CHECK( launchFailure.kind == WhisperDesktop::CrispAsrCommand::ProcessResultKind::LaunchFailed );
	CHECK( launchFailure.diagnostic.empty() );

	auto nonzeroProcess = WhisperDesktop::CrispAsrCommand::classifyProcessResult(
		false, false, 7u, processTail );
	CHECK( nonzeroProcess.kind == WhisperDesktop::CrispAsrCommand::ProcessResultKind::NonZeroExitCode );
	CHECK( nonzeroProcess.exitCode == 7u );
	CHECK( nonzeroProcess.diagnostic == "model diagnostic\nbackend diagnostic" );

	const std::vector<std::string> emptyProcessTail;
	auto nonzeroWithoutOutput = WhisperDesktop::CrispAsrCommand::classifyProcessResult(
		false, false, 9u, emptyProcessTail );
	CHECK( nonzeroWithoutOutput.kind == WhisperDesktop::CrispAsrCommand::ProcessResultKind::NonZeroExitCode );
	CHECK( nonzeroWithoutOutput.diagnostic.empty() );

	WhisperDesktop::CrispAsrCommand::Options crispOptions;
	crispOptions.executable = L"C:\\Program Files\\Crisp ASR\\crisp-asr.exe";
	crispOptions.model = L"C:\\Models\\voice model.gguf";
	crispOptions.language = L"fa";
	crispOptions.threads = L"4";
	crispOptions.autoDownload = true;
	crispOptions.quantization = L"int8";
	crispOptions.gpuBackend = L"vulkan";
	crispOptions.device = L"0";
	crispOptions.useVad = true;
	crispOptions.vadModel = L"C:\\Models\\vad.onnx";
	crispOptions.splitPunct = true;
	crispOptions.warmup = false;
	crispOptions.aligner = L"C:\\Models\\aligner.onnx";
	crispOptions.forceAligner = true;
	crispOptions.chunkSeconds = L"30";
	crispOptions.beamSize = L"5";
	crispOptions.temperature = L"0.0";
	crispOptions.noFallback = true;
	crispOptions.flashAttention = true;
	crispOptions.strictPipeline = true;
	crispOptions.hotwordsFile = L"hotwords.txt";
	crispOptions.outputFormat = WhisperDesktop::CrispAsrCommand::OutputFormat::SubRipWords;
	crispOptions.verbose = true;
	crispOptions.extraFlags = L"--custom-option";
	const std::wstring crispCommand = WhisperDesktop::CrispAsrCommand::buildCommandLine( crispOptions );
	CHECK( crispCommand.find( L"\"C:\\Program Files\\Crisp ASR\\crisp-asr.exe\"" ) == 0 );
	CHECK( crispCommand.find( L"--backend \"parakeet\"" ) != std::wstring::npos );
	CHECK( crispCommand.find( L"-m \"C:\\Models\\voice model.gguf\"" ) != std::wstring::npos );
	CHECK( crispCommand.find( L"--gpu-backend \"vulkan\"" ) != std::wstring::npos );
	CHECK( crispCommand.find( L"--vad-model \"C:\\Models\\vad.onnx\"" ) != std::wstring::npos );
	CHECK( crispCommand.find( L"--no-warmup" ) != std::wstring::npos );
	CHECK( crispCommand.find( L"-ml \"1\"" ) != std::wstring::npos );
	CHECK( crispCommand.find( L"--hotwords-file \"hotwords.txt\"" ) != std::wstring::npos );
	CHECK( crispCommand.find( L"--custom-option" ) != std::wstring::npos );
	CHECK( std::wstring( WhisperDesktop::CrispAsrCommand::outputExtension( crispOptions.outputFormat ) ) == L".srt" );
	crispOptions.includeBackend = false;
	crispOptions.noGpu = true;
	const std::wstring noGpuCommand = WhisperDesktop::CrispAsrCommand::buildCommandLine( crispOptions );
	CHECK( noGpuCommand.find( L"--backend" ) == std::wstring::npos );
	CHECK( noGpuCommand.find( L"--no-gpu" ) != std::wstring::npos );
	CHECK( noGpuCommand.find( L"--gpu-backend" ) == std::wstring::npos );
	crispOptions.noGpu = false;
	crispOptions.quantization = L"DeFaUlT";
	crispOptions.gpuBackend = L"AuTo";
	const std::wstring autoSettingsCommand = WhisperDesktop::CrispAsrCommand::buildCommandLine( crispOptions );
	CHECK( autoSettingsCommand.find( L"--model-quant" ) == std::wstring::npos );
	CHECK( autoSettingsCommand.find( L"--gpu-backend" ) == std::wstring::npos );
	CHECK( std::wstring( WhisperDesktop::CrispAsrCommand::outputExtension( WhisperDesktop::CrispAsrCommand::OutputFormat::WebVTT ) ) == L".vtt" );
	CHECK( std::wstring( WhisperDesktop::CrispAsrCommand::outputExtension( WhisperDesktop::CrispAsrCommand::OutputFormat::TextTimestamps ) ) == L".csv" );


	// The dispatch policy is independent of the concrete engine implementations.
	{
		ScriptedAdapter builtin( EngineKind::BuiltinWhisper );
		ScriptedAdapter classic( EngineKind::WhisperCppVulkan );
		ScriptedAdapter gguf( EngineKind::TranscribeCppVulkan );
		ScriptedAdapter crisp( EngineKind::CrispAsr );
		EngineAdapterRegistry dispatchRegistry;
		CHECK( dispatchRegistry.add( builtin ) );
		CHECK( dispatchRegistry.add( classic ) );
		CHECK( dispatchRegistry.add( gguf ) );
		CHECK( dispatchRegistry.add( crisp ) );

		int reopenCalls = 0;
		const EnginePlan classicPlan{ EngineKind::WhisperCppVulkan, EngineFallback::EngineUnavailable };
		const EngineInvocation classicRun{ second.id, second.cancellation, classicPlan };
		auto result = EngineDispatch::dispatch( dispatchRegistry, classicRun, false,
			[&] { ++reopenCalls; return 0; } );
		CHECK( result.status == EngineRunStatus::Completed && result.engine == EngineKind::WhisperCppVulkan );
		CHECK( classic.calls == 1 && builtin.calls == 0 && reopenCalls == 0 );

		classic.status = EngineRunStatus::Unsupported;
		classic.nativeCode = 1;
		result = EngineDispatch::dispatch( dispatchRegistry, classicRun, false,
			[&] { ++reopenCalls; return 0; } );
		CHECK( result.status == EngineRunStatus::Completed && result.engine == EngineKind::BuiltinWhisper );
		CHECK( classic.calls == 2 && builtin.calls == 1 && reopenCalls == 1 );
		CHECK( builtin.lastPlan.selected == EngineKind::BuiltinWhisper );
		CHECK( builtin.lastPlan.fallback == EngineFallback::EngineUnavailable );

		gguf.status = EngineRunStatus::Unsupported;
		const EngineInvocation ggufRun{ second.id, second.cancellation,
			{ EngineKind::TranscribeCppVulkan, EngineFallback::UnknownModelFormat } };
		result = EngineDispatch::dispatch( dispatchRegistry, ggufRun, true,
			[&] { ++reopenCalls; return 0; } );
		CHECK( result.status == EngineRunStatus::Completed && result.engine == EngineKind::BuiltinWhisper );
		CHECK( gguf.calls == 1 && builtin.calls == 2 && reopenCalls == 1 );

		crisp.status = EngineRunStatus::Unsupported;
		const EngineInvocation crispRun{ second.id, second.cancellation,
			{ EngineKind::CrispAsr, EngineFallback::None } };
		result = EngineDispatch::dispatch( dispatchRegistry, crispRun, false,
			[&] { ++reopenCalls; return 0; } );
		CHECK( result.status == EngineRunStatus::Unsupported && result.engine == EngineKind::CrispAsr );
		CHECK( crisp.calls == 1 && builtin.calls == 2 && reopenCalls == 1 );

		classic.status = EngineRunStatus::Failed;
		classic.nativeCode = -7;
		result = EngineDispatch::dispatch( dispatchRegistry, classicRun, false,
			[&] { ++reopenCalls; return 0; } );
		CHECK( result.status == EngineRunStatus::Failed && result.nativeCode == -7 );
		CHECK( builtin.calls == 2 && reopenCalls == 1 );

		classic.status = EngineRunStatus::Unsupported;
		result = EngineDispatch::dispatch( dispatchRegistry, classicRun, false,
			[&] { ++reopenCalls; return -23; } );
		CHECK( result.status == EngineRunStatus::Failed && result.nativeCode == -23 );
		CHECK( builtin.calls == 2 && reopenCalls == 2 );

		std::atomic<bool> dispatchCancelled{ true };
		const EngineInvocation cancelledRun{ second.id, CancellationToken( dispatchCancelled ), classicPlan };
		result = EngineDispatch::dispatch( dispatchRegistry, cancelledRun, false,
			[&] { ++reopenCalls; return 0; } );
		CHECK( result.status == EngineRunStatus::Cancelled );
		CHECK( builtin.calls == 2 && reopenCalls == 2 );

		EngineAdapterRegistry withoutClassic;
		CHECK( withoutClassic.add( builtin ) );
		result = EngineDispatch::dispatch( withoutClassic, classicRun, true, [] { return 0; } );
		CHECK( result.status == EngineRunStatus::Failed && result.nativeCode == EngineDispatch::invalidAdapterCode );

		EngineAdapterRegistry withoutBuiltin;
		CHECK( withoutBuiltin.add( classic ) );
		classic.status = EngineRunStatus::Unsupported;
		result = EngineDispatch::dispatch( withoutBuiltin, classicRun, true, [] { return 0; } );
		CHECK( result.status == EngineRunStatus::Failed && result.engine == EngineKind::BuiltinWhisper );
	}

	CallbackEngineAdapter callbackDone( EngineKind::BuiltinWhisper, [] { return 0; } );
	EngineInvocation builtinInvocation{ second.id, second.cancellation, { EngineKind::BuiltinWhisper, EngineFallback::None } };
	CHECK( callbackDone.execute( builtinInvocation ).status == EngineRunStatus::Completed );
	CallbackEngineAdapter callbackUnsupported( EngineKind::WhisperCppVulkan, [] { return 1; } );
	EngineInvocation classicInvocation{ second.id, second.cancellation, { EngineKind::WhisperCppVulkan, EngineFallback::None } };
	const EngineResult unsupported = callbackUnsupported.execute( classicInvocation );
	CHECK( unsupported.status == EngineRunStatus::Unsupported && unsupported.nativeCode == 1 );
	CallbackEngineAdapter callbackFailed( EngineKind::TranscribeCppVulkan, [] { return -1; } );
	EngineInvocation ggufInvocation{ second.id, second.cancellation, { EngineKind::TranscribeCppVulkan, EngineFallback::None } };
	CHECK( callbackFailed.execute( ggufInvocation ).status == EngineRunStatus::Failed );
	CallbackEngineAdapter callbackCancelled( EngineKind::CrispAsr, [] { return 0; } );
	std::atomic<bool> cancellationFlag{ true };
	EngineInvocation cancelledInvocation{ second.id, CancellationToken( cancellationFlag ), { EngineKind::CrispAsr, EngineFallback::None } };
	CHECK( callbackCancelled.execute( cancelledInvocation ).status == EngineRunStatus::Cancelled );

	LegacySettings legacy;
	legacy.transcribeEngine = 1;
	legacy.vadEnabled = true;
	legacy.vulkanEnabled = true;
	legacy.audioVerify = false;
	legacy.crispAsrAutoDownload = false;
	const SettingsV1 migrated = migrateSettings( legacy );
	CHECK( migrated.schemaVersion == SettingsV1::version );
	CHECK( migrated.preferredEngine == PreferredEngine::CrispAsr );
	CHECK( migrated.vadEnabled && migrated.vulkanEnabled );
	CHECK( !migrated.audioVerify && !migrated.crispAsrAutoDownload );

	legacy.transcribeEngine = 0;
	const SettingsV1 whisperDefaults = migrateSettings( legacy );
	CHECK( whisperDefaults.preferredEngine == PreferredEngine::Whisper );

	std::printf( failures ? "%d management tests failed\n" : "All management-layer tests passed\n", failures );
	return failures ? 1 : 0;
}
