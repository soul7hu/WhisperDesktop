#include "stdafx.h"
#include "ContextImpl.h"
#include "Languages.h"
#include <limits>
#include "DecodeFallback.h"
#include "TranscribeCppGguf.h"
#include "AudioWindowEvidence.h"
#include "../Utils/Trace/tracing.h"
using namespace Whisper;

ContextImpl::ContextImpl( const DirectCompute::Device& dev, const WhisperModel& modelData, iModel* modelPointer ) :
	device( dev ),
	model( modelData ),
	modelPtr( modelPointer ),
	context( modelData, profiler ),
	profiler( modelData )
{ }

#define WHISPER_CHUNK_SIZE  30

HRESULT ContextImpl::encode( iSpectrogram& mel, int seek )
{
	auto prof = profiler.cpuBlock( eCpuBlock::Encode );
	// whisper_encode
	using namespace DirectCompute;

	sEncodeParams ep;
	ep.n_ctx = ( exp_n_audio_ctx > 0 ) ? exp_n_audio_ctx : model.parameters.n_audio_ctx;
	ep.n_mels = model.parameters.n_mels;
	ep.mel_offset = seek;
	ep.layersCount = model.parameters.n_audio_layer;
	ep.n_state = model.parameters.n_audio_state;
	ep.n_head = model.parameters.n_audio_head;
	ep.n_audio_ctx = model.parameters.n_audio_ctx;
	ep.n_text_state = model.parameters.n_text_state;
	ep.n_text_layer = model.parameters.n_text_layer;
	ep.n_text_ctx = model.parameters.n_text_ctx;
	try
	{
		auto cur = context.encode( mel, ep );
		Tracing::tensor( "encode-out", cur );
		return S_OK;
	}
	catch( HRESULT hr )
	{
		return hr;
	}
}

HRESULT ContextImpl::decode( const int* tokens, size_t length, int n_past, int threads )
{
	// whisper_decode
	using namespace DirectCompute;
	sDecodeParams dp;
	dp.n_state = model.parameters.n_audio_state;
	dp.n_head = model.parameters.n_audio_head;
	dp.n_ctx = model.parameters.n_text_ctx;
	dp.n_past = n_past;
	dp.M = exp_n_audio_ctx > 0 ? exp_n_audio_ctx : model.parameters.n_audio_ctx;
	dp.n_text_layer = model.parameters.n_text_layer;
	dp.n_vocab = model.parameters.n_vocab;

	try
	{
		context.decode( tokens, (int)length, dp, probs, threads );
		return S_OK;
	}
	catch( HRESULT hr )
	{
		return hr;
	}
}

// the most basic sampling scheme - select the top token
sTokenData ContextImpl::sampleBest( const float* probs, bool force_timestamp, bool is_initial )
{
	// whisper_sample_best
	const Vocabulary& vocab = model.shared->vocab;
	sTokenData result = { 0 };

	size_t n_logits = vocab.size();

	probs_id.clear();
	probs_id.reserve( n_logits );

	for( size_t i = 0; i < n_logits; i++ )
		probs_id.emplace_back( probs[ i ], (int)i );

	GgufCompat::applyTokenSuppressions( probs_id, model.shared->suppressTokens,
		model.shared->beginSuppressTokens, is_initial );

	{
		double sum_ts = 0.0;
		double max_ts = -1.0;
		double max_tx = -1.0;

		// Defence in depth (E1): loaders reject vocabularies below the Whisper
		// minimum, but never index past the logits actually produced.
		const int textTokenCount = std::min( vocab.token_beg, (int)n_logits );
		for( int i = 0; i < textTokenCount; i++ )
			max_tx = std::max( max_tx, probs_id[ i ].first );

		const int initialTimestampCount = model.shared->maxInitialTimestampIndex + 1;
		const int i0 = is_initial ? vocab.token_beg + initialTimestampCount : vocab.token_beg;
		const int i1 = std::min( is_initial ? vocab.token_beg + initialTimestampCount : (int)n_logits, (int)n_logits );

		// The initial timestamp is bounded by the checkpoint's generation metadata
		// when available; legacy GGML files keep the historical limit of 100.
		if( is_initial )
		{
			for( int i = i0; i < n_logits; i++ )
				probs_id[ i ].first = -INFINITY;
		}

		for( int i = vocab.token_beg; i < i1; i++ )
		{
			sum_ts += probs_id[ i ].first;
			if( probs_id[ i ].first > max_ts )
			{
				max_ts = probs_id[ i ].first;
				result.tid = probs_id[ i ].second;
			}
		}

		// if the probability sum of all timestamp tokens is higher than the max probability of the text tokens - sample a
		// timestamp token
		if( sum_ts > max_tx || force_timestamp )
		{
			// ref: https://github.com/openai/whisper/blob/0b1ba3d46ebf7fe6f953acfd8cad62a4f851b49f/whisper/decoding.py#L430-L438
			for( int i = 0; i < textTokenCount; i++ )
				probs_id[ i ].first = -INFINITY;
		}

		result.pt = (float)( max_ts / ( sum_ts + 1e-10 ) );
		result.ptsum = (float)sum_ts;
	}

	// When a previous attempt looked broken, sample instead of taking the maximum
	if( temperature > 0.0f )
	{
		std::uniform_real_distribution<double> unit( 0.0, 1.0 );
		const int id = Fallback::sampleWithTemperature( probs_id, temperature, unit( rng ),
			[ & ]( int tokenId ) { return tokenId <= vocab.token_eot || tokenId >= vocab.token_beg; } );
		if( id >= 0 )
		{
			result.id = id;
			result.p = probs[ id ];
			if( id >= vocab.token_beg )
				result.tid = id;
			return result;
		}
	}

	// find the top K tokens
	const int top_k = 4;

	std::partial_sort(
		probs_id.begin(),
		probs_id.begin() + top_k, probs_id.end(),
		[]( const std::pair<double, Vocabulary::id>& a, const std::pair<double, Vocabulary::id>& b ) {
			return a.first > b.first;
		} );

	probs_id.resize( top_k );

	//printf("\n");
	//for (int i = 0; i < (int) probs_id.size(); i++) {
	//    printf("%d: '%s' %f, %d\n", i, vocab.id_to_token.at(probs_id[i].second).c_str(), probs_id[i].first, probs_id[i].second);
	//}

	int res = 0;
	while( ( probs_id[ res ].second == vocab.token_sot ||
		probs_id[ res ].second == vocab.token_solm ||
		probs_id[ res ].second == vocab.token_nosp ||
		probs_id[ res ].second == vocab.token_not ) &&
		res < (int)probs_id.size() - 1 )
	{
		res++;
	}

	result.id = probs_id[ res ].second;
	result.p = (float)probs_id[ res ].first;

	return result;
}

sTokenData ContextImpl::sampleBest()
{
	const int n_vocab = model.shared->vocab.n_vocab;
	return sampleBest( probs.data() + ( probs.size() - n_vocab ), false, false );
}

sTokenData ContextImpl::sampleTimestamp( bool initial )
{
	const int n_vocab = model.shared->vocab.n_vocab;
	return sampleBest( probs.data() + ( probs.size() - n_vocab ), true, initial );
}

// a cost-function / heuristic that is high for text that takes longer to pronounce
// Obviously, can be improved
static float voice_length( const char* text )
{
	if( nullptr == text )
		return 0;

	float res = 0.0f;
	while( true )
	{
		const char c = *text;
		if( c == '\0' )
			return res;
		text++;

		// Figure out the increment
		float inc;
		if( c >= '0' && c <= '9' )
			inc = 3.0f;
		else
		{
			switch( c )
			{
			case ' ': inc = 0.01f; break;
			case ',': inc = 2.00f; break;
			case '.':
			case '!':
			case '?':
				inc = 3.00f; break;
			default:
				inc = 1.0f;
			}
		}

		res += inc;
	}
}

static int timestamp_to_sample( int64_t t, int n_samples )
{
	return std::max( 0, std::min( (int)n_samples - 1, (int)( ( t * SAMPLE_RATE ) / 100 ) ) );
}

static int64_t sample_to_timestamp( int i_sample )
{
	return ( 100 * i_sample ) / SAMPLE_RATE;
}

void ContextImpl::expComputeTokenLevelTimestamps( int i_segment, float thold_pt, float thold_ptsum )
{
	// whisper_exp_compute_token_level_timestamps
	const Whisper::Vocabulary& vocab = model.shared->vocab;

	auto& segment = result_all[ i_segment ];
	auto& tokens = segment.tokens;

	if( energy.size() > static_cast<size_t>( std::numeric_limits<int>::max() ) )
	{
		logWarning( u8"%s: audio energy buffer exceeds the supported timestamp range", __func__ );
		return;
	}
	const int n_samples = static_cast<int>( energy.size() );

	if( n_samples == 0 )
	{
		logWarning( u8"%s: no signal data available", __func__ );
		return;
	}

	const int64_t t0 = segment.t0;
	const int64_t t1 = segment.t1;
	if( tokens.size() > static_cast<size_t>( std::numeric_limits<int>::max() ) )
	{
		logWarning( u8"%s: token count exceeds the supported timestamp range", __func__ );
		return;
	}
	const int n = static_cast<int>( tokens.size() );

	if( n == 0 )
		return;

	if( n == 1 )
	{
		tokens[ 0 ].t0 = t0;
		tokens[ 0 ].t1 = t1;
		return;
	}

	auto& t_beg = this->t_beg;
	auto& t_last = this->t_last;
	auto& tid_last = this->tid_last;

	for( int j = 0; j < n; ++j )
	{
		auto& token = tokens[ j ];

		if( j == 0 )
		{
			if( token.id == vocab.token_beg )
			{
				tokens[ j ].t0 = t0;
				tokens[ j ].t1 = t0;
				tokens[ j + 1 ].t0 = t0;

				t_beg = t0;
				t_last = t0;
				tid_last = vocab.token_beg;
			}
			else
			{
				tokens[ j ].t0 = t_last;
			}
		}

		const int64_t tt = t_beg + 2 * ( token.tid - vocab.token_beg );

		tokens[ j ].id = token.id;
		tokens[ j ].tid = token.tid;
		tokens[ j ].p = token.p;
		tokens[ j ].pt = token.pt;
		tokens[ j ].ptsum = token.ptsum;
		tokens[ j ].vlen = voice_length( vocab.string( token.id ) );

		if( token.pt > thold_pt && token.ptsum > thold_ptsum && token.tid > tid_last && tt <= t1 )
		{
			if( j > 0 )
				tokens[ j - 1 ].t1 = tt;
			tokens[ j ].t0 = tt;
			tid_last = token.tid;
		}
	}

	tokens[ n - 2 ].t1 = t1;
	tokens[ n - 1 ].t0 = t1;
	tokens[ n - 1 ].t1 = t1;
	t_last = t1;

	// find intervals of tokens with unknown timestamps
	// fill the timestamps by proportionally splitting the interval based on the token voice lengths
	{
		int p0 = 0;
		int p1 = 0;

		while( true )
		{
			while( p1 < n && tokens[ p1 ].t1 < 0 )
				p1++;

			if( p1 >= n )
				p1--;

			if( p1 > p0 )
			{
				double psum = 0.0;
				for( int j = p0; j <= p1; j++ )
					psum += tokens[ j ].vlen;

				//printf("analyzing %d - %d, psum = %f\n", p0, p1, psum);
				const double dt = static_cast<double>( tokens[ p1 ].t1 ) - static_cast<double>( tokens[ p0 ].t0 );

				// split the time proportionally to the voice length
				for( int j = p0 + 1; j <= p1; j++ )
				{
					const double ct = static_cast<double>( tokens[ j - 1 ].t0 ) +
						dt * static_cast<double>( tokens[ j - 1 ].vlen ) / psum;
					tokens[ j - 1 ].t1 = static_cast<int64_t>( ct );
					tokens[ j ].t0 = static_cast<int64_t>( ct );
				}
			}

			p1++;
			p0 = p1;
			if( p1 >= n )
				break;
		}
	}

	// fix up (just in case)
	for( int j = 0; j < n - 1; j++ )
	{
		if( tokens[ j ].t1 < 0 )
			tokens[ j + 1 ].t0 = tokens[ j ].t1;

		if( j > 0 )
		{
			if( tokens[ j - 1 ].t1 > tokens[ j ].t0 ) {
				tokens[ j ].t0 = tokens[ j - 1 ].t1;
				tokens[ j ].t1 = std::max( tokens[ j ].t0, tokens[ j ].t1 );
			}
		}
	}

	// VAD
	// expand or contract tokens based on voice activity
	{
		constexpr int hw = SAMPLE_RATE / 8;

		for( int j = 0; j < n; j++ )
		{
			if( tokens[ j ].id >= vocab.token_eot )
				continue;

			int s0 = timestamp_to_sample( tokens[ j ].t0, n_samples );
			int s1 = timestamp_to_sample( tokens[ j ].t1, n_samples );

			const int ss0 = std::max( s0 - hw, 0 );
			const int ss1 = std::min( s1 + hw, n_samples );

			const int ns = ss1 - ss0;

			float sum = 0.0f;
			for( int k = ss0; k < ss1; k++ )
				sum += this->energy[ k ];

			const float thold = static_cast<float>( 0.5 * sum / ns );

			{
				int k = s0;
				if( this->energy[ k ] > thold && j > 0 )
				{
					while( k > 0 && this->energy[ k ] > thold )
						k--;
					tokens[ j ].t0 = sample_to_timestamp( k );
					if( tokens[ j ].t0 < tokens[ j - 1 ].t1 )
						tokens[ j ].t0 = tokens[ j - 1 ].t1;
					else
						s0 = k;
				}
				else
				{
					while( this->energy[ k ] < thold && k < s1 )
						k++;
					s0 = k;
					tokens[ j ].t0 = sample_to_timestamp( k );
				}
			}

			{
				int k = s1;
				if( this->energy[ k ] > thold )
				{
					while( k < n_samples - 1 && this->energy[ k ] > thold )
						k++;
					tokens[ j ].t1 = sample_to_timestamp( k );
					if( j < n - 1 && tokens[ j ].t1 > tokens[ j + 1 ].t0 )
						tokens[ j ].t1 = tokens[ j + 1 ].t0;
					else
						s1 = k;
				}
				else
				{
					while( this->energy[ k ] < thold && k > s0 )
						k--;
					s1 = k;
					tokens[ j ].t1 = sample_to_timestamp( k );
				}
			}
		}
	}
}

static std::string to_timestamp( int64_t t, bool comma = false )
{
	int64_t msec = t * 10;
	int64_t hr = msec / ( 1000 * 60 * 60 );
	msec = msec - hr * ( 1000 * 60 * 60 );
	int64_t min = msec / ( 1000 * 60 );
	msec = msec - min * ( 1000 * 60 );
	int64_t sec = msec / 1000;
	msec = msec - sec * 1000;

	char buf[ 32 ];
	snprintf( buf, sizeof( buf ), "%02d:%02d:%02d%s%03d", (int)hr, (int)min, (int)sec, comma ? "," : ".", (int)msec );

	return std::string( buf );
}

class ContextImpl::CurrentSpectrogramRaii
{
	ContextImpl* ctx;
public:
	CurrentSpectrogramRaii( ContextImpl* c, iSpectrogram& mel )
	{
		ctx = c;
		c->currentSpectrogram = &mel;
	}
	~CurrentSpectrogramRaii()
	{
		ctx->currentSpectrogram = nullptr;
	}
};

HRESULT COMLIGHTCALL ContextImpl::getUncertainIntervals( const sTimeInterval*& intervals, uint32_t& count ) const noexcept
{
	intervals = nullptr;
	count = 0;
	if( uncertainIntervals.size() > UINT32_MAX )
		return HRESULT_FROM_WIN32( ERROR_ARITHMETIC_OVERFLOW );

	try
	{
		uncertainIntervalResults.resize( uncertainIntervals.size() );
		for( size_t i = 0; i < uncertainIntervals.size(); ++i )
		{
			uncertainIntervalResults[ i ].begin.ticks = uncertainIntervals[ i ].beginTicks;
			uncertainIntervalResults[ i ].end.ticks = uncertainIntervals[ i ].endTicks;
		}
	}
	catch( const std::bad_alloc& )
	{
		return E_OUTOFMEMORY;
	}

	count = static_cast<uint32_t>( uncertainIntervalResults.size() );
	intervals = uncertainIntervalResults.empty() ? nullptr : uncertainIntervalResults.data();
	return S_OK;
}

HRESULT COMLIGHTCALL ContextImpl::runFullImpl( const sFullParams& params, const sProgressSink& progress, iSpectrogram& mel, const float* pcm, size_t pcmSamples )
{
	auto ts = device.setForCurrentThread();
	const Whisper::Vocabulary& vocab = model.shared->vocab;

	// Ported from whisper_full() function
	result_all.clear();
	uncertainIntervals.clear();
	uncertainIntervalResults.clear();
	if( params.flag( eFullParamsFlags::SpeedupAudio ) )
	{
		logError( u8"GPU model doesn't implement the SpeedupAudio flag" );
		return E_NOTIMPL;
	}

	CurrentSpectrogramRaii _cs( this, mel );
	const int seek_start = params.offset_ms / 10;
	const int seek_end = seek_start + ( params.duration_ms == 0 ? (int)mel.getLength() : params.duration_ms / 10 );

	// if length of spectrogram is less than 1s (100 samples), then return
	// basically don't process anything that is less than 1s
	// see issue #39: https://github.com/ggerganov/whisper.cpp/issues/39
	if( seek_end < 100 + seek_start )
		return S_FALSE;

	// the accumulated text context so far
	if( params.flag( eFullParamsFlags::NoContext ) )
		prompt_past.clear();

	// prepend the prompt tokens to the prompt_past
	if( params.prompt_tokens && params.prompt_n_tokens > 0 )
	{
		// parse tokens from the pointer
		for( int i = 0; i < params.prompt_n_tokens; i++ )
			prompt_past.push_back( params.prompt_tokens[ i ] );
		std::rotate( prompt_past.begin(), prompt_past.end() - params.prompt_n_tokens, prompt_past.end() );
	}

	// overwrite audio_ctx
	exp_n_audio_ctx = params.audio_ctx;

	// these tokens determine the task that will be performed
	std::vector<whisper_token> prompt_init = { vocab.token_sot };
	if( vocab.is_multilingual() )
	{
		int langId = lookupLanguageId( params.language );
		if( langId < 0 )
		{
			char lang[ 5 ];
			*(uint32_t*)( &lang[ 0 ] ) = params.language;
			lang[ 4 ] = '\0';
			logError( u8"%s: unknown language '%s'", __func__, lang );
			return E_INVALIDARG;
		}

		prompt_init.push_back( vocab.token_sot + 1 + langId );
		if( params.flag( eFullParamsFlags::Translate ) )
			prompt_init.push_back( vocab.token_translate );
		else
			prompt_init.push_back( vocab.token_transcribe );
	}

	// int progress_prev = 0;
	// int progress_step = 5;

	std::vector<sTokenData> tokens_cur;
	tokens_cur.reserve( model.parameters.n_text_ctx );
	std::vector<whisper_token> prompt;
	prompt.reserve( model.parameters.n_text_ctx );

	// main loop
	int seek = seek_start;
	// Start measuring "Run" profiler value, both CPU and GPU time
	auto prof = context.completeProfiler();
	bool stoppedPrematurely = false;
	size_t silentWindowsSkipped = 0;
	int64_t silentCentisecondsSkipped = 0;

	// [EXPERIMENTAL] token-level timestamps with DTW: resolve the alignment heads of
	// the model once, before the first window. An empty list disables the feature.
	bool dtwEnabled = false;
	if( params.flag( eFullParamsFlags::TokenTimestamps ) )
	{
		dtwHeads.clear();
		lastLanguage = params.language;
		if( alignmentHeads( model.parameters, dtwHeads ) )
		{
			dtwEnabled = true;
			context.setupDtwCapture( std::vector<std::pair<uint32_t, uint32_t>>( dtwHeads ) );
		}
		else
			logWarning( u8"%s: no alignment-heads preset matches this model, DTW timestamps are disabled", __func__ );
	}

	if( params.flag( eFullParamsFlags::NoContext ) )
	{
		CHECK( context.clearState() );
	}

	Fallback::History history;
	while( true )
	{
		if( nullptr != progress.pfn )
		{
			const int pos = seek - seek_start;
			const int total = seek_end - seek_start;
			const double percentage = (double)pos / (double)total;
			auto cb = profiler.cpuBlock( eCpuBlock::Callbacks );
			CHECK( progress.pfn( percentage, this, progress.pv ) );
		}

		if( seek + 100 >= seek_end )
			break;

		if( nullptr != params.encoder_begin_callback )
		{
			auto cb = profiler.cpuBlock( eCpuBlock::Callbacks );
			HRESULT hr = params.encoder_begin_callback( this, params.encoder_begin_callback_user_data );
			if( FAILED( hr ) )
				return hr;
			if( hr != S_OK )
			{
				stoppedPrematurely = true;
				break;
			}
		}

		// Measure only a complete PCM window. Resident buffers are checked directly;
		// streamers provide the same evidence from their cached 10 ms PCM chunks.
		// Any unavailable or incomplete range fails open and is decoded normally.
		AudioWindowEvidence::WindowStats evidence;
		int evidenceAdvance = 0;
		if( pcm != nullptr && pcmSamples > 0 )
		{
			const auto window = AudioWindowEvidence::range( seek, seek_end, pcmSamples, WHISPER_CHUNK_SIZE );
			if( window.valid )
			{
				evidence = AudioWindowEvidence::measure( pcm + window.sampleStart, window.sampleCount );
				if( evidence.valid )
					evidenceAdvance = window.advanceCentiseconds;
			}
		}
		else if( seek >= 0 && seek_end > seek )
		{
			const int advance = std::min( 100 * WHISPER_CHUNK_SIZE, seek_end - seek );
			if( advance > 0 )
			{
				const HRESULT evidenceHr = mel.measurePcmWindow( static_cast<size_t>( seek ),
					static_cast<size_t>( advance ), evidence );
				if( SUCCEEDED( evidenceHr ) && evidence.valid )
					evidenceAdvance = advance;
				else if( FAILED( evidenceHr ) )
					logWarningHr( evidenceHr, u8"measure streamed PCM window" );
			}
		}

		if( evidenceAdvance > 0 && evidence.nearDigitalSilence() )
		{
			const int advance = evidenceAdvance;
			logDebug( u8"%s: confirmed near-digital-silence window %s to %s (peak %.3g, RMS %.3g); decode skipped",
				__func__, to_timestamp( seek ).c_str(), to_timestamp( seek + advance ).c_str(),
				evidence.peak, evidence.rms );
			prompt_past.clear();
			history = Fallback::History{};
			seek += advance;
			silentWindowsSkipped++;
			silentCentisecondsSkipped += advance;
			continue;
		}

		// encode audio features starting at offset seek
		CHECK( encode( mel, seek ) );

		// [EXPERIMENTAL] token-level timestamps with DTW: index of the first segment
		// which the current window will produce
		const size_t dtwFirstSegment = result_all.size();

		int n_past = 0;
		prompt.clear();

		// if we have already generated some text, use it as a prompt to condition the next generation
		if( !prompt_past.empty() )
		{
			int n_take = std::min( std::min( std::max( params.n_max_text_ctx, 0 ), model.parameters.n_text_ctx / 2 ), int( prompt_past.size() ) );

			prompt = { vocab.token_prev };
			prompt.insert( prompt.begin() + 1, prompt_past.end() - n_take, prompt_past.end() );

			prompt_past.clear();
			prompt_past.insert( prompt_past.end(), prompt.begin() + 1, prompt.end() );
		}

		prompt.insert( prompt.end(), prompt_init.begin(), prompt_init.end() );

		const std::vector<whisper_token> basePrompt = prompt;
		int seek_delta = 100 * WHISPER_CHUNK_SIZE;
		int result_len = 0;
		bool failed = false;
		bool has_ts = false; // have we already sampled a non-beg timestamp token for the current segment?

		// Greedy decoding first. When the result looks broken (repetition loop, very low confidence, or no
		// timestamps at all), decode the window again with sampling at a higher temperature, like whisper.cpp does.
		struct Attempt
		{
			std::vector<sTokenData> tokens;
			int resultLen = 0, seekDelta = 0;
			bool fresh = false;
			float temperature = 0;
		};
		Attempt best;
		bool haveBest = false;

		for( size_t attempt = 0; attempt < std::size( Fallback::temperatures ); attempt++ )
		{
		temperature = Fallback::temperatures[ attempt ];
		rng.seed( (uint32_t)( 1234 + attempt ) );
		prompt = attempt == 0 ? basePrompt : prompt_init;
		n_past = 0;
		seek_delta = 100 * WHISPER_CHUNK_SIZE;
		result_len = 0;
		tokens_cur.clear();
		failed = false;
		has_ts = false;

		{
			// Measure "Decode" profiler value, both CPU and GPU times
			auto prof = context.decodeProfiler();
			for( int i = 0, n_max = model.parameters.n_text_ctx / 2 - 4; i < n_max; i++ )
			{
				CHECK( decode( prompt.data(), prompt.size(), n_past, params.cpuThreads ) );

				n_past += (int)prompt.size();
				prompt.clear();

				// very basic greedy sampling strategy:
				//
				//   - always take the most probable token
				//
				// more sophisticated sampling strategies could be implemented here, but we keep it simple
				// feel free to experiment!
				//
				{
					auto p = profiler.cpuBlock( eCpuBlock::Sample );
					const sTokenData token = ( i == 0 ) ? sampleTimestamp( true ) : sampleBest();

					// timestamp token - update sliding window
					if( token.id > vocab.token_beg )
					{
						const int seek_delta_new = 2 * ( token.id - vocab.token_beg );

						// do not allow to go back in time
						if( has_ts && seek_delta > seek_delta_new && result_len < i )
							break;

						seek_delta = seek_delta_new;
						result_len = i + 1;
						has_ts = true;
					}

					// add it to the context
					prompt.push_back( token.id );
					tokens_cur.push_back( token );

					//{
					//    const auto tt = token.pt > 0.10 ? ctx->vocab.id_to_token[token.tid] : "[?]";
					//    printf("%s: %10s %6d %6.3f '%s'\n", __func__, tt.c_str(), token.id, token.pt, ctx->vocab.id_to_token[token.id].c_str());
					//}

					// end of segment
					if( token.id == vocab.token_eot ||                  // end of text token
						( params.max_tokens > 0 && i >= params.max_tokens ) || // max tokens per segment reached
						( has_ts && seek + seek_delta + 100 >= seek_end )     // end of audio reached
						)
					{
						if( result_len == 0 )
						{
							if( seek + seek_delta + 100 >= seek_end )
								result_len = i + 1;
							else
							{
								failed = true;
								break;
							}
						}

						if( params.flag( eFullParamsFlags::SingleSegment ) )
						{
							result_len = i + 1;
							seek_delta = 100 * WHISPER_CHUNK_SIZE;
						}

						break;
					}
				}

				// sometimes, the decoding can get stuck in a repetition loop
				// this is a simple strategy to avoid such cases - we simply flag the decoding as failed and advance
				// the sliding window by 1 second
				if( i == n_max - 1 && ( result_len == 0 || seek_delta < 100 * WHISPER_CHUNK_SIZE / 2 ) )
				{
					failed = true;
					break;
				}
			}
		}
		if( failed || seek_delta <= 0 || result_len <= 0 )
		{
			logDebug( u8"%s: attempt %zu at %d cs missing a usable timestamp", __func__, attempt + 1, seek );
			continue;
		}
		std::vector<int> textIds;
		double sumLog = 0;
		for( int k = 0; k < result_len; ++k )
		{
			const auto& token = tokens_cur[k];
			if( token.id >= vocab.token_eot ) continue;
			textIds.push_back( token.id );
			sumLog += std::log( std::max( 1e-9, (double)token.p ) );
		}
		const double score = textIds.empty() ? 0.0 : sumLog / textIds.size();
		const bool loop = history.suspect( textIds );
		if( loop || Fallback::isBadDecode( textIds, score ) )
		{
			logDebug( u8"%s: reject at %d cs, attempt %zu T=%g loop=%d logp=%g entropy=%g", __func__, seek,
				attempt + 1, temperature, (int)loop, score, Fallback::entropy( textIds ) );
			continue;
		}
		const bool nearRepeat = history.accept( textIds );
		if( nearRepeat )
			logDebug( u8"%s: near-repeat across adjacent audio windows; preserving output and clearing prompt history", __func__ );
		best.tokens = tokens_cur;
		best.resultLen = result_len;
		best.seekDelta = seek_delta;
		best.temperature = temperature;
		best.fresh = attempt != 0 || textIds.empty() || nearRepeat;
		haveBest = true;
		break;
		}	// attempts
		temperature = 0;

		if( !haveBest )
		{
			const int uncertainEnd = static_cast<int>( std::min<int64_t>(
				static_cast<int64_t>( seek ) + 100, seek_end ) );
			if( uncertainEnd > seek )
			{
				const int64_t beginTicks = static_cast<int64_t>( seek ) * 100'000 + mediaTimeOffset;
				const int64_t endTicks = static_cast<int64_t>( uncertainEnd ) * 100'000 + mediaTimeOffset;
				if( beginTicks >= 0 && endTicks > beginTicks )
				{
					UncertainIntervals::record( uncertainIntervals,
						static_cast<uint64_t>( beginTicks ), static_cast<uint64_t>( endTicks ) );
					logWarning( u8"%s: retries exhausted; marked uncertain audio interval %s to %s",
						__func__, to_timestamp( seek ).c_str(), to_timestamp( uncertainEnd ).c_str() );
				}
			}
			prompt_past.clear();
			history = Fallback::History{};
			seek = uncertainEnd;
			continue;
		}
		tokens_cur = best.tokens;
		result_len = best.resultLen;
		seek_delta = best.seekDelta;

		// shrink down to result_len
		tokens_cur.resize( result_len );

		// Text sampled at a high temperature is a poor prompt for the next window
		if( best.fresh || best.temperature > 0.5f || params.flag( eFullParamsFlags::NoContext ) )
			prompt_past.clear();
		else
			for( const auto& r : tokens_cur )
				prompt_past.push_back( r.id );

		// store the text from this iteration
		if( !tokens_cur.empty() )
		{
			int i0 = 0;
			int t0 = seek + 2 * ( tokens_cur.front().tid - vocab.token_beg );
			std::string text = "";

			for( int i = 0; i < (int)tokens_cur.size(); i++ )
			{
				//printf("%s: %18s %6.3f %18s %6.3f\n", __func__,
				//        ctx->vocab.id_to_token[tokens_cur[i].id].c_str(), tokens_cur[i].p,
				//        ctx->vocab.id_to_token[tokens_cur[i].tid].c_str(), tokens_cur[i].pt);
				if( params.flag( eFullParamsFlags::PrintSpecial ) || tokens_cur[ i ].id < vocab.token_eot )
					text += vocab.string( tokens_cur[ i ].id );

				if( tokens_cur[ i ].id > vocab.token_beg && !params.flag( eFullParamsFlags::SingleSegment ) )
				{
					const int t1 = seek + 2 * ( tokens_cur[ i ].tid - vocab.token_beg );
					if( !text.empty() )
					{
						const bool speedUp = params.flag( eFullParamsFlags::SpeedupAudio );
						const int tt0 = speedUp ? 2 * t0 : t0;
						const int tt1 = speedUp ? 2 * t1 : t1;

						if( params.flag( eFullParamsFlags::PrintRealtime ) )
						{
							if( params.flag( eFullParamsFlags::PrintTimestamps ) )
								logDebug( u8"[%s --> %s]  %s", to_timestamp( tt0 ).c_str(), to_timestamp( tt1 ).c_str(), text.c_str() );
							else
								logDebug( u8"%s", text.c_str() );
						}

						result_all.push_back( { tt0, tt1, text, {} } );
						for( int j = i0; j <= i; j++ )
							result_all.back().tokens.push_back( tokens_cur[ j ] );

						int n_new = 1;

						// The energy-based heuristic fills t0/t1 of the tokens; wrapSegment()
						// and the consumers use them even when the DTW timestamps are on,
						// which fill t_dtw on top (whisper.cpp does the same).
						if( params.flag( eFullParamsFlags::TokenTimestamps ) )
						{
							expComputeTokenLevelTimestamps( (int)result_all.size() - 1, params.thold_pt, params.thold_ptsum );
							if( params.max_len > 0 )
								n_new = wrapSegment( params.max_len );
						}
						if( nullptr != params.new_segment_callback )
						{
							auto cb = profiler.cpuBlock( eCpuBlock::Callbacks );
							HRESULT hr = params.new_segment_callback( this, n_new, params.new_segment_callback_user_data );
							if( FAILED( hr ) )
								return hr;
						}
					}
					text = "";
					while( i < (int)tokens_cur.size() && tokens_cur[ i ].id > vocab.token_beg )
						i++;
					i--;
					t0 = t1;
					i0 = i + 1;
				}
			}

			if( !text.empty() )
			{
				const int t1 = seek + seek_delta;

				const bool speedUp = params.flag( eFullParamsFlags::SpeedupAudio );
				const int tt0 = speedUp ? 2 * t0 : t0;
				const int tt1 = speedUp ? 2 * t1 : t1;

				if( params.flag( eFullParamsFlags::PrintRealtime ) )
				{
					if( params.flag( eFullParamsFlags::PrintTimestamps ) )
						logDebug( u8"[%s --> %s]  %s", to_timestamp( tt0 ).c_str(), to_timestamp( tt1 ).c_str(), text.c_str() );
					else
						logDebug( u8"%s", text.c_str() );
				}

				result_all.push_back( { tt0, tt1, text, {} } );
				for( int j = i0; j < (int)tokens_cur.size(); j++ )
					result_all.back().tokens.push_back( tokens_cur[ j ] );

				int n_new = 1;
				// The energy-based heuristic fills t0/t1 of the tokens; wrapSegment() and
				// the consumers use them even when the DTW timestamps are on, which fill
				// t_dtw on top (whisper.cpp does the same).
				if( params.flag( eFullParamsFlags::TokenTimestamps ) )
				{
					expComputeTokenLevelTimestamps( (int)result_all.size() - 1, params.thold_pt, params.thold_ptsum );
					if( params.max_len > 0 )
						n_new = wrapSegment( params.max_len );
				}
				if( nullptr != params.new_segment_callback )
				{
					auto cb = profiler.cpuBlock( eCpuBlock::Callbacks );
					HRESULT hr = params.new_segment_callback( this, n_new, params.new_segment_callback_user_data );
					if( FAILED( hr ) )
						return hr;
				}
			}
		}
		// [EXPERIMENTAL] token-level timestamps with DTW: align the text tokens of the
		// segments which this window produced with the audio of the window. The segments
		// are complete here, so the token sequence of the alignment decode is final.
		if( dtwEnabled )
		{
			const size_t countSegments = result_all.size() - dtwFirstSegment;
			if( countSegments > 0 )
			{
				// The audio frames of the window: half of the 10 ms samples, because one
				// frame of the spectrogram covers 20 ms of audio.
				const int nFrames = std::min( std::min( 100 * WHISPER_CHUNK_SIZE, seek_delta ), seek_end - seek ) / 2;
				computeDtwTimestamps( (int)dtwFirstSegment, (int)countSegments, seek, nFrames, params.cpuThreads );
			}
		}
		seek += seek_delta;
	}

	if( silentWindowsSkipped > 0 )
		logInfo( u8"%s: skipped %zu confirmed near-digital-silence window(s), %.2f seconds total",
			__func__, silentWindowsSkipped, static_cast<double>( silentCentisecondsSkipped ) / 100.0 );

	if( nullptr != progress.pfn && !stoppedPrematurely )
	{
		auto cb = profiler.cpuBlock( eCpuBlock::Callbacks );
		CHECK( progress.pfn( 1.0, this, progress.pv ) );
	}
	return S_OK;
}