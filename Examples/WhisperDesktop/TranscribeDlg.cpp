#include "stdafx.h"
#include "TranscribeDlg.h"
#include "Win11Chrome.h"
#include "QueueDropPolicy.h"
#include "CrispAsrOptions.h"
#include "Utils/logger.h"
#include "SileroVad.h"
#include "VadPlan.h"
#include "BuiltinVadTimeline.h"
#include "BuiltinVadPolicy.h"
#include "BuiltinWhisperAudioBuffer.h"
#include "BuiltinWhisperExecutionHost.h"
#include "GgufCli.h"
#include "CrispAsrCommand.h"
#include "CrispAsrProcessAdapter.h"
#include "ExternalProcessRunner.h"
#include "WindowsShortPath.h"
#include "CrispAsrEngineLocator.h"
#include "WindowsVulkanEngineLocator.h"
#include "WindowsEngineBinaryLocator.h"
#include "EngineBackendSelection.h"
#include "EngineReadiness.h"
#include "BuiltinDirectComputeEvidence.h"
#include "TranscribeDeviceProbeRunner.h"
#include "VulkanProcessOutput.h"
#include "VulkanChunkRunner.h"
#include "VulkanExecutionHost.h"
#include "VulkanJobServices.h"
#include "VulkanJobExecutor.h"
#include "VulkanJobExecutionHost.h"
#include "EngineJobRuntimeProbe.h"
#include "CudaRuntimeResolver.h"
#include "CudaDeviceProbe.h"
#include "EngineJobObserver.h"
#include "TranscriptionJobObserver.h"
#include <algorithm>
#include <functional>
#include <shlobj.h>
#include <shobjidl.h>
#include "VulkanAudioPreparation.h"
#include "VulkanAudioInputHost.h"
#include "TranscriptionReviewHost.h"
#include "VulkanOutputCoordinator.h"
#include "WhisperCppVulkanEngine.h"
#include "TranscribeCppVulkanEngine.h"
#include "TranscribeCudaExecutionHost.h"
#include "EngineDispatcher.h"
#include "EngineExecutionCoordinator.h"
#include "EngineJobHost.h"
#include "EngineJobExecutionHost.h"
#include "EngineJobExecutionServicesAdapter.h"
#include "TranscriptionJobExecutionServices.h"
#include "AppStateVulkanModelSession.h"
#include "TranscriptionJobExecutionServicesFactory.h"
#include "TranscriptionJobComposition.h"
#include "VulkanJobContext.h"
#include "TranscriptionJobHost.h"
#include "JobWorkspace.h"
#include "WavChunk.h"
#include "AudioVerify.h"
#include "AudioReviewStorage.h"
#include "OutputPath.h"
#include "OutputTransaction.h"
#include "TranscriptionOutcome.h"
#include "TranscriptionJobRunner.h"
#include "TechnicalRefinement.h"
#include "TranscriptEditor.h"
#include <deque>
#include <new>
#include <cstdio>
#include <shellapi.h>
#include <commctrl.h>
#pragma comment(lib, "Comctl32.lib")
#include <mmsystem.h>
#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Winmm.lib")
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#pragma comment(lib, "Mfplat.lib")

namespace
{

static void fitDialogToWorkArea( HWND hwnd ) noexcept
{
	if( !::IsWindow( hwnd ) )
		return;
	RECT window{};
	if( !::GetWindowRect( hwnd, &window ) )
		return;
	const HMONITOR monitor = ::MonitorFromWindow( hwnd, MONITOR_DEFAULTTONEAREST );
	MONITORINFO info{ sizeof( info ) };
	if( monitor == nullptr || !::GetMonitorInfoW( monitor, &info ) )
		return;
	const int workWidth = info.rcWork.right - info.rcWork.left;
	const int workHeight = info.rcWork.bottom - info.rcWork.top;
	const int marginX = std::max( 8, ::GetSystemMetrics( SM_CXFRAME ) );
	const int marginY = std::max( 8, ::GetSystemMetrics( SM_CYFRAME ) );
	const int width = std::min( static_cast<int>( window.right - window.left ), std::max( 1, workWidth - marginX * 2 ) );
	const int height = std::min( static_cast<int>( window.bottom - window.top ), std::max( 1, workHeight - marginY * 2 ) );
	const int x = info.rcWork.left + ( workWidth - width ) / 2;
	const int y = info.rcWork.top + ( workHeight - height ) / 2;
	if( window.left != x || window.top != y ||
		window.right - window.left != width || window.bottom - window.top != height )
		::SetWindowPos( hwnd, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE );
}

	LRESULT CALLBACK queueListDropSubclassProc(
		HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR subclassId, DWORD_PTR refData )
	{
		if( message == WM_DROPFILES )
		{
			HWND parent = reinterpret_cast<HWND>( refData );
			if( parent && ::IsWindow( parent ) )
			{
				::SendMessage( parent, WM_DROPFILES, wParam, 0 );
				return 0;
			}
			::DragFinish( reinterpret_cast<HDROP>( wParam ) );
			return 0;
		}
		if( message == WM_LBUTTONDOWN )
	{
		const POINT point{ static_cast<SHORT>( LOWORD( lParam ) ), static_cast<SHORT>( HIWORD( lParam ) ) };
		const LRESULT hit = ::SendMessage( hwnd, LB_ITEMFROMPOINT, 0, MAKELPARAM( point.x, point.y ) );
		const int index = static_cast<SHORT>( LOWORD( hit ) );
		HWND parent = reinterpret_cast<HWND>( refData );
		if( index >= 0 && parent && ::IsWindow( parent ) &&
			::SendMessage( parent, TranscribeDlg::WM_QUEUE_ROW_ACTION, static_cast<WPARAM>( index ), MAKELPARAM( point.x, point.y ) ) )
			return 0;
	}
	return ::DefSubclassProc( hwnd, message, wParam, lParam );
	}


}


#pragma comment(lib, "mfuuid.lib")
#include "../../Whisper/Whisper/DtwWordTiming.h"
#include <atlcom.h>


HRESULT TranscribeDlg::show()
{
	auto res = DoModal( nullptr );
	if( res == -1 )
		return HRESULT_FROM_WIN32( GetLastError() );
	switch( res )
	{
	case IDC_BACK:
		return SCREEN_MODEL;
	case IDC_CAPTURE:
		return SCREEN_CAPTURE;
	}
	return S_OK;
}

constexpr int progressMaxInteger = 1024 * 8;
constexpr uint32_t vadAudioSampleRate = WhisperDesktop::BuiltinWhisperAudioBuffer::sampleRate;
enum : WPARAM
{
	transcribeStageStarting = 1,
	transcribeStagePreparingAudio,
	transcribeStageLoadingVulkan,
	transcribeStageVulkanRunning,
	transcribeStageRestoringModel,
	transcribeStageReleasingModelForCrispAsr,
	transcribeStageBuiltin,
	transcribeStageLoadingCrispAsr,
	transcribeStageRunningCrispAsr,
	transcribeStageVerifyingAudio,
	transcribeStageCommitting,
	transcribeStageEnginePlanned,
	transcribeStageLoadingCuda,
	transcribeStageCudaRunning
};

// WTL event bridge. EngineExecutionContext owns job state/cancellation; this adapter
// only translates allowed engine events into the existing dialog logging and UI posts.
class TranscribeDlg::EngineJobUiEventAdapter final : public WhisperDesktop::IEngineExecutionEvents
{
	TranscribeDlg& dialog_;
public:
	explicit EngineJobUiEventAdapter( TranscribeDlg& dialog ) noexcept : dialog_( dialog ) { }
	std::int32_t onNewSegments( Whisper::iContext* context, std::uint32_t count ) noexcept override
	{
		try { return dialog_.newSegmentCallback( context, count ); }
		catch( ... ) { return E_FAIL; }
	}
	std::int32_t onProgress( double fraction ) noexcept override
	{ return static_cast<std::int32_t>( dialog_.progressCallback( fraction ) ); }
	void onStage( WhisperDesktop::EngineExecutionStage stage, std::uint64_t jobId ) noexcept override
	{
		if( jobId != dialog_.transcribeArgs.jobId ) return;
		WPARAM uiStage = transcribeStageStarting;
		switch( stage )
		{
			case WhisperDesktop::EngineExecutionStage::Starting:
				uiStage = ( dialog_.transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::WhisperCppCuda ||
					dialog_.transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::TranscribeCppCuda )
					? transcribeStageLoadingCuda : transcribeStageLoadingVulkan;
				break;
		case WhisperDesktop::EngineExecutionStage::PreparingAudio: uiStage = transcribeStagePreparingAudio; break;
			case WhisperDesktop::EngineExecutionStage::LoadingEngine:
				uiStage = ( dialog_.transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::WhisperCppCuda ||
					dialog_.transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::TranscribeCppCuda )
					? transcribeStageLoadingCuda : transcribeStageLoadingVulkan;
				break;
			case WhisperDesktop::EngineExecutionStage::RunningEngine:
				uiStage = ( dialog_.transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::WhisperCppCuda ||
					dialog_.transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::TranscribeCppCuda )
					? transcribeStageCudaRunning : transcribeStageVulkanRunning;
				break;
		case WhisperDesktop::EngineExecutionStage::RestoringModel: uiStage = transcribeStageRestoringModel; break;
		case WhisperDesktop::EngineExecutionStage::VerifyingAudio: uiStage = transcribeStageVerifyingAudio; break;
		case WhisperDesktop::EngineExecutionStage::Committing: uiStage = transcribeStageCommitting; break;
		}
		dialog_.postJobStage( uiStage );
	}
	WhisperDesktop::EngineExecutionState executionState() const noexcept override
	{
		return dialog_.activeExecutionContext ? dialog_.activeExecutionContext->executionState()
			: WhisperDesktop::EngineExecutionState::Invalid;
	}
};



TranscribeDlg::TranscribeDlg( AppState& app ) : appState( app ) { }

TranscribeDlg::~TranscribeDlg()
{
	cancelTranscribeDeviceProbe();
	clearAudioReview();
}

static WhisperDesktop::ModelFormat inspectWhisperModelFormat( const CString& path ) noexcept
{
	return WhisperDesktop::EngineJobRuntimeProbe::inspectModelFormat( path.GetString() );
}

// External engines execute the model file directly, so a known-format model
// file on disk counts as "has model" for them even when the built-in loader
// rejected the file and no built-in model is loaded. The built-in engine
// itself always needs the loaded model object.
static bool externalModelFileAvailable( const CString& path, WhisperDesktop::ModelFormat format )
{
	return !path.IsEmpty() && format != WhisperDesktop::ModelFormat::Unknown &&
		PathFileExistsW( path.GetString() ) != FALSE;
}

static bool engineChoiceHasModel( const AppState& state,
	WhisperDesktop::EngineChoice choice, WhisperDesktop::ModelFormat format )
{
	if( state.model != nullptr )
		return true;
	if( choice == WhisperDesktop::EngineChoice::BuiltinWhisper ||
		choice == WhisperDesktop::EngineChoice::CrispAsr )
		return false;
	return externalModelFileAvailable( state.source.path, format );
}

WhisperDesktop::EngineChoice TranscribeDlg::selectedEngineChoice() const
{
	const int selection = engineSelector.GetCurSel();
	if( selection == 4 )
		return WhisperDesktop::EngineChoice::CrispAsr;
	if( selection == 2 || selection == 3 )
	{
		// Single "Vulkan (auto by model)" / "CUDA (auto by model)" entries:
		// .bin/classic models use the whisper.cpp engines, GGUF models use
		// the transcribe.cpp engines.
		const auto modelFormat = inspectWhisperModelFormat( appState.source.path );
		return selection == 2
			? WhisperDesktop::vulkanEngineChoiceForModelFormat( modelFormat )
			: WhisperDesktop::cudaEngineChoiceForModelFormat( modelFormat );
	}
	const std::uint32_t requested = selection >= 0 && selection <= 1
		? static_cast<std::uint32_t>( selection ) : 0xFFFFFFFFu;
	const auto settings = appState.loadSettings();
	return static_cast<WhisperDesktop::EngineChoice>(
		WhisperDesktop::resolveWhisperEngineChoice( requested, 0xFFFFFFFFu, settings.vulkanEnabled ) );
}


namespace
{
	// The app initializes COM as MTA on its UI thread (AppState::startup).
	// Shell folder UI does not work from an MTA thread: SHBrowseForFolder with
	// BIF_NEWDIALOGSTYLE fails/hangs and IFileOpenDialog::Show(owner) can hang
	// without ever appearing (the "Not Responding" CUDA Options dialog). Run
	// the picker through runModalDialogOnStaThread: the dialog owner window
	// lives on the picker thread and this thread keeps pumping messages
	// while the modal dialog runs, instead of blocking in join().
	static bool browseForFolder( HWND owner, LPCTSTR title, const CString& currentPath, CString& result )
	{
		result.Empty();
		const std::wstring titleText = title != nullptr ? title : L"";
		const std::wstring currentText( currentPath.GetString(),
			static_cast<std::size_t>( currentPath.GetLength() ) );
		std::wstring picked;
		runModalDialogOnStaThread( owner, [&]( HWND dialogOwner ) noexcept
		{
			try
			{
				bool dialogCreated = false;
				CComPtr<IFileOpenDialog> dialog;
				if( SUCCEEDED( dialog.CoCreateInstance( CLSID_FileOpenDialog ) ) &&
					dialog != nullptr )
				{
					dialogCreated = true;
					DWORD options = 0;
					dialog->GetOptions( &options );
					dialog->SetOptions( options | FOS_PICKFOLDERS |
						FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR );
					dialog->SetTitle( titleText.c_str() );
					if( !currentText.empty() &&
						PathIsDirectoryW( currentText.c_str() ) != FALSE )
					{
						CComPtr<IShellItem> folder;
						if( SUCCEEDED( SHCreateItemFromParsingName( currentText.c_str(), nullptr,
							IID_PPV_ARGS( &folder ) ) ) )
							dialog->SetDefaultFolder( folder );
					}
					if( dialog->Show( dialogOwner ) == S_OK )
					{
						CComPtr<IShellItem> item;
						LPWSTR path = nullptr;
						if( SUCCEEDED( dialog->GetResult( &item ) ) && item != nullptr &&
							SUCCEEDED( item->GetDisplayName( SIGDN_FILESYSPATH, &path ) ) &&
							path != nullptr )
						{
							picked.assign( path );
							CoTaskMemFree( path );
						}
					}
				}
				if( !dialogCreated )
				{
					// Legacy fallback, valid because this thread is an STA.
					BROWSEINFOW browse{};
					browse.hwndOwner = dialogOwner;
					browse.lpszTitle = titleText.c_str();
					browse.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
					PIDLIST_ABSOLUTE selected = SHBrowseForFolderW( &browse );
					if( selected != nullptr )
					{
						wchar_t path[ 32768 ]{};
						if( SHGetPathFromIDListW( selected, path ) )
							picked.assign( path );
						CoTaskMemFree( selected );
					}
				}
			}
			catch( ... ) { }
		} );
		if( picked.empty() )
			return false;
		result = picked.c_str();
		return true;
	}

	class EngineBackendOptionsDlg : public CDialogImpl<EngineBackendOptionsDlg>
	{
		AppState& appState;
		bool gguf = false, cuda = false;
		CString cudaRoot, cudaEngineRoot;
		LPCTSTR threadsKey() const noexcept
		{
			if( cuda ) return WhisperDesktop::cudaThreadsSettingKey( gguf
				? WhisperDesktop::EngineChoice::TranscribeCppCuda
				: WhisperDesktop::EngineChoice::WhisperCppCuda );
			return WhisperDesktop::vulkanThreadsSettingKey( gguf
				? WhisperDesktop::VulkanOptionsProfile::TranscribeCpp
				: WhisperDesktop::VulkanOptionsProfile::WhisperCpp );
		}
		LPCTSTR engineRootKey() const noexcept
		{
			return gguf ? L"transcribeCppCudaEngineRoot" : L"whisperCppCudaEngineRoot";
		}
		LPCTSTR deviceKey() const noexcept
		{
			if( cuda ) return WhisperDesktop::cudaDeviceSettingKey( gguf
				? WhisperDesktop::EngineChoice::TranscribeCppCuda
				: WhisperDesktop::EngineChoice::WhisperCppCuda );
			return WhisperDesktop::vulkanDeviceSettingKey( gguf
				? WhisperDesktop::VulkanOptionsProfile::TranscribeCpp
				: WhisperDesktop::VulkanOptionsProfile::WhisperCpp );
		}
	public:
		static constexpr UINT IDD = IDD_VULKAN_OPTIONS;
		EngineBackendOptionsDlg( AppState& state, bool isGguf, bool isCuda )
			: appState( state ), gguf( isGguf ), cuda( isCuda ) { }
		BEGIN_MSG_MAP( EngineBackendOptionsDlg )
			MESSAGE_HANDLER( WM_INITDIALOG, OnInitDialog )
			COMMAND_ID_HANDLER( IDOK, OnOk )
			COMMAND_ID_HANDLER( IDCANCEL, OnCancel )
			COMMAND_ID_HANDLER( IDC_CUDA_TOOLKIT_BROWSE, OnBrowseCuda )
			COMMAND_ID_HANDLER( IDC_CUDA_ENGINE_BROWSE, OnBrowseCudaEngine )
		END_MSG_MAP()
		LRESULT OnInitDialog( UINT, WPARAM, LPARAM, BOOL& )
		{
			WhisperDesktop::ApplyWindows11Chrome( m_hWnd );
			::SetWindowTextW( m_hWnd, cuda
				? ( gguf ? L"transcribe.cpp CUDA Options" : L"classic whisper.cpp CUDA Options" )
				: ( gguf ? L"transcribe.cpp Vulkan Options" : L"whisper.cpp Vulkan Options" ) );
			for( const int control : { IDC_CUDA_TOOLKIT_LABEL, IDC_CUDA_TOOLKIT_PATH, IDC_CUDA_TOOLKIT_BROWSE, IDC_CUDA_TOOLKIT_STATUS, IDC_CUDA_ENGINE_LABEL, IDC_CUDA_ENGINE_PATH, IDC_CUDA_ENGINE_BROWSE, IDC_CUDA_ENGINE_STATUS } )
				::ShowWindow( GetDlgItem( control ), cuda ? SW_SHOW : SW_HIDE );
			cudaRoot = cuda ? appState.stringLoad( L"cudaToolkitRoot" ) : CString{};
			if( cuda && cudaRoot.IsEmpty() )
			{
				wchar_t environmentRoot[ 32768 ]{};
				const DWORD length = GetEnvironmentVariableW( L"CUDA_PATH", environmentRoot, static_cast<DWORD>( sizeof( environmentRoot ) / sizeof( environmentRoot[0] ) ) );
				if( length > 0 && length < sizeof( environmentRoot ) / sizeof( environmentRoot[0] ) ) cudaRoot = environmentRoot;
			}
			::SetDlgItemTextW( m_hWnd, IDC_CUDA_TOOLKIT_LABEL, L"CUDA runtime folder:" );
			::SetDlgItemTextW( m_hWnd, IDC_CUDA_TOOLKIT_PATH, cudaRoot );
			::SetDlgItemTextW( m_hWnd, IDC_CUDA_TOOLKIT_STATUS,
				L"Only x64 DLLs actually imported by the CUDA engine are exposed to the child process." );
			cudaEngineRoot = cuda ? appState.stringLoad( engineRootKey() ) : CString{};
			::SetDlgItemTextW( m_hWnd, IDC_CUDA_ENGINE_LABEL, L"External CUDA engine folder:" );
			::SetDlgItemTextW( m_hWnd, IDC_CUDA_ENGINE_PATH, cudaEngineRoot );
			::SetDlgItemTextW( m_hWnd, IDC_CUDA_ENGINE_STATUS, gguf
				? L"Must contain transcribe-cli.exe and cuda-backend.manifest."
				: L"Must contain whisper-cli.exe and cuda-backend.manifest." );
			uint32_t threads = appState.dwordLoad( threadsKey(), 0u );
			if( threads > 256u ) threads = 0u;
			const uint32_t storedDevice = appState.dwordLoad( deviceKey(), 0xFFFFFFFFu );
			const int device = storedDevice == 0xFFFFFFFFu ? -1 :
				( storedDevice <= 127u ? static_cast<int>( storedDevice ) : -1 );
			::SetDlgItemInt( m_hWnd, IDC_VULKAN_THREADS, threads, FALSE );
			::SetDlgItemInt( m_hWnd, IDC_VULKAN_DEVICE, static_cast<UINT>( device ), TRUE );
			CenterWindow( GetParent() );
			return TRUE;
		}
		LRESULT OnOk( UINT, INT, HWND, BOOL& )
		{
			BOOL threadsValid = FALSE, deviceValid = FALSE;
			const UINT threads = ::GetDlgItemInt( m_hWnd, IDC_VULKAN_THREADS, &threadsValid, FALSE );
			const int device = static_cast<int>( ::GetDlgItemInt( m_hWnd, IDC_VULKAN_DEVICE, &deviceValid, TRUE ) );
			if( !threadsValid || threads > 256u || !deviceValid || device < -1 || device > 127 )
			{
				::MessageBoxW( m_hWnd,
					L"Threads must be between 0 and 256. The GPU device index must be -1 (automatic) or between 0 and 127.",
					L"Invalid engine options", MB_OK | MB_ICONWARNING );
				return 0;
			}
			appState.dwordStore( threadsKey(), threads );
			appState.dwordStore( deviceKey(),
				device < 0 ? 0xFFFFFFFFu : static_cast<uint32_t>( device ) );
				if( cuda )
			{
				::GetDlgItemTextW( m_hWnd, IDC_CUDA_TOOLKIT_PATH, cudaRoot.GetBuffer( 32768 ), 32768 );
				cudaRoot.ReleaseBuffer();
				cudaRoot.Trim();
				if( !cudaRoot.IsEmpty() )
				{
					const DWORD attributes = GetFileAttributesW( cudaRoot );
					if( attributes == INVALID_FILE_ATTRIBUTES ||
						( attributes & FILE_ATTRIBUTE_DIRECTORY ) == 0 ||
						( attributes & FILE_ATTRIBUTE_REPARSE_POINT ) != 0 )
					{
						::MessageBoxW( m_hWnd, L"Choose an existing regular folder containing CUDA runtime DLLs or a CUDA Toolkit root (reparse points are not accepted).",
							L"Invalid CUDA runtime folder", MB_OK | MB_ICONWARNING );
						return 0;
					}
				}
				::GetDlgItemTextW( m_hWnd, IDC_CUDA_ENGINE_PATH, cudaEngineRoot.GetBuffer( 32768 ), 32768 );
				cudaEngineRoot.ReleaseBuffer();
				cudaEngineRoot.Trim();
				if( !cudaEngineRoot.IsEmpty() )
				{
					const DWORD attributes = GetFileAttributesW( cudaEngineRoot );
					if( attributes == INVALID_FILE_ATTRIBUTES ||
						( attributes & FILE_ATTRIBUTE_DIRECTORY ) == 0 ||
						( attributes & FILE_ATTRIBUTE_REPARSE_POINT ) != 0 )
					{
						::MessageBoxW( m_hWnd, L"Choose an existing regular folder containing the selected CUDA engine executable and cuda-backend.manifest (reparse points are not accepted).",
							L"Invalid CUDA engine folder", MB_OK | MB_ICONWARNING );
						return 0;
					}
				}
				appState.stringStore( L"cudaToolkitRoot", cudaRoot );
				appState.stringStore( engineRootKey(), cudaEngineRoot );
			}
			EndDialog( IDOK );
			return 0;
		}
		LRESULT OnBrowseCuda( UINT, INT, HWND, BOOL& )
		{
			CString current;
			::GetWindowTextW( ::GetDlgItem( m_hWnd, IDC_CUDA_TOOLKIT_PATH ),
				current.GetBuffer( 32768 ), 32768 );
			current.ReleaseBuffer();
			CString selected;
			if( browseForFolder( m_hWnd, L"Select CUDA runtime folder or Toolkit root", current, selected ) )
				::SetDlgItemTextW( m_hWnd, IDC_CUDA_TOOLKIT_PATH, selected );
			return 0;
		}
		LRESULT OnBrowseCudaEngine( UINT, INT, HWND, BOOL& )
		{
			CString current;
			::GetWindowTextW( ::GetDlgItem( m_hWnd, IDC_CUDA_ENGINE_PATH ),
				current.GetBuffer( 32768 ), 32768 );
			current.ReleaseBuffer();
			CString selected;
			if( browseForFolder( m_hWnd, L"Select CUDA engine folder", current, selected ) )
				::SetDlgItemTextW( m_hWnd, IDC_CUDA_ENGINE_PATH, selected );
			return 0;
		}
		LRESULT OnCancel( UINT, INT, HWND, BOOL& )
		{
			EndDialog( IDCANCEL );
			return 0;
		}
	};
}

static const LPCTSTR regValInput = L"sourceMedia";
static const LPCTSTR regValOutFormat = L"resultFormat";
static const LPCTSTR regValOutPath = L"resultPath";
static const LPCTSTR regValUseInputFolder = L"useInputFolder";
static const LPCTSTR regValAutoOpenEditor = L"autoOpenEditor";
static const LPCTSTR regValVadEnabled = L"sileroVadEnabledV2";
static const LPCTSTR regValVulkanEnabled = L"vulkanEngineEnabled";
static const LPCTSTR regValEngineChoice = L"transcriptionEngineChoice";
static const LPCTSTR regValLastWhisperEngineChoice = L"lastWhisperEngineChoice";

static bool getApplicationDirectory( CString& directory )
{
	std::vector<wchar_t> modulePath( 32768 );
	const DWORD pathLength = GetModuleFileNameW( nullptr, modulePath.data(), (DWORD)modulePath.size() );
	if( pathLength == 0 || pathLength >= modulePath.size() )
		return false;

	CString fullPath( modulePath.data(), (int)pathLength );
	const int separator = fullPath.ReverseFind( L'\\' );
	if( separator < 0 )
		return false;
	directory = fullPath.Left( separator + 1 );
	return true;
}

static bool findCrispAsrEngine( CString& exePath );

static HMODULE loadOnnxRuntimeFromApplicationFolder() noexcept
{
	// Keep the app-local DLL loaded. This also satisfies the delay-load thunk.
	static HMODULE runtime = []() noexcept -> HMODULE
	{
		CString directory;
		if( !getApplicationDirectory( directory ) )
			return nullptr;
		const CString path = directory + L"onnxruntime.dll";
		return LoadLibraryExW( path, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH );
	}();
	return runtime;
}

LRESULT TranscribeDlg::OnInitDialog( UINT nMessage, WPARAM wParam, LPARAM lParam, BOOL& bHandled )
{
	// Reserve a vertical scrollbar for small work areas; it is shown only when
	// the content viewport is shorter than the page. Capture the designed
	// template geometry before the work-area fit pass changes the window size.
	LONG_PTR style = ::GetWindowLongPtrW( m_hWnd, GWL_STYLE );
	if( ( style & WS_VSCROLL ) == 0 )
	{
		::SetWindowLongPtrW( m_hWnd, GWL_STYLE, style | WS_VSCROLL );
		::SetWindowPos( m_hWnd, nullptr, 0, 0, 0, 0,
			SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED );
	}
	::ShowScrollBar( m_hWnd, SB_VERT, FALSE );
	resizeScrollBarVisible_ = false;
	WhisperDesktop::ApplyWindows11Chrome( m_hWnd );
	// First DDX call, hooks up variables to controls.
	DoDataExchange( false );
	DragAcceptFiles( m_hWnd, TRUE );
	if( queueList.IsWindow() )
	{
		DragAcceptFiles( queueList, TRUE );
		if( SetWindowSubclass( queueList, queueListDropSubclassProc, reinterpret_cast<UINT_PTR>( this ), reinterpret_cast<DWORD_PTR>( m_hWnd ) ) )
		{
			// Owner-drawn rows carry per-row action buttons: size rows from the list font.
			int fontHeight = 0;
			if( WhisperDesktop::TryGetWindowFontHeight( queueList.m_hWnd, fontHeight ) )
				queueList.SendMessage( LB_SETITEMHEIGHT, 0, static_cast<LPARAM>( fontHeight + MulDiv( 6, static_cast<int>( WhisperDesktop::GetWindowDpi( queueList.m_hWnd ) ), 96 ) ) );
		}
		else
			DragAcceptFiles( queueList, FALSE );
	}
	// Capture the final template geometry after the list row height is known,
	// then clamp the initial window to the monitor's work area.
	captureResizeLayout();
	fitDialogToWorkArea( m_hWnd );
	RECT fittedClient{};
	if( ::GetClientRect( m_hWnd, &fittedClient ) )
	{
		BOOL ignored = FALSE;
		onSize( WM_SIZE, SIZE_RESTORED,
			MAKELPARAM( fittedClient.right - fittedClient.left, fittedClient.bottom - fittedClient.top ), ignored );
	}
	engineSelector.AddString( L"Built-in Whisper" );
	engineSelector.AddString( L"Auto (use Vulkan when eligible)" );
	engineSelector.AddString( L"Vulkan (auto by model)" );
	engineSelector.AddString( L"CUDA (auto by model)" );
	CString crispExePath;
	crispAsrAvailable_ = findCrispAsrEngine( crispExePath );
	if( crispAsrAvailable_ )
		engineSelector.AddString( L"CrispASR (external executable)" );
	uint32_t savedEngineChoice = appState.dwordLoad( regValEngineChoice, 0xFFFFFFFFu );
	const bool savedCrispAsr = savedEngineChoice ==
		static_cast<uint32_t>( WhisperDesktop::EngineChoice::CrispAsr );
	if( !WhisperDesktop::isWhisperEngineChoiceValue( savedEngineChoice ) &&
		!( savedCrispAsr && crispAsrAvailable_ ) )
	{
		const auto settings = appState.loadSettings();
		savedEngineChoice = WhisperDesktop::resolveWhisperEngineChoice(
			savedEngineChoice, 0xFFFFFFFFu, settings.vulkanEnabled );
		appState.dwordStore( regValEngineChoice, savedEngineChoice );
		appState.dwordStore( L"transcribeEngine", 0u );
	}
	else if( savedCrispAsr )
		appState.dwordStore( L"transcribeEngine", 1u );
	engineSelector.SetCurSel( engineChoiceSelectionIndex(
		static_cast<WhisperDesktop::EngineChoice>( savedEngineChoice ) ) );
	resultSummary.SetWindowText( L"No transcription has been completed yet. The latest result will appear here." );
	openResultButton.ShowWindow( SW_HIDE );
	openResultButton.EnableWindow( FALSE );
	reviewAudioButton.ShowWindow( SW_HIDE );
	reviewAudioButton.EnableWindow( FALSE );
	printModelDescription();
	languageSelector.initialize( m_hWnd, IDC_LANGUAGE, appState );
	cbConsole.initialize( m_hWnd, IDC_CONSOLE, appState );
	cbTranslate.initialize( m_hWnd, IDC_TRANSLATE, appState );
	populateOutputFormats();

	pendingState.initialize(
		{
			languageSelector, GetDlgItem( IDC_TRANSLATE ),
			sourceMediaPath, GetDlgItem( IDC_BROWSE_MEDIA ),
			transcribeOutFormat, engineSelector, useInputFolder, GetDlgItem( IDC_REFINE_TERMS ),
			transcribeOutputPath, GetDlgItem( IDC_BROWSE_RESULT ),
			GetDlgItem( IDCANCEL ),
			GetDlgItem( IDC_BACK ),
			GetDlgItem( IDC_CAPTURE ),
			GetDlgItem( IDC_VULKAN_OPTIONS ),
			GetDlgItem( IDC_CRISP_OPTIONS )
		},
		{
			progressBar, GetDlgItem( IDC_PENDING_TEXT )
		} );

	HRESULT hr = work.create( this );
	if( FAILED( hr ) )
	{
		reportError( m_hWnd, L"CreateThreadpoolWork failed", nullptr, hr );
		EndDialog( IDCANCEL );
	}

	progressBar.SetRange32( 0, progressMaxInteger );
	progressBar.SetStep( 1 );

	sourceMediaPath.SetWindowText( appState.stringLoad( regValInput ) );
	const DWORD savedFormat = appState.dwordLoad( regValOutFormat, 0 );
	transcribeOutFormat.SetCurSel( savedFormat <= 5 ? static_cast<int>( savedFormat ) : 0 );
	transcribeOutputPath.SetWindowText( appState.stringLoad( regValOutPath ) );

	// Restore optional Silero VAD settings. Whisper itself remains the loaded GPU model.
	const std::wstring bundledVad = WhisperDesktop::EngineJobRuntimeProbe::bundledSileroVadPath();
	vadModelPath.SetWindowText( bundledVad.c_str() );
	vadModelPath.SetReadOnly( TRUE );
	vadModelBrowse.EnableWindow( FALSE );
	const uint32_t useVad = appState.dwordLoad( regValVadEnabled, 0u );
	vadEnabled.SetCheck( useVad ? BST_CHECKED : BST_UNCHECKED );

	if( appState.boolLoad( regValUseInputFolder ) )
		useInputFolder.SetCheck( BST_CHECKED );
	autoOpenEditor.SetCheck( appState.dwordLoad( regValAutoOpenEditor, 1u ) ? BST_CHECKED : BST_UNCHECKED );
	BOOL unused;
	onOutFormatChange( 0, 0, nullptr, unused );
	const BOOL whisperEnabled = isCrispAsr() ? FALSE : TRUE;
	::EnableWindow( GetDlgItem( IDC_LANGUAGE ), whisperEnabled );
	::EnableWindow( GetDlgItem( IDC_TRANSLATE ), whisperEnabled );
	::EnableWindow( GetDlgItem( IDC_REFINE_TERMS ), appState.model ? TRUE : FALSE );
	::EnableWindow( GetDlgItem( IDC_CAPTURE ), appState.model ? TRUE : FALSE );
	updateEngineSelectionControls();
	refreshQueueList();

	appState.lastScreenSave( SCREEN_TRANSCRIBE );
	appState.setupIcon( this );
	return 0;
}

void TranscribeDlg::captureResizeLayout()
{
	resizeAnchors_.clear();
	resizeShrinkCapacity_ = 0;
	resizeScrollOffset_ = 0;
	resizeScrollMax_ = 0;
	RECT client{};
	if( !::GetClientRect( m_hWnd, &client ) )
		return;
	resizeBaseClientWidth_ = client.right - client.left;
	resizeBaseClientHeight_ = client.bottom - client.top;
	RECT window{};
	if( ::GetWindowRect( m_hWnd, &window ) )
	{
		resizeMinWindowWidth_ = window.right - window.left;
		resizeMinWindowHeight_ = window.bottom - window.top;
	}
	EnumChildWindows( m_hWnd,
		[]( HWND child, LPARAM lParam ) -> BOOL
		{
			auto* self = reinterpret_cast<TranscribeDlg*>( lParam );
			RECT rect{};
			if( !::GetWindowRect( child, &rect ) )
				return TRUE;
			::MapWindowPoints( HWND_DESKTOP, self->m_hWnd, reinterpret_cast<POINT*>( &rect ), 2 );
			const int id = ::GetDlgCtrlID( child );
			const int width = rect.right - rect.left;
			const int height = rect.bottom - rect.top;
			const int rightGap = self->resizeBaseClientWidth_ - rect.right;
			const int bottomGap = self->resizeBaseClientHeight_ - rect.bottom;
			wchar_t className[ 64 ]{};
			const bool isStatic = ::GetClassNameW( child, className, 64 ) > 0 && ::lstrcmpW( className, L"Static" ) == 0;
			ResizeAnchor anchor;
			anchor.hwnd = child;
			anchor.orig = rect;
			// growRight/anchorRight must move as pairs: a control that slides
			// left on shrink needs its left neighbour tracking it, or they
			// collide (audit2 H5).
			anchor.growRight = width * 10 >= self->resizeBaseClientWidth_ * 9 ||
				id == IDC_PATH_MEDIA || id == IDC_PATH_RESULT || id == IDC_VAD_MODEL ||
				id == IDC_RESULT_SUMMARY || id == IDC_QUEUE_LIST || id == IDC_TRANSCRIBE_PROGRESS ||
				id == IDC_ENGINE_READINESS || id == IDC_QUEUE_GROUP || id == IDC_ENGINE_SELECTION ||
				id == IDC_MODEL_DESC || id == IDC_USE_INPUT_FOLDER || id == IDC_AUTO_OPEN_EDITOR ||
				id == IDC_OUTPUT_FORMAT;
			anchor.anchorRight = !anchor.growRight && ( rightGap <= 20 ||
				id == IDC_REFINE_TERMS || id == IDC_REVIEW_AUDIO );
			// The queue group box must track its growing list and anchored
			// buttons; group boxes are Button-class windows, so the tall
			// Static rule cannot see it (audit2 H5).
			anchor.growBottom = id == IDC_QUEUE_LIST || id == IDC_QUEUE_GROUP || ( isStatic && height >= 100 );
			if( id == IDC_QUEUE_LIST )
			{
				const int itemHeight = static_cast<int>( ::SendMessageW( child, LB_GETITEMHEIGHT, 0, 0 ) );
				anchor.minHeight = itemHeight > 0 ? itemHeight * 2 + 4 : height / 2;
				self->resizeShrinkCapacity_ = height - anchor.minHeight;
			}
			anchor.fixedFooter = id == IDC_BACK || id == IDC_CAPTURE || id == IDCANCEL;
			anchor.anchorBottom = !anchor.growBottom && !anchor.fixedFooter &&
				( bottomGap <= 34 || id == IDC_QUEUE_ADD || id == IDC_QUEUE_START || id == IDC_QUEUE_CANCEL ||
					( isStatic && bottomGap < 60 ) );
			self->resizeAnchors_.push_back( anchor );
			return TRUE;
		},
		reinterpret_cast<LPARAM>( this ) );
}

LRESULT TranscribeDlg::onSize( UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled )
{
	if( message == WM_DPICHANGED )
	{
		// The OS has already applied the new DPI to the dialog and its children.
		// Discard the old-DPI anchor snapshot before applying the suggested rect.
		resizeAnchors_.clear();
		resizeScrollOffset_ = 0;
		resizeScrollMax_ = 0;
		const RECT* suggested = reinterpret_cast<const RECT*>( lParam );
		if( suggested != nullptr )
			::SetWindowPos( m_hWnd, nullptr, suggested->left, suggested->top,
				suggested->right - suggested->left, suggested->bottom - suggested->top,
				SWP_NOZORDER | SWP_NOACTIVATE );
		::ShowScrollBar( m_hWnd, SB_VERT, FALSE );
		resizeScrollBarVisible_ = false;
		captureResizeLayout();
		fitDialogToWorkArea( m_hWnd );
		RECT fittedClient{};
		if( ::GetClientRect( m_hWnd, &fittedClient ) )
		{
			BOOL ignored = FALSE;
			onSize( WM_SIZE, SIZE_RESTORED,
				MAKELPARAM( fittedClient.right - fittedClient.left, fittedClient.bottom - fittedClient.top ), ignored );
		}
		return 0;
	}

	if( message == WM_VSCROLL )
	{
		int next = resizeScrollOffset_;
		SCROLLINFO info{ sizeof( info ) };
		info.fMask = SIF_TRACKPOS;
		::GetScrollInfo( m_hWnd, SB_VERT, &info );
		const int line = std::max( 16, ::GetSystemMetrics( SM_CYVSCROLL ) / 2 );
		switch( LOWORD( wParam ) )
		{
		case SB_LINEUP: next -= line; break;
		case SB_LINEDOWN: next += line; break;
		case SB_PAGEUP:
		case SB_PAGEDOWN:
		{
			RECT client{};
			const int page = ::GetClientRect( m_hWnd, &client )
				? std::max( 1, static_cast<int>( ( client.bottom - client.top ) / 2 ) )
				: std::max( 1, resizeBaseClientHeight_ / 2 );
			next += LOWORD( wParam ) == SB_PAGEUP ? -page : page;
			break;
		}
		case SB_THUMBPOSITION:
		case SB_THUMBTRACK: next = info.nTrackPos; break;
		case SB_TOP: next = 0; break;
		case SB_BOTTOM: next = resizeScrollMax_; break;
		default: return 0;
		}
		resizeScrollOffset_ = std::max( 0, std::min( next, resizeScrollMax_ ) );
		RECT client{};
		if( ::GetClientRect( m_hWnd, &client ) )
			return onSize( WM_SIZE, SIZE_RESTORED,
				MAKELPARAM( client.right - client.left, client.bottom - client.top ), handled );
		return 0;
	}

	if( message == WM_MOUSEWHEEL )
	{
		const int delta = GET_WHEEL_DELTA_WPARAM( wParam );
		if( delta == 0 )
			return 0;
		UINT lines = 3;
		::SystemParametersInfoW( SPI_GETWHEELSCROLLLINES, 0, &lines, 0 );
		int step = std::max( 16, ::GetSystemMetrics( SM_CYVSCROLL ) / 2 );
		if( lines == WHEEL_PAGESCROLL )
		{
			RECT client{};
			if( ::GetClientRect( m_hWnd, &client ) )
				step = std::max( 1, static_cast<int>( ( client.bottom - client.top ) * 9 / 10 ) );
		}
		else
			step *= static_cast<int>( std::min<UINT>( lines, 20u ) );
		const int next = resizeScrollOffset_ - ( delta / WHEEL_DELTA ) * step;
		resizeScrollOffset_ = std::max( 0, std::min( next, resizeScrollMax_ ) );
		RECT client{};
		if( ::GetClientRect( m_hWnd, &client ) )
			return onSize( WM_SIZE, SIZE_RESTORED,
				MAKELPARAM( client.right - client.left, client.bottom - client.top ), handled );
		return 0;
	}

	if( resizeAnchors_.empty() || resizeBaseClientWidth_ <= 0 ||
		resizeBaseClientHeight_ <= 0 || wParam == SIZE_MINIMIZED )
		return 0;

	const int clientWidth = static_cast<int>( LOWORD( lParam ) );
	const int clientHeight = static_cast<int>( HIWORD( lParam ) );
	const int dx = clientWidth - resizeBaseClientWidth_;
	const int dy = clientHeight - resizeBaseClientHeight_;
	// Keep the queue list at its two-row floor. Any additional vertical
	// compression is handled by scrolling the content above the pinned footer.
	const int dyEff = resizeShrinkCapacity_ > 0 && dy < -resizeShrinkCapacity_
		? -resizeShrinkCapacity_ : dy;

	struct ChildPosition
	{
		HWND hwnd = nullptr;
		RECT rect{};
		bool fixedFooter = false;
	};
	std::vector<ChildPosition> positions;
	positions.reserve( resizeAnchors_.size() );
	int contentBottom = 0;
	int footerTop = clientHeight;
	for( const auto& anchor : resizeAnchors_ )
	{
		RECT rect = anchor.orig;
		if( anchor.growRight )
			rect.right += dx;
		else if( anchor.anchorRight )
		{
			rect.left += dx;
			rect.right += dx;
		}
		if( anchor.growBottom )
		{
			rect.bottom += dyEff;
			const int minHeight = anchor.minHeight > 0
				? anchor.minHeight : ( anchor.orig.bottom - anchor.orig.top ) / 2;
			if( rect.bottom - rect.top < minHeight )
				rect.bottom = rect.top + minHeight;
		}
		else if( anchor.anchorBottom )
		{
			rect.top += dyEff;
			rect.bottom += dyEff;
		}
		if( anchor.fixedFooter )
		{
			rect.top += dy;
			rect.bottom += dy;
			footerTop = std::min( footerTop, static_cast<int>( rect.top ) );
		}
		else
			contentBottom = std::max( contentBottom, static_cast<int>( rect.bottom ) );
		if( rect.right - rect.left < 8 )
			rect.right = rect.left + 8;
		if( rect.bottom - rect.top < 8 )
			rect.bottom = rect.top + 8;
		positions.push_back( { anchor.hwnd, rect, anchor.fixedFooter } );
	}

	resizeScrollMax_ = std::max( 0, contentBottom - footerTop );
	resizeScrollOffset_ = std::max( 0, std::min( resizeScrollOffset_, resizeScrollMax_ ) );
	const bool needScrollBar = resizeScrollMax_ > 0;
	if( needScrollBar != resizeScrollBarVisible_ )
	{
		resizeScrollBarVisible_ = needScrollBar;
		::ShowScrollBar( m_hWnd, SB_VERT, needScrollBar );
		RECT client{};
		if( ::GetClientRect( m_hWnd, &client ) )
			return onSize( WM_SIZE, SIZE_RESTORED,
				MAKELPARAM( client.right - client.left, client.bottom - client.top ), handled );
		return 0;
	}

	SCROLLINFO scrollInfo{ sizeof( scrollInfo ) };
	scrollInfo.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
	scrollInfo.nMin = 0;
	scrollInfo.nMax = std::max( 1, std::max( contentBottom, footerTop ) ) - 1;
	scrollInfo.nPage = static_cast<UINT>( std::max( 1, footerTop ) );
	scrollInfo.nPos = resizeScrollOffset_;
	::SetScrollInfo( m_hWnd, SB_VERT, &scrollInfo, TRUE );

	for( auto& position : positions )
	{
		if( !position.fixedFooter )
		{
			position.rect.top -= resizeScrollOffset_;
			position.rect.bottom -= resizeScrollOffset_;
		}
		::SetWindowPos( position.hwnd, nullptr,
			position.rect.left, position.rect.top,
			position.rect.right - position.rect.left,
			position.rect.bottom - position.rect.top,
			SWP_NOZORDER | SWP_NOACTIVATE );
	}
	return 0;
}

LRESULT TranscribeDlg::onGetMinMaxInfo( UINT, WPARAM, LPARAM lParam, BOOL& )
{
	if( resizeMinWindowWidth_ > 0 && resizeMinWindowHeight_ > 0 )
	{
		auto* minMax = reinterpret_cast<MINMAXINFO*>( lParam );
		int minWidth = resizeMinWindowWidth_ * 3 / 4;
		int minHeight = resizeMinWindowHeight_ * 3 / 4;
		const HMONITOR monitor = ::MonitorFromWindow( m_hWnd, MONITOR_DEFAULTTONEAREST );
		MONITORINFO info{ sizeof( info ) };
		if( monitor != nullptr && ::GetMonitorInfoW( monitor, &info ) )
		{
			minWidth = std::min( minWidth, std::max( 1, static_cast<int>( info.rcWork.right - info.rcWork.left - 16 ) ) );
			minHeight = std::min( minHeight, std::max( 1, static_cast<int>( info.rcWork.bottom - info.rcWork.top - 16 ) ) );
		}
		minMax->ptMinTrackSize.x = minWidth;
		minMax->ptMinTrackSize.y = minHeight;
	}
	return 0;
}

void TranscribeDlg::printModelDescription()
{
	if( isCrispAsr() )
	{
		CString text = L"CrispASR — ";
		CString backend = appState.stringLoad( L"crispAsrBackend" );
		if( backend.IsEmpty() ) backend = L"parakeet";
		CString model = appState.stringLoad( L"crispAsrModel" );
		const bool autoModel = model.IsEmpty() || model.CompareNoCase( L"auto" ) == 0;
		if( backend.CompareNoCase( L"auto" ) == 0 )
			text += autoModel ? L"Parakeet default download" : L"automatic backend detection";
		else
			text += backend;
		text += L" — ";
		if( model.IsEmpty() || model.CompareNoCase( L"auto" ) == 0 )
			text += L"automatic model download";
		else
			text += ::PathFindFileName( model );
		modelDesc.SetWindowText( text );
		return;
	}
	if( appState.model == nullptr )
	{
		if( !appState.source.path.IsEmpty() )
		{
			CString text = L"External engine model \"";
			text += ::PathFindFileName( (LPCTSTR)appState.source.path );
			text += L"\", ";
			const int64_t cb = appState.source.sizeInBytes;
			if( cb < 1 << 30 )
				text.AppendFormat( L"%.1f MB", (double)cb * ( 1.0 / ( 1 << 20 ) ) );
			else
				text.AppendFormat( L"%.2f GB", (double)cb * ( 1.0 / ( 1 << 30 ) ) );
			const auto format = inspectWhisperModelFormat( appState.source.path );
			text += L" on disk, ";
			text += format == WhisperDesktop::ModelFormat::ClassicGgml
				? L"classic GGML (.bin)" : format == WhisperDesktop::ModelFormat::Gguf
				? L"GGUF (.gguf)" : L"unknown format";
			text += L" - built-in model not loaded";
			modelDesc.SetWindowText( text );
			return;
		}
		modelDesc.SetWindowText( L"No Whisper model is loaded." );
		return;
	}
	CString text;
	if( S_OK == appState.model->isMultilingual() )
		text = L"Multilingual";
	else
		text = L"Single-language";
	text += L" model \"";
	LPCTSTR path = appState.source.path;
	path = ::PathFindFileName( path );
	text += path;
	text += L"\", ";
	const int64_t cb = appState.source.sizeInBytes;
	if( cb < 1 << 30 )
	{
		constexpr double mul = 1.0 / ( 1 << 20 );
		double mb = (double)cb * mul;
		text.AppendFormat( L"%.1f MB", mb );
	}
	else
	{
		constexpr double mul = 1.0 / ( 1 << 30 );
		double gb = (double)cb * mul;
		text.AppendFormat( L"%.2f GB", gb );
	}
	text += L" on disk, ";
	text += implString( appState.source.impl );
	text += L" implementation";
	modelDesc.SetWindowText( text );
}

// Populate the "Output Format" combobox
void TranscribeDlg::populateOutputFormats()
{
	transcribeOutFormat.AddString( L"None" );
	transcribeOutFormat.AddString( L"Text file" );
	transcribeOutFormat.AddString( isCrispAsr() ? L"CSV with timestamps" : L"Text with timestamps" );
	transcribeOutFormat.AddString( L"SubRip subtitles" );
	transcribeOutFormat.AddString( L"WebVTT subtitles" );
	transcribeOutFormat.AddString( L"SubRip subtitles, word level" );
}

// The enum values should match 0-based indices of the combobox items
enum struct TranscribeDlg::eOutputFormat : uint8_t
{
	None = 0,
	Text = 1,
	TextTimestamps = 2,
	SubRip = 3,
	WebVTT = 4,
	SubRipWords = 5,
};

enum struct TranscribeDlg::eVisualState : uint8_t
{
	Idle = 0,
	Running = 1,
	Stopping = 2,
	Committing = 3
};

// CBN_SELCHANGE notification for IDC_OUTPUT_FORMAT combobox
LRESULT TranscribeDlg::onOutFormatChange( UINT, INT, HWND, BOOL& bHandled )
{
	BOOL enabled = transcribeOutFormat.GetCurSel() != 0;
	useInputFolder.EnableWindow( enabled );

	if( isChecked( useInputFolder ) && enabled )
	{
		enabled = FALSE;
		setOutputPath();
	}
	transcribeOutputPath.EnableWindow( enabled );
	transcribeOutputBrowse.EnableWindow( enabled );
	updateEngineReadiness();

	return 0;
}

// EN_CHANGE notification for IDC_PATH_MEDIA edit box
LRESULT TranscribeDlg::onInputChange( UINT, INT, HWND, BOOL& )
{
	if( useInputFolder.IsWindowEnabled() && isChecked( useInputFolder ) )
		setOutputPath();
	updateEngineReadiness();
	return 0;
}

LRESULT TranscribeDlg::onOutputChange( UINT, INT, HWND, BOOL& )
{
	updateEngineReadiness();
	return 0;
}

void TranscribeDlg::onBrowseMedia()
{
	LPCTSTR title = L"Input audio file to transcribe";
	LPCTSTR filters = L"Multimedia Files\0*.wav;*.wave;*.mp3;*.flac;*.wma;*.mp4;*.mpeg4;*.mkv;*.m4a\0\0";

	CString path;
	sourceMediaPath.GetWindowText( path );
	if( !getOpenFileName( m_hWnd, title, filters, path ) )
		return;
	sourceMediaPath.SetWindowText( path );
	if( useInputFolder.IsWindowEnabled() && useInputFolder.GetCheck() == BST_CHECKED )
		setOutputPath( path );
	updateEngineReadiness();
}

static const LPCTSTR outputFilters = L"Text files (*.txt)\0*.txt\0Text with timestamps (*.txt)\0*.txt\0SubRip subtitles (*.srt)\0*.srt\0WebVTT subtitles (*.vtt)\0*.vtt\0SubRip subtitles, word level (*.srt)\0*.srt\0\0";
static const std::array<LPCTSTR, 5> outputExtensions =
{
	L".txt", L".txt", L".srt", L".vtt", L".srt"
};
static LPCTSTR outputExtensionForFormat( int formatIndex, bool crisp )
{
	if( formatIndex == 2 && crisp ) return L".csv";
	if( formatIndex < 1 || formatIndex > (int)outputExtensions.size() ) return L".txt";
	return outputExtensions[ (size_t)formatIndex - 1 ];
}
static const LPCTSTR outputFiltersWhisper =
	L"Text files (*.txt)\0*.txt\0Text with timestamps (*.txt)\0*.txt\0SubRip subtitles (*.srt)\0*.srt\0WebVTT subtitles (*.vtt)\0*.vtt\0SubRip subtitles, word level (*.srt)\0*.srt\0\0";
static const LPCTSTR outputFiltersCrispAsr =
	L"Text files (*.txt)\0*.txt\0CSV timestamps (*.csv)\0*.csv\0SubRip subtitles (*.srt)\0*.srt\0WebVTT subtitles (*.vtt)\0*.vtt\0SubRip subtitles, word level (*.srt)\0*.srt\0\0";

void TranscribeDlg::setOutputPath( const CString& input )
{
	const int format = transcribeOutFormat.GetCurSel();
	if( format <= 0 || format > (int)outputExtensions.size() )
		return;
	const LPCTSTR ext = outputExtensionForFormat( format, isCrispAsr() );
	CString path = input;
	path.Trim();
	const bool renamed = PathRenameExtension( path.GetBufferSetLength( path.GetLength() + 4 ), ext );
	path.ReleaseBuffer();
	if( !renamed )
		return;
	transcribeOutputPath.SetWindowText( path );
}

void TranscribeDlg::setOutputPath()
{
	CString path;
	if( !sourceMediaPath.GetWindowText( path ) )
		return;
	if( path.GetLength() <= 0 )
		return;
	setOutputPath( path );
}

void TranscribeDlg::onInputFolderCheck()
{
	const bool checked = isChecked( useInputFolder );

	BOOL enableOutput = checked ? FALSE : TRUE;
	transcribeOutputPath.EnableWindow( enableOutput );
	transcribeOutputBrowse.EnableWindow( enableOutput );

	if( checked )
		setOutputPath();
	updateEngineReadiness();
}

void TranscribeDlg::onBrowseOutput()
{
	const DWORD origFilterIndex = (DWORD)transcribeOutFormat.GetCurSel() - 1;
	const bool crisp = isCrispAsr();

	LPCTSTR title = L"Output Text File";
	CString path;
	transcribeOutputPath.GetWindowText( path );
	DWORD filterIndex = origFilterIndex;
	if( !getSaveFileName( m_hWnd, title, crisp ? outputFiltersCrispAsr : outputFiltersWhisper, path, &filterIndex ) )
		return;

	LPCTSTR ext = PathFindExtension( path );
	if( 0 == *ext && filterIndex < outputExtensions.size() )
	{
		wchar_t* const buffer = path.GetBufferSetLength( path.GetLength() + 5 );
		PathRenameExtension( buffer, outputExtensionForFormat( (int)filterIndex + 1, crisp ) );
		path.ReleaseBuffer();
	}

	transcribeOutputPath.SetWindowText( path );
	if( filterIndex != origFilterIndex )
		transcribeOutFormat.SetCurSel( filterIndex + 1 );
	updateEngineReadiness();
}


void TranscribeDlg::onBrowseVadModel()
{
	vadModelPath.SetWindowText( WhisperDesktop::EngineJobRuntimeProbe::bundledSileroVadPath().c_str() );
}

void TranscribeDlg::updateVadControls()
{
	if( isCrispAsr() )
	{
		vadEnabled.EnableWindow( FALSE );
		vadModelPath.EnableWindow( FALSE );
		vadModelBrowse.EnableWindow( FALSE );
		return;
	}
	const bool runtimeAvailable = loadOnnxRuntimeFromApplicationFolder() != nullptr;
	if( !runtimeAvailable )
	{
		vadEnabled.SetCheck( BST_UNCHECKED );
		vadEnabled.SetWindowText( L"Silero VAD unavailable (onnxruntime.dll missing)" );
	}
	else
	{
		const std::wstring bundledModel = WhisperDesktop::EngineJobRuntimeProbe::bundledSileroVadPath();
		if( bundledModel.empty() || !PathFileExists( bundledModel.c_str() ) )
		{
			vadEnabled.SetCheck( BST_UNCHECKED );
			vadEnabled.SetWindowText( L"Silero VAD unavailable (bundled model missing)" );
		}
		else
			vadEnabled.SetWindowText( L"Use bundled Silero VAD (speech detection)" );
	}

	const std::wstring bundledModel = WhisperDesktop::EngineJobRuntimeProbe::bundledSileroVadPath();
	const bool modelAvailable = !bundledModel.empty() && PathFileExists( bundledModel.c_str() );
	const BOOL enabled = runtimeAvailable && modelAvailable && isChecked( vadEnabled ) ? TRUE : FALSE;
	vadEnabled.EnableWindow( runtimeAvailable && modelAvailable ? TRUE : FALSE );
	vadModelPath.EnableWindow( FALSE );
	vadModelBrowse.EnableWindow( FALSE );
}

void TranscribeDlg::onVadChange()
{
	updateVadControls();
}

static bool findVulkanEngine( CString& exePath, bool gguf = false, CString* verificationReason = nullptr )
{
	if( verificationReason != nullptr )
		verificationReason->Empty();
	CString directory;
	if( !getApplicationDirectory( directory ) )
		return false;

	std::wstring resolvedPath;
	std::wstring reason;
	const bool found = WhisperDesktop::WindowsEngineBinaryLocator::findInDirectory(
		std::wstring( directory.GetString(), (size_t)directory.GetLength() ),
		gguf ? WhisperDesktop::EngineBackend::EngineFamily::TranscribeCpp
			: WhisperDesktop::EngineBackend::EngineFamily::WhisperCpp,
		WhisperDesktop::EngineBackend::ComputeBackend::Vulkan,
		WhisperDesktop::EngineBackend::TargetPlatform::Windows,
		resolvedPath, reason );
	if( !resolvedPath.empty() )
		exePath = resolvedPath.c_str();
	if( verificationReason != nullptr && !reason.empty() )
		*verificationReason = reason.c_str();
	return found;
}

static bool findCudaEngine( CString& exePath, CString* verificationReason,
	const CString& engineRoot, const CString& configuredRoot,
	const std::atomic<bool>* cancellation = nullptr )
{
	if( verificationReason != nullptr ) verificationReason->Empty();
	CString directory;
	if( !getApplicationDirectory( directory ) ) return false;
	std::wstring resolvedPath, reason;
	const bool found = WhisperDesktop::WindowsEngineBinaryLocator::findInDirectories(
		std::wstring( directory.GetString(), static_cast<std::size_t>( directory.GetLength() ) ),
		std::wstring( (LPCWSTR)engineRoot ),
		WhisperDesktop::EngineBackend::EngineFamily::WhisperCpp,
		WhisperDesktop::EngineBackend::ComputeBackend::Cuda,
		WhisperDesktop::EngineBackend::TargetPlatform::Windows, resolvedPath, reason );
	if( !found )
	{
		if( verificationReason != nullptr && !reason.empty() ) *verificationReason = reason.c_str();
		return false;
	}
	WhisperDesktop::CudaRuntimeResolver::Result runtime;
	const std::wstring runtimeRoot( configuredRoot.GetString(), static_cast<std::size_t>( configuredRoot.GetLength() ) );
	if( !WhisperDesktop::CudaRuntimeResolver::scan( resolvedPath, runtimeRoot,
		WhisperDesktop::CudaRuntimeResolver::parentDirectory( resolvedPath ), runtime,
		WhisperDesktop::CudaRuntimeResolver::classicWhisperBuildSpec(), cancellation ) )
	{
		if( verificationReason != nullptr ) *verificationReason = runtime.reason.c_str();
		return false;
	}
	std::wstring driverProbeReason;
	const std::wstring applicationDirectory( directory.GetString(), static_cast<std::size_t>( directory.GetLength() ) );
	if( !WhisperDesktop::CudaDeviceProbe::probe( runtime, applicationDirectory, cancellation, driverProbeReason ) )
	{
		if( verificationReason != nullptr ) *verificationReason = driverProbeReason.c_str();
		return false;
	}
	exePath = resolvedPath.c_str();
	if( verificationReason != nullptr ) *verificationReason = runtime.reason.c_str();
	return true;
}

static bool findTranscribeCudaEngine( CString& exePath, CString* verificationReason,
	const CString& engineRoot, const CString& configuredRoot,
	const std::atomic<bool>* cancellation = nullptr )
{
	if( verificationReason != nullptr ) verificationReason->Empty();
	CString directory;
	if( !getApplicationDirectory( directory ) ) return false;
	std::wstring resolvedPath;
	std::wstring locatorReason;
	if( !WhisperDesktop::WindowsEngineBinaryLocator::findInDirectories(
		std::wstring( (LPCWSTR)directory, static_cast<std::size_t>( directory.GetLength() ) ),
		std::wstring( (LPCWSTR)engineRoot ),
		WhisperDesktop::EngineBackend::EngineFamily::TranscribeCpp,
		WhisperDesktop::EngineBackend::ComputeBackend::Cuda,
		WhisperDesktop::EngineBackend::TargetPlatform::Windows, resolvedPath, locatorReason ) )
	{
		if( verificationReason != nullptr ) *verificationReason = locatorReason.c_str();
		return false;
	}
	std::wstring runtimeRoot( configuredRoot.GetString(), static_cast<std::size_t>( configuredRoot.GetLength() ) );
	WhisperDesktop::CudaRuntimeResolver::Result runtime;
	if( !WhisperDesktop::CudaRuntimeResolver::scan( resolvedPath, runtimeRoot,
		WhisperDesktop::CudaRuntimeResolver::parentDirectory( resolvedPath ), runtime,
		WhisperDesktop::CudaRuntimeResolver::transcribeCppBuildSpec(), cancellation ) )
	{
		if( verificationReason != nullptr ) *verificationReason = runtime.reason.c_str();
		return false;
	}
	std::wstring driverProbeReason;
	const std::wstring applicationDirectory( directory.GetString(), static_cast<std::size_t>( directory.GetLength() ) );
	if( !WhisperDesktop::CudaDeviceProbe::probe( runtime, applicationDirectory, cancellation, driverProbeReason ) )
	{
		if( verificationReason != nullptr ) *verificationReason = driverProbeReason.c_str();
		return false;
	}
	exePath = resolvedPath.c_str();
	if( verificationReason != nullptr ) *verificationReason = runtime.reason.c_str();
	return true;
}

static bool findCrispAsrEngine( CString& exePath )
{
	CString directory;
	if( !getApplicationDirectory( directory ) )
		return false;
	std::wstring resolvedPath;
	if( !WhisperDesktop::CrispAsrEngineLocator::findInDirectory(
		std::wstring( (LPCWSTR)directory, static_cast<std::size_t>( directory.GetLength() ) ),
		resolvedPath ) )
		return false;
	exePath = resolvedPath.c_str();
	return true;
}

static bool chooseUnusedOutputPath( const CString& requested, CString& result )
{
	const std::wstring original( (LPCWSTR)requested, static_cast<std::size_t>( requested.GetLength() ) );
	auto exists = []( const std::wstring& path ) noexcept
	{
		return PathFileExistsW( path.c_str() ) != FALSE;
	};
	std::wstring candidate;
	if( !WhisperDesktop::chooseUnusedOutputPath( original, exists, candidate ) )
		return false;
	result = candidate.c_str();
	return true;
}


namespace
{

	struct RefinementReviewRow
	{
		std::string current;
		std::string replacement;
		std::string context;
		CString matchType;
		CString audioStatus;
		size_t occurrences = 0;
	};


	struct RefinementAudioEvidence
	{
		bool hasText = false;
		bool supportsCandidate = false;
		float minimumProbability = 1.0f;
		std::string heard;
	};

	static void refinementContextForEdit( const std::string& file,
		const WhisperDesktop::Refinement::Edit& edit,
		WhisperDesktop::Refinement::Format format,
		std::string& before, std::string& after )
	{
		const size_t previous = edit.begin == 0 ? std::string::npos : file.rfind( '\n', edit.begin - 1 );
		const size_t lineStart = previous == std::string::npos ? 0 : previous + 1;
		const size_t lineEnd = file.find_first_of( "\r\n", edit.end );
		size_t payloadStart = lineStart;
		if( format == WhisperDesktop::Refinement::Format::Text )
		{
			const size_t close = file.find( ']', lineStart );
			if( close != std::string::npos && close < edit.begin )
			{
				payloadStart = close + 1;
				while( payloadStart < edit.begin && ( file[payloadStart] == ' ' || file[payloadStart] == '\t' ) )
					++payloadStart;
			}
		}
		before = file.substr( payloadStart, edit.begin - payloadStart );
		after = file.substr( edit.end, lineEnd == std::string::npos ? std::string::npos : lineEnd - edit.end );
	}

	static bool verifyRefinementAudio( const std::string& file,
		WhisperDesktop::Refinement::Format format,
		const WhisperDesktop::Refinement::Edit& edit,
		const std::string& before, const std::string& after,
		Whisper::iAudioBuffer* audio, Whisper::iContext* verifier,
		RefinementAudioEvidence& evidence )
	{
		using namespace Whisper;
		using namespace WhisperDesktop::Refinement;
		constexpr uint64_t second = 10'000'000;
		uint64_t cueBegin = 0, cueEnd = 0;
		if( !audio || !verifier || !cueTimeAt( file, format, edit.begin, cueBegin, cueEnd ) ||
			cueEnd <= cueBegin || cueEnd - cueBegin > 23 * second )
			return false;

		const float* const pcm = audio->getPcmMono();
		const size_t samples = audio->countSamples();
		if( !pcm || !samples ) return false;
		const uint64_t duration = (uint64_t)samples * 625;
		if( cueEnd > duration ) return false;

		const uint64_t clipBegin = cueBegin > 2 * second ? cueBegin - 2 * second : 0;
		const uint64_t clipEnd = std::min( duration, cueEnd + 2 * second );
		const size_t firstSample = (size_t)( clipBegin / 625 );
		const size_t lastSample = (size_t)( clipEnd / 625 );
		if( lastSample <= firstSample || lastSample > samples ) return false;

		CComPtr<iAudioBuffer> clip;
		if( FAILED( WhisperDesktop::BuiltinWhisperAudioBuffer::create( pcm + firstSample, lastSample - firstSample, 0, clip ) ) )
			return false;

		sFullParams params{};
		if( FAILED( verifier->fullDefaultParams( eSamplingStrategy::Greedy, &params ) ) )
			return false;
		params.language = findLanguageKeyA( "fa" );
		params.setFlag( eFullParamsFlags::NoContext );
		params.resetFlag( eFullParamsFlags::PrintRealtime );
		params.resetFlag( eFullParamsFlags::Translate );
		if( verifier->runFull( params, clip ) != S_OK )
			return false;

		CComPtr<iTranscribeResult> result;
		sTranscribeLength length{};
		if( FAILED( verifier->getResults( eResultFlags::Tokens | eResultFlags::Timestamps, &result ) ) ||
			FAILED( result->getSize( length ) ) || !result->getTokens() || !length.countTokens )
			return false;

		for( uint32_t i = 0; i < length.countTokens; ++i )
		{
			const sToken& token = result->getTokens()[i];
			if( token.flags & eTokenFlags::Special ) continue;
			if( !token.text || !( token.probability >= 0.0f && token.probability <= 1.0f ) )
				return false;
			evidence.minimumProbability = std::min( evidence.minimumProbability, token.probability );
			evidence.heard += token.text;
		}
		if( evidence.heard.empty() ) return false;

		evidence.hasText = true;
		evidence.supportsCandidate = evidence.minimumProbability >= 0.80f &&
			audioSupportsCandidate( before, after, edit.term, evidence.heard );
		return true;
	}

	static std::string utf8FromWide( const CString& value )
	{
		const int length = value.GetLength();
		if( !length ) return std::string();
		const int needed = WideCharToMultiByte( CP_UTF8, 0, value, length, nullptr, 0, nullptr, nullptr );
		if( needed <= 0 ) return std::string();
		std::string out( (size_t)needed, '\0' );
		WideCharToMultiByte( CP_UTF8, 0, value, length, out.data(), needed, nullptr, nullptr );
		return out;
	}

	static std::wstring wideFromUtf8( const std::string& value )
	{
		if( value.empty() ) return std::wstring();
		const int needed = MultiByteToWideChar( CP_UTF8, 0, value.data(), (int)value.size(), nullptr, 0 );
		if( needed <= 0 ) return std::wstring();
		std::wstring out( (size_t)needed, L'\0' );
		MultiByteToWideChar( CP_UTF8, 0, value.data(), (int)value.size(), out.data(), needed );
		return out;
	}

	static std::string tsvField( const std::string& value )
	{
		std::string out = value;
		for( char& c : out )
			if( c == '\t' || c == '\r' || c == '\n' ) c = ' ';
		return out;
	}

	// Quiet moments in the recording (ms timestamps), for silence-aware
	// auto-split in the transcript editor. Empty when the energy map is
	// unreliable or no audio is available; the editor then falls back to
	// proportional splits.
	static std::string computeSilenceCutPoints( Whisper::iAudioBuffer* audioBuffer )
	{
		if( !audioBuffer || !audioBuffer->getPcmMono() || !audioBuffer->countSamples() )
			return std::string();
		const WhisperDesktop::AudioVerify::SpeechMap map =
			WhisperDesktop::AudioVerify::analyseEnergy( audioBuffer->getPcmMono(), audioBuffer->countSamples() );
		if( !map.reliable || map.db.size() < 200 )
			return std::string();
		std::vector<float> sorted = map.db;
		const size_t n = sorted.size();
		std::nth_element( sorted.begin(), sorted.begin() + n / 10, sorted.end() );
		const float floorDb = sorted[ n / 10 ];
		std::nth_element( sorted.begin(), sorted.begin() + n * 95 / 100, sorted.end() );
		const float ceilDb = sorted[ n * 95 / 100 ];
		const float range = ceilDb - floorDb;
		if( range < 15.0f )
			return std::string();
		const float quietDb = floorDb + 0.18f * range;
		std::string payload;
		long long lastMs = -300;
		for( size_t f = 0; f < n; )
		{
			if( map.db[ f ] >= quietDb ) { ++f; continue; }
			size_t end = f;
			float minDb = map.db[ f ];
			size_t minFrame = f;
			while( end < n && map.db[ end ] < quietDb )
			{
				if( map.db[ end ] < minDb ) { minDb = map.db[ end ]; minFrame = end; }
				++end;
			}
			if( end - f >= 15 )
			{
				const long long ms = (long long)( (double)minFrame *
					WhisperDesktop::AudioVerify::SpeechMap::hop * 1000.0 /
					(double)WhisperDesktop::AudioVerify::sampleRate + 0.5 );
				if( ms - lastMs >= 300 )
				{
					if( !payload.empty() ) payload += ',';
					payload += std::to_string( ms );
					lastMs = ms;
				}
			}
			f = end;
		}
		return payload;
	}
}


// Standalone transcript refinement. Audio verification is optional and uses
// the already-loaded Whisper model; the editor Toolbox carries the review.
void TranscribeDlg::onRefineOutput()
{
	CString path;
	transcribeOutputPath.GetWindowText( path );
	if( !PathFileExists( path ) ) path.Empty();
	if( !getOpenFileName( m_hWnd, L"Refine Persian transcript - select TXT, segment SRT or VTT",
		L"WhisperDesktop transcripts\0*.txt;*.srt;*.vtt\0\0", path ) ) return;
	openPostEditor( path, CString() );
}

void TranscribeDlg::openPostEditor( const CString& path, const CString& audioHintPath )
{
	using namespace WhisperDesktop::Refinement;
	CString ext = path.Right( 4 );
	ext.MakeLower();
	if( ext != L".txt" && ext != L".srt" && ext != L".vtt" )
		return transcribeError( L"Select a TXT, segment SRT or VTT file." );

	try
	{
		CAtlFile input;
		ULONGLONG length = 0;
		if( FAILED( input.Create( path, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING ) ) ||
			FAILED( input.GetSize( length ) ) || !length || length > 4 * 1024 * 1024 )
			return transcribeError( L"Cannot read transcript. Select a nonempty file up to 4 MiB." );

		std::string file( (size_t)length, '\0' );
		DWORD got = 0;
		if( FAILED( input.Read( file.data(), (DWORD)length, got ) ) || got != length ||
			file.find( '\0' ) != std::string::npos ||
			!MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, file.data(), (int)length, nullptr, 0 ) )
			return transcribeError( L"Could not read a valid UTF-8 transcript." );

		const Format format = ext == L".txt" ? Format::Text : ext == L".srt" ? Format::Srt : Format::Vtt;
		const auto edits = suggest( file, format );
		const auto groups = groupEdits( file, edits );

		// Audio evidence is optional. It is summarized in the editor's Toolbox; raw
		// second-pass text is intentionally not shown because low-confidence output
		// can be garbled and is not useful evidence to the reviewer.
		CComPtr<Whisper::iAudioBuffer> audio;
		CComPtr<Whisper::iContext> audioVerifier;
		std::vector<CString> audioStatus( groups.size(), L"Not run" );
		bool hasTimedCandidate = false;
		for( const auto& group : groups )
		{
			for( const Edit& edit : group.occurrences )
			{
				uint64_t begin = 0, finish = 0;
				if( cueTimeAt( file, format, edit.begin, begin, finish ) && finish > begin &&
					finish - begin <= 23 * 10'000'000ULL )
				{
					hasTimedCandidate = true;
					break;
				}
			}
			if( hasTimedCandidate ) break;
		}

		if( !hasTimedCandidate )
			std::fill( audioStatus.begin(), audioStatus.end(), L"No timestamps" );
		else
		{
			CString audioPath;
			bool runAudioCheck = false;
			const bool hintMode = !audioHintPath.IsEmpty();
			if( hintMode )
			{
				audioPath = audioHintPath;
				runAudioCheck = appState.model != nullptr && PathFileExists( audioPath ) != FALSE;
				if( !runAudioCheck )
					std::fill( audioStatus.begin(), audioStatus.end(), L"Not checked" );
			}
			else
			{
				const int choice = MessageBox(
					L"Would you like an optional audio check using the already-loaded Whisper model? It may be inconclusive.\n\nYes: select the original audio and check up to 24 suggestions.\nNo: review the transcript only.\nCancel: stop.",
					L"Optional audio check", MB_ICONQUESTION | MB_YESNOCANCEL | MB_DEFBUTTON2 );
				if( choice == IDCANCEL ) return;
				if( choice == IDYES )
				{
					if( !appState.model )
						return transcribeError( L"No built-in Whisper model is currently loaded for the optional audio check." );
					sourceMediaPath.GetWindowText( audioPath );
					if( !PathFileExists( audioPath ) ) audioPath.Empty();
					if( !getOpenFileName( m_hWnd, L"Select the original audio for verification",
						L"Audio files\0*.wav;*.wave;*.mp3;*.flac;*.wma;*.mp4;*.m4a;*.mkv\0All files\0*.*\0\0", audioPath ) )
						return;
					runAudioCheck = true;
				}
			}
			if( runAudioCheck )
			{

				CComPtr<Whisper::iAudioReader> reader;
				int64_t audioDuration = 0;
				HRESULT audioHr = appState.mediaFoundation->openAudioFile( audioPath, false, &reader );
				if( SUCCEEDED( audioHr ) && reader ) audioHr = reader->getDuration( audioDuration );
				const bool audioOpen = SUCCEEDED( audioHr ) && reader &&
					audioDuration > 0 && audioDuration <= 90LL * 60 * 10'000'000;
				if( !audioOpen )
				{
					if( hintMode )
						std::fill( audioStatus.begin(), audioStatus.end(), L"Not checked" );
					else
						return transcribeError( L"Audio verification supports readable recordings up to 90 minutes.", audioHr );
				}
				else
				{
					audioHr = appState.mediaFoundation->loadAudioFile( audioPath, false, &audio );
					if( FAILED( audioHr ) || !audio || !audio->getPcmMono() || !audio->countSamples() )
					{
						if( hintMode )
							std::fill( audioStatus.begin(), audioStatus.end(), L"Not checked" );
						else
							return transcribeError( L"Could not load mono audio for the optional second pass.", audioHr );
					}
					else
					{
						audioHr = appState.model->createContext( &audioVerifier );
						if( FAILED( audioHr ) || !audioVerifier )
						{
							if( hintMode )
								std::fill( audioStatus.begin(), audioStatus.end(), L"Not checked" );
							else
								return transcribeError( L"Could not create a fresh Whisper context for audio verification.", audioHr );
						}
						else
						{
							unsigned audioAttempts = 0;
							for( size_t i = 0; i < groups.size(); ++i )
							{
								if( audioAttempts >= 24 )
								{
									audioStatus[i] = L"Not checked (24-item limit)";
									continue;
								}

								const Edit* sample = nullptr;
								for( const Edit& edit : groups[i].occurrences )
								{
									uint64_t begin = 0, finish = 0;
									if( cueTimeAt( file, format, edit.begin, begin, finish ) && finish > begin &&
										finish - begin <= 23 * 10'000'000ULL )
									{
										sample = &edit;
										break;
									}
								}
								if( !sample )
								{
									audioStatus[i] = L"No usable timestamp";
									continue;
								}

								std::string before, after;
								refinementContextForEdit( file, *sample, format, before, after );
								RefinementAudioEvidence checked;
								++audioAttempts;
								if( verifyRefinementAudio( file, format, *sample, before, after, audio, audioVerifier, checked ) )
								{
									if( checked.supportsCandidate )
										audioStatus[i] = L"Supports (one sample)";
									else if( checked.minimumProbability < 0.80f )
										audioStatus[i] = L"Inconclusive (low confidence)";
									else
										audioStatus[i] = L"Not confirmed";
								}
								else
									audioStatus[i] = L"No usable result";
							}
						}
					}
				}
			}
		}

		std::vector<RefinementReviewRow> reviewRows;
		reviewRows.reserve( groups.size() );
		for( size_t i = 0; i < groups.size(); ++i )
		{
			const auto& group = groups[i];
			const Edit& first = group.occurrences.front();
			const size_t previousLine = first.begin == 0 ? std::string::npos : file.rfind( '\n', first.begin - 1 );
			const size_t lineStart = previousLine == std::string::npos ? 0 : previousLine + 1;
			const size_t lineEnd = file.find_first_of( "\r\n", first.end );

			RefinementReviewRow row;
			row.current = group.source;
			row.replacement = group.term;
			row.context = file.substr( lineStart, lineEnd == std::string::npos ? std::string::npos : lineEnd - lineStart );
			row.matchType = group.dictionary ? L"Pronunciation alias" :
				( group.observed ? L"Seen elsewhere" : L"Spelled acronym" );
			row.audioStatus = audioStatus[i];
			row.occurrences = group.occurrences.size();
			reviewRows.push_back( std::move( row ) );
		}

		// The review window is gone: terminology suggestions travel into the
		// editor's Toolbox, where every edit is previewed before it applies.
		std::string terminologyPayload;
		for( size_t i = 0; i < reviewRows.size(); ++i )
		{
			const RefinementReviewRow& row = reviewRows[i];
			if( i != 0 ) terminologyPayload += '\n';
			terminologyPayload += tsvField( row.current );
			terminologyPayload += '\t';
			terminologyPayload += tsvField( row.replacement );
			terminologyPayload += '\t';
			terminologyPayload += std::to_string( row.occurrences );
			terminologyPayload += '\t';
			terminologyPayload += tsvField( utf8FromWide( row.matchType ) );
			terminologyPayload += '\t';
			terminologyPayload += tsvField( utf8FromWide( row.audioStatus ) );
		}

		std::string silencePayload = computeSilenceCutPoints( audio );
		if( silencePayload.empty() && !audioHintPath.IsEmpty() && !audio )
		{
			// Best effort for the after-transcription flow: decode the media
			// that was just transcribed purely to find quiet cut points.
			CComPtr<Whisper::iAudioReader> reader;
			int64_t audioDuration = 0;
			HRESULT hintHr = appState.mediaFoundation->openAudioFile( audioHintPath, false, &reader );
			if( SUCCEEDED( hintHr ) && reader ) hintHr = reader->getDuration( audioDuration );
			if( SUCCEEDED( hintHr ) && reader && audioDuration > 0 &&
				audioDuration <= 90LL * 60 * 10'000'000 )
			{
				CComPtr<Whisper::iAudioBuffer> hintAudio;
				if( SUCCEEDED( appState.mediaFoundation->loadAudioFile( audioHintPath, false, &hintAudio ) ) )
					silencePayload = computeSilenceCutPoints( hintAudio );
			}
		}

		TranscriptEditorRequest request;
		request.initialText = file;
		request.format = format;
		request.sourcePath = std::wstring( (LPCWSTR)path, (size_t)path.GetLength() );
		const CString refined = path.Left( path.GetLength() - 4 ) + L".refined" + path.Right( 4 );
		request.refinedCopyPath = std::wstring( (LPCWSTR)refined, (size_t)refined.GetLength() );
		request.terminologyPayload = wideFromUtf8( terminologyPayload );
		request.silencePayload = wideFromUtf8( silencePayload );
	if( !audioHintPath.IsEmpty() )
		request.audioPath = std::wstring( (LPCWSTR)audioHintPath, (size_t)audioHintPath.GetLength() );

		TranscriptEditorResult editorResult;
		const HRESULT editorHr = showTranscriptEditor( m_hWnd, request, editorResult );
		if( editorHr == S_FALSE ) return;
		if( FAILED( editorHr ) )
			return transcribeError( L"Could not open the embedded transcript editor.", editorHr );
		if( editorResult.saved )
		{
			CString note;
			note.Format( L"\nPost-edit saved: %s%s", (LPCWSTR)editorResult.savedPath.c_str(),
				editorResult.replacedOriginal ? L" (original file replaced)" : L" (refined copy)" );
			CString current;
			resultSummary.GetWindowText( current );
			resultSummary.SetWindowText( current + note );
		}
	}
	catch( ... )
	{
		transcribeError( L"Unable to review transcript." );
	}
}

bool TranscribeDlg::selectedVulkanUsesGguf() const
{
	return WhisperDesktop::resolveVulkanOptionsProfile(
		selectedEngineChoice(), inspectWhisperModelFormat( appState.source.path ) ) ==
		WhisperDesktop::VulkanOptionsProfile::TranscribeCpp;
}

static const wchar_t* engineReadinessName( WhisperDesktop::EngineKind engine ) noexcept
{
	switch( engine )
	{
	case WhisperDesktop::EngineKind::BuiltinWhisper: return L"built-in Whisper";
	case WhisperDesktop::EngineKind::WhisperCppVulkan: return L"whisper.cpp Vulkan";
	case WhisperDesktop::EngineKind::WhisperCppCuda: return L"whisper.cpp CUDA";
	case WhisperDesktop::EngineKind::TranscribeCppVulkan: return L"transcribe.cpp GGUF/Vulkan";
	case WhisperDesktop::EngineKind::TranscribeCppCuda: return L"transcribe.cpp GGUF/CUDA";
	case WhisperDesktop::EngineKind::CrispAsr: return L"CrispASR";
	default: return L"unknown engine";
	}
}

static const wchar_t* engineReadinessModelFormat( WhisperDesktop::ModelFormat format ) noexcept
{
	switch( format )
	{
	case WhisperDesktop::ModelFormat::ClassicGgml: return L"classic GGML (.bin)";
	case WhisperDesktop::ModelFormat::Gguf: return L"GGUF (.gguf)";
	default: return L"unknown";
	}
}

static WhisperDesktop::EngineReadiness::Assessment assessEngineReadiness(
	WhisperDesktop::EngineKind engine, bool modelCompatible, bool binaryVerified,
	bool transcribeVulkanProbePassed = false,
	bool builtinDirectComputeConfirmed = false,
	bool cudaRuntimeProbePassed = false )
{
	using namespace WhisperDesktop;
	const auto mapping = EngineBackendSelection::mapEngineKind( engine );
	if( !mapping.mapped() )
		return {};
	EngineReadiness::EvidenceSet evidence;
	evidence.modelCompatible = modelCompatible;
	evidence.binary = binaryVerified
		? EngineReadiness::Evidence::Present
		: EngineReadiness::Evidence::Missing;
	// The bounded transcribe.cpp --list-devices probe proves Vulkan runtime,
	// driver and GPU enumeration together. Other backends remain Unknown.
	if( ( engine == EngineKind::TranscribeCppVulkan && transcribeVulkanProbePassed ) ||
		( ( engine == EngineKind::WhisperCppCuda || engine == EngineKind::TranscribeCppCuda ) && cudaRuntimeProbePassed ) )
	{
		evidence.runtime = EngineReadiness::Evidence::Present;
		evidence.driver = EngineReadiness::Evidence::Present;
		evidence.device = EngineReadiness::Evidence::Present;
	}
	if( engine == EngineKind::BuiltinWhisper && builtinDirectComputeConfirmed )
	{
		evidence.driver = EngineReadiness::Evidence::Present;
		evidence.device = EngineReadiness::Evidence::Present;
	}
	return EngineReadiness::evaluate( mapping.engine, mapping.backend,
		EngineBackend::TargetPlatform::Windows, evidence );
}

WhisperDesktop::EnginePlan TranscribeDlg::engineReadinessPlan( CString& detail, bool refreshProbe )
{
	detail.Empty();
	const auto choice = selectedEngineChoice();
	const auto modelFormat = inspectWhisperModelFormat( appState.source.path );

	// Manifest verification may hash a large optional CLI. Cache it during ordinary
	// edits; refresh when the engine/model changes and immediately before strict launch.
	if( refreshProbe || !engineReadinessProbeValid ||
		engineReadinessProbeChoice != choice ||
		engineReadinessProbeModelFormat != modelFormat )
	{
		engineReadinessProbeValid = true;
		engineReadinessProbeChoice = choice;
		engineReadinessProbeModelFormat = modelFormat;
		engineReadinessProbeAvailable = true;
		engineReadinessProbeReason.Empty();

		if( choice == WhisperDesktop::EngineChoice::CrispAsr )
		{
			invalidateTranscribeDeviceProbe();
			CString executable;
			engineReadinessProbeAvailable = findCrispAsrEngine( executable );
			if( !engineReadinessProbeAvailable )
				engineReadinessProbeReason =
					L"CrispASR executable not found. Expected CrispASR\\crispasr.exe or crispasr\\crispasr.exe beside WhisperDesktop.exe.";
		}
		else
		{
			bool probeVulkan = false;
			bool probeCuda = false;
			bool gguf = false;
			switch( choice )
			{
			case WhisperDesktop::EngineChoice::WhisperCppVulkan:
				probeVulkan = true;
				break;
			case WhisperDesktop::EngineChoice::TranscribeCppVulkan:
				probeVulkan = true;
				gguf = true;
				break;
			case WhisperDesktop::EngineChoice::WhisperCppCuda:
				probeCuda = true;
				break;
				case WhisperDesktop::EngineChoice::TranscribeCppCuda:
					probeCuda = true;
					gguf = true;
					break;
			case WhisperDesktop::EngineChoice::AutoVulkan:
				probeVulkan = modelFormat == WhisperDesktop::ModelFormat::ClassicGgml ||
					modelFormat == WhisperDesktop::ModelFormat::Gguf;
				gguf = modelFormat == WhisperDesktop::ModelFormat::Gguf;
				break;
			default:
				break;
			}
			if( probeCuda )
			{
				// Locator + resolver scan (recursive DLL scan, SHA-256 of
				// large DLLs, driver enumeration) is far too slow for the
				// UI thread; run it on a worker like the Vulkan device probe.
				const bool keyMatches = cudaProbeChoice == choice && cudaProbeFormat == modelFormat;
				if( !keyMatches )
				{
					cudaProbeChoice = choice;
					cudaProbeFormat = modelFormat;
					cudaProbeComplete = false;
					cudaProbeConfirmed = false;
					cudaProbeReason.Empty();
					++cudaProbeGeneration;
				}
				if( !cudaProbeComplete && !cudaProbeRunning.load( std::memory_order_acquire ) )
					scheduleCudaProbe( gguf );
				engineReadinessProbeAvailable = cudaProbeComplete && cudaProbeConfirmed;
				engineReadinessProbeReason = cudaProbeComplete
					? (LPCTSTR)cudaProbeReason
					: L"Verifying CUDA engine and runtime dependency integrity asynchronously...";
				invalidateTranscribeDeviceProbe();
			}
			else if( probeVulkan )
			{
				CString executable, verificationReason;
				engineReadinessProbeAvailable = findVulkanEngine( executable, gguf, &verificationReason );
				if( !engineReadinessProbeAvailable )
				{
					engineReadinessProbeReason = verificationReason;
					if( engineReadinessProbeReason.IsEmpty() )
						engineReadinessProbeReason = gguf
							? L"Expected gguf-vulkan\\transcribe-cli.exe beside WhisperDesktop.exe."
							: L"Expected vulkan\\whisper-cli.exe beside WhisperDesktop.exe.";
				}
				if( gguf && modelFormat == WhisperDesktop::ModelFormat::Gguf && engineReadinessProbeAvailable )
					scheduleTranscribeDeviceProbe( executable );
				else
					invalidateTranscribeDeviceProbe();
			}
			else
				invalidateTranscribeDeviceProbe();
		}
	}

	detail = engineReadinessProbeReason;
	WhisperDesktop::EngineRequest request;
	request.choice = choice;
	request.hasWhisperModel = engineChoiceHasModel( appState, choice, modelFormat );
	request.hasLoadedBuiltinModel = appState.model != nullptr;
	request.hasOutput = transcribeOutFormat.GetCurSel() > 0;
	request.wordTimestamps = transcribeOutFormat.GetCurSel() == 5;
	request.modelFormat = modelFormat;

	if( choice == WhisperDesktop::EngineChoice::WhisperCppVulkan ||
		( choice == WhisperDesktop::EngineChoice::AutoVulkan &&
			modelFormat == WhisperDesktop::ModelFormat::ClassicGgml ) )
		request.hasClassicVulkan = engineReadinessProbeAvailable;
	if( choice == WhisperDesktop::EngineChoice::WhisperCppCuda )
		request.hasClassicCuda = engineReadinessProbeAvailable;
		if( choice == WhisperDesktop::EngineChoice::TranscribeCppCuda )
			request.hasGgufCuda = engineReadinessProbeAvailable;
	if( choice == WhisperDesktop::EngineChoice::TranscribeCppVulkan ||
		( choice == WhisperDesktop::EngineChoice::AutoVulkan &&
			modelFormat == WhisperDesktop::ModelFormat::Gguf ) )
		request.hasGgufVulkan = engineReadinessProbeAvailable;



	const WhisperDesktop::EnginePlan plan = WhisperDesktop::planEngine( request );
	if( choice == WhisperDesktop::EngineChoice::CrispAsr &&
		!engineReadinessProbeAvailable )
		return { WhisperDesktop::EngineKind::CrispAsr,
			WhisperDesktop::EngineFallback::EngineUnavailable, false };
	if( choice == WhisperDesktop::EngineChoice::BuiltinWhisper &&
		!request.hasWhisperModel )
		return { WhisperDesktop::EngineKind::BuiltinWhisper,
			WhisperDesktop::EngineFallback::MissingModel, false };
	return plan;
}

void TranscribeDlg::updateEngineReadiness( bool refreshProbe )
{
	// Start the optional device probe even while the output-path warning is shown.
	CString probeDetail;
	engineReadinessPlan( probeDetail, refreshProbe );
	const int outputFormat = transcribeOutFormat.GetCurSel();
	if( outputFormat > 0 )
	{
		CString outputPath;
		transcribeOutputPath.GetWindowText( outputPath );
		outputPath.Trim();
		if( outputPath.IsEmpty() )
		{
			engineReadiness.SetWindowText(
				L"Not ready: choose an output file path before starting this job." );
			return;
		}
	}

	CString detail;
	const auto choice = selectedEngineChoice();
	const auto plan = engineReadinessPlan( detail, refreshProbe );
	CString status;

	if( choice == WhisperDesktop::EngineChoice::CrispAsr )
	{
		if( plan.fallback != WhisperDesktop::EngineFallback::None )
		{
			status = L"Not ready: ";
			status += detail.IsEmpty()
				? L"CrispASR executable is missing from the application folder."
				: (LPCTSTR)detail;
		}
		else
			status = L"Ready: CrispASR executable found. Model, backend and GPU/runtime support are checked by CrispASR when launched.";
	}
	else if( plan.fallback == WhisperDesktop::EngineFallback::MissingModel )
		status = L"Not ready: no Whisper model is loaded. Press Back to load one.";
	else if( choice == WhisperDesktop::EngineChoice::BuiltinWhisper )
	{
		const bool directComputeConfirmed =
			WhisperDesktop::BuiltinDirectComputeEvidence::confirmsInitializedDevice(
				appState.model != nullptr, static_cast<uint32_t>( appState.source.impl ) );
		const auto readiness = assessEngineReadiness(
			WhisperDesktop::EngineKind::BuiltinWhisper, appState.model != nullptr, true,
			false, directComputeConfirmed );
		if( readiness.ready() )
			status = L"Ready: the built-in Whisper model and DirectCompute device are initialized.";
		else
			status = L"Model loaded, but its selected implementation has not confirmed a usable DirectCompute device.";
	}
	else if( choice == WhisperDesktop::EngineChoice::AutoVulkan )
	{
		switch( plan.fallback )
		{
		case WhisperDesktop::EngineFallback::None:
		{
			const bool transcribeProbePassed = plan.selected == WhisperDesktop::EngineKind::TranscribeCppVulkan &&
				transcribeDeviceProbeComplete && transcribeDeviceProbeConfirmed;
			const bool builtinDirectComputeConfirmed =
				plan.selected == WhisperDesktop::EngineKind::BuiltinWhisper &&
				WhisperDesktop::BuiltinDirectComputeEvidence::confirmsInitializedDevice(
					appState.model != nullptr, static_cast<uint32_t>( appState.source.impl ) );
			const auto readiness = assessEngineReadiness(
				plan.selected, engineChoiceHasModel( appState, choice, inspectWhisperModelFormat( appState.source.path ) ), engineReadinessProbeAvailable,
				transcribeProbePassed, builtinDirectComputeConfirmed,
					( choice == WhisperDesktop::EngineChoice::WhisperCppCuda ||
						choice == WhisperDesktop::EngineChoice::TranscribeCppCuda ) && engineReadinessProbeAvailable );
			if( plan.selected == WhisperDesktop::EngineKind::TranscribeCppVulkan &&
				!transcribeDeviceProbeComplete )
				status = L"Auto: checking transcribe.cpp Vulkan runtime, driver and GPU device asynchronously...";
			else if( plan.selected == WhisperDesktop::EngineKind::TranscribeCppVulkan &&
				transcribeDeviceProbeComplete && !transcribeDeviceProbeConfirmed )
				status = L"Auto: transcribe.cpp executable and model are verified, but the bounded probe did not confirm a Vulkan GPU. GPU readiness remains unknown; Auto selection and fallback behavior are unchanged.";
			else if( readiness.ready() )
				status.Format( L"Auto: %s passed all readiness checks. Media duration is checked at job start; there is no minimum-duration cutoff.",
					engineReadinessName( plan.selected ) );
			else
				status.Format(
					L"Auto: %s passed model/package checks; GPU runtime, driver and device are not independently verified yet. Media duration is checked at job start; there is no minimum-duration cutoff. Startup will confirm GPU availability.",
					engineReadinessName( plan.selected ) );
			break;
		}
		case WhisperDesktop::EngineFallback::BuiltinModelNotLoaded:
			status = L"Auto: built-in fallback is needed, but no built-in model is loaded (external-only model file). Load the model with Built-in/Auto or choose an eligible Vulkan output.";
			break;
		case WhisperDesktop::EngineFallback::OutputRequired:
			status = L"Auto: Vulkan needs a transcript file; this job will use built-in Whisper.";
			break;
		case WhisperDesktop::EngineFallback::WordTimestampsRequireBuiltin:
			status = L"Auto: word-level SubRip timestamps require built-in Whisper; Auto will use it.";
			break;
		case WhisperDesktop::EngineFallback::EngineUnavailable:
			status = L"Auto: ";
			status += detail.IsEmpty() ? L"The matching Vulkan tool is unavailable." : (LPCTSTR)detail;
			status += L" Built-in Whisper remains available and will be used.";
			break;
		case WhisperDesktop::EngineFallback::UnknownModelFormat:
			status = L"Auto: the model format is not recognized by the Vulkan tools; built-in Whisper will be used.";
			break;
		default:
			status = L"Auto: built-in Whisper will be used for this job. The reason is checked again when media is opened.";
			break;
		}
	}
	else if( plan.fallback == WhisperDesktop::EngineFallback::None )
	{
		const bool transcribeProbePassed = plan.selected == WhisperDesktop::EngineKind::TranscribeCppVulkan &&
			transcribeDeviceProbeComplete && transcribeDeviceProbeConfirmed;
		const bool builtinDirectComputeConfirmed =
			plan.selected == WhisperDesktop::EngineKind::BuiltinWhisper &&
			WhisperDesktop::BuiltinDirectComputeEvidence::confirmsInitializedDevice(
				appState.model != nullptr, static_cast<uint32_t>( appState.source.impl ) );
		const auto readiness = assessEngineReadiness(
			plan.selected, engineChoiceHasModel( appState, choice, inspectWhisperModelFormat( appState.source.path ) ), engineReadinessProbeAvailable,
			transcribeProbePassed, builtinDirectComputeConfirmed,
				( choice == WhisperDesktop::EngineChoice::WhisperCppCuda ||
					choice == WhisperDesktop::EngineChoice::TranscribeCppCuda ) && engineReadinessProbeAvailable );
		if( plan.selected == WhisperDesktop::EngineKind::TranscribeCppVulkan &&
			!transcribeDeviceProbeComplete )
			status = L"Checking transcribe.cpp Vulkan runtime, driver and GPU device asynchronously...";
		else if( plan.selected == WhisperDesktop::EngineKind::TranscribeCppVulkan &&
			transcribeDeviceProbeComplete && !transcribeDeviceProbeConfirmed )
			status = L"Preflight passed: transcribe.cpp executable integrity and model format are verified, but the bounded probe did not confirm a Vulkan GPU. Readiness remains unknown.";
		else if( readiness.ready() )
			status.Format( L"Ready: %s; all required runtime and device checks passed.",
				engineReadinessName( plan.selected ) );
		else
			status.Format(
				L"Preflight passed: %s executable integrity and model format are verified; Vulkan runtime, driver and device readiness remain unverified until engine startup.",
				engineReadinessName( plan.selected ) );
	}
	else if( plan.fallback == WhisperDesktop::EngineFallback::ModelFormatMismatch )
	{
		const wchar_t* required = ( choice == WhisperDesktop::EngineChoice::WhisperCppVulkan ||
			choice == WhisperDesktop::EngineChoice::WhisperCppCuda )
			? L"classic GGML (.bin)" : L"GGUF (.gguf)";
		status.Format( L"Not ready: this engine requires a %s model; the loaded model is %s.",
			required, engineReadinessModelFormat( inspectWhisperModelFormat( appState.source.path ) ) );
	}
	else if( plan.fallback == WhisperDesktop::EngineFallback::EngineUnavailable )
	{
		if( ( choice == WhisperDesktop::EngineChoice::WhisperCppCuda || choice == WhisperDesktop::EngineChoice::TranscribeCppCuda ) &&
			!cudaProbeComplete )
			status = L"Verifying CUDA engine and runtime dependency integrity asynchronously...";
		else
		{
			status = L"Not ready: ";
			status += detail.IsEmpty()
					? ( choice == WhisperDesktop::EngineChoice::WhisperCppCuda || choice == WhisperDesktop::EngineChoice::TranscribeCppCuda )
						? L"The matching CUDA executable is missing or failed integrity verification."
						: L"The matching Vulkan executable is missing or failed integrity verification."
				: (LPCTSTR)detail;
		}
	}
	else if( plan.fallback == WhisperDesktop::EngineFallback::OutputRequired )
			status = L"Not ready: the selected external engine requires a transcript output file. Choose a file output format.";
	else if( plan.fallback == WhisperDesktop::EngineFallback::WordTimestampsRequireBuiltin )
		status = L"Not ready: word-level SubRip timestamps are supported only by built-in Whisper.";
	else
	{
		status = L"Not ready: ";
		status += CA2W( WhisperDesktop::engineFallbackReason( plan.fallback ), CP_UTF8 );
	}
	engineReadiness.SetWindowText( status );
}

void TranscribeDlg::scheduleCudaProbe( bool gguf )
{
	if( cudaProbeWorker.joinable() )
	{
		if( cudaProbeRunning.load( std::memory_order_acquire ) )
			return;
		cudaProbeWorker.join();
	}
	cudaProbeCancel.store( false, std::memory_order_release );
	const uint64_t generation = cudaProbeGeneration;
	const HWND target = m_hWnd;
	// Snapshot the configured roots on the UI thread so the worker never
	// touches AppState/registry state concurrently with the dialog.
	const CString engineRoot = appState.stringLoad( gguf
		? L"transcribeCppCudaEngineRoot" : L"whisperCppCudaEngineRoot" );
	const CString toolkitRoot = appState.stringLoad( L"cudaToolkitRoot" );
	cudaProbeRunning.store( true, std::memory_order_release );
	try
	{
		cudaProbeWorker = std::thread(
			[this, target, generation, gguf, engineRoot, toolkitRoot]()
			{
				CudaProbeResult* result = new (std::nothrow) CudaProbeResult;
				if( result != nullptr )
				{
					result->generation = generation;
					try
					{
						CString executable, verificationReason;
						result->available = gguf
							? findTranscribeCudaEngine( executable, &verificationReason, engineRoot, toolkitRoot, &cudaProbeCancel )
							: findCudaEngine( executable, &verificationReason, engineRoot, toolkitRoot, &cudaProbeCancel );
						result->reason = verificationReason.IsEmpty()
							? ( gguf
								? L"Select an external folder containing transcribe-cli.exe and its authenticated cuda-backend.manifest; CUDA runtime readiness is not yet verified."
								: L"Select an external folder containing whisper-cli.exe and its authenticated cuda-backend.manifest; CUDA runtime readiness is not yet verified." )
							: (LPCTSTR)verificationReason;
					}
					catch( ... )
					{
						result->available = false;
						result->reason = L"CUDA runtime verification failed unexpectedly.";
					}
				}
				cudaProbeRunning.store( false, std::memory_order_release );
				if( !::PostMessageW( target, WM_CUDA_PROBE, 0, reinterpret_cast<LPARAM>( result ) ) )
					delete result;
			} );
	}
	catch( ... )
	{
		cudaProbeRunning.store( false, std::memory_order_release );
		cudaProbeComplete = true;
		cudaProbeConfirmed = false;
		cudaProbeReason = L"CUDA runtime verification could not start.";
	}
}

LRESULT TranscribeDlg::onCudaProbeComplete( UINT, WPARAM, LPARAM lParam, BOOL& handled )
{
	handled = TRUE;
	std::unique_ptr<CudaProbeResult> result( reinterpret_cast<CudaProbeResult*>( lParam ) );
	if( cudaProbeWorker.joinable() && !cudaProbeRunning.load( std::memory_order_acquire ) )
		cudaProbeWorker.join();
	const bool currentSelectionMatches = cudaProbeChoice == selectedEngineChoice() &&
		cudaProbeFormat == inspectWhisperModelFormat( appState.source.path );
	if( result == nullptr )
	{
		cudaProbeComplete = true;
		cudaProbeConfirmed = false;
		cudaProbeReason = L"CUDA runtime verification could not start.";
		if( currentSelectionMatches )
		{
			engineReadinessProbeAvailable = false;
			engineReadinessProbeReason = cudaProbeReason;
		}
	}
	else if( result->generation == cudaProbeGeneration )
	{
		cudaProbeComplete = true;
		cudaProbeConfirmed = result->available;
		cudaProbeReason = result->reason;
		if( currentSelectionMatches )
		{
			engineReadinessProbeAvailable = result->available;
			engineReadinessProbeReason = result->reason;
		}
	}
	else
	{
		// The selection or an explicit refresh changed while this worker was
		// running. Its result must not satisfy the newer request. Invalidate
		// the readiness-plan cache as well: updateEngineReadiness() below will
		// then schedule a fresh probe for the current engine/model key after
		// this completed worker has been joined.
		cudaProbeComplete = false;
		cudaProbeConfirmed = false;
		cudaProbeReason.Empty();
		engineReadinessProbeValid = false;
	}
	updateEngineReadiness();
	return 0;
}

void TranscribeDlg::scheduleTranscribeDeviceProbe( const CString& executable )
{
	if( executable.IsEmpty() )
	{
		invalidateTranscribeDeviceProbe();
		return;
	}
	if( transcribeDeviceProbeWorker.joinable() )
	{
		if( transcribeDeviceProbeRunning.load( std::memory_order_acquire ) )
		{
			if( transcribeDeviceProbeExecutable.CompareNoCase( executable ) == 0 &&
				!transcribeDeviceProbeCancel.load( std::memory_order_acquire ) )
				return;
			transcribeDeviceProbeCancel.store( true, std::memory_order_release );
			return;
		}
		transcribeDeviceProbeWorker.join();
	}
	if( transcribeDeviceProbeComplete &&
		transcribeDeviceProbeExecutable.CompareNoCase( executable ) == 0 )
		return;

	transcribeDeviceProbeExecutable = executable;
	transcribeDeviceProbeCancel.store( false, std::memory_order_release );
	transcribeDeviceProbeComplete = false;
	transcribeDeviceProbeConfirmed = false;
	const uint64_t generation = ++transcribeDeviceProbeGeneration;
	const std::wstring path( (LPCWSTR)executable,
		static_cast<std::size_t>( executable.GetLength() ) );
	const HWND target = m_hWnd;
	transcribeDeviceProbeRunning.store( true, std::memory_order_release );
	try
	{
		transcribeDeviceProbeWorker = std::thread(
			[this, target, generation, path]()
			{
				bool confirmed = false;
				try
				{
					const auto result = WhisperDesktop::TranscribeDeviceProbeRunner::run(
						path, transcribeDeviceProbeCancel );
					confirmed = result.hasVulkanDevice();
				}
				catch( ... )
				{
					confirmed = false;
				}
				transcribeDeviceProbeRunning.store( false, std::memory_order_release );
				::PostMessageW( target, WM_DEVICE_PROBE,
					static_cast<WPARAM>( generation ), confirmed ? 1 : 0 );
			} );
	}
	catch( ... )
	{
		transcribeDeviceProbeRunning.store( false, std::memory_order_release );
		transcribeDeviceProbeComplete = true;
		transcribeDeviceProbeConfirmed = false;
	}
}

void TranscribeDlg::invalidateTranscribeDeviceProbe() noexcept
{
	++transcribeDeviceProbeGeneration;
	transcribeDeviceProbeCancel.store( true, std::memory_order_release );
	transcribeDeviceProbeComplete = false;
	transcribeDeviceProbeConfirmed = false;
}

void TranscribeDlg::cancelTranscribeDeviceProbe() noexcept
{
	invalidateTranscribeDeviceProbe();
	if( transcribeDeviceProbeWorker.joinable() )
		transcribeDeviceProbeWorker.join();
	transcribeDeviceProbeRunning.store( false, std::memory_order_release );
}

LRESULT TranscribeDlg::onDeviceProbeComplete(
	UINT, WPARAM generation, LPARAM confirmed, BOOL& handled )
{
	handled = TRUE;
	if( transcribeDeviceProbeWorker.joinable() )
		transcribeDeviceProbeWorker.join();
	transcribeDeviceProbeRunning.store( false, std::memory_order_release );
	if( !WhisperDesktop::TranscribeDeviceProbeState::isCurrentGeneration(
		static_cast<uint64_t>( generation ), transcribeDeviceProbeGeneration ) )
	{
		updateEngineReadiness();
		return 0;
	}
	transcribeDeviceProbeComplete = true;
	transcribeDeviceProbeConfirmed = confirmed != 0;
	updateEngineReadiness();
	return 0;
}

LRESULT TranscribeDlg::onDeviceProbeDestroy( UINT, WPARAM, LPARAM, BOOL& handled )
{
	handled = FALSE;
	DragAcceptFiles( m_hWnd, FALSE );
	if( queueList.IsWindow() )
	{
		RemoveWindowSubclass( queueList, queueListDropSubclassProc, reinterpret_cast<UINT_PTR>( this ) );
		DragAcceptFiles( queueList, FALSE );
	}
	// WM_DESTROY runs while the dialog object and its HWND are still valid.
	// Cancel the bounded child and join before the dialog can be torn down.
	++cudaProbeGeneration;
	cudaProbeCancel.store( true, std::memory_order_release );
	if( cudaProbeWorker.joinable() )
		cudaProbeWorker.join();
	cancelTranscribeDeviceProbe();
	return 0;
}

void TranscribeDlg::updateEngineSelectionControls()
{
	const bool crisp = isCrispAsr();
	const BOOL whisperControls = crisp ? FALSE : TRUE;
	::EnableWindow( GetDlgItem( IDC_LANGUAGE ), whisperControls );
	::EnableWindow( GetDlgItem( IDC_TRANSLATE ), whisperControls );
	::EnableWindow( GetDlgItem( IDC_REFINE_TERMS ), appState.model && !crisp ? TRUE : FALSE );
	::EnableWindow( GetDlgItem( IDC_CAPTURE ), appState.model && !crisp ? TRUE : FALSE );
	const auto choice = selectedEngineChoice();
	const auto modelFormat = inspectWhisperModelFormat( appState.source.path );
	const auto optionsProfile = WhisperDesktop::resolveVulkanOptionsProfile( choice, modelFormat );
	const bool ggufBackendAvailable =
		optionsProfile == WhisperDesktop::VulkanOptionsProfile::TranscribeCpp;
	const bool showVulkanOptions =
		optionsProfile != WhisperDesktop::VulkanOptionsProfile::None;
	HWND vulkanOptions = GetDlgItem( IDC_VULKAN_OPTIONS );
	LPCTSTR optionsLabel = L"Engine options...";
	if( choice == WhisperDesktop::EngineChoice::WhisperCppCuda ) optionsLabel = L"classic whisper.cpp CUDA options...";
	else if( choice == WhisperDesktop::EngineChoice::TranscribeCppCuda ) optionsLabel = L"transcribe.cpp CUDA options...";
	else if( ggufBackendAvailable ) optionsLabel = L"transcribe.cpp Vulkan options...";
	::SetWindowTextW( vulkanOptions, optionsLabel );
	::ShowWindow( vulkanOptions, showVulkanOptions ? SW_SHOW : SW_HIDE );
	::EnableWindow( vulkanOptions, showVulkanOptions ? TRUE : FALSE );
	HWND crispOptions = GetDlgItem( IDC_CRISP_OPTIONS );
	::ShowWindow( crispOptions, crisp ? SW_SHOW : SW_HIDE );
	::EnableWindow( crispOptions, crisp ? TRUE : FALSE );
	updateVadControls();
	printModelDescription();
	updateEngineReadiness();
}

LRESULT TranscribeDlg::onEngineSelectionChange( UINT, INT, HWND, BOOL& bHandled )
{
	bHandled = TRUE;
	const int previousFormat = transcribeOutFormat.GetCurSel();
	transcribeOutFormat.ResetContent();
	populateOutputFormats();
	const int restoredFormat = previousFormat < 0 ? 0 : ( previousFormat > 5 ? 5 : previousFormat );
	transcribeOutFormat.SetCurSel( restoredFormat );
	BOOL unused = FALSE;
	onOutFormatChange( 0, 0, nullptr, unused );

	const auto choice = selectedEngineChoice();
	const auto transition = WhisperDesktop::planEngineChoiceTransition(
		appState.dwordLoad( regValEngineChoice, 0xFFFFFFFFu ),
		appState.dwordLoad( regValLastWhisperEngineChoice, 0xFFFFFFFFu ),
		choice, appState.dwordLoad( regValVulkanEnabled, 0u ) != 0u );
	appState.dwordStore( regValLastWhisperEngineChoice, transition.lastWhisperChoice );
	appState.dwordStore( regValEngineChoice, transition.selectedChoice );
	appState.dwordStore( L"transcribeEngine", transition.transcribeEngineEnabled ? 1u : 0u );
	if( transition.updateLegacyVulkanEnabled )
		appState.dwordStore( regValVulkanEnabled, transition.legacyVulkanEnabled ? 1u : 0u );
	updateEngineSelectionControls();
	return 0;
}

void TranscribeDlg::onVulkanOptions()
{
	const auto choice = selectedEngineChoice();
	const bool cuda = choice == WhisperDesktop::EngineChoice::WhisperCppCuda ||
		choice == WhisperDesktop::EngineChoice::TranscribeCppCuda;
	const CString oldToolkitRoot = appState.stringLoad( L"cudaToolkitRoot" );
	const CString oldEngineRoot = cuda
		? appState.stringLoad( choice == WhisperDesktop::EngineChoice::TranscribeCppCuda
			? L"transcribeCppCudaEngineRoot" : L"whisperCppCudaEngineRoot" )
		: CString{};
	EngineBackendOptionsDlg dialog{ appState, selectedVulkanUsesGguf(), cuda };
	dialog.DoModal( m_hWnd );
	// If the folder settings changed, drop cached readiness (including the
	// CUDA probe key) and re-check asynchronously.
	if( cuda &&
		( oldToolkitRoot != appState.stringLoad( L"cudaToolkitRoot" ) ||
		oldEngineRoot != appState.stringLoad( choice == WhisperDesktop::EngineChoice::TranscribeCppCuda
			? L"transcribeCppCudaEngineRoot" : L"whisperCppCudaEngineRoot" ) ) )
	{
		engineReadinessProbeValid = false;
		cudaProbeChoice = WhisperDesktop::EngineChoice::Legacy;
	}
	updateEngineSelectionControls();
}

void TranscribeDlg::onCrispAsrOptions()
{
	showCrispAsrOptions( appState, m_hWnd );
}

void TranscribeDlg::refreshQueueList()
{
	if( !queueList.IsWindow() ) return;
	queueList.SendMessage( LB_RESETCONTENT );
	queueItemsCache_ = jobQueue.snapshot();
	const auto& items = queueItemsCache_;
	for( const auto& item : items )
	{
		const wchar_t* state = L"Pending";
		switch( item.state )
		{
		case WhisperDesktop::QueueItemState::Running: state = L"Running"; break;
		case WhisperDesktop::QueueItemState::Completed: state = L"Completed"; break;
		case WhisperDesktop::QueueItemState::Stopped: state = L"Stopped"; break;
		case WhisperDesktop::QueueItemState::Failed: state = L"Failed"; break;
		case WhisperDesktop::QueueItemState::Cancelled: state = L"Cancelled"; break;
		default: break;
		}
		CString row;
		row.Format( L"#%llu  %s  —  %s", static_cast<unsigned long long>( item.id ), state, item.request.inputPath.c_str() );
		if( item.state == WhisperDesktop::QueueItemState::Running && item.progress > 0.0 )
		{
			CString progress;
			progress.Format( L"  (%llu%%)", static_cast<unsigned long long>( item.progress * 100.0 ) );
			row += progress;
		}
		if( !item.status.empty() && item.state != WhisperDesktop::QueueItemState::Completed )
		{
			row += L"  —  ";
			row += item.status.c_str();
		}
		queueList.SendMessage( LB_ADDSTRING, 0, reinterpret_cast<LPARAM>( (LPCTSTR)row ) );
	}
	const bool idle = transcribeArgs.visualState.load( std::memory_order_acquire ) == eVisualState::Idle;
	::EnableWindow( GetDlgItem( IDC_QUEUE_ADD ), idle ? TRUE : FALSE );
	::EnableWindow( GetDlgItem( IDC_QUEUE_START ), idle && jobQueue.pendingCount() ? TRUE : FALSE );
	::EnableWindow( GetDlgItem( IDC_QUEUE_CANCEL ), jobQueue.pendingCount() ? TRUE : FALSE );
}

void TranscribeDlg::onAddToQueue()
{
	if( transcribeArgs.visualState.load( std::memory_order_acquire ) != eVisualState::Idle ) return;
	CString input;
	sourceMediaPath.GetWindowText( input );
	if( input.IsEmpty() || !PathFileExists( input ) )
	{
		transcribeError( L"Select an existing input audio file before adding it to the queue.", HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ) );
		return;
	}
	const auto choice = selectedEngineChoice();
	if( choice == WhisperDesktop::EngineChoice::CrispAsr )
	{
		CString crispExe;
		if( !findCrispAsrEngine( crispExe ) )
		{
			transcribeError( L"CrispASR is not installed. Its folder must be next to WhisperDesktop.exe." );
			return;
		}
	}
	else if( !engineChoiceHasModel( appState, choice, inspectWhisperModelFormat( appState.source.path ) ) )
	{
		transcribeError( L"No Whisper model is loaded. Load a model before adding a queue job." );
		return;
	}
	const uint32_t language = languageSelector.selectedLanguage();
	const bool translate = cbTranslate.checked();
	if( isInvalidTranslate( m_hWnd, language, translate ) ) return;
	const int formatIndex = transcribeOutFormat.GetCurSel();
	if( formatIndex < 0 )
	{
		transcribeError( L"Select an output format before adding the job." );
		return;
	}
	WhisperDesktop::QueueJobSpec request;
	request.inputPath.assign( (LPCWSTR)input, (size_t)input.GetLength() );
	request.language = language;
	request.translate = translate;
	request.verifyAudio = appState.dwordLoad( L"audioVerify", 1u ) != 0;
	request.outputFormat = static_cast<std::uint32_t>( formatIndex );
	request.engineChoice = choice;
	request.useVad = vadEnabled.GetCheck() == BST_CHECKED;
	CString vadPath( WhisperDesktop::EngineJobRuntimeProbe::bundledSileroVadPath().c_str() );
	vadModelPath.SetWindowText( vadPath );
	request.vadModelPath.assign( (LPCWSTR)vadPath, (size_t)vadPath.GetLength() );
	if( request.useVad && ( vadPath.IsEmpty() || !PathFileExists( vadPath ) ) )
	{
		transcribeError( L"The bundled Silero VAD model is missing from the application folder.", HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ) );
		return;
	}
	if( request.outputFormat != static_cast<std::uint32_t>( eOutputFormat::None ) )
	{
		CString output;
		transcribeOutputPath.GetWindowText( output );
		if( output.IsEmpty() )
		{
			transcribeError( L"Select an output text file before adding the job." );
			return;
		}
		if( PathFileExists( output ) )
		{
			CString prompt;
			prompt.Format( L"The output already exists:\n\n%s\n\nYes: replace it after successful transcription.\nNo: create a numbered copy.\nCancel: do not queue this job.", (LPCTSTR)output );
			const int answer = MessageBox( prompt, L"Output file already exists", MB_ICONQUESTION | MB_YESNOCANCEL );
			if( answer == IDYES ) request.replaceOutput = true;
			else if( answer == IDNO )
			{
				CString numbered;
				if( !chooseUnusedOutputPath( output, numbered ) )
				{
					transcribeError( L"Unable to find an unused output filename.", HRESULT_FROM_WIN32( ERROR_FILE_EXISTS ) );
					return;
				}
				output = numbered;
				transcribeOutputPath.SetWindowText( output );
			}
			else return;
		}
		request.outputPath.assign( (LPCWSTR)output, (size_t)output.GetLength() );
		wchar_t fullPath[32768]{};
		const DWORD fullLength = GetFullPathNameW( output, static_cast<DWORD>( std::size( fullPath ) ), fullPath, nullptr );
		if( fullLength == 0 || fullLength >= std::size( fullPath ) )
		{
			transcribeError( L"Unable to normalize the queued output path.", HRESULT_FROM_WIN32( GetLastError() ) );
			return;
		}
		request.outputPathKey.assign( fullPath, fullLength );
		CharLowerBuffW( request.outputPathKey.data(), static_cast<DWORD>( request.outputPathKey.size() ) );
	}
	const auto profile = WhisperDesktop::resolveVulkanOptionsProfile( choice, inspectWhisperModelFormat( appState.source.path ) );
	if( choice == WhisperDesktop::EngineChoice::WhisperCppCuda ||
		choice == WhisperDesktop::EngineChoice::TranscribeCppCuda )
	{
		if( const wchar_t* key = WhisperDesktop::cudaThreadsSettingKey( choice ) )
			request.cudaThreads = appState.dwordLoad( key, 0u );
		if( const wchar_t* key = WhisperDesktop::cudaDeviceSettingKey( choice ) )
		{
			const uint32_t device = appState.dwordLoad( key, 0xFFFFFFFFu );
			request.cudaDevice = device == 0xFFFFFFFFu ? -1 : static_cast<int32_t>( device );
		}
	}
	else
	{
		if( const wchar_t* key = WhisperDesktop::vulkanThreadsSettingKey( profile ) )
			request.vulkanThreads = appState.dwordLoad( key, 0u );
		if( const wchar_t* key = WhisperDesktop::vulkanDeviceSettingKey( profile ) )
		{
			const uint32_t device = appState.dwordLoad( key, 0xFFFFFFFFu );
			request.vulkanDevice = device == 0xFFFFFFFFu ? -1 : static_cast<int32_t>( device );
		}
	}
	std::uint64_t id = 0;
	if( !jobQueue.enqueue( request, id ) )
	{
		transcribeError( L"This job could not be queued. Check its settings and make sure no other queued job uses the same output file.", HRESULT_FROM_WIN32( ERROR_ALREADY_EXISTS ) );
		return;
	}
	refreshQueueList();
	resultSummary.SetWindowText( L"Job added to the sequential queue. Start Queue when you are ready." );
}

LRESULT TranscribeDlg::onDropFiles( UINT, WPARAM wParam, LPARAM, BOOL& handled )
{
	handled = TRUE;
	const HDROP drop = reinterpret_cast<HDROP>( wParam );
	struct DropFinish
	{
		HDROP handle;
		~DropFinish() { if( handle ) DragFinish( handle ); }
	} finish{ drop };

	if( transcribeArgs.visualState.load( std::memory_order_acquire ) != eVisualState::Idle )
	{
		resultSummary.SetWindowText( L"Wait for the active transcription to finish before adding dropped files." );
		return 0;
	}

	const UINT count = DragQueryFileW( drop, 0xFFFFFFFFu, nullptr, 0 );
	if( count == 0 )
	{
		resultSummary.SetWindowText( L"No files were received from the drop." );
		return 0;
	}
	if( count > WhisperDesktop::maxQueueDropFiles )
	{
		CString message;
		message.Format( L"This drop contains %u files. Drop no more than %u files at a time.",
			count, static_cast<unsigned>( WhisperDesktop::maxQueueDropFiles ) );
		transcribeError( message );
		return 0;
	}

	const auto choice = selectedEngineChoice();
	if( choice == WhisperDesktop::EngineChoice::CrispAsr )
	{
		CString crispExe;
		if( !findCrispAsrEngine( crispExe ) )
		{
			transcribeError( L"CrispASR is not installed. Its folder must be next to WhisperDesktop.exe." );
			return 0;
		}
	}
	else if( !engineChoiceHasModel( appState, choice, inspectWhisperModelFormat( appState.source.path ) ) )
	{
		transcribeError( L"No Whisper model is loaded. Load a model before dropping files into the queue." );
		return 0;
	}
	const uint32_t language = languageSelector.selectedLanguage();
	const bool translate = cbTranslate.checked();
	if( isInvalidTranslate( m_hWnd, language, translate ) )
		return 0;
	const int formatIndex = transcribeOutFormat.GetCurSel();
	if( formatIndex < 0 )
	{
		transcribeError( L"Select an output format before dropping files into the queue." );
		return 0;
	}
	const bool useInputFolderForOutput = useInputFolder.GetCheck() == BST_CHECKED;
	CString outputBase;
	transcribeOutputPath.GetWindowText( outputBase );
	if( formatIndex != static_cast<int>( eOutputFormat::None ) &&
		!useInputFolderForOutput && outputBase.IsEmpty() )
	{
		transcribeError( L"Choose an output file or enable 'Place that file to the input folder' before dropping multiple files." );
		return 0;
	}
	const bool useVad = vadEnabled.GetCheck() == BST_CHECKED;
	CString vadPath( WhisperDesktop::EngineJobRuntimeProbe::bundledSileroVadPath().c_str() );
	vadModelPath.SetWindowText( vadPath );
	if( useVad && ( vadPath.IsEmpty() || !PathFileExists( vadPath ) ) )
	{
		transcribeError( L"The bundled Silero VAD model is missing from the application folder." );
		return 0;
	}
	const auto profile = WhisperDesktop::resolveVulkanOptionsProfile( choice, inspectWhisperModelFormat( appState.source.path ) );
	WhisperDesktop::QueueJobSpec baseRequest;
	baseRequest.language = language;
	baseRequest.translate = translate;
	baseRequest.verifyAudio = appState.dwordLoad( L"audioVerify", 1u ) != 0;
	baseRequest.outputFormat = static_cast<std::uint32_t>( formatIndex );
	baseRequest.engineChoice = choice;
	baseRequest.useVad = useVad;
	baseRequest.vadModelPath.assign( (LPCWSTR)vadPath, static_cast<size_t>( vadPath.GetLength() ) );
	if( const wchar_t* key = WhisperDesktop::vulkanThreadsSettingKey( profile ) )
		baseRequest.vulkanThreads = appState.dwordLoad( key, 0u );
	if( const wchar_t* key = WhisperDesktop::vulkanDeviceSettingKey( profile ) )
	{
		const uint32_t device = appState.dwordLoad( key, 0xFFFFFFFFu );
		baseRequest.vulkanDevice = device == 0xFFFFFFFFu ? -1 : static_cast<int32_t>( device );
	}

	auto makeOutputKey = []( const CString& path, std::wstring& key ) -> bool
	{
		wchar_t fullPath[32768]{};
		const DWORD length = GetFullPathNameW( path, static_cast<DWORD>( std::size( fullPath ) ), fullPath, nullptr );
		if( length == 0 || length >= std::size( fullPath ) )
			return false;
		key.assign( fullPath, length );
		CharLowerBuffW( key.data(), static_cast<DWORD>( key.size() ) );
		return true;
	};
	auto isReserved = [this]( const std::wstring& key )
	{
		for( const auto& item : jobQueue.snapshot() )
			if( ( item.state == WhisperDesktop::QueueItemState::Pending ||
				item.state == WhisperDesktop::QueueItemState::Running ) &&
				item.request.outputFormat != static_cast<std::uint32_t>( eOutputFormat::None ) &&
				item.request.outputPathKey == key )
				return true;
		return false;
	};

	unsigned added = 0, skipped = 0;
	CString firstError;
	for( UINT index = 0; index < count; ++index )
	{
		const UINT chars = DragQueryFileW( drop, index, nullptr, 0 );
		if( chars == 0 )
		{
			++skipped;
			continue;
		}
		std::wstring nativePath( static_cast<size_t>( chars ) + 1, L'\0' );
		const UINT copied = DragQueryFileW( drop, index, nativePath.data(), chars + 1 );
		if( copied == 0 )
		{
			++skipped;
			continue;
		}
		nativePath.resize( copied );
		if( !WhisperDesktop::isSupportedQueueDropMediaPath( nativePath ) )
		{
			++skipped;
			continue;
		}
		const DWORD attributes = GetFileAttributesW( nativePath.c_str() );
		if( attributes == INVALID_FILE_ATTRIBUTES || ( attributes & FILE_ATTRIBUTE_DIRECTORY ) != 0 )
		{
			++skipped;
			continue;
		}

		WhisperDesktop::QueueJobSpec request = baseRequest;
		request.inputPath = nativePath;
		request.replaceOutput = false;
		if( request.outputFormat != static_cast<std::uint32_t>( eOutputFormat::None ) )
		{
			const std::wstring outputExtension = outputExtensionForFormat( formatIndex, false );
			const std::wstring baseOutput = WhisperDesktop::makeQueueDropOutputPath(
				nativePath, std::wstring( (LPCWSTR)outputBase, static_cast<size_t>( outputBase.GetLength() ) ),
				useInputFolderForOutput, outputExtension );
			if( baseOutput.empty() )
			{
				++skipped;
				if( firstError.IsEmpty() ) firstError = L"Could not derive an output filename for a dropped file.";
				continue;
			}
			bool queued = false;
			for( unsigned suffix = 0; suffix <= 10000; ++suffix )
			{
				const std::wstring candidate = suffix == 0
					? baseOutput : WhisperDesktop::withNumberedSuffix( baseOutput, suffix );
				CString output( candidate.c_str() );
				std::wstring key;
				if( !makeOutputKey( output, key ) )
				{
					if( firstError.IsEmpty() ) firstError = L"Unable to normalize a dropped file's output path.";
					break;
				}
				if( PathFileExists( output ) || isReserved( key ) )
					continue;
				request.outputPath = candidate;
				request.outputPathKey = key;
				std::uint64_t id = 0;
				if( jobQueue.enqueue( request, id ) )
				{
					queued = true;
					break;
				}
			}
			if( queued )
				++added;
			else
			{
				++skipped;
				if( firstError.IsEmpty() ) firstError = L"Could not reserve a unique output filename for one of the dropped files.";
			}
		}
		else
		{
			std::uint64_t id = 0;
			if( jobQueue.enqueue( request, id ) ) ++added;
			else
			{
				++skipped;
				if( firstError.IsEmpty() ) firstError = L"A dropped file could not be added to the queue.";
			}
		}
	}

	refreshQueueList();
	CString summary;
	summary.Format( L"Added %u of %u dropped files to the sequential queue; skipped %u. Jobs will run one at a time.",
		added, count, skipped );
	if( !firstError.IsEmpty() )
	{
		summary += L"\n";
		summary += firstError;
	}
	if( added == 0 && skipped == 0 )
		summary = L"No supported audio files were added.";
	resultSummary.SetWindowText( summary );
	return 0;
}

void TranscribeDlg::queueRowButtonRects( const RECT& itemRect, WhisperDesktop::QueueItemState state, RECT* cancelRect, RECT* retryRect, RECT* removeRect ) const
{
	const UINT dpi = queueList.m_hWnd ? WhisperDesktop::GetWindowDpi( queueList.m_hWnd ) : 96u;
	const auto scaled = [dpi]( int value96 ) { return MulDiv( value96, static_cast<int>( dpi ), 96 ); };
	const int inset = scaled( 2 );
	const int height = itemRect.bottom - itemRect.top - 2 * inset;
	if( height <= 0 ) return;
	const int gap = scaled( 4 );
	int x = itemRect.right - scaled( 4 );
	const auto place = [&]( int width96, RECT* target ) {
		const int width = scaled( width96 );
		x -= width;
		if( target )
		{
			target->left = x;
			target->right = x + width;
			target->top = itemRect.top + inset;
			target->bottom = itemRect.top + inset + height;
		}
		x -= gap;
	};
	if( state == WhisperDesktop::QueueItemState::Pending )
		place( 56, cancelRect );
	else if( state == WhisperDesktop::QueueItemState::Failed || state == WhisperDesktop::QueueItemState::Stopped || state == WhisperDesktop::QueueItemState::Cancelled )
	{
		place( 56, removeRect );
		place( 48, retryRect );
	}
	else if( state == WhisperDesktop::QueueItemState::Completed )
		place( 56, removeRect );
}

LRESULT TranscribeDlg::onQueueDrawItem( UINT, WPARAM, LPARAM lParam, BOOL& bHandled )
{
	DRAWITEMSTRUCT* item = reinterpret_cast<DRAWITEMSTRUCT*>( lParam );
	if( !item || item->CtlID != IDC_QUEUE_LIST || item->CtlType != ODT_LISTBOX )
	{
		bHandled = FALSE;
		return 0;
	}
	bHandled = TRUE;
	const bool selected = ( item->itemState & ODS_SELECTED ) != 0;
	::FillRect( item->hDC, &item->rcItem, reinterpret_cast<HBRUSH>( static_cast<INT_PTR>( selected ? COLOR_HIGHLIGHT : COLOR_WINDOW ) + 1 ) );
	HFONT font = reinterpret_cast<HFONT>( queueList.SendMessage( WM_GETFONT ) );
	HGDIOBJ previousFont = font ? ::SelectObject( item->hDC, font ) : nullptr;
	const int previousMode = ::SetBkMode( item->hDC, TRANSPARENT );
	const COLORREF previousColor = ::SetTextColor( item->hDC, ::GetSysColor( selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT ) );
	const bool haveItem = static_cast<size_t>( item->itemID ) < queueItemsCache_.size();
	const WhisperDesktop::QueueItemState state = haveItem ? queueItemsCache_[ static_cast<size_t>( item->itemID ) ].state : WhisperDesktop::QueueItemState::Running;
	RECT cancelRect{}, retryRect{}, removeRect{};
	queueRowButtonRects( item->rcItem, state, &cancelRect, &retryRect, &removeRect );
	RECT textRect = item->rcItem;
	int buttonsLeft = item->rcItem.right;
	if( cancelRect.right > cancelRect.left ) buttonsLeft = cancelRect.left;
	if( retryRect.right > retryRect.left && retryRect.left < buttonsLeft ) buttonsLeft = retryRect.left;
	if( removeRect.right > removeRect.left && removeRect.left < buttonsLeft ) buttonsLeft = removeRect.left;
	const int dpi = static_cast<int>( WhisperDesktop::GetWindowDpi( queueList.m_hWnd ) );
	textRect.right = buttonsLeft - MulDiv( 6, dpi, 96 );
	textRect.left += MulDiv( 4, dpi, 96 );
	std::vector<wchar_t> text;
	if( item->itemID != static_cast<UINT>( -1 ) )
	{
		const LRESULT textLength = queueList.SendMessage( LB_GETTEXTLEN, item->itemID, 0 );
		if( textLength != LB_ERR && textLength >= 0 &&
			static_cast<ULONGLONG>( textLength ) < 1024ull * 1024ull )
		{
			try
			{
				text.resize( static_cast<std::size_t>( textLength ) + 1 );
				if( queueList.SendMessage( LB_GETTEXT, item->itemID,
					reinterpret_cast<LPARAM>( text.data() ) ) == LB_ERR )
					text.clear();
			}
			catch( ... ) { text.clear(); }
		}
	}
	if( !text.empty() )
		::DrawTextW( item->hDC, text.data(), -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
	const auto drawButton = [&]( const RECT& rect, const wchar_t* label ) {
		if( rect.right <= rect.left ) return;
		::DrawFrameControl( item->hDC, const_cast<RECT*>( &rect ), DFC_BUTTON, DFCS_BUTTONPUSH );
		::DrawTextW( item->hDC, label, -1, const_cast<RECT*>( &rect ), DT_CENTER | DT_VCENTER | DT_SINGLELINE );
	};
	drawButton( cancelRect, L"Cancel" );
	drawButton( retryRect, L"Retry" );
	drawButton( removeRect, L"Remove" );
	::SetTextColor( item->hDC, previousColor );
	::SetBkMode( item->hDC, previousMode );
	if( previousFont ) ::SelectObject( item->hDC, previousFont );
	if( item->itemState & ODS_FOCUS )
		::DrawFocusRect( item->hDC, &item->rcItem );
	return TRUE;
}

LRESULT TranscribeDlg::onQueueRowAction( UINT, WPARAM wParam, LPARAM lParam, BOOL& bHandled )
{
	bHandled = TRUE;
	const int index = static_cast<int>( wParam );
	if( index < 0 || static_cast<size_t>( index ) >= queueItemsCache_.size() )
		return 0;
	RECT itemRect{};
	if( queueList.SendMessage( LB_GETITEMRECT, static_cast<WPARAM>( index ), reinterpret_cast<LPARAM>( &itemRect ) ) == LB_ERR )
		return 0;
	const POINT point{ static_cast<SHORT>( LOWORD( lParam ) ), static_cast<SHORT>( HIWORD( lParam ) ) };
	const size_t slot = static_cast<size_t>( index );
	const std::uint64_t id = queueItemsCache_[ slot ].id;
	RECT cancelRect{}, retryRect{}, removeRect{};
	queueRowButtonRects( itemRect, queueItemsCache_[ slot ].state, &cancelRect, &retryRect, &removeRect );
	bool acted = false;
	if( cancelRect.right > cancelRect.left && ::PtInRect( &cancelRect, point ) )
		acted = jobQueue.cancelPending( id );
	else if( retryRect.right > retryRect.left && ::PtInRect( &retryRect, point ) )
		acted = jobQueue.retry( id );
	else if( removeRect.right > removeRect.left && ::PtInRect( &removeRect, point ) )
		acted = jobQueue.remove( id );
	if( !acted )
		return 0;
	refreshQueueList();
	if( !queueItemsCache_.empty() )
	{
		const size_t restore = static_cast<size_t>( index ) < queueItemsCache_.size() ? static_cast<size_t>( index ) : queueItemsCache_.size() - 1;
		queueList.SendMessage( LB_SETCURSEL, static_cast<WPARAM>( restore ), 0 );
	}
	return 1;
}

void TranscribeDlg::onCancelQueuedItem()
{
	const int selected = static_cast<int>( queueList.SendMessage( LB_GETCURSEL, 0, 0 ) );
	if( selected < 0 ) return;
	const auto items = jobQueue.snapshot();
	if( static_cast<size_t>( selected ) >= items.size() ) return;
	if( !jobQueue.cancelPending( items[ static_cast<size_t>( selected ) ].id ) )
	{
		transcribeError( L"Only a job that has not started can be cancelled here." );
		return;
	}
	refreshQueueList();
}

void TranscribeDlg::onStartQueue()
{
	if( transcribeArgs.visualState.load( std::memory_order_acquire ) != eVisualState::Idle ) return;
	if( !jobQueue.start() ) return;
	startNextQueuedJob();
}

void TranscribeDlg::saveQueueSetting( const wchar_t* key )
{
	if( !key )
		return;
	for( auto& saved : queueSavedSettings )
		if( saved.key == key )
			return;
	for( auto& saved : queueSavedSettings )
		if( saved.key.IsEmpty() )
		{
			saved.key = key;
			saved.value = appState.dwordLoad( key, 0xFFFFFFFFu );
			queueSettingsSaved = true;
			return;
		}
}

void TranscribeDlg::restoreQueueSettings()
{
	if( !queueSettingsSaved )
		return;
	for( auto& saved : queueSavedSettings )
	{
		if( !saved.key.IsEmpty() )
			appState.dwordStore( saved.key, saved.value );
		saved.key.Empty();
		saved.value = 0xFFFFFFFFu;
	}
	queueSettingsSaved = false;
}

void TranscribeDlg::startNextQueuedJob()
{
	while( transcribeArgs.visualState.load( std::memory_order_acquire ) == eVisualState::Idle )
	{
		WhisperDesktop::QueueItem item;
		if( !jobQueue.beginNext( item ) ) { restoreQueueSettings(); refreshQueueList(); return; }
		activeQueueItemId = item.id;
		if( item.request.engineChoice == WhisperDesktop::EngineChoice::CrispAsr )
		{
			CString crispExe;
			if( !findCrispAsrEngine( crispExe ) )
			{
				jobQueue.finish( activeQueueItemId, WhisperDesktop::QueueItemState::Failed,
					L"CrispASR is not installed next to WhisperDesktop.exe." );
				activeQueueItemId = 0;
				refreshQueueList();
				continue;
			}
		}
		sourceMediaPath.SetWindowText( item.request.inputPath.c_str() );
		transcribeOutputPath.SetWindowText( item.request.outputPath.c_str() );
		transcribeOutFormat.SetCurSel( static_cast<int>( item.request.outputFormat ) );
		engineSelector.SetCurSel( engineChoiceSelectionIndex( item.request.engineChoice ) );
		languageSelector.selectLanguage( item.request.language );
		cbTranslate.setChecked( item.request.translate );
		vadEnabled.SetCheck( item.request.useVad ? BST_CHECKED : BST_UNCHECKED );
		vadModelPath.SetWindowText( item.request.vadModelPath.c_str() );
		queuedReplaceOutput = item.request.replaceOutput;
		saveQueueSetting( L"audioVerify" );
		appState.dwordStore( L"audioVerify", item.request.verifyAudio ? 1u : 0u );
		const auto choice = item.request.engineChoice;
		if( choice == WhisperDesktop::EngineChoice::WhisperCppCuda ||
			choice == WhisperDesktop::EngineChoice::TranscribeCppCuda )
		{
			if( const wchar_t* key = WhisperDesktop::cudaThreadsSettingKey( choice ) )
			{
				saveQueueSetting( key );
				appState.dwordStore( key, item.request.cudaThreads );
			}
			if( const wchar_t* key = WhisperDesktop::cudaDeviceSettingKey( choice ) )
			{
				saveQueueSetting( key );
				appState.dwordStore( key, item.request.cudaDevice < 0 ? 0xFFFFFFFFu : static_cast<uint32_t>( item.request.cudaDevice ) );
			}
		}
		else
		{
			const auto profile = WhisperDesktop::resolveVulkanOptionsProfile(
				choice, inspectWhisperModelFormat( appState.source.path ) );
			if( const wchar_t* key = WhisperDesktop::vulkanThreadsSettingKey( profile ) )
			{
				saveQueueSetting( key );
				appState.dwordStore( key, item.request.vulkanThreads );
			}
			if( const wchar_t* key = WhisperDesktop::vulkanDeviceSettingKey( profile ) )
			{
				saveQueueSetting( key );
				appState.dwordStore( key, item.request.vulkanDevice < 0 ? 0xFFFFFFFFu : static_cast<uint32_t>( item.request.vulkanDevice ) );
			}
		}
		updateEngineSelectionControls();
		refreshQueueList();
		queueDispatching = true;
		onTranscribe();
		queueDispatching = false;
		if( transcribeArgs.visualState.load( std::memory_order_acquire ) == eVisualState::Idle )
		{
			jobQueue.finish( activeQueueItemId, WhisperDesktop::QueueItemState::Failed, L"Could not start" );
			activeQueueItemId = 0;
			refreshQueueList();
			continue;
		}
		return;
	}
}

LRESULT TranscribeDlg::onQueueAdvance( UINT, WPARAM, LPARAM, BOOL& handled )
{
	handled = TRUE;
	startNextQueuedJob();
	return 0;
}

void TranscribeDlg::setPending( bool nowPending )
{
	pendingState.setPending( nowPending );
	::EnableWindow( GetDlgItem( IDC_QUEUE_ADD ), nowPending ? FALSE : TRUE );
	::EnableWindow( GetDlgItem( IDC_QUEUE_START ), nowPending ? FALSE : jobQueue.pendingCount() ? TRUE : FALSE );
	::EnableWindow( GetDlgItem( IDC_QUEUE_CANCEL ), jobQueue.pendingCount() ? TRUE : FALSE );
}

void TranscribeDlg::transcribeError( LPCTSTR text, HRESULT hr )
{
	reportError( m_hWnd, text, L"Unable to transcribe audio", hr );
}


void TranscribeDlg::onOpenResult()
{
	if( transcribeArgs.format == eOutputFormat::None ||
		transcribeArgs.pathOutput.IsEmpty() ||
		!PathFileExists( transcribeArgs.pathOutput ) )
	{
		transcribeError( L"The completed transcript file is no longer available.",
			HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ) );
		return;
	}

	const HINSTANCE result = ShellExecuteW( m_hWnd, L"open",
		transcribeArgs.pathOutput, nullptr, nullptr, SW_SHOWNORMAL );
	if( reinterpret_cast<INT_PTR>( result ) <= 32 )
		transcribeError( L"Windows could not open the transcript with the default application.",
			HRESULT_FROM_WIN32( ERROR_GEN_FAILURE ) );
}


namespace
{
	static std::wstring audioReviewTime( std::uint64_t ticks )
	{
		const std::uint64_t ms = ticks / 10000;
		wchar_t text[ 64 ]{};
		swprintf_s( text, L"%02llu:%02llu:%02llu.%03llu",
			static_cast<unsigned long long>( ms / 3600000 ),
			static_cast<unsigned long long>( ms / 60000 % 60 ),
			static_cast<unsigned long long>( ms / 1000 % 60 ),
			static_cast<unsigned long long>( ms % 1000 ) );
		return text;
	}

	class AudioReviewDlg :
		public CDialogImpl<AudioReviewDlg>
	{
		const std::vector<WhisperDesktop::AudioReviewItem>& items;

		void updateSelection()
		{
			const int selected = static_cast<int>( ::SendDlgItemMessageW(
				m_hWnd, IDC_AUDIO_REVIEW_LIST, LB_GETCURSEL, 0, 0 ) );
			if( selected < 0 || static_cast<std::size_t>( selected ) >= items.size() )
			{
				::SetDlgItemTextW( m_hWnd, IDC_AUDIO_REVIEW_DETAIL, L"Select a review item." );
				::EnableWindow( GetDlgItem( IDC_AUDIO_REVIEW_PLAY_A ), FALSE );
				::EnableWindow( GetDlgItem( IDC_AUDIO_REVIEW_PLAY_B ), FALSE );
				return;
			}

			const auto& item = items[ static_cast<std::size_t>( selected ) ];
			std::wstring detail;
			detail += item.label;
			if( item.endTicks > item.beginTicks )
			{
				detail += L"\r\nTime range: ";
				detail += audioReviewTime( item.beginTicks );
				detail += L" – ";
				detail += audioReviewTime( item.endTicks );
			}
			detail += L"\r\nDecision: ";
			detail += item.decision;
			if( !item.reason.empty() )
			{
				detail += L"\r\n\r\nEvidence:\r\n";
				detail += item.reason;
			}
			if( !item.before.empty() )
			{
				detail += L"\r\n\r\nOriginal text:\r\n";
				detail += item.before;
			}
			if( !item.after.empty() )
			{
				detail += L"\r\n\r\nFresh audio decode:\r\n";
				detail += item.after;
			}
			if( item.audioBEndTicks > item.audioBBeginTicks )
			{
				detail += L"\r\n\r\nCompared audio A: ";
				detail += audioReviewTime( item.audioABeginTicks );
				detail += L" – ";
				detail += audioReviewTime( item.audioAEndTicks );
				detail += L"\r\nCompared audio B: ";
				detail += audioReviewTime( item.audioBBeginTicks );
				detail += L" – ";
				detail += audioReviewTime( item.audioBEndTicks );
			}
			else if( item.audioAPath.empty() )
			{
				detail += L"\r\n\r\nAudio preview is unavailable for this item.";
			}

			::SetDlgItemTextW( m_hWnd, IDC_AUDIO_REVIEW_DETAIL, detail.c_str() );
			::EnableWindow( GetDlgItem( IDC_AUDIO_REVIEW_PLAY_A ), !item.audioAPath.empty() );
			::EnableWindow( GetDlgItem( IDC_AUDIO_REVIEW_PLAY_B ), !item.audioBPath.empty() );
			::SetDlgItemTextW( m_hWnd, IDC_AUDIO_REVIEW_PLAY_A,
				item.kind == WhisperDesktop::AudioReviewKind::UncertainInterval
					? L"Play interval" : L"Play A" );
		}

		void stopPlayback()
		{
			PlaySoundW( nullptr, nullptr, 0 );
		}

	public:
		enum { IDD = IDD_AUDIO_REVIEW };
		explicit AudioReviewDlg( const std::vector<WhisperDesktop::AudioReviewItem>& reviewItems )
			: items( reviewItems ) { }

		BEGIN_MSG_MAP( AudioReviewDlg )
			MESSAGE_HANDLER( WM_INITDIALOG, OnInitDialog )
			COMMAND_HANDLER( IDC_AUDIO_REVIEW_LIST, LBN_SELCHANGE, OnSelection )
			COMMAND_ID_HANDLER( IDC_AUDIO_REVIEW_PLAY_A, OnPlayA )
			COMMAND_ID_HANDLER( IDC_AUDIO_REVIEW_PLAY_B, OnPlayB )
			COMMAND_ID_HANDLER( IDC_AUDIO_REVIEW_STOP, OnStop )
			COMMAND_ID_HANDLER( IDOK, OnClose )
			COMMAND_ID_HANDLER( IDCANCEL, OnClose )
			MSG_WM_CLOSE( OnWmClose )
		END_MSG_MAP()

		LRESULT OnInitDialog( UINT, WPARAM, LPARAM, BOOL& handled )
		{
			WhisperDesktop::ApplyWindows11Chrome( m_hWnd );
			handled = TRUE;
			::SetWindowTextW( m_hWnd, L"Review audio verification" );
			for( const auto& item : items )
			{
				std::wstring row = item.label;
				if( !item.decision.empty() )
				{
					row += L" — ";
					row += item.decision;
				}
				::SendDlgItemMessageW( m_hWnd, IDC_AUDIO_REVIEW_LIST, LB_ADDSTRING, 0,
					reinterpret_cast<LPARAM>( row.c_str() ) );
			}
			if( !items.empty() )
				::SendDlgItemMessageW( m_hWnd, IDC_AUDIO_REVIEW_LIST, LB_SETCURSEL, 0, 0 );
			updateSelection();
			return TRUE;
		}

		LRESULT OnSelection( WORD, WORD, HWND, BOOL& )
		{
			stopPlayback();
			updateSelection();
			return 0;
		}
		LRESULT OnPlayA( WORD, WORD, HWND, BOOL& )
		{
			const int selected = static_cast<int>( ::SendDlgItemMessageW(
				m_hWnd, IDC_AUDIO_REVIEW_LIST, LB_GETCURSEL, 0, 0 ) );
			if( selected >= 0 && static_cast<std::size_t>( selected ) < items.size() &&
				!items[ static_cast<std::size_t>( selected ) ].audioAPath.empty() )
			{
				stopPlayback();
				PlaySoundW( items[ static_cast<std::size_t>( selected ) ].audioAPath.c_str(),
					nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT );
			}
			return 0;
		}
		LRESULT OnPlayB( WORD, WORD, HWND, BOOL& )
		{
			const int selected = static_cast<int>( ::SendDlgItemMessageW(
				m_hWnd, IDC_AUDIO_REVIEW_LIST, LB_GETCURSEL, 0, 0 ) );
			if( selected >= 0 && static_cast<std::size_t>( selected ) < items.size() &&
				!items[ static_cast<std::size_t>( selected ) ].audioBPath.empty() )
			{
				stopPlayback();
				PlaySoundW( items[ static_cast<std::size_t>( selected ) ].audioBPath.c_str(),
					nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT );
			}
			return 0;
		}
		LRESULT OnStop( WORD, WORD, HWND, BOOL& )
		{
			stopPlayback();
			return 0;
		}
		LRESULT OnClose( WORD, WORD, HWND, BOOL& )
		{
			stopPlayback();
			EndDialog( IDOK );
			return 0;
		}
		void OnWmClose()
		{
			stopPlayback();
			EndDialog( IDCANCEL );
		}
	};
}


void TranscribeDlg::clearAudioReview() noexcept
{
	PlaySoundW( nullptr, nullptr, 0 );
	reviewSnapshot.reset();
	if( reviewAudioButton.IsWindow() )
	{
		reviewAudioButton.EnableWindow( FALSE );
		reviewAudioButton.ShowWindow( SW_HIDE );
	}
}

void TranscribeDlg::onReviewAudio()
{
	if( !reviewSnapshot )
		return;
	const auto& items = reviewSnapshot->items();
	if( items.empty() )
		return;
	AudioReviewDlg dialog( items );
	const INT_PTR result = dialog.DoModal( m_hWnd );
	if( result == -1 )
		transcribeError( L"Could not open the audio review window.",
			HRESULT_FROM_WIN32( GetLastError() ) );
}

void TranscribeDlg::onTranscribe()
{
	switch( transcribeArgs.visualState.load( std::memory_order_relaxed ) )
	{
	case eVisualState::Running:
	{
		bool stopWholeQueue = activeQueueItemId == 0;
		if( activeQueueItemId != 0 )
		{
			// Stopping one file must not silently discard the rest of the queue (audit F26).
			const int answer = MessageBox(
				L"Stop transcription?\n\nYes - stop this file and the whole queue\nNo - stop this file only (keep the queue)\nCancel - keep transcribing",
				L"Transcription running", MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2 );
			if( answer == IDCANCEL )
				return;
			stopWholeQueue = answer == IDYES;
		}
		const bool cancellationAccepted = activeExecutionContext
			? activeExecutionContext->requestCancellation()
			: jobCoordinator.requestCancel( transcribeArgs.jobId );
		if( cancellationAccepted )
		{
			if( stopWholeQueue && activeQueueItemId != 0 )
			{
				jobQueue.cancelPending();
				refreshQueueList();
			}
			auto expected = eVisualState::Running;
			if( transcribeArgs.visualState.compare_exchange_strong(
				expected, eVisualState::Stopping, std::memory_order_acq_rel, std::memory_order_acquire ) )
			{
				transcribeButton.SetWindowText( L"Cancelling..." );
				transcribeButton.EnableWindow( FALSE );
			}
		}
		return;
	}
	case eVisualState::Stopping:
	case eVisualState::Committing:
		return;
	}

	// Validate input
	sourceMediaPath.GetWindowText( transcribeArgs.pathMedia );
	if( transcribeArgs.pathMedia.GetLength() <= 0 )
	{
		transcribeError( L"Please select an input audio file" );
		return;
	}

	if( !PathFileExists( transcribeArgs.pathMedia ) )
	{
		transcribeError( L"Input audio file does not exist", HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ) );
		return;
	}

	transcribeArgs.engineChoice = selectedEngineChoice();
	transcribeArgs.useCrispAsr = transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::CrispAsr;
	if( !transcribeArgs.useCrispAsr &&
		!WhisperDesktop::isWhisperEngineChoiceValue( static_cast<std::uint32_t>( transcribeArgs.engineChoice ) ) )
	{
		transcribeError( L"Select a valid transcription engine." );
		return;
	}
	appState.dwordStore( regValEngineChoice, static_cast<uint32_t>( transcribeArgs.engineChoice ) );
	appState.dwordStore( L"transcribeEngine", transcribeArgs.useCrispAsr ? 1u : 0u );
	const bool selectedVulkan = transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::AutoVulkan ||
		transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::WhisperCppVulkan ||
		transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::TranscribeCppVulkan;
	if( !transcribeArgs.useCrispAsr )
		appState.dwordStore( regValVulkanEnabled, selectedVulkan ? 1u : 0u );
	transcribeArgs.builtinModelLoadedAtStart = appState.model != nullptr;
	if( !transcribeArgs.useCrispAsr &&
		!engineChoiceHasModel( appState, transcribeArgs.engineChoice,
			inspectWhisperModelFormat( appState.source.path ) ) )
	{
		transcribeError( L"No Whisper model is loaded. Press Back to load one." );
		return;
	}
	if( transcribeArgs.useCrispAsr )
	{
		CString crispExe;
		if( !findCrispAsrEngine( crispExe ) )
		{
			transcribeError( L"CrispASR is not installed. Its folder must be next to WhisperDesktop.exe." );
			return;
		}
	}
	transcribeArgs.language = languageSelector.selectedLanguage();
	transcribeArgs.translate = !transcribeArgs.useCrispAsr && cbTranslate.checked();
	if( !transcribeArgs.useCrispAsr && isInvalidTranslate( m_hWnd, transcribeArgs.language, transcribeArgs.translate ) )
		return;

	const int formatSelection = transcribeOutFormat.GetCurSel();
	transcribeArgs.format = ( formatSelection >= 0 && formatSelection <= 5 )
		? static_cast<eOutputFormat>( static_cast<uint8_t>( formatSelection ) ) : eOutputFormat::None;
	if( transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::WhisperCppVulkan ||
		transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::TranscribeCppVulkan ||
		transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::WhisperCppCuda ||
		transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::TranscribeCppCuda ||
		transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::AutoVulkan )
	{
		CString preflightDetail;
		// Readiness is refreshed asynchronously when the model, engine or options change.
		// The execution host performs its own integrity recheck before launching the child.
		const auto preflight = engineReadinessPlan( preflightDetail, false );
		const bool cudaProbePending =
			( transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::WhisperCppCuda ||
			  transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::TranscribeCppCuda ) &&
			cudaProbeRunning.load( std::memory_order_acquire );
		if( cudaProbePending )
		{
			engineReadiness.SetWindowText( L"Still verifying the CUDA engine and runtime. Please wait for the readiness check to finish." );
			return;
		}
		// Auto may fall back to a loaded built-in model; it must only be stopped
		// here when that fallback would need a built-in model that is not loaded.
		if( preflight.fallback != WhisperDesktop::EngineFallback::None &&
			( transcribeArgs.engineChoice != WhisperDesktop::EngineChoice::AutoVulkan ||
				preflight.fallback == WhisperDesktop::EngineFallback::BuiltinModelNotLoaded ) )
		{
			CString message = L"The selected engine is not ready. ";
			if( preflight.fallback == WhisperDesktop::EngineFallback::EngineUnavailable &&
				!preflightDetail.IsEmpty() )
				message += preflightDetail;
			else
				message += CA2W( WhisperDesktop::engineFallbackReason( preflight.fallback ), CP_UTF8 );
			transcribeError( message, HRESULT_FROM_WIN32( ERROR_NOT_SUPPORTED ) );
			updateEngineReadiness();
			return;
		}
	}
	if( transcribeArgs.format != eOutputFormat::None )
	{
		transcribeOutputPath.GetWindowText( transcribeArgs.pathOutput );
		if( transcribeArgs.pathOutput.GetLength() <= 0 )
		{
			transcribeError( L"Please select an output text file" );
			return;
		}
		if( queueDispatching )
			transcribeArgs.replaceOutput = queuedReplaceOutput;
		else
		{
			transcribeArgs.replaceOutput = false;
			if( PathFileExists( transcribeArgs.pathOutput ) )
			{
				CString prompt;
				prompt.Format(
					L"The following output file already exists:\n\n%s\n\nYes: replace it after successful transcription.\nNo: create a numbered copy.\nCancel: keep the current file.",
					(LPCTSTR)transcribeArgs.pathOutput );
				const int resp = MessageBox(
					prompt, L"Output file already exists", MB_ICONQUESTION | MB_YESNOCANCEL );
				if( resp == IDYES )
					transcribeArgs.replaceOutput = true;
				else if( resp == IDNO )
				{
					CString numberedPath;
					if( !chooseUnusedOutputPath( transcribeArgs.pathOutput, numberedPath ) )
					{
						transcribeError( L"Unable to find an unused output filename.", HRESULT_FROM_WIN32( ERROR_FILE_EXISTS ) );
						return;
					}
					transcribeArgs.pathOutput = numberedPath;
					transcribeOutputPath.SetWindowText( numberedPath );
				}
				else
					return;
			}
		}
		appState.stringStore( regValOutPath, transcribeArgs.pathOutput );
	}
	else
		cbConsole.ensureChecked();

	appState.dwordStore( regValOutFormat, (uint32_t)(int)transcribeArgs.format );
	appState.boolStore( regValUseInputFolder, isChecked( useInputFolder ) );
	appState.dwordStore( regValAutoOpenEditor, isChecked( autoOpenEditor ) ? 1u : 0u );
	languageSelector.saveSelection( appState );
	cbTranslate.saveSelection( appState );
	appState.stringStore( regValInput, transcribeArgs.pathMedia );

	transcribeArgs.noSpeechDetected.store( false, std::memory_order_relaxed );
	transcribeArgs.useVad = false;
	transcribeArgs.useVulkan = false;
	// CrispASR has different capabilities. Do not overwrite the user's saved Whisper profile
	// with the disabled effective values required only for this one CrispASR job.
	if( !transcribeArgs.useCrispAsr )
	{
		transcribeArgs.useVad = ( vadEnabled.GetCheck() == BST_CHECKED );
		transcribeArgs.pathVadModel = WhisperDesktop::EngineJobRuntimeProbe::bundledSileroVadPath().c_str();
		vadModelPath.SetWindowText( transcribeArgs.pathVadModel );
		if( transcribeArgs.useVad && ( transcribeArgs.pathVadModel.IsEmpty() || !PathFileExists( transcribeArgs.pathVadModel ) ) )
		{
			transcribeError( L"The bundled Silero VAD model is missing from the application folder.", HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ) );
			return;
		}
		// The bundled model path is derived from the application directory.
		appState.dwordStore( regValVadEnabled, transcribeArgs.useVad ? 1u : 0u );
		transcribeArgs.useVulkan = selectedVulkan;
		appState.dwordStore( regValVulkanEnabled, transcribeArgs.useVulkan ? 1u : 0u );
	}

	const WhisperDesktop::JobHandle job = jobCoordinator.beginJob();
	if( !job )
	{
		transcribeError( L"Another transcription job is still active." );
		return;
	}
	transcribeArgs.jobId = job.id;
	clearAudioReview();
	if( !jobCoordinator.transition( job.id, WhisperDesktop::JobState::Running ) )
	{
		jobCoordinator.finishJob( job.id, WhisperDesktop::JobState::Failed );
		transcribeError( L"Could not start the transcription job controller." );
		return;
	}

	resultSummary.SetWindowText( L"Transcription is running. The completed result will appear here." );
	openResultButton.ShowWindow( SW_HIDE );
	openResultButton.EnableWindow( FALSE );
	reviewAudioButton.ShowWindow( SW_HIDE );
	reviewAudioButton.EnableWindow( FALSE );
	setPending( true );
	::SetWindowText( GetDlgItem( IDC_PENDING_TEXT ), L"Starting transcription..." );
	progressBar.PostMessage( PBM_SETPOS, 0, 0 );
	transcribeArgs.visualState.store( eVisualState::Running, std::memory_order_relaxed );
	WhisperDesktop::EngineExecutionConfiguration executionConfiguration;
	executionConfiguration.jobId = transcribeArgs.jobId;
	executionConfiguration.inputPath = std::wstring( (LPCWSTR)transcribeArgs.pathMedia );
	executionConfiguration.outputPath = std::wstring( (LPCWSTR)transcribeArgs.pathOutput );
	executionConfiguration.finalOutputPath = std::wstring( (LPCWSTR)transcribeArgs.pathOutput );
	executionConfiguration.language = transcribeArgs.language;
	executionConfiguration.translate = transcribeArgs.translate;
	executionConfiguration.useVad = transcribeArgs.useVad;
	executionConfiguration.verifyAudio = appState.dwordLoad( L"audioVerify", 1u ) != 0;
	executionConfiguration.replaceExistingOutput = transcribeArgs.replaceOutput;
	executionConfiguration.engineChoice = transcribeArgs.engineChoice;
					executionConfiguration.cudaRuntimeRoot = std::wstring(
		(LPCWSTR)appState.stringLoad( L"cudaToolkitRoot" ) );
	executionConfiguration.classicCudaEngineRoot = std::wstring(
		(LPCWSTR)appState.stringLoad( L"whisperCppCudaEngineRoot" ) );
	executionConfiguration.ggufCudaEngineRoot = std::wstring(
		(LPCWSTR)appState.stringLoad( L"transcribeCppCudaEngineRoot" ) );
	executionConfiguration.useCrispAsr = transcribeArgs.useCrispAsr;
	executionConfiguration.useVulkan = transcribeArgs.useVulkan;
	executionConfiguration.modelPath = std::wstring(
		(LPCWSTR)appState.source.path, static_cast<std::size_t>( appState.source.path.GetLength() ) );
	executionConfiguration.hasLoadedBuiltinModel = transcribeArgs.builtinModelLoadedAtStart;
	executionConfiguration.vadModelPath = std::wstring(
		(LPCWSTR)transcribeArgs.pathVadModel, static_cast<std::size_t>( transcribeArgs.pathVadModel.GetLength() ) );
	executionConfiguration.vulkanOptions.classicThreads = appState.dwordLoad( L"whisperCppVulkanThreads", 0u );
	executionConfiguration.vulkanOptions.classicDevice = appState.dwordLoad( L"whisperCppVulkanDevice", 0xFFFFFFFFu );
	executionConfiguration.vulkanOptions.ggufThreads = appState.dwordLoad( L"transcribeCppVulkanThreads", 0u );
	executionConfiguration.vulkanOptions.ggufDevice = appState.dwordLoad( L"transcribeCppVulkanDevice", 0xFFFFFFFFu );
	executionConfiguration.vulkanOptions.classicCudaThreads = appState.dwordLoad( L"whisperCppCudaThreads", 0u );
	executionConfiguration.vulkanOptions.classicCudaDevice = appState.dwordLoad( L"whisperCppCudaDevice", 0xFFFFFFFFu );
	executionConfiguration.vulkanOptions.ggufCudaThreads = appState.dwordLoad( L"transcribeCppCudaThreads", 0u );
	executionConfiguration.vulkanOptions.ggufCudaDevice = appState.dwordLoad( L"transcribeCppCudaDevice", 0xFFFFFFFFu );
	// EngineOutputFormat intentionally mirrors the stable zero-based UI format values.
	executionConfiguration.outputFormat = static_cast<WhisperDesktop::EngineOutputFormat>( transcribeArgs.format );
	activeExecutionContext.reset();
	engineJobUiEventAdapter.reset( new EngineJobUiEventAdapter( *this ) );
	activeExecutionContext.reset( new WhisperDesktop::EngineExecutionContext(
		jobCoordinator, std::move( executionConfiguration ), job.cancellation,
		engineJobUiEventAdapter.get() ) );
	transcribeButton.SetWindowText( L"Stop" );
	work.post();
}


class TranscribeDlg::EngineJobUiObserverAdapter final :
	public WhisperDesktop::IEngineJobObserver,
	public WhisperDesktop::ITranscriptionJobExecutionObserver
{
	TranscribeDlg& dialog_;
public:
	explicit EngineJobUiObserverAdapter( TranscribeDlg& dialog ) noexcept : dialog_( dialog ) { }
	void onPlanned( const WhisperDesktop::EnginePlan& plan ) override
	{
		dialog_.transcribeArgs.plannedEngine = CA2W( WhisperDesktop::engineName( plan.selected ), CP_UTF8 );
		if( plan.fallback != WhisperDesktop::EngineFallback::None && dialog_.transcribeArgs.vulkanSkipReason.IsEmpty() )
			dialog_.transcribeArgs.vulkanSkipReason = CA2W( WhisperDesktop::engineFallbackReason( plan.fallback ), CP_UTF8 );
		dialog_.postJobStage( transcribeStageEnginePlanned );
	}
	void onEngineResult( const WhisperDesktop::EngineJobUiResult& result ) override
	{
		if( result.engine == WhisperDesktop::EngineKind::BuiltinWhisper )
		{
			dialog_.transcribeArgs.mediaDuration = result.mediaDuration;
			dialog_.transcribeArgs.outputUnits = result.outputUnits;
			dialog_.transcribeArgs.vadNote = result.note.c_str();
			if( result.shortAudio ) dialog_.transcribeArgs.errorMessage = L"Whisper could not process this audio interval because it is shorter than one second.";
			else if( result.readThreadError ) dialog_.getThreadError();
			return;
		}
			if( WhisperDesktop::EngineDispatch::isVulkanEngine( result.engine ) ||
				result.engine == WhisperDesktop::EngineKind::WhisperCppCuda ||
				result.engine == WhisperDesktop::EngineKind::TranscribeCppCuda )
		{
			dialog_.transcribeArgs.vulkanSkipReason = result.skipReason.c_str();
			if( !result.note.empty() ) dialog_.transcribeArgs.vadNote = result.note.c_str();
			dialog_.transcribeArgs.vulkanUsed = result.usedVulkan;
				dialog_.transcribeArgs.cudaUsed = result.usedCuda;
			dialog_.transcribeArgs.outputUnits = result.outputUnits;
			dialog_.transcribeArgs.mediaDuration = result.mediaDuration;
				if( FAILED( static_cast<HRESULT>( result.status ) ) && dialog_.transcribeArgs.errorMessage.IsEmpty() )
					dialog_.transcribeArgs.errorMessage = result.errorMessage.empty()
						? ( result.usedCuda || result.engine == WhisperDesktop::EngineKind::WhisperCppCuda ||
							result.engine == WhisperDesktop::EngineKind::TranscribeCppCuda ? L"CUDA transcription failed." : L"Vulkan transcription failed." )
						: result.errorMessage.c_str();
		}
	}
	void onPrepared( const WhisperDesktop::EngineJobExecutionHost::Prepared& prepared ) override
	{
		dialog_.transcribeArgs.resultFlags = prepared.resultFlags;
		if( !prepared.vulkanSkipReason.empty() ) dialog_.transcribeArgs.vulkanSkipReason = prepared.vulkanSkipReason.c_str();
	}
	void onPreparationFailed( HRESULT ) override { dialog_.getThreadError(); }
	void onExecutionResult( const WhisperDesktop::EngineJobExecutionHost::Result& result, std::size_t units ) override
	{
		dialog_.transcribeArgs.outputUnits = units;
		if( result.job.execution.engine.engine == WhisperDesktop::EngineKind::CrispAsr )
			dialog_.transcribeArgs.crispAsrUsed = result.job.execution.engine.status == WhisperDesktop::EngineRunStatus::Completed;
		if( !result.job.diagnostic.empty() )
		{
			dialog_.transcribeArgs.errorMessage = CA2W( result.job.diagnostic.c_str(), CP_UTF8 );
			if( result.job.execution.engine.status == WhisperDesktop::EngineRunStatus::Unsupported &&
				!result.job.execution.plan.allowBuiltinFallback && !result.vulkanSkipReason.empty() )
			{
				CString error = dialog_.transcribeArgs.errorMessage;
				error += L" "; error += result.vulkanSkipReason.c_str();
				dialog_.transcribeArgs.errorMessage = error;
			}
		}
	}
	void onExecutionException( HRESULT status, const wchar_t* message ) override
	{
		if( message != nullptr && *message != L'\0' ) dialog_.transcribeArgs.errorMessage = message;
		else if( status == E_OUTOFMEMORY ) dialog_.transcribeArgs.errorMessage = L"Not enough memory to complete the transcription job.";
		else dialog_.transcribeArgs.errorMessage = L"An unexpected error interrupted the transcription job.";
	}
};


class TranscribeDlg::LegacyCrispAsrAdapter final : public WhisperDesktop::ILegacyEngineJobServices
{
	TranscribeDlg& dialog_;
	CComPtr<Whisper::iAudioReader>& reader_;
	CAtlFile& outputFile_;
	eOutputFormat format_;
	WhisperDesktop::VulkanJobServices& jobServices_;
	std::uint64_t jobId_;

public:
	LegacyCrispAsrAdapter(
		TranscribeDlg& dialog,
		CComPtr<Whisper::iAudioReader>& reader,
		CAtlFile& outputFile,
		eOutputFormat format,
		WhisperDesktop::VulkanJobServices& jobServices,
		std::uint64_t jobId ) noexcept
		: dialog_( dialog ), reader_( reader ), outputFile_( outputFile ),
		  format_( format ), jobServices_( jobServices ), jobId_( jobId )
	{
	}

	std::int32_t runCrispAsr( const WhisperDesktop::EngineInvocation& invocation ) override
	{
		if( invocation.jobId != jobId_ ||
			invocation.plan.selected != WhisperDesktop::EngineKind::CrispAsr )
			return E_UNEXPECTED;
		return static_cast<std::int32_t>(
			dialog_.transcribeCrispAsr( reader_, outputFile_, format_, jobServices_ ) );
	}

	std::size_t outputUnits() const noexcept override { return dialog_.transcribeArgs.outputUnits; }
};


class TranscribeDlg::TranscriptionJobObserverAdapter final : public WhisperDesktop::ITranscriptionJobObserver
{
	TranscribeDlg& dialog_;
	bool hasOutput_;
	WhisperDesktop::TranscriptionJobComposition& composition_;

public:
	TranscriptionJobObserverAdapter(
		TranscribeDlg& dialog,
		bool hasOutput,
		WhisperDesktop::TranscriptionJobComposition& composition )
		: dialog_( dialog ), hasOutput_( hasOutput ), composition_( composition )
	{
	}

	void onFinalPathSnapshot( const std::wstring& finalPath ) override
	{
		dialog_.transcribeArgs.pathFinalOutput = CString( finalPath.c_str() );
	}

	void onStagingPath( const std::wstring& stagingPath ) override
	{
		dialog_.transcribeArgs.pathOutput = CString( stagingPath.c_str() );
		composition_.jobServices().setAuditOutputPath( stagingPath );
	}

	void onBeginOutputFailed( std::int32_t ) override
	{
		dialog_.transcribeArgs.errorMessage = L"Could not create a unique temporary output file.";
	}

	void onPublishOutputFailed( std::int32_t ) override
	{
		dialog_.transcribeArgs.errorMessage = L"Transcription finished, but the completed output could not be published.";
	}

	void onAuditWarning( std::int32_t ) override
	{
		if( !dialog_.transcribeArgs.vadNote.IsEmpty() )
			dialog_.transcribeArgs.vadNote += L"\n";
		dialog_.transcribeArgs.vadNote += L"Warning: the transcript was saved, but its audio-verification report could not be published.";
	}

	void onCommitBoundary() override
	{
		if( dialog_.activeExecutionContext )
			dialog_.activeExecutionContext->beginCommit();
		composition_.clearTranscriptFile();
		auto expected = eVisualState::Running;
		dialog_.transcribeArgs.visualState.compare_exchange_strong(
			expected, eVisualState::Committing, std::memory_order_acq_rel, std::memory_order_acquire );
		dialog_.PostMessage( WM_CALLBACK_STAGE, transcribeStageCommitting, (LPARAM)dialog_.transcribeArgs.jobId );
	}

	void onResourcesReleased( bool transcriptPublished, const std::wstring& finalPath ) override
	{
		if( hasOutput_ )
			dialog_.transcribeArgs.pathOutput = CString( finalPath.c_str() );
		composition_.releaseResources( transcriptPublished );
	}

	void onEvent( const WhisperDesktop::JobEvent& event ) override
	{
		if( event.kind == WhisperDesktop::JobEventKind::Diagnostic &&
			dialog_.transcribeArgs.errorMessage.IsEmpty() &&
			event.message == "transcription produced no output cues" )
			dialog_.transcribeArgs.errorMessage = L"No transcript cues were produced. No output file was published, and any existing transcript was preserved.";
	}
};


void __stdcall TranscribeDlg::poolCallback() noexcept
{
	const bool hasOutput = transcribeArgs.format != eOutputFormat::None;
	CString finalPath;
	try
	{
		finalPath = transcribeArgs.pathOutput;
		transcribeArgs.outputUnits = 0;
		transcribeArgs.startTime = GetTickCount64();
		clearLastError();
		transcribeArgs.errorMessage = L"";
		transcribeArgs.mediaDuration = 0;
		transcribeArgs.vadNote = L"";
		transcribeArgs.vulkanUsed = false;
			transcribeArgs.cudaUsed = false;
		transcribeArgs.crispAsrUsed = false;
		transcribeArgs.vulkanSkipReason = L"";
		transcribeArgs.plannedEngine = L"";
		transcribeArgs.progressTicks = 0;
		transcribeArgs.resultFlags = static_cast<Whisper::eResultFlags>( 0 );
		if( !activeExecutionContext )
		{
			transcribeArgs.errorMessage = L"The transcription job has no active execution context.";
			PostMessage( WM_CALLBACK_STATUS, (WPARAM)E_UNEXPECTED, (LPARAM)transcribeArgs.jobId );
			return;
		}
		const auto configuration = activeExecutionContext->configuration();
		reviewSnapshot.reset();
		WhisperDesktop::AppStateVulkanModelSessionFactory modelSessionFactory( appState );
		EngineJobUiObserverAdapter engineObserver( *this );
		WhisperDesktop::TranscriptionJobComposition::LegacyServicesFactory legacyServicesFactory =
			[this, configuration](
				WhisperDesktop::VulkanJobServices& jobServices,
				WhisperDesktop::EngineJobExecutionHost::Prepared& prepared, CAtlFile& outputFile )
			-> std::unique_ptr<WhisperDesktop::ILegacyEngineJobServices>
		{
			if( configuration.engineChoice != WhisperDesktop::EngineChoice::CrispAsr && !configuration.useCrispAsr )
				return nullptr;
			const eOutputFormat format = static_cast<eOutputFormat>( configuration.outputFormat );
			return std::unique_ptr<WhisperDesktop::ILegacyEngineJobServices>(
				new LegacyCrispAsrAdapter( *this, prepared.reader, outputFile, format, jobServices, configuration.jobId ) );
		};

		WhisperDesktop::TranscriptionJobComposition composition(
			modelSessionFactory, *activeExecutionContext, engineObserver, engineObserver,
			appState.mediaFoundation, std::move( legacyServicesFactory ) );
		auto& jobServices = composition.jobServices();
		reviewSnapshot = composition.reviewSnapshot();

		TranscriptionJobObserverAdapter observer( *this, hasOutput, composition );
		const std::wstring finalPathSnapshot( (LPCWSTR)finalPath, static_cast<std::size_t>( finalPath.GetLength() ) );
		WhisperDesktop::TranscriptionJobHost host(
			jobCoordinator, transcribeArgs.jobId, jobServices.cancellationToken(),
			hasOutput, transcribeArgs.replaceOutput, finalPathSnapshot, composition.services(), observer );
		const WhisperDesktop::RunnerResult run = host.run();

		HRESULT result = static_cast<HRESULT>( run.code );
		if( run.status == WhisperDesktop::RunnerStatus::Stopped ) result = S_OK;
		else if( run.status == WhisperDesktop::RunnerStatus::Failed && SUCCEEDED( result ) ) result = E_FAIL;
		if( FAILED( result ) && transcribeArgs.errorMessage.IsEmpty() )
			transcribeArgs.errorMessage = L"The transcription job could not be completed.";
		// Output and execution services are destroyed before the model/job context and before UI completion.
		PostMessage( WM_CALLBACK_STATUS, (WPARAM)result, (LPARAM)transcribeArgs.jobId );
	}
	catch( ... )
	{
		jobCoordinator.finishJob( transcribeArgs.jobId, WhisperDesktop::JobState::Failed );
		if( hasOutput )
		{
			transcribeArgs.pathFinalOutput = finalPath;
			transcribeArgs.pathOutput = finalPath;
		}
		transcribeArgs.errorMessage = L"An unexpected error interrupted the transcription job.";
		PostMessage( WM_CALLBACK_STATUS, (WPARAM)E_FAIL, (LPARAM)transcribeArgs.jobId );
	}
}

void TranscribeDlg::postJobStage( WPARAM stage ) noexcept
{
	const std::uint64_t id = transcribeArgs.jobId;
	if( stage == transcribeStageVerifyingAudio )
		jobCoordinator.transition( id, WhisperDesktop::JobState::Verifying );
	else if( stage != transcribeStageCommitting )
		jobCoordinator.transition( id, WhisperDesktop::JobState::Running );
	PostMessage( WM_CALLBACK_STAGE, stage, (LPARAM)id );
}

static void printTime( CString& rdi, int64_t ticks )
{
	const Whisper::sTimeSpan ts{ (uint64_t)ticks };
	const Whisper::sTimeSpanFields fields = ts;

	if( fields.days != 0 )
	{
		rdi.AppendFormat( L"%i days, %i hours", fields.days, (int)fields.hours );
		return;
	}
	if( ( fields.hours | fields.minutes ) != 0 )
	{
		rdi.AppendFormat( L"%02d:%02d:%02d", (int)fields.hours, (int)fields.minutes, (int)fields.seconds );
		return;
	}
	rdi.AppendFormat( L"%.3f seconds", (double)ticks / 1E7 );
}

LRESULT TranscribeDlg::onCallbackStatus( UINT, WPARAM wParam, LPARAM jobId, BOOL& bHandled )
{
	if( jobId != 0 && static_cast<std::uint64_t>( jobId ) != transcribeArgs.jobId )
		return 0;
	// WM_CALLBACK_STATUS is posted by the worker just before its callback returns.
	// Wait here so closing the dialog cannot destroy ThreadPoolWork while it is active.
	if( closePromptActive )
	{
		deferredCallbackStatus = true;
		deferredCallbackResult = wParam;
		return 0;
	}
	work.wait();
	// The worker has returned; release the context before its borrowed WTL event sink.
	activeExecutionContext.reset();
	engineJobUiEventAdapter.reset();
	setPending( false );
	const HRESULT hr = (HRESULT)wParam;
	const bool prematurely = ( transcribeArgs.visualState.load( std::memory_order_relaxed ) == eVisualState::Stopping );
	const bool wasFromQueue = activeQueueItemId != 0;
	if( activeQueueItemId != 0 )
	{
		const auto terminal = FAILED( hr ) ? WhisperDesktop::QueueItemState::Failed :
			( prematurely ? WhisperDesktop::QueueItemState::Stopped : WhisperDesktop::QueueItemState::Completed );
		jobQueue.finish( activeQueueItemId, terminal, terminal == WhisperDesktop::QueueItemState::Completed ? L"Completed" :
			( terminal == WhisperDesktop::QueueItemState::Stopped ? L"Stopped" : L"Failed" ) );
		activeQueueItemId = 0;
		refreshQueueList();
		if( !closeWhenDone && jobQueue.pendingCount() != 0 ) PostMessage( WM_QUEUE_ADVANCE, 0, 0 );
		else if( jobQueue.pendingCount() == 0 ) restoreQueueSettings();
	}
	const bool hasAudioReview = reviewSnapshot && !reviewSnapshot->items().empty();
	reviewAudioButton.EnableWindow( hasAudioReview );
	reviewAudioButton.ShowWindow( hasAudioReview ? SW_SHOW : SW_HIDE );
	updateEngineSelectionControls();
	transcribeButton.SetWindowText( L"&Transcribe" );
	transcribeButton.EnableWindow( TRUE );
	const bool noSpeech = transcribeArgs.noSpeechDetected.load( std::memory_order_relaxed );
	transcribeArgs.visualState.store( eVisualState::Idle, std::memory_order_relaxed );
	refreshQueueList();

	if( closeWhenDone )
	{
		closeWhenDone = false;
		jobQueue.cancelPending();
		restoreQueueSettings();
		EndDialog( IDCANCEL );
		return 0;
	}

	if( FAILED( hr ) )
	{
		CString failureSummary = L"Transcription failed.";
		if( !transcribeArgs.errorMessage.IsEmpty() )
		{
			failureSummary += L"\n";
			failureSummary += transcribeArgs.errorMessage;
		}
		resultSummary.SetWindowText( failureSummary );
		openResultButton.ShowWindow( SW_HIDE );
		openResultButton.EnableWindow( FALSE );
		LPCTSTR failMessage = L"Transcribe failed";

		// A queued job must not park the queue behind a modal error dialog: the summary
		// above already reports the failure, the queue list keeps the reason, and the
		// posted WM_QUEUE_ADVANCE can run immediately (audit F14). Manual runs keep the dialog.
		if( !wasFromQueue )
		{
			if( transcribeArgs.errorMessage.GetLength() > 0 )
			{
				CString tmp = failMessage;
				tmp += L"\n";
				tmp += transcribeArgs.errorMessage;
				transcribeError( tmp, hr );
			}
			else
			transcribeError( failMessage, hr );
		}

		// The Vulkan engine releases the model while it runs. When it can't be loaded again, the model screen can
		if( nullptr == appState.model && transcribeArgs.builtinModelLoadedAtStart &&
			!transcribeArgs.useCrispAsr && !wasFromQueue )
			EndDialog( IDC_BACK );
		return 0;
	}

	if( noSpeech && !prematurely )
	{
		CString message = L"No speech was detected in the audio.";
		message += L"\nNo transcript was published; any existing transcript was preserved.";
		if( !transcribeArgs.vadNote.IsEmpty() )
		{
			message += L"\n";
			message += transcribeArgs.vadNote;
		}
		resultSummary.SetWindowText( message );
		openResultButton.ShowWindow( SW_HIDE );
		openResultButton.EnableWindow( FALSE );
		return 0;
	}

	if( prematurely )
	{
		CString message = L"Transcription was stopped.";
		message += L"\nNo output was published; any existing transcript was preserved.";
		if( !transcribeArgs.vadNote.IsEmpty() )
		{
			message += L"\n";
			message += transcribeArgs.vadNote;
		}
		resultSummary.SetWindowText( message );
		openResultButton.ShowWindow( SW_HIDE );
		openResultButton.EnableWindow( FALSE );
		return 0;
	}

	const int64_t elapsed = ( GetTickCount64() - transcribeArgs.startTime ) * 10'000;
	const int64_t media = transcribeArgs.mediaDuration;
	CString message = L"Transcribed the audio";
	message += L"\nMedia duration: ";
	printTime( message, media );
	message += L"\nProcessing time: ";
	printTime( message, elapsed );
	message += L"\nRelative processing speed: ";
	double mul = (double)media / (double)elapsed;
	message.AppendFormat( L"%g", mul );
	// Report the engine actually selected by the planner; this distinguishes both Vulkan CLIs.
	if( transcribeArgs.crispAsrUsed )
		message += L"\n\nEngine: CrispASR";
	else if( !transcribeArgs.plannedEngine.IsEmpty() )
	{
		message += L"\n\nEngine: ";
		message += transcribeArgs.plannedEngine;
			if( !transcribeArgs.vulkanUsed && !transcribeArgs.cudaUsed && !transcribeArgs.vulkanSkipReason.IsEmpty() )
		{
				message += ( transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::WhisperCppCuda ||
					transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::TranscribeCppCuda )
					? L"\nCUDA unavailable: " : L"\nVulkan fallback: ";
			message += transcribeArgs.vulkanSkipReason;
		}
	}
		else if( transcribeArgs.cudaUsed )
			message += L"\n\nEngine: CUDA";
		else if( transcribeArgs.vulkanUsed )
		message += L"\n\nEngine: Vulkan";
	else
		message += L"\n\nEngine: built-in WhisperDesktop";
	if( transcribeArgs.format != eOutputFormat::None && !transcribeArgs.pathOutput.IsEmpty() )
	{
		message += L"\nOutput: ";
		message += transcribeArgs.pathOutput;
	}
	if( !transcribeArgs.vadNote.IsEmpty() )
	{
		message += L"\n\n";
		message += transcribeArgs.vadNote;
	}

	resultSummary.SetWindowText( message );
	const bool hasPublishedOutput = transcribeArgs.format != eOutputFormat::None &&
		!transcribeArgs.pathOutput.IsEmpty() && PathFileExists( transcribeArgs.pathOutput );
	if( hasPublishedOutput )
	{
		openResultButton.EnableWindow( TRUE );
		openResultButton.ShowWindow( SW_SHOW );
	}
	else
	{
		openResultButton.EnableWindow( FALSE );
		openResultButton.ShowWindow( SW_HIDE );
	}
	// Back-to-back flow: straight from transcription into post-edit. Queue
	// jobs stay hands-free, and a dialog the user asked to close with when
	// done is never interrupted by the editor.
	if( hasPublishedOutput && !wasFromQueue && !closeWhenDone && isChecked( autoOpenEditor ) )
	{
		CString mediaPath;
		sourceMediaPath.GetWindowText( mediaPath );
		openPostEditor( transcribeArgs.pathOutput, mediaPath );
	}
	return 0;
}

LRESULT TranscribeDlg::onCallbackStage( UINT, WPARAM stage, LPARAM jobId, BOOL& )
{
	if( static_cast<std::uint64_t>( jobId ) != transcribeArgs.jobId )
		return 0;
	LPCTSTR text = L"Working...";
	CString dynamicText;
	switch( stage )
	{
	case transcribeStageStarting: text = L"Starting transcription..."; break;
	case transcribeStagePreparingAudio: text = L"Preparing audio for Vulkan..."; break;
	case transcribeStageLoadingVulkan: text = L"Loading the Vulkan model onto the GPU..."; break;
	case transcribeStageVulkanRunning: text = L"Transcribing with Vulkan..."; break;
	case transcribeStageLoadingCuda: text = L"Loading the CUDA backend onto the GPU..."; break;
	case transcribeStageCudaRunning: text = L"Transcribing with CUDA..."; break;
	case transcribeStageRestoringModel: text = L"Finishing transcription and restoring the built-in model..."; break;
	case transcribeStageReleasingModelForCrispAsr: text = L"Freeing Whisper model memory for CrispASR..."; break;
	case transcribeStageBuiltin: text = L"Transcribing with the built-in Whisper engine..."; break;
	case transcribeStageLoadingCrispAsr: text = L"Preparing audio for CrispASR..."; break;
	case transcribeStageRunningCrispAsr: text = L"Transcribing with CrispASR..."; break;
	case transcribeStageVerifyingAudio: text = L"Checking suspicious subtitles against the audio..."; break;
	case transcribeStageEnginePlanned:
		dynamicText.Format( L"Selected engine: %s", (LPCTSTR)transcribeArgs.plannedEngine );
		if( !transcribeArgs.vulkanSkipReason.IsEmpty() )
		{
			dynamicText += L"\nReason: ";
			dynamicText += transcribeArgs.vulkanSkipReason;
		}
		text = dynamicText;
		break;
	case transcribeStageCommitting:
		text = L"Saving the completed transcript...";
		transcribeButton.SetWindowText( L"Saving..." );
		transcribeButton.EnableWindow( FALSE );
		break;
	}
	::SetWindowText( GetDlgItem( IDC_PENDING_TEXT ), text );
	if( stage == transcribeStageLoadingVulkan || stage == transcribeStageLoadingCuda )
		progressBar.PostMessage( PBM_SETPOS, progressMaxInteger / 10, 0 );
	return 0;
}

void TranscribeDlg::getThreadError()
{
	getLastError( transcribeArgs.errorMessage );
}

#define CHECK_EX( hr ) do { const HRESULT __hr = ( hr ); if( FAILED( __hr ) ) { getThreadError(); return __hr; } } while( 0 )

namespace
{
	// WTL bridge: keep the shared path conversion utility independent of CString.
	bool toShortAnsiPath( const CString& path, std::wstring& result )
	{
		return WhisperDesktop::WindowsShortPath::toShortAnsiPath(
			std::wstring( (LPCWSTR)path, static_cast<std::size_t>( path.GetLength() ) ), result );
	}

	bool toShortAnsiPath( const std::wstring& path, std::wstring& result )
	{
		return WhisperDesktop::WindowsShortPath::toShortAnsiPath( path, result );
	}

	// A folder for the files of one run, deleted with all of them
	struct TempFolder
	{
		CString path;
		bool create()
		{
			wchar_t temp[ MAX_PATH + 1 ];
			const DWORD len = GetTempPathW( (DWORD)std::size( temp ), temp );
			if( len == 0 || len > MAX_PATH )
				return false;
			path.Format( L"%sWhisperDesktop-vulkan-%u-%llu\\", temp, GetCurrentProcessId(), GetTickCount64() );
			if( CreateDirectoryW( path, nullptr ) )
				return true;
			path = L"";
			return false;
		}
		~TempFolder()
		{
			if( path.IsEmpty() )
				return;
			const std::wstring directory( (LPCWSTR)path, (size_t)path.GetLength() );
			WIN32_FIND_DATAW entry{};
			const std::wstring pattern = directory + L"*";
			HANDLE search = FindFirstFileW( pattern.c_str(), &entry );
			if( search != INVALID_HANDLE_VALUE )
			{
				do
				{
					if( wcscmp( entry.cFileName, L"." ) == 0 || wcscmp( entry.cFileName, L".." ) == 0 )
						continue;
					const std::wstring child = directory + entry.cFileName;
					if( ( entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0 )
						RemoveDirectoryW( child.c_str() );
					else
						DeleteFileW( child.c_str() );
				} while( FindNextFileW( search, &entry ) );
				FindClose( search );
			}
			RemoveDirectoryW( directory.c_str() );
		}
	};

	template<class OnProgress>
	HRESULT writeWavFromReader( const std::wstring& path, Whisper::iAudioReader* audioReader,
		const WhisperDesktop::CancellationToken& cancellation, int64_t durationTicks, OnProgress&& onProgress )
	{
		if( audioReader == nullptr )
			return E_POINTER;
		CComPtr<IMFSourceReader> sourceReader;
		const HRESULT readerHr = audioReader->getReader( &sourceReader );
		if( FAILED( readerHr ) )
			return readerHr;
		return WhisperDesktop::VulkanAudioInput::Host::writeWavFromSourceReader(
			path, sourceReader, cancellation, durationTicks,
			std::function<void( double )>( onProgress ) );
	}

	template<class OnProgress>
	HRESULT writeWavFromReader( const CString& path, Whisper::iAudioReader* audioReader,
		const WhisperDesktop::CancellationToken& cancellation, int64_t durationTicks, OnProgress&& onProgress )
	{
		return writeWavFromReader(
			std::wstring( (LPCWSTR)path, static_cast<std::size_t>( path.GetLength() ) ),
			audioReader, cancellation, durationTicks, onProgress );
	}

}

namespace
{
	static HRESULT writeCrispUtf8File( const CString& path, const CString& text )
	{
		const int length = text.GetLength();
		const int bytesNeeded = length ? WideCharToMultiByte(CP_UTF8,0,text,length,nullptr,0,nullptr,nullptr) : 0;
		if( length && bytesNeeded <= 0 ) return HRESULT_FROM_WIN32(GetLastError());
		std::vector<char> bytes((size_t)bytesNeeded);
		if( bytesNeeded && WideCharToMultiByte(CP_UTF8,0,text,length,bytes.data(),bytesNeeded,nullptr,nullptr)!=bytesNeeded )
			return HRESULT_FROM_WIN32(GetLastError());
		CAtlFile file;
		CHECK(file.Create(path,GENERIC_WRITE,0,CREATE_ALWAYS));
		return bytes.empty()?S_OK:file.Write(bytes.data(),(DWORD)bytes.size());
	}
	static HRESULT copyCrispOutput( const CString& path, CAtlFile& destination )
	{
		CAtlFile source;
		CHECK(source.Create(path,GENERIC_READ,FILE_SHARE_READ,OPEN_EXISTING));
		ULONGLONG remaining=0;
		CHECK(source.GetSize(remaining));
		if(!remaining) return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
		std::vector<uint8_t> buffer(1u<<20);
		while(remaining)
		{
			DWORD requested=(DWORD)std::min<ULONGLONG>(remaining,buffer.size()), read=0;
			CHECK(source.Read(buffer.data(),requested,read));
			if(!read) return HRESULT_FROM_WIN32(ERROR_HANDLE_EOF);
			CHECK(destination.Write(buffer.data(),read));
			remaining-=read;
		}
		return S_OK;
	}
}

HRESULT TranscribeDlg::transcribeCrispAsr( CComPtr<Whisper::iAudioReader>& audioReader, CAtlFile& outputFile, eOutputFormat format, WhisperDesktop::VulkanJobServices& jobServices )
{
	CString exe;
	if(!findCrispAsrEngine(exe))
	{
		transcribeArgs.errorMessage=L"CrispASR executable not found. Keep the CrispASR folder next to WhisperDesktop.exe.";
		return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
	}
	int64_t duration=0;
	CHECK(audioReader->getDuration(duration));
	transcribeArgs.mediaDuration=duration;
	TempFolder folder;
	if(!folder.create())
	{
		transcribeArgs.errorMessage=L"Could not create a temporary folder for CrispASR.";
		return HRESULT_FROM_WIN32(GetLastError());
	}
	CString wav=folder.path+L"input.wav";
	postJobStage( transcribeStageLoadingCrispAsr );
	HRESULT wavHr=writeWavFromReader(wav,audioReader,jobServices.cancellationToken(),duration,
		[this](double p){progressCallback(0.12*p);});
	if(jobServices.cancellationRequested()||wavHr==HRESULT_FROM_WIN32(ERROR_CANCELLED))
	{
		transcribeArgs.crispAsrUsed=true;
		return S_OK;
	}
	if(FAILED(wavHr))
	{
		transcribeArgs.errorMessage=L"Could not prepare the audio file for CrispASR.";
		return wavHr;
	}

	auto loadTextSetting = [&]( const wchar_t* key )
	{
		const CString value = appState.stringLoad( key );
		return std::wstring( (LPCWSTR)value, static_cast<std::size_t>( value.GetLength() ) );
	};
	WhisperDesktop::CrispAsrCommand::StoredSettings storedSettings;
	storedSettings.model = loadTextSetting( L"crispAsrModel" );
	storedSettings.backend = loadTextSetting( L"crispAsrBackend" );
	storedSettings.language = loadTextSetting( L"crispAsrLanguage" );
	storedSettings.threads = loadTextSetting( L"crispAsrThreads" );
	storedSettings.quantization = loadTextSetting( L"crispAsrQuant" );
	storedSettings.gpuBackend = loadTextSetting( L"crispAsrGpu" );
	storedSettings.device = loadTextSetting( L"crispAsrDevice" );
	storedSettings.aligner = loadTextSetting( L"crispAsrAligner" );
	storedSettings.chunkSeconds = loadTextSetting( L"crispAsrChunkSeconds" );
	storedSettings.beamSize = loadTextSetting( L"crispAsrBeamSize" );
	storedSettings.temperature = loadTextSetting( L"crispAsrTemperature" );
	storedSettings.vadModel = loadTextSetting( L"crispAsrVadModel" );
	storedSettings.hotwords = loadTextSetting( L"crispAsrHotwords" );
	storedSettings.extraFlags = loadTextSetting( L"crispAsrExtraFlags" );
	storedSettings.autoDownload = appState.dwordLoad( L"crispAsrAutoDownload", 0u ) != 0;
	storedSettings.useVad = appState.dwordLoad( L"crispAsrVad", 0u ) != 0;
	storedSettings.splitPunct = appState.dwordLoad( L"crispAsrSplitPunct", 1u ) != 0;
	storedSettings.warmup = appState.dwordLoad( L"crispAsrWarmup", 0u ) != 0;
	storedSettings.forceAligner = appState.dwordLoad( L"crispAsrForceAligner", 0u ) != 0;
	storedSettings.noFallback = appState.dwordLoad( L"crispAsrNoFallback", 0u ) != 0;
	storedSettings.flashAttention = appState.dwordLoad( L"crispAsrFlashAttention", 0u ) != 0;
	storedSettings.strictPipeline = appState.dwordLoad( L"crispAsrStrictPipeline", 0u ) != 0;
	storedSettings.verbose = appState.dwordLoad( L"crispAsrVerbose", 0u ) != 0;
	storedSettings.noGpu = appState.dwordLoad( L"crispAsrNoGpu", 0u ) != 0;

	auto resolvedSettings = WhisperDesktop::CrispAsrCommand::resolveSettings( storedSettings );
	if( resolvedSettings.error == WhisperDesktop::CrispAsrCommand::SettingsError::AutomaticModelDownloadDisabled )
	{
		transcribeArgs.errorMessage = L"Model is set to auto, but model downloads are disabled.";
		return E_INVALIDARG;
	}
	CString model( resolvedSettings.options.model.c_str() );
	CString vadModel( resolvedSettings.vadModelPath.c_str() );
	CString aligner( resolvedSettings.alignerPath.c_str() );
	std::wstring modelArg = resolvedSettings.options.model;
	std::wstring vadArg;
	std::wstring alignerArg;
	if(PathFileExists(model)&&!toShortAnsiPath(model,modelArg))
	{
		transcribeArgs.errorMessage=L"Model path needs an ASCII short path for CrispASR.";
		return HRESULT_FROM_WIN32(ERROR_INVALID_NAME);
	}
	if(!vadModel.IsEmpty())
	{
		if(PathFileExists(vadModel))
		{
			if(!toShortAnsiPath(vadModel,vadArg))
			{
				transcribeArgs.errorMessage=L"VAD model path needs an ASCII short path.";
				return HRESULT_FROM_WIN32(ERROR_INVALID_NAME);
			}
		}
		else vadArg.assign((LPCWSTR)vadModel,(size_t)vadModel.GetLength());
	}
	if(!aligner.IsEmpty())
	{
		if(PathFileExists(aligner))
		{
			if(!toShortAnsiPath(aligner,alignerArg))
			{
				transcribeArgs.errorMessage=L"Aligner path needs an ASCII short path.";
				return HRESULT_FROM_WIN32(ERROR_INVALID_NAME);
			}
		}
		else alignerArg.assign((LPCWSTR)aligner,(size_t)aligner.GetLength());
	}

	WhisperDesktop::CrispAsrCommand::Options commandOptions = std::move( resolvedSettings.options );
	commandOptions.executable = std::wstring( (LPCWSTR)exe, static_cast<std::size_t>( exe.GetLength() ) );
	commandOptions.model = modelArg;
	commandOptions.vadModel = vadArg;
	commandOptions.aligner = alignerArg;
	if( !resolvedSettings.hotwordsText.empty() )
	{
		HRESULT hr = writeCrispUtf8File( folder.path + L"hotwords.txt", CString( resolvedSettings.hotwordsText.c_str() ) );
		if( FAILED( hr ) ) { transcribeArgs.errorMessage = L"Could not write UTF-8 hotwords file."; return hr; }
		commandOptions.hotwordsFile = L"hotwords.txt";
	}
	switch( format )
	{
	case eOutputFormat::SubRip: commandOptions.outputFormat = WhisperDesktop::CrispAsrCommand::OutputFormat::SubRip; break;
	case eOutputFormat::WebVTT: commandOptions.outputFormat = WhisperDesktop::CrispAsrCommand::OutputFormat::WebVTT; break;
	case eOutputFormat::SubRipWords: commandOptions.outputFormat = WhisperDesktop::CrispAsrCommand::OutputFormat::SubRipWords; break;
	case eOutputFormat::TextTimestamps: commandOptions.outputFormat = WhisperDesktop::CrispAsrCommand::OutputFormat::TextTimestamps; break;
	default: commandOptions.outputFormat = WhisperDesktop::CrispAsrCommand::OutputFormat::Text; break;
	}
	std::wstring command=WhisperDesktop::CrispAsrCommand::buildCommandLine(commandOptions);

	transcribeArgs.crispAsrUsed = true;
	const wchar_t* outputExtension = WhisperDesktop::CrispAsrCommand::outputExtension( commandOptions.outputFormat );
	const CString generatedOutputPath = folder.path + L"out" + outputExtension;

	WhisperDesktop::CrispAsrProcess::Request processRequest;
	processRequest.commandLine = std::move( command );
	processRequest.workingDirectory.assign( (LPCWSTR)folder.path,
		static_cast<std::size_t>( folder.path.GetLength() ) );
	processRequest.outputPath.assign( (LPCWSTR)generatedOutputPath,
		static_cast<std::size_t>( generatedOutputPath.GetLength() ) );
	processRequest.restoreWhisperModel = appState.model != nullptr;

	WhisperDesktop::CrispAsrProcess::Services processServices;
	processServices.releaseWhisperModel = [&]() -> std::int32_t
	{
		appState.model = nullptr;
		return static_cast<std::int32_t>( S_OK );
	};
	processServices.restoreWhisperModel = [&]() -> std::int32_t
	{
		const HRESULT hr = appState.reloadModel();
		if( FAILED( hr ) )
			getThreadError();
		return static_cast<std::int32_t>( hr );
	};
	processServices.runProcess = [&](
		const std::wstring& processCommand,
		const std::wstring& workingDirectory,
		const WhisperDesktop::CancellationToken& cancellation,
		std::uint32_t& exitCode,
		const WhisperDesktop::CrispAsrProcess::ProcessLineHandler& onLine ) -> std::int32_t
	{
		const std::atomic<bool>* cancelFlag = cancellation.nativeFlag();
		if( cancelFlag == nullptr )
			return static_cast<std::int32_t>( E_POINTER );
		DWORD nativeExitCode = 0;
		const HRESULT hr = WhisperDesktop::ExternalProcess::runHiddenProcess(
			processCommand, workingDirectory.c_str(), *cancelFlag, nativeExitCode, onLine );
		exitCode = static_cast<std::uint32_t>( nativeExitCode );
		return static_cast<std::int32_t>( hr );
	};
	processServices.onStage = [&]( WhisperDesktop::CrispAsrProcess::Stage stage )
	{
		switch( stage )
		{
		case WhisperDesktop::CrispAsrProcess::Stage::ReleasingModel:
			postJobStage( transcribeStageReleasingModelForCrispAsr );
			break;
		case WhisperDesktop::CrispAsrProcess::Stage::RunningProcess:
			postJobStage( transcribeStageRunningCrispAsr );
			break;
		case WhisperDesktop::CrispAsrProcess::Stage::RestoringModel:
			postJobStage( transcribeStageRestoringModel );
			break;
		}
	};
	processServices.onProgress = [&]( double fraction ) { progressCallback( fraction ); };

	const WhisperDesktop::CrispAsrProcess::Result processResult =
		WhisperDesktop::CrispAsrProcess::run(
			processRequest,
			jobServices.cancellationToken(),
			processServices );

	switch( processResult.failure )
	{
	case WhisperDesktop::CrispAsrProcess::Failure::Cancelled:
		return S_OK;
	case WhisperDesktop::CrispAsrProcess::Failure::ModelReleaseFailed:
		transcribeArgs.errorMessage = L"Could not release the built-in Whisper model for CrispASR.";
		return static_cast<HRESULT>( processResult.nativeCode );
	case WhisperDesktop::CrispAsrProcess::Failure::ModelRestoreFailed:
		return static_cast<HRESULT>( processResult.nativeCode );
	case WhisperDesktop::CrispAsrProcess::Failure::ProcessLaunchFailed:
		transcribeArgs.errorMessage = L"CrispASR could not be started or stopped cleanly.";
		return static_cast<HRESULT>( processResult.nativeCode );
	case WhisperDesktop::CrispAsrProcess::Failure::ProcessExitedNonZero:
		if( processResult.diagnostic.empty() )
			transcribeArgs.errorMessage = L"CrispASR returned a non-zero exit code.";
		else
			transcribeArgs.errorMessage = CString( CA2W( processResult.diagnostic.c_str(), CP_UTF8 ) );
		return HRESULT_FROM_WIN32( ERROR_GEN_FAILURE );
	case WhisperDesktop::CrispAsrProcess::Failure::ProcessRunnerUnavailable:
		transcribeArgs.errorMessage = L"CrispASR process runner is unavailable.";
		return E_UNEXPECTED;
	case WhisperDesktop::CrispAsrProcess::Failure::ProcessRunnerException:
		transcribeArgs.errorMessage = L"CrispASR process execution failed unexpectedly.";
		return E_FAIL;
	case WhisperDesktop::CrispAsrProcess::Failure::None:
		break;
	}
	if( processResult.status != WhisperDesktop::EngineRunStatus::Completed )
		return E_FAIL;

	if( format != eOutputFormat::None )
	{
		const CString crispOutputPath( processResult.outputPath.c_str() );
		const HRESULT copyHr = copyCrispOutput( crispOutputPath, outputFile );
		if( FAILED( copyHr ) )
		{
			transcribeArgs.errorMessage = L"CrispASR completed but did not create the requested output file.";
			return copyHr;
		}
		ULONGLONG outputBytes = 0;
		CHECK( outputFile.GetSize( outputBytes ) );
		transcribeArgs.outputUnits = outputBytes > 0 ? 1u : 0u;
	}
	return S_OK;
}

#undef CHECK_EX

inline HRESULT TranscribeDlg::progressCallback( double p ) noexcept
{
	constexpr double mul = progressMaxInteger;
	int pos = lround( mul * p );
	progressBar.PostMessage( PBM_SETPOS, pos, 0 );
	return S_OK;
}namespace
{
	HRESULT write( CAtlFile& file, const CStringA& line )
	{
		if( line.GetLength() > 0 )
			CHECK( file.Write( cstr( line ), (DWORD)line.GetLength() ) );
		return S_OK;
	}

	const char* skipBlank( const char* rsi )
	{
		while( true )
		{
			const char c = *rsi;
			if( c == ' ' || c == '\t' )
			{
				rsi++;
				continue;
			}
			return rsi;
		}
	}
}

using Whisper::sSegment;



inline HRESULT TranscribeDlg::newSegmentCallback( Whisper::iContext* ctx, uint32_t n_new )
{
	using namespace Whisper;
	CComPtr<iTranscribeResult> result;
	CHECK( ctx->getResults( transcribeArgs.resultFlags, &result ) );
	if( transcribeArgs.progressTicks > 0 )
	{
		sTranscribeLength len{};
		if( SUCCEEDED( result->getSize( len ) ) && len.countSegments > 0 )
		{
			const double p = (double)result->getSegments()[ len.countSegments - 1 ].time.end.ticks / (double)transcribeArgs.progressTicks;
			progressCallback( std::min( 1.0, p ) );
		}
	}
	return logNewSegments( result, n_new );
}




void TranscribeDlg::onWmClose()
{
	if( transcribeArgs.visualState.load( std::memory_order_acquire ) == eVisualState::Idle )
	{
		jobQueue.cancelPending();
		EndDialog( IDCANCEL );
		return;
	}

	// A status message may be dispatched by the modal close-confirmation dialog. Defer it
	// until the user has chosen whether this close request should be honored.
	closePromptActive = true;
	const int res = this->MessageBox(
		L"A transcription job is still active. Stop it when possible, then close after the worker finishes and temporary files are cleaned up?",
		L"Close WhisperDesktop", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2 );
	closePromptActive = false;

	if( res == IDYES )
	{
		jobQueue.cancelPending();
		refreshQueueList();
		closeWhenDone = true;
		if( transcribeArgs.visualState.load( std::memory_order_acquire ) == eVisualState::Running )
			onTranscribe();
	}

	if( deferredCallbackStatus )
	{
		const WPARAM result = deferredCallbackResult;
		deferredCallbackStatus = false;
		BOOL handled = FALSE;
		onCallbackStatus( WM_CALLBACK_STATUS, result, 0, handled );
	}
}
