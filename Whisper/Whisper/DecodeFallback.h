#pragma once
// Retry rules for a bad decode, following whisper.cpp: greedy first, then higher temperatures.
// Portable C++17, tested by Tools/PortableTests
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>
#include <algorithm>

namespace Whisper { namespace Fallback
{
	constexpr float temperatures[] = { 0.0f, 0.2f, 0.4f, 0.6f, 0.8f, 1.0f };
	constexpr double logprobThreshold = -1.0;
	constexpr double entropyThreshold = 2.4;
	constexpr size_t entropyWindow = 32;

	// Shannon entropy of the last `entropyWindow` token ids; low values mean repetition loops
	inline double entropy( const std::vector<int>& ids )
	{
		const size_t n = std::min( ids.size(), entropyWindow );
		if( 0 == n )
			return 0;
		std::vector<int> tail( ids.end() - n, ids.end() );
		std::sort( tail.begin(), tail.end() );
		double res = 0;
		for( size_t i = 0; i < n; )
		{
			size_t j = i;
			while( j < n && tail[ j ] == tail[ i ] )
				j++;
			const double p = (double)( j - i ) / (double)n;
			res -= p * std::log( p );
			i = j;
		}
		return res;
	}

	inline bool isBadDecode( const std::vector<int>& ids, double averageLogprob )
	{
		if( ids.empty() )
			return false;
		if( averageLogprob < logprobThreshold )
			return true;
		return ids.size() > entropyWindow && entropy( ids ) < entropyThreshold;
	}

	// Draw a token with probability proportional to p^( 1 / temperature ).
	// `unit` is a uniform random number in [ 0, 1 ). Entries with p <= 0 are never chosen. Returns -1 if nothing is usable.
	template<class Usable>
	inline int sampleWithTemperature( const std::vector<std::pair<double, int>>& probs, float temperature, double unit, Usable usable )
	{
		const double power = 1.0 / temperature;
		std::vector<double> weights( probs.size(), 0.0 );
		double total = 0;
		for( size_t i = 0; i < probs.size(); i++ )
		{
			if( probs[ i ].first > 0 && usable( probs[ i ].second ) )
				weights[ i ] = std::pow( probs[ i ].first, power );
			total += weights[ i ];
		}
		if( !( total > 0 ) )
			return -1;
		double remaining = unit * total;
		int last = -1;
		for( size_t i = 0; i < probs.size(); i++ )
		{
			if( weights[ i ] <= 0 )
				continue;
			last = probs[ i ].second;
			remaining -= weights[ i ];
			if( remaining < 0 )
				break;
		}
		return last;
	}
} }
