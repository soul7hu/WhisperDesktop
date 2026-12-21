#include "../../Examples/WhisperDesktop/EngineManifest.h"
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
	std::printf(failures ? "%d engine manifest tests failed\n" : "All engine manifest tests passed\n", failures);
	return failures ? 1 : 0;
}
