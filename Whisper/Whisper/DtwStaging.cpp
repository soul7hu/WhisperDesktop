#include "stdafx.h"
#include "DtwStaging.h"
#include "../D3D/MappedResource.h"

using namespace DirectCompute;

DirectCompute::DtwStagingBuffer::~DtwStagingBuffer()
{
	clear();
}

void DirectCompute::DtwStagingBuffer::download( struct ID3D11ShaderResourceView* srv, uint32_t offsetElements, uint32_t count, float* rdi )
{
	if( nullptr == srv )
		throw OLE_E_BLANK;
	if( 0 == count )
		return;

	CComPtr<ID3D11Resource> source;
	srv->GetResource( &source );
	CComPtr<ID3D11Buffer> sourceBuffer;
	check( source.QueryInterface( &sourceBuffer ) );

	if( count > UINT_MAX / 4u )
	    throw DISP_E_OVERFLOW;
	if( count > capacityElements )
	{
	    buffer = nullptr;
	    CD3D11_BUFFER_DESC desc{ count * 4u, 0, D3D11_USAGE_STAGING, D3D11_CPU_ACCESS_READ };
		check( device()->CreateBuffer( &desc, nullptr, &buffer ) );
		capacityElements = count;
	}

	// Coordinates of a box are in bytes for buffers
	D3D11_BOX box;
	store16( &box, _mm_setr_epi32( (int)( offsetElements * 4 ), 0, 0, (int)( ( offsetElements + count ) * 4 ) ) );
	*(uint64_t*)&box.bottom = 0x100000001ull;
	context()->CopySubresourceRegion( buffer, 0, 0, 0, 0, sourceBuffer, 0, &box );

	MappedResource mapped;
	check( mapped.map( buffer, true ) );
	memcpy( rdi, mapped.data(), (size_t)4 * count );
}

void DirectCompute::DtwStagingBuffer::clear()
{
	buffer = nullptr;
	capacityElements = 0;
}
