#include "../../Examples/WhisperDesktop/ChunkPlan.h"
#include "../../Examples/WhisperDesktop/JobJournal.h"
#include "../../Examples/WhisperDesktop/GgufCli.h"
#include <cstdio>
#include <string>
#include <vector>

using namespace WhisperDesktop;
static int failures = 0;
#define CHECK(x) do { if(!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while(0)

int main()
{
	const std::uint64_t second = Chunking::ticksPerSecond;
	const auto plan = Chunking::makePlan( 1000 * second, 600 * second, 10 * second );
	CHECK( plan.size() == 2 );
	if( plan.size() == 2 )
	{
		CHECK( plan[0].inputBeginTicks == 0 && plan[0].inputEndTicks == 600 * second );
		CHECK( plan[1].inputBeginTicks == 590 * second && plan[1].inputEndTicks == 1000 * second );
		CHECK( plan[0].coreEndTicks == 595 * second );
		CHECK( plan[1].coreBeginTicks == 595 * second );
	}
	CHECK( Chunking::validPlan( plan, 1000 * second ) );
	CHECK( Chunking::makePlan( 0, 600 * second, 10 * second ).empty() );
	CHECK( Chunking::makePlan( 100 * second, 0, 10 * second ).empty() );
	CHECK( Chunking::makePlan( 100 * second, 10 * second, 10 * second ).empty() );
	CHECK( Chunking::makePlan( 5 * second, 600 * second, 10 * second ).size() == 1 );

	const auto oddOverlap = Chunking::makePlan( 100, 50, 5 );
	CHECK( oddOverlap.size() == 3 );
	for( std::size_t index = 1; index < oddOverlap.size(); ++index )
		CHECK( oddOverlap[ index - 1 ].coreEndTicks == oddOverlap[ index ].coreBeginTicks );

	std::vector<Chunking::ChunkResult> results( plan.size() );
	results[0].successful = true;
	results[1].successful = true;
	results[0].cues.push_back( { 100 * second, 102 * second, "opening line" } );
	results[0].cues.push_back( { 595 * second, 597 * second, "the refrain" } );
	results[1].cues.push_back( { 5 * second, 7 * second, "the refrain" } );
	results[1].cues.push_back( { 110 * second, 112 * second, "the refrain" } );
	const auto merged = Chunking::merge( plan, results, 1000 * second );
	CHECK( merged.complete );
	CHECK( merged.cues.size() == 3 );
	if( merged.cues.size() == 3 )
	{
		CHECK( merged.cues[0].begin == 100 * second );
		CHECK( merged.cues[1].begin == 595 * second );
		CHECK( merged.cues[2].begin == 700 * second );
	}
	results[1].successful = false;
	CHECK( !Chunking::merge( plan, results, 1000 * second ).complete );


	WhisperDesktop::VulkanCli::Batch strictEmptyBatch;
	CHECK( strictEmptyBatch.parse( R"({"type":"batch_header"})" ) );
	CHECK( !strictEmptyBatch.parse( R"({"file":"chunk-0001.wav","segments":[]})", "chunk-0001.wav" ) );
	CHECK( !strictEmptyBatch.complete() );

	WhisperDesktop::VulkanCli::Batch silentBatch;
	CHECK( silentBatch.parse( R"({"type":"batch_header"})" ) );
	CHECK( silentBatch.parse( R"({"file":"chunk-0001.wav","segments":[]})", "chunk-0001.wav", true ) );
	CHECK( silentBatch.complete( true ) );
	CHECK( !silentBatch.complete() );

	WhisperDesktop::VulkanCli::Batch wrongFileBatch;
	CHECK( wrongFileBatch.parse( R"({"type":"batch_header"})" ) );
	CHECK( !wrongFileBatch.parse( R"({"file":"input.wav","segments":[]})", "chunk-0002.wav" ) );

	WhisperDesktop::VulkanCli::Batch populatedBatch;
	CHECK( populatedBatch.parse( R"({"type":"batch_header"})" ) );
	CHECK( populatedBatch.parse( R"({"file":"chunk-0003.wav","segments":[{"t0_ms":10,"t1_ms":900,"text":"hello"}]})", "chunk-0003.wav" ) );
	CHECK( populatedBatch.complete() && populatedBatch.cues.size() == 1 );

	Journal::Record record;
	record.jobId = 42;
	record.engine = EngineKind::WhisperCppVulkan;
	record.input = { "C:\\audio\\meeting.wav", 123456, 789, "" };
	record.model = { "models/medium.bin", 987654, 987, "" };
	record.outputPath = "C:\\audio\\meeting.srt";
	record.language = "en";
	record.profile = "vad=1;model=vad-small.onnx;ranges=0-1000,1200-2400";
	for( const auto& chunk : plan )
		record.chunks.push_back( { chunk, false, {}, {} } );
	record.chunks[0].complete = true;
	record.chunks[0].resultFile = "chunk-0000.srt";
	record.chunks[0].resultSha256 = std::string( 64, 'b' );

	CHECK( Journal::valid( record ) );
	const std::string encoded = Journal::serialize( record );
	CHECK( !encoded.empty() );
	Journal::Record decoded;
	CHECK( Journal::parse( encoded, decoded ) );
	CHECK( Journal::matchesRequest( record, decoded ) );
	CHECK( decoded.profile == record.profile );

	Journal::Record changed = record;
	changed.input.sizeBytes++;
	CHECK( !Journal::matchesRequest( decoded, changed ) );
	changed = record;
	changed.profile = "vad=0";
	CHECK( !Journal::matchesRequest( decoded, changed ) );
	changed = record;
	changed.language = "fa";
	CHECK( !Journal::matchesRequest( decoded, changed ) );
	changed = record;
	changed.chunks[0].resultFile = "../outside.srt";
	CHECK( !Journal::valid( changed ) );
	changed = record;
	changed.chunks[0].resultSha256 = "bad";
	CHECK( !Journal::valid( changed ) );
	changed = record;
	changed.input.path.push_back( '\0' );
	CHECK( !Journal::valid( changed ) );

	std::string corrupted = encoded;
	corrupted[0] = 'X';
	CHECK( !Journal::parse( corrupted, decoded ) );
	corrupted = encoded + "unknown\tfield\n";
	CHECK( !Journal::parse( corrupted, decoded ) );

	std::printf( failures ? "%d Stage 3 tests failed\n" : "All Stage 3 tests passed\n", failures );
	return failures ? 1 : 0;
}
