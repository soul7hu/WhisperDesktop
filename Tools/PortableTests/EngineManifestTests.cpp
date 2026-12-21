#include "../../Examples/WhisperDesktop/EngineManifest.h"
#include "../../Examples/WhisperDesktop/VulkanEngineLocator.h"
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

	std::printf(failures ? "%d engine manifest tests failed\n" : "All engine manifest tests passed\n", failures);
	return failures ? 1 : 0;
}
