#pragma once
#include "../ML/MlContext.h"
#include "MelInputTensor.h"
#include "KeyValueBuffers.h"
#include "sEncodeParams.h"
#include "DecoderInputBuffers.h"
#include "DecoderResultBuffer.h"
#include "../ML/TensorsArena.h"
#include "iSpectrogram.h"
#include "../Hybrid/HybridContext.h"
#include "DtwStaging.h"
#include <memory>
#include "WhisperModel.h"
#include <tuple>
#include <optional>

namespace DirectCompute
{
	struct TensorPair;
	struct ModelBuffers;

	class WhisperContext : public MlContext
	{
		struct Arenas
		{
			TensorsArena outer;
			TensorsArena layer;
			Arenas();
			__m128i getMemoryUse() const;
		};

		iTensorArena* currentArena = nullptr;
		Arenas arenas;

		// Specialized tensor arena for decoder layer outputs, with just a single tensor
		class DecoderLayerPool : public iTensorArena
		{
			PooledTensor result;
		public:
			Tensor tensor( eDataType type, const std::array<uint32_t, 4>& ne ) override final;
			void reset() override final { }
			__m128i getMemoryUse() const;
			void clear()
			{
				result.clear();
			}
			HRESULT zeroMemory()
			{
				return result.zeroMemory();
			}
		};

		DecoderLayerPool decPool;

		class ArenaRaii;

		MelInputTensor melInput;
		KeyValueBuffers kv, kvCross;
		DecoderInputBuffers decoderInput;
		DecoderResultBuffer decoderOutput;
		const ModelBuffers& gpuModel;
		// Whether to use the AMD "reshaped panels" matmul path. Cached from gpuInfo() at
		// construction, and forced to false for block-quantized models — their weights are
		// never reshaped into panels and are computed natively on the plain matmul path.
		bool reshapedMatMul = false;

		// ---- [EXPERIMENTAL] token-level timestamps with DTW, GPU side ----
		// When set, decodeLayer() copies the post-softmax cross-attention scores of the
		// alignment heads into a staging buffer, and decode() appends them to the
		// dtwScores vector of the current window.
		struct sDtwCaptureParams
		{
			// Sorted ( n_text_layer, n_head ) pairs from the alignment-heads preset of the model
			std::vector<std::pair<uint32_t, uint32_t>> heads;
			// Number of audio frames of the current window, at most n_audio_ctx of the model
			uint32_t M = 0;
			// True only while the alignment decode of a window is running; the generation
			// decodes must not touch the scores.
			bool capturing = false;

			uint32_t headsOfLayer( uint32_t layer ) const
			{
				uint32_t res = 0;
				for( const auto& h : heads )
				{
					if( h.first == layer )
						res++;
				}
				return res;
			}
		};
		sDtwCaptureParams dtwCapture;
		// Staging buffer for copying the scores from VRAM to system memory
		DirectCompute::DtwStagingBuffer dtwStaging;
#if BUILD_HYBRID_VERSION
		std::unique_ptr<HybridContext> hybridContext;
#endif
		struct sWhisperMel
		{
			uint32_t n_len;
			uint32_t n_mel;
			const std::vector<float>& data;
		};

		void createKeyValueBuffers( const sEncodeParams& encParams );
		// Set up the DTW score capture: alignment heads of the model's preset, and the
		// frame count of the window which is being decoded. An empty head list disables
		// the capture; beginDtwWindow() then becomes a no-op.
		
		// Start collecting the scores of a new window with `N` tokens and `M` audio
		// frames: clears and resizes the accumulated vector, and makes decodeLayer()
		// copy the alignment-head slabs of the scores tensor.
		
		// Copy the scores collected for the current window, and stop capturing.
		// The vector holds N * M * countHeads floats, ordered [ token ][ frame ][ head ].
		
		// Copy the alignment-head rows of one post-softmax scores tensor into dtwScores.
		struct sLayerDecParams;
		void captureDtwScores( const Tensor& KQ, const sLayerDecParams& ldp, size_t il );
		// Encoder methods
		Tensor convolutionAndGelu( const Tensor& mel, uint32_t n_ctx );
		Tensor encodeLayer( const Tensor& source, size_t index, uint32_t n_state, uint32_t n_head, uint32_t n_ctx );

		

		// Decoder methods
		Tensor decodeLayer( const Tensor& source, size_t index, const sLayerDecParams& ldp );

		// cur = add( mul( repeat( that.w, cur ), cur ), repeat( that.b, cur ) );
		void fmaRepeat( Tensor& cur, const TensorPair& that );

		Tensor createTensor( eDataType type, const std::array<uint32_t, 4>& ne ) override final;

	public:
	    // DTW window controls used by the transcription context.
	    void setupDtwCapture( std::vector<std::pair<uint32_t, uint32_t>>&& heads );
	    void beginDtwWindow( uint32_t N, uint32_t M );
	    void endDtwWindow( std::vector<float>& scores );
#if BUILD_BOTH_VERSIONS
		WhisperContext();
		~WhisperContext();
#else
		~WhisperContext() = default;
#endif
		WhisperContext( const Whisper::WhisperModel& wm, Whisper::ProfileCollection& pc );
		WhisperContext( const WhisperContext& ) = delete;

		Tensor encode( Whisper::iSpectrogram& spectrogram, const sEncodeParams& encParams );

		void decode( const int* tokens, const int n_tokens, const sDecodeParams& decParams, std::vector<float>& probs, int threads );

	// ---- [EXPERIMENTAL] token-level timestamps with DTW, GPU side ----
	// Accumulated post-softmax cross-attention scores of the current window,
	// [ token ][ frame ][ alignment head ], only filled between beginDtwWindow()
	// and endDtwWindow(), by the decode calls of the alignment pass.
	std::vector<float> dtwScores;
	// Number of tokens of the window which is being aligned
	uint32_t dtwTokens = 0;


		static WhisperContext& current();

		// Create a RAII object which measures both CPU and GPU time for the complete runFull() method
		decltype( auto ) completeProfiler()
		{
			return std::make_tuple(
				profiler.cpuBlock( Whisper::eCpuBlock::Run ),
				profiler.block( eProfilerBlock::Run ) );
		}

		// Create a RAII object which measures CPU and optionally GPU time for the loop which calls decode() method
		decltype( auto ) decodeProfiler()
		{
#if BUILD_HYBRID_VERSION
			if( hybridContext )
				return std::make_tuple(
					profiler.cpuBlock( Whisper::eCpuBlock::Decode ),
					std::optional<GpuProfiler::BlockRaii>{} );
			else
				return std::make_tuple(
					profiler.cpuBlock( Whisper::eCpuBlock::Decode ),
					std::optional<GpuProfiler::BlockRaii>{ std::in_place, profiler.block( eProfilerBlock::Decode ) } );
#else
			return std::make_tuple(
				profiler.cpuBlock( Whisper::eCpuBlock::Decode ),
				profiler.block( eProfilerBlock::Decode ) );
#endif
		}

		__m128i getMemoryUse() const;

		HRESULT clearState();
	};
}