#pragma once
// Audio-based verification of suspicious subtitles.
//
// Text alone cannot tell a hallucinated loop from a genuine refrain, and it cannot see speech the
// decoder skipped. This header looks at the audio under the subtitles:
//   1. findSuspects(): repeated subtitle cues and repeated cycles only.
//   2. Per suspicious span: re-decode only that span of the audio with a fresh context (through the
//      Decoder callback), at 28 s, 10 s and 5 s clip lengths cut at pauses, and compare:
//        - the re-decoded text with the original text,
//        - the audio of the repeated cues with each other (MFCC + DTW, relative to unrelated cues),
//        - the amount of speech in the span (energy or Silero regions).
//   3. verify() only replaces a repeated span when both acoustic evidence and a clean, confident
//      fresh decode support the correction. Ambiguous cases preserve the complete original span.
//
// Portable C++17, no Windows or Whisper dependencies, tested by Tools/PortableTests.
// All thresholds live in Options. They are NOT calibrated on real recordings: Report::detail()
// prints the measured values so they can be tuned.
#include "TranscriptModel.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
#include <algorithm>
#include <limits>

namespace WhisperDesktop { namespace AudioVerify
{
	using Cue = WhisperDesktop::TranscriptModel::Cue;
	constexpr size_t sampleRate = 16000;
	// 100 ns ticks in one 16 kHz sample is 625
	constexpr uint64_t ticksPerSample = 625;
	constexpr double ticksPerSecond = 1e7;

	inline double seconds( uint64_t ticks ) { return (double)ticks / ticksPerSecond; }
	inline uint64_t toTicks( double s ) { return s <= 0 ? 0 : (uint64_t)( s * ticksPerSecond + 0.5 ); }

	struct Options
	{
		// Text suspicion
		double loopSimilarity = 0.90;
		size_t loopMinRun = 3;
		size_t maxPeriod = 6;
		// Re-decoding
		double padSeconds = 1.0;
		double maxClipSeconds = 28.0;
		size_t maxSpans = 60;
		// Give up on repairing when this share of the recording is suspicious
		double maxSuspectFraction = 0.35;
		// Re-decoded text is trusted only above this mean token probability
		double minMeanProbability = 0.75;
		// A replacement must cover most speech frames when the speech map is reliable
		double minSpeechCoverage = 0.65;
		// Two decodes agree when their normalized texts are this similar
		double agreeSimilarity = 0.80;
		// Audio of two cues, DTW distance relative to the median distance of unrelated cues
		double sameAudioRatio = 0.70;
		double differentAudioRatio = 0.90;
	};

	// ---------------------------------------------------------------- text

	inline std::u32string decodeUtf8( const std::string& s )
	{
		std::u32string r;
		for( size_t i = 0; i < s.size(); )
		{
			const unsigned char c = (unsigned char)s[ i ];
			const size_t len = c < 0x80 ? 1 : ( c >> 5 ) == 6 ? 2 : ( c >> 4 ) == 14 ? 3 : ( c >> 3 ) == 30 ? 4 : 0;
			if( len == 0 || i + len > s.size() ) { i++; continue; }
			char32_t cp = len == 1 ? c : c & ( 0xFF >> ( len + 1 ) );
			bool ok = true;
			for( size_t k = 1; k < len; k++ )
			{
				const unsigned char d = (unsigned char)s[ i + k ];
				if( ( d & 0xC0 ) != 0x80 ) { ok = false; break; }
				cp = ( cp << 6 ) | ( d & 0x3F );
			}
			if( !ok ) { i++; continue; }
			r.push_back( cp );
			i += len;
		}
		return r;
	}

	// Text prepared for comparison: case, punctuation, Arabic/Persian letter variants, diacritics,
	// zero-width joiners and digits are normalized, white space is collapsed.
	inline std::u32string normalize( const std::string& utf8 )
	{
		std::u32string r;
		bool space = true;
		auto put = [ & ]( char32_t c )
		{
			if( c == U' ' ) { if( !space ) r.push_back( c ); space = true; }
			else { r.push_back( c ); space = false; }
		};
		for( char32_t c : decodeUtf8( utf8 ) )
		{
			if( c == 0x200C || c == 0x200D || c == 0x200E || c == 0x200F || c == 0xFEFF || c == 0xA0 ) { put( U' ' ); continue; }
			if( c == 0x064A || c == 0x0649 ) c = 0x06CC;
			else if( c == 0x0643 ) c = 0x06A9;
			if( ( c >= 0x064B && c <= 0x065F ) || c == 0x0670 || c == 0x0640 ) continue;
			if( c >= 0x06F0 && c <= 0x06F9 ) c = U'0' + ( c - 0x06F0 );
			else if( c >= 0x0660 && c <= 0x0669 ) c = U'0' + ( c - 0x0660 );
			if( c < 0x80 )
			{
				if( c >= U'A' && c <= U'Z' ) c = c - U'A' + U'a';
				if( !( ( c >= U'a' && c <= U'z' ) || ( c >= U'0' && c <= U'9' ) ) ) c = U' ';
				put( c );
				continue;
			}
			const bool punct = ( c >= 0xA1 && c <= 0xBF ) || c == 0x060C || c == 0x061B || c == 0x061F || c == 0x066A || c == 0x066B || c == 0x066C ||
				c == 0x06D4 || ( c >= 0x2010 && c <= 0x2027 ) || ( c >= 0x3000 && c <= 0x303F ) || c == 0x00D7 || c == 0x00F7;
			put( punct ? U' ' : c );
		}
		while( !r.empty() && r.back() == U' ' ) r.pop_back();
		return r;
	}

	inline size_t editDistance( const std::u32string& a, const std::u32string& b )
	{
		if( a.empty() ) return b.size();
		if( b.empty() ) return a.size();
		std::vector<size_t> prev( b.size() + 1 ), cur( b.size() + 1 );
		for( size_t j = 0; j <= b.size(); j++ ) prev[ j ] = j;
		for( size_t i = 1; i <= a.size(); i++ )
		{
			cur[ 0 ] = i;
			for( size_t j = 1; j <= b.size(); j++ )
				cur[ j ] = std::min( { prev[ j ] + 1, cur[ j - 1 ] + 1, prev[ j - 1 ] + ( a[ i - 1 ] == b[ j - 1 ] ? 0 : 1 ) } );
			std::swap( prev, cur );
		}
		return prev[ b.size() ];
	}

	// 1 - normalized edit distance. Very long inputs are compared by their first 2500 characters.
	inline double similarity( const std::u32string& a0, const std::u32string& b0 )
	{
		constexpr size_t cap = 2500;
		const std::u32string a = a0.size() > cap ? a0.substr( 0, cap ) : a0;
		const std::u32string b = b0.size() > cap ? b0.substr( 0, cap ) : b0;
		const size_t longest = std::max( a.size(), b.size() );
		if( longest == 0 ) return 1.0;
		if( a == b ) return 1.0;
		if( std::min( a.size(), b.size() ) == 0 ) return 0.0;
		return 1.0 - (double)editDistance( a, b ) / (double)longest;
	}

	inline bool similarAtLeast( const std::u32string& a, const std::u32string& b, double threshold )
	{
		const size_t longest = std::max( a.size(), b.size() ), shortest = std::min( a.size(), b.size() );
		if( longest == 0 ) return true;
		// Cheap rejection: the lengths alone rule it out
		if( (double)shortest / (double)longest < threshold ) return false;
		return similarity( a, b ) >= threshold;
	}

	// The same short unit repeated back to back inside one cue: "ha ha ha ha ha ha", or a Persian word said ten times in a row
	inline bool selfRepeats( const std::u32string& s )
	{
		for( size_t period = 1; period <= 24; period++ )
		{
			const size_t need = std::max<size_t>( 20, period * 4 );
			size_t run = 0;
			for( size_t k = period; k < s.size(); k++ )
			{
				run = s[ k ] == s[ k - period ] ? run + 1 : 0;
				if( run >= need ) return true;
			}
		}
		return false;
	}

	inline size_t letterCount( const std::u32string& s )
	{
		return (size_t)std::count_if( s.begin(), s.end(), []( char32_t c ) { return c != U' '; } );
	}

	// ---------------------------------------------------------------- speech map

	// Which 10 ms frames of the recording contain speech, with an O(1) range query
	struct SpeechMap
	{
		static constexpr size_t hop = 160;
		std::vector<uint8_t> speech;
		std::vector<uint32_t> prefix;
		std::vector<float> db;
		// False when the recording is too flat to tell speech from background, then no claim is made
		bool reliable = false;
		size_t frames() const { return speech.size(); }
		double totalSeconds() const { return (double)speech.size() * hop / sampleRate; }

		void finish()
		{
			prefix.assign( speech.size() + 1, 0 );
			for( size_t i = 0; i < speech.size(); i++ ) prefix[ i + 1 ] = prefix[ i ] + ( speech[ i ] ? 1 : 0 );
		}
		size_t frameAt( double sec ) const
		{
			if( sec <= 0 ) return 0;
			return std::min( speech.size(), (size_t)( sec * sampleRate / hop ) );
		}
		double speechSeconds( double a, double b ) const
		{
			if( speech.empty() || b <= a ) return 0;
			const size_t fa = frameAt( a ), fb = frameAt( b );
			return fb <= fa ? 0.0 : (double)( prefix[ fb ] - prefix[ fa ] ) * hop / sampleRate;
		}
		double fraction( double a, double b ) const
		{
			return b <= a ? 0.0 : speechSeconds( a, b ) / ( b - a );
		}
	};

	namespace detail
	{
		// Close short gaps, drop short islands
		inline void smooth( std::vector<uint8_t>& m, size_t closeGap, size_t minIsland )
		{
			const size_t n = m.size();
			for( size_t i = 0; i < n; )
			{
				if( m[ i ] ) { i++; continue; }
				size_t j = i;
				while( j < n && !m[ j ] ) j++;
				if( i > 0 && j < n && j - i < closeGap ) std::fill( m.begin() + i, m.begin() + j, (uint8_t)1 );
				i = j;
			}
			for( size_t i = 0; i < n; )
			{
				if( !m[ i ] ) { i++; continue; }
				size_t j = i;
				while( j < n && m[ j ] ) j++;
				if( j - i < minIsland ) std::fill( m.begin() + i, m.begin() + j, (uint8_t)0 );
				i = j;
			}
		}
	}

	// Energy based map: the floor and the ceiling are percentiles of this recording, so the
	// threshold adapts to the level and the noise. It cannot tell speech from music or noise.
	inline SpeechMap analyseEnergy( const float* pcm, size_t samples )
	{
		SpeechMap map;
		const size_t n = samples / SpeechMap::hop;
		map.speech.assign( n, 0 );
		map.db.resize( n );
		for( size_t f = 0; f < n; f++ )
		{
			double sum = 0;
			for( size_t i = 0; i < SpeechMap::hop; i++ )
			{
				const double v = pcm[ f * SpeechMap::hop + i ];
				sum += v * v;
			}
			map.db[ f ] = (float)( 10.0 * std::log10( sum / SpeechMap::hop + 1e-10 ) );
		}
		if( n >= 200 )
		{
			std::vector<float> sorted( map.db );
			const size_t lo = n / 10, hi = n * 95 / 100;
			std::nth_element( sorted.begin(), sorted.begin() + lo, sorted.end() );
			const float floorDb = sorted[ lo ];
			std::nth_element( sorted.begin(), sorted.begin() + hi, sorted.end() );
			const float ceilDb = sorted[ hi ];
			const float range = ceilDb - floorDb;
			map.reliable = range >= 15.0f;
			const float threshold = floorDb + 0.30f * range;
			for( size_t f = 0; f < n; f++ ) map.speech[ f ] = map.db[ f ] > threshold ? 1 : 0;
			detail::smooth( map.speech, 20, 8 );
		}
		map.finish();
		return map;
	}

	// A detector's regions (for example Silero), each { startSample, endSample }
	template<class Region>
	inline SpeechMap fromRegions( const std::vector<Region>& regions, size_t samples )
	{
		SpeechMap map;
		map.speech.assign( samples / SpeechMap::hop, 0 );
		for( const Region& r : regions )
		{
			const size_t a = r.startSample / SpeechMap::hop, b = std::min( map.speech.size(), ( r.endSample + SpeechMap::hop - 1 ) / SpeechMap::hop );
			for( size_t i = a; i < b; i++ ) map.speech[ i ] = 1;
		}
		map.reliable = map.speech.size() >= 200;
		map.finish();
		return map;
	}

	// Speech if either map says so, so that a cue is called silent only when both detectors agree.
	// The loudness (`db`) of the first map is kept for choosing cut points.
	inline SpeechMap unionOf( const SpeechMap& a, const SpeechMap& b )
	{
		SpeechMap r;
		r.db = a.db;
		r.speech.assign( std::max( a.speech.size(), b.speech.size() ), 0 );
		for( size_t i = 0; i < r.speech.size(); i++ )
			r.speech[ i ] = ( i < a.speech.size() && a.speech[ i ] ) || ( i < b.speech.size() && b.speech[ i ] ) ? 1 : 0;
		r.reliable = a.reliable || b.reliable;
		r.finish();
		return r;
	}

	// ---------------------------------------------------------------- acoustic comparison

	struct Features
	{
		static constexpr size_t dims = 12;
		std::vector<float> data;
		size_t count() const { return data.size() / dims; }
	};

	namespace detail
	{
		struct Fft
		{
			static constexpr size_t N = 512, bands = 24;
			std::array<float, N / 2> cs{}, sn{};
			std::array<uint16_t, N> rev{};
			std::array<std::array<float, N / 2 + 1>, bands> mel{};
			std::array<std::array<float, bands>, Features::dims> dct{};
			std::array<float, 400> window{};
			Fft()
			{
				const double pi = 3.14159265358979323846;
				for( size_t i = 0; i < N / 2; i++ ) { cs[ i ] = (float)std::cos( 2 * pi * i / N ); sn[ i ] = (float)-std::sin( 2 * pi * i / N ); }
				for( size_t i = 0; i < N; i++ )
				{
					size_t r = 0;
					for( size_t b = 0; b < 9; b++ ) if( i & ( (size_t)1 << b ) ) r |= (size_t)1 << ( 8 - b );
					rev[ i ] = (uint16_t)r;
				}
				for( size_t i = 0; i < window.size(); i++ ) window[ i ] = (float)( 0.54 - 0.46 * std::cos( 2 * pi * i / ( window.size() - 1 ) ) );
				auto hz2mel = []( double f ) { return 2595.0 * std::log10( 1.0 + f / 700.0 ); };
				auto mel2hz = []( double m ) { return 700.0 * ( std::pow( 10.0, m / 2595.0 ) - 1.0 ); };
				const double lo = hz2mel( 80 ), hi = hz2mel( 7600 );
				std::array<double, bands + 2> edges{};
				for( size_t i = 0; i < edges.size(); i++ ) edges[ i ] = mel2hz( lo + ( hi - lo ) * i / ( bands + 1 ) );
				for( size_t b = 0; b < bands; b++ )
					for( size_t k = 0; k <= N / 2; k++ )
					{
						const double f = (double)k * sampleRate / N;
						double w = 0;
						if( f > edges[ b ] && f <= edges[ b + 1 ] ) w = ( f - edges[ b ] ) / ( edges[ b + 1 ] - edges[ b ] );
						else if( f > edges[ b + 1 ] && f < edges[ b + 2 ] ) w = ( edges[ b + 2 ] - f ) / ( edges[ b + 2 ] - edges[ b + 1 ] );
						mel[ b ][ k ] = (float)w;
					}
				for( size_t c = 0; c < Features::dims; c++ )
					for( size_t m = 0; m < bands; m++ ) dct[ c ][ m ] = (float)std::cos( pi * ( c + 1 ) * ( m + 0.5 ) / bands );
			}
			void power( const float* frame, float* out ) const
			{
				std::array<float, N> re{}, im{};
				float prev = 0;
				for( size_t i = 0; i < window.size(); i++ )
				{
					const float x = frame[ i ];
					re[ rev[ i ] ] = ( x - 0.97f * prev ) * window[ i ];
					prev = x;
				}
				for( size_t len = 2; len <= N; len <<= 1 )
				{
					const size_t half = len / 2, step = N / len;
					for( size_t i = 0; i < N; i += len )
						for( size_t j = 0; j < half; j++ )
						{
							const float wr = cs[ j * step ], wi = sn[ j * step ];
							const size_t a = i + j, b = a + half;
							const float tr = re[ b ] * wr - im[ b ] * wi, ti = re[ b ] * wi + im[ b ] * wr;
							re[ b ] = re[ a ] - tr; im[ b ] = im[ a ] - ti;
							re[ a ] += tr; im[ a ] += ti;
						}
				}
				for( size_t k = 0; k <= N / 2; k++ ) out[ k ] = re[ k ] * re[ k ] + im[ k ] * im[ k ];
			}
		};
		inline const Fft& fft() { static const Fft f; return f; }
	}

	// 12 cepstral coefficients per 20 ms, frames more than ~35 dB below the loudest one dropped,
	// then mean and variance normalized: the result describes the sound, not the level or the channel.
	inline Features mfcc( const float* pcm, size_t samples )
	{
		Features out;
		constexpr size_t win = 400, hop = 320;
		if( samples < win ) return out;
		const detail::Fft& F = detail::fft();
		std::vector<float> coeff, energy;
		std::array<float, detail::Fft::N / 2 + 1> spec{};
		for( size_t at = 0; at + win <= samples; at += hop )
		{
			F.power( pcm + at, spec.data() );
			std::array<float, detail::Fft::bands> logMel{};
			double total = 0;
			for( size_t b = 0; b < detail::Fft::bands; b++ )
			{
				double e = 0;
				for( size_t k = 0; k <= detail::Fft::N / 2; k++ ) e += F.mel[ b ][ k ] * spec[ k ];
				total += e;
				logMel[ b ] = (float)std::log( e + 1e-8 );
			}
			energy.push_back( (float)std::log( total + 1e-8 ) );
			for( size_t c = 0; c < Features::dims; c++ )
			{
				float v = 0;
				for( size_t m = 0; m < detail::Fft::bands; m++ ) v += F.dct[ c ][ m ] * logMel[ m ];
				coeff.push_back( v );
			}
		}
		if( energy.empty() ) return out;
		const float peak = *std::max_element( energy.begin(), energy.end() );
		for( size_t i = 0; i < energy.size(); i++ )
			if( energy[ i ] >= peak - 8.0f )
				out.data.insert( out.data.end(), coeff.begin() + i * Features::dims, coeff.begin() + ( i + 1 ) * Features::dims );
		const size_t n = out.count();
		if( n < 2 ) return out;
		for( size_t d = 0; d < Features::dims; d++ )
		{
			double mean = 0, var = 0;
			for( size_t i = 0; i < n; i++ ) mean += out.data[ i * Features::dims + d ];
			mean /= (double)n;
			for( size_t i = 0; i < n; i++ ) { const double x = out.data[ i * Features::dims + d ] - mean; var += x * x; }
			const double sd = std::max( 1e-3, std::sqrt( var / (double)n ) );
			for( size_t i = 0; i < n; i++ ) out.data[ i * Features::dims + d ] = (float)( ( out.data[ i * Features::dims + d ] - mean ) / sd );
		}
		return out;
	}

	// Banded DTW, mean frame distance along the best path. -1 when a side is too short to say anything.
	inline double dtwDistance( const Features& A, const Features& B )
	{
		const size_t n = A.count(), m = B.count();
		if( n < 15 || m < 15 ) return -1;
		const double inf = std::numeric_limits<double>::infinity();
		std::vector<double> prev( m + 1, inf ), cur( m + 1, inf );
		prev[ 0 ] = 0;
		for( size_t i = 1; i <= n; i++ )
		{
			std::fill( cur.begin(), cur.end(), inf );
			const double centre = (double)i / (double)n;
			const size_t j0 = (size_t)std::max( 1.0, std::floor( ( centre - 0.4 ) * (double)m ) );
			const size_t j1 = (size_t)std::min( (double)m, std::ceil( ( centre + 0.4 ) * (double)m ) );
			for( size_t j = j0; j <= j1; j++ )
			{
				double dist = 0;
				for( size_t d = 0; d < Features::dims; d++ )
				{
					const double x = A.data[ ( i - 1 ) * Features::dims + d ] - B.data[ ( j - 1 ) * Features::dims + d ];
					dist += x * x;
				}
				dist = std::sqrt( dist );
				cur[ j ] = std::min( { prev[ j ] + dist, cur[ j - 1 ] + dist, prev[ j - 1 ] + 2 * dist } );
			}
			std::swap( prev, cur );
			prev[ 0 ] = inf;
		}
		const double total = prev[ m ];
		return std::isfinite( total ) ? total / (double)( n + m ) : -1;
	}

	inline Features cueFeatures( const float* pcm, size_t samples, const Cue& cue )
	{
		const size_t a = (size_t)std::min<uint64_t>( cue.begin / ticksPerSample, samples );
		const size_t b = (size_t)std::min<uint64_t>( cue.end / ticksPerSample, samples );
		return b > a ? mfcc( pcm + a, b - a ) : Features{};
	}

	// ---------------------------------------------------------------- suspects
	enum Kind : unsigned { Loop = 1 };
	struct Suspect { size_t first=0,last=0; unsigned kinds=Loop; uint64_t begin=0,end=0; };
	inline std::string kindNames( unsigned ) { return "loop"; }
	inline bool hasLoop( const std::vector<Cue>& cues, const Options& o = Options() )
	{
		const size_t n=cues.size(); std::vector<std::u32string> norm(n);
		for(size_t i=0;i<n;i++){norm[i]=normalize(cues[i].text);if(selfRepeats(norm[i]))return true;}
		size_t run=1;for(size_t i=1;i<n;i++){run=norm[i].size()>=2&&similarAtLeast(norm[i],norm[i-1],o.loopSimilarity)?run+1:1;if(run>=o.loopMinRun)return true;}
		for(size_t p=2;p<=o.maxPeriod;p++){size_t matches=0;for(size_t i=p;i<n;i++){if(!norm[i].empty()&&similarAtLeast(norm[i],norm[i-p],o.loopSimilarity)){if(++matches>=2*p)return true;}else matches=0;}}
		return false;
	}
	inline std::vector<Suspect> findSuspects(const std::vector<Cue>& cues,const SpeechMap*,uint64_t,const Options& o=Options())
	{
		const size_t n=cues.size();std::vector<std::u32string> norm(n);std::vector<char> marked(n,0);
		for(size_t i=0;i<n;i++){norm[i]=normalize(cues[i].text);if(selfRepeats(norm[i]))marked[i]=1;}
		for(size_t i=0;i<n;){size_t j=i+1;while(j<n&&norm[j].size()>=2&&similarAtLeast(norm[j],norm[j-1],o.loopSimilarity))j++;if(j-i>=o.loopMinRun)for(size_t k=i;k<j;k++)marked[k]=1;i=j;}
		// Compare by cycle period: A,B,A,B,A,B marks the complete six-cue span.
		for(size_t p=2;p<=o.maxPeriod;p++){size_t start=0,matches=0;for(size_t k=p;k<n;k++){const bool same=!norm[k].empty()&&similarAtLeast(norm[k],norm[k-p],o.loopSimilarity);if(same){if(!matches)start=k;++matches;}else{if(matches>=2*p)for(size_t q=start-p;q<k;q++)marked[q]=1;matches=0;}}if(matches>=2*p)for(size_t q=start-p;q<n;q++)marked[q]=1;}
		std::vector<Suspect> result;
		for(size_t i=0;i<n;){if(!marked[i]){++i;continue;}Suspect s;s.first=i;s.begin=cues[i].begin;s.end=std::max(cues[i].begin,cues[i].end);size_t j=i;while(j<n&&marked[j]&&(j==i||cues[j].begin<=s.end+toTicks(1.5))){s.end=std::max(s.end,cues[j].end);++j;}s.last=j;result.push_back(s);i=j;}
		return result;
	}
	// ---------------------------------------------------------------- verification

	// What one re-decode returns. Times are on the timeline of the recording.
	struct Candidate
	{
		bool ok = false;
		std::vector<Cue> cues;
		// Mean probability of the text tokens
		double meanProbability = 0;
		size_t tokens = 0;
	};

	// Decode [ beginTicks, endTicks ) of the recording with a fresh context and no previous text.
	// The span is at most Options::maxClipSeconds long. Return false when it cannot be decoded at all.
	using Decoder = std::function<bool( uint64_t beginTicks, uint64_t endTicks, Candidate& out )>;

		enum class Verdict { Kept, Replaced, Skipped };
		inline const char* verdictName(Verdict v){return v==Verdict::Replaced?"replaced":v==Verdict::Kept?"kept":"left unchanged";}
		struct Entry
		{
			Suspect suspect;
			Verdict verdict = Verdict::Skipped;
			double textSimilarity = -1, audioRatio = -1, meanProbability = -1;
			int attempts = 0;
			bool hasAudioPair = false;
			uint64_t audioABegin = 0, audioAEnd = 0, audioBBegin = 0, audioBEnd = 0;
			std::string reason, before, after;
		};
		struct Report
		{
			std::vector<Entry> entries;
			size_t suspects=0,kept=0,replaced=0,unchanged=0,decodes=0,failedDecodes=0;
			double decodedSeconds=0;
			bool tooBroken=false,decoderUnavailable=false,unresolved=false,cancelled=false,verificationFailed=false;
			bool audioNotChecked=false;
			std::string statusReason;
			bool changed()const{return replaced>0;}
			std::string summary()const
			{
				if(verificationFailed)return "Audio check failed; original subtitles were preserved.";
				if(audioNotChecked)return "Audio check not performed: "+statusReason+". Original subtitles were preserved.";
				if(!suspects)return "";char b[320];
				if(tooBroken)std::snprintf(b,sizeof b,"Audio check: %zu repeated spans; too many to repair safely, original subtitles preserved.",suspects);
				else std::snprintf(b,sizeof b,"Audio check: %zu repeated spans; %zu confirmed, %zu corrected, %zu kept because evidence was inconclusive.",suspects,kept,replaced,unchanged);
				return b;
			}
			static std::string clock(uint64_t ticks){const uint64_t ms=ticks/10000;char b[40];std::snprintf(b,sizeof b,"%02u:%02u:%02u.%03u",(unsigned)(ms/3600000),(unsigned)(ms/60000%60),(unsigned)(ms/1000%60),(unsigned)(ms%1000));return b;}
			std::string detail()const
			{
				std::string s=summary()+"\n";char b[600];std::snprintf(b,sizeof b,"%zu re-decodes (%zu failed), %.0f s of audio decoded\n",decodes,failedDecodes,decodedSeconds);s+=b;
				if(!statusReason.empty())s+="Status: "+statusReason+"\n";
				for(const Entry& e:entries){std::snprintf(b,sizeof b,"\n[%s --> %s] loop: %s\n  text agreement %.2f, audio distance ratio %.2f, mean token probability %.2f, %d decode attempt(s)\n  %s\n",clock(e.suspect.begin).c_str(),clock(e.suspect.end).c_str(),verdictName(e.verdict),e.textSimilarity,e.audioRatio,e.meanProbability,e.attempts,e.reason.c_str());s+=b;if(!e.before.empty())s+="  before: "+e.before+"\n";if(!e.after.empty())s+="  heard:  "+e.after+"\n";}
				return s;
			}
		};

	namespace detail
	{
		inline std::string clip( const std::string& s, size_t max = 160 )
		{
			std::string r = s;
			if( r.size() > max )
			{
				size_t cut = max;
				while( cut > 0 && ( (unsigned char)r[ cut ] & 0xC0 ) == 0x80 ) cut--;
				r = r.substr( 0, cut ) + "...";
			}
			for( char& c : r ) if( c == '\n' || c == '\r' ) c = ' ';
			return r;
		}
		inline std::string joinText( const std::vector<Cue>& v, size_t a, size_t b )
		{
			std::string r;
			for( size_t i = a; i < b && i < v.size(); i++ ) { if( !r.empty() ) r += " | "; r += v[ i ].text; }
			return r;
		}
		inline std::u32string joinNorm( const std::vector<Cue>& v, size_t a, size_t b )
		{
			std::u32string r;
			for( size_t i = a; i < b && i < v.size(); i++ ) { if( !r.empty() ) r += U' '; r += normalize( v[ i ].text ); }
			return r;
		}

		// Cut [ a, b ) into pieces of at most maxLen seconds, at the middle of the longest pause in the
		// second half of the allowed length (or at the quietest frame, or hard if the map says nothing)
		inline std::vector<std::pair<uint64_t, uint64_t>> splitAtPauses( const SpeechMap& map, uint64_t a, uint64_t b, double maxLen )
		{
			std::vector<std::pair<uint64_t, uint64_t>> res;
			const double maxTicks = maxLen * ticksPerSecond;
			uint64_t at = a;
			while( true )
			{
				if( b <= at || (double)( b - at ) <= maxTicks * 1.15 ) { res.push_back( { at, std::max( at, b ) } ); break; }
				const size_t f0 = map.frameAt( seconds( at ) + maxLen * 0.5 ), f1 = std::min( map.frames(), map.frameAt( seconds( at ) + maxLen ) );
				uint64_t cut = at + (uint64_t)maxTicks;
				if( map.frames() && f1 > f0 )
				{
					size_t bestStart = 0, bestLen = 0;
					for( size_t f = f0; f < f1; )
					{
						if( map.speech[ f ] ) { f++; continue; }
						size_t g = f;
						while( g < f1 && !map.speech[ g ] ) g++;
						if( g - f > bestLen ) { bestLen = g - f; bestStart = f; }
						f = g;
					}
					if( bestLen >= 10 )
						cut = toTicks( ( (double)bestStart + (double)bestLen / 2.0 ) * SpeechMap::hop / sampleRate );
					else if( map.db.size() >= f1 )
					{
						size_t q = f0;
						for( size_t f = f0; f < f1; f++ ) if( map.db[ f ] < map.db[ q ] ) q = f;
						cut = toTicks( (double)q * SpeechMap::hop / sampleRate );
					}
				}
				if( cut <= at + toTicks( 1.0 ) ) cut = at + (uint64_t)maxTicks;
				res.push_back( { at, cut } );
				at = cut;
			}
			return res;
		}

		enum class AudioEvidence { Unknown, Same, Different, Unclear };

		// Median DTW distance between unrelated cues of this recording
		inline double baselineDistance( const std::vector<Cue>& cues, const std::vector<char>& excluded, const float* pcm, size_t samples )
		{
			std::vector<size_t> pool;
			for( size_t i = 0; i < cues.size(); i++ )
			{
				const double d = seconds( cues[ i ].end > cues[ i ].begin ? cues[ i ].end - cues[ i ].begin : 0 );
				if( !excluded[ i ] && d >= 1.5 && d <= 10.0 && letterCount( normalize( cues[ i ].text ) ) >= 8 ) pool.push_back( i );
			}
			if( pool.size() < 4 ) return -1;
			std::vector<size_t> pick;
			const size_t want = std::min<size_t>( 12, pool.size() );
			for( size_t k = 0; k < want; k++ ) pick.push_back( pool[ k * pool.size() / want ] );
			std::vector<Features> feats;
			for( size_t i : pick ) feats.push_back( cueFeatures( pcm, samples, cues[ i ] ) );
			std::vector<double> dist;
			for( size_t x = 0; x < pick.size(); x++ )
				for( size_t y = x + 1; y < pick.size(); y++ )
				{
					const double lx = (double)feats[ x ].count(), ly = (double)feats[ y ].count();
					if( lx < 15 || ly < 15 || std::max( lx, ly ) / std::min( lx, ly ) > 1.5 ) continue;
					if( similarity( normalize( cues[ pick[ x ] ].text ), normalize( cues[ pick[ y ] ].text ) ) >= 0.8 ) continue;
					const double d = dtwDistance( feats[ x ], feats[ y ] );
					if( d > 0 ) dist.push_back( d );
				}
			if( dist.size() < 3 ) return -1;
			std::sort( dist.begin(), dist.end() );
			return dist[ dist.size() / 2 ];
		}

		struct AudioPair
		{
			std::size_t first = (std::numeric_limits<std::size_t>::max)();
			std::size_t second = (std::numeric_limits<std::size_t>::max)();
		};

		// Match repeated textual members against each other, not adjacent lines in an A/B refrain.
		// Return the pair nearest the median DTW ratio so the review UI can play the evidence used.
		inline AudioEvidence repeatEvidence( const std::vector<Cue>& cues, size_t first, size_t last,
			double baseline, const float* pcm, size_t samples, const Options& o,
			double& ratio, AudioPair& selectedPair )
		{
			ratio = -1;
			selectedPair = {};
			if( baseline <= 0 || last <= first + 1 )
				return AudioEvidence::Unknown;

			struct PairDistance { double ratio; size_t first, second; };
			std::vector<PairDistance> ratios;
			std::vector<std::u32string> norm( last - first );
			std::vector<Features> feat( last - first );
			for( size_t i = first; i < last; i++ )
			{
				norm[ i - first ] = normalize( cues[ i ].text );
				feat[ i - first ] = cueFeatures( pcm, samples, cues[ i ] );
			}
			for( size_t i = first; i < last && ratios.size() < 12; i++ )
				for( size_t j = i + 1; j < last && ratios.size() < 12; j++ )
				{
					if( !similarAtLeast( norm[ i - first ], norm[ j - first ], o.loopSimilarity ) )
						continue;
					const double a = static_cast<double>( feat[ i - first ].count() );
					const double b = static_cast<double>( feat[ j - first ].count() );
					if( a < 30 || b < 30 || std::max( a, b ) / std::min( a, b ) > 1.5 )
						continue;
					const double distance = dtwDistance( feat[ i - first ], feat[ j - first ] );
					if( distance > 0 )
						ratios.push_back( { distance / baseline, i, j } );
				}
			if( ratios.empty() )
				return AudioEvidence::Unknown;

			std::sort( ratios.begin(), ratios.end(), []( const PairDistance& a, const PairDistance& b )
			{
				return a.ratio < b.ratio;
			} );
			const PairDistance& median = ratios[ ratios.size() / 2 ];
			ratio = median.ratio;
			selectedPair = { median.first, median.second };
			if( ratio <= o.sameAudioRatio )
				return AudioEvidence::Same;
			if( ratio >= o.differentAudioRatio )
				return AudioEvidence::Different;
			return AudioEvidence::Unclear;
		}
		template<class Edit>
		inline void applyTransactionally( std::vector<Cue>& cues, Edit edit )
		{
			std::vector<Cue> staged = cues;
			edit( staged );
			cues.swap( staged );
		}

	}

	// A repeated span is replaced only when the audio is clearly different AND a clean, confident
	// fresh decode supplies non-repeating replacement text. Ambiguous outcomes preserve originals.
	inline Report verify(std::vector<Cue>& cues,const float* pcm,size_t samples,const SpeechMap& map,const Decoder& decode,
		const std::function<bool()>& cancelled=nullptr,const Options& o=Options())
	{
		Report rep;const uint64_t duration=(uint64_t)samples*ticksPerSample;const auto suspects=findSuspects(cues,&map,duration,o);rep.suspects=suspects.size();if(suspects.empty())return rep;
		double suspectSeconds=0;for(const Suspect& s:suspects)suspectSeconds+=seconds(s.end-s.begin);
		if(suspects.size()>o.maxSpans||(duration&&suspectSeconds>o.maxSuspectFraction*seconds(duration))){rep.tooBroken=true;return rep;}
		std::vector<char> excluded(cues.size(),0);for(const Suspect& s:suspects)for(size_t i=s.first;i<s.last;i++)excluded[i]=1;
		bool baselineDone=false;double baseline=-1;struct Replacement{Suspect span;std::vector<Cue> cues;};std::vector<Replacement> replacements;
		for(const Suspect& s:suspects)
		{
			if(cancelled&&cancelled()){rep.cancelled=true;return rep;}
			Entry e;e.suspect=s;e.before=detail::clip(detail::joinText(cues,s.first,s.last));const auto original=detail::joinNorm(cues,s.first,s.last);
			if(!baselineDone){baseline=detail::baselineDistance(cues,excluded,pcm,samples);baselineDone=true;}
			detail::AudioPair audioPair;
			const detail::AudioEvidence audio = detail::repeatEvidence(
				cues, s.first, s.last, baseline, pcm, samples, o, e.audioRatio, audioPair );
			if( audioPair.first < cues.size() && audioPair.second < cues.size() )
			{
				e.hasAudioPair = true;
				e.audioABegin = cues[ audioPair.first ].begin;
				e.audioAEnd = cues[ audioPair.first ].end;
				e.audioBBegin = cues[ audioPair.second ].begin;
				e.audioBEnd = cues[ audioPair.second ].end;
			}
			if(audio==detail::AudioEvidence::Same){e.verdict=Verdict::Kept;e.reason="matching repeated-text cues have similar audio; original refrain preserved";rep.kept++;rep.entries.push_back(std::move(e));continue;}
			if(audio!=detail::AudioEvidence::Different){rep.unresolved=true;e.verdict=Verdict::Kept;e.reason=audio==detail::AudioEvidence::Unclear?"audio comparison is inconclusive; original span preserved":"not enough comparable repeated audio or baseline data; original span preserved";rep.unchanged++;rep.entries.push_back(std::move(e));continue;}
			const double lengths[3]={o.maxClipSeconds,10.0,5.0};Candidate best;bool clean=false;
			for(int attempt=0;attempt<3&&!clean;attempt++)
			{
				if(cancelled&&cancelled()){rep.cancelled=true;return rep;}
				const uint64_t pad=toTicks(o.padSeconds),from=s.begin>pad?s.begin-pad:0,to=std::min(duration,s.end+pad);
				Candidate whole;whole.ok=true;double weighted=0;size_t weight=0;bool failed=false;
				for(const auto& piece:detail::splitAtPauses(map,from,to,lengths[attempt]))
				{
					Candidate part;rep.decodes++;if(!decode(piece.first,piece.second,part)||!part.ok){rep.failedDecodes++;failed=true;break;}
					rep.decodedSeconds+=seconds(piece.second-piece.first);
					for(Cue c:part.cues){c.begin=std::max(c.begin,piece.first);c.end=std::min(std::max(c.end,c.begin),piece.second);if(c.end>c.begin&&!normalize(c.text).empty())whole.cues.push_back(std::move(c));}
					weighted+=part.meanProbability*(double)part.tokens;weight+=part.tokens;
				}
				e.attempts++;if(failed)continue;whole.tokens=weight;whole.meanProbability=weight?weighted/(double)weight:0;
				const uint64_t margin=toTicks(0.3);std::vector<Cue> inside;for(const Cue& c:whole.cues){const uint64_t mid=c.begin+(c.end-c.begin)/2;if(mid+margin>=s.begin&&mid<=s.end+margin)inside.push_back(c);}whole.cues=std::move(inside);
				bool coverage=true;if(map.reliable){const size_t f0=map.frameAt(seconds(s.begin)),f1=std::min(map.frames(),map.frameAt(seconds(s.end))+1);size_t total=0,covered=0;
					for(size_t f=f0;f<f1;f++){if(!map.speech[f])continue;total++;const uint64_t fb=toTicks((double)f*SpeechMap::hop/sampleRate),fe=toTicks((double)(f+1)*SpeechMap::hop/sampleRate);for(const Cue& c:whole.cues)if(c.begin<=fe+toTicks(0.25)&&c.end+toTicks(0.25)>=fb){covered++;break;}}
					coverage=total==0||(double)covered/(double)total>=o.minSpeechCoverage;}
				if(!whole.cues.empty()&&whole.meanProbability>=o.minMeanProbability&&!hasLoop(whole.cues,o)&&coverage){best=std::move(whole);clean=true;}
			}
			if(!clean){rep.unresolved=true;e.verdict=Verdict::Kept;e.reason="audio differs, but no clean high-confidence non-looping decode was obtained; original span preserved";rep.unchanged++;rep.entries.push_back(std::move(e));continue;}
			e.meanProbability=best.meanProbability;e.textSimilarity=similarity(original,detail::joinNorm(best.cues,0,best.cues.size()));e.after=detail::clip(detail::joinText(best.cues,0,best.cues.size()));
			if(e.textSimilarity>=o.agreeSimilarity){e.verdict=Verdict::Kept;e.reason="fresh decode agrees with original; original span preserved";rep.kept++;}
			else{
				std::vector<Cue> replacement;for(Cue c:best.cues){c.begin=std::max(c.begin,s.begin);c.end=std::min(c.end,s.end);if(c.end>c.begin&&!normalize(c.text).empty())replacement.push_back(std::move(c));}
				if(replacement.empty()){rep.unresolved=true;e.verdict=Verdict::Kept;e.reason="replacement timing invalid inside original span; original span preserved";rep.unchanged++;}
				else{replacements.push_back(Replacement{s,std::move(replacement)});e.verdict=Verdict::Replaced;e.reason="audio differs and a clean, confident, non-repeating decode supplies replacement text";rep.replaced++;}
			}
			rep.entries.push_back(std::move(e));
		}
		if( rep.cancelled ) return rep;
		std::sort( replacements.begin(), replacements.end(),
			[]( const Replacement& a, const Replacement& b ) { return a.span.first > b.span.first; } );

		// Apply all edits to a private copy first. If copying or insertion allocates unsuccessfully,
		// the caller keeps the complete original cue list rather than a partially repaired one.
		if( !replacements.empty() )
		{
			detail::applyTransactionally( cues, [ & ]( std::vector<Cue>& staged )
			{
				for( const Replacement& r : replacements )
				{
					const size_t a = r.span.first, b = r.span.last;
					if( a > staged.size() || b > staged.size() || a > b )
						continue;
					staged.erase( staged.begin() + a, staged.begin() + b );
					staged.insert( staged.begin() + a, r.cues.begin(), r.cues.end() );
				}
			} );
		}
		rep.decoderUnavailable = rep.decodes > 0 && rep.failedDecodes == rep.decodes;
		return rep;
	}

} }
