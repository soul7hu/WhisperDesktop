#include "stdafx.h"
#include "AppState.h"
#include "WindowsModelDownloader.h"
#include "Utils/miscUtils.h"
#include <commctrl.h>
#pragma comment(lib, "Comctl32.lib")
#include "CircleIndicator.h"

namespace
{
	static const HKEY regKeyRoot = HKEY_CURRENT_USER;
	const LPCTSTR regKey = LR"(SOFTWARE\const.me\WhisperDesktop)";
	const LPCTSTR regValPath = L"modelPath";
	const LPCTSTR regValImpl = L"modelImpl";
	const LPCTSTR regValLang = L"language";
	const LPCTSTR regValLastScreen = L"screen";
	const LPCTSTR regValGpuFlags = L"gpuFlags";

	static HRESULT readString( CRegKey& k, LPCTSTR name, CString& rdi )
	{
		ULONG nChars = 0;
		LSTATUS lss = k.QueryStringValue( name, nullptr, &nChars );
		if( lss != ERROR_SUCCESS )
			return HRESULT_FROM_WIN32( lss );
		if( nChars == 0 )
		{
			rdi = L"";
			return S_FALSE;
		}

		lss = k.QueryStringValue( name, rdi.GetBufferSetLength( nChars ), &nChars );
		rdi.ReleaseBuffer();
		if( lss != ERROR_SUCCESS )
			return HRESULT_FROM_WIN32( lss );

		return S_OK;
	}

	using Whisper::eModelImplementation;
}

HRESULT AppState::startup( bool headless )
{
	HRESULT hr = CoInitializeEx( nullptr, COINIT_MULTITHREADED );
	if( FAILED( hr ) )
	{
		if( !headless ) reportFatalError( "CoInitializeEx failed", hr );
		return hr;
	}
	coInit = true;

	LSTATUS lss = registryKey.Create( regKeyRoot, regKey );
	if( lss != ERROR_SUCCESS )
	{
		hr = HRESULT_FROM_WIN32( lss );
		if( !headless ) reportFatalError( "Unable to open the registry key", hr );
		return hr;
	}

	// Record the schema version without rewriting or deleting any existing preference.
	loadSettings();

	if( !headless )
	{
		INITCOMMONCONTROLSEX init;
		init.dwSize = sizeof( init );
		init.dwICC = ICC_LINK_CLASS | ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES | ICC_TAB_CLASSES;
		const BOOL icc = InitCommonControlsEx( &init );
		if( !icc )
		{
			hr = HRESULT_FROM_WIN32( GetLastError() );
			reportFatalError( "InitCommonControlsEx failed", hr );
			return hr;
		}
	}

	hr = initMediaFoundation( &mediaFoundation );
	if( FAILED( hr ) )
	{
		if( !headless ) reportFatalError( "Unable to initialize Media Foundation runtime", hr );
		return hr;
	}

	if( !headless )
	{
		hr = console.initialize();
		if( FAILED( hr ) )
		{
			reportFatalError( "Unable to initialize logging", hr );
			return hr;
		}

		hr = CircleIndicator::registerClass();
		if( FAILED( hr ) )
		{
			reportFatalError( "Unable to register custom controls", hr );
			return hr;
		}
		appIcon.LoadIcon( IDI_WHISPERDESKTOP );
	}
	return S_OK;
}

AppState::~AppState()
{
	// Release every COM interface while this apartment is still initialized.
	model.Release();
	mediaFoundation.Release();
	if( coInit )
	{
		CoUninitialize();
		coInit = false;
	}
}

HRESULT AppState::findModelSource()
{
	CHECK( readString( registryKey, regValPath, source.path ) );

	{
		CAtlFile file;
		CHECK( file.Create( source.path, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING ) );
		ULONGLONG len;
		CHECK( file.GetSize( len ) );
		source.sizeInBytes = len;
	}

	CString impl;
	CHECK( readString( registryKey, regValImpl, impl ) );
	CHECK( implParse( impl, source.impl ) );
	source.found = true;
	return S_OK;
}

HRESULT AppState::saveModelSource()
{
	LSTATUS lss = registryKey.SetStringValue( regValPath, source.path );
	if( lss != ERROR_SUCCESS )
		return HRESULT_FROM_WIN32( lss );

	LPCTSTR impl = implString( source.impl );
	if( nullptr == impl )
		return E_INVALIDARG;
	lss = registryKey.SetStringValue( regValImpl, impl );
	if( lss != ERROR_SUCCESS )
		return HRESULT_FROM_WIN32( lss );

	return S_OK;
}

uint32_t AppState::languageRead()
{
	DWORD dw;
	LSTATUS lss = registryKey.QueryDWORDValue( regValLang, dw );
	if( lss == ERROR_SUCCESS )
		return dw;
	return UINT_MAX;
}

WhisperDesktop::SettingsV1 AppState::loadSettings( bool crispAsDefault )
{
	WhisperDesktop::LegacySettings legacy;
	legacy.schemaVersion = dwordLoad( L"settingsSchemaVersion", 0u );
	legacy.transcribeEngine = dwordLoad( L"transcribeEngine", crispAsDefault ? 1u : 0u );
	legacy.vadEnabled = dwordLoad( L"sileroVadEnabledV2", 0u ) != 0;
	legacy.vulkanEnabled = dwordLoad( L"vulkanEngineEnabled", 0u ) != 0;
	legacy.audioVerify = dwordLoad( L"audioVerify", 1u ) != 0;
	legacy.crispAsrAutoDownload = dwordLoad( L"crispAsrAutoDownload", 0u ) != 0;
	const auto result = WhisperDesktop::migrateSettings( legacy );
	if( legacy.schemaVersion < WhisperDesktop::SettingsV1::version )
		dwordStore( L"settingsSchemaVersion", WhisperDesktop::SettingsV1::version );
	return result;
}

void AppState::languageWrite( uint32_t key )
{
	registryKey.SetDWORDValue( regValLang, key );
}

CString AppState::stringLoad( LPCTSTR name )
{
	CString res;
	readString( registryKey, name, res );
	return res;
}
void AppState::stringStore( LPCTSTR name, LPCTSTR value )
{
	if( nullptr != value )
		registryKey.SetStringValue( name, value );
	else
		registryKey.DeleteValue( name );
}

uint32_t AppState::dwordLoad( LPCTSTR name, uint32_t fallback )
{
	DWORD dw;
	LSTATUS lss = registryKey.QueryDWORDValue( name, dw );
	if( lss == ERROR_SUCCESS )
		return dw;
	return fallback;
}
void AppState::dwordStore( LPCTSTR name, uint32_t value )
{
	registryKey.SetDWORDValue( name, value );
}

void AppState::lastScreenSave( HRESULT code )
{
	dwordStore( regValLastScreen, (uint32_t)code );
}

HRESULT AppState::lastScreenLoad()
{
	return (HRESULT)dwordLoad( regValLastScreen, SCREEN_TRANSCRIBE );
}

void AppState::setupIcon( CWindow* wnd )
{
	HICON ic = appIcon;
	if( nullptr != ic )
	{
		wnd->SendMessage( WM_SETICON, ICON_SMALL, (LPARAM)ic );
		wnd->SendMessage( WM_SETICON, ICON_BIG, (LPARAM)ic );
	}
}

uint32_t AppState::gpuFlagsLoad()
{
	return dwordLoad( regValGpuFlags, 0 );
}

void AppState::gpuFlagsStore( uint32_t flags )
{
	if( 0 == flags )
		registryKey.DeleteValue( regValGpuFlags );
	else
		dwordStore( regValGpuFlags, flags );
}

bool AppState::boolLoad( LPCTSTR name )
{
	return dwordLoad( name, 0 ) != 0;
}

void AppState::boolStore( LPCTSTR name, bool val )
{
	if( val )
		dwordStore( name, 1 );
	else
		registryKey.DeleteValue( name );
}
static HRESULT __stdcall ignoreLoadProgress( double, void* ) noexcept
{
	return S_OK;
}

HRESULT AppState::reloadModel()
{
	if( model )
		return S_OK;
	if( source.path.IsEmpty() )
		return E_FAIL;
	Whisper::sLoadModelCallbacks callbacks;
	callbacks.cancel = nullptr;
	callbacks.progress = &ignoreLoadProgress;
	callbacks.pv = nullptr;
	Whisper::sModelSetup setup;
	setup.impl = source.impl;
	setup.flags = gpuFlagsLoad();
	CString adapter = stringLoad( L"gpu" );
	setup.adapter = adapter;
	CComPtr<Whisper::iModel> loaded;
	CHECK( Whisper::loadModel( source.path, setup, &callbacks, &loaded ) );
	model = loaded;
	return S_OK;
}
