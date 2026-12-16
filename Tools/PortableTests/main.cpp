// g++ -std=c++17 -O2 Tools/PortableTests/main.cpp -o portable-tests
#include "../../Examples/WhisperDesktop/VadPlan.h"
#include "../../Whisper/Whisper/DecodeFallback.h"
#include "../../Whisper/Whisper/CheckedTensorSize.h"
#include <cstdio>
#include <random>
#include <array>
#include <limits>

static int failures = 0;
#define CHECK_TRUE( x ) do { if( !( x ) ) { std::printf( "FAIL line %d: %s\n", __LINE__, #x ); failures++; } } while( 0 )

struct Region { size_t startSample, endSample; };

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
	if( !testCheckedTensorSizes() )
	{
		std::puts( "checked tensor-size regression test failed" );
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
