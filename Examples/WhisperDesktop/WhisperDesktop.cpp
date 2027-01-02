#include "stdafx.h"
#include "AppState.h"
#include "Utils/miscUtils.h"
#include "LoadModelDlg.h"
#include "TranscribeDlg.h"
#include "CaptureDlg.h"
#include "HeadlessCommandLineHost.h"
#include "CudaDeviceProbe.h"
#include <shellapi.h>
#include <vector>

using namespace WhisperDesktop;

namespace
{
	// CComObject<T> locks the ATL module during construction and unlocks it on release.
	CAppModule atlModule;
}

static HRESULT dialogLoadModel( AppState& appState )
{
	LoadModelDlg loadDialog{ appState };
	HRESULT hr = loadDialog.show();
	if( FAILED( hr ) )
	{
		reportFatalError( "Error loading the model", hr );
		return hr;
	}
	appState.automaticallyLoadModel = false;
	return hr;
}

static HRESULT dialogTranscribe( AppState& appState )
{
	TranscribeDlg dialog{ appState };
	return dialog.show();
}

static HRESULT dialogCapture( AppState& appState )
{
	// A remembered Capture screen can outlive the loaded built-in model
	// (for example after selecting an external-only engine). Never construct
	// a capture dialog that would later dereference a null model.
	if( appState.model == nullptr )
	{
		::MessageBoxW( nullptr,
			L"Audio Capture requires a loaded built-in Whisper model. Please choose or load a model first.",
			L"Model required", MB_OK | MB_ICONINFORMATION );
		// External-only engines have no built-in model, so returning to the model
		// page would restore the remembered Capture screen and create a navigation loop.
		return SCREEN_TRANSCRIBE;
	}
	CaptureDlg dialog{ appState };
	return dialog.show();
}

using pfnDialog = HRESULT( * )( AppState& appState );
static const std::array<pfnDialog, 4> s_dialogs =
{
	nullptr, // S_OK
	&dialogLoadModel,   // SCREEN_MODEL
	&dialogTranscribe,  // SCREEN_TRANSCRIBE
	&dialogCapture,	    // SCREEN_CAPTURE
};

int __stdcall wWinMain( HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow )
{
	int argumentCount = 0;
	LPWSTR* arguments = CommandLineToArgvW( GetCommandLineW(), &argumentCount );
	if( arguments == nullptr ) return static_cast<int>( HRESULT_FROM_WIN32( GetLastError() ) );
	if( CudaDeviceProbe::isCommandLineMode( argumentCount, arguments ) )
	{
		const int probeExitCode = CudaDeviceProbe::runChildMode( argumentCount, arguments );
		LocalFree( arguments );
		return probeExitCode;
	}

	if( argumentCount > 1 )
	{
		HeadlessEngineExecutionEvents::attachParentConsole();
		std::vector<const wchar_t*> argumentView;
		argumentView.reserve( static_cast<std::size_t>( argumentCount ) );
		for( int i = 0; i < argumentCount; ++i ) argumentView.push_back( arguments[i] );
		HeadlessJob::Request request;
		const auto parsed = HeadlessJob::parseArguments( argumentCount, argumentView.data(), request );
		if( parsed.status == HeadlessJob::ParseStatus::HelpRequested )
		{
			HeadlessEngineExecutionEvents::writeLine(
				"WhisperDesktop --input <audio> (--output <file> [--format text|text-timestamps|srt|vtt|srt-words] | --no-output) [--engine builtin|auto-vulkan|whispercpp-vulkan|transcribecpp-vulkan|whispercpp-cuda|transcribecpp-cuda|crispasr] [--language en|fa] [--model <path>] [--translate|--no-translate] [--vad-model <onnx>|--no-vad] [--verify-audio|--no-audio-verification] [--replace-output]" );
			LocalFree( arguments );
			return 0;
		}
		if( parsed.status != HeadlessJob::ParseStatus::Success )
		{
			HeadlessEngineExecutionEvents::emitError( static_cast<std::int32_t>( parsed.error ),
				L"Invalid command-line arguments. Use --help for usage." );
			LocalFree( arguments );
			return 2;
		}
		LocalFree( arguments );

		HRESULT headlessHr = atlModule.Init( nullptr, hInstance );
		if( FAILED( headlessHr ) )
		{
			HeadlessEngineExecutionEvents::emitError( headlessHr, L"ATL initialization failed." );
			return 3;
		}
		struct HeadlessAtlLifetime { ~HeadlessAtlLifetime() { atlModule.Term(); } } headlessAtlLifetime;
		AppState headlessState;
		headlessHr = headlessState.startup( true );
		if( FAILED( headlessHr ) )
		{
			HeadlessEngineExecutionEvents::emitError( headlessHr, L"Headless application startup failed." );
			return 3;
		}
		return HeadlessCommandLineHost::run( headlessState, request );
	}

	LocalFree( arguments );
	HRESULT hr = atlModule.Init( nullptr, hInstance );
	if( FAILED( hr ) )
	{
		reportFatalError( "ATL module initialization failed", hr );
		return hr;
	}

	// Keep the ATL module alive until AppState and all dialogs have been destroyed.
	struct AtlModuleLifetime
	{
		~AtlModuleLifetime() { atlModule.Term(); }
	} atlModuleLifetime;

	AppState appState;
	hr = appState.startup();
	if( FAILED( hr ) )
		return hr;

	appState.findModelSource();

	// Open the transcription workspace first; model selection is available from within it.
	hr = SCREEN_TRANSCRIBE;
	while( true )
	{
		pfnDialog pfn = s_dialogs[ hr ];
		if( nullptr == pfn )
			return S_OK;
		hr = pfn( appState );
		if( FAILED( hr ) )
			return hr;
		if( hr == SCREEN_MODEL )
			appState.model = nullptr;
	}
}
