#include "../../Examples/WhisperDesktop/ChunkPlan.h"
#include "../../Examples/WhisperDesktop/JobJournal.h"
#include "../../Examples/WhisperDesktop/GgufCli.h"
#include "../../Examples/WhisperDesktop/BuiltinVadTimeline.h"
#include "../../Examples/WhisperDesktop/BuiltinVadPolicy.h"
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

using namespace WhisperDesktop;
static int failures = 0;
#define CHECK(x) do { if(!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while(0)

namespace
{
	struct TimelineTestTick { std::uint64_t ticks = 0; };
	struct TimelineTestSpan { TimelineTestTick begin, end; };
	struct TimelineTestSegment { TimelineTestSpan time; };
	struct TimelineTestToken { TimelineTestSpan time; TimelineTestTick timeDtw, timeDtwStart; };
	struct TimelineTestInterval { TimelineTestTick begin, end; };
}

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

	// Built-in Whisper VAD packed-time mapping: cut boundaries, DTW sentinels,
	// interval clamping and source-duration clamping stay independent of the GPU engine.
	const std::uint64_t ticksPerSample = second / VadPlan::sampleRate;
	const BuiltinVadTimeline::Plan vadPlan{ { 100, 0, 100 }, { 1000, 120, 100 } };
	const std::uint64_t vadSourceDuration = 2000 * ticksPerSample;
	CHECK( BuiltinVadTimeline::toSourceTicks( vadPlan, 120 * ticksPerSample, false, vadSourceDuration ) == 1000 * ticksPerSample );
	CHECK( BuiltinVadTimeline::toSourceTicks( vadPlan, 120 * ticksPerSample, true, vadSourceDuration ) == 200 * ticksPerSample );
	CHECK( BuiltinVadTimeline::toSourceTicks( vadPlan, 220 * ticksPerSample, false, 1050 * ticksPerSample ) == 1050 * ticksPerSample );
	std::vector<TimelineTestSegment> timelineSegments( 1 );
	timelineSegments[ 0 ].time.begin.ticks = 120 * ticksPerSample;
	timelineSegments[ 0 ].time.end.ticks = 130 * ticksPerSample;
	BuiltinVadTimeline::remapSegments( timelineSegments, vadPlan, vadSourceDuration );
	CHECK( timelineSegments[ 0 ].time.begin.ticks == 1000 * ticksPerSample );
	CHECK( timelineSegments[ 0 ].time.end.ticks == 1010 * ticksPerSample );
	std::vector<TimelineTestToken> timelineTokens( 1 );
	timelineTokens[ 0 ].time.begin.ticks = 125 * ticksPerSample;
	timelineTokens[ 0 ].time.end.ticks = 130 * ticksPerSample;
	timelineTokens[ 0 ].timeDtw.ticks = 140 * ticksPerSample;
	timelineTokens[ 0 ].timeDtwStart.ticks = 0;
	BuiltinVadTimeline::remapTokens( timelineTokens, vadPlan, vadSourceDuration );
	CHECK( timelineTokens[ 0 ].time.begin.ticks == 1005 * ticksPerSample );
	CHECK( timelineTokens[ 0 ].time.end.ticks == 1010 * ticksPerSample );
	CHECK( timelineTokens[ 0 ].timeDtw.ticks == 1020 * ticksPerSample );
	CHECK( timelineTokens[ 0 ].timeDtwStart.ticks == 100 * ticksPerSample );
	std::vector<TimelineTestToken> missingDtwStart( 1 );
	missingDtwStart[ 0 ].timeDtwStart.ticks = ( std::numeric_limits<std::uint64_t>::max )();
	BuiltinVadTimeline::remapTokens( missingDtwStart, vadPlan, vadSourceDuration );
	CHECK( missingDtwStart[ 0 ].timeDtwStart.ticks == ( std::numeric_limits<std::uint64_t>::max )() );
	std::vector<TimelineTestInterval> timelineIntervals( 1 );
	timelineIntervals[ 0 ].begin.ticks = 119 * ticksPerSample;
	timelineIntervals[ 0 ].end.ticks = 121 * ticksPerSample;
	BuiltinVadTimeline::remapIntervals( timelineIntervals, vadPlan, vadSourceDuration );
	CHECK( timelineIntervals[ 0 ].begin.ticks == 200 * ticksPerSample );
	CHECK( timelineIntervals[ 0 ].end.ticks == 1001 * ticksPerSample );
	std::vector<TimelineTestSegment> collapsedBoundary( 1 );
	collapsedBoundary[ 0 ].time.begin.ticks = 120 * ticksPerSample;
	collapsedBoundary[ 0 ].time.end.ticks = 120 * ticksPerSample;
	BuiltinVadTimeline::remapSegments( collapsedBoundary, vadPlan, vadSourceDuration );
	CHECK( collapsedBoundary[ 0 ].time.end.ticks == collapsedBoundary[ 0 ].time.begin.ticks );

	// VAD decision policy: cancellation priority and full-file Whisper safety fallbacks.
	using BuiltinVadPolicy::Action;
	using BuiltinVadPolicy::Reason;
	auto decision = BuiltinVadPolicy::afterDetection( true, false );
	CHECK( decision.action == Action::Cancelled && decision.reason == Reason::Cancelled );
	decision = BuiltinVadPolicy::afterDetection( false, false );
	CHECK( decision.action == Action::FullFileFallback && decision.reason == Reason::DetectionFailed );
	decision = BuiltinVadPolicy::afterDetection( false, true );
	CHECK( decision.action == Action::Continue && decision.reason == Reason::None );
	decision = BuiltinVadPolicy::afterPlan( false, false );
	CHECK( decision.action == Action::FullFileFallback && decision.reason == Reason::NoSpeechDetected );
	decision = BuiltinVadPolicy::afterPlan( true, false );
	CHECK( decision.action == Action::FullFileFallback && decision.reason == Reason::SavingsTooSmall );
	decision = BuiltinVadPolicy::afterPlan( true, true );
	CHECK( decision.action == Action::Continue && decision.reason == Reason::None );
	decision = BuiltinVadPolicy::afterPackedRun( true, false );
	CHECK( decision.action == Action::Cancelled && decision.reason == Reason::Cancelled );
	decision = BuiltinVadPolicy::afterPackedRun( false, false );
	CHECK( decision.action == Action::FullFileFallback && decision.reason == Reason::PackedTranscriptionFailed );
	decision = BuiltinVadPolicy::afterPackedRun( true, true );
	CHECK( decision.action == Action::Continue && decision.reason == Reason::None );
	decision = BuiltinVadPolicy::afterPackedResult( false, false );
	CHECK( decision.action == Action::FullFileFallback && decision.reason == Reason::NoWordsInPackedAudio );
	decision = BuiltinVadPolicy::afterPackedResult( true, false );
	CHECK( decision.action == Action::Continue && decision.reason == Reason::None );
	decision = BuiltinVadPolicy::afterPackedResult( false, true );
	CHECK( decision.action == Action::Continue && decision.reason == Reason::None );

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
	CHECK( strictEmptyBatch.parse( R"({"type":"batch_header","load_ms":12})" ) );
	CHECK( !strictEmptyBatch.parse( R"({"file":"chunk-0001.wav","text":"","segments":[]})", "chunk-0001.wav" ) );
	CHECK( !strictEmptyBatch.complete() );
	WhisperDesktop::VulkanCli::Batch missingLoadHeader;
	CHECK( !missingLoadHeader.parse( R"({"type":"batch_header"})" ) );

	WhisperDesktop::VulkanCli::Batch silentBatch;
	CHECK( silentBatch.parse( R"({"type":"batch_header","load_ms":12})" ) );
	CHECK( silentBatch.parse( R"({"file":"chunk-0001.wav","text":"","segments":[]})", "chunk-0001.wav", true ) );
	CHECK( silentBatch.complete( true ) );
	CHECK( !silentBatch.complete() );

	WhisperDesktop::VulkanCli::Batch wrongFileBatch;
	CHECK( wrongFileBatch.parse( R"({"type":"batch_header","load_ms":12})" ) );
	CHECK( !wrongFileBatch.parse( R"({"file":"input.wav","text":"","segments":[]})", "chunk-0002.wav" ) );

	WhisperDesktop::VulkanCli::Batch populatedBatch;
	CHECK( populatedBatch.parse( R"({"type":"batch_header","load_ms":12})" ) );
	CHECK( populatedBatch.parse( R"({"file":"chunk-0003.wav","text":"hello","segments":[{"t0_ms":10,"t1_ms":900,"text":"hello"}]})", "chunk-0003.wav" ) );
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
