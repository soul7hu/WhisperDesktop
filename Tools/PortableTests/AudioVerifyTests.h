#pragma once
// Tests of Examples/WhisperDesktop/AudioVerify.h on synthetic audio: vowel-like syllables built from
// harmonics shaped by two formants, joined into utterances, so that "the same words again" and
// "different words" can be told apart acoustically, plus a mock decoder which "hears" the truth.
#include "../../Examples/WhisperDesktop/AudioVerify.h"
#include <random>
#include <cstdio>

namespace AudioVerifyTests
{
	using namespace WhisperDesktop;
	using namespace WhisperDesktop::AudioVerify;

	struct Spoken { double begin, end; std::string text; std::vector<int> syllables; double tempo; };

	struct World
	{
		std::vector<float> pcm;
		std::vector<Spoken> spoken;
		std::mt19937 rng{ 7 };
		double now = 0;

		static constexpr double formants[ 10 ][ 2 ] = { { 300, 2300 }, { 400, 2000 }, { 500, 1700 }, { 700, 1200 }, { 500, 900 }, { 350, 800 }, { 300, 600 }, { 600, 1500 }, { 250, 1900 }, { 800, 1100 } };

		std::uniform_real_distribution<float> uni{ -1.0f, 1.0f };
		void silence( double sec, float level = 0.0006f )
		{
			const size_t n = (size_t)( sec * sampleRate );
			for( size_t i = 0; i < n; i++ ) pcm.push_back( level * uni( rng ) );
			now += sec;
		}
		void syllable( int id, double len, double f0 )
		{
			const size_t n = (size_t)( len * sampleRate );
			const double pi = 3.14159265358979323846;
			const double F1 = formants[ id ][ 0 ], F2 = formants[ id ][ 1 ];
			for( size_t i = 0; i < n; i++ )
			{
				const double t = (double)i / sampleRate;
				double v = 0;
				for( int h = 1; h * f0 < 4500; h++ )
				{
					const double f = h * f0;
					const double amp = std::exp( -std::pow( ( f - F1 ) / 150, 2 ) ) + 0.7 * std::exp( -std::pow( ( f - F2 ) / 250, 2 ) ) + 0.02;
					v += amp * std::sin( 2 * pi * f * t );
				}
				const double env = std::sin( pi * (double)i / (double)n );
				pcm.push_back( (float)( 0.12 * v * env + 0.0006 * uni( rng ) ) );
			}
			now += len;
		}
		void say( const std::string& text, const std::vector<int>& syl, double tempo = 1.0, double f0 = 120 )
		{
			Spoken s{ now, 0, text, syl, tempo };
			for( int id : syl )
			{
				syllable( id, 0.20 * tempo, f0 * ( 1.0 + 0.04 * uni( rng ) ) );
				silence( 0.03 * tempo );
			}
			s.end = now;
			spoken.push_back( s );
		}
		std::vector<int> randomSyllables( size_t n )
		{
			std::vector<int> v;
			for( size_t i = 0; i < n; i++ ) v.push_back( (int)( rng() % 10 ) );
			return v;
		}
		const float* data() const { return pcm.data(); }
		size_t size() const { return pcm.size(); }
	};

	inline std::string sentence( int i )
	{
		static const char* const words[] = { "river", "window", "garden", "engine", "silver", "market", "winter", "bridge", "candle", "forest", "orange", "pencil", "anchor", "button", "castle", "dragon", "island", "jacket", "kettle", "ladder" };
		static const char* const verbs[] = { "carries", "breaks", "follows", "watches", "paints", "borrows", "remembers", "answers" };
		return std::string( "the " ) + words[ ( i * 7 ) % 20 ] + " " + verbs[ ( i * 3 ) % 8 ] + " a " + words[ ( i * 11 + 5 ) % 20 ] + " near the " + words[ ( i * 13 + 2 ) % 20 ];
	}

	inline Cue cue( double a, double b, const std::string& text ) { return Cue{ toTicks( a ), toTicks( b ), text }; }

	// A decoder which hears the ground truth: every utterance whose middle is inside the clip, at proper times
	inline Decoder truthDecoder( const World& w, int* calls = nullptr, double probability = 0.9, std::vector<std::pair<double, double>>* clips = nullptr )
	{
		return [ &w, calls, probability, clips ]( uint64_t a, uint64_t b, Candidate& out ) -> bool
		{
			if( calls ) ( *calls )++;
			if( clips ) clips->push_back( { seconds( a ), seconds( b ) } );
			out = Candidate{};
			out.ok = true;
			for( const Spoken& s : w.spoken )
			{
				const double mid = ( s.begin + s.end ) / 2;
				if( mid >= seconds( a ) && mid < seconds( b ) )
				{
					out.cues.push_back( cue( s.begin, s.end, s.text ) );
					out.tokens += 8;
				}
			}
			out.meanProbability = probability;
			return true;
		};
	}

	inline int run()
	{
		int fails = 0;
		auto check = [ & ]( bool ok, const char* what, int line )
		{
			if( !ok ) { std::printf( "AudioVerify FAIL line %d: %s\n", line, what ); fails++; }
		};
#define AV_CHECK( x ) check( ( x ), #x, __LINE__ )

		// ---- transactional cue replacement
		{
			std::vector<Cue> cues{ cue( 0, 1, "original subtitle" ) };
			bool threw = false;
			try
			{
				detail::applyTransactionally( cues, []( std::vector<Cue>& staged )
				{
					staged[ 0 ].text = "partially edited";
					throw 1;
				} );
			}
			catch( ... ) { threw = true; }
			AV_CHECK( threw && cues.size() == 1 && cues[ 0 ].text == "original subtitle" );

			detail::applyTransactionally( cues, []( std::vector<Cue>& staged )
			{
				staged[ 0 ].text = "committed subtitle";
			} );
			AV_CHECK( cues.size() == 1 && cues[ 0 ].text == "committed subtitle" );
		}

		// ---- explicit not-checked report state
		{
			Report r;
			r.audioNotChecked = true;
			r.statusReason = "source audio could not be loaded";
			AV_CHECK( r.summary().find( "not performed" ) != std::string::npos );
			AV_CHECK( r.detail().find( "source audio could not be loaded" ) != std::string::npos );
		}

		// ---- text
		AV_CHECK( normalize( "Hello, World!" ) == normalize( "hello   world" ) );
		AV_CHECK( normalize( u8"\u0643\u062A\u0627\u0628" ) == normalize( u8"\u06A9\u062A\u0627\u0628" ) );
		AV_CHECK( normalize( u8"\u0645\u06CC\u200C\u0631\u0648\u0645\u060C \u0633\u0644\u0627\u0645!" ) == normalize( u8"\u0645\u06CC \u0631\u0648\u0645 \u0633\u0644\u0627\u0645" ) );
		AV_CHECK( normalize( u8"\u06F1\u06F2\u06F3" ) == normalize( "123" ) );
		AV_CHECK( similarity( normalize( "abcdefghij" ), normalize( "abcdefghik" ) ) > 0.85 );
		AV_CHECK( similarity( normalize( "abc" ), normalize( "xyz" ) ) < 0.1 );
		AV_CHECK( selfRepeats( normalize( u8"\u0628\u0627\u0634\u0647 \u0628\u0627\u0634\u0647 \u0628\u0627\u0634\u0647 \u0628\u0627\u0634\u0647 \u0628\u0627\u0634\u0647 \u0628\u0627\u0634\u0647 \u0628\u0627\u0634\u0647" ) ) );
		AV_CHECK( selfRepeats( normalize( "ha ha ha ha ha ha ha ha" ) ) );
		AV_CHECK( !selfRepeats( normalize( "the quick brown fox jumps over the lazy dog and then it sleeps for a while" ) ) );
		AV_CHECK( !selfRepeats( normalize( u8"\u0633\u0644\u0627\u0645\u060C \u0627\u0645\u0631\u0648\u0632 \u0645\u06CC\u200C\u062E\u0648\u0627\u0647\u0645 \u062F\u0631\u0628\u0627\u0631\u0647\u200C\u06CC \u0645\u0648\u0636\u0648\u0639 \u0645\u0647\u0645\u06CC \u0635\u062D\u0628\u062A \u06A9\u0646\u0645" ) ) );

		// ---- speech map
		{
			World w;
			w.silence( 3 ); w.say( "a", { 1, 2, 3, 4, 5, 6, 7, 8 } ); w.silence( 3 ); w.say( "b", { 2, 3, 4, 5, 6, 7, 8, 9 } ); w.silence( 3 );
			const SpeechMap map = analyseEnergy( w.data(), w.size() );
			AV_CHECK( map.reliable );
			const Spoken& a = w.spoken[ 0 ];
			AV_CHECK( map.fraction( a.begin + 0.1, a.end - 0.1 ) > 0.8 );
			AV_CHECK( map.speechSeconds( 0.1, 2.9 ) < 0.1 );
			// Flat noise is not reliable
			std::vector<float> flat( 16000 * 20 );
			for( size_t i = 0; i < flat.size(); i++ ) flat[ i ] = 0.1f * w.uni( w.rng );
			AV_CHECK( !analyseEnergy( flat.data(), flat.size() ).reliable );
			struct R { size_t startSample, endSample; };
			const SpeechMap m2 = fromRegions( std::vector<R>{ { 16000, 32000 } }, 16000 * 10 );
			AV_CHECK( std::fabs( m2.speechSeconds( 0, 10 ) - 1.0 ) < 0.02 );
			// A cue is silent only when both maps agree
			const SpeechMap m3 = fromRegions( std::vector<R>{ { 16000 * 5, 16000 * 6 } }, 16000 * 10 );
			const SpeechMap both = unionOf( m2, m3 );
			AV_CHECK( std::fabs( both.speechSeconds( 0, 10 ) - 2.0 ) < 0.05 && both.reliable );
		}

		// ---- pauses are used to cut
		{
			World w;
			for( int i = 0; i < 12; i++ ) { w.say( "x", w.randomSyllables( 9 ) ); w.silence( 0.5 ); }
			const SpeechMap map = analyseEnergy( w.data(), w.size() );
			const auto pieces = detail::splitAtPauses( map, 0, toTicks( 40 ), 10 );
			AV_CHECK( pieces.size() >= 4 );
			bool inSilence = true;
			for( size_t i = 0; i + 1 < pieces.size(); i++ ) inSilence = inSilence && map.fraction( seconds( pieces[ i ].second ) - 0.02, seconds( pieces[ i ].second ) + 0.02 ) < 0.5;
			AV_CHECK( inSilence );
			for( const auto& p : pieces ) AV_CHECK( seconds( p.second - p.first ) <= 11.6 );
		}

		// ---- audio comparison: same words again vs different words
		{
			World w;
			const std::vector<int> phrase = { 1, 4, 2, 7, 3, 9, 5, 0, 6, 8 };
			for( int i = 0; i < 4; i++ ) { w.say( "same", phrase, 1.0 + 0.08 * i ); w.silence( 0.4 ); }
			for( int i = 0; i < 6; i++ ) { w.say( sentence( i + 70 ), w.randomSyllables( 10 ), 1.0 + 0.05 * i ); w.silence( 0.4 ); }
			std::vector<Features> f;
			for( const Spoken& s : w.spoken ) f.push_back( cueFeatures( w.data(), w.size(), cue( s.begin, s.end, "" ) ) );
			const double same = dtwDistance( f[ 0 ], f[ 1 ] ), same2 = dtwDistance( f[ 1 ], f[ 3 ] );
			double diff = 0; int n = 0;
			for( size_t i = 4; i < f.size(); i++ ) for( size_t j = i + 1; j < f.size(); j++ ) { diff += dtwDistance( f[ i ], f[ j ] ); n++; }
			diff /= n;
			std::printf( "  audio distance: same phrase %.3f / %.3f, different phrases %.3f (ratio %.2f)\n", same, same2, diff, same / diff );
			AV_CHECK( same > 0 && same2 > 0 && diff > 0 );
			AV_CHECK( same / diff < 0.7 );
			AV_CHECK( same2 / diff < 0.7 );
		}

		// ---- repeated spans only
		{
			World w;w.silence(2);std::vector<Cue> cues;for(int i=0;i<4;i++){w.say("s"+std::to_string(i),w.randomSyllables(10));w.silence(0.5);}
			for(const Spoken& s:w.spoken)cues.push_back(cue(s.begin,s.end,sentence((int)cues.size())));const SpeechMap map=analyseEnergy(w.data(),w.size());AV_CHECK(findSuspects(cues,&map,w.size()*ticksPerSample).empty());
			auto looped=cues;for(int i=0;i<3;i++)looped[i].text="thank you for watching";auto suspects=findSuspects(looped,&map,w.size()*ticksPerSample);AV_CHECK(suspects.size()==1&&suspects[0].first==0&&suspects[0].last==3);
			looped[2].text="something else entirely different";AV_CHECK(findSuspects(looped,&map,w.size()*ticksPerSample).empty());
			std::vector<Cue> cycle;for(int i=0;i<6;i++)cycle.push_back(cue(5+i,5.8+i,i%2?"second sentence of the cycle":"first sentence of the cycle"));AV_CHECK(findSuspects(cycle,nullptr,0).size()==1);cycle.pop_back();cycle.pop_back();AV_CHECK(findSuspects(cycle,nullptr,0).empty());
			auto one=cues;one[1].text="so they said so they said so they said so they said so they said so they said";suspects=findSuspects(one,&map,w.size()*ticksPerSample);AV_CHECK(suspects.size()==1&&suspects[0].first==1);
		}
		// ---- conservative end-to-end checks
		{
			World w;w.silence(1);std::vector<Cue> truth;for(int i=0;i<40;i++){w.say(sentence(i+20),w.randomSyllables(10));w.silence(0.6);}
			for(const Spoken& s:w.spoken)truth.push_back(cue(s.begin,s.end,s.text));const uint64_t duration=w.size()*ticksPerSample;const SpeechMap map=analyseEnergy(w.data(),w.size());
			{auto c=truth;for(int i=4;i<10;i++)c[i].text="thank you for watching";int calls=0;const Report r=verify(c,w.data(),w.size(),map,truthDecoder(w,&calls,0.9));AV_CHECK(r.suspects==1&&r.replaced==1&&c.size()==truth.size());bool same=c.size()==truth.size();for(size_t i=0;same&&i<c.size();i++)same=c[i].text==truth[i].text;AV_CHECK(same&&calls>=1);}
			// Multi-line A/B refrain checks same-text acoustic pairs, not adjacent unlike lines.
			{World g;g.silence(1);for(int i=0;i<12;i++){g.say(sentence(i+40),g.randomSyllables(10));g.silence(0.5);}const std::vector<int>a={2,5,8,1,4,7,0,3,6,9},b={9,6,3,0,7,4,1,8,5,2};
				for(int i=0;i<3;i++){g.say("we shall overcome someday",a,1.0+0.02*i);g.silence(0.2);g.say("we will keep on moving forward",b,1.0+0.02*i);g.silence(0.5);}for(int i=0;i<12;i++){g.say(sentence(i+70),g.randomSyllables(10));g.silence(0.5);}
				std::vector<Cue> c;for(const Spoken& s:g.spoken)c.push_back(cue(s.begin,s.end,s.text));const auto before=c;const SpeechMap gm=analyseEnergy(g.data(),g.size());const Report r=verify(c,g.data(),g.size(),gm,truthDecoder(g));
				AV_CHECK(r.suspects==1&&r.kept==1&&!r.changed()&&c.size()==before.size());AV_CHECK(r.entries[0].audioRatio>=0&&r.entries[0].audioRatio<=0.70);
				AV_CHECK(r.entries[0].hasAudioPair);
				AV_CHECK(r.entries[0].audioAEnd>r.entries[0].audioABegin&&r.entries[0].audioBEnd>r.entries[0].audioBBegin);
				AV_CHECK(r.entries[0].audioABegin<r.entries[0].audioBBegin);}
			// No audio baseline: no decode and no changes.
			{auto c=truth;for(int i=4;i<10;i++)c[i].text="thank you for watching";const auto before=c;for(size_t i=0;i<c.size();i++)if(i<4||i>=10)c[i].end=c[i].begin+toTicks(1.0);const auto original=c;int calls=0;
				const Report r=verify(c,w.data(),w.size(),map,truthDecoder(w,&calls));AV_CHECK(r.unchanged==1&&!r.changed()&&c.size()==original.size()&&c[4].text==before[4].text&&c[4].begin==original[4].begin&&calls==0);}
			{auto c=truth;for(int i=4;i<10;i++)c[i].text="thank you for watching";const auto before=c;const Report low=verify(c,w.data(),w.size(),map,truthDecoder(w,nullptr,0.2));AV_CHECK(low.unchanged==1&&!low.changed()&&c.size()==before.size()&&c[4].text==before[4].text);
				const Decoder dead=[](uint64_t,uint64_t,Candidate&){return false;};const Report failed=verify(c,w.data(),w.size(),map,dead);AV_CHECK(failed.unchanged==1&&failed.decoderUnavailable&&!failed.changed()&&c.size()==before.size());}
			{auto c=truth;for(Cue& x:c)x.text="thank you for watching";const auto before=c;const Report excessive=verify(c,w.data(),w.size(),map,truthDecoder(w));AV_CHECK(excessive.tooBroken&&!excessive.changed()&&c.size()==before.size());
				c=truth;for(int i=3;i<9;i++)c[i].text="thank you for watching";const auto old=c;const Report stopped=verify(c,w.data(),w.size(),map,truthDecoder(w),[](){return true;});AV_CHECK(stopped.cancelled&&c.size()==old.size()&&c[3].text==old[3].text);}
			{auto c=truth;int calls=0;const Report clean=verify(c,w.data(),w.size(),map,truthDecoder(w,&calls));AV_CHECK(clean.suspects==0&&calls==0&&clean.summary().empty());}
			(void)duration;
		}

#undef AV_CHECK
		return fails;
	}
}
