#include "../../Examples/WhisperDesktop/EngineManifest.h"
#include "../../Examples/WhisperDesktop/EngineBinaryIdentity.h"
#include "../../Examples/WhisperDesktop/EngineBinaryLocator.h"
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
		const bool cuda=EngineBinaryLocator::findInDirectoryWithProbe(L"C:\\Apps\\WhisperDesktop",
			EngineBackend::EngineFamily::WhisperCpp,EngineBackend::ComputeBackend::Cuda,
			EngineBackend::TargetPlatform::Windows,path,reason,
			[&](const std::wstring&){probes.emplace_back(L"unexpected");return true;},
			[&](const std::wstring&,const std::wstring&,const std::string&,std::wstring&){verified=true;return true;});
		CHECK(!cuda&&!verified&&probes.empty()&&path.empty());
		CHECK(reason.find(L"planned")!=std::wstring::npos);
		const bool unsupported=EngineBinaryLocator::findInDirectoryWithProbe(L"C:\\Apps\\WhisperDesktop",
			EngineBackend::EngineFamily::TranscribeCpp,EngineBackend::ComputeBackend::Cuda,
			EngineBackend::TargetPlatform::Windows,path,reason,
			[](const std::wstring&){return true;},
			[](const std::wstring&,const std::wstring&,const std::string&,std::wstring&){return true;});
		CHECK(!unsupported&&path.empty()&&reason.find(L"unsupported")!=std::wstring::npos);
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
			"{\"type\":\"batch_header\"}", true, "chunk.wav", 0, 2, 0, -1,
			ggufOnRunning, ggufOnProgress ) );
		CHECK( gguf.consumeLine(
			"{\"file\":\"chunk.wav\",\"segments\":[{\"t0_ms\":0,\"t1_ms\":1000,\"text\":\"Hello\"}]}",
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
			"{\"type\":\"batch_header\"}\n"
			"{\"file\":\"chunk.wav\",\"segments\":[{\"t0_ms\":0,\"t1_ms\":1000,\"text\":\"Hello\"}]}\n" );

		ProcessOutput invalidGguf;
		CHECK( invalidGguf.consumeLine(
			"{\"type\":\"batch_header\"}", true, "chunk.wav", 0, 1, 0, -1, [] {}, []( double ) {} ) );
		CHECK( !invalidGguf.consumeLine(
			"{\"file\":\"wrong.wav\",\"segments\":[]}", true, "chunk.wav", 0, 1, 0, -1,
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
		CHECK( !headerOnly.parseData( "{\"type\":\"batch_header\"}\n", "chunk.wav" ) );
		GgufJsonlBatch duplicateRows;
		CHECK( !duplicateRows.parseData( gguf.resultData + "{\"file\":\"chunk.wav\",\"segments\":[]}\n", "chunk.wav" ) );

		GgufJsonlBatch emptySegments;
		CHECK( emptySegments.parseData(
			"{\"type\":\"batch_header\"}\n"
			"{\"file\":\"chunk.wav\",\"segments\":[]}\n", "chunk.wav" ) );
		CHECK( emptySegments.cues().empty() );

		std::vector<WhisperDesktop::VulkanCli::Cue> srtCues;
		CHECK( parseSrtResult( "", srtCues ) && srtCues.empty() );
		CHECK( parseSrtResult( " \t\r\n", srtCues ) && srtCues.empty() );
		CHECK( !parseSrtResult( "not an SRT result", srtCues ) && srtCues.empty() );
		CHECK( parseSrtResult( "1\n00:00:00,000 --> 00:00:01,000\nHello\n", srtCues ) );
		CHECK( srtCues.size() == 1 && srtCues[0].text == "Hello" );
	}

	std::printf(failures ? "%d engine manifest tests failed\n" : "All engine manifest tests passed\n", failures);
	return failures ? 1 : 0;
}
