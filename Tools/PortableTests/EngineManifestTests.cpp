#include "../../Examples/WhisperDesktop/EngineManifest.h"
#include "../../Examples/WhisperDesktop/EngineBinaryIdentity.h"
#include "../../Examples/WhisperDesktop/EngineBackendSelection.h"
#include "../../Examples/WhisperDesktop/EngineBinaryLocator.h"
#include "../../Examples/WhisperDesktop/EngineReadiness.h"
#include "../../Examples/WhisperDesktop/BuiltinDirectComputeEvidence.h"
#include "../../Examples/WhisperDesktop/TranscribeDeviceProbe.h"
#ifdef _WIN32
#include "../../Examples/WhisperDesktop/CudaRuntimeResolver.h"
#endif
#include "../../Examples/WhisperDesktop/VulkanEngineLocator.h"
#include "../../Examples/WhisperDesktop/VulkanProcessOutput.h"
#include <cstdio>
#include <string>
#include <vector>
static int failures = 0;
#define CHECK(x) do { if(!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while(0)
int main()
{
	using namespace WhisperDesktop::EngineManifest;
#ifdef _WIN32
	{
		using namespace WhisperDesktop::CudaRuntimeResolver;
		FileVersion cudart124, cublas124, cuda129, cmake124;
		CHECK( decodeCudaDllVersion( 6, 14, 11, 12040, cudart124 ) );
		CHECK( cudart124.major == 12 && cudart124.minor == 4 && cudart124.build == 0 );
		CHECK( decodeCudaDllVersion( 6, 14, 11, 1245, cublas124 ) );
		CHECK( cublas124.major == 12 && cublas124.minor == 4 && cublas124.build == 5 );
		CHECK( decodeCudaDllVersion( 6, 14, 11, 12090, cuda129 ) );
		CHECK( cuda129.major == 12 && cuda129.minor == 9 );
		CHECK( decodeCudaDllVersion( 12, 4, 131, 0, cmake124 ) );
		CHECK( cmake124.major == 12 && cmake124.minor == 4 && cmake124.build == 131 );
		CHECK( !decodeCudaDllVersion( 6, 14, 11, 999, cmake124 ) );
		FileVersion minimum124, minimum129;
		CHECK( parseMinimumRuntimeVersion( "12.4", minimum124 ) );
		CHECK( parseMinimumRuntimeVersion( "12.9", minimum129 ) );
		CHECK( versionAtLeast( cudart124, minimum124 ) );
		CHECK( !versionAtLeast( cudart124, minimum129 ) );
		CHECK( isCudaRuntimeDllName( L"cublas64_12.dll" ) );
		CHECK( isCudaRuntimeDllName( L"nvrtc64_12.dll" ) );
		CHECK( !isCudaRuntimeDllName( L"nvcuda.dll" ) );
		CHECK( !isCudaRuntimeDllName( L"vcruntime140.dll" ) );
	}
#endif
	const std::string a(64, 'a'), b(64, 'b');
	const std::string good = std::string("WHEM\t1\n") + "vulkan/whisper-cli.exe\t" + a + "\n" +
		"gguf-vulkan/transcribe-cli.exe\t" + b + "\n";
	std::vector<Entry> entries;
	CHECK(parse(good, entries));
	CHECK(entries.size() == 2);
	CHECK(verify(entries, "vulkan/whisper-cli.exe", a) == Verification::Verified);
	CHECK(verify(entries, "vulkan/whisper-cli.exe", b) == Verification::HashMismatch);
	CHECK(verify(entries, "missing.exe", a) == Verification::MissingEntry);
	CHECK(!parse("WHEM\t2\n" + std::string("vulkan/whisper-cli.exe\t") + a, entries));
	CHECK(!parse(std::string("WHEM\t1\n../bad.exe\t") + a + "\n", entries));
	CHECK(!parse(good + "vulkan/whisper-cli.exe\t" + a + "\n", entries));
	CHECK(!parse(std::string("WHEM\t1\nvulkan/whisper-cli.exe\tnot-a-hash\n"), entries));
	{
		using namespace WhisperDesktop;
		std::wstring path=L"stale", reason=L"stale";
		std::vector<std::wstring> probes;
		bool verified=false;
		const bool classic=EngineBinaryLocator::findInDirectoryWithProbe(L"C:\\Apps\\WhisperDesktop",
			EngineBackend::EngineFamily::WhisperCpp,EngineBackend::ComputeBackend::Vulkan,
			EngineBackend::TargetPlatform::Windows,path,reason,
			[&](const std::wstring& p){probes.push_back(p);return true;},
			[&](const std::wstring& d,const std::wstring& p,const std::string& rel,std::wstring& why){
				verified=true; CHECK(d==L"C:\\Apps\\WhisperDesktop");
				CHECK(p==L"C:\\Apps\\WhisperDesktop\\vulkan\\whisper-cli.exe");
				CHECK(rel=="vulkan/whisper-cli.exe");why.clear();return true;});
		CHECK(classic&&verified&&reason.empty()&&probes.size()==1);
		CHECK(path==L"C:\\Apps\\WhisperDesktop\\vulkan\\whisper-cli.exe");
		probes.clear();verified=false;
		const bool gguf=EngineBinaryLocator::findInDirectoryWithProbe(L"C:\\Apps\\WhisperDesktop",
			EngineBackend::EngineFamily::TranscribeCpp,EngineBackend::ComputeBackend::Vulkan,
			EngineBackend::TargetPlatform::Windows,path,reason,
			[&](const std::wstring& p){probes.push_back(p);return true;},
			[&](const std::wstring&,const std::wstring& p,const std::string& rel,std::wstring& why){
				verified=true;CHECK(p==L"C:\\Apps\\WhisperDesktop\\gguf-vulkan\\transcribe-cli.exe");
				CHECK(rel=="gguf-vulkan/transcribe-cli.exe");why.clear();return true;});
		CHECK(gguf&&verified&&probes.size()==1);
		probes.clear();verified=false;
		const bool cuda=EngineBinaryLocator::findInDirectoriesWithProbe(L"C:\\Apps\\WhisperDesktop",
			L"C:\\Engines\\ClassicCuda",EngineBackend::EngineFamily::WhisperCpp,
			EngineBackend::ComputeBackend::Cuda,EngineBackend::TargetPlatform::Windows,path,reason,
			[&](const std::wstring& p){probes.push_back(p);return true;},
			[&](const std::wstring&,const std::wstring&,const std::string&,std::wstring&){verified=true;return true;});
		CHECK(cuda&&!verified&&probes.size()==1);
		CHECK(path==L"C:\\Engines\\ClassicCuda\\whisper-cli.exe");
		probes.clear();verified=false;
		const bool ggufCuda=EngineBinaryLocator::findInDirectoriesWithProbe(L"C:\\Apps\\WhisperDesktop",
			L"C:\\Engines\\TranscribeCuda",EngineBackend::EngineFamily::TranscribeCpp,
			EngineBackend::ComputeBackend::Cuda,EngineBackend::TargetPlatform::Windows,path,reason,
			[&](const std::wstring& p){probes.push_back(p);return true;},
			[&](const std::wstring&,const std::wstring&,const std::string&,std::wstring&){verified=true;return true;});
		CHECK(ggufCuda&&!verified&&probes.size()==1);
		CHECK(path==L"C:\\Engines\\TranscribeCuda\\transcribe-cli.exe");
		probes.clear();verified=false;
		const bool missingExternalExecutable=EngineBinaryLocator::findInDirectoriesWithProbe(
			L"C:\\Apps\\WhisperDesktop",L"C:\\Engines\\TranscribeCuda",
			EngineBackend::EngineFamily::TranscribeCpp,EngineBackend::ComputeBackend::Cuda,
			EngineBackend::TargetPlatform::Windows,path,reason,
			[&](const std::wstring& p){probes.push_back(p);return false;},
			[&](const std::wstring&,const std::wstring&,const std::string&,std::wstring&){verified=true;return true;});
		CHECK(!missingExternalExecutable&&!verified&&probes.size()==1);
		CHECK(path==L"C:\\Engines\\TranscribeCuda\\transcribe-cli.exe");
		CHECK(reason==L"the expected engine executable was not found in the selected folder");
		probes.clear();
		const bool missingExternal=EngineBinaryLocator::findInDirectoriesWithProbe(L"C:\\Apps\\WhisperDesktop",
			L"",EngineBackend::EngineFamily::TranscribeCpp,EngineBackend::ComputeBackend::Cuda,
			EngineBackend::TargetPlatform::Windows,path,reason,
			[&](const std::wstring& p){probes.push_back(p);return true;},
			[&](const std::wstring&,const std::wstring&,const std::string&,std::wstring&){return true;});
		CHECK(!missingExternal&&probes.empty()&&!reason.empty());
		const auto cudaChoice = EngineBackendSelection::mapEngineChoice( EngineChoice::WhisperCppCuda );
		CHECK( cudaChoice.mapped() && cudaChoice.engine == EngineBackend::EngineFamily::WhisperCpp &&
			cudaChoice.backend == EngineBackend::ComputeBackend::Cuda );
		const auto cudaKind = EngineBackendSelection::mapEngineKind( EngineKind::WhisperCppCuda );
		CHECK( cudaKind.mapped() && cudaKind.engine == EngineBackend::EngineFamily::WhisperCpp &&
			cudaKind.backend == EngineBackend::ComputeBackend::Cuda );
		CHECK(!EngineBinaryLocator::findInDirectoryWithProbe(L"",EngineBackend::EngineFamily::WhisperCpp,
			EngineBackend::ComputeBackend::Vulkan,EngineBackend::TargetPlatform::Windows,path,reason,
			[](const std::wstring&){return true;},
			[](const std::wstring&,const std::wstring&,const std::string&,std::wstring&){return true;}));
	}
	{
		using namespace WhisperDesktop::VulkanEngineLocator;
		std::wstring executablePath = L"stale";
		std::wstring reason = L"stale-reason";
		std::vector<std::wstring> probes;
		bool verifyCalled = false;
		const bool found = findInDirectoryWithProbe(
			L"C:\\Apps\\WhisperDesktop", false, executablePath, reason,
			[&]( const std::wstring& path ) { probes.push_back( path ); return true; },
			[&]( const std::wstring& directory, const std::wstring& executable,
				const std::string& relativePath, std::wstring& verificationReason )
			{
				verifyCalled = true;
				CHECK( directory == L"C:\\Apps\\WhisperDesktop" );
				CHECK( executable == L"C:\\Apps\\WhisperDesktop\\vulkan\\whisper-cli.exe" );
				CHECK( relativePath == "vulkan/whisper-cli.exe" );
				verificationReason.clear();
				return true;
			} );
		CHECK( found && verifyCalled && reason.empty() );
		CHECK( probes.size() == 1 );
		CHECK( executablePath == L"C:\\Apps\\WhisperDesktop\\vulkan\\whisper-cli.exe" );

		verifyCalled = false;
		probes.clear();
		const bool ggufFound = findInDirectoryWithProbe(
			L"C:\\Apps\\WhisperDesktop\\", true, executablePath, reason,
			[&]( const std::wstring& path ) { probes.push_back( path ); return true; },
			[&]( const std::wstring& directory, const std::wstring& executable,
				const std::string& relativePath, std::wstring& verificationReason )
			{
				verifyCalled = true;
				CHECK( directory == L"C:\\Apps\\WhisperDesktop\\" );
				CHECK( executable == L"C:\\Apps\\WhisperDesktop\\gguf-vulkan\\transcribe-cli.exe" );
				CHECK( relativePath == "gguf-vulkan/transcribe-cli.exe" );
				verificationReason.clear();
				return true;
			} );
		CHECK( ggufFound && verifyCalled );
		CHECK( probes.size() == 1 );
		CHECK( executablePath == L"C:\\Apps\\WhisperDesktop\\gguf-vulkan\\transcribe-cli.exe" );

		verifyCalled = false;
		reason = L"old-reason";
		const bool missing = findInDirectoryWithProbe(
			L"C:\\Apps\\WhisperDesktop", false, executablePath, reason,
			[]( const std::wstring& ) { return false; },
			[&]( const std::wstring&, const std::wstring&, const std::string&, std::wstring& )
			{ verifyCalled = true; return true; } );
		CHECK( !missing && !verifyCalled && reason.empty() );
		CHECK( executablePath == L"C:\\Apps\\WhisperDesktop\\vulkan\\whisper-cli.exe" );

		const bool rejected = findInDirectoryWithProbe(
			L"C:\\Apps\\WhisperDesktop", false, executablePath, reason,
			[]( const std::wstring& ) { return true; },
			[]( const std::wstring&, const std::wstring&, const std::string&, std::wstring& why )
			{ why = L"manifest rejected"; return false; } );
		CHECK( !rejected && reason == L"manifest rejected" );

		executablePath = L"keep-on-empty";
		reason = L"old-reason";
		const bool emptyRoot = findInDirectoryWithProbe(
			L"", false, executablePath, reason,
			[]( const std::wstring& ) { return true; },
			[]( const std::wstring&, const std::wstring&, const std::string&, std::wstring& ) { return true; } );
		CHECK( !emptyRoot && executablePath == L"keep-on-empty" && reason.empty() );
	}

	{
		using WhisperDesktop::VulkanProcessOutput::ProcessOutput;
		ProcessOutput classic;
		std::size_t runningCalls = 0;
		std::vector<double> progressValues;
		auto onRunning = [&] { ++runningCalls; };
		auto onProgress = [&]( double value ) { progressValues.push_back( value ); };
		CHECK( classic.consumeLine(
			"whisper_print_progress_callback: progress = 42%", false, "chunk.wav",
			0, 2, 0, -1, onRunning, onProgress ) );
		CHECK( classic.consumeLine(
			"whisper_print_progress_callback: progress = 110%", false, "chunk.wav",
			0, 2, 0, -1, onRunning, onProgress ) );
		CHECK( runningCalls == 1 );
		CHECK( progressValues.size() == 2 );
		if( progressValues.size() == 2 )
		{
			CHECK( progressValues[0] > 0.288 && progressValues[0] < 0.290 );
			CHECK( progressValues[1] > 0.549 && progressValues[1] < 0.551 );
		}
		CHECK( classic.reportedTranscribing );

		ProcessOutput devices;
		const std::vector<std::string> deviceLines{
			"ggml_vulkan: Found 2 Vulkan devices:",
			"ggml_vulkan: 0 = Intel Graphics | uma: 1 | fp16: 1",
			"ggml_vulkan: 1 = NVIDIA Discrete GPU | uma: 0 | fp16: 1"
		};
		CHECK( devices.consumeLine( deviceLines[0], false, "chunk.wav", 0, 1, 0, -1,
			[] {}, []( double ) {} ) );
		CHECK( devices.consumeLine( deviceLines[1], false, "chunk.wav", 0, 1, 0, -1,
			[] {}, []( double ) {} ) );
		const bool continueAfterDiscrete = devices.consumeLine(
			deviceLines[2], false, "chunk.wav", 0, 1, 0, -1, [] {}, []( double ) {} );
		CHECK( !continueAfterDiscrete );
		CHECK( devices.declaredDeviceCount == 2 );
		CHECK( devices.devices.size() == 2 );
		CHECK( devices.betterDevice == 1 );
		CHECK( devices.tail.size() == 3 );

		devices.resetAttempt();
		CHECK( devices.tail.empty() && devices.devices.empty() );
		CHECK( devices.betterDevice == -1 && devices.declaredDeviceCount == 0 );
		for( int i = 0; i < 14; ++i )
		{
			const std::string diagnostic = "diagnostic-" + std::to_string( i );
			CHECK( devices.consumeLine( diagnostic, false, "chunk.wav", 0, 1, 1, 1,
				[] {}, []( double ) {} ) );
		}
		CHECK( devices.tail.size() == 12 );
		CHECK( devices.tail.front() == "diagnostic-2" );
		CHECK( devices.tail.back() == "diagnostic-13" );

		ProcessOutput gguf;
		std::size_t ggufRunningCalls = 0;
		std::vector<double> ggufProgress;
		auto ggufOnRunning = [&] { ++ggufRunningCalls; };
		auto ggufOnProgress = [&]( double value ) { ggufProgress.push_back( value ); };
		CHECK( gguf.consumeLine(
				"{\"type\":\"batch_header\",\"load_ms\":12}", true, "chunk.wav", 0, 2, 0, -1,
			ggufOnRunning, ggufOnProgress ) );
		CHECK( gguf.consumeLine(
				"{\"file\":\"chunk.wav\",\"text\":\"Hello\",\"segments\":[{\"t0_ms\":0,\"t1_ms\":1000,\"text\":\"Hello\"}]}",
			true, "chunk.wav", 0, 2, 0, -1, ggufOnRunning, ggufOnProgress ) );
		CHECK( gguf.batch.complete( true ) );
		CHECK( gguf.batch.cues().size() == 1 );
		if( gguf.batch.cues().size() == 1 )
		{
			CHECK( gguf.batch.cues()[0].begin == 0 );
			CHECK( gguf.batch.cues()[0].end == 10'000'000 );
			CHECK( gguf.batch.cues()[0].text == "Hello" );
		}
		CHECK( ggufRunningCalls == 2 );
		CHECK( ggufProgress.size() == 2 );
		CHECK( gguf.resultData ==
				"{\"type\":\"batch_header\",\"load_ms\":12}\n"
				"{\"file\":\"chunk.wav\",\"text\":\"Hello\",\"segments\":[{\"t0_ms\":0,\"t1_ms\":1000,\"text\":\"Hello\"}]}\n" );

		ProcessOutput invalidGguf;
		CHECK( invalidGguf.consumeLine(
				"{\"type\":\"batch_header\",\"load_ms\":12}", true, "chunk.wav", 0, 1, 0, -1, [] {}, []( double ) {} ) );
		CHECK( !invalidGguf.consumeLine(
				"{\"file\":\"wrong.wav\",\"text\":\"\",\"segments\":[]}", true, "chunk.wav", 0, 1, 0, -1,
			[] {}, []( double ) {} ) );
		CHECK( !invalidGguf.batch.complete( true ) );
		using namespace WhisperDesktop::VulkanChunkResult;
		GgufJsonlBatch restored;
		CHECK( restored.parseData( gguf.resultData, "chunk.wav" ) );
		CHECK( restored.complete( true ) );
		CHECK( restored.cues().size() == 1 );
		if( restored.cues().size() == 1 )
			CHECK( restored.cues()[0].text == "Hello" );

		GgufJsonlBatch wrongFile;
		CHECK( !wrongFile.parseData( gguf.resultData, "other.wav" ) );
		GgufJsonlBatch headerOnly;
			CHECK( !headerOnly.parseData( "{\"type\":\"batch_header\",\"load_ms\":12}\n", "chunk.wav" ) );
		GgufJsonlBatch duplicateRows;
		CHECK( !duplicateRows.parseData( gguf.resultData + "{\"file\":\"chunk.wav\",\"segments\":[]}\n", "chunk.wav" ) );

		GgufJsonlBatch emptySegments;
		CHECK( emptySegments.parseData(
				"{\"type\":\"batch_header\",\"load_ms\":12}\n"
				"{\"file\":\"chunk.wav\",\"text\":\"\",\"segments\":[]}\n", "chunk.wav" ) );
		CHECK( emptySegments.cues().empty() );

		std::vector<WhisperDesktop::VulkanCli::Cue> srtCues;
		CHECK( parseSrtResult( "", srtCues ) && srtCues.empty() );
		CHECK( parseSrtResult( " \t\r\n", srtCues ) && srtCues.empty() );
		CHECK( !parseSrtResult( "not an SRT result", srtCues ) && srtCues.empty() );
		CHECK( parseSrtResult( "1\n00:00:00,000 --> 00:00:01,000\nHello\n", srtCues ) );
		CHECK( srtCues.size() == 1 && srtCues[0].text == "Hello" );
	}

	{
		using namespace WhisperDesktop;
		using namespace EngineBackend;
		using namespace EngineReadiness;
		EvidenceSet e;
		e.modelCompatible = true;
		e.binary = Evidence::Present;
		e.runtime = Evidence::Unknown;
		e.driver = Evidence::Present;
		e.device = Evidence::Present;
		auto a = evaluate( EngineFamily::WhisperCpp, ComputeBackend::Vulkan,
			TargetPlatform::Windows, e );
		CHECK( a.status == Status::RuntimeUnknown && !a.ready() );
		e.runtime = Evidence::Present;
		CHECK( evaluate( EngineFamily::WhisperCpp, ComputeBackend::Vulkan,
			TargetPlatform::Windows, e ).ready() );
		e.runtime = Evidence::Missing;
		CHECK( evaluate( EngineFamily::WhisperCpp, ComputeBackend::Vulkan,
			TargetPlatform::Windows, e ).status == Status::RuntimeMissing );
		e.runtime = Evidence::Present;
		e.driver = Evidence::Unknown;
		CHECK( evaluate( EngineFamily::WhisperCpp, ComputeBackend::Vulkan,
			TargetPlatform::Windows, e ).status == Status::DriverUnknown );
		e.driver = Evidence::Present;
		e.device = Evidence::Unknown;
		CHECK( evaluate( EngineFamily::WhisperCpp, ComputeBackend::Vulkan,
			TargetPlatform::Windows, e ).status == Status::DeviceUnknown );
		e.device = Evidence::Present;
		e.modelCompatible = false;
		CHECK( evaluate( EngineFamily::WhisperCpp, ComputeBackend::Vulkan,
			TargetPlatform::Windows, e ).status == Status::ModelIncompatible );

		// Built-in Whisper is in-process: no separate runtime is required,
		// but its DirectCompute driver and device must be positively verified.
		e.modelCompatible = true;
		e.runtime = Evidence::Unknown;
		e.driver = Evidence::Present;
		e.device = Evidence::Present;
		CHECK( evaluate( EngineFamily::BuiltinWhisper, ComputeBackend::DirectCompute,
			TargetPlatform::Windows, e ).ready() );
		e.device = Evidence::Unknown;
		CHECK( evaluate( EngineFamily::BuiltinWhisper, ComputeBackend::DirectCompute,
			TargetPlatform::Windows, e ).status == Status::DeviceUnknown );

		e.device = Evidence::Present;
			// Both CUDA variants have distinct external Windows executable identities.
			// With the runtime still unverified, both must remain fail-closed as RuntimeUnknown.
			const auto classicCuda = evaluate( EngineFamily::WhisperCpp, ComputeBackend::Cuda,
				TargetPlatform::Windows, e );
			CHECK( classicCuda.status == Status::RuntimeUnknown &&
				classicCuda.availability == EngineBinaryIdentity::Availability::External && !classicCuda.ready() );
			const auto ggufCuda = evaluate( EngineFamily::TranscribeCpp, ComputeBackend::Cuda,
				TargetPlatform::Windows, e );
			CHECK( ggufCuda.status == Status::RuntimeUnknown &&
				ggufCuda.availability == EngineBinaryIdentity::Availability::External && !ggufCuda.ready() );
		CHECK( std::string( message( Status::RuntimeUnknown ) ).find( "not been checked" ) != std::string::npos );
	}
	{
		using namespace WhisperDesktop;
		TranscribeDeviceProbe::Parser probe;
		probe.consumeLine( "2 compute device(s):" );
		probe.consumeLine( "  [0] Intel UHD Graphics" );
		probe.consumeLine( "      name=Vulkan0 kind=vulkan type=igpu id=intel-0 uuid=none" );
		probe.consumeLine( "  [1] NVIDIA GeForce RTX 3050 Ti Laptop GPU" );
		probe.consumeLine( "      name=Vulkan1 kind=vulkan type=gpu id=nvidia-0 uuid=none" );
		probe.consumeLine( "  [2] CPU" );
		probe.consumeLine( "      name=CPU kind=cpu type=cpu id=none uuid=none" );
		CHECK( probe.finish( 0 ) );
		CHECK( probe.hasVulkanDevice() && probe.devices().size() == 2 );
		CHECK( probe.devices()[0].index == 0 && probe.devices()[0].type == "igpu" );
		CHECK( probe.devices()[0].description == "Intel UHD Graphics" );
		CHECK( probe.devices()[1].index == 1 && probe.devices()[1].type == "gpu" );
		CHECK( probe.devices()[1].description == "NVIDIA GeForce RTX 3050 Ti Laptop GPU" );

		EngineReadiness::EvidenceSet evidence;
		evidence.modelCompatible = true;
		evidence.binary = EngineReadiness::Evidence::Present;
		probe.applyEvidence( evidence );
		CHECK( evidence.runtime == EngineReadiness::Evidence::Present );
		CHECK( evidence.driver == EngineReadiness::Evidence::Present );
		CHECK( evidence.device == EngineReadiness::Evidence::Present );

		TranscribeDeviceProbe::Parser cpuOnly;
		cpuOnly.consumeLine( "1 compute device(s):" );
		cpuOnly.consumeLine( "  [0] CPU" );
		cpuOnly.consumeLine( "      name=CPU kind=cpu type=cpu id=none uuid=none" );
		CHECK( cpuOnly.finish( 0 ) && !cpuOnly.hasVulkanDevice() );
		EngineReadiness::EvidenceSet unknown;
		cpuOnly.applyEvidence( unknown );
		CHECK( unknown.runtime == EngineReadiness::Evidence::Unknown );
		CHECK( unknown.driver == EngineReadiness::Evidence::Unknown );
		CHECK( unknown.device == EngineReadiness::Evidence::Unknown );

		TranscribeDeviceProbe::Parser failed;
		failed.consumeLine( "  [0] NVIDIA GPU" );
		failed.consumeLine( "      name=Vulkan0 kind=vulkan type=gpu id=nvidia-0 uuid=none" );
		CHECK( !failed.finish( 1 ) && !failed.hasVulkanDevice() );
		EngineReadiness::EvidenceSet failedEvidence;
		failed.applyEvidence( failedEvidence );
		CHECK( failedEvidence.runtime == EngineReadiness::Evidence::Unknown );
		CHECK( failedEvidence.driver == EngineReadiness::Evidence::Unknown );
		CHECK( failedEvidence.device == EngineReadiness::Evidence::Unknown );
	}

	{
		using WhisperDesktop::BuiltinDirectComputeEvidence::confirmsInitializedDevice;
		using WhisperDesktop::BuiltinDirectComputeEvidence::gpuImplementation;
		using WhisperDesktop::BuiltinDirectComputeEvidence::hybridImplementation;
		CHECK( !confirmsInitializedDevice( false, gpuImplementation ) );
		CHECK( confirmsInitializedDevice( true, gpuImplementation ) );
		CHECK( confirmsInitializedDevice( true, hybridImplementation ) );
		CHECK( !confirmsInitializedDevice( true, 3 ) ); // Reference CPU implementation
		CHECK( !confirmsInitializedDevice( true, 0 ) ); // Unknown implementation
	}

	std::printf(failures ? "%d engine manifest tests failed\n" : "All engine manifest tests passed\n", failures);
	return failures ? 1 : 0;
}
