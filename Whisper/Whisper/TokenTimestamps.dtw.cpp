#include "stdafx.h"
#include "TokenTimestamps.h"
#include "ContextImpl.h"
#include "Vocabulary.h"
#include "Languages.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <new>

namespace
{
	// [EXPERIMENTAL] Token-level timestamps with DTW, CPU side. Ported from
	// whisper.cpp v1.7.6 (whisper_exp_compute_token_level_timestamps_dtw and
	// dtw_and_backtrace), which ported them from OpenAI whisper.timing.
	// The upstream function builds on ggml tensor ops; this one does the same math
	// with plain loops, because the tensors are small: at most 224 text tokens
	// times 1500 audio frames times 23 alignment heads.

	// Normalize the scores of every ( token, head ) pair over the audio frames:
	// zero mean, unit variance. Upstream: ggml_norm( w, 1e-9 ) over the frames axis.
	void normalizeTokens( std::vector<float>& scores, uint32_t nTokens, uint32_t nFrames, uint32_t nHeads )
	{
		constexpr double eps = 1e-9;
		const size_t strideToken = (size_t)nFrames * nHeads;
		for( uint32_t it = 0; it < nTokens; it++ )
		{
			float* const row = scores.data() + (size_t)it * strideToken;
			for( uint32_t ih = 0; ih < nHeads; ih++ )
			{
				double sum = 0.0;
				for( uint32_t im = 0; im < nFrames; im++ )
					sum += row[ (size_t)im * nHeads + ih ];
				const double mean = sum / nFrames;
				double var = 0.0;
				for( uint32_t im = 0; im < nFrames; im++ )
				{
					const double d = row[ (size_t)im * nHeads + ih ] - mean;
					var += d * d;
				}
				var /= nFrames;
				const double scale = 1.0 / std::sqrt( var + eps );
				for( uint32_t im = 0; im < nFrames; im++ )
					row[ (size_t)im * nHeads + ih ] = (float)( ( row[ (size_t)im * nHeads + ih ] - mean ) * scale );
			}
		}
	}

	// Median filter of odd width over the audio frames, with "reflect" padding.
	void medianFilterFrames( std::vector<float>& scores, uint32_t nTokens, uint32_t nFrames, uint32_t nHeads, uint32_t width )
	{
		assert( width % 2 == 1 );
		const int32_t half = (int32_t)( width / 2 );
		std::vector<float> window( width );
		std::vector<float> filtered( (size_t)nTokens * nFrames * nHeads );
		const size_t strideToken = (size_t)nFrames * nHeads;
		for( uint32_t it = 0; it < nTokens; it++ )
		{
			const float* const row = scores.data() + (size_t)it * strideToken;
			float* const dst = filtered.data() + (size_t)it * strideToken;
			for( uint32_t ih = 0; ih < nHeads; ih++ )
			{
				for( uint32_t im = 0; im < nFrames; im++ )
				{
					for( int32_t off = -half; off <= half; off++ )
					{
						int32_t idx = (int32_t)im + off;
						// Reflect padding, including very short clips.
						if( nFrames <= 1 )
						    idx = 0;
						else
						{
						    const int32_t period = 2 * ( (int32_t)nFrames - 1 );
						    idx %= period;
						    if( idx < 0 )
						        idx += period;
						    if( idx >= (int32_t)nFrames )
						        idx = period - idx;
						}
						window[ (size_t)( off + half ) ] = row[ (size_t)idx * nHeads + ih ];
					}
					std::sort( window.begin(), window.end() );
					dst[ (size_t)im * nHeads + ih ] = window[ width / 2 ];
				}
			}
		}
		scores.swap( filtered );
	}

	// Average over the heads, negate, and drop the prompt prefix and the final EOT token,
	// producing the [ text token ][ audio frame ] cost matrix of the DTW.
	bool makeCostMatrix( const std::vector<float>& scores, uint32_t nTokens, uint32_t nFrames, uint32_t nHeads,
		uint32_t prefixTokens, std::vector<float>& cost )
	{
		if( nTokens <= prefixTokens + 1 )
			return false;
		const uint32_t nText = nTokens - prefixTokens - 1;
		cost.assign( (size_t)nText * nFrames, 0.0f );
		const size_t strideToken = (size_t)nFrames * nHeads;
		for( uint32_t it = 0; it < nText; it++ )
		{
			const float* const row = scores.data() + (size_t)( it + prefixTokens ) * strideToken;
			float* const dst = cost.data() + (size_t)it * nFrames;
			for( uint32_t im = 0; im < nFrames; im++ )
			{
				double sum = 0.0;
				for( uint32_t ih = 0; ih < nHeads; ih++ )
					sum += row[ (size_t)im * nHeads + ih ];
				dst[ im ] = (float)( -sum / nHeads );
			}
		}
		return true;
	}

	// Dynamic-programming walk over the cost matrix, with the predecessor direction
	// of every cell kept for the backtrace.
	struct DtwTrace
	{
		std::vector<float> cost;
		std::vector<uint8_t> dir;
	};

	void dtwCompute( const std::vector<float>& cost, uint32_t nText, uint32_t nFrames, DtwTrace& dtw )
	{
		constexpr float inf = std::numeric_limits<float>::infinity();
		dtw.cost.assign( (size_t)nText * nFrames, inf );
		dtw.dir.assign( (size_t)nText * nFrames, 0xFF );
		const auto at = [nFrames]( uint32_t it, uint32_t im ) { return (size_t)it * nFrames + im; };

		for( uint32_t im = 0; im < nFrames; im++ )
		{
			dtw.cost[ at( 0, im ) ] = cost[ at( 0, im ) ];
			dtw.dir[ at( 0, im ) ] = 1;
		}
		for( uint32_t it = 1; it < nText; it++ )
		{
			for( uint32_t im = 0; im < nFrames; im++ )
			{
				const float diagonal = ( im > 0 ) ? dtw.cost[ at( it - 1, im - 1 ) ] : inf;
				const float prevToken = dtw.cost[ at( it - 1, im ) ];
				const float prevFrame = ( im > 0 ) ? dtw.cost[ at( it, im - 1 ) ] : inf;
				float c;
				uint8_t t;
				if( diagonal <= prevToken && diagonal <= prevFrame )
				{
					c = diagonal;
					t = 0;
				}
				else if( prevToken <= prevFrame )
				{
					c = prevToken;
					t = 1;
				}
				else
				{
					c = prevFrame;
					t = 2;
				}
				dtw.cost[ at( it, im ) ] = cost[ at( it, im ) ] + c;
				dtw.dir[ at( it, im ) ] = t;
			}
		}
	}

	// Walk the matrix back from the frame where the last token reaches its minimum
	// cumulative cost, and call `visit` for every step, from the first token on.
	template<class T>
	void dtwBacktrace( const DtwTrace& dtw, uint32_t nText, uint32_t nFrames, T&& visit )
	{
		const auto at = [nFrames]( uint32_t it, uint32_t im ) { return (size_t)it * nFrames + im; };

		uint32_t best = 0;
		float bestCost = dtw.cost[ at( nText - 1, 0 ) ];
		for( uint32_t im = 1; im < nFrames; im++ )
		{
			const float c = dtw.cost[ at( nText - 1, im ) ];
			if( c < bestCost )
			{
				bestCost = c;
				best = im;
			}
		}

		// Collect the path backwards, then emit it forwards. The walk visits every token
		// at least once; when it advances two indices at once ( diagonal ), the token and
		// the frame both move, exactly like the backtrace of upstream.
		std::vector<std::pair<uint32_t, uint32_t>> path;
		path.reserve( nText + nFrames );
		uint32_t it = nText - 1;
		uint32_t im = best;
		path.push_back( { it, im } );
		while( it > 0 )
		{
			const uint8_t d = dtw.dir[ at( it, im ) ];
			if( 0 == d )
			{
				it--;
				im--;
			}
			else if( 1 == d )
				it--;
			else
				im--;
			path.push_back( { it, im } );
		}
		for( auto i = path.rbegin(); i != path.rend(); ++i )
			visit( i->first, i->second );
	}
}

namespace Whisper
{
	// Compute the DTW timestamps of the segments [ iSegment, iSegment + countSegments ).
	// `seek` is the offset of the window in the audio, in 10 ms units; `nFrames` is the
	// number of audio frames of the window, at most 1500. On success, every text token
	// of these segments carries a t_dtw time in 10 ms units, relative to the media.
void ContextImpl::computeDtwTimestamps( int iSegment, int countSegments, int seek, int nFrames, int threads )
{
		if( nFrames <= 0 )
		    return;
		const Vocabulary& vocab = model.shared->vocab;

		// Build the token sequence for the alignment decode: SOT + [ language ] + NOT +
		// text tokens of the segments + EOT. Upstream uses the same prefix: the NOT token
		// disables the timestamp tokens, so the decoder cross-attends to every frame.
		std::vector<whisper_token> tokens = { vocab.token_sot };
		uint32_t prefixTokens = 1;
		if( vocab.is_multilingual() )
		{
			const int langId = lookupLanguageId( lastLanguage );
			if( langId < 0 )
			{
				logWarning( u8"%s: unknown language, skipping DTW timestamps", __func__ );
				return;
			}
			tokens.push_back( vocab.token_sot + 1 + langId );
			prefixTokens = 2;
		}
		tokens.push_back( vocab.token_not );
		prefixTokens++;
		for( int i = iSegment; i < iSegment + countSegments; i++ )
		{
			for( const auto& t : result_all[ i ].tokens )
			{
				// Only text tokens
				if( t.id < vocab.token_eot )
					tokens.push_back( t.id );
			}
		}
		tokens.push_back( vocab.token_eot );

		// Decode the whole window in one batch, collecting the alignment-head scores
		try
		{
			DirectCompute::sDecodeParams dp;
			dp.n_state = model.parameters.n_audio_state;
			dp.n_head = model.parameters.n_audio_head;
			dp.n_ctx = model.parameters.n_text_ctx;
			dp.n_past = 0;
			// The audio context of the model, optionally reduced by params.audio_ctx
			const int audioCtx = ( exp_n_audio_ctx > 0 ) ? exp_n_audio_ctx : model.parameters.n_audio_ctx;
			if( nFrames > audioCtx )
				nFrames = audioCtx;
			dp.M = (uint32_t)nFrames;
			dp.n_text_layer = model.parameters.n_text_layer;
			dp.n_vocab = model.parameters.n_vocab;

			std::vector<float> probs;
			std::vector<float> scores;
			context.beginDtwWindow( (uint32_t)tokens.size(), (uint32_t)nFrames );
			try
			{
			    context.decode( tokens.data(), (int)tokens.size(), dp, probs, threads );
			}
			catch( ... )
			{
			    context.endDtwWindow( scores );
			    throw;
			}
			context.endDtwWindow( scores );

			const uint32_t nHeads = (uint32_t)dtwHeads.size();
			normalizeTokens( scores, (uint32_t)tokens.size(), (uint32_t)nFrames, nHeads );
			medianFilterFrames( scores, (uint32_t)tokens.size(), (uint32_t)nFrames, nHeads, dtw::medianFilterWidth );
			std::vector<float> cost;
			if( !makeCostMatrix( scores, (uint32_t)tokens.size(), (uint32_t)nFrames, nHeads, prefixTokens, cost ) )
				return;

			const uint32_t nText = (uint32_t)tokens.size() - prefixTokens - 1;
			DtwTrace dtwData;
			dtwCompute( cost, nText, (uint32_t)nFrames, dtwData );

			// Place the times on the tokens. The path frames are in 20 ms units of audio
			// relative to the start of the window; upstream multiplies by 2 and adds `seek`
			// to get 10 ms units relative to the media.
			auto segmentTokens = [this, iSegment, countSegments]()
			{
				std::vector<sTokenData*> res;
				for( int i = iSegment; i < iSegment + countSegments; i++ )
				{
					for( auto& t : result_all[ i ].tokens )
					{
						// Only text tokens receive times
						if( t.id < model.shared->vocab.token_eot )
							res.push_back( &t );
					}
				}
				return res;
			}();

			uint32_t lastToken = 0xFFFFFFFF;
			size_t nextTextToken = 0;
			dtwBacktrace( dtwData, nText, (uint32_t)nFrames, [&]( uint32_t it, uint32_t im )
			{
				if( it == lastToken )
					return;
				lastToken = it;
				if( nextTextToken >= segmentTokens.size() )
					return;
				sTokenData* tok = segmentTokens[ nextTextToken++ ];
				tok->t_dtw = (int64_t)( im * 2 ) + seek;
			} );
		}
		catch( HRESULT hr )
		{
		    logWarning( u8"%s: the alignment decode failed with HRESULT 0x%08X, skipping DTW timestamps", __func__, (unsigned)hr );
		}
		catch( const std::bad_alloc& )
		{
		    logWarning( u8"%s: insufficient memory for DTW timestamps, skipping the optional alignment", __func__ );
		}
	}
}
