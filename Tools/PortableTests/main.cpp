// g++ -std=c++17 -O2 Tools/PortableTests/main.cpp -o portable-tests
#include "../../Examples/WhisperDesktop/VadPlan.h"
#include "../../Examples/WhisperDesktop/TechnicalRefinement.h"
#include "../../Whisper/Whisper/DecodeFallback.h"
#include "../../Whisper/Whisper/CheckedTensorSize.h"
#include "../../Whisper/Whisper/audioConstants.h"
#include "../../Whisper/Whisper/AudioWindowEvidence.h"
#include "../../Whisper/Whisper/UncertainIntervals.h"
#include "../../Whisper/Whisper/TranscribeCppGguf.h"
#include "../../Whisper/Whisper/DtwWordTiming.h"
#include "../../Examples/WhisperDesktop/GgufCli.h"
#include "../../Examples/WhisperDesktop/TranscriptModel.h"
#include "../../Examples/WhisperDesktop/TranscriptSerializer.h"
#include "../../Examples/WhisperDesktop/OutputPath.h"
#include "../../Examples/WhisperDesktop/TranscribeDeviceProbeState.h"
#include "../../Examples/WhisperDesktop/TranscriptionOutcome.h"
#include "AudioVerifyTests.h"
#include <cstdio>
#include <cstdint>
#include <algorithm>
#include <vector>
#include <cmath>
#include <random>
#include <array>
#include <limits>
#include <type_traits>

static int failures = 0;
#define CHECK_TRUE( x ) do { if( !( x ) ) { std::printf( "FAIL line %d: %s\n", __LINE__, #x ); failures++; } } while( 0 )

struct Region { size_t startSample, endSample; };



static bool testGgufGpt2ByteDecoding()
{
	using namespace Whisper::GgufCompat;
	std::string decoded;
	if( !decodeGpt2ByteLevelToken( u8"ĠØ¨Ø§", decoded ) )
		return false;
	if( decoded != std::string( " \xD8\xA8\xD8\xA7", 5 ) )
		return false;

	// ASCII special tokens remain unchanged.
	const std::string special = "<|startoftranscript|>";
	if( !decodeGpt2ByteLevelToken( special, decoded ) || decoded != special )
		return false;

	if( gpt2ByteFromUnicode( 0x0120 ) != 0x20 ||
		gpt2ByteFromUnicode( 0x00D8 ) != 0xD8 ||
		gpt2ByteFromUnicode( 0x00A8 ) != 0xA8 )
		return false;

	const std::vector<std::string> byteLevelTokens{ u8"Ġ", u8"Ø¨" };
	if( !hasGpt2ByteLevelMarkers( byteLevelTokens ) )
		return false;
	const std::vector<std::string> ordinaryTokens{ "hello", u8"سلام" };
	if( hasGpt2ByteLevelMarkers( ordinaryTokens ) )
		return false;

	// A literal Persian code point is not a GPT-2 byte-alphabet code point.
	if( decodeGpt2ByteLevelToken( u8"ب", decoded ) )
		return false;
	const std::string malformedUtf8( "\xF0\x28\x8C\x28", 4 );
	if( decodeGpt2ByteLevelToken( malformedUtf8, decoded ) )
		return false;
	return acceptsWhisperTokenCount( 51864, 51864 ) &&
		acceptsWhisperTokenCount( 50364, 51864 ) &&
		acceptsWhisperTokenCount( 50365, 51865 ) &&
		acceptsWhisperTokenCount( 50366, 51866 ) &&
		!acceptsWhisperTokenCount( 50363, 51864 ) &&
		!acceptsWhisperTokenCount( 50364, 51865 ) &&
		!acceptsWhisperTokenCount( 51865, 51864 ) &&
		!acceptsWhisperTokenCount( 0, 0 );
}

static bool testTranscribeCppGgufTensorAliases()
{
	using Whisper::GgufCompat::canonicalTensorName;
	struct Alias { const char* source; const char* expected; };
	const Alias aliases[] =
	{
		{ "enc.conv.0.weight", "encoder.conv1.weight" },
		{ "enc.conv.0.bias", "encoder.conv1.bias" },
		{ "enc.conv.1.weight", "encoder.conv2.weight" },
		{ "enc.conv.1.bias", "encoder.conv2.bias" },
		{ "enc.pos_emb.weight", "encoder.positional_embedding" },
		{ "enc.final_norm.weight", "encoder.ln_post.weight" },
		{ "enc.final_norm.bias", "encoder.ln_post.bias" },
		{ "dec.token_embd.weight", "decoder.token_embedding.weight" },
		{ "dec.pos_emb.weight", "decoder.positional_embedding" },
		{ "dec.final_norm.weight", "decoder.ln.weight" },
		{ "dec.final_norm.bias", "decoder.ln.bias" },
		{ "enc.blocks.31.norm_attn.weight", "encoder.blocks.31.attn_ln.weight" },
		{ "enc.blocks.0.attn.q.bias", "encoder.blocks.0.attn.query.bias" },
		{ "enc.blocks.2.attn.k.weight", "encoder.blocks.2.attn.key.weight" },
		{ "enc.blocks.3.attn.v.weight", "encoder.blocks.3.attn.value.weight" },
		{ "enc.blocks.4.attn.out.bias", "encoder.blocks.4.attn.out.bias" },
		{ "enc.blocks.5.norm_ffn.weight", "encoder.blocks.5.mlp_ln.weight" },
		{ "enc.blocks.6.ffn.fc1.weight", "encoder.blocks.6.mlp.0.weight" },
		{ "enc.blocks.7.ffn.fc2.bias", "encoder.blocks.7.mlp.2.bias" },
		{ "dec.blocks.3.norm_self.bias", "decoder.blocks.3.attn_ln.bias" },
		{ "dec.blocks.1.self_attn.q.weight", "decoder.blocks.1.attn.query.weight" },
		{ "dec.blocks.1.self_attn.k.weight", "decoder.blocks.1.attn.key.weight" },
		{ "dec.blocks.1.self_attn.v.bias", "decoder.blocks.1.attn.value.bias" },
		{ "dec.blocks.1.self_attn.out.weight", "decoder.blocks.1.attn.out.weight" },
		{ "dec.blocks.2.norm_cross.weight", "decoder.blocks.2.cross_attn_ln.weight" },
		{ "dec.blocks.2.cross_attn.q.bias", "decoder.blocks.2.cross_attn.query.bias" },
		{ "dec.blocks.2.cross_attn.k.weight", "decoder.blocks.2.cross_attn.key.weight" },
		{ "dec.blocks.2.cross_attn.v.weight", "decoder.blocks.2.cross_attn.value.weight" },
		{ "dec.blocks.2.cross_attn.out.bias", "decoder.blocks.2.cross_attn.out.bias" },
		{ "dec.blocks.2.norm_ffn.bias", "decoder.blocks.2.mlp_ln.bias" },
		{ "dec.blocks.2.ffn.fc1.bias", "decoder.blocks.2.mlp.0.bias" },
		{ "dec.blocks.2.ffn.fc2.weight", "decoder.blocks.2.mlp.2.weight" },
	};
	for( const Alias& alias : aliases )
		if( canonicalTensorName( alias.source ) != alias.expected )
			return false;

	// Existing Whisper GGUF names and non-model frontend tensors remain unchanged.
	return canonicalTensorName( "encoder.blocks.0.attn.query.weight" ) == "encoder.blocks.0.attn.query.weight" &&
		canonicalTensorName( "frontend.mel_filterbank" ) == "frontend.mel_filterbank" &&
		canonicalTensorName( "enc.blocks.bad.attn.q.weight" ) == "enc.blocks.bad.attn.q.weight";
}


static bool testTranscribeCppGgufDefaultTimestampLimit()
{
	using Whisper::GgufCompat::defaultMaxInitialTimestampIndex;
	return defaultMaxInitialTimestampIndex( true ) == 50 &&
		defaultMaxInitialTimestampIndex( false ) == 100;
}

static bool testTranscribeCppGgufTokenSuppressions()
{
	using Whisper::GgufCompat::applyTokenSuppressions;
	constexpr size_t vocabSize = 51866;
	const std::vector<int> all{ 50360 };
	const std::vector<int> first{ 220, 50257 };
	auto makeScores = []
	{
		std::vector<std::pair<double, int>> scores( vocabSize );
		for( size_t i = 0; i < scores.size(); i++ )
			scores[ i ] = { 0.5, (int)i };
		return scores;
	};

	auto initial = makeScores();
	applyTokenSuppressions( initial, all, first, true );
	if( std::isfinite( initial[ 220 ].first ) || std::isfinite( initial[ 50257 ].first ) ||
		std::isfinite( initial[ 50360 ].first ) || initial[ 1000 ].first != 0.5 )
		return false;

	auto later = makeScores();
	applyTokenSuppressions( later, all, first, false );
	return later[ 220 ].first == 0.5 && later[ 50257 ].first == 0.5 &&
		later[ 1000 ].first == 0.5 && !std::isfinite( later[ 50360 ].first );
}

static bool testCheckedTensorSizes()
{
	using WhisperDesktop::ModelLoading::checkedTensorByteCount;
	using WhisperDesktop::ModelLoading::checkedTensorElementCount;
	size_t elements = 0, bytes = 0;
	if( !checkedTensorElementCount( std::array<int, 4>{ 4, 2, 1, 1 }, elements ) || elements != 8 )
		return false;
	if( !checkedTensorByteCount( elements, 1, 4, bytes ) || bytes != 32 )
		return false;
	if( checkedTensorElementCount( std::array<int, 4>{ 1 << 30, 1 << 30, 1 << 30, 1 }, elements ) )
		return false;
	if( !checkedTensorElementCount( std::array<int, 4>{ 32, 2, 1, 1 }, elements ) || elements != 64 )
		return false;
	if( !checkedTensorByteCount( elements, 32, 22, bytes ) || bytes != 44 )
		return false;
	if( checkedTensorByteCount( 65, 32, 22, bytes ) )
		return false;
	if( checkedTensorByteCount( std::numeric_limits<size_t>::max(), 1, 2, bytes ) )
		return false;
	return true;
}


static bool testUncertainIntervals()
{
	using namespace Whisper::UncertainIntervals;
	std::vector<Interval> intervals;
	record( intervals, 100, 200 );
	record( intervals, 200, 300 ); // adjacent skips merge
	record( intervals, 250, 400 ); // overlapping retry windows merge
	record( intervals, 500, 600 ); // real gap remains separate
	record( intervals, 700, 700 ); // empty interval is ignored
	if( intervals.size() != 2 )
		return false;
	return intervals[ 0 ].beginTicks == 100 && intervals[ 0 ].endTicks == 400 &&
		intervals[ 1 ].beginTicks == 500 && intervals[ 1 ].endTicks == 600;
}

static bool testAudioWindowEvidence()
{
	using Whisper::AudioWindowEvidence::measure;
	using Whisper::AudioWindowEvidence::range;
	std::vector<float> silent( 30 * Whisper::AudioWindowEvidence::sampleRate, 0.0f );
	const auto fullWindow = range( 0, 3000, silent.size() );
	if( !fullWindow.valid || fullWindow.sampleStart != 0 ||
		fullWindow.sampleCount != 30 * Whisper::AudioWindowEvidence::sampleRate ||
		fullWindow.advanceCentiseconds != 3000 )
		return false;

	const auto finalWindow = range( 2500, 3000, silent.size() );
	if( !finalWindow.valid || finalWindow.sampleStart != 25 * Whisper::AudioWindowEvidence::sampleRate ||
		finalWindow.sampleCount != 5 * Whisper::AudioWindowEvidence::sampleRate ||
		finalWindow.advanceCentiseconds != 500 )
		return false;

	// A truncated or inconsistent PCM buffer must never be treated as silence.
	if( range( 0, 3000, 20 * Whisper::AudioWindowEvidence::sampleRate ).valid ||
		range( -1, 100, silent.size() ).valid || range( 3000, 3000, silent.size() ).valid )
		return false;

	const auto zero = measure( silent.data(), silent.size() );
	if( !zero.valid || !zero.nearDigitalSilence() || zero.peak != 0.0f || zero.rms != 0.0 )
		return false;

	// Streaming mode measures the same PCM in independent 10 ms blocks without
	// allocating or joining a second copy of the complete recording.
	Whisper::AudioWindowEvidence::WindowAccumulator streamed;
	for( size_t offset = 0; offset < silent.size(); offset += 160 )
		streamed.add( silent.data() + offset, std::min<size_t>( 160, silent.size() - offset ) );
	const auto streamedStats = streamed.finish();
	if( !streamedStats.valid || !streamedStats.nearDigitalSilence() ||
		streamedStats.samples != zero.samples || streamedStats.peak != zero.peak ||
		std::fabs( streamedStats.rms - zero.rms ) > 1e-12 )
		return false;

	// A non-finite sample inside any streamed block invalidates the complete window.
	Whisper::AudioWindowEvidence::WindowAccumulator invalidStream;
	invalidStream.add( silent.data(), 160 );
	const float invalidSample = std::numeric_limits<float>::quiet_NaN();
	invalidStream.add( &invalidSample, 1 );
	if( invalidStream.finish().valid )
		return false;

	// Tiny dither remains below the deliberately strict digital-silence threshold;
	silent[ 1000 ] = 5.0e-8f;
	if( !measure( silent.data(), silent.size() ).nearDigitalSilence() )
		return false;

	// Even very quiet but non-zero input is preserved for normal decoding.
	silent[ 1000 ] = 1.0e-6f;
	if( measure( silent.data(), silent.size() ).nearDigitalSilence() )
		return false;
	std::fill( silent.begin(), silent.end(), 1.0e-5f );
	if( measure( silent.data(), silent.size() ).nearDigitalSilence() )
		return false;

	const float invalid[] = { 0.0f, std::numeric_limits<float>::quiet_NaN() };
	return !measure( invalid, 2 ).valid && !measure( nullptr, 0 ).valid;
}

static bool testTranscriptSegmentSerializer()
{
	using namespace WhisperDesktop::TranscriptSerializer;
	const std::string bom( "\xEF\xBB\xBF", 3 );
	const std::vector<CueView> cues{
		{ 15'000'000ull, 32'500'000ull, u8"  VPN سلام  " },
		{ 3'600'000'000'000ull + 12'345'678ull,
			3'600'000'000'000ull + 25'678'901ull, u8"\tسلام، فعال است" }
	};

	auto serialize = [&]( Format format, std::string& output ) -> bool
	{
		output.clear();
		return write( cues.data(), cues.size(), format,
			[&]( std::string_view bytes )
			{
				output.append( bytes.data(), bytes.size() );
				return true;
			} );
	};

	std::string output;
	if( !serialize( Format::Text, output ) ||
		output != bom + u8"VPN سلام  \r\nسلام، فعال است\r\n" )
		return false;

	if( !serialize( Format::TextTimestamps, output ) ||
		output != bom +
			"[00:00:01.500 --> 00:00:03.250]  " + u8"VPN سلام  \r\n" +
			"[100:00:01.234 --> 100:00:02.567]  " + u8"سلام، فعال است\r\n" )
		return false;

	if( !serialize( Format::SubRip, output ) ||
		output != bom +
			"1\r\n00:00:01,500 --> 00:00:03,250\r\n" + u8"VPN سلام  \r\n\r\n" +
			"2\r\n100:00:01,234 --> 100:00:02,567\r\n" + u8"سلام، فعال است\r\n\r\n" )
		return false;

	if( !serialize( Format::WebVtt, output ) ||
		output != bom + "WEBVTT\r\n\r\n" +
			"00:00:01.500 --> 00:00:03.250\r\n" + u8"VPN سلام  \r\n\r\n" +
			"100:00:01.234 --> 100:00:02.567\r\n" + u8"سلام، فعال است\r\n\r\n" )
		return false;

	output.clear();
	if( !write( nullptr, 0, Format::SubRip,
		[&]( std::string_view bytes ) { output.append( bytes ); return true; } ) || output != bom )
		return false;
	output.clear();
	if( !write( nullptr, 0, Format::WebVtt,
		[&]( std::string_view bytes ) { output.append( bytes ); return true; } ) ||
		output != bom + "WEBVTT\r\n\r\n" )
		return false;

	std::size_t sinkCalls = 0;
	if( write( cues.data(), cues.size(), Format::Text,
		[&]( std::string_view ) { return ++sinkCalls == 1; } ) || sinkCalls != 2 )
		return false;

	sinkCalls = 0;
	if( write( nullptr, 1, Format::Text,
		[&]( std::string_view ) { ++sinkCalls; return true; } ) || sinkCalls != 0 )
		return false;
	if( write( nullptr, 0, static_cast<Format>( 0xFF ),
		[&]( std::string_view ) { ++sinkCalls; return true; } ) || sinkCalls != 0 )
		return false;
	return true;
}

static bool testTranscriptSerializerTimestampBoundaries()
{
	using namespace WhisperDesktop::TranscriptSerializer;
	const CueView cues[] = {
		{ 0, 9'999'999ull, "zero" },
		{ 3'563'999'999'999ull, 3'564'000'000'000ull, "rollover" },
		{ 3'600'000'000'000ull, std::numeric_limits<std::uint64_t>::max(), "maximum" },
	};
	const std::size_t cueCount = sizeof( cues ) / sizeof( cues[0] );
	const std::string bom( "\xEF\xBB\xBF", 3 );
	auto serialize = [&]( Format format, std::string& output ) -> bool
	{
		output.clear();
		return write( cues, cueCount, format,
			[&]( std::string_view bytes )
			{
				output.append( bytes.data(), bytes.size() );
				return true;
			} );
	};

	std::string output;
	if( !serialize( Format::Text, output ) ||
		output != bom + "zero\r\nrollover\r\nmaximum\r\n" )
		return false;

	if( !serialize( Format::TextTimestamps, output ) ||
		output != bom +
			"[00:00:00.000 --> 00:00:00.999]  zero\r\n" +
			"[98:59:59.999 --> 99:00:00.000]  rollover\r\n" +
			"[100:00:00.000 --> 512409557:36:10.955]  maximum\r\n" )
		return false;

	if( !serialize( Format::SubRip, output ) ||
		output != bom +
			"1\r\n00:00:00,000 --> 00:00:00,999\r\nzero\r\n\r\n" +
			"2\r\n98:59:59,999 --> 99:00:00,000\r\nrollover\r\n\r\n" +
			"3\r\n100:00:00,000 --> 512409557:36:10,955\r\nmaximum\r\n\r\n" )
		return false;

	if( !serialize( Format::WebVtt, output ) ||
		output != bom + "WEBVTT\r\n\r\n" +
			"00:00:00.000 --> 00:00:00.999\r\nzero\r\n\r\n" +
			"98:59:59.999 --> 99:00:00.000\r\nrollover\r\n\r\n" +
			"100:00:00.000 --> 512409557:36:10.955\r\nmaximum\r\n\r\n" )
		return false;

	std::size_t sinkCalls = 0;
	std::string stoppedCue;
	const bool completed = write( cues, cueCount, Format::Text,
		[&]( std::string_view bytes )
		{
			++sinkCalls;
			if( sinkCalls == 3 )
				stoppedCue.assign( bytes.data(), bytes.size() );
			return sinkCalls < 3;
		} );
	return !completed && sinkCalls == 3 && stoppedCue == "rollover\r\n";
}

static bool testWhisperSegmentStreamingAdapter()
{
	using namespace WhisperDesktop::TranscriptSerializer;
	struct Time
	{
		std::uint64_t ticks;
	};
	struct Interval
	{
		Time begin;
		Time end;
	};
	struct WhisperSegment
	{
		const char* text;
		Interval time;
	};

	const WhisperSegment segments[] = {
		{ u8"  VPN سلام  ", { { 15'000'000ull }, { 32'500'000ull } } },
		{ u8"\tسلام، فعال است", {
			{ 3'600'000'000'000ull + 12'345'678ull },
			{ 3'600'000'000'000ull + 25'678'901ull } } },
		{ nullptr, { { 45'000'000ull }, { 50'000'000ull } } },
	};
	const CueView reference[] = {
		{ 15'000'000ull, 32'500'000ull, u8"  VPN سلام  " },
		{ 3'600'000'000'000ull + 12'345'678ull,
			3'600'000'000'000ull + 25'678'901ull, u8"\tسلام، فعال است" },
		{ 45'000'000ull, 50'000'000ull, "" },
	};
	const Format formats[] = {
		Format::Text, Format::TextTimestamps, Format::SubRip, Format::WebVtt
	};
	const std::size_t segmentCount = sizeof( segments ) / sizeof( segments[0] );
	for( const Format format : formats )
	{
		std::string streamed, expected;
		const bool streamedOk = writeSegments( segments, segmentCount, format,
			[&]( std::string_view bytes ) { streamed.append( bytes ); return true; } );
		const bool expectedOk = write( reference, std::size( reference ), format,
			[&]( std::string_view bytes ) { expected.append( bytes ); return true; } );
		if( !streamedOk || !expectedOk || streamed != expected )
			return false;
	}

	const std::string bom( "\xEF\xBB\xBF", 3 );
	std::string empty;
	if( !writeSegments( static_cast<const WhisperSegment*>( nullptr ), 0, Format::SubRip,
		[&]( std::string_view bytes ) { empty.append( bytes ); return true; } ) ||
		empty != bom )
		return false;

	std::size_t sinkCalls = 0;
	if( writeSegments( static_cast<const WhisperSegment*>( nullptr ), 1, Format::Text,
		[&]( std::string_view ) { ++sinkCalls; return true; } ) || sinkCalls != 0 )
		return false;

	// A sink failure while writing the BOM must prevent all cue access.
	sinkCalls = 0;
	if( writeSegments( segments, segmentCount, Format::WebVtt,
		[&]( std::string_view ) { ++sinkCalls; return false; } ) || sinkCalls != 1 )
		return false;

	// A later cue write failure must stop the range immediately.
	sinkCalls = 0;
	if( writeSegments( segments, segmentCount, Format::Text,
		[&]( std::string_view ) { return ++sinkCalls < 3; } ) || sinkCalls != 3 )
		return false;
	return true;
}

static bool testTranscriptModelCueSerializerAdapter()
{
	using namespace WhisperDesktop;
	using namespace TranscriptSerializer;
	const std::vector<VulkanCli::Cue> cues{
		{ 15'000'000ull, 32'500'000ull, u8"  VPN سلام  " },
		{ 3'600'000'000'000ull + 12'345'678ull,
			3'600'000'000'000ull + 25'678'901ull, u8"\tسلام، فعال است" }
	};
	std::vector<CueView> referenceViews;
	referenceViews.reserve( cues.size() );
	for( const auto& cue : cues )
		referenceViews.push_back( {
			cue.begin, cue.end, std::string_view( cue.text.data(), cue.text.size() )
		} );

	const Format formats[] = {
		Format::Text, Format::TextTimestamps, Format::SubRip, Format::WebVtt
	};
	for( const Format format : formats )
	{
		std::string modelOutput, referenceOutput;
		const bool modelWritten = writeModel( cues.data(), cues.size(), format,
			[&]( std::string_view bytes ) { modelOutput.append( bytes ); return true; } );
		const bool referenceWritten = write( referenceViews.data(), referenceViews.size(), format,
			[&]( std::string_view bytes ) { referenceOutput.append( bytes ); return true; } );
		if( !modelWritten || !referenceWritten || modelOutput != referenceOutput )
			return false;
	}

	const std::string bom( "\xEF\xBB\xBF", 3 );
	std::string emptyOutput;
	if( !writeModel( nullptr, 0, Format::SubRip,
		[&]( std::string_view bytes ) { emptyOutput.append( bytes ); return true; } ) ||
		emptyOutput != bom )
		return false;

	std::size_t sinkCalls = 0;
	if( writeModel( nullptr, 1, Format::Text,
		[&]( std::string_view ) { ++sinkCalls; return true; } ) || sinkCalls != 0 )
		return false;

	// Returning false for the BOM must stop before any header or cue is emitted.
	std::size_t headerFailureCalls = 0;
	if( writeModel( cues.data(), cues.size(), Format::WebVtt,
		[&]( std::string_view ) { ++headerFailureCalls; return false; } ) ||
		headerFailureCalls != 1 )
		return false;

	// A later sink failure must stop immediately without requesting later cues.
	std::size_t cueFailureCalls = 0;
	if( writeModel( cues.data(), cues.size(), Format::Text,
		[&]( std::string_view ) { return ++cueFailureCalls < 3; } ) ||
		cueFailureCalls != 3 )
		return false;

	return cues[ 0 ].begin == 15'000'000ull &&
		cues[ 0 ].end == 32'500'000ull &&
		cues[ 0 ].text == u8"  VPN سلام  " &&
		cues[ 1 ].begin == 3'600'000'000'000ull + 12'345'678ull;
}

static bool testSharedTranscriptCueModel()
{
	using NeutralCue = WhisperDesktop::TranscriptModel::Cue;
	using VulkanCue = WhisperDesktop::VulkanCli::Cue;
	using AuditCue = WhisperDesktop::AudioVerify::Cue;
	static_assert( std::is_same<NeutralCue, VulkanCue>::value,
		"Vulkan parsing must keep using the neutral cue representation" );
	static_assert( std::is_same<NeutralCue, AuditCue>::value,
		"audio verification must consume the neutral cue representation" );

	const NeutralCue source{ 15'000'000ull, 32'500'000ull, u8"سلام VPN" };
	const VulkanCue parsed = source;
	const AuditCue audited = parsed;
	return audited.begin == source.begin &&
		audited.end == source.end &&
		audited.text == source.text;
}

int main()
{
	if( !testTranscriptSegmentSerializer() )
	{
		std::puts( "segment serializer golden-byte regression test failed" );
		return 1;
	}
	if( !testTranscriptSerializerTimestampBoundaries() )
	{
		std::puts( "serializer timestamp-boundary golden-byte test failed" );
		return 1;
	}
	if( !testWhisperSegmentStreamingAdapter() )
	{
		std::puts( "Whisper segment streaming adapter regression test failed" );
		return 1;
	}
	if( !testTranscriptModelCueSerializerAdapter() )
	{
		std::puts( "Vulkan cue serializer-adapter parity test failed" );
		return 1;
	}
	if( !testSharedTranscriptCueModel() )
	{
		std::puts( "shared transcript cue-model regression test failed" );
		return 1;
	}
	if( !testGgufGpt2ByteDecoding() )
	{
		std::puts( "GGUF GPT-2 byte-level tokenizer regression test failed" );
		return 1;
	}
	if( !testCheckedTensorSizes() )
	{
		std::puts( "checked tensor-size regression test failed" );
		return 1;
	}
	if( !testAudioWindowEvidence() )
	{
		std::puts( "conservative PCM window-evidence regression test failed" );
		return 1;
	}
	if( !testUncertainIntervals() )
	{
		std::puts( "uncertain-interval coalescing regression test failed" );
		return 1;
	}
	if( !testTranscribeCppGgufTensorAliases() )
	{
		std::puts( "transcribe.cpp GGUF tensor-alias regression test failed" );
		return 1;
	}
	if( !testTranscribeCppGgufTokenSuppressions() )
	{
		std::puts( "transcribe.cpp GGUF token-suppression regression test failed" );
		return 1;
	}
	if( !testTranscribeCppGgufDefaultTimestampLimit() )
	{
		std::puts( "transcribe.cpp GGUF default timestamp regression test failed" );
		return 1;
	}
	if( AudioVerifyTests::run() != 0 )
	{
		std::puts( "audio-based subtitle verification regression test failed" );
		return 1;
	}
	using namespace WhisperDesktop;
	CHECK_TRUE( classifyTranscriptionOutcome( true, false ) == TranscriptionOutcome::Completed );
	CHECK_TRUE( classifyTranscriptionOutcome( true, true ) == TranscriptionOutcome::Stopped );
	CHECK_TRUE( classifyTranscriptionOutcome( false, false ) == TranscriptionOutcome::Failed );
	CHECK_TRUE( shouldPublish( { TranscriptionOutcome::Completed, 1 } ) );
	CHECK_TRUE( !shouldPublish( { TranscriptionOutcome::Completed, 0 } ) );
	CHECK_TRUE( !shouldPublish( { TranscriptionOutcome::Stopped, 12 } ) );
	CHECK_TRUE( !shouldPublish( { TranscriptionOutcome::Failed, 12 } ) );

	constexpr size_t s = VadPlan::sampleRate;
	constexpr uint64_t sec = 10'000'000;

	// A short pause is kept, a long one is cut
	auto plan = VadPlan::makePlan( std::vector<Region>{ { 5 * s, 6 * s }, { 7 * s, 8 * s }, { 30 * s, 31 * s } }, 60 * s );
	CHECK_TRUE( plan.size() == 2 );
	CHECK_TRUE( plan[ 0 ].source == 5 * s - VadPlan::pad && plan[ 0 ].length == 3 * s + 2 * VadPlan::pad );
	CHECK_TRUE( VadPlan::worthUsing( plan, 60 * s ) );
	CHECK_TRUE( VadPlan::toSourceTicks( plan, 0, false ) == 46 * sec / 10 );
	const uint64_t second = plan[ 1 ].packed * 625;
	CHECK_TRUE( VadPlan::toSourceTicks( plan, second, false ) == 296 * sec / 10 );
	CHECK_TRUE( VadPlan::toSourceTicks( plan, second, true ) == 84 * sec / 10 );
	// Mostly speech: not worth cutting
	CHECK_TRUE( !VadPlan::worthUsing( VadPlan::makePlan( std::vector<Region>{ { 0, 59 * s } }, 60 * s ), 60 * s ) );
	CHECK_TRUE( VadPlan::makePlan( std::vector<Region>{}, 60 * s ).empty() );

	// Random inputs: every detected sample survives, and the time map is monotonic
	std::mt19937 rng( 1 );
	for( int iter = 0; iter < 2000; iter++ )
	{
		std::vector<Region> regions;
		size_t pos = 0;
		const size_t total = 120 * s;
		while( true )
		{
			const size_t a = pos + rng() % ( 6 * s ), b = a + 1 + rng() % ( 4 * s );
			if( b > total ) break;
			regions.push_back( { a, b } );
			pos = b;
		}
		const auto p = VadPlan::makePlan( regions, total );
		for( const Region& r : regions )
		{
			bool covered = false;
			for( const auto& c : p )
				covered |= r.startSample >= c.source && r.endSample <= c.source + c.length;
			CHECK_TRUE( covered );
		}
		uint64_t previous = 0;
		for( uint64_t t = 0; t <= VadPlan::packedLength( p ) * 625; t += sec / 7 )
		{
			const uint64_t m = VadPlan::toSourceTicks( p, t, false );
			CHECK_TRUE( m >= previous && m <= total * 625 );
			previous = m;
		}
	}

	using namespace Whisper::Fallback;
	std::vector<int> loop( 100, 7 ), varied;
	for( int i = 0; i < 100; i++ ) varied.push_back( i );
	CHECK_TRUE( isBadDecode( loop, -0.1 ) );
	CHECK_TRUE( !isBadDecode( varied, -0.1 ) );
	CHECK_TRUE( isBadDecode( varied, -1.5 ) );
	CHECK_TRUE( !isBadDecode( std::vector<int>{}, -9 ) );
	const std::vector<std::pair<double, int>> probs{ { 0.7, 1 }, { 0.3, 2 }, { -1e30, 3 }, { 0.5, 4 } };
	const auto not4 = []( int id ) { return id != 4; };
	CHECK_TRUE( sampleWithTemperature( probs, 1.0f, 0.0, not4 ) == 1 );
	CHECK_TRUE( sampleWithTemperature( probs, 1.0f, 0.999999, not4 ) == 2 );
	CHECK_TRUE( sampleWithTemperature( probs, 0.2f, 0.9, not4 ) == 1 );

	// A CJK character split between two tokens: the first token starts it, the continuation belongs to it
	{
		using namespace WhisperDesktop::Dtw;
		CHECK_TRUE( startsWithCjkCodePoint( "\xE4\xB8" ) );
		CHECK_TRUE( startsWithCjkCodePoint( "\xE9" ) );
		CHECK_TRUE( startsWithCjkCodePoint( "\xF0\xA0" ) );
		CHECK_TRUE( startsWithCjkCodePoint( "\xE2\xBA" ) );
		CHECK_TRUE( !startsWithCjkCodePoint( "\xF0\x9F" ) ); // split emoji, not CJK
		CHECK_TRUE( !startsWithCjkCodePoint( "\xED\xA0" ) ); // UTF-8 surrogate prefix
		CHECK_TRUE( startsWithCjkCodePoint( "\xE6\x96\x87" ) );
		CHECK_TRUE( !startsWithCjkCodePoint( "\xAD" ) );
		CHECK_TRUE( !startsWithCjkCodePoint( "\xE2\x80" ) );
		CHECK_TRUE( !startsWithCjkCodePoint( "\xC3" ) );
		CHECK_TRUE( !startsWithCjkCodePoint( " hello" ) );
		CHECK_TRUE( !startsWithCjkCodePoint( "" ) );
		CHECK_TRUE( !startsWithCjkCodePoint( nullptr ) );
	}

	// Numbered output names preserve folders and extensions, including hidden files.
	{
		using WhisperDesktop::withNumberedSuffix;
		CHECK_TRUE( withNumberedSuffix( L"C:\\Audio\\movie.srt", 1 ) == L"C:\\Audio\\movie (1).srt" );
		CHECK_TRUE( withNumberedSuffix( L"C:\\Audio\\movie.part.srt", 2 ) == L"C:\\Audio\\movie.part (2).srt" );
		CHECK_TRUE( withNumberedSuffix( L"C:\\Audio\\recording", 3 ) == L"C:\\Audio\\recording (3)" );
		CHECK_TRUE( withNumberedSuffix( L"C:\\Audio\\.hidden", 1 ) == L"C:\\Audio\\.hidden (1)" );
	}

	// The Vulkan engine: command line, parsing of the output, mapping of the times
	{
		using namespace WhisperDesktop::VulkanCli;
		CHECK_TRUE( shouldUse( true, true, minimumTicks ) );
		CHECK_TRUE( !shouldUse( true, true, minimumTicks - 1 ) );
		CHECK_TRUE( !shouldUse( false, true, minimumTicks * 10 ) );
		CHECK_TRUE( !shouldUse( true, false, minimumTicks * 10 ) );

		CHECK_TRUE( languageCode( 0 ) == "auto" );
		CHECK_TRUE( languageCode( UINT32_MAX ) == "auto" );
		CHECK_TRUE( languageCode( (uint32_t)'e' | ( (uint32_t)'n' << 8 ) ) == "en" );
		CHECK_TRUE( languageCode( (uint32_t)'a' | ( (uint32_t)'u' << 8 ) | ( (uint32_t)'t' << 16 ) | ( (uint32_t)'o' << 24 ) ) == "auto" );

		CHECK_TRUE( quoteArgument( L"C:\\My Dir\\x.bin" ) == L"\"C:\\My Dir\\x.bin\"" );
		CHECK_TRUE( quoteArgument( L"C:\\dir\\" ) == L"\"C:\\dir\\\\\"" );
		CHECK_TRUE( quoteArgument( L"a\"b" ) == L"\"a\\\"b\"" );
		Options o;
		o.executable = L"C:\\app\\vulkan\\whisper-cli.exe";
		o.model = L"D:\\models\\m.bin";
		o.input = L"C:\\t\\in.wav";
		o.outputPrefix = L"C:\\t\\out";
		o.language = "de";
		o.translate = true;
		o.wordLevel = true;
		o.device = 1;
		o.threads = 6;
		const std::wstring cmd = buildCommandLine( o );
		CHECK_TRUE( cmd.find( L"-m \"D:\\models\\m.bin\"" ) != std::wstring::npos );
		CHECK_TRUE( cmd.find( L"-of \"C:\\t\\out\" -osrt -pp" ) != std::wstring::npos );
		CHECK_TRUE( cmd.find( L" -l de" ) != std::wstring::npos && cmd.find( L" -tr" ) != std::wstring::npos );
		CHECK_TRUE( cmd.find( L" -ml 1 -sow" ) != std::wstring::npos && cmd.find( L" -t 6" ) != std::wstring::npos && cmd.find( L" -dev 1" ) != std::wstring::npos );
		Options plain;
		plain.executable = L"w.exe"; plain.model = L"m"; plain.input = L"i"; plain.outputPrefix = L"o";
		const std::wstring cmd2 = buildCommandLine( plain );
		CHECK_TRUE( cmd2.find( L"-tr" ) == std::wstring::npos && cmd2.find( L"-dev" ) == std::wstring::npos && cmd2.find( L"-ml" ) == std::wstring::npos );

		int percent = 0;
		CHECK_TRUE( parseProgress( "whisper_print_progress_callback: progress =  42%", percent ) && percent == 42 );
		CHECK_TRUE( parseProgress( "whisper_print_progress_callback: progress = 100%", percent ) && percent == 100 );
		CHECK_TRUE( !parseProgress( "progress = abc%", percent ) );
		CHECK_TRUE( !parseProgress( "nothing here", percent ) );

		Device d;
		CHECK_TRUE( parseDevice( "ggml_vulkan: 0 = NVIDIA GeForce RTX 3050 Ti Laptop GPU (NVIDIA) | uma: 0 | fp16: 1 | warp size: 32", d ) );
		CHECK_TRUE( d.index == 0 && !d.unified && d.name == "NVIDIA GeForce RTX 3050 Ti Laptop GPU (NVIDIA)" );
		CHECK_TRUE( parseDevice( "ggml_vulkan: 1 = Intel(R) Iris(R) Xe Graphics (Intel) | uma: 1 | fp16: 1", d ) );
		CHECK_TRUE( d.index == 1 && d.unified );
		CHECK_TRUE( !parseDevice( "ggml_vulkan: Found 2 Vulkan devices:", d ) );
		int count = 0;
		CHECK_TRUE( parseDeviceCount( "ggml_vulkan: Found 2 Vulkan devices:", count ) && count == 2 );
		const std::vector<Device> igpuFirst{ { 0, "Intel", true }, { 1, "NVIDIA", false } };
		const std::vector<Device> dgpuFirst{ { 0, "NVIDIA", false }, { 1, "Intel", true } };
		const std::vector<Device> onlyIgpu{ { 0, "Intel", true } };
		CHECK_TRUE( betterDevice( igpuFirst, 0 ) == 1 );
		CHECK_TRUE( betterDevice( dgpuFirst, 0 ) == -1 );
		CHECK_TRUE( betterDevice( onlyIgpu, 0 ) == -1 );
		CHECK_TRUE( betterDevice( igpuFirst, 1 ) == -1 );

		const std::string srt = "\xEF\xBB\xBF" "1\r\n00:00:01,500 --> 00:00:03,250\r\n Hello there\r\n\r\n"
			"2\r\n01:02:03,004 --> 01:02:05,000\r\nline one\r\nline two\r\n\r\n3\r\nbroken --> time\r\nignored\r\n";
		const auto cues = parseSrt( srt );
		CHECK_TRUE( cues.size() == 2 );
		if( cues.size() == 2 )
		{
			CHECK_TRUE( cues[ 0 ].begin == 15'000'000ull && cues[ 0 ].end == 32'500'000ull && cues[ 0 ].text == "Hello there" );
			CHECK_TRUE( cues[ 1 ].begin == ( 3723ull * 1000 + 4 ) * 10'000 && cues[ 1 ].text == "line one line two" );
		}
		CHECK_TRUE( parseSrt( "" ).empty() );

		// Cues of a packed recording go back to the original timeline
		const auto plan = VadPlan::makePlan( std::vector<Region>{ { 5 * s, 6 * s }, { 30 * s, 31 * s } }, 60 * s );
		std::vector<Cue> packedCues( 2 );
		packedCues[ 0 ].begin = 0; packedCues[ 0 ].end = 2 * sec;
		packedCues[ 1 ].begin = plan[ 1 ].packed * 625; packedCues[ 1 ].end = plan[ 1 ].packed * 625 + 3 * sec;
		remapCues( packedCues, plan, 60 * sec );
		CHECK_TRUE( packedCues[ 0 ].begin == 46 * sec / 10 && packedCues[ 0 ].end == 64 * sec / 10 );
		CHECK_TRUE( packedCues[ 1 ].begin == 296 * sec / 10 && packedCues[ 1 ].end == 314 * sec / 10 );
		std::vector<Cue> late( 1 );
		late[ 0 ].begin = 1000 * sec; late[ 0 ].end = 1001 * sec;
		remapCues( late, plan, 60 * sec );
		CHECK_TRUE( late[ 0 ].end <= 60 * sec && late[ 0 ].begin <= late[ 0 ].end );

		const auto header = wavHeader( 32000 );
		CHECK_TRUE( header.size() == 44 && header[ 0 ] == 'R' && header[ 8 ] == 'W' && header[ 20 ] == 1 && header[ 22 ] == 1 );
		CHECK_TRUE( header[ 24 ] == 0x80 && header[ 25 ] == 0x3E && header[ 40 ] == 0x00 && header[ 41 ] == 0x7D );
		const float samples[] = { 0.0f, 1.0f, -1.0f, 2.5f, -3.0f, std::nanf( "" ), 0.5f };
		int16_t pcm[ 7 ];
		floatToPcm16( samples, 7, pcm );
		CHECK_TRUE( pcm[ 0 ] == 0 && pcm[ 1 ] == 32767 && pcm[ 2 ] == -32767 && pcm[ 3 ] == 32767 && pcm[ 4 ] == -32767 && pcm[ 5 ] == 0 && pcm[ 6 ] == 16384 );
	}

	{
		Whisper::Fallback::History h;
		std::vector<int> phrase = { 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16 };
		CHECK_TRUE( !h.suspect( phrase ) );
		CHECK_TRUE( !h.accept( phrase ) ); // first accepted window has no predecessor
		CHECK_TRUE( !h.suspect( phrase ) );
		CHECK_TRUE( h.accept( phrase ) ); // matching next window is diagnostic, not a retry
		CHECK_TRUE( !h.suspect( phrase ) ); // a genuine refrain remains acceptable
		phrase[6] = 99;
		CHECK_TRUE( !h.suspect( phrase ) );
		CHECK_TRUE( h.accept( phrase ) ); // near-identical cross-window text is also preserved
		CHECK_TRUE( !h.suspect( phrase ) );
		CHECK_TRUE( !h.accept( {} ) ); // an empty window resets the comparison
		CHECK_TRUE( !h.suspect( phrase ) );
		std::vector<int> loop;
		for( int i = 0; i < 4; ++i ) loop.insert( loop.end(), phrase.begin(), phrase.end() );
		CHECK_TRUE( h.suspect( loop ) );
		CHECK_TRUE( !h.suspect( { 1,2,1,2,1,2 } ) );
	}

	{
		using namespace WhisperDesktop::VulkanCli;
		CHECK_TRUE( route( 0x46554747, false ) == Route::Gguf );
		CHECK_TRUE( route( 0x67676d6c, false ) == Route::Classic );
		CHECK_TRUE( route( 0x46554747, true ) == Route::Builtin && route( 0, false ) == Route::Builtin );
		Options o; o.language = "fa"; o.model = L"a b.gguf";
		const std::wstring defaultCommand = batchCommand( o );
		CHECK_TRUE( defaultCommand.find( L"\"a b.gguf\"" ) != std::wstring::npos );
		CHECK_TRUE( defaultCommand.find( L" -q -m " ) != std::wstring::npos );
		CHECK_TRUE( defaultCommand.find( L" --threads " ) == std::wstring::npos );
		CHECK_TRUE( defaultCommand.find( L" --device " ) == std::wstring::npos );
		Options configured = o;
		configured.threads = 8;
		configured.device = 2;
		const std::wstring configuredCommand = batchCommand( configured );
		CHECK_TRUE( configuredCommand.find( L" --threads 8" ) != std::wstring::npos );
		CHECK_TRUE( configuredCommand.find( L" --device 2" ) != std::wstring::npos );
		const char* head = R"({"type":"batch_header","load_ms":12})";
		Batch b;
		CHECK_TRUE( b.parse( head ) && !b.complete() );
		CHECK_TRUE( b.parse( R"({"file":"input.wav","text":"duplicate duplicate","segments":[{"t0_ms":125,"t1_ms":1500,"text":"\u0633\u0644\u0627\u0645"}]})" ) );
		CHECK_TRUE( b.complete() && b.cues.size() == 1 && b.cues[0].text.size() == 8 && b.cues[0].begin == 1250000 && b.cues[0].end == 15000000 );
		for( auto bad : { "{", "{}", R"({"error":"failed"})", R"({"file":"input.wav","segments":[]})", R"({"file":"input.wav","segments":[{"t0_ms":2,"t1_ms":1,"text":"x"}]})" } )
		{
			Batch x; CHECK_TRUE( x.parse( head ) && !x.parse( bad ) && !x.complete() );
		}
		CHECK_TRUE( !b.parse( head ) && !b.complete() );
		std::vector<Cue> v( 2, b.cues[0] );
		CHECK_TRUE( !repeating( v ) );
		v.resize( 6, b.cues[0] ); CHECK_TRUE( repeating( v ) );
	}

	{
		using namespace WhisperDesktop::Refinement;
		CHECK_TRUE( isSpelledAcronym( "VPN" ) );
		CHECK_TRUE( !isSpelledAcronym( "MP3" ) );
		CHECK_TRUE( !isSpelledAcronym( "" ) );
		const std::string repeatedAcronym = u8"وی پی ان فعال وی پی ان";
		const Edits repeatedEdits = suggest( repeatedAcronym, Format::Text );
		const auto repeatedGroups = groupEdits( repeatedAcronym, repeatedEdits );
		CHECK_TRUE( repeatedEdits.size() == 2 );
		CHECK_TRUE( repeatedGroups.size() == 1 );
		if( repeatedGroups.size() == 1 )
		{
			CHECK_TRUE( repeatedGroups[0].source == u8"وی پی ان" );
			CHECK_TRUE( repeatedGroups[0].term == "VPN" );
			CHECK_TRUE( repeatedGroups[0].occurrences.size() == 2 );
		}
		const std::string prefix = "\xef\xbb\xbf" "1\r\n00:00:00,000 --> 00:00:02,000\r\n";
		std::string input = prefix + u8"وی پی ان، فعال است\r\n\r\n";
		auto e = suggest( input, Format::Srt );
		CHECK_TRUE( e.size() == 1 );
		if( !e.empty() )
		{
			CHECK_TRUE( !e[0].observed && !e[0].dictionary );
			input.replace( e[0].begin, e[0].end-e[0].begin, e[0].term );
			CHECK_TRUE( input == prefix + "VPN، فعال است\r\n\r\n" );
		}
		CHECK_TRUE( suggest( u8"وی پی ان دی\nوی، پی ان\nوی پی\nان", Format::Text ).empty() );
		CHECK_TRUE( suggest( u8"ای پی آی API EPI", Format::Text ).empty() );

		e = suggest( u8"[00:00:00.000 --> 00:00:01.000]  وي پي ان و دی ان اس\nVPN", Format::Text );
		CHECK_TRUE( e.size() == 2 && e[0].observed && e[0].term == "VPN" && e[1].term == "DNS" );

		e = suggest( u8"WEBVTT\n\nNOTE metadata\nignored\n\n00:00.000 --> 00:01.000\nبی بی سی\n\n00:01.000 --> 00:02.000\nBBC\n\n", Format::Vtt );
		CHECK_TRUE( e.size() == 1 && e[0].term == "BBC" && e[0].observed );

		e = suggest( u8"ای اس را فعال کن؛ یوزج زیاد شد. فیک، یوآرلز را ببین. تیلش اف را اجرا کن.", Format::Text );
		CHECK_TRUE( e.size() == 4 );
		if( e.size() == 4 )
		{
			CHECK_TRUE( e[0].term == "AES" && e[0].dictionary );
			CHECK_TRUE( e[1].term == "Usage" && e[1].dictionary );
			CHECK_TRUE( e[2].term == "Fake URLs" && e[2].dictionary );
			CHECK_TRUE( e[3].term == "tail -f" && e[3].dictionary );
		}
		CHECK_TRUE( suggest( u8"پریوزشده", Format::Text ).empty() );

		// The editable text remains in logical Unicode order. Direction controls
		// are added only when writing the final file, never around individual English words.
		const std::string rli = "\xE2\x81\xA7";
		const std::string lri = "\xE2\x81\xA6";
		const std::string pdi = "\xE2\x81\xA9";
		const std::string mixedInput = prefix + u8"وی پی ان، فعال است\r\n\r\n";
		auto mixedEdits = suggest( mixedInput, Format::Srt );
		CHECK_TRUE( mixedEdits.size() == 1 );
		std::string mixedOutput = mixedInput;
		if( mixedEdits.size() == 1 )
		{
			mixedOutput.replace( mixedEdits[0].begin, mixedEdits[0].end - mixedEdits[0].begin,
				mixedEdits[0].term );
			mixedOutput = stripBidiIsolates( mixedOutput, Format::Srt );
			CHECK_TRUE( mixedOutput == prefix + "VPN" + u8"، فعال است\r\n\r\n" );
			CHECK_TRUE( suggest( mixedOutput, Format::Srt ).empty() );
		}
		const std::string timingBase = prefix + u8"وی پی ان، فعال است\r\n\r\n";
		const std::string timingTextOnly = prefix + u8"VPN، کاملاً فعال است\r\n\r\n";
		CHECK_TRUE( sameSubtitleTiming( timingBase, timingTextOnly, Format::Srt ) );
		CHECK_TRUE( !sameSubtitleTiming( timingBase,
			std::string( "\xef\xbb\xbf" ) + "1\r\n00:00:00,000 --> 00:00:03,000\r\n" +
			u8"وی پی ان، فعال است\r\n\r\n", Format::Srt ) );
		CHECK_TRUE( !sameSubtitleTiming( timingBase,
			std::string( "\xef\xbb\xbf" ) + "2\r\n00:00:00,000 --> 00:00:02,000\r\n" +
			u8"وی پی ان، فعال است\r\n\r\n", Format::Srt ) );
		const std::string txtTimed = std::string( "[00:00:01.000 --> 00:00:02.000]  " ) + u8"درود\n";
		CHECK_TRUE( sameSubtitleTiming( txtTimed,
			std::string( "[00:00:01.000 --> 00:00:02.000]  " ) + u8"سلام\n", Format::Text ) );
		CHECK_TRUE( !sameSubtitleTiming( txtTimed,
			std::string( "[00:00:02.000 --> 00:00:03.000]  " ) + u8"درود\n", Format::Text ) );
		// Clean up the old faulty output format, preserving ordinary words and timing.
		const std::string legacyBidi = prefix + rli + lri + "VPN" + pdi +
			u8"، فعال است" + pdi + "\r\n\r\n";
		CHECK_TRUE( stripBidiIsolates( legacyBidi, Format::Srt ) ==
			prefix + "VPN" + u8"، فعال است\r\n\r\n" );
		const std::string latinOnly = prefix + "VPN and HTTPS\r\n\r\n";
		CHECK_TRUE( stripBidiIsolates( latinOnly, Format::Srt ) == latinOnly );

		// Saved RTL subtitles carry balanced RTL embeddings on RTL text lines.
		// Timing and cue-number lines remain byte-for-byte unchanged.
		const std::string rlm = "\xE2\x80\x8F";
		const std::string rtlStart = rlm + "\xE2\x80\xAB";
		const std::string rtlEnd = "\xE2\x80\xAC" + rlm;
		const std::string mixedPersianCue = prefix +
			u8"مثلاً یه چیزی مثل Fake URLs و متودز و اند پوینتز بوده.\r\n\r\n";
		const std::string markedPersianCue = addRtlMarks( mixedPersianCue, Format::Srt );
		CHECK_TRUE( markedPersianCue == prefix + rtlStart +
			u8"مثلاً یه چیزی مثل Fake URLs و متودز و اند پوینتز بوده." + rtlEnd + "\r\n\r\n" );
		CHECK_TRUE( stripRtlMarks( markedPersianCue ) == mixedPersianCue );
		CHECK_TRUE( addRtlMarks( markedPersianCue, Format::Srt ) == markedPersianCue );
		CHECK_TRUE( sameSubtitleTiming( mixedPersianCue, markedPersianCue, Format::Srt ) );

		const std::string timedPersianTxt =
			std::string( "[00:00:01.000 --> 00:00:02.000]  " ) + u8"درود Fake URLs\n";
		CHECK_TRUE( addRtlMarks( timedPersianTxt, Format::Text ) ==
			std::string( "[00:00:01.000 --> 00:00:02.000]  " ) + rtlStart + u8"درود Fake URLs" + rtlEnd + "\n" );

		const std::string rtlVtt = u8"WEBVTT\n\n00:00.000 --> 00:01.000\nدرود Fake URLs\n\n";
		CHECK_TRUE( addRtlMarks( rtlVtt, Format::Vtt ) ==
			u8"WEBVTT\n\n00:00.000 --> 00:01.000\n" + rtlStart +
			u8"درود Fake URLs" + rtlEnd + "\n\n" );
		const std::string rtlVttWithCueSettings =
			u8"WEBVTT\n\n00:00.000 --> 00:01.000 align:start\nدرود Fake URLs\n\n";
		CHECK_TRUE( addRtlMarks( rtlVttWithCueSettings, Format::Vtt ) ==
			u8"WEBVTT\n\n00:00.000 --> 00:01.000 align:start\n" + rtlStart +
			u8"درود Fake URLs" + rtlEnd + "\n\n" );
		const std::string twoLines = prefix + u8"API نسخه 2.1 (REST) است.\r\nEnglish only\r\n\r\n";
		const auto wrapped = addRtlMarks( twoLines, Format::Srt );
		CHECK_TRUE( wrapped == prefix + rtlStart + u8"API نسخه 2.1 (REST) است." + rtlEnd + "\r\nEnglish only\r\n\r\n" );
		CHECK_TRUE( sameSubtitleTiming( twoLines, wrapped, Format::Srt ) );
		CHECK_TRUE( addRtlMarks( wrapped, Format::Srt ) == wrapped );
		CHECK_TRUE( stripRtlMarks( wrapped ) == twoLines );
		CHECK_TRUE( addRtlMarks( latinOnly, Format::Srt ) == latinOnly );

		// Audio evidence is only available when the transcript carries cue timing.
		uint64_t cueBegin = 0, cueEnd = 0;
		e = suggest( std::string( "\xEF\xBB\xBF" ) + "1\r\n00:00:01,500 --> 00:00:03,250\r\n" + u8"لطفاً وی پی ان را فعال کنید\r\n\r\n", Format::Srt );
		CHECK_TRUE( e.size() == 1 && cueTimeAt( std::string( "\xEF\xBB\xBF" ) + "1\r\n00:00:01,500 --> 00:00:03,250\r\n" + u8"لطفاً وی پی ان را فعال کنید\r\n\r\n", Format::Srt, e[0].begin, cueBegin, cueEnd ) );
		CHECK_TRUE( cueBegin == 15'000'000ull && cueEnd == 32'500'000ull );
		const std::string timedTxt = std::string( "[00:00:01.000 --> 00:00:02.500]  " ) + u8"وی پی ان را فعال کن\n";
		e = suggest( timedTxt, Format::Text );
		CHECK_TRUE( e.size() == 1 && cueTimeAt( timedTxt, Format::Text, e[0].begin, cueBegin, cueEnd ) );
		CHECK_TRUE( cueBegin == 10'000'000ull && cueEnd == 25'000'000ull );
		const std::string untimed = u8"لطفاً وی پی ان را فعال کنید";
		e = suggest( untimed, Format::Text );
		CHECK_TRUE( e.size() == 1 && !cueTimeAt( untimed, Format::Text, e[0].begin, cueBegin, cueEnd ) );

		// Audio must explicitly contain the curated target plus two matching anchors.
		CHECK_TRUE( audioSupportsCandidate( u8"لطفاً ", u8" را فعال کنید", "VPN", u8"لطفاً VPN را فعال کنید" ) );
		CHECK_TRUE( !audioSupportsCandidate( u8"لطفاً ", u8" را فعال کنید", "VPN", u8"لطفاً DNS را فعال کنید" ) );
		CHECK_TRUE( audioSupportsCandidate( u8"لطفاً ", u8" را اجرا کنید", "Fake URLs", u8"لطفاً Fake URLs را اجرا کنید" ) );
		CHECK_TRUE( !audioSupportsCandidate( "", "", "VPN", "VPN VPN" ) );
		CHECK_TRUE( !audioSupportsCandidate( u8"لطفاً ", u8" را فعال کنید", "VPN", u8"لطفاً VPN را حذف کنید" ) );
		// Duplicate alignments are rejected rather than guessed.
		CHECK_TRUE( !audioSupportsCandidate( u8"لطفاً VPN ", u8" را", "VPN", u8"لطفاً VPN VPN را" ) );

		e = suggest( u8"VPN and وی پی ان", Format::Text );
		CHECK_TRUE( e.size() == 1 && e[0].observed && !e[0].dictionary );
	}

	using WhisperDesktop::TranscribeDeviceProbeState::confirmsVulkanDevice;
	using WhisperDesktop::TranscribeDeviceProbeState::isCurrentGeneration;
	CHECK_TRUE( confirmsVulkanDevice( true, 0, true ) );
	CHECK_TRUE( !confirmsVulkanDevice( false, 0, true ) );
	CHECK_TRUE( !confirmsVulkanDevice( true, 1, true ) );
	CHECK_TRUE( !confirmsVulkanDevice( true, 0, false ) );
	CHECK_TRUE( isCurrentGeneration( 42, 42 ) );
	CHECK_TRUE( !isCurrentGeneration( 42, 43 ) );

	// Synthetic classic GGML header regression: n_fft stores 201 bins, not the 400-sample FFT size.
	struct ClassicMelHeaderFixture { std::uint32_t nMel; std::uint32_t nFft; };
	constexpr ClassicMelHeaderFixture classicFixture{ 80u, Whisper::classicGgmlMelBinCount() };
	CHECK_TRUE( classicFixture.nMel == 80u && classicFixture.nFft == 201u );
	CHECK_TRUE( Whisper::validClassicGgmlMelHeader( classicFixture.nMel, classicFixture.nFft ) );
	CHECK_TRUE( !Whisper::validClassicGgmlMelHeader( 80u, Whisper::FFT_SIZE ) );
	CHECK_TRUE( !Whisper::validClassicGgmlMelHeader( 0u, 201u ) );

	std::printf( failures ? "%d failures\n" : "All portable tests passed\n", failures );
	return failures ? 1 : 0;
}
