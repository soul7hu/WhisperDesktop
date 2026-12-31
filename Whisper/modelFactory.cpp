#include "stdafx.h"
#include "modelFactory.h"
#include "API/iContext.cl.h"
#include <new>

HRESULT COMLIGHTCALL Whisper::loadModel( const wchar_t* path, const sModelSetup& setup, const sLoadModelCallbacks* callbacks, iModel** pp )
{
	// A malformed model file must surface as an HRESULT, never as an
	// uncaught exception terminating the host process (audit2 M1/M2):
	// the GGUF parser preallocates containers from file-declared counts.
	try
	{
		switch( setup.impl )
		{
		case eModelImplementation::GPU:
		case eModelImplementation::Hybrid:
			return loadGpuModel( path, setup, callbacks, pp );
		case eModelImplementation::Reference:
			if( 0 != setup.flags )
				logWarning( u8"The reference model doesn’t currently use any flags, argument ignored" );
			return loadReferenceCpuModel( path, pp );
		}
	}
	catch( const std::bad_alloc& )
	{
		logError( u8"Model loading ran out of memory while reading the model file" );
		return E_OUTOFMEMORY;
	}
	catch( ... )
	{
		logError( u8"Model loading failed unexpectedly while reading the model file" );
		return E_FAIL;
	}

	logError( u8"Unknown model implementation 0x%X", (int)setup.impl );
	return E_INVALIDARG;
}
