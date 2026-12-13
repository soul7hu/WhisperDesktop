// addRows for a block-quantized token embedding table.
// The table is kept in the video memory in the packed layout made by Whisper::repackQuantToGpu(),
// and the values are dequantized here with the same code which the quantized matrix multiplication shaders use.
// The including file defines QUANT_TYPE before including this one, see dequant.hlsli for the supported values.
#ifndef THREADS
#define THREADS 256
#endif

#include "dequant.hlsli"

// dec.tokenEmbedding tensor: the packed blocks, read as 32-bit words
Buffer<uint> tokenEmbedding: register( t0 );
// dec.positionalEmbedding tensor
Buffer<float> positionalEmbedding: register( t1 );
// R32_UINT buffer with the input tokens
Buffer<uint> embd: register( t2 );
// Output tensor
RWBuffer<float> result: register( u0 );

cbuffer Constants: register( b0 )
{
	uint rowLength: packoffset( c0.x );
	uint pastTokensCount: packoffset( c0.y );
	// Count of rows in the embedding table. The rows of the output are dense, their stride is rowLength,
	// so the shader does not need the output stride which addRows.hlsl gets in this field.
	uint rowsCount: packoffset( c0.z );
	uint2 embStrides: packoffset( c1.x );
	uint2 posStrides: packoffset( c1.z );
}

[ numthreads( THREADS, 1, 1 ) ]
void main( uint3 group: SV_GroupID, uint thread : SV_GroupIndex )
{
	const uint row = group.x;
	const uint rowTok = embd[ row ];
	const uint rowPos = row + pastTokensCount;
	// Shape of the embedding table, the dequantization code finds the blocks from it
	const uint4 embSize = uint4( rowLength, rowsCount, 1u, 1u );

	uint rdi = row * rowLength;
	const uint rdiEnd = rdi + rowLength;
	rdi += thread;

	uint rsiTok = rowTok * rowLength + thread;

	uint rsiPos = rowPos * posStrides.y;
	rsiPos += thread * posStrides.x;

	for( ; rdi < rdiEnd; rdi += THREADS, rsiTok += THREADS, rsiPos += THREADS * posStrides.x )
	{
		float a = dequantElement( tokenEmbedding, embSize, rsiTok );
		float b = positionalEmbedding[ rsiPos ];
		result[ rdi ] = a + b;
	}
}
