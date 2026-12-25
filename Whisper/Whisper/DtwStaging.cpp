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

	if( offsetElements > UINT_MAX / 4u || count > UINT_MAX / 4u - offsetElements )
		throw DISP_E_OVERFLOW;
	if( count > capacityElements )
	{
	    buffer = nullptr;
	    CD3D11_BUFFER_DESC desc{ count * 4u, 0, D3D11_USAGE_STAGING, D3D11_CPU_ACCESS_READ };
		check( device()->CreateBuffer( &desc, nullptr, &buffer ) );
		capacityElements = count;
	}

	// Coordinates of a box are in bytes for buffers.
	D3D11_BOX box{};
	box.left = offsetElements * 4u;
	box.right = ( offsetElements + count ) * 4u;
	box.bottom = 1;
	box.back = 1;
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
