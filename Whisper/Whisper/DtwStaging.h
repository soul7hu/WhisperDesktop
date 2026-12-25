#pragma once
#include <stdint.h>
#include <cassert>
#include <stddef.h>
#include <atlcomcli.h>

struct ID3D11Buffer;

namespace DirectCompute
{
	// Staging buffer which copies slices of FP32 GPU buffers to system memory.
	// Used to download the post-softmax cross-attention scores of the alignment heads,
	// for the [EXPERIMENTAL] token-level timestamps with DTW.
	class DtwStagingBuffer
	{
		CComPtr<ID3D11Buffer> buffer;
		uint32_t capacityElements = 0;

	public:
		~DtwStagingBuffer();

		// Copy `count` floats starting at `offsetElements` of the FP32 GPU buffer
		// behind `srv` into `rdi`, through a staging buffer which is grown on demand.
		void download( struct ID3D11ShaderResourceView* srv, uint32_t offsetElements, uint32_t count, float* rdi );

		void clear();

		// Bytes of video memory used by the staging buffer, 0 when never used
		size_t getMemoryUse() const
		{
			return (size_t)capacityElements * 4;
		}
	};

	// Scatter selected per-head slabs from a KQ tensor shaped { frames, tokens, heads }
	// into DTW storage shaped [ token ][ frame ][ all alignment heads ].
	// Dimension 0 (frames) is contiguous, so a source element is at frame + frames * token.
	inline void scatterDtwAttentionScores(
		const float* source, float* destination,
		uint32_t frames, uint32_t tokens,
		size_t allHeads, size_t firstDestinationHead, size_t selectedHeads ) noexcept
	{
		assert( nullptr != source && nullptr != destination );
		assert( frames > 0 && tokens > 0 );
		assert( firstDestinationHead <= allHeads );
		assert( selectedHeads <= allHeads - firstDestinationHead );

		const size_t slab = (size_t)frames * tokens;
		const size_t destinationTokenStride = (size_t)frames * allHeads;
		for( uint32_t token = 0; token < tokens; token++ )
		{
			for( uint32_t frame = 0; frame < frames; frame++ )
			{
				const size_t sourceOffset = (size_t)frame + (size_t)frames * token;
				float* const destinationRow = destination +
					(size_t)token * destinationTokenStride + (size_t)frame * allHeads + firstDestinationHead;
				for( size_t head = 0; head < selectedHeads; head++ )
					destinationRow[ head ] = source[ head * slab + sourceOffset ];
			}
		}
	}

}
