#pragma once
#include <stdint.h>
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
}
