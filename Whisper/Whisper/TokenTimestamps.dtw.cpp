#include "stdafx.h"
#include "TokenTimestamps.h"
#include "DtwAlignment.h"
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
			// The encoder stores cross-attention with a fixed stride of audioCtx frames per layer,
			// so decode with the full context and crop afterwards, same as whisper.cpp
			dp.M = (uint32_t)audioCtx;
			dp.n_text_layer = model.parameters.n_text_layer;
			dp.n_vocab = model.parameters.n_vocab;

			std::vector<float> probs;
			std::vector<float> scores;
			context.beginDtwWindow( (uint32_t)tokens.size(), (uint32_t)audioCtx );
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
			// Crop [ token ][ audioCtx ][ head ] to [ token ][ nFrames ][ head ], in place
			if( nFrames < audioCtx )
			{
				for( size_t it = 1; it < tokens.size(); it++ )
					memmove( scores.data() + it * nFrames * nHeads, scores.data() + it * audioCtx * nHeads, (size_t)nFrames * nHeads * sizeof( float ) );
				scores.resize( tokens.size() * nFrames * nHeads );
			}
			normalizeTokens( scores, (uint32_t)tokens.size(), (uint32_t)nFrames, nHeads );
			medianFilterFrames( scores, (uint32_t)tokens.size(), (uint32_t)nFrames, nHeads, dtw::medianFilterWidth );
			std::vector<float> cost;
			if( !makeCostMatrix( scores, (uint32_t)tokens.size(), (uint32_t)nFrames, nHeads, prefixTokens, cost ) )
				return;

			const uint32_t nText = (uint32_t)tokens.size() - prefixTokens - 1;
			std::vector<Dtw::PathPoint> path;
			if( !Dtw::computePath( cost, nText, (uint32_t)nFrames, path ) )
			{
				logWarning( u8"%s: DTW path computation failed, skipping token timestamps", __func__ );
				return;
			}
			auto segmentTokens = [this, iSegment, countSegments]()
			{
				std::vector<sTokenData*> res;
				for( int i = iSegment; i < iSegment + countSegments; i++ )
				{
					for( auto& t : result_all[ i ].tokens )
						if( t.id < model.shared->vocab.token_eot )
							res.push_back( &t );
				}
				return res;
			}();
			if( segmentTokens.size() != nText )
			{
				logWarning( u8"%s: DTW text-token count does not match the result tokens", __func__ );
				return;
			}
			std::vector<Dtw::TokenFrameRange> ranges;
			if( !Dtw::collectTokenFrameRanges( path, nText, (uint32_t)nFrames, ranges ) )
			{
				logWarning( u8"%s: DTW path did not cover every text token", __func__ );
				return;
			}
			// Token intervals span the frames visited on their path row. A short
			// window that cannot give a positive span retains normal token timestamps.
			int32_t previousEndFrame = 0;
			for( uint32_t i = 0; i < nText; i++ )
			{
				const Dtw::TokenFrameRange& range = ranges[ i ];
				const int32_t startFrame = std::max( range.firstFrame, previousEndFrame );
				int32_t endFrame = ( i + 1 < nText ) ? ranges[ i + 1 ].firstFrame : range.lastFrame + 1;
				if( endFrame <= startFrame ) endFrame = range.lastFrame + 1;
				if( endFrame <= startFrame || endFrame > nFrames ) continue;
				sTokenData* const token = segmentTokens[ i ];
				token->t_dtw_start = (int64_t)seek + (int64_t)startFrame * 2;
				token->t_dtw = (int64_t)seek + (int64_t)endFrame * 2;
				previousEndFrame = endFrame;
			}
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
