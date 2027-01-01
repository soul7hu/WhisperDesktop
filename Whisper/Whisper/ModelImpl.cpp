#include "stdafx.h"
#include "ModelImpl.h"
#include "ContextImpl.h"
#include <intrin.h>
#include <dxgi1_3.h>
#include <dxgi1_4.h>
#include "../ML/MlContext.h"
#include "../Utils/ReadStream.h"
#include "../modelFactory.h"
using namespace Whisper;

void ModelImpl::FinalRelease()
{
	device.destroy();
}

HRESULT COMLIGHTCALL ModelImpl::createContext( iContext** pp )
{
	if( nullptr == pp ) return E_POINTER;
	try
	{
		auto ts = device.setForCurrentThread();
		ComLight::CComPtr<ComLight::Object<ContextImpl>> obj;
		iModel* m = this;
		CHECK( ComLight::Object<ContextImpl>::create( obj, device, model, m ) );
		obj.detach( pp );
		return S_OK;
	}
	catch( const std::bad_alloc& ) { return E_OUTOFMEMORY; }
	catch( HRESULT hr ) { return hr; }
	catch( ... ) { return E_UNEXPECTED; }
}


HRESULT COMLIGHTCALL ModelImpl::tokenize( const char* text, pfnDecodedTokens pfn, void* pv )
{
	if( nullptr == text || nullptr == pfn ) return E_POINTER;
	try
	{
		std::vector<int> tokens;
		CHECK( model.shared->vocab.tokenize( text, tokens ) );
		pfn( tokens.empty() ? nullptr : tokens.data(), static_cast<int>( tokens.size() ), pv );
		return S_OK;
	}
	catch( const std::bad_alloc& ) { return E_OUTOFMEMORY; }
	catch( HRESULT hr ) { return hr; }
	catch( ... ) { return E_UNEXPECTED; }
}

HRESULT COMLIGHTCALL ModelImpl::clone( iModel** rdi )
{
	if( nullptr == rdi ) return E_POINTER;
	if( !device.gpuInfo.cloneableModel() )
	{
		logError( u8"iModel.clone requires the Cloneable model flag" );
		return HRESULT_FROM_WIN32( ERROR_NOT_SUPPORTED );
	}

	ComLight::CComPtr<ComLight::Object<ModelImpl>> obj;
	CHECK( ComLight::Object<ModelImpl>::create( obj, *this ) );
	CHECK( obj->createClone( *this ) );
	obj.detach( rdi );
	return S_OK;
}

HRESULT ModelImpl::createClone( const ModelImpl& source )
{
	auto ts = device.setForCurrentThread();
	CHECK( device.createClone( source.device ) );
	return model.createClone( source.model );
}

HRESULT ModelImpl::load( iReadStream* stm, bool hybrid, const sLoadModelCallbacks* callbacks )
{
	auto ts = device.setForCurrentThread();
	CHECK( device.create( gpuFlags, adapter ) );
	CHECK( model.load( stm, hybrid, callbacks ) );
	checkVideoMemory();
	return S_OK;
}

namespace
{
	// The budget which the system gives to this program on the video card, and how much of it is used already.
	// False when the system does not provide these numbers.
	bool queryLocalVideoMemory( DXGI_QUERY_VIDEO_MEMORY_INFO& rdi )
	{
		CComPtr<ID3D11Device> d3d = DirectCompute::device();
		CComPtr<IDXGIDevice> dxgiDevice;
		if( FAILED( d3d.QueryInterface( &dxgiDevice ) ) )
			return false;

		CComPtr<IDXGIAdapter> adapter;
		if( FAILED( dxgiDevice->GetAdapter( &adapter ) ) )
			return false;

		CComPtr<IDXGIAdapter3> adapter3;
		if( FAILED( adapter.QueryInterface( &adapter3 ) ) )
			return false;

		return SUCCEEDED( adapter3->QueryVideoMemoryInfo( 0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &rdi ) );
	}

	// What the library needs on the video card while transcribing, besides the weights of the model:
	// the caches which the encoder fills, the spectrogram, and the temporaries of the encoder and of the decoder.
	// The temporaries are counted tensor by tensor. The pools round the size of their buffers up and reuse
	// them, which this sum does not, so the real need is a few percent lower.
	uint64_t estimatedRuntimeBytes( const sModelParams& p )
	{
		const uint64_t s = p.n_audio_state;
		const uint64_t c = p.n_audio_ctx;
		const uint64_t sc = s * c;

		// Keys and values of the cross-attention cache, 16-bit numbers
		uint64_t res = 2 * ( 2 * s * (uint64_t)p.n_text_layer * c );
		// Keys and values of the decoder, 16-bit numbers
		res += 2 * ( 2 * s * (uint64_t)p.n_text_layer * (uint64_t)p.n_text_ctx );
		// Temporaries of the encoder as 32-bit numbers: the outputs of the convolutions and of the complete
		// encoder, and of one layer the normalization, queries, keys, values, attention, projections and the
		// wide middle layer of the feed-forward block. The queries, keys and values are also copied as
		// 16-bit numbers for the attention shaders.
		res += 4 * 19 * sc + 2 * 3 * sc;
		// Scores of the attention for one chunk of the query rows, 32-bit numbers
		res += 4 * c * (uint64_t)DirectCompute::attentionQueryChunkLength( (uint32_t)c ) * (uint64_t)p.n_audio_head;
		// The mel spectrogram on the input of the encoder
		res += 8 * c * (uint64_t)p.n_mels;
		// Temporaries of the decoder for 16 tokens: the smaller tensors of the decoder layers, the scores of
		// the attention, and the output values for every token
		res += 4 * 16 * ( 20 * s + c * (uint64_t)p.n_audio_head + (uint64_t)p.n_vocab );
		// DTW reads cross-attention scores through one FP32 staging slab at a time.
		// Bound it by the largest text-token count times the audio-frame count.
		res += 4 * c * (uint64_t)p.n_text_ctx;
		return res;
	}
}

inline bool hasSse41AndF16C()
{
	int cpu_info[ 4 ];
	__cpuid( cpu_info, 1 );

	// https://en.wikipedia.org/wiki/CPUID EAX=1: Processor Info and Feature Bits
	constexpr uint32_t sse41 = ( 1u << 19 );
	constexpr uint32_t f16c = ( 1u << 29 );

#ifdef __AVX__
	constexpr uint32_t requiredBits = sse41 | f16c;
#else
	constexpr uint32_t requiredBits = sse41;
#endif

	const uint32_t ecx = (uint32_t)cpu_info[ 2 ];
	return ( ecx & requiredBits ) == requiredBits;
}

// True when the current CPU and OS can safely run the DLL's AVX/FMA/BMI paths.
inline bool hasAvxAndFma()
{
	// AVX needs OS support to preserve the 32-bytes registers across context switches, CPU support alone ain't enough
	// Calling a kernel API to check that support
	// The magic number is from there: https://stackoverflow.com/a/35096938/126995
	if( 0 == ( GetEnabledXStateFeatures() & 4 ) )
		return false;

	// FMA3 and F16C
	int cpuInfo[ 4 ];
	__cpuid( cpuInfo, 1 );
	// The magic numbers are from "Feature Information" table on Wikipedia:
	// https://en.wikipedia.org/wiki/CPUID#EAX=1:_Processor_Info_and_Feature_Bits 
	// FMA3, OSXSAVE, AVX and F16C (XState is checked above too).
	constexpr int requiredBits = ( 1 << 12 ) | ( 1 << 19 ) | ( 1 << 27 ) | ( 1 << 28 ) | ( 1 << 29 );
	if( requiredBits != ( cpuInfo[ 2 ] & requiredBits ) )
		return false;

	// BMI1
	// https://en.wikipedia.org/wiki/CPUID#EAX=7,_ECX=0:_Extended_Features
	__cpuid( cpuInfo, 7 );
	if( 0 == ( cpuInfo[ 1 ] & ( 1 << 3 ) ) )
		return false;

	return true;
}

void ModelImpl::checkVideoMemory()
{
	// The weights are in the video memory by now, so they are already part of the memory in use
	const uint64_t cbWeights = (uint64_t)_mm_extract_epi64( model.tensors.getMemoryUse(), 1 );
	const uint64_t cbRuntime = estimatedRuntimeBytes( model.parameters );

	uint64_t cbAvailable;
	DXGI_QUERY_VIDEO_MEMORY_INFO info;
	if( queryLocalVideoMemory( info ) && info.Budget > 0 )
		cbAvailable = ( info.CurrentUsage < info.Budget ? info.Budget - info.CurrentUsage : 0 ) + cbWeights;
	else
	{
		// The system does not tell the budget, so compare with the complete memory of the adapter
		cbAvailable = DirectCompute::gpuInfo().vramDedicated;
	}

	constexpr uint64_t mulMiB = 1024 * 1024;
	const uint32_t mibWeights = (uint32_t)( cbWeights / mulMiB );
	const uint32_t mibRuntime = (uint32_t)( cbRuntime / mulMiB );
	const uint32_t mibAvailable = (uint32_t)( cbAvailable / mulMiB );
	if( cbWeights + cbRuntime > cbAvailable )
		logWarning( u8"Video memory: the model needs %u MiB and transcription needs about %u MiB more, but only %u MiB are available to this program on the video card. Transcription will probably run out of memory. Load a smaller model or one with a stronger quantization, or close the other programs which use the video card.", mibWeights, mibRuntime, mibAvailable );
	else
		logInfo( u8"Video memory: the model needs %u MiB, transcription needs about %u MiB more, %u MiB are available to this program on the video card", mibWeights, mibRuntime, mibAvailable );
}

HRESULT __stdcall Whisper::loadGpuModel( const wchar_t* path, const sModelSetup& setup, const sLoadModelCallbacks* callbacks, iModel** pp )
{
	if( nullptr == path || nullptr == pp )
		return E_POINTER;

	const bool hybrid = setup.impl == eModelImplementation::Hybrid;
	if( hybrid )
	{
#if BUILD_HYBRID_VERSION
		if( !hasAvxAndFma() )
		{
			logError( u8"eModelImplementation.Hybrid model requires a CPU with AVX1, FMA3, F16C and BMI1 support" );
			return ERROR_HV_CPUID_FEATURE_VALIDATION;
		}
#else
		logError( u8"This build of the DLL doesn’t implement eModelImplementation.Hybrid model" );
		return E_NOTIMPL;
#endif
	}
	else if( !hasAvxAndFma() )
	{
		// The DLL is compiled for AVX and uses FMA3/BMI1 in shared CPU-side
		// allocation and SIMD helpers even for the DirectCompute model path.
		// Check OS YMM-state support as well as every instruction-set feature
		// before entering those code paths.
		logError( u8"eModelImplementation.GPU model requires AVX1, FMA3, F16C and BMI1 support with OS-enabled YMM state" );
		return ERROR_HV_CPUID_FEATURE_VALIDATION;
	}

	ComLight::Object<ReadStream> stream;
	HRESULT hr = stream.open( path );
	if( FAILED( hr ) )
	{
		logError16( L"Unable to open model binary file \"%s\"", path );
		return hr;
	}

	ComLight::CComPtr<ComLight::Object<ModelImpl>> obj;
	CHECK( ComLight::Object<ModelImpl>::create( obj, setup ) );
	hr = obj->load( &stream, hybrid, callbacks );
	if( FAILED( hr ) )
	{
		logError16( L"Error loading the model from \"%s\"", path );
		return hr;
	}

	obj.detach( pp );
	logInfo16( L"Loaded model from \"%s\" to VRAM", path );
	return S_OK;
}