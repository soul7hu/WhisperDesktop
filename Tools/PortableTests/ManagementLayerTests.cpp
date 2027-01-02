#include "../../Examples/WhisperDesktop/ManagementLayer.h"
#include "../../Examples/WhisperDesktop/JobQueue.h"
#include "../../Examples/WhisperDesktop/TranscriptionQueueController.h"
#include "../../Examples/WhisperDesktop/QueueDropPolicy.h"
#include "../../Examples/WhisperDesktop/QueueDropPolicy.h"
#include "../../Examples/WhisperDesktop/HeadlessJobRequest.h"
#include "../../Examples/WhisperDesktop/HeadlessJobConfiguration.h"
#include "../../Examples/WhisperDesktop/TranscriptionJobRunner.h"
#include "../../Examples/WhisperDesktop/EngineExecutionEvents.h"
#include "../../Examples/WhisperDesktop/EngineExecutionContext.h"
#include "../../Examples/WhisperDesktop/HeadlessEngineExecutionEvents.h"
#include "../../Examples/WhisperDesktop/OutputPath.h"
#include "../../Examples/WhisperDesktop/EngineBackend.h"
#include "../../Examples/WhisperDesktop/AdaptiveAcceleratorPolicy.h"
#include "../../Examples/WhisperDesktop/EngineBackendSelection.h"
#include "../../Examples/WhisperDesktop/EngineDispatcher.h"
#include "../../Examples/WhisperDesktop/EngineExecutionCoordinator.h"
#include "../../Examples/WhisperDesktop/EngineJobHost.h"
#include "../../Examples/WhisperDesktop/CrispAsrCommand.h"
#include "../../Examples/WhisperDesktop/CrispAsrProcessAdapter.h"
#include "../../Examples/WhisperDesktop/WhisperCppVulkanEngine.h"
#include "../../Examples/WhisperDesktop/TranscribeCppVulkanEngine.h"
#include "../../Examples/WhisperDesktop/ModelCatalogue.h"
#include "../../Examples/WhisperDesktop/LocalModelImportPolicy.h"
#include "../../Examples/WhisperDesktop/CudaEngineProcess.h"
#include "../../Examples/WhisperDesktop/TranscribeCudaCli.h"
#ifdef _WIN32
#include "../../Examples/WhisperDesktop/TranscribeCudaEngine.h"
#include "../../Examples/WhisperDesktop/ExternalProcessRunner.h"
#endif
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <initializer_list>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>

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


static void testCrispAsrProcessAdapter()
{
	using namespace WhisperDesktop::CrispAsrProcess;
	Request request;
	request.commandLine = L"crispasr.exe --model test";
	request.workingDirectory = L"C:\\temp\\crisp";
	request.outputPath = L"C:\\temp\\crisp\\out.srt";
	request.restoreWhisperModel = true;

	std::atomic<bool> cancellation{ false };
	std::vector<Stage> stages;
	std::vector<double> progress;
	int releaseCalls = 0;
	int restoreCalls = 0;
	int runnerCalls = 0;
	Services services;
	services.releaseWhisperModel = [&]() -> std::int32_t { ++releaseCalls; return 0; };
	services.restoreWhisperModel = [&]() -> std::int32_t { ++restoreCalls; return 0; };
	services.onStage = [&]( Stage stage ) { stages.push_back( stage ); };
	services.onProgress = [&]( double value ) { progress.push_back( value ); };
	services.runProcess = [&](
		const std::wstring& command,
		const std::wstring& directory,
		const CancellationToken& token,
		std::uint32_t& exitCode,
		const ProcessLineHandler& onLine ) -> std::int32_t
	{
		++runnerCalls;
		CHECK( command == request.commandLine );
		CHECK( directory == request.workingDirectory );
		CHECK( !token.requested() );
		for( int i = 0; i < 18; ++i )
			CHECK( onLine( "line-" + std::to_string( i ) ) );
		exitCode = 0;
		return 0;
	};
	const Result success = run( request, CancellationToken( cancellation ), services );
	CHECK( success.status == EngineRunStatus::Completed );
	CHECK( success.failure == Failure::None );
	CHECK( success.outputPath == request.outputPath );
	CHECK( success.exitCode == 0 );
	CHECK( releaseCalls == 1 && restoreCalls == 1 && runnerCalls == 1 );
	CHECK( success.outputTail.size() == 14 );
	CHECK( success.outputTail.front() == "line-4" );
	CHECK( success.outputTail.back() == "line-17" );
	CHECK( stages.size() == 3 );
	if( stages.size() == 3 )
	{
		CHECK( stages[0] == Stage::ReleasingModel );
		CHECK( stages[1] == Stage::RunningProcess );
		CHECK( stages[2] == Stage::RestoringModel );
	}
	CHECK( progress.size() == 2 );
	if( progress.size() == 2 )
	{
		CHECK( progress[0] == 0.16 );
		CHECK( progress[1] == 0.99 );
	}

	// A job cancelled before entry must not release the model or launch CrispASR.
	std::atomic<bool> cancelledBeforeStart{ true };
	int preCancelRelease = 0, preCancelRestore = 0, preCancelRun = 0;
	Services preCancelServices;
	preCancelServices.releaseWhisperModel = [&]() -> std::int32_t { ++preCancelRelease; return 0; };
	preCancelServices.restoreWhisperModel = [&]() -> std::int32_t { ++preCancelRestore; return 0; };
	preCancelServices.runProcess = [&]( const std::wstring&, const std::wstring&,
		const CancellationToken&, std::uint32_t&, const ProcessLineHandler& ) -> std::int32_t
		{ ++preCancelRun; return 0; };
	const Result preCancelled = run( request, CancellationToken( cancelledBeforeStart ), preCancelServices );
	CHECK( preCancelled.status == EngineRunStatus::Cancelled );
	CHECK( preCancelled.failure == Failure::Cancelled );
	CHECK( preCancelRelease == 0 && preCancelRestore == 0 && preCancelRun == 0 );

	// Stop during process execution still restores the released Whisper model.
	std::atomic<bool> stopFlag{ false };
	int stoppedRestores = 0;
	Services stopServices;
	stopServices.releaseWhisperModel = [] { return 0; };
	stopServices.restoreWhisperModel = [&]() -> std::int32_t { ++stoppedRestores; return 0; };
	stopServices.runProcess = []( const std::wstring&, const std::wstring&,
		const CancellationToken& token, std::uint32_t& exitCode,
		const ProcessLineHandler& ) -> std::int32_t
		{ token.request(); exitCode = 1; return 1; };
	const Result stopped = run( request, CancellationToken( stopFlag ), stopServices );
	CHECK( stopped.status == EngineRunStatus::Cancelled );
	CHECK( stopped.failure == Failure::Cancelled );
	CHECK( stoppedRestores == 1 );

	// A process-launch error is distinct from a completed process with a non-zero exit.
	std::atomic<bool> launchFlag{ false };
	int launchRestores = 0;
	Services launchServices;
	launchServices.releaseWhisperModel = [] { return 0; };
	launchServices.restoreWhisperModel = [&]() -> std::int32_t { ++launchRestores; return 0; };
	launchServices.runProcess = []( const std::wstring&, const std::wstring&,
		const CancellationToken&, std::uint32_t&, const ProcessLineHandler& ) -> std::int32_t
		{ return -1234; };
	const Result launchFailed = run( request, CancellationToken( launchFlag ), launchServices );
	CHECK( launchFailed.status == EngineRunStatus::Failed );
	CHECK( launchFailed.failure == Failure::ProcessLaunchFailed );
	CHECK( launchFailed.nativeCode == -1234 );
	CHECK( launchRestores == 1 );

	std::atomic<bool> exitFlag{ false };
	Services exitServices;
	exitServices.releaseWhisperModel = [] { return 0; };
	exitServices.restoreWhisperModel = [] { return 0; };
	exitServices.runProcess = []( const std::wstring&, const std::wstring&,
		const CancellationToken&, std::uint32_t& exitCode,
		const ProcessLineHandler& onLine ) -> std::int32_t
		{
			onLine( "backend error one" );
			onLine( "backend error two" );
			exitCode = 7;
			return 0;
		};
	const Result nonzero = run( request, CancellationToken( exitFlag ), exitServices );
	CHECK( nonzero.status == EngineRunStatus::Failed );
	CHECK( nonzero.failure == Failure::ProcessExitedNonZero );
	CHECK( nonzero.exitCode == 7 );
	CHECK( nonzero.diagnostic == "backend error one\nbackend error two" );

	// Failure to restore the Whisper model takes precedence over a successful child.
	std::atomic<bool> restoreFlag{ false };
	Services restoreServices;
	restoreServices.releaseWhisperModel = [] { return 0; };
	restoreServices.restoreWhisperModel = []() -> std::int32_t { return -55; };
	restoreServices.runProcess = []( const std::wstring&, const std::wstring&,
		const CancellationToken&, std::uint32_t& exitCode,
		const ProcessLineHandler& ) -> std::int32_t { exitCode = 0; return 0; };
	const Result restoreFailed = run( request, CancellationToken( restoreFlag ), restoreServices );
	CHECK( restoreFailed.status == EngineRunStatus::Failed );
	CHECK( restoreFailed.failure == Failure::ModelRestoreFailed );
	CHECK( restoreFailed.nativeCode == -55 );
	CHECK( restoreFailed.outputPath.empty() );

	std::atomic<bool> releaseFlag{ false };
	int forbiddenRuns = 0;
	Services releaseServices;
	releaseServices.releaseWhisperModel = []() -> std::int32_t { return -12; };
	releaseServices.restoreWhisperModel = [] { return 0; };
	releaseServices.runProcess = [&]( const std::wstring&, const std::wstring&,
		const CancellationToken&, std::uint32_t&, const ProcessLineHandler& ) -> std::int32_t
		{ ++forbiddenRuns; return 0; };
	const Result releaseFailed = run( request, CancellationToken( releaseFlag ), releaseServices );
	CHECK( releaseFailed.failure == Failure::ModelReleaseFailed );
	CHECK( releaseFailed.nativeCode == -12 );
	CHECK( forbiddenRuns == 0 );

	std::atomic<bool> exceptionFlag{ false };
	int exceptionRestores = 0;
	Services exceptionServices;
	exceptionServices.releaseWhisperModel = [] { return 0; };
	exceptionServices.restoreWhisperModel = [&]() -> std::int32_t { ++exceptionRestores; return 0; };
	exceptionServices.runProcess = []( const std::wstring&, const std::wstring&,
		const CancellationToken&, std::uint32_t&, const ProcessLineHandler& ) -> std::int32_t
		{ throw 5; };
	const Result exceptionResult = run( request, CancellationToken( exceptionFlag ), exceptionServices );
	CHECK( exceptionResult.status == EngineRunStatus::Failed );
	CHECK( exceptionResult.failure == Failure::ProcessRunnerException );
	CHECK( exceptionRestores == 1 );
}


static void testVulkanEngineProcessAdapters()
{
	using namespace WhisperDesktop;
	using namespace WhisperDesktop::VulkanEngineProcess;

	Request classicRequest;
	classicRequest.options.executable = L"whisper-cli.exe";
	classicRequest.options.model = L"model.bin";
	classicRequest.options.input = L"input.wav";
	classicRequest.options.outputPrefix = L"out";
	classicRequest.options.language = "fa";
	classicRequest.workingDirectory = L"C:\\temp\\classic";
	classicRequest.outputPath = L"C:\\temp\\classic\\out.srt";

	std::atomic<bool> classicCancel{ false };
	std::vector<double> classicProgress;
	int classicStages = 0, classicCalls = 0, classicReads = 0;
	Services classicServices;
	classicServices.runProcess = [&]( const std::wstring& command, const std::wstring& directory,
		const std::wstring&,
		const CancellationToken& token, std::uint32_t& exitCode, const LineHandler& onLine ) -> std::int32_t
	{
		++classicCalls;
		CHECK( directory == classicRequest.workingDirectory );
		CHECK( !token.requested() );
		if( classicCalls == 1 )
		{
			CHECK( command.find( L" -dev " ) == std::wstring::npos );
			CHECK( onLine( "ggml_vulkan: Found 2 Vulkan devices:" ) );
			CHECK( onLine( "ggml_vulkan: 0 = Intel UHD Graphics | uma: 1 | fp16: 1" ) );
			CHECK( !onLine( "ggml_vulkan: 1 = NVIDIA GeForce RTX 3050 Ti Laptop GPU | uma: 0 | fp16: 1" ) );
			exitCode = 1;
			return 1;
		}
		CHECK( command.find( L" -dev 1" ) != std::wstring::npos );
		CHECK( onLine( "whisper_print_progress_callback: progress = 50%" ) );
		exitCode = 0;
		return 0;
	};
	classicServices.readOutput = [&]( const std::wstring& path, std::string& contents ) -> std::int32_t
	{
		++classicReads;
		CHECK( path == classicRequest.outputPath );
		contents = "1\n00:00:00,000 --> 00:00:01,000\nhello world\n";
		return 0;
	};
	classicServices.onRunning = [&] { ++classicStages; };
	classicServices.onProgress = [&]( double value ) { classicProgress.push_back( value ); };
	const auto classic = ClassicVulkanEngine::run(
		classicRequest, CancellationToken( classicCancel ), classicServices );
	CHECK( classic.processCode == 0 && classic.exitCode == 0 && classic.outputCode == 0 );
	CHECK( classic.selectedDevice == 1 && classicCalls == 2 && classicReads == 1 );
	CHECK( classic.cues.size() == 1 && classic.cues[0].text == "hello world" );
	CHECK( classicStages == 1 );
	CHECK( classicProgress.size() == 1 && classicProgress[0] > 0.54 && classicProgress[0] < 0.56 );

	Request manualDeviceRequest = classicRequest;
	manualDeviceRequest.options.threads = 6;
	manualDeviceRequest.options.device = 1;
	std::atomic<bool> manualDeviceCancel{ false };
	int manualDeviceCalls = 0;
	Services manualDeviceServices;
	manualDeviceServices.runProcess = [&]( const std::wstring& command, const std::wstring&,
		const std::wstring&,
		const CancellationToken&, std::uint32_t& exitCode, const LineHandler& onLine ) -> std::int32_t
	{
		++manualDeviceCalls;
		CHECK( command.find( L" -t 6" ) != std::wstring::npos );
		CHECK( command.find( L" -dev 1" ) != std::wstring::npos );
		CHECK( onLine( "ggml_vulkan: Found 2 Vulkan devices:" ) );
		CHECK( onLine( "ggml_vulkan: 0 = Intel UHD Graphics | uma: 1 | fp16: 1" ) );
		CHECK( onLine( "ggml_vulkan: 1 = NVIDIA GeForce RTX 3050 Ti Laptop GPU | uma: 0 | fp16: 1" ) );
		exitCode = 0;
		return 0;
	};
	manualDeviceServices.readOutput = []( const std::wstring&, std::string& contents ) -> std::int32_t
	{
		contents = "1\n00:00:00,000 --> 00:00:01,000\nmanual device\n";
		return 0;
	};
	const auto manualDeviceResult = ClassicVulkanEngine::run(
		manualDeviceRequest, CancellationToken( manualDeviceCancel ), manualDeviceServices );
	CHECK( manualDeviceResult.processCode == 0 && manualDeviceResult.exitCode == 0 && manualDeviceResult.outputCode == 0 );
	CHECK( manualDeviceResult.selectedDevice == 1 && manualDeviceCalls == 1 );

	std::atomic<bool> diagnosticCancel{ false };
	Services diagnosticServices;
	diagnosticServices.runProcess = []( const std::wstring&, const std::wstring&,
		const std::wstring&,
		const CancellationToken&, std::uint32_t& exitCode, const LineHandler& onLine ) -> std::int32_t
	{
		for( int i = 0; i < 15; ++i ) CHECK( onLine( "diagnostic-" + std::to_string( i ) ) );
		exitCode = 9;
		return 0;
	};
	const auto diagnostics = ClassicVulkanEngine::run(
		classicRequest, CancellationToken( diagnosticCancel ), diagnosticServices );
	CHECK( diagnostics.processCode == 0 && diagnostics.exitCode == 9 );
	CHECK( diagnostics.outputCode < 0 && diagnostics.diagnosticTail.size() == 12 );
	CHECK( diagnostics.diagnosticTail.front() == "diagnostic-3" );
	CHECK( diagnostics.diagnosticTail.back() == "diagnostic-14" );

	std::atomic<bool> stopClassic{ false };
	Services stopClassicServices;
	stopClassicServices.runProcess = []( const std::wstring&, const std::wstring&,
		const std::wstring&,
		const CancellationToken& token, std::uint32_t& exitCode, const LineHandler& ) -> std::int32_t
	{
		token.request(); exitCode = 1; return 1;
	};
	const auto classicStopped = ClassicVulkanEngine::run(
		classicRequest, CancellationToken( stopClassic ), stopClassicServices );
	CHECK( classicStopped.cancelled && classicStopped.outputCode < 0 );

	Request ggufRequest;
	ggufRequest.options.executable = L"transcribe-cli.exe";
	ggufRequest.options.model = L"model.gguf";
	ggufRequest.options.batchList = L"input.list";
	ggufRequest.options.language = "fa";
	ggufRequest.options.translate = true;
	ggufRequest.workingDirectory = L"C:\\temp\\gguf";
	std::atomic<bool> ggufCancel{ false };
	int ggufStages = 0, ggufCalls = 0;
	std::vector<double> ggufProgress;
	Services ggufServices;
	ggufServices.runProcess = [&]( const std::wstring& command, const std::wstring& directory,
		const std::wstring&,
		const CancellationToken& token, std::uint32_t& exitCode, const LineHandler& onLine ) -> std::int32_t
	{
		++ggufCalls;
		CHECK( directory == ggufRequest.workingDirectory );
		CHECK( command.find( L"--batch-jsonl" ) != std::wstring::npos );
		CHECK( command.find( L"--backend vulkan" ) != std::wstring::npos );
		CHECK( command.find( L"--threads" ) == std::wstring::npos );
		CHECK( command.find( L"--device" ) == std::wstring::npos );
		CHECK( command.find( L"fa" ) != std::wstring::npos );
		CHECK( !token.requested() );
		CHECK( onLine( R"({"type":"batch_header","load_ms":12})" ) );
		CHECK( onLine( R"({"file":"input.wav","text":"hello","segments":[{"t0_ms":125,"t1_ms":1500,"text":"hello"}]})" ) );
		exitCode = 0;
		return 0;
	};
	ggufServices.onRunning = [&] { ++ggufStages; };
	ggufServices.onProgress = [&]( double value ) { ggufProgress.push_back( value ); };
	const auto gguf = TranscribeCppVulkanEngine::run(
		ggufRequest, CancellationToken( ggufCancel ), ggufServices );
	CHECK( gguf.processCode == 0 && gguf.exitCode == 0 && gguf.outputCode == 0 );
	CHECK( ggufCalls == 1 && gguf.cues.size() == 1 );
	CHECK( gguf.cues[0].begin == 1250000 && gguf.cues[0].end == 15000000 );
	CHECK( ggufStages == 2 && ggufProgress.size() == 2 );
	if( ggufProgress.size() == 2 )
	{
		CHECK( ggufProgress[0] == 0.15 );
		CHECK( ggufProgress[1] == 0.99 );
	}


	Request configuredGgufRequest = ggufRequest;
	configuredGgufRequest.options.threads = 8;
	configuredGgufRequest.options.device = 2;
	std::atomic<bool> configuredGgufCancel{ false };
	int configuredGgufCalls = 0;
	Services configuredGgufServices;
	configuredGgufServices.runProcess = [&]( const std::wstring& command, const std::wstring&,
		const std::wstring&,
		const CancellationToken&, std::uint32_t& exitCode, const LineHandler& onLine ) -> std::int32_t
	{
		++configuredGgufCalls;
		CHECK( command.find( L" --threads 8" ) != std::wstring::npos );
		CHECK( command.find( L" --device 2" ) != std::wstring::npos );
		CHECK( onLine( R"({"type":"batch_header","load_ms":12})" ) );
		CHECK( onLine( R"({"file":"input.wav","text":"configured","segments":[{"t0_ms":125,"t1_ms":1500,"text":"configured"}]})" ) );
		exitCode = 0;
		return 0;
	};
	const auto configuredGguf = TranscribeCppVulkanEngine::run(
		configuredGgufRequest, CancellationToken( configuredGgufCancel ), configuredGgufServices );
	CHECK( configuredGguf.processCode == 0 && configuredGguf.exitCode == 0 && configuredGguf.outputCode == 0 );
	CHECK( configuredGgufCalls == 1 && configuredGguf.cues.size() == 1 );

	std::atomic<bool> incompleteCancel{ false };
	Services incompleteServices;
	incompleteServices.runProcess = []( const std::wstring&, const std::wstring&,
		const std::wstring&,
		const CancellationToken&, std::uint32_t& exitCode, const LineHandler& onLine ) -> std::int32_t
	{
		CHECK( onLine( R"({"type":"batch_header","load_ms":12})" ) );
		exitCode = 0;
		return 0;
	};
	const auto incomplete = TranscribeCppVulkanEngine::run(
		ggufRequest, CancellationToken( incompleteCancel ), incompleteServices );
	CHECK( incomplete.processCode == 0 && incomplete.exitCode == 0 );
	CHECK( incomplete.outputCode < 0 && incomplete.cues.empty() );

	std::atomic<bool> malformedCancel{ false };
	Services malformedServices;
	malformedServices.runProcess = []( const std::wstring&, const std::wstring&,
		const std::wstring&,
		const CancellationToken&, std::uint32_t& exitCode, const LineHandler& onLine ) -> std::int32_t
	{
		const bool accepted = onLine( "{" );
		exitCode = 1;
		return accepted ? 0 : 1;
	};
	const auto malformed = TranscribeCppVulkanEngine::run(
		ggufRequest, CancellationToken( malformedCancel ), malformedServices );
	CHECK( malformed.processCode == 1 && malformed.outputCode < 0 );
	CHECK( malformed.cues.empty() );

	std::atomic<bool> preCancelled{ true };
	int forbiddenLaunches = 0;
	Services preCancelServices;
	preCancelServices.runProcess = [&]( const std::wstring&, const std::wstring&,
		const std::wstring&,
		const CancellationToken&, std::uint32_t&, const LineHandler& ) -> std::int32_t
	{
		++forbiddenLaunches;
		return 0;
	};
	const auto preCancelledResult = TranscribeCppVulkanEngine::run(
		ggufRequest, CancellationToken( preCancelled ), preCancelServices );
	CHECK( preCancelledResult.cancelled && forbiddenLaunches == 0 );
}



static void testModelCatalogue()
{
	using namespace WhisperDesktop::ModelCatalogue;
	CHECK( records.size() == 7 );
	CHECK( validateCatalogue() );
	CHECK( findById("whisper.medium") != nullptr );
	CHECK( findById("whisper.medium")->sha256 == std::string("6c14d5adee5f86394037b4e4e8b59f1673b6cee10e3cf0b11bbdbee79c156208") );
	CHECK( findById("whisper.medium.q5_0") != nullptr );
	CHECK( findById("whisper.persian.custom") == nullptr );
	CHECK( findById("") == nullptr );
	const Record& medium = *findById("whisper.medium");
	CHECK( verifyCatalogueFile(medium, 1500ULL*MiB, classicGgmlMagic, medium.sha256) == Verification::Verified );
	CHECK( verifyCatalogueFile(medium, 1500ULL*MiB, ggufMagic, medium.sha256) == Verification::FormatMismatch );
	CHECK( verifyCatalogueFile(medium, 1500ULL*MiB, 0x12345678, medium.sha256) == Verification::FormatMismatch );
	CHECK( verifyCatalogueFile(medium, 1ULL*MiB, classicGgmlMagic, medium.sha256) == Verification::FileTooSmall );
	CHECK( verifyCatalogueFile(medium, 1800ULL*MiB, classicGgmlMagic, medium.sha256) == Verification::FileTooLarge );
	CHECK( verifyCatalogueFile(medium, 1500ULL*MiB, classicGgmlMagic,
		"0000000000000000000000000000000000000000000000000000000000000000") == Verification::HashMismatch );
	CHECK( verifyCatalogueFile(medium, 1500ULL*MiB, classicGgmlMagic,
		"6C14D5ADEE5F86394037B4E4E8B59F1673B6CEE10E3CF0B11BBDBEE79C156208") == Verification::Verified );
	Record badPath=medium; badPath.fileName="../outside.bin"; CHECK(!isValidRecord(badPath));
	Record badSource=medium; badSource.sourcePageUrl="https://example.invalid/model"; CHECK(!isValidRecord(badSource));
	Record badRevision=medium; badRevision.sourceRevision="main"; CHECK(!isValidRecord(badRevision));
	Record badLicense=medium; badLicense.licenseId="unknown"; CHECK(!isValidRecord(badLicense));
	Record badHash=medium; badHash.sha256="not-a-sha256"; CHECK(!isValidRecord(badHash));
	CHECK(!isSafeLeafFileName("../model.bin"));
	CHECK(!isSafeLeafFileName("C:\\model.bin"));
	CHECK(!isSafeLeafFileName("folder/model.bin"));
	CHECK(isSafeLeafFileName("whisper-medium-6c14d5adee5f.bin"));
	CHECK(managedFileName(medium)==std::string("whisper.medium-")+medium.sha256+".bin");
	CHECK(legacyManagedFileName(medium)=="whisper.medium-6c14d5adee5f.bin");
	std::string managedDigestPrefix; FileFormat managedFormat{};
	CHECK(parseManagedRevisionFileName(managedFileName(medium),"whisper.medium",managedDigestPrefix,managedFormat));
	CHECK(managedDigestPrefix==medium.sha256 && managedFormat==FileFormat::ClassicGgml);
	CHECK(parseManagedRevisionFileName(legacyManagedFileName(medium),"whisper.medium",managedDigestPrefix,managedFormat));
	CHECK(managedDigestPrefix=="6c14d5adee5f");
	CHECK(managedFileName(badPath).empty());
}


static void testEngineBackendCapabilityContract()
{
	using namespace WhisperDesktop::EngineBackend;
	const auto windows = TargetPlatform::Windows;
	const auto linux = TargetPlatform::Linux;

	CHECK( supports( EngineFamily::BuiltinWhisper, ComputeBackend::DirectCompute, windows ) );
	CHECK( !supports( EngineFamily::BuiltinWhisper, ComputeBackend::Cuda, windows ) );
	CHECK( !supports( EngineFamily::BuiltinWhisper, ComputeBackend::Vulkan, windows ) );
	CHECK( !supports( EngineFamily::BuiltinWhisper, ComputeBackend::Cpu, windows ) );
	CHECK( supports( EngineFamily::WhisperCpp, ComputeBackend::Cpu, windows ) );
	CHECK( supports( EngineFamily::WhisperCpp, ComputeBackend::Vulkan, windows ) );
	CHECK( supports( EngineFamily::WhisperCpp, ComputeBackend::Cuda, windows ) );
	CHECK( supports( EngineFamily::TranscribeCpp, ComputeBackend::Cpu, windows ) );
	CHECK( supports( EngineFamily::TranscribeCpp, ComputeBackend::Vulkan, windows ) );
		CHECK( supports( EngineFamily::TranscribeCpp, ComputeBackend::Cuda, windows ) );
	CHECK( supports( EngineFamily::TranscribeCpp, ComputeBackend::Cuda, linux ) );

	CHECK( isGpuBackend( ComputeBackend::DirectCompute ) );
	CHECK( !isGpuBackend( ComputeBackend::Cpu ) );
	CHECK( isGpuBackend( ComputeBackend::Vulkan ) );
	CHECK( isGpuBackend( ComputeBackend::Cuda ) );

	Probe ready;
	ready.binaryBuilt = true;
	ready.runtimePresent = true;
	ready.driverPresent = true;
	ready.devicePresent = true;
	ready.modelCompatible = true;
	CHECK( evaluate( EngineFamily::WhisperCpp, ComputeBackend::Cuda, windows, ready ) == Readiness::Ready );

	Probe missing = ready;
	missing.binaryBuilt = false;
	CHECK( evaluate( EngineFamily::WhisperCpp, ComputeBackend::Cuda, windows, missing ) == Readiness::BinaryMissing );
	missing = ready; missing.modelCompatible = false;
	CHECK( evaluate( EngineFamily::WhisperCpp, ComputeBackend::Cuda, windows, missing ) == Readiness::ModelIncompatible );
	missing = ready; missing.runtimePresent = false;
	CHECK( evaluate( EngineFamily::WhisperCpp, ComputeBackend::Cuda, windows, missing ) == Readiness::RuntimeMissing );
	missing = ready; missing.driverPresent = false;
	CHECK( evaluate( EngineFamily::WhisperCpp, ComputeBackend::Cuda, windows, missing ) == Readiness::DriverMissing );
	missing = ready; missing.devicePresent = false;
	CHECK( evaluate( EngineFamily::WhisperCpp, ComputeBackend::Cuda, windows, missing ) == Readiness::DeviceMissing );
		CHECK( evaluate( EngineFamily::TranscribeCpp, ComputeBackend::Cuda, windows, ready ) == Readiness::Ready );

	// CPU needs neither a GPU driver nor a GPU runtime/device.
	Probe cpu; cpu.binaryBuilt = true; cpu.modelCompatible = true;
	CHECK( evaluate( EngineFamily::WhisperCpp, ComputeBackend::Cpu, windows, cpu ) == Readiness::Ready );

	// Built-in DirectCompute is still a separate, Windows-only backend.
	Probe directCompute = ready; directCompute.driverPresent = false;
	CHECK( evaluate( EngineFamily::BuiltinWhisper, ComputeBackend::DirectCompute, windows, directCompute ) == Readiness::DriverMissing );
	CHECK( evaluate( EngineFamily::BuiltinWhisper, ComputeBackend::DirectCompute, linux, ready ) == Readiness::Unsupported );
}


static void testTranscriptionJobRunner()
{
	const auto start = []( JobCoordinator& coordinator )
	{
		const JobHandle handle = coordinator.beginJob();
		CHECK( handle );
		CHECK( coordinator.transition( handle.id, JobState::Running ) );
		return handle;
	};

	// Success publishes the staged transcript, then treats audit publication as optional.
	{
		JobCoordinator coordinator;
		const JobHandle job = start( coordinator );
		int begins = 0, executes = 0, publishes = 0, audits = 0, releases = 0;
		bool releasedAsPublished = false, commitCallback = false;
		RunnerServices services;
		services.beginOutput = [&] { ++begins; return 0; };
		services.execute = [&] { ++executes; return 0; };
		services.outputUnits = [] { return std::size_t( 4 ); };
		services.publishOutput = [&]( bool replace ) { CHECK( !replace ); ++publishes; return 0; };
		services.publishAudit = [&] { ++audits; return static_cast<std::int32_t>( 0x80070005u ); };
		services.onCommitBoundary = [&] { commitCallback = true; };
		services.releaseResources = [&]( bool published ) { ++releases; releasedAsPublished = published; };
		const RunnerResult result = TranscriptionJobRunner::run(
			coordinator, job.id, job.cancellation, true, false, services );
		CHECK( result.status == RunnerStatus::Completed && result.code == 0 );
		CHECK( result.transcriptPublished && result.auditWarning );
		CHECK( begins == 1 && executes == 1 && publishes == 1 && audits == 1 );
		CHECK( releases == 1 && releasedAsPublished && commitCallback );
		CHECK( coordinator.snapshot().state == JobState::Completed );
	}

	// Execution failure never enters publication and releases the uncommitted workspace.
	{
		JobCoordinator coordinator;
		const JobHandle job = start( coordinator );
		int publishes = 0, releases = 0;
		RunnerServices services;
		services.beginOutput = [] { return 0; };
		services.execute = [] { return static_cast<std::int32_t>( 0x80004005u ); };
		services.outputUnits = [] { return std::size_t( 2 ); };
		services.publishOutput = [&]( bool ) { ++publishes; return 0; };
		services.releaseResources = [&]( bool published ) { CHECK( !published ); ++releases; };
		const RunnerResult result = TranscriptionJobRunner::run(
			coordinator, job.id, job.cancellation, true, false, services );
		CHECK( result.status == RunnerStatus::Failed && result.code < 0 );
		CHECK( publishes == 0 && releases == 1 );
		CHECK( coordinator.snapshot().state == JobState::Failed );
	}

	// A stop accepted during execution wins before the commit boundary.
	{
		JobCoordinator coordinator;
		const JobHandle job = start( coordinator );
		int publishes = 0, commits = 0, releases = 0;
		RunnerServices services;
		services.beginOutput = [] { return 0; };
		services.execute = [&] { CHECK( coordinator.requestCancel( job.id ) ); return 0; };
		services.outputUnits = [] { return std::size_t( 1 ); };
		services.publishOutput = [&]( bool ) { ++publishes; return 0; };
		services.onCommitBoundary = [&] { ++commits; };
		services.releaseResources = [&]( bool published ) { CHECK( !published ); ++releases; };
		const RunnerResult result = TranscriptionJobRunner::run(
			coordinator, job.id, job.cancellation, true, false, services );
		CHECK( result.status == RunnerStatus::Stopped && result.code == 0 );
		CHECK( publishes == 0 && commits == 0 && releases == 1 );
		CHECK( coordinator.snapshot().state == JobState::Stopped );
	}

	// A destination collision/failure from the transaction host is terminal and does not overwrite.
	{
		JobCoordinator coordinator;
		const JobHandle job = start( coordinator );
		int releases = 0;
		RunnerServices services;
		services.beginOutput = [] { return 0; };
		services.execute = [] { return 0; };
		services.outputUnits = [] { return std::size_t( 3 ); };
		services.publishOutput = []( bool ) { return static_cast<std::int32_t>( 0x80070050u ); };
		services.publishAudit = [] { CHECK( false ); return 0; };
		services.releaseResources = [&]( bool published ) { CHECK( !published ); ++releases; };
		const RunnerResult result = TranscriptionJobRunner::run(
			coordinator, job.id, job.cancellation, true, false, services );
		CHECK( result.status == RunnerStatus::Failed && result.code < 0 );
		CHECK( !result.transcriptPublished && releases == 1 );
		CHECK( coordinator.snapshot().state == JobState::Failed );
	}

	// Empty output is rejected; no-output mode still completes without opening a transaction.
	{
		JobCoordinator coordinator;
		const JobHandle job = start( coordinator );
		int publishes = 0, begins = 0, releases = 0;
		RunnerServices services;
		services.execute = [] { return 0; };
		services.beginOutput = [&] { ++begins; return 0; };
		services.outputUnits = [] { return std::size_t( 0 ); };
		services.publishOutput = [&]( bool ) { ++publishes; return 0; };
		services.releaseResources = [&]( bool ) { ++releases; };
		const RunnerResult empty = TranscriptionJobRunner::run(
			coordinator, job.id, job.cancellation, true, false, services );
		CHECK( empty.status == RunnerStatus::Failed && empty.code < 0 );
		CHECK( publishes == 0 && releases == 1 );
	}
	{
		JobCoordinator coordinator;
		const JobHandle job = start( coordinator );
		int begins = 0, publishes = 0, releases = 0;
		RunnerServices services;
		services.beginOutput = [&] { ++begins; return 0; };
		services.execute = [] { return 0; };
		services.publishOutput = [&]( bool ) { ++publishes; return 0; };
		services.releaseResources = [&]( bool published ) { CHECK( !published ); ++releases; };
		const RunnerResult noOutput = TranscriptionJobRunner::run(
			coordinator, job.id, job.cancellation, false, false, services );
		CHECK( noOutput.status == RunnerStatus::Completed && noOutput.code == 0 );
		CHECK( begins == 0 && publishes == 0 && releases == 1 );
		CHECK( coordinator.snapshot().state == JobState::Completed );
	}
}


static void testEngineExecutionContext()
{
	using namespace WhisperDesktop;

	// The immutable execution snapshot is the sole source for the engine planner.
	EngineExecutionConfiguration requestConfiguration;
	requestConfiguration.modelPath = L"medium.bin";
	requestConfiguration.engineChoice = EngineChoice::AutoVulkan;
	requestConfiguration.useVulkan = true;
	requestConfiguration.outputFormat = EngineOutputFormat::SubRip;
	requestConfiguration.vulkanOptions.classicThreads = 6;
	requestConfiguration.vulkanOptions.classicDevice = 1;
	requestConfiguration.vulkanOptions.ggufThreads = 8;
	requestConfiguration.vulkanOptions.ggufDevice = 2;
	EngineExecutionRuntimeFacts runtime;
	runtime.durationKnown = true;
	runtime.durationTicks = minimumVulkanDuration;
	runtime.modelFormat = ModelFormat::ClassicGgml;
	runtime.hasClassicVulkan = true;
	runtime.hasClassicCuda = true;
	runtime.hasGgufVulkan = true;
	EngineRequest built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( built.choice == EngineChoice::AutoVulkan );
	CHECK( built.useVulkan && !built.useCrispAsr && built.hasWhisperModel );
	CHECK( built.hasOutput && !built.wordTimestamps && built.durationKnown );
	CHECK( built.durationTicks == minimumVulkanDuration );
	CHECK( built.modelFormat == ModelFormat::ClassicGgml && built.hasClassicVulkan && built.hasGgufVulkan );
	CHECK( planEngine( built ).selected == EngineKind::WhisperCppVulkan );
	CHECK( built.vulkanOptions.classicThreads == 6 && built.vulkanOptions.classicDevice == 1 );
	CHECK( built.vulkanOptions.ggufThreads == 8 && built.vulkanOptions.ggufDevice == 2 );

	runtime.modelFormat = ModelFormat::Gguf;
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( built.choice == EngineChoice::AutoVulkan );
	CHECK( planEngine( built ).selected == EngineKind::TranscribeCppVulkan );

	requestConfiguration.engineChoice = EngineChoice::WhisperCppVulkan;
	runtime.modelFormat = ModelFormat::ClassicGgml;
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( planEngine( built ).selected == EngineKind::WhisperCppVulkan );
	CHECK( !planEngine( built ).allowBuiltinFallback );
	runtime.modelFormat = ModelFormat::Gguf;
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( planEngine( built ).fallback == EngineFallback::ModelFormatMismatch );
	CHECK( !planEngine( built ).allowBuiltinFallback );

	requestConfiguration.engineChoice = EngineChoice::WhisperCppCuda;
	runtime.modelFormat = ModelFormat::ClassicGgml;
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( planEngine( built ).selected == EngineKind::WhisperCppCuda );
	CHECK( !planEngine( built ).allowBuiltinFallback );
	runtime.modelFormat = ModelFormat::Gguf;
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( planEngine( built ).fallback == EngineFallback::ModelFormatMismatch );
	runtime.modelFormat = ModelFormat::ClassicGgml;
	runtime.hasClassicCuda = false;
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( planEngine( built ).fallback == EngineFallback::EngineUnavailable );
	runtime.hasClassicCuda = true;

	requestConfiguration.engineChoice = EngineChoice::TranscribeCppVulkan;
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( planEngine( built ).selected == EngineKind::TranscribeCppVulkan );

	requestConfiguration.engineChoice = EngineChoice::CrispAsr;
	requestConfiguration.useCrispAsr = true;
	requestConfiguration.useVulkan = false;
	requestConfiguration.modelPath.clear();
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( built.choice == EngineChoice::CrispAsr && built.useCrispAsr );
	CHECK( planEngine( built ).selected == EngineKind::CrispAsr );

	requestConfiguration.engineChoice = EngineChoice::Legacy;
	requestConfiguration.useCrispAsr = false;
	requestConfiguration.useVulkan = false;
	requestConfiguration.modelPath = L"medium.bin";
	requestConfiguration.outputFormat = EngineOutputFormat::SubRip;
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( planEngine( built ).selected == EngineKind::BuiltinWhisper );
	requestConfiguration.useCrispAsr = true;
	requestConfiguration.modelPath.clear();
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( planEngine( built ).selected == EngineKind::CrispAsr );
	requestConfiguration.useCrispAsr = false;
	requestConfiguration.useVulkan = true;
	requestConfiguration.modelPath = L"medium.bin";
	requestConfiguration.outputFormat = EngineOutputFormat::None;
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( !built.hasOutput && planEngine( built ).fallback == EngineFallback::OutputRequired );
	requestConfiguration.outputFormat = EngineOutputFormat::SubRipWords;
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( built.wordTimestamps && planEngine( built ).fallback == EngineFallback::WordTimestampsRequireBuiltin );

	requestConfiguration.outputFormat = EngineOutputFormat::SubRip;
	requestConfiguration.modelPath.clear();
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( !built.hasWhisperModel && planEngine( built ).fallback == EngineFallback::MissingModel );
	requestConfiguration.modelPath = L"medium.bin";
	runtime.durationKnown = false;
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( !built.durationKnown && planEngine( built ).fallback == EngineFallback::None );
	runtime.durationKnown = true;
	runtime.modelFormat = ModelFormat::Unknown;
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( planEngine( built ).fallback == EngineFallback::UnknownModelFormat );
	runtime.modelFormat = ModelFormat::ClassicGgml;
	runtime.hasClassicVulkan = false;
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( planEngine( built ).fallback == EngineFallback::EngineUnavailable );
	requestConfiguration.engineChoice = EngineChoice::TranscribeCppVulkan;
	runtime.modelFormat = ModelFormat::Gguf;
	runtime.hasGgufVulkan = false;
	built = buildEngineRequest( requestConfiguration, runtime );
	CHECK( planEngine( built ).fallback == EngineFallback::EngineUnavailable );
	requestConfiguration.engineChoice = EngineChoice::Legacy;
	runtime.hasGgufVulkan = true;
	for( const EngineOutputFormat output : { EngineOutputFormat::None, EngineOutputFormat::Text,
		EngineOutputFormat::TextTimestamps, EngineOutputFormat::SubRip, EngineOutputFormat::WebVtt,
		EngineOutputFormat::SubRipWords } )
	{
		requestConfiguration.outputFormat = output;
		built = buildEngineRequest( requestConfiguration, runtime );
		CHECK( built.hasOutput == ( output != EngineOutputFormat::None ) );
		CHECK( built.wordTimestamps == ( output == EngineOutputFormat::SubRipWords ) );
	}

	JobCoordinator coordinator;
	const JobHandle job = coordinator.beginJob();
	CHECK( job );
	CHECK( coordinator.transition( job.id, JobState::Running ) );

	class Sink final : public IEngineExecutionEvents
	{
	public:
		int segments = 0;
		int progress = 0;
		std::int32_t onNewSegments( Whisper::iContext*, std::uint32_t ) noexcept override
		{ ++segments; return 7; }
		std::int32_t onProgress( double ) noexcept override
		{ ++progress; return 9; }
		EngineExecutionState executionState() const noexcept override
		{ return EngineExecutionState::Running; }
	} sink;

	EngineExecutionConfiguration configuration;
	configuration.jobId = job.id;
	configuration.inputPath = L"input.wav";
	configuration.modelPath = L"medium.bin";
	configuration.engineChoice = EngineChoice::AutoVulkan;
	configuration.outputFormat = EngineOutputFormat::SubRip;
	configuration.useVad = true;
	configuration.vulkanOptions.classicThreads = 6;
	configuration.vulkanOptions.classicDevice = 1;
	EngineExecutionContext context( coordinator, std::move( configuration ), job.cancellation, &sink );
	CHECK( context.configuration().jobId == job.id );
	CHECK( context.configuration().inputPath == L"input.wav" );
	CHECK( context.configuration().engineChoice == EngineChoice::AutoVulkan );
	CHECK( context.configuration().vulkanOptions.classicThreads == 6 );
	CHECK( context.configuration().vulkanOptions.classicDevice == 1 );
	CHECK( context.state() == EngineExecutionState::Running );
	CHECK( !context.cancellationRequested() );
	CHECK( !context.mayPublishOutput() );
	CHECK( context.onNewSegments( nullptr, 3 ) == 7 && sink.segments == 1 );
	CHECK( context.onProgress( 0.5 ) == 9 && sink.progress == 1 );

	// Stop and commit are serialized by the same JobCoordinator lock.
	CHECK( context.requestCancellation() );
	CHECK( context.requestCancellation() ); // idempotent while stopping
	CHECK( context.state() == EngineExecutionState::Stopping );
	CHECK( context.cancellationRequested() );
	CHECK( job.cancellation.requested() );
	CHECK( !context.beginCommit() );
	CHECK( !context.mayPublishOutput() );
	CHECK( context.onNewSegments( nullptr, 1 ) == 1 && sink.segments == 1 );
	CHECK( coordinator.finishJob( job.id, JobState::Stopped ) );
	CHECK( context.state() == EngineExecutionState::Stopping );
	CHECK( context.cancellationRequested() );

	// A second job proves the runner and host may both enter the same commit
	// boundary without creating two state machines or losing the transition.
	const JobHandle second = coordinator.beginJob();
	CHECK( second && second.id > job.id );
	CHECK( coordinator.transition( second.id, JobState::Running ) );
	EngineExecutionConfiguration secondConfiguration;
	secondConfiguration.jobId = second.id;
	EngineExecutionContext committing( coordinator, std::move( secondConfiguration ), second.cancellation );
	CHECK( committing.state() == EngineExecutionState::Running );
	CHECK( coordinator.beginCommit( second.id ) );
	CHECK( committing.beginCommit() ); // duplicate beginCommit is explicitly idempotent
	CHECK( committing.state() == EngineExecutionState::Committing );
	CHECK( committing.mayPublishOutput() );
	CHECK( !committing.requestCancellation() );
	CHECK( !committing.cancellationRequested() );
	CHECK( coordinator.finishJob( second.id, JobState::Completed ) );
	CHECK( committing.state() == EngineExecutionState::Invalid );

	// A stale context cannot see or mutate the next job.
	const JobHandle third = coordinator.beginJob();
	CHECK( third && third.id > second.id );
	CHECK( job.cancellation.requested() );
	CHECK( !second.cancellation.requested() );
	CHECK( coordinator.transition( third.id, JobState::Running ) );
	CHECK( context.state() == EngineExecutionState::Invalid );
	CHECK( !context.requestCancellation() );
	CHECK( !context.beginCommit() );
	CHECK( coordinator.requestCancel( third.id ) );
	CHECK( coordinator.finishJob( third.id, JobState::Stopped ) );

	// Two racing operations share one arbitration point: either Stop wins or
	// commit wins, but both must never be accepted.
	for( int iteration = 0; iteration < 100; ++iteration )
	{
		const JobHandle race = coordinator.beginJob();
		CHECK( race );
		CHECK( coordinator.transition( race.id, JobState::Running ) );
		std::atomic<int> ready{ 0 };
		bool cancelWon = false, commitWon = false;
		std::thread cancelThread( [&]
		{
			ready.fetch_add( 1, std::memory_order_release );
			while( ready.load( std::memory_order_acquire ) != 2 ) std::this_thread::yield();
			cancelWon = coordinator.requestCancel( race.id );
		} );
		std::thread commitThread( [&]
		{
			ready.fetch_add( 1, std::memory_order_release );
			while( ready.load( std::memory_order_acquire ) != 2 ) std::this_thread::yield();
			commitWon = coordinator.beginCommit( race.id );
		} );
		cancelThread.join();
		commitThread.join();
		CHECK( cancelWon != commitWon );
		const JobSnapshot snapshot = coordinator.snapshot( race.id );
		if( cancelWon )
		{
			CHECK( snapshot.state == JobState::Running && snapshot.cancellationRequested );
			CHECK( !coordinator.beginCommit( race.id ) );
			CHECK( coordinator.finishJob( race.id, JobState::Stopped ) );
		}
		else
		{
			CHECK( snapshot.state == JobState::Committing && !snapshot.cancellationRequested );
			CHECK( !coordinator.requestCancel( race.id ) );
			CHECK( coordinator.finishJob( race.id, JobState::Completed ) );
		}
	}
}

class FakeEngineExecutionEvents final : public IEngineExecutionEvents
{
public:
	std::uint32_t lastCount = 0;
	double lastProgress = 0.0;
	EngineExecutionState state = EngineExecutionState::Running;
	std::int32_t segmentResult = 17;
	std::int32_t progressResult = 23;

	std::int32_t onNewSegments( Whisper::iContext*, std::uint32_t count ) noexcept override
	{
		lastCount = count;
		return segmentResult;
	}
	std::int32_t onProgress( double fraction ) noexcept override
	{
		lastProgress = fraction;
		return progressResult;
	}
	EngineExecutionState executionState() const noexcept override { return state; }
};

struct FakeEngineJobServices final : IEngineJobServices, IEngineJobObserver
{
	int builtinCalls = 0;
	int vulkanCalls = 0;
	int cudaCalls = 0;
	int ggufCudaCalls = 0;
	int fallbackCalls = 0;
	int plannedCalls = 0;
	std::int32_t builtinCode = 0;
	std::int32_t vulkanCode = 0;
	std::int32_t cudaCode = -1;
	std::int32_t ggufCudaCode = 0;
	std::int32_t fallbackCode = 0;
	EngineKind lastBuiltinKind = EngineKind::WhisperCppVulkan;
	EngineKind lastVulkanKind = EngineKind::BuiltinWhisper;
	EnginePlan planned{};
	bool cancelOnVulkan = false;
	std::shared_ptr<std::atomic<bool>> cancellationFlag;

	std::int32_t runBuiltinWhisper( const EngineInvocation& invocation ) override
	{
		++builtinCalls;
		lastBuiltinKind = invocation.plan.selected;
		return builtinCode;
	}
	std::int32_t runVulkan( const EngineInvocation& invocation ) override
	{
		++vulkanCalls;
		lastVulkanKind = invocation.plan.selected;
		if( cancelOnVulkan && cancellationFlag )
			cancellationFlag->store( true );
		return vulkanCode;
	}
	std::int32_t runCuda( const EngineInvocation& invocation ) override
	{
		++cudaCalls;
		lastVulkanKind = invocation.plan.selected;
		return cudaCode;
	}
	std::int32_t runGgufCuda( const EngineInvocation& invocation ) override
	{
		++ggufCudaCalls;
		lastVulkanKind = invocation.plan.selected;
		return ggufCudaCode;
	}
	std::int32_t prepareBuiltinFallback() override
	{
		++fallbackCalls;
		return fallbackCode;
	}
	void onPlanned( const EnginePlan& plan ) override
	{
		++plannedCalls;
		planned = plan;
	}
	void onEngineResult( const EngineJobUiResult& ) override { }
};

struct FakeLegacyEngineJobServices final : ILegacyEngineJobServices
{
	int calls = 0;
	std::int32_t code = 0;

	std::int32_t runCrispAsr( const EngineInvocation& ) override
	{
		++calls;
		return code;
	}
};

static void testEngineJobHost()
{
	using namespace WhisperDesktop;
	EngineExecutionConfiguration configuration;
	configuration.jobId = 301;
	configuration.modelPath = L"medium.bin";
	configuration.outputFormat = EngineOutputFormat::SubRip;
	configuration.engineChoice = EngineChoice::AutoVulkan;
	configuration.useVulkan = true;
	EngineExecutionRuntimeFacts runtime;
	runtime.durationKnown = true;
	runtime.durationTicks = minimumVulkanDuration;
	runtime.modelFormat = ModelFormat::ClassicGgml;
	runtime.hasClassicVulkan = true;
	runtime.hasClassicCuda = true;
	runtime.hasGgufVulkan = true;

	{
		auto cancellation = std::make_shared<std::atomic<bool>>( false );
		FakeEngineJobServices services;
		services.vulkanCode = 1; // The selected Vulkan engine declines this input.
		const EngineJobResult result = EngineJobHost::run(
			configuration, runtime, CancellationToken( cancellation ), false, services, services );
		CHECK( result.code == 0 && !result.cancelled );
		CHECK( result.execution.runtimeBuiltinFallback );
		CHECK( result.execution.engine.engine == EngineKind::BuiltinWhisper );
		CHECK( services.plannedCalls == 1 && services.vulkanCalls == 1 );
		CHECK( services.lastVulkanKind == EngineKind::WhisperCppVulkan );
		CHECK( services.fallbackCalls == 1 && services.builtinCalls == 1 );
		CHECK( services.lastBuiltinKind == EngineKind::BuiltinWhisper );
	}

	{
		auto cancellation = std::make_shared<std::atomic<bool>>( false );
		FakeEngineJobServices services;
		services.vulkanCode = 1;
		const EngineJobResult result = EngineJobHost::run(
			configuration, runtime, CancellationToken( cancellation ), true, services, services );
		CHECK( result.code == 0 && result.execution.runtimeBuiltinFallback );
		CHECK( services.fallbackCalls == 0 && services.builtinCalls == 1 );
	}

	{
		EngineExecutionConfiguration ggufConfiguration = configuration;
		EngineExecutionRuntimeFacts ggufRuntime = runtime;
		ggufRuntime.modelFormat = ModelFormat::Gguf;
		FakeEngineJobServices services;
		const EngineJobResult result = EngineJobHost::run(
			ggufConfiguration, ggufRuntime, CancellationToken(), false, services, services );
		CHECK( result.code == 0 && !result.cancelled );
		CHECK( result.execution.plan.selected == EngineKind::TranscribeCppVulkan );
		CHECK( services.vulkanCalls == 1 && services.lastVulkanKind == EngineKind::TranscribeCppVulkan );
		CHECK( services.builtinCalls == 0 && services.fallbackCalls == 0 );
	}

	{
		EngineExecutionConfiguration cudaConfiguration = configuration;
		cudaConfiguration.engineChoice = EngineChoice::WhisperCppCuda;
		EngineExecutionRuntimeFacts cudaRuntime = runtime;
		cudaRuntime.modelFormat = ModelFormat::ClassicGgml;
		cudaRuntime.hasClassicCuda = true;
		FakeEngineJobServices services;
		const EngineJobResult result = EngineJobHost::run(
			cudaConfiguration, cudaRuntime, CancellationToken(), false, services, services );
		CHECK( result.code == -1 && !result.cancelled );
		CHECK( result.execution.engine.engine == EngineKind::WhisperCppCuda );
		CHECK( services.cudaCalls == 1 && services.vulkanCalls == 0 );
		CHECK( services.builtinCalls == 0 && services.fallbackCalls == 0 );
	}

	{
		EngineExecutionConfiguration cudaConfiguration = configuration;
		cudaConfiguration.engineChoice = EngineChoice::TranscribeCppCuda;
		EngineExecutionRuntimeFacts cudaRuntime = runtime;
		cudaRuntime.modelFormat = ModelFormat::Gguf;
		cudaRuntime.hasGgufCuda = true;
		FakeEngineJobServices services;
		const EngineJobResult result = EngineJobHost::run(
			cudaConfiguration, cudaRuntime, CancellationToken(), false, services, services );
		CHECK( result.code == 0 && !result.cancelled );
		CHECK( result.execution.engine.engine == EngineKind::TranscribeCppCuda );
		CHECK( services.ggufCudaCalls == 1 && services.cudaCalls == 0 && services.vulkanCalls == 0 );
		CHECK( services.builtinCalls == 0 && services.fallbackCalls == 0 );
	}

	{
		EngineExecutionConfiguration explicitClassic = configuration;
		explicitClassic.engineChoice = EngineChoice::WhisperCppVulkan;
		EngineExecutionRuntimeFacts mismatch = runtime;
		mismatch.modelFormat = ModelFormat::Gguf;
		FakeEngineJobServices services;
		const EngineJobResult result = EngineJobHost::run(
			explicitClassic, mismatch, CancellationToken(), false, services, services );
		CHECK( result.execution.disposition == EngineExecutionDisposition::RejectedByPlan );
		CHECK( result.code == EngineExecutionCoordinator::unsupportedPlanCode );
		CHECK( result.diagnostic.find( "cannot run this job" ) != std::string::npos );
		CHECK( services.plannedCalls == 1 && services.vulkanCalls == 0 && services.builtinCalls == 0 );
	}

	{
		EngineExecutionConfiguration crisp = configuration;
		crisp.engineChoice = EngineChoice::CrispAsr;
		crisp.useCrispAsr = true;
		crisp.useVulkan = false;
		crisp.modelPath.clear();
		FakeEngineJobServices services;
		FakeLegacyEngineJobServices legacy;
		const EngineJobResult result = EngineJobHost::run(
			crisp, runtime, CancellationToken(), false, services, services, &legacy );
		CHECK( result.code == 0 && legacy.calls == 1 );
		CHECK( services.builtinCalls == 0 && services.vulkanCalls == 0 );
	}

	{
		EngineExecutionConfiguration builtin = configuration;
		builtin.engineChoice = EngineChoice::BuiltinWhisper;
		builtin.useVulkan = false;
		FakeEngineJobServices services;
		services.builtinCode = -77;
		const EngineJobResult result = EngineJobHost::run(
			builtin, runtime, CancellationToken(), false, services, services );
		CHECK( result.code == -77 );
		CHECK( result.execution.engine.status == EngineRunStatus::Failed );
		CHECK( services.builtinCalls == 1 && services.plannedCalls == 1 );
	}

	{
		EngineExecutionConfiguration legacyCrisp = configuration;
		legacyCrisp.engineChoice = EngineChoice::Legacy;
		legacyCrisp.useCrispAsr = true;
		legacyCrisp.useVulkan = false;
		legacyCrisp.modelPath.clear();
		FakeEngineJobServices services;
		FakeLegacyEngineJobServices legacy;
		const EngineJobResult result = EngineJobHost::run(
			legacyCrisp, runtime, CancellationToken(), false, services, services, &legacy );
		CHECK( result.code == 0 && legacy.calls == 1 );
	}

	{
		auto cancellation = std::make_shared<std::atomic<bool>>( true );
		EngineExecutionConfiguration crisp = configuration;
		crisp.engineChoice = EngineChoice::CrispAsr;
		crisp.useCrispAsr = true;
		crisp.useVulkan = false;
		crisp.modelPath.clear();
		FakeEngineJobServices services;
		FakeLegacyEngineJobServices legacy;
		const EngineJobResult result = EngineJobHost::run(
			crisp, runtime, CancellationToken( cancellation ), false, services, services, &legacy );
		CHECK( result.cancelled && result.code == 0 );
		CHECK( legacy.calls == 0 && services.builtinCalls == 0 && services.vulkanCalls == 0 );
	}

	{
		EngineExecutionConfiguration legacyBuiltin = configuration;
		legacyBuiltin.engineChoice = EngineChoice::Legacy;
		legacyBuiltin.useCrispAsr = false;
		legacyBuiltin.useVulkan = false;
		FakeEngineJobServices services;
		const EngineJobResult result = EngineJobHost::run(
			legacyBuiltin, runtime, CancellationToken(), false, services, services );
		CHECK( result.code == 0 && services.builtinCalls == 1 );
	}

	{
		auto cancellation = std::make_shared<std::atomic<bool>>( true );
		EngineExecutionConfiguration builtin = configuration;
		builtin.engineChoice = EngineChoice::BuiltinWhisper;
		builtin.useVulkan = false;
		FakeEngineJobServices services;
		const EngineJobResult result = EngineJobHost::run(
			builtin, runtime, CancellationToken( cancellation ), false, services, services );
		CHECK( result.cancelled && result.code == 0 );
		CHECK( services.plannedCalls == 1 && services.builtinCalls == 0 );
	}

	{
		auto cancellation = std::make_shared<std::atomic<bool>>( false );
		EngineExecutionConfiguration autoVulkan = configuration;
		FakeEngineJobServices services;
		services.vulkanCode = 1;
		services.cancelOnVulkan = true;
		services.cancellationFlag = cancellation;
		const EngineJobResult result = EngineJobHost::run(
			autoVulkan, runtime, CancellationToken( cancellation ), false, services, services );
		CHECK( result.cancelled && result.code == 0 );
		CHECK( services.vulkanCalls == 1 && services.fallbackCalls == 0 && services.builtinCalls == 0 );
	}

	{
		FakeEngineJobServices services;
		services.vulkanCode = 1;
		services.fallbackCode = -9;
		const EngineJobResult result = EngineJobHost::run(
			configuration, runtime, CancellationToken(), false, services, services );
		CHECK( result.code == -9 );
		CHECK( result.execution.engine.status == EngineRunStatus::Failed );
		CHECK( services.fallbackCalls == 1 && services.builtinCalls == 0 );
	}
}



static void testEngineExecutionEventContract()
{
	CHECK( engineCallbackDecision( EngineExecutionState::Running ) == EngineCallbackDecision::Allow );
	CHECK( engineCallbackDecision( EngineExecutionState::Stopping ) == EngineCallbackDecision::Stop );
	CHECK( engineCallbackDecision( EngineExecutionState::Idle ) == EngineCallbackDecision::Reject );
	CHECK( engineCallbackDecision( EngineExecutionState::Committing ) == EngineCallbackDecision::Reject );
	CHECK( engineCallbackDecision( EngineExecutionState::Invalid ) == EngineCallbackDecision::Reject );

	FakeEngineExecutionEvents host;
	CHECK( host.onNewSegments( nullptr, 4 ) == 17 );
	CHECK( host.lastCount == 4 );
	CHECK( host.onProgress( 0.75 ) == 23 );
	CHECK( host.lastProgress == 0.75 );
	CHECK( host.executionState() == EngineExecutionState::Running );
	host.state = EngineExecutionState::Stopping;
	CHECK( engineCallbackDecision( host.executionState() ) == EngineCallbackDecision::Stop );
}

static void testEngineExecutionCoordinator()
{
	using namespace WhisperDesktop;
	EngineRequest request;
	request.choice = EngineChoice::AutoVulkan;
	request.hasWhisperModel = true;
	request.hasOutput = true;
	request.durationKnown = true;
	request.durationTicks = minimumVulkanDuration;
	request.modelFormat = ModelFormat::ClassicGgml;
	request.hasClassicVulkan = true;

	// Unsupported is the only runtime outcome that permits the planned fallback.
	{
		std::atomic<bool> cancel{ false };
		int classicCalls = 0, builtinCalls = 0, reopenCalls = 0, plannedCalls = 0;
		EngineExecutionCallbacks callbacks;
		callbacks.whisperCppVulkan = [&]( const EngineInvocation& invocation )
		{
			++classicCalls; CHECK( invocation.plan.selected == EngineKind::WhisperCppVulkan );
			return std::int32_t( 1 );
		};
		callbacks.builtinWhisper = [&]( const EngineInvocation& invocation )
		{
			++builtinCalls; CHECK( invocation.plan.selected == EngineKind::BuiltinWhisper );
			return std::int32_t( 0 );
		};
		callbacks.prepareBuiltinFallback = [&] { ++reopenCalls; return std::int32_t( 0 ); };
		callbacks.onPlanned = [&]( const EnginePlan& plan )
		{ ++plannedCalls; CHECK( plan.selected == EngineKind::WhisperCppVulkan ); };
		const auto result = EngineExecutionCoordinator::execute(
			request, 101, CancellationToken( cancel ), false, callbacks );
		CHECK( result.disposition == EngineExecutionDisposition::Dispatched );
		CHECK( result.plan.selected == EngineKind::WhisperCppVulkan );
		CHECK( result.engine.status == EngineRunStatus::Completed );
		CHECK( result.engine.engine == EngineKind::BuiltinWhisper );
		CHECK( result.runtimeBuiltinFallback );
		CHECK( classicCalls == 1 && builtinCalls == 1 && reopenCalls == 1 && plannedCalls == 1 );
	}

	// Reusable PCM avoids reopening the media reader during fallback.
	{
		std::atomic<bool> cancel{ false };
		int builtinCalls = 0, reopenCalls = 0;
		EngineExecutionCallbacks callbacks;
		callbacks.whisperCppVulkan = []( const EngineInvocation& ) { return std::int32_t( 1 ); };
		callbacks.builtinWhisper = [&]( const EngineInvocation& ) { ++builtinCalls; return std::int32_t( 0 ); };
		callbacks.prepareBuiltinFallback = [&] { ++reopenCalls; return std::int32_t( 0 ); };
		const auto result = EngineExecutionCoordinator::execute(
			request, 102, CancellationToken( cancel ), true, callbacks );
		CHECK( result.engine.status == EngineRunStatus::Completed );
		CHECK( builtinCalls == 1 && reopenCalls == 0 );
	}

	// Cancellation during the Vulkan callback suppresses both reader reopen and fallback.
	{
		std::atomic<bool> cancel{ false };
		int builtinCalls = 0, reopenCalls = 0;
		EngineExecutionCallbacks callbacks;
		callbacks.whisperCppVulkan = [&]( const EngineInvocation& )
		{ cancel.store( true, std::memory_order_release ); return std::int32_t( 1 ); };
		callbacks.builtinWhisper = [&]( const EngineInvocation& ) { ++builtinCalls; return std::int32_t( 0 ); };
		callbacks.prepareBuiltinFallback = [&] { ++reopenCalls; return std::int32_t( 0 ); };
		const auto result = EngineExecutionCoordinator::execute(
			request, 103, CancellationToken( cancel ), false, callbacks );
		CHECK( result.engine.status == EngineRunStatus::Cancelled );
		CHECK( builtinCalls == 0 && reopenCalls == 0 );
	}

	// Explicit classic CUDA selection dispatches through its own backend adapter.
	{
		std::atomic<bool> cancel{ false };
		EngineRequest cudaRequest = request;
		cudaRequest.choice = EngineChoice::WhisperCppCuda;
		cudaRequest.hasClassicCuda = true;
		int cudaCalls = 0;
		EngineExecutionCallbacks callbacks;
		callbacks.whisperCppCuda = [&]( const EngineInvocation& invocation )
			{ ++cudaCalls; CHECK( invocation.plan.selected == EngineKind::WhisperCppCuda ); return std::int32_t( 0 ); };
		const auto result = EngineExecutionCoordinator::execute(
			cudaRequest, 104, CancellationToken( cancel ), false, callbacks );
		CHECK( result.disposition == EngineExecutionDisposition::Dispatched );
		CHECK( result.plan.selected == EngineKind::WhisperCppCuda );
		CHECK( result.engine.status == EngineRunStatus::Completed && cudaCalls == 1 );
	}

	// Explicit GGUF CUDA selection dispatches through transcribe.cpp, never Vulkan.
	{
		std::atomic<bool> cancel{ false };
		EngineRequest cudaRequest = request;
		cudaRequest.choice = EngineChoice::TranscribeCppCuda;
		cudaRequest.modelFormat = ModelFormat::Gguf;
		cudaRequest.hasGgufCuda = true;
		int cudaCalls = 0, vulkanCalls = 0;
		EngineExecutionCallbacks callbacks;
		callbacks.transcribeCppCuda = [&]( const EngineInvocation& invocation )
			{ ++cudaCalls; CHECK( invocation.plan.selected == EngineKind::TranscribeCppCuda ); return std::int32_t( 0 ); };
		callbacks.transcribeCppVulkan = [&]( const EngineInvocation& ) { ++vulkanCalls; return std::int32_t( 0 ); };
		const auto result = EngineExecutionCoordinator::execute(
			cudaRequest, 104, CancellationToken( cancel ), false, callbacks );
		CHECK( result.disposition == EngineExecutionDisposition::Dispatched );
		CHECK( result.plan.selected == EngineKind::TranscribeCppCuda );
		CHECK( result.engine.status == EngineRunStatus::Completed && cudaCalls == 1 && vulkanCalls == 0 );
	}

	// Explicit model-format mismatch remains a hard preflight failure.
	{
		std::atomic<bool> cancel{ false };
		EngineRequest explicitRequest = request;
		explicitRequest.choice = EngineChoice::WhisperCppVulkan;
		explicitRequest.modelFormat = ModelFormat::Gguf;
		int calls = 0;
		EngineExecutionCallbacks callbacks;
		callbacks.whisperCppVulkan = [&]( const EngineInvocation& ) { ++calls; return std::int32_t( 0 ); };
		callbacks.builtinWhisper = [&]( const EngineInvocation& ) { ++calls; return std::int32_t( 0 ); };
		const auto result = EngineExecutionCoordinator::execute(
			explicitRequest, 104, CancellationToken( cancel ), false, callbacks );
		CHECK( result.disposition == EngineExecutionDisposition::RejectedByPlan );
		CHECK( result.plan.fallback == EngineFallback::ModelFormatMismatch );
		CHECK( result.engine.status == EngineRunStatus::Failed );
		CHECK( calls == 0 );
	}

	// Auto accelerator selection has no recording-duration threshold: short and
	// unknown-duration recordings may use a compatible GPU just like long ones.
	{
		std::atomic<bool> cancel{ false };
		EngineRequest shortRequest = request;
		shortRequest.durationTicks = minimumVulkanDuration - 1;
		int classicCalls = 0, builtinCalls = 0;
		EngineExecutionCallbacks callbacks;
		callbacks.whisperCppVulkan = [&]( const EngineInvocation& ) { ++classicCalls; return std::int32_t( 0 ); };
		callbacks.builtinWhisper = [&]( const EngineInvocation& ) { ++builtinCalls; return std::int32_t( 0 ); };
		const auto result = EngineExecutionCoordinator::execute(
			shortRequest, 105, CancellationToken( cancel ), false, callbacks );
		CHECK( result.plan.fallback == EngineFallback::None );
		CHECK( result.engine.engine == EngineKind::WhisperCppVulkan && result.engine.status == EngineRunStatus::Completed );
		CHECK( builtinCalls == 0 && classicCalls == 1 );
		EngineRequest unknown = request;
		unknown.durationKnown = false;
		unknown.durationTicks = 0;
		const auto unknownResult = EngineExecutionCoordinator::execute(
			unknown, 106, CancellationToken( cancel ), false, callbacks );
		CHECK( unknownResult.plan.fallback == EngineFallback::None );
		CHECK( unknownResult.engine.engine == EngineKind::WhisperCppVulkan );
	}
	// Explicit Vulkan without an output file is rejected without running either adapter.
	{
		std::atomic<bool> cancel{ false };
		EngineRequest noOutput = request;
		noOutput.choice = EngineChoice::WhisperCppVulkan;
		noOutput.hasOutput = false;
		int calls = 0;
		EngineExecutionCallbacks callbacks;
		callbacks.whisperCppVulkan = [&]( const EngineInvocation& ) { ++calls; return std::int32_t( 0 ); };
		callbacks.builtinWhisper = [&]( const EngineInvocation& ) { ++calls; return std::int32_t( 0 ); };
		const auto result = EngineExecutionCoordinator::execute(
			noOutput, 107, CancellationToken( cancel ), false, callbacks );
		CHECK( result.disposition == EngineExecutionDisposition::RejectedByPlan );
		CHECK( result.plan.fallback == EngineFallback::OutputRequired && calls == 0 );
	}

	// Auto mode uses the built-in engine when the matching Vulkan executable is unavailable.
	{
		std::atomic<bool> cancel{ false };
		EngineRequest unavailable = request;
		unavailable.hasClassicVulkan = false;
		int classicCalls = 0, builtinCalls = 0;
		EngineExecutionCallbacks callbacks;
		callbacks.whisperCppVulkan = [&]( const EngineInvocation& ) { ++classicCalls; return std::int32_t( 0 ); };
		callbacks.builtinWhisper = [&]( const EngineInvocation& ) { ++builtinCalls; return std::int32_t( 0 ); };
		const auto result = EngineExecutionCoordinator::execute(
			unavailable, 108, CancellationToken( cancel ), false, callbacks );
		CHECK( result.plan.fallback == EngineFallback::EngineUnavailable );
		CHECK( result.engine.engine == EngineKind::BuiltinWhisper );
		CHECK( builtinCalls == 1 && classicCalls == 0 );
	}

	// Failed is not Unsupported: no built-in retry or reader reopen is allowed.
	{
		std::atomic<bool> cancel{ false };
		int builtinCalls = 0, reopenCalls = 0;
		EngineExecutionCallbacks callbacks;
		callbacks.whisperCppVulkan = []( const EngineInvocation& ) { return std::int32_t( -77 ); };
		callbacks.builtinWhisper = [&]( const EngineInvocation& ) { ++builtinCalls; return std::int32_t( 0 ); };
		callbacks.prepareBuiltinFallback = [&] { ++reopenCalls; return std::int32_t( 0 ); };
		const auto result = EngineExecutionCoordinator::execute(
			request, 109, CancellationToken( cancel ), false, callbacks );
		CHECK( result.engine.status == EngineRunStatus::Failed && result.engine.nativeCode == -77 );
		CHECK( builtinCalls == 0 && reopenCalls == 0 );
	}

	// Failed input preparation must not proceed into built-in transcription.
	{
		std::atomic<bool> cancel{ false };
		EngineExecutionCallbacks callbacks;
		callbacks.whisperCppVulkan = []( const EngineInvocation& ) { return std::int32_t( 1 ); };
		callbacks.builtinWhisper = []( const EngineInvocation& ) { return std::int32_t( 0 ); };
		callbacks.prepareBuiltinFallback = [] { return std::int32_t( -23 ); };
		const auto result = EngineExecutionCoordinator::execute(
			request, 110, CancellationToken( cancel ), false, callbacks );
		CHECK( result.engine.status == EngineRunStatus::Failed && result.engine.nativeCode == -23 );
	}
	// GGUF auto selection must route to the transcribe.cpp Vulkan adapter, not
	// the classic GGML adapter, while preserving the same host contract.
	{
		std::atomic<bool> cancel{ false };
		EngineRequest gguf = request;
		gguf.modelFormat = ModelFormat::Gguf;
		gguf.hasClassicVulkan = false;
		gguf.hasGgufVulkan = true;
		int classicCalls = 0, ggufCalls = 0;
		EngineExecutionCallbacks callbacks;
		callbacks.whisperCppVulkan = [&]( const EngineInvocation& ) { ++classicCalls; return std::int32_t( 0 ); };
		callbacks.transcribeCppVulkan = [&]( const EngineInvocation& invocation )
		{
			++ggufCalls;
			CHECK( invocation.plan.selected == EngineKind::TranscribeCppVulkan );
			return std::int32_t( 0 );
		};
		const auto result = EngineExecutionCoordinator::execute(
			gguf, 111, CancellationToken( cancel ), false, callbacks );
		CHECK( result.plan.selected == EngineKind::TranscribeCppVulkan );
		CHECK( result.engine.status == EngineRunStatus::Completed );
		CHECK( ggufCalls == 1 && classicCalls == 0 );
	}

	// Cancellation already requested before dispatch prevents any host callback.
	{
		std::atomic<bool> cancel{ true };
		int calls = 0;
		EngineExecutionCallbacks callbacks;
		callbacks.whisperCppVulkan = [&]( const EngineInvocation& ) { ++calls; return std::int32_t( 0 ); };
		callbacks.builtinWhisper = [&]( const EngineInvocation& ) { ++calls; return std::int32_t( 0 ); };
		const auto result = EngineExecutionCoordinator::execute(
			request, 112, CancellationToken( cancel ), false, callbacks );
		CHECK( result.engine.status == EngineRunStatus::Cancelled );
		CHECK( calls == 0 );
	}

	// Exceptions at the host boundary become a failed engine result and do not
	// escape the WTL-free coordinator or initiate a fallback.
	{
		std::atomic<bool> cancel{ false };
		int builtinCalls = 0, reopenCalls = 0;
		EngineExecutionCallbacks callbacks;
		callbacks.whisperCppVulkan = []( const EngineInvocation& ) -> std::int32_t
		{ throw 1; };
		callbacks.builtinWhisper = [&]( const EngineInvocation& ) { ++builtinCalls; return std::int32_t( 0 ); };
		callbacks.prepareBuiltinFallback = [&] { ++reopenCalls; return std::int32_t( 0 ); };
		const auto result = EngineExecutionCoordinator::execute(
			request, 113, CancellationToken( cancel ), false, callbacks );
		CHECK( result.engine.status == EngineRunStatus::Failed );
		CHECK( builtinCalls == 0 && reopenCalls == 0 );
	}

	// Explicit Vulkan remains strict at runtime: Unsupported must not retry built-in
	// or reopen the media reader, even when the Vulkan adapter declines the input.
	{
		std::atomic<bool> cancel{ false };
		EngineRequest explicitRequest = request;
		explicitRequest.choice = EngineChoice::WhisperCppVulkan;
		int classicCalls = 0, builtinCalls = 0, reopenCalls = 0;
		EngineExecutionCallbacks callbacks;
		callbacks.whisperCppVulkan = [&]( const EngineInvocation& ) { ++classicCalls; return std::int32_t( 1 ); };
		callbacks.builtinWhisper = [&]( const EngineInvocation& ) { ++builtinCalls; return std::int32_t( 0 ); };
		callbacks.prepareBuiltinFallback = [&] { ++reopenCalls; return std::int32_t( 0 ); };
		const auto result = EngineExecutionCoordinator::execute(
			explicitRequest, 114, CancellationToken( cancel ), false, callbacks );
		CHECK( result.plan.selected == EngineKind::WhisperCppVulkan );
		CHECK( !result.plan.allowBuiltinFallback );
		CHECK( result.engine.status == EngineRunStatus::Unsupported );
		CHECK( result.engine.nativeCode == 1 );
		CHECK( classicCalls == 1 && builtinCalls == 0 && reopenCalls == 0 );
	}

	// An explicit Vulkan failure preserves its native error and never retries.
	{
		std::atomic<bool> cancel{ false };
		EngineRequest explicitRequest = request;
		explicitRequest.choice = EngineChoice::WhisperCppVulkan;
		int builtinCalls = 0, reopenCalls = 0;
		EngineExecutionCallbacks callbacks;
		callbacks.whisperCppVulkan = []( const EngineInvocation& ) { return std::int32_t( -77 ); };
		callbacks.builtinWhisper = [&]( const EngineInvocation& ) { ++builtinCalls; return std::int32_t( 0 ); };
		callbacks.prepareBuiltinFallback = [&] { ++reopenCalls; return std::int32_t( 0 ); };
		const auto result = EngineExecutionCoordinator::execute(
			explicitRequest, 115, CancellationToken( cancel ), false, callbacks );
		CHECK( result.engine.status == EngineRunStatus::Failed && result.engine.nativeCode == -77 );
		CHECK( builtinCalls == 0 && reopenCalls == 0 );
	}

}

static void testOutputPathNoOverwrite()
{
	using namespace WhisperDesktop;
	std::vector<std::wstring> occupied =
	{
		L"record (1).srt.audit.txt",
		L"record (2).srt"
	};
	auto exists = [&]( const std::wstring& path )
	{
		return std::find( occupied.begin(), occupied.end(), path ) != occupied.end();
	};
	std::wstring selected;
	CHECK( chooseUnusedOutputPath( L"record.srt", exists, selected ) );
	CHECK( selected == L"record (3).srt" );
	occupied.clear();
	CHECK( chooseUnusedOutputPath( L"record.srt", exists, selected ) );
	CHECK( selected == L"record (1).srt" );
}


static void testHeadlessEngineExecutionEvents()
{
	using namespace WhisperDesktop;
	JobCoordinator coordinator;
	const JobHandle job = coordinator.beginJob();
	CHECK( job && coordinator.transition( job.id, JobState::Running ) );
	HeadlessEngineExecutionEvents sink;
	EngineExecutionConfiguration configuration;
	configuration.jobId = job.id;
	EngineExecutionContext context( coordinator, configuration, job.cancellation, &sink );
	CHECK( context.executionState() == EngineExecutionState::Running );
	CHECK( context.onNewSegments( nullptr, 3 ) == 0 );
	CHECK( context.onProgress( 0.5 ) == 0 );
	context.onStage( EngineExecutionStage::RunningEngine, job.id );
	CHECK( context.requestCancellation() );
	CHECK( context.executionState() == EngineExecutionState::Stopping );
	CHECK( context.onNewSegments( nullptr, 1 ) == 1 );
	CHECK( context.onProgress( 0.9 ) == 1 );
	CHECK( coordinator.finishJob( job.id, JobState::Stopped ) );
	CHECK( sink.executionState() == EngineExecutionState::Invalid );
}



static void testHeadlessJobConfigurationMapping()
{
	using namespace WhisperDesktop;
	using namespace WhisperDesktop::HeadlessJob;
	Request request;
	request.inputPath = L"C:\\Audio\\voice.wav";
	request.outputPath = L"C:\\Out\\voice.srt";
	request.outputMode = OutputMode::File;
	request.outputFormat = OutputFormat::WebVtt;
	request.formatSpecified = true;
	request.engine = Engine::TranscribeCppVulkan;
	request.engineSpecified = true;
	request.languageSpecified = true;
	request.translateSpecified = true;
	request.translate = true;
	request.vadMode = VadMode::ExplicitModel;
	request.vadModelPath = L"C:\\App\\silero_vad.onnx";
	request.audioVerification = AudioVerification::Disabled;
	request.replaceOutput = true;
	request.modelPathOverride = L"C:\\Models\\persian.gguf";

	HeadlessSavedPreferences saved;
	saved.engineChoice = static_cast<std::uint32_t>( EngineChoice::CrispAsr );
	saved.rememberedWhisperEngineChoice = static_cast<std::uint32_t>( EngineChoice::WhisperCppVulkan );
	saved.language = 0x6E65;
	saved.translate = false;
	saved.outputFormat = EngineOutputFormat::SubRip;
	saved.vadEnabled = false;
	saved.verifyAudio = true;
	saved.vulkanOptions.classicThreads = 4;
	saved.vulkanOptions.ggufThreads = 6;
	EngineExecutionConfiguration config;
	auto result = buildHeadlessExecutionConfiguration( request, saved, 0x6172, 42,
		L"C:\\Models\\medium.bin", config );
	CHECK( static_cast<bool>( result ) );
	CHECK( config.jobId == 42 && config.inputPath == request.inputPath );
	CHECK( config.outputPath == request.outputPath && config.finalOutputPath == request.outputPath );
	CHECK( config.modelPath == request.modelPathOverride );
	CHECK( config.language == 0x6172 && config.translate );
	CHECK( config.engineChoice == EngineChoice::TranscribeCppVulkan && config.useVulkan && !config.useCrispAsr );
	CHECK( config.outputFormat == EngineOutputFormat::WebVtt && config.replaceExistingOutput );
	CHECK( config.useVad && config.vadModelPath == request.vadModelPath && !config.verifyAudio );
	CHECK( config.vulkanOptions.classicThreads == 4 && config.vulkanOptions.ggufThreads == 6 );

	request = Request{};
	request.inputPath = L"voice.wav";
	request.outputMode = OutputMode::None;
	request.engineSpecified = false;
	request.formatSpecified = false;
	request.translateSpecified = false;
	request.vadMode = VadMode::SavedDefault;
	request.audioVerification = AudioVerification::SavedDefault;
	saved.engineChoice = static_cast<std::uint32_t>( EngineChoice::CrispAsr );
	saved.rememberedWhisperEngineChoice = static_cast<std::uint32_t>( EngineChoice::AutoVulkan );
	saved.language = 0x6172;
	saved.translate = true;
	saved.outputFormat = EngineOutputFormat::SubRipWords;
	saved.vadEnabled = true;
	saved.vadModelPath = L"C:\\App\\silero_vad.onnx";
	saved.verifyAudio = false;
	result = buildHeadlessExecutionConfiguration( request, saved, 0x6E65, 43,
		L"C:\\Models\\medium.bin", config );
	CHECK( static_cast<bool>( result ) );
	CHECK( config.engineChoice == EngineChoice::AutoVulkan && config.useVulkan );
	CHECK( config.language == 0x6172 && config.translate );
	CHECK( config.outputFormat == EngineOutputFormat::None && config.outputPath.empty() );
	CHECK( config.useVad && config.vadModelPath == saved.vadModelPath && !config.verifyAudio );
	CHECK( !config.replaceExistingOutput );

	// Missing lastWhisperEngineChoice must fall back to the legacy Vulkan toggle,
	// just like the GUI selectors. Default-initialized preferences use UINT32_MAX
	// as the missing-value sentinel rather than silently preferring Built-in.
	HeadlessSavedPreferences missingRemembered;
	CHECK( missingRemembered.engineChoice == UINT32_MAX );
	CHECK( missingRemembered.rememberedWhisperEngineChoice == UINT32_MAX );
	missingRemembered.engineChoice = static_cast<std::uint32_t>( EngineChoice::CrispAsr );
	missingRemembered.legacyVulkanEnabled = true;
	result = buildHeadlessExecutionConfiguration( request, missingRemembered, 0x6E65, 431,
		L"C:\\Models\\medium.bin", config );
	CHECK( static_cast<bool>( result ) );
	CHECK( config.engineChoice == EngineChoice::AutoVulkan && config.useVulkan && !config.useCrispAsr );
	missingRemembered.legacyVulkanEnabled = false;
	result = buildHeadlessExecutionConfiguration( request, missingRemembered, 0x6E65, 432,
		L"C:\\Models\\medium.bin", config );
	CHECK( static_cast<bool>( result ) );
	CHECK( config.engineChoice == EngineChoice::BuiltinWhisper && !config.useVulkan && !config.useCrispAsr );

	missingRemembered.engineChoice = UINT32_MAX;
	missingRemembered.legacyVulkanEnabled = true;
	result = buildHeadlessExecutionConfiguration( request, missingRemembered, 0x6E65, 433,
		L"C:\\Models\\medium.bin", config );
	CHECK( static_cast<bool>( result ) );
	CHECK( config.engineChoice == EngineChoice::AutoVulkan && config.useVulkan );

	result = buildHeadlessExecutionConfiguration( request, saved, UINT32_MAX, 44,
		L"C:\\Models\\medium.bin", config );
	CHECK( static_cast<bool>( result ) && config.language == saved.language );
	request.languageSpecified = true;
	result = buildHeadlessExecutionConfiguration( request, saved, UINT32_MAX, 44,
		L"C:\\Models\\medium.bin", config );
	CHECK( result.error == HeadlessConfigurationError::InvalidLanguage );
	request.languageSpecified = false;
	request.engineSpecified = true;
	request.engine = Engine::BuiltinWhisper;
	request.formatSpecified = false;
	result = buildHeadlessExecutionConfiguration( request, saved, 0x6E65, 45,
		L"C:\\Models\\medium.bin", config );
	CHECK( static_cast<bool>( result ) );
	CHECK( config.engineChoice == EngineChoice::BuiltinWhisper && !config.useVulkan );
	request.engineSpecified = true;
	request.engine = Engine::WhisperCppCuda;
	result = buildHeadlessExecutionConfiguration( request, missingRemembered, 0x6E65, 46,
		L"C:\\Models\\medium.bin", config );
	CHECK( static_cast<bool>( result ) );
	// A CUDA selection must not leak into the legacy Vulkan execution flag.
	CHECK( config.engineChoice == EngineChoice::WhisperCppCuda && !config.useVulkan );

	// CrispASR is presence-gated like the GUI: an explicit selection requires the
	// executable next to the app; a saved CrispASR choice falls back to the remembered
	// Whisper engine when it is absent (the missingRemembered cases above cover the
	// default-unavailable path). CrispASR also drops translate and the Whisper VAD.
	request = Request{};
	request.inputPath = L"voice.wav";
	request.outputPath = L"voice.srt";
	request.engine = Engine::CrispAsr;
	request.engineSpecified = true;
	request.translateSpecified = true;
	request.translate = true;
	request.vadMode = VadMode::ExplicitModel;
	request.vadModelPath = L"C:\\App\\silero_vad.onnx";
	saved.engineChoice = static_cast<std::uint32_t>( EngineChoice::BuiltinWhisper );
	saved.rememberedWhisperEngineChoice = static_cast<std::uint32_t>( EngineChoice::AutoVulkan );
	saved.vadEnabled = true;
	saved.vadModelPath = L"C:\\App\\silero_vad.onnx";
	result = buildHeadlessExecutionConfiguration( request, saved, 0x6E65, 47,
		L"", config, false );
	CHECK( result.error == HeadlessConfigurationError::CrispAsrUnavailable );
	result = buildHeadlessExecutionConfiguration( request, saved, 0x6E65, 47,
		L"", config, true );
	CHECK( static_cast<bool>( result ) );
	CHECK( config.engineChoice == EngineChoice::CrispAsr && config.useCrispAsr && !config.useVulkan );
	CHECK( !config.translate && !config.useVad && config.vadModelPath.empty() );
	CHECK( config.modelPath.empty() );

	request.engineSpecified = false;
	saved.engineChoice = static_cast<std::uint32_t>( EngineChoice::CrispAsr );
	result = buildHeadlessExecutionConfiguration( request, saved, 0x6E65, 48,
		L"", config, true );
	CHECK( static_cast<bool>( result ) && config.engineChoice == EngineChoice::CrispAsr && config.useCrispAsr );
	result = buildHeadlessExecutionConfiguration( request, saved, 0x6E65, 48,
		L"", config, false );
	CHECK( static_cast<bool>( result ) && config.engineChoice == EngineChoice::AutoVulkan && !config.useCrispAsr );
}


static void testCudaCliAndProcessAdapter()
{
	using namespace WhisperDesktop;
	CudaCli::Options o;o.executable=L"C:\\Program Files\\Whisper\\whisper-cli.exe";o.model=L"D:\\Models\\medium.bin";o.input=L"C:\\Temp\\input.wav";o.outputPrefix=L"C:\\Temp\\out";o.language="fa";o.translate=true;o.device=1;o.threads=6;
	auto cmd=CudaCli::buildCommandLine(o);CHECK(!cmd.empty()&&cmd.find(L"-dev 1")!=std::wstring::npos);CHECK(cmd.find(L"-ng")==std::wstring::npos&&cmd.find(L"-tr")!=std::wstring::npos&&cmd.find(L"-t 6")!=std::wstring::npos);
	o.device=128;CHECK(CudaCli::buildCommandLine(o).empty());int p=-1;CHECK(CudaCli::parseProgress("whisper_print_progress_callback: progress =  42%",p)&&p==42);CHECK(!CudaCli::parseProgress("ggml_vulkan: 0 = NVIDIA GPU",p));
	const std::string srt="1\r\n00:00:01,000 --> 00:00:02,500\r\nHello CUDA\r\n\r\n";std::vector<TranscriptModel::Cue> cues;CHECK(CudaCli::parseSrt(srt,cues)&&cues.size()==1);
	if(cues.size()==1){CHECK(cues[0].begin==10000000ULL&&cues[0].end==25000000ULL);CHECK(cues[0].text=="Hello CUDA");}
	CudaEngineProcess::Request r;r.options=o;r.options.device=0;r.outputPath=L"C:\\Temp\\out.srt";r.workingDirectory=L"C:\\Temp";r.dllSearchPath=L"C:\\CUDA\\bin";
	std::atomic<bool> cancel{false};int runs=0,reads=0,stages=0;double progress=0;CudaEngineProcess::Services s;
	s.runProcess=[&](const std::wstring&c,const std::wstring&d,const std::wstring&dll,const CancellationToken&t,std::uint32_t&exit,const CudaEngineProcess::LineHandler&line){++runs;CHECK(c.find(L"-dev 0")!=std::wstring::npos);CHECK(d==r.workingDirectory&&dll==r.dllSearchPath&&!t.requested());CHECK(line("whisper_print_progress_callback: progress =  75%"));exit=0;return std::int32_t(0);};
	s.readOutput=[&](const std::wstring&path,std::string&out){++reads;CHECK(path==r.outputPath);out=srt;return std::int32_t(0);};s.onRunning=[&]{++stages;};s.onProgress=[&](double v){progress=v;};
	auto result=CudaEngineProcess::run(r,CancellationToken(cancel),s);CHECK(result.processCode==0&&result.exitCode==0&&result.outputCode==0&&!result.cancelled&&result.cues.size()==1);CHECK(runs==1&&reads==1&&stages==1&&progress==0.775);
	std::atomic<bool> pre{true};runs=reads=0;auto stopped=CudaEngineProcess::run(r,CancellationToken(pre),s);CHECK(stopped.cancelled&&stopped.processCode==1&&runs==0&&reads==0);
}

static void testTranscribeCudaCliProtocol()
{
	using namespace WhisperDesktop;
	TranscribeCudaCli::Options options;
	options.executable = L"C:\\App\\gguf-cuda\\transcribe-cli.exe";
	options.model = L"C:\\Models\\whisper.gguf";
	options.batchList = L"C:\\Temp\\batch.txt";
	options.device = 3;
	options.threads = 4;
	options.language = "fa";
	options.translate = true;
	const auto command = TranscribeCudaCli::buildCommandLine( options );
	CHECK( !command.empty() );
	CHECK( command.find( L"--backend cuda" ) != std::wstring::npos );
	CHECK( command.find( L"--device 3" ) != std::wstring::npos );
	CHECK( command.find( L"--batch-jsonl" ) != std::wstring::npos );
	CHECK( command.find( L"--backend vulkan" ) == std::wstring::npos );
	CHECK( command.find( L"-ng" ) == std::wstring::npos );
	CHECK( command.find( L" -q " ) != std::wstring::npos );
	options.device = -1;
	CHECK( !TranscribeCudaCli::valid( options ) );
	options.device = 128;
	CHECK( !TranscribeCudaCli::valid( options ) );

	TranscribeCudaCli::Batch batch;
	CHECK( batch.parse( R"({"type":"batch_header","load_ms":12})" ) );
	CHECK( batch.parse( R"({"file":"input.wav","text":"hello","segments":[{"t0_ms":120,"t1_ms":860,"text":" hello"}]})" ) );
	CHECK( batch.complete() );
	CHECK( batch.cues.size() == 1 );
	if( batch.cues.size() == 1 ) {
		CHECK( batch.cues[0].begin == 1200000 );
		CHECK( batch.cues[0].end == 8600000 );
	}
	TranscribeCudaCli::Batch maximumTimestamp;
	CHECK( maximumTimestamp.parse( R"({"type":"batch_header","load_ms":12})" ) );
	CHECK( maximumTimestamp.parse( R"({"file":"input.wav","text":"edge","segments":[{"t0_ms":922337203685476,"t1_ms":922337203685477,"text":" edge"}]})" ) );
	CHECK( maximumTimestamp.complete() );
	CHECK( maximumTimestamp.cues.size() == 1 );
	if( maximumTimestamp.cues.size() == 1 ) {
		CHECK( maximumTimestamp.cues[0].begin == 9223372036854760000ULL );
		CHECK( maximumTimestamp.cues[0].end == 9223372036854770000ULL );
	}
	TranscribeCudaCli::Batch overflowingTimestamp;
	CHECK( overflowingTimestamp.parse( R"({"type":"batch_header","load_ms":12})" ) );
	CHECK( !overflowingTimestamp.parse( R"({"file":"input.wav","text":"overflow","segments":[{"t0_ms":922337203685477,"t1_ms":922337203685478,"text":" overflow"}]})" ) );
	TranscribeCudaCli::Batch missingLoadTime;
	CHECK( !missingLoadTime.parse( R"({"type":"batch_header"})" ) );
	TranscribeCudaCli::Batch negativeLoadTime;
	CHECK( !negativeLoadTime.parse( R"({"type":"batch_header","load_ms":-1})" ) );
	TranscribeCudaCli::Batch inconsistentText;
	CHECK( inconsistentText.parse( R"({"type":"batch_header","load_ms":12})" ) );
	CHECK( !inconsistentText.parse( R"({"file":"input.wav","text":"","segments":[{"t0_ms":0,"t1_ms":10,"text":"hello"}]})" ) );

	TranscribeCudaCli::Batch emptyBatch;
	CHECK( emptyBatch.parse( R"({"type":"batch_header","load_ms":12})" ) );
	CHECK( emptyBatch.parse( R"({"file":"input.wav","text":"","segments":[]})", "input.wav", true ) );
	CHECK( emptyBatch.complete( true ) );
	CHECK( emptyBatch.cues.empty() );
	TranscribeCudaCli::Batch noSpeech;
	CHECK( noSpeech.parse( R"({"type":"batch_header","load_ms":12})" ) );
	CHECK( noSpeech.parse( R"({"file":"input.wav","text":""})", "input.wav", true ) );
	CHECK( noSpeech.complete( true ) );
	TranscribeCudaCli::Batch missingTimestamps;
	CHECK( missingTimestamps.parse( R"({"type":"batch_header","load_ms":12})" ) );
	CHECK( !missingTimestamps.parse( R"({"file":"input.wav","text":"un-timed output"})", "input.wav", true ) );

	TranscribeCudaCli::Batch wrongFile;
	CHECK( wrongFile.parse( R"({"type":"batch_header","load_ms":12})" ) );
	CHECK( !wrongFile.parse( R"({"file":"other.wav","text":"","segments":[]})", "input.wav", true ) );
	TranscribeCudaCli::Batch truncated;
	CHECK( truncated.parse( R"({"type":"batch_header","load_ms":12.0})" ) );
	CHECK( truncated.parse( R"({"file":"input.wav","text":"partial result","segments":[{"t0_ms":120,"t1_ms":860,"text":" partial result"}],"error":"output truncated: decode hit the context/generation cap before end-of-stream"})" ) );
	CHECK( truncated.complete() && truncated.partial );
	CHECK( truncated.statusMessage.find( "output truncated:" ) == 0 );
	TranscribeCudaCli::Batch repeated;
	CHECK( repeated.parse( R"({"type":"batch_header","load_ms":12})" ) );
	CHECK( repeated.parse( R"({"file":"input.wav","text":"partial result","segments":[{"t0_ms":120,"t1_ms":860,"text":" partial result"}],"error":"output repetition: decode stopped when the output began repeating itself"})" ) );
	CHECK( repeated.complete() && repeated.partial );
	TranscribeCudaCli::Batch failedRow;
	CHECK( failedRow.parse( R"({"type":"batch_header","load_ms":12})" ) );
	CHECK( !failedRow.parse( R"({"file":"input.wav","text":"","error":"wav: failed to load"})", "input.wav", true ) );
}

#ifdef _WIN32
static void testTranscribeCudaEngineProtocol()
{
	using namespace WhisperDesktop::TranscribeCudaEngine;
	std::atomic<bool> cancel{ false };
	Request request;
	request.options.executable = L"transcribe-cli.exe";
	request.options.model = L"model.gguf";
	request.options.batchList = L"input.list";
	request.workingDirectory = L"C:\\temp\\gguf";
	request.expectedFile = "input.wav";
	std::size_t running = 0;
	std::vector<double> progress;
	Services services;
	services.runProcess = [&]( const std::wstring& command, const std::wstring& directory,
		const std::wstring&, const CancellationToken& token, std::uint32_t& exitCode,
		const LineHandler& stdoutLine, const LineHandler& stderrLine ) -> std::int32_t
	{
		CHECK( command.find( L"--backend cuda" ) != std::wstring::npos );
		CHECK( command.find( L"--batch-jsonl" ) != std::wstring::npos );
		CHECK( directory == request.workingDirectory );
		CHECK( !token.requested() );
		CHECK( stdoutLine( R"({"type":"batch_header","load_ms":12})" ) );
		CHECK( stderrLine( "CUDA context initialized" ) );
		CHECK( stdoutLine( R"({"file":"input.wav","text":"hello","segments":[{"t0_ms":125,"t1_ms":1500,"text":"hello"}]})" ) );
		exitCode = 0;
		return S_OK;
	};
	services.onRunning = [&] { ++running; };
	services.onProgress = [&]( double value ) { progress.push_back( value ); };
	const auto result = run( request, CancellationToken( cancel ), services );
	CHECK( result.processCode == S_OK && result.exitCode == 0 && result.outputCode == S_OK );
	CHECK( result.cues.size() == 1 && result.jsonlOutput.find( "batch_header" ) != std::string::npos );
	CHECK( result.diagnosticTail.find( "CUDA context initialized" ) != std::string::npos );
	CHECK( running == 1 && progress.size() == 3 );
	if( result.cues.size() == 1 )
	{
		CHECK( result.cues[0].begin == 1250000 );
		CHECK( result.cues[0].end == 15000000 );
	}

	Services contaminated;
	contaminated.runProcess = []( const std::wstring&, const std::wstring&, const std::wstring&,
		const CancellationToken&, std::uint32_t& exitCode, const LineHandler& stdoutLine,
		const LineHandler& ) -> std::int32_t
	{
		const bool accepted = stdoutLine( "progress 20%" );
		exitCode = 1;
		return accepted ? S_OK : S_FALSE;
	};
	const auto badProtocol = run( request, CancellationToken( cancel ), contaminated );
	CHECK( badProtocol.outputCode < 0 );
	CHECK( badProtocol.statusMessage.find( "JSONL protocol" ) != std::string::npos );

	Services listing;
	listing.runProcess = []( const std::wstring& command, const std::wstring&, const std::wstring&,
		const CancellationToken&, std::uint32_t& exitCode, const LineHandler& stdoutLine,
		const LineHandler& stderrLine ) -> std::int32_t
	{
		CHECK( command.find( L"--list-devices" ) != std::wstring::npos );
		CHECK( stdoutLine( "2 compute device(s):" ) );
		CHECK( stdoutLine( "[0] Intel integrated graphics" ) );
		CHECK( stdoutLine( "name=Vulkan0 kind=vulkan type=igpu id=0 uuid=00000000000000000000000000000001" ) );
		CHECK( stdoutLine( "[1] NVIDIA CUDA GPU" ) );
		CHECK( stdoutLine( "name=CUDA0 kind=cuda type=gpu id=1 uuid=00112233445566778899aabbccddeeff" ) );
		CHECK( stderrLine( "device registry initialized" ) );
		exitCode = 0;
		return S_OK;
	};
	std::vector<Device> devices;
	std::string diagnostics;
	const HRESULT listHr = listCudaDevices( L"transcribe-cli.exe", L"C:\\temp", L"",
		CancellationToken( cancel ), listing, devices, &diagnostics );
	CHECK( SUCCEEDED( listHr ) && devices.size() == 1 );
	if( devices.size() == 1 )
	{
		CHECK( devices[0].index == 1 );
		CHECK( devices[0].uuid == "00112233445566778899aabbccddeeff" );
	}
	CHECK( diagnostics.find( "device registry initialized" ) != std::string::npos );

	Services duplicateUuid;
	duplicateUuid.runProcess = []( const std::wstring&, const std::wstring&, const std::wstring&,
		const CancellationToken&, std::uint32_t& exitCode, const LineHandler& stdoutLine,
		const LineHandler& ) -> std::int32_t
	{
		CHECK( stdoutLine( "[0] NVIDIA GPU 0" ) );
		CHECK( stdoutLine( "name=CUDA0 kind=cuda type=gpu id=0 uuid=00112233445566778899aabbccddeeff" ) );
		CHECK( stdoutLine( "[1] NVIDIA GPU 1" ) );
		const bool accepted = stdoutLine( "name=CUDA1 kind=cuda type=gpu id=1 uuid=00112233445566778899aabbccddeeff" );
		exitCode = 1;
		return accepted ? S_OK : S_FALSE;
	};
	devices.clear();
	CHECK( FAILED( listCudaDevices( L"transcribe-cli.exe", L"C:\\temp", L"",
		CancellationToken( cancel ), duplicateUuid, devices ) ) );
}

static void testSeparatedExternalProcessPipes()
{
	std::atomic<bool> cancel{ false };
	DWORD exitCode = 0;
	std::vector<std::string> stdoutLines, stderrLines;
	wchar_t systemDirectory[MAX_PATH]{};
	const UINT length = GetSystemDirectoryW( systemDirectory, MAX_PATH );
	CHECK( length > 0 && length < MAX_PATH );
	if( length == 0 || length >= MAX_PATH ) return;
	const std::wstring command = L"\"" + std::wstring( systemDirectory ) +
		L"\\cmd.exe\" /c \"echo stdout-line& echo stderr-line>&2\"";
	const HRESULT hr = WhisperDesktop::ExternalProcess::runHiddenProcessSeparated(
		command, systemDirectory, cancel, exitCode,
		[&]( const std::string& line ) { stdoutLines.push_back( line ); return true; },
		[&]( const std::string& line ) { stderrLines.push_back( line ); return true; }, 10000 );
	CHECK( hr == S_OK && exitCode == 0 );
	CHECK( std::find( stdoutLines.begin(), stdoutLines.end(), "stdout-line" ) != stdoutLines.end() );
	CHECK( std::find( stderrLines.begin(), stderrLines.end(), "stderr-line" ) != stderrLines.end() );
	CHECK( std::find( stdoutLines.begin(), stdoutLines.end(), "stderr-line" ) == stdoutLines.end() );
	CHECK( std::find( stderrLines.begin(), stderrLines.end(), "stdout-line" ) == stderrLines.end() );
}
#endif


static void testAdaptiveAcceleratorPolicy()
{
	using namespace WhisperDesktop::AdaptiveAccelerator;
	using namespace WhisperDesktop::EngineBackend;
	Candidate candidates[3];
	candidates[0].engine = EngineFamily::WhisperCpp;
	candidates[0].backend = ComputeBackend::Cuda;
	candidates[0].modelCompatible = candidates[0].engineAvailable = true;
	candidates[0].runtimePresent = candidates[0].driverPresent = candidates[0].devicePresent = true;
	candidates[0].sampleCount = 8; candidates[0].successfulRuns = 7;
	candidates[0].meanRealTimeFactor = 0.30; candidates[0].meanInitializationSeconds = 2.0;
	candidates[0].memoryHeadroom = 0.45;
	candidates[1] = candidates[0];
	candidates[1].backend = ComputeBackend::Vulkan;
	candidates[1].sampleCount = 12; candidates[1].successfulRuns = 12;
	candidates[1].meanRealTimeFactor = 0.22; candidates[1].meanInitializationSeconds = 1.0;
	candidates[1].memoryHeadroom = 0.70;
	candidates[2].engine = EngineFamily::BuiltinWhisper;
	candidates[2].backend = ComputeBackend::DirectCompute;
	candidates[2].modelCompatible = candidates[2].engineAvailable = true;
	candidates[2].driverPresent = candidates[2].devicePresent = true;

	const Selection automatic = select( Preference::Auto, candidates, 3 );
	CHECK( automatic.status == SelectionStatus::SelectedGpu );
	CHECK( automatic.candidateIndex == 1 ); // observed Vulkan evidence beats CUDA
	CHECK( select( Preference::Cuda, candidates, 3 ).candidateIndex == 0 );
	CHECK( select( Preference::Vulkan, candidates, 3 ).candidateIndex == 1 );

	// Auto has no duration input or five-minute threshold: a compatible GPU is
	// eligible for short recordings exactly as it is for long recordings.
	CHECK( automatic.status == SelectionStatus::SelectedGpu );

	candidates[0].runtimePresent = false;
	const Selection noCuda = select( Preference::Cuda, candidates, 3 );
	CHECK( noCuda.status == SelectionStatus::RequestedBackendUnavailable );

	candidates[1].engineAvailable = false;
	const Selection fallback = select( Preference::Auto, candidates, 3 );
	CHECK( fallback.status == SelectionStatus::SelectedDirectComputeFallback );
	CHECK( fallback.candidateIndex == 2 );

	// DirectCompute is never treated as a fallback backend for external engines.
	candidates[2].engine = EngineFamily::WhisperCpp;
	CHECK( !eligible( candidates[2] ) );
	CHECK( select( Preference::Auto, candidates + 2, 1 ).status ==
		SelectionStatus::NoCompatibleCandidate );

	candidates[2].engine = EngineFamily::BuiltinWhisper;
	candidates[2].modelCompatible = false;
	CHECK( select( Preference::Auto, candidates + 2, 1 ).status ==
		SelectionStatus::NoCompatibleCandidate );

	// A quarantined candidate is rejected even if its historical score is high.
	candidates[0].runtimePresent = true;
	candidates[0].quarantined = true;
	CHECK( !eligible( candidates[0] ) );
	CHECK( select( Preference::Cuda, candidates, 1 ).status ==
		SelectionStatus::RequestedBackendUnavailable );
}

int main()
{
	testAdaptiveAcceleratorPolicy();
	testEngineExecutionCoordinator();
	testEngineExecutionContext();
	testHeadlessEngineExecutionEvents();
	testHeadlessJobConfigurationMapping();
	testOutputPathNoOverwrite();
	testEngineJobHost();
	testEngineExecutionEventContract();
	testTranscriptionJobRunner();
	testEngineBackendCapabilityContract();
	testModelCatalogue();
	testCrispAsrProcessAdapter();
	testVulkanEngineProcessAdapters();
	testCudaCliAndProcessAdapter();
	testTranscribeCudaCliProtocol();
#ifdef _WIN32
	testTranscribeCudaEngineProtocol();
	testSeparatedExternalProcessPipes();
#endif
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
	const JobHandle first = jobs.beginJob();
	CHECK( first && first.id != 0 );
	CHECK( !first.cancellation.requested() );
	CHECK( jobs.snapshot().state == JobState::Preparing );
	CHECK( jobs.transition( first.id, JobState::Running ) );
	JobEvent event = jobs.progressEvent( first.id, 4, 0.45, "transcribing" );
	CHECK( event.jobId == first.id && event.stage == 4 && event.fraction == 0.45 );
	CHECK( jobs.requestCancel( first.id ) );
	CHECK( first.cancellation.requested() );
	CHECK( !jobs.beginCommit( first.id ) );
	CHECK( !jobs.transition( first.id, JobState::Committing ) ); // generic path must not bypass cancellation either
	CHECK( jobs.finishJob( first.id, JobState::Stopped ) );
	CHECK( jobs.snapshot().state == JobState::Stopped );

	const JobHandle second = jobs.beginJob();
	CHECK( second && second.id > first.id );
	CHECK( first.cancellation.requested() );
	CHECK( !second.cancellation.requested() );
	CHECK( jobs.transition( second.id, JobState::Running ) );
	CHECK( jobs.transition( second.id, JobState::Verifying ) );
	CHECK( jobs.beginCommit( second.id ) );
	CHECK( !jobs.requestCancel( second.id ) );
	CHECK( jobs.finishJob( second.id, JobState::Completed ) );
	CHECK( jobs.snapshot().state == JobState::Completed );
	CHECK( !jobs.transition( first.id, JobState::Running ) ); // stale events cannot change a newer job

	// Sequential queue snapshots settings per item, rejects destination collisions,
	// and never exposes two active items.
	SequentialJobQueue queue;
	QueueJobSpec queuedA;
	queuedA.inputPath = L"C:\\audio\\one.wav";
	queuedA.outputPath = L"C:\\audio\\one.srt";
	queuedA.outputPathKey = L"c:\\audio\\one.srt";
	queuedA.outputFormat = 3;
	queuedA.language = 7;
	QueueJobSpec queuedB = queuedA;
	queuedB.inputPath = L"C:\\audio\\two.wav";
	queuedB.outputPath = L"C:\\audio\\two.srt";
	queuedB.outputPathKey = L"c:\\audio\\two.srt";
	QueueJobSpec duplicateOutput = queuedB;
	duplicateOutput.inputPath = L"C:\\audio\\other.wav";
	std::uint64_t queueA = 0, queueB = 0, duplicateId = 0;
	CHECK( queue.enqueue( queuedA, queueA ) && queueA != 0 );
	CHECK( queue.enqueue( queuedB, queueB ) && queueB > queueA );
	CHECK( !queue.enqueue( duplicateOutput, duplicateId ) && duplicateId == 0 );
	CHECK( queue.start() );
	QueueItem activeQueueItem;
	CHECK( queue.beginNext( activeQueueItem ) && activeQueueItem.id == queueA );

	CHECK( activeQueueItem.request.language == 7 );
	// Every execution-affecting option travels with its own immutable queue request.
	queuedA.useVad = true;
	queuedA.vadModelPath = L"C:\\models\\silero_vad.onnx";
	queuedA.vulkanThreads = 8;
	queuedA.vulkanDevice = 1;
	queuedA.verifyAudio = false;
	SequentialJobQueue settingsQueue;
	std::uint64_t settingsId = 0;
	CHECK( settingsQueue.enqueue( queuedA, settingsId ) );
	QueueItem settingsItem;
	CHECK( settingsQueue.start() && settingsQueue.beginNext( settingsItem ) );
	CHECK( settingsItem.request.useVad );
	CHECK( settingsItem.request.vadModelPath == L"C:\\models\\silero_vad.onnx" );
	CHECK( settingsItem.request.vulkanThreads == 8 && settingsItem.request.vulkanDevice == 1 );
	CHECK( !settingsItem.request.verifyAudio );
	QueueJobSpec invalidLanguage = queuedA;
	invalidLanguage.language = UINT32_MAX;
	std::uint64_t rejectedLanguageId = 0;
	CHECK( !settingsQueue.enqueue( invalidLanguage, rejectedLanguageId ) && rejectedLanguageId == 0 );
	QueueJobSpec missingVad = queuedA;
	missingVad.vadModelPath.clear();
	std::uint64_t rejectedVadId = 0;
	CHECK( !settingsQueue.enqueue( missingVad, rejectedVadId ) && rejectedVadId == 0 );
	QueueJobSpec invalidVulkan = queuedA;
	invalidVulkan.vulkanThreads = 257;
	std::uint64_t rejectedVulkanId = 0;
	CHECK( !settingsQueue.enqueue( invalidVulkan, rejectedVulkanId ) && rejectedVulkanId == 0 );
	QueueJobSpec crispQueue = queuedA;
	crispQueue.engineChoice = EngineChoice::CrispAsr;
	std::uint64_t rejectedCrispId = 0;
	CHECK( !settingsQueue.enqueue( crispQueue, rejectedCrispId ) && rejectedCrispId == 0 );
	QueueJobSpec classicCudaQueue = queuedA;
	classicCudaQueue.engineChoice = EngineChoice::WhisperCppCuda;
	classicCudaQueue.cudaThreads = 12;
	classicCudaQueue.cudaDevice = 0;
	std::uint64_t classicCudaId = 0;
	SequentialJobQueue cudaQueue;
	CHECK( cudaQueue.enqueue( classicCudaQueue, classicCudaId ) && classicCudaId != 0 );
	QueueItem classicCudaItem;
	CHECK( cudaQueue.start() && cudaQueue.beginNext( classicCudaItem ) );
	CHECK( classicCudaItem.request.engineChoice == EngineChoice::WhisperCppCuda );
	CHECK( classicCudaItem.request.cudaThreads == 12 && classicCudaItem.request.cudaDevice == 0 );
	QueueJobSpec ggufCudaQueue = queuedA;
	ggufCudaQueue.engineChoice = EngineChoice::TranscribeCppCuda;
	ggufCudaQueue.cudaThreads = 6;
	ggufCudaQueue.cudaDevice = 1;
	std::uint64_t ggufCudaId = 0;
	SequentialJobQueue ggufCudaQueueHost;
	CHECK( ggufCudaQueueHost.enqueue( ggufCudaQueue, ggufCudaId ) && ggufCudaId != 0 );
	QueueItem ggufCudaItem;
	CHECK( ggufCudaQueueHost.start() && ggufCudaQueueHost.beginNext( ggufCudaItem ) );
	CHECK( ggufCudaItem.request.engineChoice == EngineChoice::TranscribeCppCuda );
	CHECK( ggufCudaItem.request.cudaThreads == 6 && ggufCudaItem.request.cudaDevice == 1 );
	QueueJobSpec invalidCudaThreads = ggufCudaQueue;
	invalidCudaThreads.cudaThreads = 257;
	std::uint64_t rejectedCudaThreadsId = 0;
	CHECK( !cudaQueue.enqueue( invalidCudaThreads, rejectedCudaThreadsId ) && rejectedCudaThreadsId == 0 );
	QueueJobSpec invalidCudaDevice = ggufCudaQueue;
	invalidCudaDevice.cudaDevice = 128;
	std::uint64_t rejectedCudaDeviceId = 0;
	CHECK( !cudaQueue.enqueue( invalidCudaDevice, rejectedCudaDeviceId ) && rejectedCudaDeviceId == 0 );
	CHECK( settingsQueue.finish( settingsId, QueueItemState::Completed, L"Saved" ) );
	CHECK( !queue.beginNext( activeQueueItem ) ); // single active item
	CHECK( queue.updateProgress( queueA, 0.42, 3, L"Transcribing" ) );
	const auto queueSnapshot = queue.snapshot();
	CHECK( queueSnapshot.size() == 2 && queueSnapshot[0].progress == 0.42 );
	CHECK( queue.cancelPending( queueB ) );
	CHECK( !queue.cancelPending( queueA ) );
	CHECK( queue.finish( queueA, QueueItemState::Completed, L"Saved" ) );
	CHECK( queue.activeId() == 0 && queue.pendingCount() == 0 );
	CHECK( !queue.beginNext( activeQueueItem ) );
	const auto queueFinished = queue.snapshot();
	CHECK( queueFinished[0].state == QueueItemState::Completed );
	CHECK( queueFinished[1].state == QueueItemState::Cancelled );
	CHECK( isQueueTerminal( QueueItemState::Cancelled ) );
	std::uint64_t rerunId = 0;
	CHECK( queue.enqueue( queuedA, rerunId ) && rerunId > queueB );
	CHECK( queue.pendingCount() == 1 );

	SequentialJobQueue stoppedQueue;
	std::uint64_t stoppedFirstId = 0;
	CHECK( stoppedQueue.enqueue( queuedA, stoppedFirstId ) );
	CHECK( stoppedQueue.start() );
	QueueItem stoppedActive;
	CHECK( stoppedQueue.beginNext( stoppedActive ) );
	CHECK( stoppedQueue.finish( stoppedFirstId, QueueItemState::Stopped, L"Stopped" ) );
	std::uint64_t stoppedRerunId = 0;
	CHECK( stoppedQueue.enqueue( queuedA, stoppedRerunId ) );

	// Audit2 M9: retry must not resurrect a job whose output now collides
	// with a pending rerun of the same output.
	SequentialJobQueue retryQueue;
	std::uint64_t retryFirstId = 0, retrySecondId = 0;
	CHECK( retryQueue.enqueue( queuedA, retryFirstId ) );
	CHECK( retryQueue.start() );
	QueueItem retryActive;
	CHECK( retryQueue.beginNext( retryActive ) );
	CHECK( retryQueue.finish( retryFirstId, QueueItemState::Failed, L"Failed" ) );
	CHECK( retryQueue.enqueue( queuedA, retrySecondId ) );
	CHECK( !retryQueue.retry( retryFirstId ) );
	CHECK( retryQueue.cancelPending( retrySecondId ) );
	CHECK( retryQueue.retry( retryFirstId ) );

	// The dialog-facing controller owns active-item and setting-override state.
	TranscriptionQueueController queueController;
	QueueJobSpec controllerRequest = queuedA;
	controllerRequest.replaceOutput = true;
	std::uint64_t controllerId = 0;
	CHECK( queueController.queue().enqueue( controllerRequest, controllerId ) );
	CHECK( queueController.start() );
	QueueItem controllerItem;
	CHECK( queueController.beginNext( controllerItem ) && controllerItem.id == controllerId );
	CHECK( queueController.activeItemId() == controllerId && queueController.queuedReplaceOutput() );
	std::uint32_t audioVerifySetting = 7;
	auto readSetting = [&]( const wchar_t* ) { return audioVerifySetting; };
	auto writeSetting = [&]( const wchar_t*, std::uint32_t value ) { audioVerifySetting = value; };
	queueController.overrideDword( L"audioVerify", 0, readSetting, writeSetting );
	CHECK( audioVerifySetting == 0 && queueController.hasSavedSettings() );
	queueController.overrideDword( L"audioVerify", 1, readSetting, writeSetting );
	CHECK( audioVerifySetting == 1 ); // repeated overrides retain the original value
	queueController.setDispatching( true );
	CHECK( queueController.dispatching() );
	CHECK( queueController.finishActive( QueueItemState::Completed, L"Completed" ) );
	CHECK( queueController.activeItemId() == 0 && !queueController.dispatching() &&
		!queueController.queuedReplaceOutput() );
	queueController.restoreSettings( writeSetting );
	CHECK( audioVerifySetting == 7 && !queueController.hasSavedSettings() );

	QueueJobSpec controllerPending = queuedB;
	std::uint64_t controllerPendingId = 0;
	CHECK( queueController.queue().enqueue( controllerPending, controllerPendingId ) );
	CHECK( queueController.start() );
	CHECK( queueController.cancelPending( controllerPendingId ) );
	CHECK( queueController.queue().pendingCount() == 0 );

	// Batch drops reserve case-insensitive output paths and number collisions.
	std::vector<std::wstring> droppedPaths{
		L"C:\\input\\same.wav", L"D:\\other\\same.wav", L"C:\\input\\notes.txt"
	};
	QueueJobSpec dropBase;
	dropBase.language = 1;
	dropBase.outputFormat = 1;
	dropBase.engineChoice = EngineChoice::WhisperCppVulkan;
	std::set<std::wstring> reservedDropKeys{ L"c:\\out\\same.srt" };
	std::set<std::wstring> existingDropPaths{ L"c:\\out\\same (1).srt" };
	std::vector<QueueJobSpec> droppedRequests;
	auto normalizeDropKey = []( const std::wstring& path, std::wstring& key )
	{
		key = path;
		for( auto& ch : key )
			if( ch >= L'A' && ch <= L'Z' ) ch = static_cast<wchar_t>( ch - L'A' + L'a' );
		return true;
	};
	auto dropExists = [&]( const std::wstring& path )
	{
		std::wstring key;
		normalizeDropKey( path, key );
		return existingDropPaths.find( key ) != existingDropPaths.end();
	};
	auto enqueueDrop = [&]( const QueueJobSpec& request )
	{
		droppedRequests.push_back( request );
		return true;
	};
	const auto dropResult = enqueueQueueDropBatch( droppedPaths, dropBase, L"C:\\out\\selected.srt",
		false, L".srt", reservedDropKeys, normalizeDropKey, dropExists, enqueueDrop );
	CHECK( dropResult.added == 2 && dropResult.skipped == 1 && dropResult.firstError.empty() );
	CHECK( droppedRequests.size() == 2 );
	if( droppedRequests.size() == 2 )
	{
		CHECK( droppedRequests[0].outputPath == L"C:\\out\\same (2).srt" );
		CHECK( droppedRequests[1].outputPath == L"C:\\out\\same (3).srt" );
		CHECK( !droppedRequests[0].replaceOutput && !droppedRequests[1].replaceOutput );
	}
	QueueJobSpec noOutputDrop = dropBase;
	noOutputDrop.outputFormat = 0;
	std::vector<QueueJobSpec> noOutputRequests;
	auto enqueueNoOutput = [&]( const QueueJobSpec& request )
	{
		noOutputRequests.push_back( request );
		return true;
	};
	const auto noOutputResult = enqueueQueueDropBatch(
		std::vector<std::wstring>{ L"C:\\input\\voice.wav" }, noOutputDrop, L"", false, L"",
		std::set<std::wstring>{}, normalizeDropKey, dropExists, enqueueNoOutput );
	CHECK( noOutputResult.added == 1 && noOutputResult.skipped == 0 && noOutputRequests.size() == 1 );
	if( noOutputRequests.size() == 1 )
		CHECK( noOutputRequests[0].outputPath.empty() && noOutputRequests[0].outputPathKey.empty() );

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
	request.hasLoadedBuiltinModel = false;
	CHECK( planEngine( request ).selected == EngineKind::TranscribeCppVulkan );
	CHECK( !planEngine( request ).allowBuiltinFallback );
	request.hasLoadedBuiltinModel = true;
	request.wordTimestamps = true;
	CHECK( planEngine( request ).selected == EngineKind::BuiltinWhisper );
	CHECK( planEngine( request ).fallback == EngineFallback::WordTimestampsRequireBuiltin );
	request.wordTimestamps = false;
	request.durationTicks = minimumVulkanDuration - 1;
	CHECK( planEngine( request ).fallback == EngineFallback::None );
	request.useCrispAsr = true;
	CHECK( planEngine( request ).selected == EngineKind::CrispAsr );

	// Explicit selections are strict and format checked; Auto has no duration cutoff.
	request.useCrispAsr = false;
	request.choice = EngineChoice::BuiltinWhisper;
	request.hasLoadedBuiltinModel = false;
	CHECK( planEngine( request ).fallback == EngineFallback::BuiltinModelNotLoaded );
	CHECK( !planEngine( request ).allowBuiltinFallback );
	request.hasLoadedBuiltinModel = true;
	CHECK( planEngine( request ).selected == EngineKind::BuiltinWhisper );
	request.choice = EngineChoice::AutoVulkan;
	request.modelFormat = ModelFormat::ClassicGgml;
	request.durationTicks = minimumVulkanDuration - 1;
	auto automaticShort = planEngine( request );
	CHECK( automaticShort.selected == EngineKind::WhisperCppVulkan );
	CHECK( automaticShort.fallback == EngineFallback::None );
	CHECK( automaticShort.allowBuiltinFallback );
	request.hasLoadedBuiltinModel = false;
	const auto automaticShortExternalOnly = planEngine( request );
	CHECK( automaticShortExternalOnly.selected == EngineKind::WhisperCppVulkan );
	CHECK( automaticShortExternalOnly.fallback == EngineFallback::None );
	CHECK( !automaticShortExternalOnly.allowBuiltinFallback );
	request.hasLoadedBuiltinModel = true;

	request.choice = EngineChoice::WhisperCppVulkan;
	auto explicitClassic = planEngine( request );
	CHECK( explicitClassic.selected == EngineKind::WhisperCppVulkan );
	CHECK( explicitClassic.fallback == EngineFallback::None );
	CHECK( !explicitClassic.allowBuiltinFallback );
	request.modelFormat = ModelFormat::Gguf;
	auto mismatchClassic = planEngine( request );
	CHECK( mismatchClassic.selected == EngineKind::WhisperCppVulkan );
	CHECK( mismatchClassic.fallback == EngineFallback::ModelFormatMismatch );
	CHECK( !mismatchClassic.allowBuiltinFallback );
	request.modelFormat = ModelFormat::ClassicGgml;
	request.hasClassicVulkan = false;
	CHECK( planEngine( request ).fallback == EngineFallback::EngineUnavailable );
	request.hasClassicVulkan = true;
	request.hasOutput = false;
	CHECK( planEngine( request ).fallback == EngineFallback::OutputRequired );
	request.hasOutput = true;
	request.wordTimestamps = true;
	CHECK( planEngine( request ).fallback == EngineFallback::WordTimestampsRequireBuiltin );
	request.wordTimestamps = false;

	request.choice = EngineChoice::TranscribeCppVulkan;
	request.modelFormat = ModelFormat::Gguf;
	request.hasGgufVulkan = true;
	auto explicitGguf = planEngine( request );
	CHECK( explicitGguf.selected == EngineKind::TranscribeCppVulkan );
	CHECK( explicitGguf.fallback == EngineFallback::None );
	CHECK( !explicitGguf.allowBuiltinFallback );

	// Preflight edge cases for the GGUF engine: strict format/output/model/tool checks.
	request.modelFormat = ModelFormat::ClassicGgml;
	CHECK( planEngine( request ).fallback == EngineFallback::ModelFormatMismatch );
	request.modelFormat = ModelFormat::Gguf;
	request.hasGgufVulkan = false;
	CHECK( planEngine( request ).fallback == EngineFallback::EngineUnavailable );
	request.hasGgufVulkan = true;
	request.hasWhisperModel = false;
	CHECK( planEngine( request ).fallback == EngineFallback::MissingModel );
	request.hasWhisperModel = true;
	request.hasOutput = false;
	CHECK( planEngine( request ).fallback == EngineFallback::OutputRequired );
	request.hasOutput = true;
	request.wordTimestamps = true;
	CHECK( planEngine( request ).fallback == EngineFallback::WordTimestampsRequireBuiltin );
	request.wordTimestamps = false;

	// Auto mode must expose the same reasons before the recording worker runs.
	request.choice = EngineChoice::AutoVulkan;
	request.durationTicks = minimumVulkanDuration;
	request.hasWhisperModel = false;
	CHECK( planEngine( request ).fallback == EngineFallback::MissingModel );
	request.hasWhisperModel = true;
	request.hasOutput = false;
	CHECK( planEngine( request ).fallback == EngineFallback::OutputRequired );
	request.hasOutput = true;
	request.durationKnown = false;
	CHECK( planEngine( request ).fallback == EngineFallback::None );
	request.durationKnown = true;
	request.modelFormat = ModelFormat::Unknown;
	CHECK( planEngine( request ).fallback == EngineFallback::UnknownModelFormat );
	request.modelFormat = ModelFormat::Gguf;
	request.hasGgufVulkan = false;
	CHECK( planEngine( request ).fallback == EngineFallback::EngineUnavailable );
	request.hasGgufVulkan = true;
	request.wordTimestamps = true;
	CHECK( planEngine( request ).fallback == EngineFallback::WordTimestampsRequireBuiltin );
	request.wordTimestamps = false;

	request.choice = EngineChoice::CrispAsr;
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
			ScriptedAdapter classicCuda( EngineKind::WhisperCppCuda );
		ScriptedAdapter gguf( EngineKind::TranscribeCppVulkan );
			ScriptedAdapter ggufCuda( EngineKind::TranscribeCppCuda );
		ScriptedAdapter crisp( EngineKind::CrispAsr );
		EngineAdapterRegistry dispatchRegistry;
		CHECK( dispatchRegistry.add( builtin ) );
		CHECK( dispatchRegistry.add( classic ) );
			CHECK( dispatchRegistry.add( classicCuda ) );
		CHECK( dispatchRegistry.add( gguf ) );
			CHECK( dispatchRegistry.add( ggufCuda ) );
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

			// CUDA variants are fail-closed even when allowBuiltinFallback is true.
			classicCuda.status = EngineRunStatus::Unsupported;
			classicCuda.nativeCode = 1;
			const EngineInvocation classicCudaRun{ second.id, second.cancellation,
				{ EngineKind::WhisperCppCuda, EngineFallback::EngineUnavailable, true } };
			result = EngineDispatch::dispatch( dispatchRegistry, classicCudaRun, false,
				[&] { ++reopenCalls; return 0; } );
			CHECK( result.status == EngineRunStatus::Unsupported && result.engine == EngineKind::WhisperCppCuda );
			CHECK( classicCuda.calls == 1 && builtin.calls == 2 && reopenCalls == 1 );

			ggufCuda.status = EngineRunStatus::Unsupported;
			ggufCuda.nativeCode = 1;
			const EngineInvocation ggufCudaRun{ second.id, second.cancellation,
				{ EngineKind::TranscribeCppCuda, EngineFallback::UnknownModelFormat, true } };
			result = EngineDispatch::dispatch( dispatchRegistry, ggufCudaRun, false,
				[&] { ++reopenCalls; return 0; } );
			CHECK( result.status == EngineRunStatus::Unsupported && result.engine == EngineKind::TranscribeCppCuda );
			CHECK( ggufCuda.calls == 1 && builtin.calls == 2 && reopenCalls == 1 );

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

	// Explicit selections are strict: a declined Vulkan adapter must not invoke Whisper.
	{
		ScriptedAdapter strictClassic( EngineKind::WhisperCppVulkan );
		ScriptedAdapter forbiddenBuiltin( EngineKind::BuiltinWhisper );
		strictClassic.status = EngineRunStatus::Unsupported;
		EngineAdapterRegistry strictRegistry;
		CHECK( strictRegistry.add( strictClassic ) );
		CHECK( strictRegistry.add( forbiddenBuiltin ) );
		const EngineInvocation strictInvocation{ second.id, second.cancellation,
			{ EngineKind::WhisperCppVulkan, EngineFallback::None, false } };
		const auto strictResult = EngineDispatch::dispatch(
			strictRegistry, strictInvocation, false, [] { return 0; } );
		CHECK( strictResult.status == EngineRunStatus::Unsupported );
		CHECK( strictClassic.calls == 1 );
		CHECK( forbiddenBuiltin.calls == 0 );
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
	CHECK( migrated.preferredEngine == PreferredEngine::Whisper );
	CHECK( migrated.vadEnabled && migrated.vulkanEnabled );
	CHECK( !migrated.audioVerify && !migrated.crispAsrAutoDownload );

	legacy.transcribeEngine = 0;
	const SettingsV1 whisperDefaults = migrateSettings( legacy );
	CHECK( whisperDefaults.preferredEngine == PreferredEngine::Whisper );

	// Whisper engine choices and the classic CUDA backend variant can be restored by either screen.
	CHECK( resolveWhisperEngineChoice( 0xFFFFFFFFu, 3u, false ) == 3u );
	CHECK( resolveWhisperEngineChoice( 0xFFFFFFFFu, 4u, true ) == 1u );
	CHECK( resolveWhisperEngineChoice( 0xFFFFFFFFu, 4u, false ) == 0u );
	CHECK( isWhisperEngineChoiceValue( 0u ) );
	CHECK( isWhisperEngineChoiceValue( 1u ) );
	CHECK( isWhisperEngineChoiceValue( 2u ) );
	CHECK( isWhisperEngineChoiceValue( 3u ) );
	CHECK( isWhisperEngineChoiceValue( 5u ) );
	CHECK( resolveWhisperEngineChoice( 5u, 3u, false ) == 5u );
	CHECK( !isWhisperEngineChoiceValue( 4u ) );
	CHECK( !isWhisperEngineChoiceValue( 255u ) );
	CHECK( modelScreenEngineChoiceFromIndex( 0, ModelFormat::Unknown ) == EngineChoice::BuiltinWhisper );
	CHECK( modelScreenEngineChoiceFromIndex( 1, ModelFormat::Unknown ) == EngineChoice::AutoVulkan );
	CHECK( modelScreenEngineChoiceFromIndex( 2, ModelFormat::ClassicGgml ) == EngineChoice::WhisperCppVulkan );
	CHECK( modelScreenEngineChoiceFromIndex( 2, ModelFormat::Gguf ) == EngineChoice::TranscribeCppVulkan );
	CHECK( modelScreenEngineChoiceFromIndex( 2, ModelFormat::Unknown ) == EngineChoice::TranscribeCppVulkan );
	CHECK( vulkanEngineChoiceForModelFormat( ModelFormat::ClassicGgml ) == EngineChoice::WhisperCppVulkan );
	CHECK( vulkanEngineChoiceForModelFormat( ModelFormat::Gguf ) == EngineChoice::TranscribeCppVulkan );
	CHECK( modelScreenEngineChoiceFromIndex( 3, ModelFormat::ClassicGgml ) == EngineChoice::WhisperCppCuda );
	CHECK( modelScreenEngineChoiceFromIndex( 3, ModelFormat::Gguf ) == EngineChoice::TranscribeCppCuda );
	CHECK( modelScreenEngineChoiceFromIndex( 3, ModelFormat::Unknown ) == EngineChoice::TranscribeCppCuda );
	CHECK( modelScreenEngineChoiceFromIndex( 4, ModelFormat::Unknown ) == EngineChoice::CrispAsr );
	CHECK( cudaEngineChoiceForModelFormat( ModelFormat::ClassicGgml ) == EngineChoice::WhisperCppCuda );
	CHECK( cudaEngineChoiceForModelFormat( ModelFormat::Gguf ) == EngineChoice::TranscribeCppCuda );
	CHECK( modelScreenEngineChoiceFromIndex( 99, ModelFormat::Unknown ) == EngineChoice::BuiltinWhisper );
	CHECK( modelScreenEngineIndexForChoice( 0u ) == 0 );
	CHECK( modelScreenEngineIndexForChoice( 1u ) == 1 );
	CHECK( modelScreenEngineIndexForChoice( 2u ) == 2 );
	CHECK( modelScreenEngineIndexForChoice( 3u ) == 2 );
	CHECK( modelScreenEngineIndexForChoice( 5u ) == 3 );
	CHECK( modelScreenEngineIndexForChoice( 6u ) == 3 );
	CHECK( modelScreenEngineIndexForChoice( 4u ) == 0 );
	CHECK( modelScreenEngineIndexForChoice( 255u ) == 0 );
	CHECK( resolveWhisperEngineChoice( 3u, 0u, false ) == 3u );
	CHECK( resolveWhisperEngineChoice( 4u, 3u, false ) == 3u );
	// Persisted CrispASR choices are legacy-only and normalize to a supported Whisper path.
	CHECK( resolveWhisperEngineChoice( 4u, 0xFFFFFFFFu, true ) == 1u );
	CHECK( resolveWhisperEngineChoice( 4u, 0xFFFFFFFFu, false ) == 0u );
	CHECK( restoreWhisperEngineChoiceAfterCrispAsr( 2u, false ) == 2u );
	CHECK( restoreWhisperEngineChoiceAfterCrispAsr( 5u, false ) == 5u );
	CHECK( restoreWhisperEngineChoiceAfterCrispAsr( 4u, true ) == 1u );
	CHECK( restoreWhisperEngineChoiceAfterCrispAsr( 4u, false ) == 0u );

	const auto enterCrispFromGguf = planEngineChoiceTransition(
		3u, 0u, EngineChoice::CrispAsr, false );
	CHECK( enterCrispFromGguf.selectedChoice == 4u );
	CHECK( enterCrispFromGguf.lastWhisperChoice == 3u );
	CHECK( enterCrispFromGguf.transcribeEngineEnabled );
	CHECK( !enterCrispFromGguf.updateLegacyVulkanEnabled );

	const auto enterCrispFromLegacy = planEngineChoiceTransition(
		0xFFFFFFFFu, 0xFFFFFFFFu, EngineChoice::CrispAsr, true );
	CHECK( enterCrispFromLegacy.lastWhisperChoice == 1u );
	CHECK( enterCrispFromLegacy.transcribeEngineEnabled );
	CHECK( !enterCrispFromLegacy.updateLegacyVulkanEnabled );

	const auto returnToBuiltin = planEngineChoiceTransition(
		4u, 3u, EngineChoice::BuiltinWhisper, true );
	CHECK( returnToBuiltin.lastWhisperChoice == 0u );
	CHECK( !returnToBuiltin.transcribeEngineEnabled );
	CHECK( returnToBuiltin.updateLegacyVulkanEnabled );
	CHECK( !returnToBuiltin.legacyVulkanEnabled );

	const auto returnToClassic = planEngineChoiceTransition(
		4u, 3u, EngineChoice::WhisperCppVulkan, false );
	CHECK( returnToClassic.lastWhisperChoice == 2u );
	CHECK( returnToClassic.updateLegacyVulkanEnabled && returnToClassic.legacyVulkanEnabled );

	const auto returnToGguf = planEngineChoiceTransition(
		4u, 2u, EngineChoice::TranscribeCppVulkan, false );
	CHECK( returnToGguf.lastWhisperChoice == 3u );
	CHECK( returnToGguf.updateLegacyVulkanEnabled && returnToGguf.legacyVulkanEnabled );

	const auto returnToCuda = planEngineChoiceTransition(
		4u, 3u, EngineChoice::WhisperCppCuda, false );
	CHECK( returnToCuda.lastWhisperChoice == 5u );
	CHECK( returnToCuda.updateLegacyVulkanEnabled && !returnToCuda.legacyVulkanEnabled );
	const auto returnToGgufCuda = planEngineChoiceTransition(
		4u, 3u, EngineChoice::TranscribeCppCuda, true );
	CHECK( returnToGgufCuda.lastWhisperChoice == 6u );
	CHECK( returnToGgufCuda.updateLegacyVulkanEnabled && !returnToGgufCuda.legacyVulkanEnabled );

	CHECK( resolveVulkanOptionsProfile( EngineChoice::BuiltinWhisper, ModelFormat::Gguf ) ==
		VulkanOptionsProfile::None );
	CHECK( resolveVulkanOptionsProfile( EngineChoice::CrispAsr, ModelFormat::ClassicGgml ) ==
		VulkanOptionsProfile::None );
	CHECK( resolveVulkanOptionsProfile( EngineChoice::WhisperCppCuda, ModelFormat::ClassicGgml ) ==
		VulkanOptionsProfile::WhisperCpp );
	CHECK( resolveVulkanOptionsProfile( EngineChoice::AutoVulkan, ModelFormat::ClassicGgml ) ==
		VulkanOptionsProfile::WhisperCpp );
	CHECK( resolveVulkanOptionsProfile( EngineChoice::AutoVulkan, ModelFormat::Gguf ) ==
		VulkanOptionsProfile::TranscribeCpp );
	CHECK( resolveVulkanOptionsProfile( EngineChoice::WhisperCppVulkan, ModelFormat::Gguf ) ==
		VulkanOptionsProfile::WhisperCpp );
	CHECK( resolveVulkanOptionsProfile( EngineChoice::TranscribeCppVulkan, ModelFormat::ClassicGgml ) ==
		VulkanOptionsProfile::TranscribeCpp );
	CHECK( std::wstring( vulkanThreadsSettingKey( VulkanOptionsProfile::WhisperCpp ) ) ==
		L"whisperCppVulkanThreads" );
	CHECK( std::wstring( vulkanThreadsSettingKey( VulkanOptionsProfile::TranscribeCpp ) ) ==
		L"transcribeCppVulkanThreads" );
	CHECK( std::wstring( vulkanDeviceSettingKey( VulkanOptionsProfile::WhisperCpp ) ) ==
		L"whisperCppVulkanDevice" );
	CHECK( std::wstring( vulkanDeviceSettingKey( VulkanOptionsProfile::TranscribeCpp ) ) ==
		L"transcribeCppVulkanDevice" );
	CHECK( std::wstring( vulkanThreadsSettingKey( VulkanOptionsProfile::WhisperCpp ) ) !=
		std::wstring( vulkanThreadsSettingKey( VulkanOptionsProfile::TranscribeCpp ) ) );
	CHECK( std::wstring( vulkanDeviceSettingKey( VulkanOptionsProfile::WhisperCpp ) ) !=
		std::wstring( vulkanDeviceSettingKey( VulkanOptionsProfile::TranscribeCpp ) ) );

	// Exercise a stateful UI-like sequence instead of checking isolated transitions only.
	struct EngineTransitionState
	{
		std::uint32_t selected = static_cast<std::uint32_t>( EngineChoice::BuiltinWhisper );
		std::uint32_t lastWhisper = static_cast<std::uint32_t>( EngineChoice::BuiltinWhisper );
		std::uint32_t transcribeEngine = 0;
		bool legacyVulkan = false;
	};
	struct EngineProfileValues
	{
		std::uint32_t whisperCppThreads = 0;
		std::uint32_t whisperCppDevice = 0xFFFFFFFFu;
		std::uint32_t transcribeCppThreads = 0;
		std::uint32_t transcribeCppDevice = 0xFFFFFFFFu;
		std::wstring crispBackend = L"parakeet";
		std::wstring crispModel = L"parakeet-stateful-test";
		bool crispAutoDownload = false;
	};

	EngineTransitionState transitionState;
	EngineProfileValues profileValues;
	const auto selectEngine = [&]( EngineChoice next )
	{
		const auto transition = planEngineChoiceTransition(
			transitionState.selected, transitionState.lastWhisper,
			next, transitionState.legacyVulkan );
		transitionState.selected = transition.selectedChoice;
		transitionState.lastWhisper = transition.lastWhisperChoice;
		transitionState.transcribeEngine = transition.transcribeEngineEnabled ? 1u : 0u;
		if( transition.updateLegacyVulkanEnabled )
			transitionState.legacyVulkan = transition.legacyVulkanEnabled;
		return transition;
	};
	const auto restoreWhisperAfterModelScreen = [&]()
	{
		const auto restored = restoreWhisperEngineChoiceAfterCrispAsr(
			transitionState.lastWhisper, transitionState.legacyVulkan );
		return selectEngine( static_cast<EngineChoice>( restored ) );
	};
	const auto saveVulkanProfile = [&]( EngineChoice choice, ModelFormat modelFormat,
		std::uint32_t threads, std::uint32_t device )
	{
		const auto profile = resolveVulkanOptionsProfile( choice, modelFormat );
		if( profile == VulkanOptionsProfile::WhisperCpp )
		{
			profileValues.whisperCppThreads = threads;
			profileValues.whisperCppDevice = device;
			return true;
		}
		if( profile == VulkanOptionsProfile::TranscribeCpp )
		{
			profileValues.transcribeCppThreads = threads;
			profileValues.transcribeCppDevice = device;
			return true;
		}
		return false;
	};

	CHECK( selectEngine( EngineChoice::WhisperCppVulkan ).selectedChoice ==
		static_cast<std::uint32_t>( EngineChoice::WhisperCppVulkan ) );
	CHECK( transitionState.lastWhisper ==
		static_cast<std::uint32_t>( EngineChoice::WhisperCppVulkan ) );
	CHECK( transitionState.legacyVulkan );
	CHECK( saveVulkanProfile( EngineChoice::WhisperCppVulkan,
		ModelFormat::ClassicGgml, 6u, 1u ) );
	CHECK( saveVulkanProfile( EngineChoice::TranscribeCppVulkan,
		ModelFormat::Gguf, 8u, 2u ) );

	const auto crispFromClassic = selectEngine( EngineChoice::CrispAsr );
	CHECK( crispFromClassic.transcribeEngineEnabled );
	CHECK( !crispFromClassic.updateLegacyVulkanEnabled );
	CHECK( transitionState.selected == static_cast<std::uint32_t>( EngineChoice::CrispAsr ) );
	CHECK( transitionState.lastWhisper ==
		static_cast<std::uint32_t>( EngineChoice::WhisperCppVulkan ) );
	CHECK( transitionState.transcribeEngine == 1u && transitionState.legacyVulkan );
	CHECK( profileValues.whisperCppThreads == 6u && profileValues.whisperCppDevice == 1u );
	CHECK( profileValues.transcribeCppThreads == 8u && profileValues.transcribeCppDevice == 2u );
	CHECK( profileValues.crispBackend == L"parakeet" );
	CHECK( profileValues.crispModel == L"parakeet-stateful-test" );
	CHECK( !profileValues.crispAutoDownload );

	restoreWhisperAfterModelScreen();
	CHECK( transitionState.selected ==
		static_cast<std::uint32_t>( EngineChoice::WhisperCppVulkan ) );
	CHECK( transitionState.transcribeEngine == 0u && transitionState.legacyVulkan );

	selectEngine( EngineChoice::TranscribeCppVulkan );
	CHECK( transitionState.lastWhisper ==
		static_cast<std::uint32_t>( EngineChoice::TranscribeCppVulkan ) );
	CHECK( transitionState.legacyVulkan );
	const auto crispFromGguf = selectEngine( EngineChoice::CrispAsr );
	CHECK( crispFromGguf.transcribeEngineEnabled );
	CHECK( !crispFromGguf.updateLegacyVulkanEnabled );
	CHECK( transitionState.lastWhisper ==
		static_cast<std::uint32_t>( EngineChoice::TranscribeCppVulkan ) );
	restoreWhisperAfterModelScreen();
	CHECK( transitionState.selected ==
		static_cast<std::uint32_t>( EngineChoice::TranscribeCppVulkan ) );
	CHECK( transitionState.transcribeEngine == 0u && transitionState.legacyVulkan );

	selectEngine( EngineChoice::BuiltinWhisper );
	CHECK( transitionState.lastWhisper ==
		static_cast<std::uint32_t>( EngineChoice::BuiltinWhisper ) );
	CHECK( !transitionState.legacyVulkan && transitionState.transcribeEngine == 0u );

	selectEngine( EngineChoice::AutoVulkan );
	CHECK( transitionState.legacyVulkan );
	CHECK( transitionState.lastWhisper ==
		static_cast<std::uint32_t>( EngineChoice::AutoVulkan ) );
	CHECK( resolveVulkanOptionsProfile( EngineChoice::AutoVulkan, ModelFormat::ClassicGgml ) ==
		VulkanOptionsProfile::WhisperCpp );
	CHECK( resolveVulkanOptionsProfile( EngineChoice::AutoVulkan, ModelFormat::Gguf ) ==
		VulkanOptionsProfile::TranscribeCpp );
	CHECK( profileValues.whisperCppThreads == 6u && profileValues.whisperCppDevice == 1u );
	CHECK( profileValues.transcribeCppThreads == 8u && profileValues.transcribeCppDevice == 2u );

	selectEngine( EngineChoice::CrispAsr );
	CHECK( transitionState.lastWhisper ==
		static_cast<std::uint32_t>( EngineChoice::AutoVulkan ) );
	restoreWhisperAfterModelScreen();
	CHECK( transitionState.selected ==
		static_cast<std::uint32_t>( EngineChoice::AutoVulkan ) );
	CHECK( transitionState.transcribeEngine == 0u && transitionState.legacyVulkan );

		selectEngine( EngineChoice::WhisperCppCuda );
		CHECK( transitionState.lastWhisper == static_cast<std::uint32_t>( EngineChoice::WhisperCppCuda ) );
		CHECK( !transitionState.legacyVulkan );
		selectEngine( EngineChoice::TranscribeCppCuda );
		CHECK( transitionState.lastWhisper == static_cast<std::uint32_t>( EngineChoice::TranscribeCppCuda ) );
		CHECK( !transitionState.legacyVulkan );
		selectEngine( EngineChoice::TranscribeCppVulkan );
		CHECK( transitionState.legacyVulkan );

	// Old or missing persisted choices still migrate through the legacy flag.
	transitionState.selected = 0xFFFFFFFFu;
	transitionState.lastWhisper = 0xFFFFFFFFu;
	transitionState.legacyVulkan = true;
	const auto crispFromLegacyState = selectEngine( EngineChoice::CrispAsr );
	CHECK( crispFromLegacyState.lastWhisperChoice ==
		static_cast<std::uint32_t>( EngineChoice::AutoVulkan ) );
	CHECK( transitionState.transcribeEngine == 1u && transitionState.legacyVulkan );
	restoreWhisperAfterModelScreen();
	CHECK( transitionState.selected ==
		static_cast<std::uint32_t>( EngineChoice::AutoVulkan ) );
	CHECK( transitionState.transcribeEngine == 0u && transitionState.legacyVulkan );

	// Engine selection never rewrites another engine's saved runtime profile.
	CHECK( profileValues.whisperCppThreads == 6u && profileValues.whisperCppDevice == 1u );
	CHECK( profileValues.transcribeCppThreads == 8u && profileValues.transcribeCppDevice == 2u );
	CHECK( profileValues.crispBackend == L"parakeet" );
	CHECK( profileValues.crispModel == L"parakeet-stateful-test" );
	CHECK( !profileValues.crispAutoDownload );

 // Local import accepts only the matching GGML/GGUF extension and magic.
 {using namespace LocalModelImportPolicy;using ModelCatalogue::FileFormat;FileFormat f{};
 CHECK(inspect(".bin",ModelCatalogue::classicGgmlMagic,f)==Check::Accepted);CHECK(f==FileFormat::ClassicGgml);
 CHECK(inspect(".gguf",ModelCatalogue::ggufMagic,f)==Check::Accepted);CHECK(f==FileFormat::Gguf);
 CHECK(inspect(".BIN",ModelCatalogue::classicGgmlMagic,f)==Check::Accepted);
 CHECK(inspect(".bin",ModelCatalogue::ggufMagic,f)==Check::ExtensionMismatch);
 CHECK(inspect(".gguf",ModelCatalogue::classicGgmlMagic,f)==Check::ExtensionMismatch);
 CHECK(inspect(".txt",ModelCatalogue::classicGgmlMagic,f)==Check::UnsupportedExtension);
 CHECK(inspect(".bin",0u,f)==Check::InvalidMagic);
 const std::string digest(64,'a');CHECK(validDigest(digest));CHECK(!validDigest("not-a-sha256"));
 CHECK(managedFileName(digest,FileFormat::ClassicGgml)=="local-"+digest+".bin");
 CHECK(managedFileName(digest,FileFormat::Gguf)=="local-"+digest+".gguf");
 std::string parsed;CHECK(parseManagedFileName("local-"+digest+".gguf",parsed,f));CHECK(parsed==digest&&f==FileFormat::Gguf);
 CHECK(parseManagedFileName("local-"+digest+".bin",parsed,f));CHECK(f==FileFormat::ClassicGgml);
 CHECK(!parseManagedFileName("local-"+digest+".exe",parsed,f));CHECK(!parseManagedFileName("local-"+std::string(64,'z')+".bin",parsed,f));
 CHECK(!parseManagedFileName("local-"+std::string(63,'a')+".bin",parsed,f));}


	// Explorer queue intake accepts only the same supported media family as the file picker.
	CHECK( isSupportedQueueDropMediaPath( L"C:\\audio\\meeting.wav" ) );
	CHECK( isSupportedQueueDropMediaPath( L"C:\\audio\\meeting.WAVE" ) );
	CHECK( isSupportedQueueDropMediaPath( L"C:\\audio\\meeting.MP3" ) );
	CHECK( isSupportedQueueDropMediaPath( L"C:\\audio\\meeting.flac" ) );
	CHECK( isSupportedQueueDropMediaPath( L"C:\\audio\\meeting.wma" ) );
	CHECK( isSupportedQueueDropMediaPath( L"C:\\audio\\meeting.mp4" ) );
	CHECK( isSupportedQueueDropMediaPath( L"C:\\audio\\meeting.mpeg4" ) );
	CHECK( isSupportedQueueDropMediaPath( L"C:\\audio\\meeting.mkv" ) );
	CHECK( isSupportedQueueDropMediaPath( L"C:\\audio\\meeting.m4a" ) );
	CHECK( !isSupportedQueueDropMediaPath( L"C:\\audio\\notes.txt" ) );
	CHECK( !isSupportedQueueDropMediaPath( L"C:\\audio\\meeting" ) );
	CHECK( maxQueueDropFiles == 100 );
	CHECK( makeQueueDropOutputPath( L"D:\\Audio.Files\\song.live.wav", L"C:\\Out\\chosen.srt", false, L".srt" ) == L"C:\\Out\\song.live.srt" );
	CHECK( makeQueueDropOutputPath( L"D:\\Audio.Files\\song.live.wav", L"C:\\Out\\chosen.srt", true, L".vtt" ) == L"D:\\Audio.Files\\song.live.vtt" );
	CHECK( makeQueueDropOutputPath( L"song.wav", L"chosen.srt", false, L"txt" ) == L"song.txt" );
	CHECK( makeQueueDropOutputPath( L"C:\\Audio\\.hidden.wav", L"C:\\Out\\chosen.srt", false, L".txt" ) == L"C:\\Out\\.hidden.txt" );

	// Patch 92A: the headless request parser is WTL-free and rejects ambiguous options.
	{
		using namespace WhisperDesktop::HeadlessJob;
		auto parse = []( std::initializer_list<const wchar_t*> args, Request& request )
		{
			std::vector<const wchar_t*> argv;
			argv.push_back( L"WhisperDesktop.exe" );
			argv.insert( argv.end(), args.begin(), args.end() );
			return parseArguments( static_cast<int>( argv.size() ), argv.data(), request );
		};
		Request request;
		auto result = parse( { L"--input", L"C:\\Audio\\meeting.wav", L"--output", L"C:\\Out\\meeting.srt" }, request );
		CHECK( result.status == ParseStatus::Success && result.error == ParseError::None );
		CHECK( request.inputPath == L"C:\\Audio\\meeting.wav" );
		CHECK( request.outputPath == L"C:\\Out\\meeting.srt" );
		CHECK( request.outputMode == OutputMode::File && request.outputFormat == OutputFormat::SubRip );
		CHECK( request.engine == Engine::BuiltinWhisper && request.languageCode == L"en" );
		CHECK( request.vadMode == VadMode::SavedDefault );
		CHECK( request.audioVerification == AudioVerification::SavedDefault );
		CHECK( !request.translate && !request.translateSpecified && !request.formatSpecified );
		CHECK( !request.replaceOutput && request.modelPathOverride.empty() );

		result = parse( { L"--input", L"voice.wav", L"--no-output", L"--engine", L"transcribecpp-vulkan",
			L"--language", L"FA", L"--translate", L"--no-vad", L"--no-audio-verification" }, request );
		CHECK( result.status == ParseStatus::Success );
		CHECK( request.outputMode == OutputMode::None && request.outputPath.empty() );
		CHECK( request.engine == Engine::TranscribeCppVulkan && request.engineSpecified );
		CHECK( request.languageCode == L"fa" && request.languageSpecified && request.translate );
		CHECK( request.translateSpecified && !request.formatSpecified );
		CHECK( request.vadMode == VadMode::Disabled && request.audioVerification == AudioVerification::Disabled );

		result = parse( { L"--input", L"voice.wav", L"--output", L"voice.vtt", L"--format", L"vtt",
			L"--engine", L"whispercpp-vulkan", L"--model", L"D:\\Models\\medium.bin",
			L"--vad-model", L"D:\\Models\\silero_vad.onnx", L"--verify-audio", L"--replace-output" }, request );
		CHECK( result.status == ParseStatus::Success );
		CHECK( request.outputFormat == OutputFormat::WebVtt && request.engine == Engine::WhisperCppVulkan );
		CHECK( request.formatSpecified && !request.translateSpecified );
		CHECK( request.modelPathOverride == L"D:\\Models\\medium.bin" );
		CHECK( request.vadMode == VadMode::ExplicitModel && request.vadModelPath == L"D:\\Models\\silero_vad.onnx" );
		CHECK( request.audioVerification == AudioVerification::Enabled && request.replaceOutput );

		result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"--format", L"text" }, request );
		CHECK( result.status == ParseStatus::Success && request.outputFormat == OutputFormat::Text );
		result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"--format", L"text-timestamps" }, request );
		CHECK( result.status == ParseStatus::Success && request.outputFormat == OutputFormat::TextTimestamps );
		result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"--format", L"srt-words" }, request );
		CHECK( result.status == ParseStatus::Success && request.outputFormat == OutputFormat::SubRipWords );
		result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"--engine", L"auto-vulkan" }, request );
		CHECK( result.status == ParseStatus::Success && request.engine == Engine::AutoVulkan );
		result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"--engine", L"whispercpp-cuda" }, request );
		CHECK( result.status == ParseStatus::Success && request.engine == Engine::WhisperCppCuda && request.engineSpecified );
			result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"--engine", L"transcribecpp-cuda" }, request );
			CHECK( result.status == ParseStatus::Success && request.engine == Engine::TranscribeCppCuda && request.engineSpecified );
			HeadlessSavedPreferences saved;
			saved.engineChoice = static_cast<std::uint32_t>( EngineChoice::BuiltinWhisper );
			saved.outputFormat = EngineOutputFormat::SubRip;
			saved.vulkanOptions.ggufCudaThreads = 8;
			saved.vulkanOptions.ggufCudaDevice = 1;
			EngineExecutionConfiguration configuration;
			const auto configurationResult = buildHeadlessExecutionConfiguration(
				request, saved, UINT32_MAX, 42, L"D:\\Models\\large-v3-turbo.gguf", configuration );
			CHECK( static_cast<bool>( configurationResult ) );
			CHECK( configuration.engineChoice == EngineChoice::TranscribeCppCuda );
			CHECK( !configuration.useVulkan );
			CHECK( configuration.vulkanOptions.ggufCudaThreads == 8 &&
				configuration.vulkanOptions.ggufCudaDevice == 1 );

		result = parse( { L"--help" }, request );
		CHECK( result.status == ParseStatus::HelpRequested );
		result = parse( { L"--help", L"--input", L"a.wav" }, request );
		CHECK( result.error == ParseError::HelpWithOtherArguments );
		result = parse( { L"--input", L"a.wav" }, request );
		CHECK( result.error == ParseError::MissingOutputChoice );
		result = parse( { L"--output", L"a.srt" }, request );
		CHECK( result.error == ParseError::MissingInput );
		result = parse( { L"--input", L"a.wav", L"--output" }, request );
		CHECK( result.error == ParseError::MissingOptionValue );
		result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"--mystery" }, request );
		CHECK( result.error == ParseError::UnknownOption );
		result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"extra" }, request );
		CHECK( result.error == ParseError::UnexpectedArgument );
		result = parse( { L"--input", L"a.wav", L"--input", L"b.wav", L"--output", L"b.srt" }, request );
		CHECK( result.error == ParseError::DuplicateOption );
		result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"--no-output" }, request );
		CHECK( result.error == ParseError::ConflictingOptions );
		result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"--translate", L"--no-translate" }, request );
		CHECK( result.error == ParseError::ConflictingOptions );
		result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"--vad-model", L"vad.onnx", L"--no-vad" }, request );
		CHECK( result.error == ParseError::ConflictingOptions );
		result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"--verify-audio", L"--no-audio-verification" }, request );
		CHECK( result.error == ParseError::ConflictingOptions );
		result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"--format", L"none" }, request );
		CHECK( result.error == ParseError::InvalidFormat );
		result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"--engine", L"crispasr" }, request );
		CHECK( result.status == ParseStatus::Success && request.engine == Engine::CrispAsr && request.engineSpecified );
		result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"--engine", L"cuda" }, request );
		CHECK( result.error == ParseError::InvalidEngine );
		result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"--language", L"fa-IR" }, request );
		CHECK( result.error == ParseError::InvalidLanguage );
		result = parse( { L"--input", L"a.wav", L"--output", L"a.srt", L"--language", L"1n" }, request );
		CHECK( result.error == ParseError::InvalidLanguage );
		result = parse( { L"--input", L"a.wav", L"--format", L"srt", L"--no-output" }, request );
		CHECK( result.error == ParseError::InvalidCombination );
		result = parse( { L"--input", L"a.wav", L"--no-output", L"--replace-output" }, request );
		CHECK( result.error == ParseError::InvalidCombination );
		result = parse( { L"--input", L"a.wav", L"--output", L"a.wav" }, request );
		CHECK( result.error == ParseError::InputAndOutputAreSame );
		result = parse( { L"--input", L"C:/Audio/a.wav", L"--output", L"c:\\audio\\A.WAV" }, request );
		CHECK( result.error == ParseError::InputAndOutputAreSame );
		result = parse( { L"--input", L"bad|path.wav", L"--output", L"out.srt" }, request );
		CHECK( result.error == ParseError::InvalidPath );
		result = parse( { L"--input", L"a.wav", L"--output", L"out.srt", L"--format", L"srt", L"--format", L"vtt" }, request );
		CHECK( result.error == ParseError::DuplicateOption );
		result = parse( { L"--input", L"a.wav", L"--output", L"out.srt", L"--model", L"" }, request );
		CHECK( result.error == ParseError::MissingOptionValue );
	}



	std::printf( failures ? "%d management tests failed\n" : "All management-layer tests passed\n", failures );
	return failures ? 1 : 0;
}
