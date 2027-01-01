#include "stdafx.h"
#include <dxgi1_4.h>
#include "WhisperModel.h"
#include "loaderUtils.h"
#include "audioConstants.h"
#include "ggmlQuants.h"
#include "CheckedTensorSize.h"
#include "ggufFile.h"
#include "TranscribeCppGguf.h"
#include <cmath>
#include <algorithm>
#include <cstdio>
#include "../D3D/createBuffer.h"
#include <atlcoll.h>
#include <atlstr.h>
#include "../Utils/GpuProfilerSimple.h"
#include "../Utils/CpuProfiler.h"
#include "../CPU/HybridLoader.h"
#include "../ML/Reshaper.h"
using namespace Whisper;
using namespace DirectCompute;

namespace
{
	struct ParamsAndMelHeader
	{
		sModelParams mp;
		uint32_t n_mel = 0, n_fft = 0;
	};

	enum struct ePostProcessing : uint8_t
	{
		None = 0,
		MakePanels = 1
	};

	struct PendingTensor
	{
		DirectCompute::Tensor* dest = nullptr;
		ePostProcessing postProcessing = ePostProcessing::None;

		PendingTensor() = default;
		PendingTensor( const PendingTensor& ) = default;
		PendingTensor( DirectCompute::Tensor& tensor, ePostProcessing pp = ePostProcessing::None ) :
			dest( &tensor ), postProcessing( pp ) { }

		// If you wonder why not reshape them after all tensors are loaded, doing that on the fly is faster because CPU and GPU work in parallel
		// In the current version, CPU reads data for a next tensor, while in the meantime GPU reshapes a previously loaded tensor.
		HRESULT postProcess( Reshaper& rs, eDataType dt )
		{
			// Block-quantized weights are computed natively via the plain (non-panel) matmul
			// shaders; the panel reshape shuffles individual floats and would destroy the
			// quant blocks, so it never applies to them.
			if( isQuantized( dt ) )
				return S_OK;
			switch( postProcessing )
			{
			case ePostProcessing::None:
				return S_OK;
			case ePostProcessing::MakePanels:
				if( gpuInfo().useReshapedMatMul() )
				{
					// GpuInfo structure says we should use that new method
					return rs.makePanels( *dest, dt );
				}
				else
				{
					// The feature ain't enabled on the current user's GPU
					return S_OK;
				}
			default:
				return E_UNEXPECTED;
			}
		}
	};

	void populateEncodeTensorsMap( CAtlMap<CStringA, PendingTensor>& map, int layersEnc, DirectCompute::ModelBuffers& tensors )
	{
		tensors.enc.layers.resize( layersEnc );

		CStringA tempString;
		// Encoder tensors
		auto& enc = tensors.enc;

		map[ "encoder.positional_embedding" ] = enc.positionalEmbedding;
		map[ "encoder.conv1.weight" ] = enc.conv1.w;
		map[ "encoder.conv1.bias" ] = enc.conv1.b;

		map[ "encoder.conv2.weight" ] = enc.conv2.w;
		map[ "encoder.conv2.bias" ] = enc.conv2.b;

		map[ "encoder.ln_post.weight" ] = enc.lnPost.w;
		map[ "encoder.ln_post.bias" ] = enc.lnPost.b;

		auto add = [ & ]( const char* name, int i, DirectCompute::Tensor& t, ePostProcessing pp = ePostProcessing::None )
		{
			tempString.Format( "encoder.blocks.%i.%s", i, name );
			map[ tempString ] = PendingTensor{ t, pp };
		};
		auto add2 = [ & ]( const char* name, int i, DirectCompute::TensorPair& t, ePostProcessing ppWeight = ePostProcessing::None, ePostProcessing ppBias = ePostProcessing::None )
		{
			tempString.Format( "encoder.blocks.%i.%s.weight", i, name );
			map[ tempString ] = PendingTensor{ t.w, ppWeight };
			tempString.Format( "encoder.blocks.%i.%s.bias", i, name );
			map[ tempString ] = PendingTensor{ t.b, ppBias };
		};

		for( int i = 0; i < layersEnc; i++ )
		{
			auto& gpu = enc.layers[ i ];
			add2( "mlp_ln", i, gpu.mlpLn );
			add2( "mlp.0", i, gpu.mlp0, ePostProcessing::MakePanels );
			add2( "mlp.2", i, gpu.mlp1, ePostProcessing::MakePanels );
			add2( "attn_ln", i, gpu.attnLn0 );
			add2( "attn.query", i, gpu.attnQuery, ePostProcessing::MakePanels );
			add( "attn.key.weight", i, gpu.attnKey, ePostProcessing::MakePanels );
			add2( "attn.value", i, gpu.attnValue, ePostProcessing::MakePanels );
			add2( "attn.out", i, gpu.attnLn1, ePostProcessing::MakePanels );
		}
	}

	void populateDecodeTensorsMap( CAtlMap<CStringA, PendingTensor>& map, int layersDec, DirectCompute::ModelBuffers& tensors, bool hybrid )
	{
		tensors.dec.layers.resize( layersDec );
		CStringA tempString;
		// Decoder tensors

		auto& dec = tensors.dec;
		if( !hybrid )
		{
			map[ "decoder.positional_embedding" ] = dec.positionalEmbedding;
			map[ "decoder.token_embedding.weight" ] = dec.tokenEmbedding;
			map[ "decoder.ln.weight" ] = dec.ln.w;
			map[ "decoder.ln.bias" ] = dec.ln.b;
		}

		auto add = [ & ]( const char* name, int i, DirectCompute::Tensor& t, ePostProcessing pp = ePostProcessing::None )
		{
			tempString.Format( "decoder.blocks.%i.%s", i, name );
			map[ tempString ] = PendingTensor{ t, pp };
		};
		auto add2 = [ & ]( const char* name, int i, DirectCompute::TensorPair& t, ePostProcessing ppWeight = ePostProcessing::None, ePostProcessing ppBias = ePostProcessing::None )
		{
			tempString.Format( "decoder.blocks.%i.%s.weight", i, name );
			map[ tempString ] = PendingTensor{ t.w, ppWeight };
			tempString.Format( "decoder.blocks.%i.%s.bias", i, name );
			map[ tempString ] = PendingTensor{ t.b, ppBias };
		};

		for( int i = 0; i < layersDec; i++ )
		{
			auto& gpu = dec.layers[ i ];
			add( "cross_attn.key.weight", i, gpu.crossAttnKey, ePostProcessing::MakePanels );
			add2( "cross_attn.value", i, gpu.crossAttnValue, ePostProcessing::MakePanels );
			if( hybrid )
				continue;

			add2( "mlp_ln", i, gpu.mlpLn );
			add2( "mlp.0", i, gpu.mlp0, ePostProcessing::MakePanels );
			add2( "mlp.2", i, gpu.mlp1, ePostProcessing::MakePanels );
			add2( "attn_ln", i, gpu.attnLn0 );
			add2( "attn.query", i, gpu.attnQuery );
			add( "attn.key.weight", i, gpu.attnKey );
			add2( "attn.value", i, gpu.attnValue );
			add2( "attn.out", i, gpu.attnLn1 );
			add2( "cross_attn_ln", i, gpu.crossAttnLn0 );
			add2( "cross_attn.query", i, gpu.crossAttnQuery );
			add2( "cross_attn.out", i, gpu.crossAttnLn1 );
		}
	}

	void populateTensorsMap( CAtlMap<CStringA, PendingTensor>& map, int layersEnc, int layersDec, DirectCompute::ModelBuffers& tensors, bool hybrid )
	{
		populateEncodeTensorsMap( map, layersEnc, tensors );
		populateDecodeTensorsMap( map, layersDec, tensors, hybrid );
	}

	struct sTensorHeader
	{
		int n_dims, length, ftype;
	};

	// compare signed int32 lanes for a <= b
	inline __m128i cmple( __m128i a, __m128i b )
	{
		__m128i i = _mm_min_epi32( a, b );
		return _mm_cmpeq_epi32( a, i );
	}

	inline bool allPositive( const std::array<int, 4>& ne )
	{
		const __m128i v = _mm_loadu_si128( ( const __m128i* )ne.data() );
		const __m128i le = cmple( v, _mm_setzero_si128() );
		return (bool)_mm_testz_si128( le, le );
	}

	inline const char* cstr( const CStringA& s ) { return s; }

	// Keep the large decoder embedding/logits matrix in FP16. Native quantized
	// projection performance is not yet demonstrated on the target GPU class.
	constexpr char c_tokenEmbeddingName[] = "decoder.token_embedding.weight";

	// token_embedding participates in both decoder input gathering and output projection.
	// Keep it in FP16 until native-quant performance is measured on the target GPUs.

	// Reusable scratch buffers for streaming tensor payloads.
	struct TensorLoadBuffers
	{
		std::vector<uint8_t> raw;		// raw on-disk bytes (f16/f32/quant blocks)
		std::vector<uint8_t> repacked;	// SoA bytes for native-quant GPU upload
		std::vector<uint16_t> fp16;		// dequantized fp16, for the types without a GPU shader
		// Extra video memory that expanding block-quantized weights to FP16 may still use, in bytes
		int64_t expandBudget = 0;
		int64_t expandedBytes = 0;
	};

	// The native quantized shaders read several buffers and do bit tricks for every weight, FP16 weights are faster
	// and also use the faster panel multiplication. Quantized weights are expanded to FP16 while the video memory allows that.
	// Set the environment variable WHISPER_EXPAND_QUANT=0 to keep them quantized.
	void initExpandBudget( TensorLoadBuffers& buf, ComLight::iReadStream* stm )
	{
		buf.expandBudget = 0;
		char env[ 8 ] = {};
		if( GetEnvironmentVariableA( "WHISPER_EXPAND_QUANT", env, sizeof( env ) ) && env[ 0 ] == '0' )
		{
			logDebug( u8"Quantized weights stay quantized, WHISPER_EXPAND_QUANT=0" );
			return;
		}
		int64_t modelBytes = 0;
		if( FAILED( stm->getLength( modelBytes ) ) )
			return;

		CComQIPtr<IDXGIDevice> dxgiDevice{ DirectCompute::device() };
		CComPtr<IDXGIAdapter> adapter;
		if( !dxgiDevice || FAILED( dxgiDevice->GetAdapter( &adapter ) ) )
			return;
		CComQIPtr<IDXGIAdapter3> adapter3{ adapter };
		DXGI_QUERY_VIDEO_MEMORY_INFO info = {};
		if( !adapter3 || FAILED( adapter3->QueryVideoMemoryInfo( 0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info ) ) )
			return;

		const int64_t freeBytes = info.Budget > info.CurrentUsage ? (int64_t)( info.Budget - info.CurrentUsage ) : 0;
		// The weights have to fit in their native size anyway, and the contexts need working memory: the encoder
		// activations, the key and value caches, the temporary buffers of the shaders
		constexpr int64_t reserve = 1536ll * 1024 * 1024;
		buf.expandBudget = std::max<int64_t>( 0, freeBytes - modelBytes - reserve );
		constexpr double mulMb = 1.0 / ( 1 << 20 );
		logDebug( u8"Free video memory %.0f MB, model file %.0f MB, quantized weights may grow by %.0f MB", mulMb * freeBytes, mulMb * modelBytes, mulMb * buf.expandBudget );
	}

	// Reads one tensor's payload from the stream and creates the GPU tensor `dest`.
	// dtOut receives the effective GPU data type (for the caller's postProcess step).
	HRESULT loadTensorPayload( ComLight::iReadStream* stm, int ftype, const std::array<int, 4>& ne,
		bool preferNativeQuant, DirectCompute::Tensor& dest, DirectCompute::eDataType& dtOut,
		TensorLoadBuffers& buf, int64_t& cbVram )
	{
		using namespace DirectCompute;
		const eGgmlType gt = (eGgmlType)ftype;
		switch( gt )
		{
		case eGgmlType::f32:
		case eGgmlType::f16:
		case eGgmlType::q4_0:
		case eGgmlType::q4_1:
		case eGgmlType::q5_0:
		case eGgmlType::q5_1:
		case eGgmlType::q8_0:
		case eGgmlType::q2_K:	// K-quants: loaded via dequant-to-fp16 (no native GPU shader)
		case eGgmlType::q3_K:
		case eGgmlType::q4_K:
		case eGgmlType::q5_K:
		case eGgmlType::q6_K:
			break;
		default:
			logError( u8"Unsupported tensor ggml type %i in model file", ftype );
			return E_INVALIDARG;
		}

		size_t nElements = 0;
		if( !WhisperDesktop::ModelLoading::checkedTensorElementCount( ne, nElements ) )
		{
			logError( u8"Invalid model file: tensor dimensions overflow the supported element count" );
			return DISP_E_OVERFLOW;
		}

		// Check quantized row shape and full tensor byte count before allocating or reading model-controlled data.
		const size_t blockSize = ggmlBlockSize( gt );
		const size_t typeSize = ggmlTypeSize( gt );
		if( 0 == blockSize || 0 == typeSize ||
			( ggmlIsQuantized( gt ) && 0 != ( (uint32_t)ne[ 0 ] % blockSize ) ) ||
			0 != nElements % blockSize )
		{
			logError( u8"Invalid model file: tensor dimensions do not match ggml type %i blocks", ftype );
			return E_INVALIDARG;
		}
		size_t rawBytes = 0;
		if( !WhisperDesktop::ModelLoading::checkedTensorByteCount( nElements, blockSize, typeSize, rawBytes ) )
			return DISP_E_OVERFLOW;
		if( rawBytes > UINT_MAX )
			return DISP_E_OVERFLOW;
		try { buf.raw.resize( rawBytes ); }
		catch( const std::bad_alloc& ) { return E_OUTOFMEMORY; }
		CHECK( readBytes( stm, buf.raw.data(), rawBytes ) );

		if( gt == eGgmlType::f32 )
		{
			dtOut = eDataType::FP32;
			CHECK( dest.createImmutable( dtOut, ne, buf.raw.data() ) );
			cbVram += (int64_t)rawBytes;
		}
		else if( gt == eGgmlType::f16 )
		{
			dtOut = eDataType::FP16;
			CHECK( dest.createImmutable( dtOut, ne, buf.raw.data() ) );
			cbVram += (int64_t)rawBytes;
		}
		else if( preferNativeQuant && ggmlHasNativeGpuQuant( gt ) &&
			( (int64_t)nElements * 2 - (int64_t)rawBytes > buf.expandBudget ) )
		{
			switch( gt )
			{
			case eGgmlType::q5_0: dtOut = eDataType::Q5_0; break;
			case eGgmlType::q8_0: dtOut = eDataType::Q8_0; break;
			case eGgmlType::q4_0: dtOut = eDataType::Q4_0; break;
			case eGgmlType::q4_1: dtOut = eDataType::Q4_1; break;
			case eGgmlType::q5_1: dtOut = eDataType::Q5_1; break;
			default: return E_UNEXPECTED;
			}
			const QuantGpuLayout layout = computeQuantGpuLayout( gt, nElements );
			try { buf.repacked.resize( layout.totalBytes ); }
			catch( const std::bad_alloc& ) { return E_OUTOFMEMORY; }
			repackQuantToGpu( gt, buf.raw.data(), nElements, buf.repacked.data() );
			CHECK( dest.createImmutableQuantized( dtOut, ne, buf.repacked.data(), layout.totalBytes ) );
			cbVram += (int64_t)layout.totalBytes;
		}
		else
		{
			// Dequantize to fp16: a quant type without a native GPU shader (the K-quants),
			// or a weight which fits in the video memory budget for the faster FP16 path.
			if( preferNativeQuant && ggmlHasNativeGpuQuant( gt ) )
			{
				const int64_t extra = (int64_t)nElements * 2 - (int64_t)rawBytes;
				buf.expandBudget -= extra;
				buf.expandedBytes += extra;
			}
			dtOut = eDataType::FP16;
			try { buf.fp16.resize( nElements ); }
			catch( const std::bad_alloc& ) { return E_OUTOFMEMORY; }
			dequantizeToFp16( gt, buf.raw.data(), buf.fp16.data(), nElements );
			CHECK( dest.createImmutable( dtOut, ne, buf.fp16.data() ) );
			cbVram += (int64_t)nElements * 2;
		}
		return S_OK;
	}

	// ---- GGUF helpers ----

	// Slaney mel scale (matches librosa / whisper's precomputed mel_filters).
	inline double hzToMelSlaney( double hz )
	{
		constexpr double f_sp = 200.0 / 3.0;
		constexpr double min_log_hz = 1000.0;
		const double min_log_mel = min_log_hz / f_sp;			// 15
		const double logstep = std::log( 6.4 ) / 27.0;
		if( hz < min_log_hz )
			return hz / f_sp;
		return min_log_mel + std::log( hz / min_log_hz ) / logstep;
	}
	inline double melToHzSlaney( double mel )
	{
		constexpr double f_sp = 200.0 / 3.0;
		constexpr double min_log_hz = 1000.0;
		const double min_log_mel = min_log_hz / f_sp;
		const double logstep = std::log( 6.4 ) / 27.0;
		if( mel < min_log_mel )
			return f_sp * mel;
		return min_log_hz * std::exp( logstep * ( mel - min_log_mel ) );
	}

	// Reconstruct whisper's mel filter bank [n_mels x (1+FFT_SIZE/2)], row-major (mel-major),
	// matching librosa.filters.mel(sr=16000, n_fft=400, n_mels). GGUF has no standard slot
	// for the filters, so we compute the deterministic standard bank.
	void computeWhisperMelFilters( int n_mels, std::vector<float>& out )
	{
		const int nBins = 1 + (int)FFT_SIZE / 2;			// 201
		const double sr = (double)SAMPLE_RATE;
		out.assign( (size_t)n_mels * nBins, 0.0f );

		const double melMin = hzToMelSlaney( 0.0 );
		const double melMax = hzToMelSlaney( sr / 2.0 );
		std::vector<double> hz( n_mels + 2 );
		for( int i = 0; i < n_mels + 2; i++ )
		{
			const double mel = melMin + ( melMax - melMin ) * i / ( n_mels + 1 );
			hz[ i ] = melToHzSlaney( mel );
		}
		for( int m = 0; m < n_mels; m++ )
		{
			const double lo = hz[ m ], ctr = hz[ m + 1 ], hi = hz[ m + 2 ];
			const double enorm = 2.0 / ( hi - lo );			// slaney normalization
			for( int k = 0; k < nBins; k++ )
			{
				const double f = (double)k * sr / (double)FFT_SIZE;	// fft bin frequency
				const double lower = ( f - lo ) / ( ctr - lo );
				const double upper = ( hi - f ) / ( hi - ctr );
				double w = std::min( lower, upper );
				if( w < 0 ) w = 0;
				out[ (size_t)m * nBins + k ] = (float)( w * enorm );
			}
		}
	}

	// transcribe.cpp exports the exact Whisper frontend beside the weights. Prefer that
	// filterbank over reconstructing it, and reject incompatible frontend settings rather
	// than silently transcribing with a different mel transform.
	HRESULT loadGgufMelFilterbank( const GgufFile& gguf, ComLight::iReadStream* stm, int nMel, Filters& filters )
	{
		const GgufTensor* bank = gguf.findTensor( "frontend.mel_filterbank" );
		filters.n_mel = (uint32_t)nMel;
		filters.n_fft = 1 + FFT_SIZE / 2;
		if( nullptr == bank )
		{
			computeWhisperMelFilters( nMel, filters.data );
			return S_OK;
		}

		const size_t nBins = 1 + FFT_SIZE / 2;
		if( bank->nDims != 2 || bank->ne[ 0 ] != (int64_t)nBins || bank->ne[ 1 ] != nMel )
		{
			logError( u8"GGUF frontend.mel_filterbank has incompatible dimensions" );
			return E_INVALIDARG;
		}
		const eGgmlType type = (eGgmlType)bank->ggmlType;
		if( type != eGgmlType::f32 && type != eGgmlType::f16 )
		{
			logError( u8"GGUF frontend.mel_filterbank must be F16 or F32" );
			return E_INVALIDARG;
		}

		const size_t elements = nBins * (size_t)nMel;
		const size_t bytes = ggmlTensorBytes( type, elements );
		std::vector<uint8_t> raw;
		try { raw.resize( bytes ); }
		catch( const std::bad_alloc& ) { return E_OUTOFMEMORY; }

		if( bank->offset > (uint64_t)( INT64_MAX - gguf.dataOffset ) )
			return DISP_E_OVERFLOW;
		CHECK( stm->seek( gguf.dataOffset + (int64_t)bank->offset, ComLight::eSeekOrigin::Begin ) );
		CHECK( readBytes( stm, raw.data(), bytes ) );

		filters.data.resize( elements );
		dequantizeToFp32( type, raw.data(), filters.data.data(), elements );
		return S_OK;
	}

	HRESULT validateTranscribeCppFrontend( const GgufFile& gguf, int nMel )
	{
		auto checkInt = [ & ]( const char* key, int64_t expected ) -> HRESULT
		{
			const GgufValue* value = gguf.find( key );
			if( nullptr == value )
				return S_OK;
			if( !value->isInt() || value->i != expected )
			{
				logError( u8"Unsupported GGUF frontend setting %s", key );
				return E_INVALIDARG;
			}
			return S_OK;
		};
		auto checkString = [ & ]( const char* key, const char* expected ) -> HRESULT
		{
			const GgufValue* value = gguf.find( key );
			if( nullptr == value )
				return S_OK;
			if( value->type != eGgufType::str || value->str != expected )
			{
				logError( u8"Unsupported GGUF frontend setting %s", key );
				return E_INVALIDARG;
			}
			return S_OK;
		};
		auto checkFloat = [ & ]( const char* key, double expected ) -> HRESULT
		{
			const GgufValue* value = gguf.find( key );
			if( nullptr == value )
				return S_OK;
			if( !value->isFloat() || std::abs( value->f - expected ) > 1e-9 )
			{
				logError( u8"Unsupported GGUF frontend setting %s", key );
				return E_INVALIDARG;
			}
			return S_OK;
		};

		CHECK( checkInt( "stt.frontend.num_mels", nMel ) );
		CHECK( checkInt( "stt.frontend.sample_rate", SAMPLE_RATE ) );
		CHECK( checkInt( "stt.frontend.n_fft", FFT_SIZE ) );
		CHECK( checkInt( "stt.frontend.win_length", FFT_SIZE ) );
		CHECK( checkInt( "stt.frontend.hop_length", FFT_STEP ) );
		CHECK( checkInt( "stt.frontend.center", 1 ) );
		CHECK( checkFloat( "stt.frontend.dither", 0.0 ) );
		CHECK( checkFloat( "stt.frontend.pre_emphasis", 0.0 ) );
		CHECK( checkString( "stt.frontend.type", "mel" ) );
		CHECK( checkString( "stt.frontend.window", "hann_periodic" ) );
		CHECK( checkString( "stt.frontend.normalize", "whisper_logmel" ) );
		CHECK( checkString( "stt.frontend.pad_mode", "reflect" ) );
		CHECK( checkString( "stt.frontend.mel_norm", "slaney" ) );
		return S_OK;
	}

	bool isGgufIntegerType( eGgufType type )
	{
		switch( type )
		{
		case eGgufType::u8: case eGgufType::i8:
		case eGgufType::u16: case eGgufType::i16:
		case eGgufType::u32: case eGgufType::i32:
		case eGgufType::u64: case eGgufType::i64:
			return true;
		default:
			return false;
		}
	}

	HRESULT loadGgufTokenIdArray( const GgufFile& gguf, const char* key, int vocabSize, std::vector<int>& output )
	{
		const GgufValue* value = gguf.find( key );
		if( nullptr == value )
			return S_OK;
		if( value->type != eGgufType::array || !isGgufIntegerType( value->elemType ) ||
			value->numArray.size() > (size_t)vocabSize )
		{
			logError( u8"GGUF token metadata %s is not a valid integer array", key );
			return E_INVALIDARG;
		}

		std::vector<int> parsed;
		try { parsed.reserve( value->numArray.size() ); }
		catch( const std::bad_alloc& ) { return E_OUTOFMEMORY; }
		for( double item : value->numArray )
		{
			if( !std::isfinite( item ) || std::floor( item ) != item || item < 0 || item >= vocabSize )
			{
				logError( u8"GGUF token metadata %s contains an out-of-range token ID", key );
				return E_INVALIDARG;
			}
			parsed.push_back( (int)item );
		}
		std::sort( parsed.begin(), parsed.end() );
		parsed.erase( std::unique( parsed.begin(), parsed.end() ), parsed.end() );
		output = std::move( parsed );
		return S_OK;
	}

	HRESULT validateGgufSpecialTokens( const GgufFile& gguf, const Vocabulary& vocab )
	{
		SpecialTokens tokens{};
		vocab.getSpecialTokens( tokens );
		const struct { const char* key; int id; } checks[] =
		{
			{ "stt.whisper.decoder_start_token_id", tokens.TranscriptionStart },
			{ "stt.whisper.sot_token_id", tokens.TranscriptionStart },
			{ "stt.whisper.no_timestamps_token_id", tokens.Not },
			{ "stt.whisper.prev_sot_token_id", tokens.PreviousWord },
			{ "stt.whisper.transcribe_token_id", tokens.TaskTranscribe },
			{ "stt.whisper.translate_token_id", tokens.TaskTranslate },
		};
		for( const auto& check : checks )
		{
			const GgufValue* value = gguf.find( check.key );
			if( nullptr != value && ( !value->isInt() || value->i != check.id ) )
			{
				logError( u8"GGUF Whisper special token %s does not match this decoder", check.key );
				return E_INVALIDARG;
			}
		}
		return S_OK;
	}

	// Derive whisper hyperparameters from the GGUF tensor shapes (robust to any metadata
	// convention), with optional metadata overrides. whisper always uses head_dim 64.
	HRESULT inferGgufHparams( const GgufFile& gguf, Whisper::sModelParams& p )
	{
		// Native Whisper GGUFs use canonical names; transcribe.cpp GGUFs use enc./dec. aliases.
		const GgufTensor* tokEmb = gguf.findTensor( "decoder.token_embedding.weight" );
		if( nullptr == tokEmb ) tokEmb = gguf.findTensor( "dec.token_embd.weight" );
		const GgufTensor* conv1 = gguf.findTensor( "encoder.conv1.weight" );
		if( nullptr == conv1 ) conv1 = gguf.findTensor( "enc.conv.0.weight" );
		const GgufTensor* encPos = gguf.findTensor( "encoder.positional_embedding" );
		if( nullptr == encPos ) encPos = gguf.findTensor( "enc.pos_emb.weight" );
		const GgufTensor* decPos = gguf.findTensor( "decoder.positional_embedding" );
		if( nullptr == decPos ) decPos = gguf.findTensor( "dec.pos_emb.weight" );
		if( nullptr == tokEmb || nullptr == conv1 || nullptr == encPos || nullptr == decPos )
		{
			logError( u8"GGUF model is missing required whisper tensors (token_embedding / conv1 / positional_embedding)" );
			return E_INVALIDARG;
		}

		p.n_text_state = (int)tokEmb->ne[ 0 ];
		p.n_vocab = (int)tokEmb->ne[ 1 ];
		p.n_mels = (int)conv1->ne[ 1 ];
		p.n_audio_state = (int)encPos->ne[ 0 ];
		p.n_audio_ctx = (int)encPos->ne[ 1 ];
		p.n_text_ctx = (int)decPos->ne[ 1 ];

		int encLayers = 0, decLayers = 0, idx = 0;
		for( const GgufTensor& t : gguf.tensors )
		{
			const std::string canonical = GgufCompat::canonicalTensorName( t.name );
			if( 1 == sscanf_s( canonical.c_str(), "encoder.blocks.%d.", &idx ) )
				encLayers = std::max( encLayers, idx + 1 );
			else if( 1 == sscanf_s( canonical.c_str(), "decoder.blocks.%d.", &idx ) )
				decLayers = std::max( decLayers, idx + 1 );
		}
		p.n_audio_layer = encLayers;
		p.n_text_layer = decLayers;
		if( p.n_audio_state <= 0 || p.n_text_state <= 0 )
		{
			logError( u8"GGUF model has implausible whisper dimensions" );
			return E_INVALIDARG;
		}
		p.n_audio_head = p.n_audio_state / 64;
		p.n_text_head = p.n_text_state / 64;
		p.f16 = 1;

		// Optional metadata overrides (documented whisper.* keys), if present.
		int64_t v;
		if( gguf.getInt( "whisper.mel_bins", v ) )
		{
			if( v <= 0 || v > N_MEL_MAX )
			{
				logError( u8"GGUF metadata contains an invalid whisper.mel_bins value" );
				return E_INVALIDARG;
			}
			p.n_mels = (int)v;
		}
		if( gguf.getInt( "whisper.vocab_size", v ) )
		{
			// The metadata must never advertise more tokens than the embedding
			// tensor actually contains; downstream logits indexing uses n_vocab.
			if( v <= 0 || v > tokEmb->ne[ 1 ] || v > (std::numeric_limits<int>::max)() )
			{
				logError( u8"GGUF metadata whisper.vocab_size exceeds the token embedding tensor" );
				return E_INVALIDARG;
			}
			p.n_vocab = (int)v;
		}

		if( p.n_audio_layer <= 0 || p.n_text_layer <= 0 || p.n_audio_head <= 0 || p.n_text_head <= 0 ||
			p.n_vocab <= 0 || p.n_text_state <= 0 || p.n_audio_state <= 0 )
		{
			logError( u8"GGUF model has implausible whisper dimensions" );
			return E_INVALIDARG;
		}
		if( p.n_mels <= 0 || p.n_mels > N_MEL_MAX )
		{
			logError( u8"Unsupported mel-filterbank size %i (max %u)", p.n_mels, (uint32_t)N_MEL_MAX );
			return E_INVALIDARG;
		}
		return S_OK;
	}
}

class WhisperModel::CallbacksImpl : public CpuCompute::iLoaderProgressSink
{
	sLoadModelCallbacks lmcb;
	int64_t fileSize;

	HRESULT gotBytes( int64_t cb ) override final
	{
		if( nullptr != lmcb.cancel )
		{
			HRESULT hr = lmcb.cancel( lmcb.pv );
			CHECK( hr );
			if( S_OK != hr )
				return HRESULT_FROM_WIN32( ERROR_CANCELLED );
		}

		if( nullptr != lmcb.progress )
		{
			postponedBytes -= cb;
			assert( postponedBytes >= 0 );
			int64_t pos = fileSize - postponedBytes;
			const double progressVal = (double)pos / (double)fileSize;
			HRESULT hr = lmcb.progress( progressVal, lmcb.pv );
			CHECK( hr );
		}
		return S_OK;
	}
public:
	int64_t postponedBytes;

	CallbacksImpl()
	{
		lmcb.progress = nullptr;
		lmcb.cancel = nullptr;
		lmcb.pv = nullptr;
		fileSize = 0;
		postponedBytes = 0;
	}

	HRESULT initialize( ComLight::iReadStream* stm, const sLoadModelCallbacks* rsi )
	{
		if( nullptr == rsi )
			return S_OK;
		lmcb = *rsi;
		if( nullptr != lmcb.progress )
			CHECK( stm->getLength( fileSize ) );
		return S_OK;
	}

	HRESULT call( ComLight::iReadStream* stm )
	{
		if( nullptr != lmcb.cancel )
		{
			HRESULT hr = lmcb.cancel( lmcb.pv );
			CHECK( hr );
			if( S_OK != hr )
				return HRESULT_FROM_WIN32( ERROR_CANCELLED );
		}

		if( nullptr != lmcb.progress )
		{
			int64_t pos;
			CHECK( stm->getPosition( pos ) );
			pos -= postponedBytes;
			const double progressVal = (double)pos / (double)fileSize;
			HRESULT hr = lmcb.progress( progressVal, lmcb.pv );
			CHECK( hr );
		}
		return S_OK;
	}
};

HRESULT WhisperModel::loadGpu( ComLight::iReadStream* stm, CallbacksImpl& callbacks )
{
	CAtlMap<CStringA, PendingTensor> map;
	populateTensorsMap( map, parameters.n_audio_layer, parameters.n_text_layer, tensors, false );

	DirectCompute::Reshaper reshape;

	TensorLoadBuffers loadBuffers;
	initExpandBudget( loadBuffers, stm );
	size_t countLoaded = 0;
	CStringA name;
	int64_t cb = 0;
	while( true )
	{
		CHECK( callbacks.call( stm ) );

		sTensorHeader header;
		HRESULT hr = readStruct( stm, header );
		if( hr == E_EOF )
			break;
		if( FAILED( hr ) )
			return hr;
		if( header.n_dims < 1 || header.n_dims > 3 )
			return E_INVALIDARG;
		// Tensor names are short identifiers (for example "encoder.blocks.0.attn.query.weight").
		// Reject negative or implausibly large lengths before CStringA allocates from file data.
		if( header.length <= 0 || header.length > 1024 )
			return E_INVALIDARG;

		std::array<int, 4> ne = { 1, 1, 1, 1 };
		CHECK( readBytes( stm, ne.data(), header.n_dims * 4 ) );
		if( !allPositive( ne ) )
			return E_INVALIDARG;

		char* nameBuffer = name.GetBufferSetLength( header.length );
		hr = readBytes( stm, nameBuffer, header.length );
		name.ReleaseBuffer();
		if( FAILED( hr ) )
			return hr;

		auto p = map.Lookup( name );
		if( nullptr == p )
		{
			logError( u8"%s: unknown tensor '%s' in model file", __func__, cstr( name ) );
			return E_INVALIDARG;
		}

		DirectCompute::eDataType dt;
		const bool preferNativeQuant = ( 0 != name.Compare( c_tokenEmbeddingName ) );
		CHECK( loadTensorPayload( stm, header.ftype, ne, preferNativeQuant, *p->m_value.dest, dt, loadBuffers, cb ) );
		CHECK( p->m_value.postProcess( reshape, dt ) );
		countLoaded++;
	}

	if( countLoaded != map.GetCount() )
	{
		logError( u8"Not all tensors loaded from model file - expected %zu, got %zu", map.GetCount(), countLoaded );
		return E_INVALIDARG;
	}

	constexpr double mulMb = 1.0 / ( 1 << 20 );
	logDebug( u8"Loaded %zu GPU tensors, %g MB VRAM", countLoaded, mulMb * cb );
	if( loadBuffers.expandedBytes > 0 )
		logDebug( u8"%g MB of that is quantized weights expanded to FP16 for speed", mulMb * loadBuffers.expandedBytes );
	return S_OK;
}

#if BUILD_HYBRID_VERSION
HRESULT WhisperModel::loadHybrid( ComLight::iReadStream* stm, CallbacksImpl& callbacks )
{
	CAtlMap<CStringA, PendingTensor> map;
	populateTensorsMap( map, parameters.n_audio_layer, parameters.n_text_layer, tensors, true );
	DirectCompute::Reshaper reshape;
	CpuCompute::HybridLoader loader( shared->hybridTensors, parameters.n_text_layer );

	TensorLoadBuffers loadBuffers;
	initExpandBudget( loadBuffers, stm );
	size_t countLoaded = 0;
	CStringA name;
	int64_t cb = 0;
	while( true )
	{
		CHECK( callbacks.call( stm ) );

		sTensorHeader header;
		HRESULT hr = readStruct( stm, header );
		if( hr == E_EOF )
			break;
		if( FAILED( hr ) )
			return hr;
		if( header.n_dims < 1 || header.n_dims > 3 )
			return E_INVALIDARG;
		if( header.length <= 0 || header.length > 1024 )
			return E_INVALIDARG;

		std::array<int, 4> ne = { 1, 1, 1, 1 };
		CHECK( readBytes( stm, ne.data(), header.n_dims * 4 ) );
		if( !allPositive( ne ) )
			return E_INVALIDARG;

		char* nameBuffer = name.GetBufferSetLength( header.length );
		hr = readBytes( stm, nameBuffer, header.length );
		name.ReleaseBuffer();
		if( FAILED( hr ) )
			return hr;

		auto p = map.Lookup( name );
		if( nullptr == p )
		{
			HRESULT hr = loader.setupTensor( name, header.n_dims, header.ftype, ne, stm, callbacks.postponedBytes );
			if( hr == S_OK )
				continue;
			logError( u8"%s: unknown tensor '%s' in model file", __func__, cstr( name ) );
			return E_INVALIDARG;
		}

		DirectCompute::eDataType dt;
		const bool preferNativeQuant = ( 0 != name.Compare( c_tokenEmbeddingName ) );
		CHECK( loadTensorPayload( stm, header.ftype, ne, preferNativeQuant, *p->m_value.dest, dt, loadBuffers, cb ) );
		CHECK( p->m_value.postProcess( reshape, dt ) );
		countLoaded++;
	}

	if( countLoaded != map.GetCount() )
	{
		logError( u8"Not all tensors loaded from model file - expected %zu, got %zu", map.GetCount(), countLoaded );
		return E_INVALIDARG;
	}

	constexpr double mulMb = 1.0 / ( 1 << 20 );
	logDebug( u8"Loaded %zu GPU tensors, %g MB VRAM", countLoaded, mulMb * cb );
	if( loadBuffers.expandedBytes > 0 )
		logDebug( u8"%g MB of that is quantized weights expanded to FP16 for speed", mulMb * loadBuffers.expandedBytes );

	CHECK( loader.completeLoad( stm, callbacks ) );
	return S_OK;
}
#endif

HRESULT WhisperModel::loadGguf( ComLight::iReadStream* stm, CallbacksImpl& callbacks, bool hybrid )
{
	GgufFile gguf;
	CHECK( gguf.parse( stm, true ) );	// the 4-byte magic was already consumed by load()

	// Hyperparameters — inferred from the tensor shapes (+ optional metadata overrides).
	CHECK( inferGgufHparams( gguf, parameters ) );

	// Vocabulary from the GGUF tokenizer metadata.
	const std::vector<std::string>* toks = gguf.getStringArray( "tokenizer.ggml.tokens" );
	if( nullptr == toks )
	{
		logError( u8"GGUF model has no 'tokenizer.ggml.tokens' metadata; cannot build vocabulary" );
		return E_INVALIDARG;
	}
	if( !GgufCompat::acceptsWhisperTokenCount( toks->size(), parameters.n_vocab ) )
	{
		logError( u8"GGUF tokenizer has %zu tokens, incompatible with the model vocabulary size %i", toks->size(), parameters.n_vocab );
		return E_INVALIDARG;
	}
	if( toks->size() < (size_t)parameters.n_vocab )
		logDebug( u8"GGUF tokenizer has %zu tokens, model has %i: only trailing timestamp tokens are omitted", toks->size(), parameters.n_vocab );
	CHECK( shared->vocab.loadFromTokens( *toks, parameters.n_vocab ) );
	CHECK( validateGgufSpecialTokens( gguf, shared->vocab ) );
	CHECK( loadGgufTokenIdArray( gguf, "stt.whisper.suppress_tokens", parameters.n_vocab, shared->suppressTokens ) );
	CHECK( loadGgufTokenIdArray( gguf, "stt.whisper.begin_suppress_tokens", parameters.n_vocab, shared->beginSuppressTokens ) );

	// Some GGUF exporters omit this setting. transcribe.cpp exports carry the
	// standard Whisper generation metadata, whose default initial timestamp cap
	// is 50 tokens (1 s); older GGUFs retain the application's legacy value 100.
	const bool hasTranscribeCppMetadata = nullptr != gguf.find( "stt.whisper.decoder_start_token_id" );
	shared->maxInitialTimestampIndex = GgufCompat::defaultMaxInitialTimestampIndex( hasTranscribeCppMetadata );
	int64_t maxInitialTimestamp = 0;
	if( gguf.getInt( "stt.whisper.max_initial_timestamp_index", maxInitialTimestamp ) )
	{
		if( maxInitialTimestamp < 0 || maxInitialTimestamp > parameters.n_audio_ctx )
		{
			logError( u8"GGUF max_initial_timestamp_index is out of range" );
			return E_INVALIDARG;
		}
		shared->maxInitialTimestampIndex = (int)maxInitialTimestamp;
	}

	CHECK( validateTranscribeCppFrontend( gguf, parameters.n_mels ) );
	CHECK( loadGgufMelFilterbank( gguf, stm, parameters.n_mels, shared->filters ) );

	// GPU tensors — reuse the legacy name map + per-tensor loader; read each from the
	// GGUF data section by its offset.
	CAtlMap<CStringA, PendingTensor> map;
	populateTensorsMap( map, parameters.n_audio_layer, parameters.n_text_layer, tensors, hybrid );
#if BUILD_HYBRID_VERSION
	// In the hybrid implementation the decoder tensors that are not in the map above live in system RAM
	CpuCompute::HybridLoader hybridLoader( shared->hybridTensors, parameters.n_text_layer );
#endif

	DirectCompute::Reshaper reshape;
	TensorLoadBuffers loadBuffers;
	initExpandBudget( loadBuffers, stm );
	size_t countLoaded = 0;
	int64_t cb = 0;

	for( const GgufTensor& gt : gguf.tensors )
	{
		const std::string canonicalName = GgufCompat::canonicalTensorName( gt.name );
		CStringA name( canonicalName.c_str() );
		std::array<int, 4> ne = { (int)gt.ne[ 0 ], (int)gt.ne[ 1 ], (int)gt.ne[ 2 ], (int)gt.ne[ 3 ] };
		auto p = map.Lookup( name );
		if( nullptr == p )
		{
#if BUILD_HYBRID_VERSION
			if( hybrid )
			{
				if( !allPositive( ne ) || 1 != ne[ 3 ] )
					return E_INVALIDARG;
				if( gt.offset > (uint64_t)( INT64_MAX - gguf.dataOffset ) ) return DISP_E_OVERFLOW;
				CHECK( stm->seek( gguf.dataOffset + (int64_t)gt.offset, ComLight::eSeekOrigin::Begin ) );
				const HRESULT hr = hybridLoader.setupTensor( name, (int)gt.nDims, gt.ggmlType, ne, stm, callbacks.postponedBytes );
				CHECK( hr );
				continue;	// S_FALSE: not part of the whisper model (e.g. an embedded mel bank)
			}
#endif
			continue;	// not part of the whisper model (e.g. an embedded mel bank)
		}

		if( !allPositive( ne ) )
			return E_INVALIDARG;

		if( gt.offset > (uint64_t)( INT64_MAX - gguf.dataOffset ) ) return DISP_E_OVERFLOW;
		CHECK( stm->seek( gguf.dataOffset + (int64_t)gt.offset, ComLight::eSeekOrigin::Begin ) );

		DirectCompute::eDataType dt;
		const bool preferNativeQuant = ( 0 != name.Compare( c_tokenEmbeddingName ) );
		CHECK( loadTensorPayload( stm, gt.ggmlType, ne, preferNativeQuant, *p->m_value.dest, dt, loadBuffers, cb ) );
		CHECK( p->m_value.postProcess( reshape, dt ) );
		countLoaded++;
		CHECK( callbacks.call( stm ) );
	}

	if( countLoaded != map.GetCount() )
	{
		logError( u8"GGUF model is missing tensors - expected %zu, got %zu", map.GetCount(), countLoaded );
		return E_INVALIDARG;
	}
#if BUILD_HYBRID_VERSION
	if( hybrid )
		CHECK( hybridLoader.completeLoad( stm, callbacks ) );
#endif

	constexpr double mulMb = 1.0 / ( 1 << 20 );
	logDebug( u8"Loaded GGUF model: %zu GPU tensors, %g MB VRAM", countLoaded, mulMb * cb );
	if( loadBuffers.expandedBytes > 0 )
		logDebug( u8"%g MB of that is quantized weights expanded to FP16 for speed", mulMb * loadBuffers.expandedBytes );
	return S_OK;
}

HRESULT WhisperModel::load( ComLight::iReadStream* stm, bool hybrid, const sLoadModelCallbacks* callbacks )
{
	CpuProfiler cpuPerf;
	CallbacksImpl cb;
	CHECK( cb.initialize( stm, callbacks ) );
	// verify magic — dispatch to the GGUF path if it's a GGUF container.
	{
		uint32_t magic;
		CHECK( readStruct( stm, magic ) );
		if( magic == GgufFile::magic )
		{
			shared = std::make_shared<ModelShared>();
			DirectCompute::GpuProfilerSimple gpuProf;
			CHECK( gpuProf.create() );
			CHECK( loadGguf( stm, cb, hybrid ) );
			CHECK( gpuProf.time( loadTimeGpu ) );
			loadTimeCpu = cpuPerf.elapsed();
			return S_OK;
		}
		if( magic != 0x67676d6c )
		{
			logError( u8"Invalid model file, bad magic" );
			return E_INVALIDARG;
		}
	}

	shared = std::make_shared<ModelShared>();

	// hparams and MEL filters
	{
		ParamsAndMelHeader pmh;
		CHECK( readStruct( stm, pmh ) );
		parameters = pmh.mp;
		assert( parameters.n_text_state == parameters.n_audio_state );

		shared->filters.n_mel = pmh.n_mel;
		shared->filters.n_fft = pmh.n_fft;

		// The mel path is built for exactly FFT_SIZE (see the GGUF check above);
		// a header claiming another size would mis-size the filterbank (audit F28).
		if( pmh.n_fft != classicGgmlMelBinCount() || pmh.n_mel == 0 )
		{
			logError( u8"Unsupported MEL sizes: n_fft %u (expected %u), n_mel %u", pmh.n_fft, (uint32_t)classicGgmlMelBinCount(), pmh.n_mel );
			return E_INVALIDARG;
		}

		// The CPU mel-spectrogram path sizes std::array buffers to N_MEL_MAX and copies
		// exactly parameters.n_mels rows into the encoder input tensor. Guard both invariants.
		if( pmh.n_mel > N_MEL_MAX )
		{
			logError( u8"Unsupported mel-filterbank size %u (max %u). Rebuild with a larger N_MEL_MAX.", pmh.n_mel, (uint32_t)N_MEL_MAX );
			return E_INVALIDARG;
		}
		if( (int)pmh.n_mel != parameters.n_mels )
		{
			logError( u8"Model is inconsistent: MEL filter rows %u != hparams n_mels %i", pmh.n_mel, parameters.n_mels );
			return E_INVALIDARG;
		}

		const size_t len = (size_t)pmh.n_mel * pmh.n_fft;
		shared->filters.data.resize( len );
		CHECK( readBytes( stm, shared->filters.data.data(), len * 4 ) );

		const int64_t cb = len * 4;
		constexpr double mulKb = 1.0 / ( 1 << 10 );
		logDebug( u8"Loaded MEL filters, %.1f kb RAM", mulKb * cb );
	}
	CHECK( cb.call( stm ) );

	// Vocabulary
	CHECK( shared->vocab.load( stm, parameters.n_vocab ) );
	CHECK( cb.call( stm ) );

	DirectCompute::GpuProfilerSimple gpuProfiler;
	CHECK( gpuProfiler.create() );

	if( hybrid )
	{
#if BUILD_HYBRID_VERSION
		CHECK( loadHybrid( stm, cb ) )
#else
		return E_NOTIMPL;
#endif
	}
	else
		CHECK( loadGpu( stm, cb ) );

	CHECK( gpuProfiler.time( loadTimeGpu ) );
	loadTimeCpu = cpuPerf.elapsed();
	return S_OK;
}

HRESULT Whisper::WhisperModel::createClone( const WhisperModel& rsi )
{
	parameters = rsi.parameters;
	shared = rsi.shared;
	CHECK( tensors.createClone( rsi.tensors ) );
	return S_OK;
}

__m128i Whisper::WhisperModel::getMemoryUse() const
{
	size_t cb = shared->vocab.getMemoryUse();
	cb += vectorMemoryUse( shared->filters.data );
	__m128i v = _mm_cvtsi64_si128( (int64_t)cb );
	v = _mm_add_epi64( v, tensors.getMemoryUse() );
	return v;
}