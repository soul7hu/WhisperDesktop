// g++ -std=c++17 -O2 Tools/PortableTests/main.cpp -o portable-tests
#include "../../Examples/WhisperDesktop/VadPlan.h"
#include "../../Whisper/Whisper/DecodeFallback.h"
#include "../../Whisper/Whisper/CheckedTensorSize.h"
#include "../../Whisper/Whisper/TranscribeCppGguf.h"
#include <cstdio>
#include <cmath>
#include <random>
#include <array>
#include <limits>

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
	return !decodeGpt2ByteLevelToken( malformedUtf8, decoded );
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

int main()
{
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
	using namespace WhisperDesktop;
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

	std::printf( failures ? "%d failures\n" : "All portable tests passed\n", failures );
	return failures ? 1 : 0;
}
