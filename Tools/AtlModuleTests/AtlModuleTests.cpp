#include "../../Examples/WhisperDesktop/framework.h"
#include "../../Examples/WhisperDesktop/Utils/WTL/atlapp.h"
#include <atlcom.h>
#include <cstdio>

namespace
{
	// CComObject's constructor/destructor take the ATL module lock. This probe
	// exercises the same CComObject creation path used by VadSpeechAudioBuffer.
	struct ModuleProbe : public CComObjectRootEx<CComMultiThreadModel>
	{
		BEGIN_COM_MAP( ModuleProbe )
		END_COM_MAP()
	};
}

int main()
{
	CAppModule module;
	HRESULT hr = module.Init( nullptr, GetModuleHandleW( nullptr ) );
	if( FAILED( hr ) )
	{
		std::printf( "CAppModule::Init failed: 0x%08lX\n", (unsigned long)hr );
		return 1;
	}

	struct ModuleLifetime
	{
		CAppModule& module;
		~ModuleLifetime() { module.Term(); }
	} lifetime{ module };

	CComObject<ModuleProbe>* probe = nullptr;
	hr = CComObject<ModuleProbe>::CreateInstance( &probe );
	if( FAILED( hr ) || nullptr == probe )
	{
		std::printf( "CComObject::CreateInstance failed: 0x%08lX\n", (unsigned long)hr );
		return 2;
	}

	probe->AddRef();
	probe->Release();
	std::puts( "ATL module / CComObject lifetime smoke test passed." );
	return 0;
}
