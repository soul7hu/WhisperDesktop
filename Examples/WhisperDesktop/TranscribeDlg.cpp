#include "stdafx.h"
#include "TranscribeDlg.h"
#include "QueueDropPolicy.h"
#include "CrispAsrOptions.h"
#include "Utils/logger.h"
#include "SileroVad.h"
#include "VadPlan.h"
#include "BuiltinVadTimeline.h"
#include "BuiltinVadPolicy.h"
#include "BuiltinWhisperAudioBuffer.h"
#include "BuiltinWhisperParams.h"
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
#include "WhisperCppVulkanEngine.h"
#include "TranscribeCppVulkanEngine.h"
#include "EngineDispatcher.h"
#include "JobWorkspace.h"
#include "WavChunk.h"
#include "AudioVerify.h"
#include "TranscriptSerializer.h"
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
		return ::DefSubclassProc( hwnd, message, wParam, lParam );
	}

	HRESULT writeTranscriptModelCues(
		const WhisperDesktop::TranscriptModel::Cue* cues, size_t length, CAtlFile& file,
		WhisperDesktop::TranscriptSerializer::Format format );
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

TranscribeDlg::~TranscribeDlg()
{
	cancelTranscribeDeviceProbe();
	clearAudioReview();
	if( resumeWorkspaceLease != INVALID_HANDLE_VALUE )
		WhisperDesktop::JobWorkspace::releaseLease( resumeWorkspaceLease );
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
	transcribeStageEnginePlanned
};




static void appendUncertainIntervalsNote( CString& notes, const Whisper::sTimeInterval* intervals, uint32_t count )
{
	if( intervals == nullptr || count == 0 )
		return;

	if( !notes.IsEmpty() )
		notes += L"\n";
	notes.AppendFormat( L"Whisper could not confidently decode %u short interval(s): ", count );
	for( uint32_t i = 0; i < count; ++i )
	{
		if( i ) notes += L", ";
		notes.AppendFormat( L"%.2f-%.2f s",
			static_cast<double>( intervals[ i ].begin.ticks ) / 10'000'000.0,
			static_cast<double>( intervals[ i ].end.ticks ) / 10'000'000.0 );
	}
}


static WhisperDesktop::ModelFormat inspectWhisperModelFormat( const CString& path ) noexcept
{
	CAtlFile file;
	DWORD magic = 0, got = 0;
	if( FAILED( file.Create( path, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING ) ) ||
		FAILED( file.Read( &magic, sizeof( magic ), got ) ) || got != sizeof( magic ) )
		return WhisperDesktop::ModelFormat::Unknown;
	if( magic == 0x67676d6c )
		return WhisperDesktop::ModelFormat::ClassicGgml;
	if( magic == 0x46554747 )
		return WhisperDesktop::ModelFormat::Gguf;
	return WhisperDesktop::ModelFormat::Unknown;
}


namespace
{
	class VulkanEngineOptionsDlg : public CDialogImpl<VulkanEngineOptionsDlg>
	{
		AppState& appState;
		bool gguf = false;
		LPCTSTR threadsKey() const noexcept
		{
			return WhisperDesktop::vulkanThreadsSettingKey( gguf
				? WhisperDesktop::VulkanOptionsProfile::TranscribeCpp
				: WhisperDesktop::VulkanOptionsProfile::WhisperCpp );
		}
		LPCTSTR deviceKey() const noexcept
		{
			return WhisperDesktop::vulkanDeviceSettingKey( gguf
				? WhisperDesktop::VulkanOptionsProfile::TranscribeCpp
				: WhisperDesktop::VulkanOptionsProfile::WhisperCpp );
		}
	public:
		static constexpr UINT IDD = IDD_VULKAN_OPTIONS;
		VulkanEngineOptionsDlg( AppState& state, bool isGguf ) : appState( state ), gguf( isGguf ) { }
		BEGIN_MSG_MAP( VulkanEngineOptionsDlg )
			MESSAGE_HANDLER( WM_INITDIALOG, OnInitDialog )
			COMMAND_ID_HANDLER( IDOK, OnOk )
			COMMAND_ID_HANDLER( IDCANCEL, OnCancel )
		END_MSG_MAP()
		LRESULT OnInitDialog( UINT, WPARAM, LPARAM, BOOL& )
		{
			::SetWindowTextW( m_hWnd, gguf ? L"transcribe.cpp Vulkan Options" : L"whisper.cpp Vulkan Options" );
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
					L"Invalid Vulkan options", MB_OK | MB_ICONWARNING );
				return 0;
			}
			appState.dwordStore( threadsKey(), threads );
			appState.dwordStore( deviceKey(),
				device < 0 ? 0xFFFFFFFFu : static_cast<uint32_t>( device ) );
			EndDialog( IDOK );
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
static const LPCTSTR regValVadModel = L"sileroVadModel";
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
	// First DDX call, hooks up variables to controls.
	DoDataExchange( false );
	DragAcceptFiles( m_hWnd, TRUE );
	if( queueList.IsWindow() )
	{
		DragAcceptFiles( queueList, TRUE );
		if( !SetWindowSubclass( queueList, queueListDropSubclassProc, reinterpret_cast<UINT_PTR>( this ), reinterpret_cast<DWORD_PTR>( m_hWnd ) ) )
			DragAcceptFiles( queueList, FALSE );
	}
	engineSelector.AddString( L"Built-in Whisper" );
	engineSelector.AddString( L"Auto Vulkan (files over 5 minutes)" );
	engineSelector.AddString( L"whisper.cpp Vulkan (GGML)" );
	engineSelector.AddString( L"transcribe.cpp Vulkan (GGUF)" );
	engineSelector.AddString( L"CrispASR" );
	uint32_t savedEngineChoice = appState.dwordLoad( regValEngineChoice, 0xFFFFFFFFu );
	if( savedEngineChoice > static_cast<uint32_t>( WhisperDesktop::EngineChoice::CrispAsr ) )
	{
		const auto settings = appState.loadSettings( appState.model == nullptr );
		savedEngineChoice = settings.preferredEngine == WhisperDesktop::PreferredEngine::CrispAsr
			? static_cast<uint32_t>( WhisperDesktop::EngineChoice::CrispAsr )
			: ( settings.vulkanEnabled
				? static_cast<uint32_t>( WhisperDesktop::EngineChoice::AutoVulkan )
				: static_cast<uint32_t>( WhisperDesktop::EngineChoice::BuiltinWhisper ) );
	}
	engineSelector.SetCurSel( static_cast<int>( savedEngineChoice ) );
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
	transcribeOutFormat.SetCurSel( (int)appState.dwordLoad( regValOutFormat, 0 ) );
	transcribeOutputPath.SetWindowText( appState.stringLoad( regValOutPath ) );

	// Restore optional Silero VAD settings. Whisper itself remains the loaded GPU model.
	CString applicationDirectory;
	CString vadModel = appState.stringLoad( regValVadModel );
	if( vadModel.IsEmpty() && getApplicationDirectory( applicationDirectory ) )
	{
		CString candidate = applicationDirectory + L"silero_vad.onnx";
		if( PathFileExists( candidate ) )
			vadModel = candidate;
	}
	vadModelPath.SetWindowText( vadModel );
	const uint32_t useVad = appState.dwordLoad( regValVadEnabled, 0u );
	vadEnabled.SetCheck( useVad ? BST_CHECKED : BST_UNCHECKED );

	if( appState.boolLoad( regValUseInputFolder ) )
		useInputFolder.SetCheck( BST_CHECKED );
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
	ATLVERIFY( CenterWindow() );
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


static const LPCTSTR vadModelFilter =
	L"Silero VAD ONNX model (*.onnx)\0*.onnx\0All files (*.*)\0*.*\0\0";

void TranscribeDlg::onBrowseVadModel()
{
	CString path;
	vadModelPath.GetWindowText( path );
	if( getOpenFileName( m_hWnd, L"Select Silero VAD ONNX model", vadModelFilter, path ) )
		vadModelPath.SetWindowText( path );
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
		CString selectedModel;
		vadModelPath.GetWindowText( selectedModel );
		selectedModel.Trim();
		if( selectedModel.IsEmpty() || !PathFileExists( selectedModel ) )
			vadEnabled.SetWindowText( L"Use Silero VAD (select a local ONNX model; none bundled)" );
		else
			vadEnabled.SetWindowText( L"Use Silero VAD (experimental; speech only)" );
	}

	const BOOL enabled = runtimeAvailable && isChecked( vadEnabled ) ? TRUE : FALSE;
	vadEnabled.EnableWindow( runtimeAvailable ? TRUE : FALSE );
	vadModelPath.EnableWindow( enabled );
	vadModelBrowse.EnableWindow( enabled );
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
	const std::wstring original( (LPCWSTR)requested, (size_t)requested.GetLength() );
	for( uint32_t number = 1; number < 1'000'000; number++ )
	{
		const std::wstring numbered = WhisperDesktop::withNumberedSuffix( original, number );
		CString candidate( numbered.c_str() );
		if( !PathFileExists( candidate ) )
		{
			result = candidate;
			return true;
		}
	}
	return false;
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

	class RefinementReviewDlg : public CDialogImpl<RefinementReviewDlg>
	{
		const std::vector<RefinementReviewRow>& rows;
		const std::vector<WhisperDesktop::Refinement::EditGroup>& groups;
		const std::string& originalFile;
		WhisperDesktop::Refinement::Format format;
		size_t totalOccurrences;
		HWND list = nullptr;
		std::string editorInput;

		static void insertColumn( HWND listView, int index, LPCTSTR title, int width )
		{
			LVCOLUMN column{};
			column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
			column.pszText = const_cast<LPTSTR>( title );
			column.cx = width;
			column.fmt = LVCFMT_LEFT;
			ListView_InsertColumn( listView, index, &column );
		}

	public:
		static constexpr UINT IDD = IDD_REFINE_REVIEW;

		explicit RefinementReviewDlg( const std::vector<RefinementReviewRow>& reviewRows,
			size_t count, const std::string& source,
			const std::vector<WhisperDesktop::Refinement::EditGroup>& editGroups,
			WhisperDesktop::Refinement::Format sourceFormat ) :
			rows( reviewRows ), groups( editGroups ), originalFile( source ),
			format( sourceFormat ), totalOccurrences( count ) { }

		const std::string& transcriptForEditor() const noexcept { return editorInput; }

		BEGIN_MSG_MAP( RefinementReviewDlg )
			MESSAGE_HANDLER( WM_INITDIALOG, OnInitDialog )
			COMMAND_ID_HANDLER( IDC_REFINEMENT_SELECT_ALL, OnSelectAll )
			COMMAND_ID_HANDLER( IDC_REFINEMENT_SELECT_NONE, OnSelectNone )
			COMMAND_ID_HANDLER( IDC_REFINEMENT_EDIT_ORIGINAL, OnEditOriginal )
			COMMAND_ID_HANDLER( IDOK, OnApply )
			COMMAND_ID_HANDLER( IDCANCEL, OnCancel )
		END_MSG_MAP()

		LRESULT OnInitDialog( UINT, WPARAM, LPARAM, BOOL& bHandled )
		{
			bHandled = TRUE;
			list = GetDlgItem( IDC_REFINEMENT_LIST );
			if( !::IsWindow( list ) )
			{
				EndDialog( IDCANCEL );
				return TRUE;
			}

			// With no terminology suggestions, go straight to the transcript editor.
			if( rows.empty() )
			{
				editorInput = originalFile;
				EndDialog( IDC_REFINEMENT_EDIT_ORIGINAL );
				return TRUE;
			}

			ListView_SetExtendedListViewStyle( list,
				LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER );
			insertColumn( list, 0, L"Current text", 125 );
			insertColumn( list, 1, L"Suggested", 105 );
			insertColumn( list, 2, L"Occurrences", 60 );
			insertColumn( list, 3, L"Match type", 100 );
			insertColumn( list, 4, L"Audio check", 115 );
			insertColumn( list, 5, L"Context", 185 );

			for( size_t i = 0; i < rows.size(); ++i )
			{
				const RefinementReviewRow& row = rows[i];
				CString current( CA2W( row.current.c_str(), CP_UTF8 ) );
				CString replacement( CA2W( row.replacement.c_str(), CP_UTF8 ) );
				CString context( CA2W( row.context.c_str(), CP_UTF8 ) );
				if( context.GetLength() > 180 )
					context = context.Left( 177 ) + L"...";
				CString occurrences;
				occurrences.Format( L"%zu", row.occurrences );

				LVITEM item{};
				item.mask = LVIF_TEXT;
				item.iItem = (int)i;
				item.pszText = const_cast<LPTSTR>( (LPCTSTR)current );
				const int inserted = ListView_InsertItem( list, &item );
				if( inserted < 0 ) continue;
				ListView_SetItemText( list, inserted, 1, const_cast<LPTSTR>( (LPCTSTR)replacement ) );
				ListView_SetItemText( list, inserted, 2, const_cast<LPTSTR>( (LPCTSTR)occurrences ) );
				ListView_SetItemText( list, inserted, 3, const_cast<LPTSTR>( (LPCTSTR)row.matchType ) );
				ListView_SetItemText( list, inserted, 4, const_cast<LPTSTR>( (LPCTSTR)row.audioStatus ) );
				ListView_SetItemText( list, inserted, 5, const_cast<LPTSTR>( (LPCTSTR)context ) );
				ListView_SetCheckState( list, inserted, FALSE );
			}

			CString summary;
			summary.Format( L"%zu distinct suggestions across %zu occurrences. Review suggestions or open the complete transcript.",
				rows.size(), totalOccurrences );
			SetDlgItemText( IDC_REFINEMENT_COUNT, summary );
			CenterWindow( GetParent() );
			return TRUE;
		}

		LRESULT OnSelectAll( UINT, INT, HWND, BOOL& )
		{
			for( int i = 0; i < ListView_GetItemCount( list ); ++i )
				ListView_SetCheckState( list, i, TRUE );
			return 0;
		}

		LRESULT OnSelectNone( UINT, INT, HWND, BOOL& )
		{
			for( int i = 0; i < ListView_GetItemCount( list ); ++i )
				ListView_SetCheckState( list, i, FALSE );
			return 0;
		}

		LRESULT OnEditOriginal( UINT, INT, HWND, BOOL& )
		{
			editorInput = originalFile;
			EndDialog( IDC_REFINEMENT_EDIT_ORIGINAL );
			return 0;
		}

		LRESULT OnApply( UINT, INT, HWND, BOOL& )
		{
			std::vector<size_t> selectedRows;
			for( int i = 0; i < ListView_GetItemCount( list ); ++i )
				if( ListView_GetCheckState( list, i ) )
					selectedRows.push_back( (size_t)i );

			if( selectedRows.empty() )
			{
				::MessageBox( m_hWnd,
					L"Select at least one suggestion, or choose Edit transcript.",
					L"Review Persian terminology", MB_OK | MB_ICONINFORMATION );
				return 0;
			}

			std::vector<WhisperDesktop::Refinement::Edit> accepted;
			for( size_t index : selectedRows )
			{
				if( index >= groups.size() ) continue;
				accepted.insert( accepted.end(), groups[index].occurrences.begin(), groups[index].occurrences.end() );
			}
			std::sort( accepted.begin(), accepted.end(), []( const auto& a, const auto& b )
			{
				return a.begin < b.begin;
			} );

			std::string output;
			size_t pos = 0;
			for( const auto& edit : accepted )
			{
				if( edit.begin < pos || edit.end < edit.begin || edit.end > originalFile.size() )
				{
					::MessageBox( m_hWnd, L"An invalid suggestion range was detected; no output was changed.",
						L"Review transcript", MB_OK | MB_ICONERROR );
					return 0;
				}
				output.append( originalFile, pos, edit.begin - pos );
				output += edit.term;
				pos = edit.end;
			}
			output.append( originalFile, pos, std::string::npos );

			// Normalize old direction controls before the browser editor applies
			// its own consistent per-line formatting when the new copy is saved.
			output = WhisperDesktop::Refinement::stripRtlMarks(
				WhisperDesktop::Refinement::stripBidiIsolates( output, format ) );
			editorInput = std::move( output );
			EndDialog( IDOK );
			return 0;
		}

		LRESULT OnCancel( UINT, INT, HWND, BOOL& )
		{
			EndDialog( IDCANCEL );
			return 0;
		}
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

	static HRESULT writeAtomicRefinedCopy( const CString& requested,
		const std::string& contents, CString& savedPath )
	{
		for( uint32_t attempt = 0; attempt < 100; ++attempt )
		{
			CString destination = requested;
			if( attempt != 0 || PathFileExists( destination ) )
			{
				if( !chooseUnusedOutputPath( requested, destination ) ) break;
			}

			CString temporary;
			temporary.Format( L"%s.tmp.%lu.%llu", (LPCWSTR)destination,
				GetCurrentProcessId(), (unsigned long long)( GetTickCount64() + attempt ) );
			CAtlFile file;
			HRESULT hr = file.Create( temporary, GENERIC_WRITE, 0, CREATE_NEW );
			if( FAILED( hr ) )
			{
				const DWORD error = HRESULT_CODE( hr );
				if( error == ERROR_FILE_EXISTS || error == ERROR_ALREADY_EXISTS ) continue;
				return hr;
			}

			hr = file.Write( contents.data(), (DWORD)contents.size() );
			if( FAILED( hr ) || !FlushFileBuffers( file ) )
			{
				const DWORD error = FAILED( hr ) ? HRESULT_CODE( hr ) : GetLastError();
				file.Close();
				DeleteFileW( temporary );
				return FAILED( hr ) ? hr : HRESULT_FROM_WIN32( error );
			}
			file.Close();

			// Same-directory rename; no REPLACE_EXISTING means a competing or
			// pre-existing output can never be overwritten.
			if( MoveFileExW( temporary, destination, MOVEFILE_WRITE_THROUGH ) )
			{
				savedPath = destination;
				return S_OK;
			}
			const DWORD error = GetLastError();
			DeleteFileW( temporary );
			if( error != ERROR_FILE_EXISTS && error != ERROR_ALREADY_EXISTS )
				return HRESULT_FROM_WIN32( error );
		}
		return HRESULT_FROM_WIN32( ERROR_FILE_EXISTS );
	}
}


// Standalone transcript refinement. Audio verification is optional and uses
// the already-loaded Whisper model; transcript-only review remains available.
void TranscribeDlg::onRefineOutput()
{
	using namespace WhisperDesktop::Refinement;
	CString path;
	transcribeOutputPath.GetWindowText( path );
	if( !PathFileExists( path ) ) path.Empty();
	if( !getOpenFileName( m_hWnd, L"Refine Persian transcript - select TXT, segment SRT or VTT",
		L"WhisperDesktop transcripts\0*.txt;*.srt;*.vtt\0\0", path ) ) return;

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

		// Audio evidence is optional. It is summarized in the review list; raw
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
			const int choice = MessageBox(
				L"Would you like an optional audio check using the already-loaded Whisper model? It may be inconclusive.\n\nYes: select the original audio and check up to 24 suggestions.\nNo: review the transcript only.\nCancel: stop.",
				L"Optional audio check", MB_ICONQUESTION | MB_YESNOCANCEL | MB_DEFBUTTON2 );
			if( choice == IDCANCEL ) return;
			if( choice == IDYES )
			{
				if( !appState.model )
					return transcribeError( L"No built-in Whisper model is currently loaded for the optional audio check." );

				CString audioPath;
				sourceMediaPath.GetWindowText( audioPath );
				if( !PathFileExists( audioPath ) ) audioPath.Empty();
				if( !getOpenFileName( m_hWnd, L"Select the original audio for verification",
					L"Audio files\0*.wav;*.wave;*.mp3;*.flac;*.wma;*.mp4;*.m4a;*.mkv\0All files\0*.*\0\0", audioPath ) )
					return;

				CComPtr<Whisper::iAudioReader> reader;
				int64_t audioDuration = 0;
				HRESULT audioHr = appState.mediaFoundation->openAudioFile( audioPath, false, &reader );
				if( SUCCEEDED( audioHr ) && reader ) audioHr = reader->getDuration( audioDuration );
				if( FAILED( audioHr ) || !reader ||
					audioDuration <= 0 || audioDuration > 90LL * 60 * 10'000'000 )
					return transcribeError( L"Audio verification supports readable recordings up to 90 minutes.", audioHr );

				audioHr = appState.mediaFoundation->loadAudioFile( audioPath, false, &audio );
				if( FAILED( audioHr ) || !audio || !audio->getPcmMono() || !audio->countSamples() )
					return transcribeError( L"Could not load mono audio for the optional second pass.", audioHr );
				audioHr = appState.model->createContext( &audioVerifier );
				if( FAILED( audioHr ) || !audioVerifier )
					return transcribeError( L"Could not create a fresh Whisper context for audio verification.", audioHr );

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

		RefinementReviewDlg reviewDialog( reviewRows, edits.size(), file, groups, format );
		const INT_PTR reviewResult = reviewDialog.DoModal( m_hWnd );
		if( reviewResult == -1 )
			return transcribeError( L"Could not open the terminology review window.", HRESULT_FROM_WIN32( GetLastError() ) );
		if( reviewResult != IDOK && reviewResult != IDC_REFINEMENT_EDIT_ORIGINAL )
			return;

		const std::string& editorInput = reviewDialog.transcriptForEditor();
		if( editorInput.empty() )
			return transcribeError( L"The transcript review returned an empty result; no output was written." );

		std::string output;
		const HRESULT editorHr = showTranscriptEditor( m_hWnd, editorInput, format, output );
		if( editorHr == S_FALSE ) return;
		if( FAILED( editorHr ) )
			return transcribeError( L"Could not open or save the embedded transcript editor.", editorHr );
		if( output.empty() )
			return transcribeError( L"The transcript editor returned an empty result; no output was written." );

		const CString requested = path.Left( path.GetLength() - 4 ) + L".refined" + path.Right( 4 );
		CString saved;
		const HRESULT saveHr = writeAtomicRefinedCopy( requested, output, saved );
		if( FAILED( saveHr ) )
			return transcribeError( L"Cannot write the refined copy safely.", saveHr );
		MessageBox( saved, L"Refined copy saved", MB_OK );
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
	case WhisperDesktop::EngineKind::TranscribeCppVulkan: return L"transcribe.cpp GGUF/Vulkan";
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
	bool builtinDirectComputeConfirmed = false )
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
	if( engine == EngineKind::TranscribeCppVulkan && transcribeVulkanProbePassed )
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
			case WhisperDesktop::EngineChoice::AutoVulkan:
				probeVulkan = modelFormat == WhisperDesktop::ModelFormat::ClassicGgml ||
					modelFormat == WhisperDesktop::ModelFormat::Gguf;
				gguf = modelFormat == WhisperDesktop::ModelFormat::Gguf;
				break;
			default:
				break;
			}
			if( probeVulkan )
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
	request.hasWhisperModel = appState.model != nullptr;
	request.hasOutput = transcribeOutFormat.GetCurSel() > 0;
	request.wordTimestamps = transcribeOutFormat.GetCurSel() == 5;
	request.modelFormat = modelFormat;

	if( choice == WhisperDesktop::EngineChoice::WhisperCppVulkan ||
		( choice == WhisperDesktop::EngineChoice::AutoVulkan &&
			modelFormat == WhisperDesktop::ModelFormat::ClassicGgml ) )
		request.hasClassicVulkan = engineReadinessProbeAvailable;
	if( choice == WhisperDesktop::EngineChoice::TranscribeCppVulkan ||
		( choice == WhisperDesktop::EngineChoice::AutoVulkan &&
			modelFormat == WhisperDesktop::ModelFormat::Gguf ) )
		request.hasGgufVulkan = engineReadinessProbeAvailable;

	// Use the planner's five-minute boundary as a hypothetical preflight candidate.
	// The actual recording duration is measured again by the job worker.
	if( choice == WhisperDesktop::EngineChoice::AutoVulkan )
	{
		request.durationKnown = true;
		request.durationTicks = WhisperDesktop::minimumVulkanDuration;
	}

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
		status = L"Not ready: no Whisper model is loaded. Press Back to load one, or choose CrispASR.";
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
				plan.selected, appState.model != nullptr, engineReadinessProbeAvailable,
				transcribeProbePassed, builtinDirectComputeConfirmed );
			if( plan.selected == WhisperDesktop::EngineKind::TranscribeCppVulkan &&
				!transcribeDeviceProbeComplete )
				status = L"Auto: checking transcribe.cpp Vulkan runtime, driver and GPU device asynchronously...";
			else if( plan.selected == WhisperDesktop::EngineKind::TranscribeCppVulkan &&
				transcribeDeviceProbeComplete && !transcribeDeviceProbeConfirmed )
				status = L"Auto: transcribe.cpp executable and model are verified, but the bounded probe did not confirm a Vulkan GPU. GPU readiness remains unknown; Auto selection and fallback behavior are unchanged.";
			else if( readiness.ready() )
				status.Format( L"Auto: %s passed all readiness checks. Media duration is checked at job start; Vulkan is eligible at 5+ minutes.",
					engineReadinessName( plan.selected ) );
			else
				status.Format(
					L"Auto: %s passed model/package checks; GPU runtime, driver and device are not independently verified yet. Media duration is checked at job start; Vulkan is eligible at 5+ minutes. Startup will confirm GPU availability.",
					engineReadinessName( plan.selected ) );
			break;
		}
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
			plan.selected, appState.model != nullptr, engineReadinessProbeAvailable,
			transcribeProbePassed, builtinDirectComputeConfirmed );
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
		const wchar_t* required = choice == WhisperDesktop::EngineChoice::WhisperCppVulkan
			? L"classic GGML (.bin)" : L"GGUF (.gguf)";
		status.Format( L"Not ready: this engine requires a %s model; the loaded model is %s.",
			required, engineReadinessModelFormat( inspectWhisperModelFormat( appState.source.path ) ) );
	}
	else if( plan.fallback == WhisperDesktop::EngineFallback::EngineUnavailable )
	{
		status = L"Not ready: ";
		status += detail.IsEmpty()
			? L"The matching Vulkan executable is missing or failed integrity verification."
			: (LPCTSTR)detail;
	}
	else if( plan.fallback == WhisperDesktop::EngineFallback::OutputRequired )
		status = L"Not ready: Vulkan requires a transcript output file. Choose a file output format.";
	else if( plan.fallback == WhisperDesktop::EngineFallback::WordTimestampsRequireBuiltin )
		status = L"Not ready: word-level SubRip timestamps are supported only by built-in Whisper.";
	else
	{
		status = L"Not ready: ";
		status += CA2W( WhisperDesktop::engineFallbackReason( plan.fallback ), CP_UTF8 );
	}
	engineReadiness.SetWindowText( status );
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
	const bool ggufVulkanAvailable =
		optionsProfile == WhisperDesktop::VulkanOptionsProfile::TranscribeCpp;
	const bool showVulkanOptions =
		optionsProfile != WhisperDesktop::VulkanOptionsProfile::None;
	HWND vulkanOptions = GetDlgItem( IDC_VULKAN_OPTIONS );
	::SetWindowTextW( vulkanOptions,
		ggufVulkanAvailable ? L"transcribe.cpp options..." : L"whisper.cpp options..." );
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
	VulkanEngineOptionsDlg dialog{ appState, selectedVulkanUsesGguf() };
	dialog.DoModal( m_hWnd );
}

void TranscribeDlg::onCrispAsrOptions()
{
	showCrispAsrOptions( appState, m_hWnd );
}

void TranscribeDlg::refreshQueueList()
{
	if( !queueList.IsWindow() ) return;
	queueList.SendMessage( LB_RESETCONTENT );
	const auto items = jobQueue.snapshot();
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
		transcribeError( L"CrispASR queue jobs are not supported yet. Manual single-file transcription remains available." );
		return;
	}
	if( appState.model == nullptr )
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
	CString vadPath;
	vadModelPath.GetWindowText( vadPath );
	request.vadModelPath.assign( (LPCWSTR)vadPath, (size_t)vadPath.GetLength() );
	if( request.useVad && ( vadPath.IsEmpty() || !PathFileExists( vadPath ) ) )
	{
		transcribeError( L"Silero VAD model not found. Select the silero_vad.onnx model file.", HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ) );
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
	if( const wchar_t* key = WhisperDesktop::vulkanThreadsSettingKey( profile ) )
		request.vulkanThreads = appState.dwordLoad( key, 0u );
	if( const wchar_t* key = WhisperDesktop::vulkanDeviceSettingKey( profile ) )
	{
		const uint32_t device = appState.dwordLoad( key, 0xFFFFFFFFu );
		request.vulkanDevice = device == 0xFFFFFFFFu ? -1 : static_cast<int32_t>( device );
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
		transcribeError( L"CrispASR is not supported by the sequential queue. Choose one of the three Whisper engines." );
		return 0;
	}
	if( appState.model == nullptr )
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
	CString vadPath;
	vadModelPath.GetWindowText( vadPath );
	if( useVad && ( vadPath.IsEmpty() || !PathFileExists( vadPath ) ) )
	{
		transcribeError( L"Silero VAD model not found. Select the silero_vad.onnx model file." );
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

void TranscribeDlg::startNextQueuedJob()
{
	while( transcribeArgs.visualState.load( std::memory_order_acquire ) == eVisualState::Idle )
	{
		WhisperDesktop::QueueItem item;
		if( !jobQueue.beginNext( item ) ) { refreshQueueList(); return; }
		activeQueueItemId = item.id;
		sourceMediaPath.SetWindowText( item.request.inputPath.c_str() );
		transcribeOutputPath.SetWindowText( item.request.outputPath.c_str() );
		transcribeOutFormat.SetCurSel( static_cast<int>( item.request.outputFormat ) );
		engineSelector.SetCurSel( static_cast<int>( item.request.engineChoice ) );
		languageSelector.selectLanguage( item.request.language );
		cbTranslate.setChecked( item.request.translate );
		vadEnabled.SetCheck( item.request.useVad ? BST_CHECKED : BST_UNCHECKED );
		vadModelPath.SetWindowText( item.request.vadModelPath.c_str() );
		queuedReplaceOutput = item.request.replaceOutput;
		appState.dwordStore( L"audioVerify", item.request.verifyAudio ? 1u : 0u );
		const auto profile = WhisperDesktop::resolveVulkanOptionsProfile(
			item.request.engineChoice, inspectWhisperModelFormat( appState.source.path ) );
		if( const wchar_t* key = WhisperDesktop::vulkanThreadsSettingKey( profile ) )
			appState.dwordStore( key, item.request.vulkanThreads );
		if( const wchar_t* key = WhisperDesktop::vulkanDeviceSettingKey( profile ) )
			appState.dwordStore( key, item.request.vulkanDevice < 0 ? 0xFFFFFFFFu : static_cast<uint32_t>( item.request.vulkanDevice ) );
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
			handled = TRUE;
			::SetWindowTextW( m_hWnd, L"Review audio verification" );
			CenterWindow();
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
	if( !transcribeArgs.audioReviewFolder.IsEmpty() )
	{
		const std::wstring folder( (LPCWSTR)transcribeArgs.audioReviewFolder,
			static_cast<std::size_t>( transcribeArgs.audioReviewFolder.GetLength() ) );
		WhisperDesktop::AudioReviewStorage::removeFolder( folder );
	}
	transcribeArgs.audioReviewFolder.Empty();
	transcribeArgs.audioReviewItems.clear();
	if( reviewAudioButton.IsWindow() )
	{
		reviewAudioButton.EnableWindow( FALSE );
		reviewAudioButton.ShowWindow( SW_HIDE );
	}
}

void TranscribeDlg::onReviewAudio()
{
	if( transcribeArgs.audioReviewItems.empty() )
		return;
	AudioReviewDlg dialog( transcribeArgs.audioReviewItems );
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
		if( jobCoordinator.requestCancel( transcribeArgs.jobId ) )
		{
			if( activeExecutionContext ) activeExecutionContext->requestCancellation();
			if( activeQueueItemId != 0 )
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
	appState.dwordStore( regValEngineChoice, static_cast<uint32_t>( transcribeArgs.engineChoice ) );
	appState.dwordStore( L"transcribeEngine", transcribeArgs.useCrispAsr ? 1u : 0u );
	const bool selectedVulkan = transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::AutoVulkan ||
		transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::WhisperCppVulkan ||
		transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::TranscribeCppVulkan;
	if( !transcribeArgs.useCrispAsr )
		appState.dwordStore( regValVulkanEnabled, selectedVulkan ? 1u : 0u );
	if( !transcribeArgs.useCrispAsr && appState.model == nullptr )
	{
		transcribeError( L"No Whisper model is loaded. Press Back to load one, or choose CrispASR." );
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

	transcribeArgs.format = (eOutputFormat)(uint8_t)transcribeOutFormat.GetCurSel();
	if( transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::WhisperCppVulkan ||
		transcribeArgs.engineChoice == WhisperDesktop::EngineChoice::TranscribeCppVulkan )
	{
		CString preflightDetail;
		const auto preflight = engineReadinessPlan( preflightDetail, true );
		if( preflight.fallback != WhisperDesktop::EngineFallback::None )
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
	languageSelector.saveSelection( appState );
	cbTranslate.saveSelection( appState );
	appState.stringStore( regValInput, transcribeArgs.pathMedia );

	transcribeArgs.cancelRequested.store( false, std::memory_order_relaxed );
	transcribeArgs.noSpeechDetected.store( false, std::memory_order_relaxed );
	transcribeArgs.useVad = false;
	transcribeArgs.useVulkan = false;
	// CrispASR has different capabilities. Do not overwrite the user's saved Whisper profile
	// with the disabled effective values required only for this one CrispASR job.
	if( !transcribeArgs.useCrispAsr )
	{
		transcribeArgs.useVad = ( vadEnabled.GetCheck() == BST_CHECKED );
		vadModelPath.GetWindowText( transcribeArgs.pathVadModel );
		if( transcribeArgs.useVad && ( transcribeArgs.pathVadModel.IsEmpty() || !PathFileExists( transcribeArgs.pathVadModel ) ) )
		{
			transcribeError( L"Silero VAD model not found. Select the silero_vad.onnx model file.", HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ) );
			return;
		}
		appState.stringStore( regValVadModel, transcribeArgs.pathVadModel );
		appState.dwordStore( regValVadEnabled, transcribeArgs.useVad ? 1u : 0u );
		transcribeArgs.useVulkan = selectedVulkan;
		appState.dwordStore( regValVulkanEnabled, transcribeArgs.useVulkan ? 1u : 0u );
	}

	const WhisperDesktop::JobHandle job = jobCoordinator.beginJob( transcribeArgs.cancelRequested );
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
	executionConfiguration.finalOutputPath = std::wstring( (LPCWSTR)transcribeArgs.pathFinalOutput );
	executionConfiguration.language = transcribeArgs.language;
	executionConfiguration.translate = transcribeArgs.translate;
	executionConfiguration.useVad = transcribeArgs.useVad;
	executionConfiguration.verifyAudio = appState.dwordLoad( L"audioVerify", 1u ) != 0;
	executionConfiguration.replaceExistingOutput = transcribeArgs.replaceOutput;
	switch( transcribeArgs.engineChoice )
	{
	case WhisperDesktop::EngineChoice::WhisperCppVulkan:
		executionConfiguration.backend = WhisperDesktop::EngineExecutionBackend::WhisperCppVulkan; break;
	case WhisperDesktop::EngineChoice::TranscribeCppVulkan:
		executionConfiguration.backend = WhisperDesktop::EngineExecutionBackend::TranscribeCppVulkan; break;
	default: executionConfiguration.backend = WhisperDesktop::EngineExecutionBackend::BuiltinWhisper; break;
	}
	activeExecutionContext.reset( new WhisperDesktop::EngineExecutionContext(
		std::move( executionConfiguration ), static_cast<WhisperDesktop::IEngineExecutionEvents*>( this ) ) );
	if( !activeExecutionContext->start() )
	{
		transcribeArgs.visualState.store( eVisualState::Idle, std::memory_order_relaxed );
		transcribeError( L"Could not initialize the engine execution context." );
		return;
	}
	transcribeButton.SetWindowText( L"Stop" );
	work.post();
}

void __stdcall TranscribeDlg::poolCallback() noexcept
{
	try
	{
	const bool hasOutput = transcribeArgs.format != eOutputFormat::None;
	WhisperDesktop::OutputTransaction transaction;
	CAtlFile unusedOutput;
	CString finalPath;
	WhisperDesktop::RunnerServices services;
	services.beginOutput = [ & ]() -> std::int32_t
	{
		finalPath = transcribeArgs.pathOutput;
		transcribeArgs.pathFinalOutput = finalPath;
		if( !hasOutput ) return S_OK;
		const std::wstring destination( (LPCWSTR)finalPath, (size_t)finalPath.GetLength() );
		const HRESULT hr = transaction.begin( destination );
		if( SUCCEEDED( hr ) )
			transcribeArgs.pathOutput = CString( transaction.stagingPath().c_str() );
		else
			transcribeArgs.errorMessage = L"Could not create a unique temporary output file.";
		return hr;
	};
	services.execute = [ & ]() -> std::int32_t
	{
		try { return transcribe( hasOutput ? transaction.file() : unusedOutput ); }
		catch( const std::bad_alloc& )
		{
			transcribeArgs.errorMessage = L"Not enough memory to complete the transcription job.";
			return E_OUTOFMEMORY;
		}
		catch( ... )
		{
			transcribeArgs.errorMessage = L"An unexpected error interrupted the transcription job.";
			return E_FAIL;
		}
	};
	services.outputUnits = [ & ] { return transcribeArgs.outputUnits; };
	services.publishOutput = [ & ]( bool replaceExisting ) -> std::int32_t
	{
		const HRESULT hr = transaction.publishTranscript( replaceExisting );
		if( FAILED( hr ) )
			transcribeArgs.errorMessage = L"Transcription finished, but the completed output could not be published.";
		return hr;
	};
	services.publishAudit = [ & ]() -> std::int32_t
	{
		const HRESULT hr = transaction.publishAuditReport();
		if( FAILED( hr ) )
		{
			if( !transcribeArgs.vadNote.IsEmpty() ) transcribeArgs.vadNote += L"\n";
			transcribeArgs.vadNote += L"Warning: the transcript was saved, but its audio-verification report could not be published.";
		}
		return hr;
	};
	services.onCommitBoundary = [ & ]()
	{
		if( activeExecutionContext ) activeExecutionContext->beginCommit();
		auto expected = eVisualState::Running;
		transcribeArgs.visualState.compare_exchange_strong(
			expected, eVisualState::Committing, std::memory_order_acq_rel, std::memory_order_acquire );
		PostMessage( WM_CALLBACK_STAGE, transcribeStageCommitting, (LPARAM)transcribeArgs.jobId );
	};
	services.releaseResources = [ & ]( bool transcriptPublished )
	{
		if( hasOutput )
			transcribeArgs.pathOutput = finalPath;
		if( resumeWorkspaceLease != INVALID_HANDLE_VALUE )
		{
			WhisperDesktop::JobWorkspace::releaseLease( resumeWorkspaceLease );
			if( transcriptPublished && !resumeWorkspaceDirectory.empty() )
				WhisperDesktop::JobWorkspace::cleanupCompletedWorkspace( resumeWorkspaceDirectory );
			resumeWorkspaceDirectory.clear();
		}
	};
	services.onEvent = [ & ]( const WhisperDesktop::JobEvent& event )
	{
		if( event.kind == WhisperDesktop::JobEventKind::Diagnostic &&
			transcribeArgs.errorMessage.IsEmpty() && event.message == "transcription produced no output cues" )
			transcribeArgs.errorMessage = L"No transcript cues were produced. No output file was published, and any existing transcript was preserved.";
	};
	const WhisperDesktop::RunnerResult run = WhisperDesktop::TranscriptionJobRunner::run(
		jobCoordinator, transcribeArgs.jobId, WhisperDesktop::CancellationToken( transcribeArgs.cancelRequested ),
		hasOutput, transcribeArgs.replaceOutput, services );
	HRESULT result = static_cast<HRESULT>( run.code );
	if( run.status == WhisperDesktop::RunnerStatus::Stopped )
		result = S_OK;
	else if( run.status == WhisperDesktop::RunnerStatus::Failed && SUCCEEDED( result ) )
		result = E_FAIL;
	if( FAILED( result ) && transcribeArgs.errorMessage.IsEmpty() )
		transcribeArgs.errorMessage = L"The transcription job could not be completed.";
	// The transaction and file handles are destroyed before the UI can close the dialog.
	PostMessage( WM_CALLBACK_STATUS, (WPARAM)result, (LPARAM)transcribeArgs.jobId );
	}
	catch( ... )
	{
		jobCoordinator.finishJob( transcribeArgs.jobId, WhisperDesktop::JobState::Failed );
		if( resumeWorkspaceLease != INVALID_HANDLE_VALUE )
		{
			WhisperDesktop::JobWorkspace::releaseLease( resumeWorkspaceLease );
			resumeWorkspaceDirectory.clear();
		}
		if( !transcribeArgs.pathFinalOutput.IsEmpty() )
			transcribeArgs.pathOutput = transcribeArgs.pathFinalOutput;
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
	setPending( false );
	const HRESULT hr = (HRESULT)wParam;
	const bool prematurely = ( transcribeArgs.visualState.load( std::memory_order_relaxed ) == eVisualState::Stopping );
	if( activeQueueItemId != 0 )
	{
		const auto terminal = FAILED( hr ) ? WhisperDesktop::QueueItemState::Failed :
			( prematurely ? WhisperDesktop::QueueItemState::Stopped : WhisperDesktop::QueueItemState::Completed );
		jobQueue.finish( activeQueueItemId, terminal, terminal == WhisperDesktop::QueueItemState::Completed ? L"Completed" :
			( terminal == WhisperDesktop::QueueItemState::Stopped ? L"Stopped" : L"Failed" ) );
		activeQueueItemId = 0;
		refreshQueueList();
		if( !closeWhenDone && jobQueue.pendingCount() != 0 ) PostMessage( WM_QUEUE_ADVANCE, 0, 0 );
	}
	const bool hasAudioReview = !transcribeArgs.audioReviewItems.empty();
	reviewAudioButton.EnableWindow( hasAudioReview );
	reviewAudioButton.ShowWindow( hasAudioReview ? SW_SHOW : SW_HIDE );
	updateEngineSelectionControls();
	transcribeButton.SetWindowText( L"Transcribe" );
	transcribeButton.EnableWindow( TRUE );
	const bool noSpeech = transcribeArgs.noSpeechDetected.load( std::memory_order_relaxed );
	transcribeArgs.visualState.store( eVisualState::Idle, std::memory_order_relaxed );
	refreshQueueList();

	if( closeWhenDone )
	{
		closeWhenDone = false;
		jobQueue.cancelPending();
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

		if( transcribeArgs.errorMessage.GetLength() > 0 )
		{
			CString tmp = failMessage;
			tmp += L"\n";
			tmp += transcribeArgs.errorMessage;
			transcribeError( tmp, hr );
		}
		else
		transcribeError( failMessage, hr );

		// The Vulkan engine releases the model while it runs. When it can't be loaded again, the model screen can
		if( nullptr == appState.model && !transcribeArgs.useCrispAsr )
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
	CString message;
	if( prematurely )
		message = L"Transcribed an initial portion of the audio";
	else
		message = L"Transcribed the audio";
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
		if( !transcribeArgs.vulkanUsed && !transcribeArgs.vulkanSkipReason.IsEmpty() )
		{
			message += L"\nVulkan fallback: ";
			message += transcribeArgs.vulkanSkipReason;
		}
	}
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
	if( stage == transcribeStageLoadingVulkan )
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

	HRESULT writeWavFile( const CString& path, const float* samples, size_t count )
	{
		if( count > ( UINT32_MAX - 64 ) / 2 )
			return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
		CAtlFile file;
		CHECK( file.Create( path, GENERIC_WRITE, 0, CREATE_ALWAYS ) );
		const std::vector<uint8_t> header = WhisperDesktop::VulkanCli::wavHeader( (uint32_t)( count * 2 ) );
		CHECK( file.Write( header.data(), (DWORD)header.size() ) );
		std::vector<int16_t> chunk( 1 << 16 );
		for( size_t done = 0; done < count; )
		{
			const size_t n = std::min( chunk.size(), count - done );
			WhisperDesktop::VulkanCli::floatToPcm16( samples + done, n, chunk.data() );
			CHECK( file.Write( chunk.data(), (DWORD)( n * 2 ) ) );
			done += n;
		}
		return S_OK;
	}

	HRESULT readWholeFile( const CString& path, std::string& text )
	{
		CAtlFile file;
		CHECK( file.Create( path, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING ) );
		ULONGLONG size = 0;
		CHECK( file.GetSize( size ) );
		if( size > 512ull * 1024 * 1024 )
			return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
		try { text.resize( (size_t)size ); }
		catch( const std::bad_alloc& ) { return E_OUTOFMEMORY; }
		if( size > 0 )
			CHECK( file.Read( text.data(), (DWORD)size ) );
		return S_OK;
	}

	// The samples of a 16 kHz mono 16-bit WAV file written by writeWavFile()
	HRESULT readWavSamples( const CString& path, std::vector<float>& samples )
	{
		CAtlFile file;
		CHECK( file.Create( path, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING ) );
		ULONGLONG size = 0;
		CHECK( file.GetSize( size ) );
		if( size <= 44 || size > 4ull * 1024 * 1024 * 1024 )
			return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
		const size_t count = (size_t)( ( size - 44 ) / 2 );
		try { samples.resize( count ); }
		catch( const std::bad_alloc& ) { return E_OUTOFMEMORY; }
		CHECK( file.Seek( 44, FILE_BEGIN ) );
		std::vector<int16_t> chunk( 1 << 16 );
		for( size_t done = 0; done < count; )
		{
			const size_t n = std::min( chunk.size(), count - done );
			DWORD got = 0;
			CHECK( file.Read( chunk.data(), (DWORD)( n * 2 ), got ) );
			if( got != n * 2 )
				return HRESULT_FROM_WIN32( ERROR_HANDLE_EOF );
			for( size_t i = 0; i < n; i++ )
				samples[ done + i ] = (float)chunk[ i ] / 32768.0f;
			done += n;
		}
		return S_OK;
	}

	// Re-decodes clips of the recording for WhisperDesktop::AudioVerify. One context serves all the clips:
	// NoContext makes every runFull() forget the previous text, so a clip never inherits a loop.
	class AuditDecoder
	{
		Whisper::iModel* const model;
		const float* const pcm;
		const size_t samples;
		const uint32_t language;
		const bool translate;
		CComPtr<Whisper::iContext> context;

	public:
		AuditDecoder( Whisper::iModel* m, const float* p, size_t n, uint32_t lang, bool tr ) :
			model( m ), pcm( p ), samples( n ), language( lang ), translate( tr ) { }

		bool decode( uint64_t beginTicks, uint64_t endTicks, WhisperDesktop::AudioVerify::Candidate& out )
		{
			using namespace Whisper;
			out = WhisperDesktop::AudioVerify::Candidate{};
			try
			{
				const size_t first = (size_t)std::min<uint64_t>( beginTicks / 625, samples );
				const size_t last = (size_t)std::min<uint64_t>( endTicks / 625, samples );
				out.ok = true;
				// Under half a second there is nothing to recognize
				if( last <= first + vadAudioSampleRate / 2 )
					return true;

				CComPtr<iAudioBuffer> clip;
				if( FAILED( WhisperDesktop::BuiltinWhisperAudioBuffer::create( pcm + first, last - first, 0, clip ) ) )
					return false;
				if( !context && ( model == nullptr || FAILED( model->createContext( &context ) ) ) )
					return false;

				sFullParams params{};
				if( FAILED( context->fullDefaultParams( eSamplingStrategy::Greedy, &params ) ) )
					return false;
				params.language = language;
				params.setFlag( eFullParamsFlags::NoContext );
				params.setFlag( eFullParamsFlags::Translate, translate );
				params.resetFlag( eFullParamsFlags::PrintRealtime );
				if( context->runFull( params, clip ) != S_OK )
					return false;

				CComPtr<iTranscribeResult> result;
				sTranscribeLength length{};
				if( FAILED( context->getResults( eResultFlags::Tokens | eResultFlags::Timestamps, &result ) ) ||
					FAILED( result->getSize( length ) ) )
					return false;

				// Times in the result start at the beginning of the clip
				const uint64_t origin = (uint64_t)first * 625;
				const sSegment* const segments = result->getSegments();
				for( uint32_t i = 0; segments != nullptr && i < length.countSegments; i++ )
				{
					std::string text = segments[ i ].text ? segments[ i ].text : "";
					const size_t a = text.find_first_not_of( " \t\r\n" );
					if( a == std::string::npos )
						continue;
					text = text.substr( a, text.find_last_not_of( " \t\r\n" ) - a + 1 );
					WhisperDesktop::AudioVerify::Cue cue;
					cue.begin = origin + segments[ i ].time.begin.ticks;
					cue.end = origin + segments[ i ].time.end.ticks;
					cue.text = std::move( text );
					out.cues.push_back( std::move( cue ) );
				}
				const sToken* const tokens = result->getTokens();
				double sum = 0;
				for( uint32_t i = 0; tokens != nullptr && i < length.countTokens; i++ )
				{
					if( ( tokens[ i ].flags & eTokenFlags::Special ) || !( tokens[ i ].probability >= 0.0f && tokens[ i ].probability <= 1.0f ) )
						continue;
					sum += tokens[ i ].probability;
					out.tokens++;
				}
				out.meanProbability = out.tokens ? sum / (double)out.tokens : 0.0;
				return true;
			}
			catch( const std::exception& )
			{
				return false;
			}
		}
	};

	// Check finished subtitles against the audio; `cues` are repaired in place.
	// `speech` are the Silero detections when there are any, otherwise the loudness of the audio decides.
	WhisperDesktop::AudioVerify::Report auditCues( std::vector<WhisperDesktop::VulkanCli::Cue>& cues, const float* pcm, size_t samples,
		Whisper::iModel* model, uint32_t language, bool translate, const std::atomic<bool>& cancel,
		const std::vector<WhisperDesktop::SpeechRegion>* speech )
	{
		using namespace WhisperDesktop::AudioVerify;
		Report report;
		try
		{
			// Loudness decides alone when there are no detections (or the recording is too flat for it);
			// with both, a cue is called silent only if neither one hears speech
			SpeechMap map = analyseEnergy( pcm, samples );
			if( speech != nullptr && !speech->empty() )
			{
				const SpeechMap detected = fromRegions( *speech, samples );
				map = map.reliable ? unionOf( map, detected ) : detected;
			}
			AuditDecoder decoder( model, pcm, samples, language, translate );
			report = verify( cues, pcm, samples, map,
				[ &decoder ]( uint64_t a, uint64_t b, Candidate& out ) { return decoder.decode( a, b, out ); },
				[ &cancel ]() { return cancel.load( std::memory_order_relaxed ); } );
		}
		catch( ... )
		{
			// Any verifier failure must fail closed: keep the original cues and report the problem.
			report = Report{};
			report.decodes = report.failedDecodes = 1;
			report.decoderUnavailable = true;
			report.unresolved = true;
			report.verificationFailed = true;
		}
		return report;
	}

	// Next to the subtitles: every suspicious span with what the audio said about it.
	// Report-file errors are warnings; they never invalidate a successfully written transcript.
	HRESULT writeAuditReport( const CString& outputPath, const WhisperDesktop::AudioVerify::Report& report ) noexcept
	{
		if( ( report.entries.empty() && !report.verificationFailed && !report.audioNotChecked ) || outputPath.IsEmpty() )
			return S_FALSE;

		CString reportPath, temporaryPath;
		CAtlFile file;
		bool temporaryCreated = false;
		try
		{
			const std::string text = report.detail();
			if( text.size() > MAXDWORD )
				return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );

			reportPath = outputPath + L".audit.txt";
			temporaryPath = reportPath + L".writing";
			HRESULT hr = file.Create( temporaryPath, GENERIC_WRITE, 0, CREATE_NEW );
			if( FAILED( hr ) )
				return hr;
			temporaryCreated = true;

			DWORD written = 0;
			hr = file.Write( text.data(), (DWORD)text.size(), &written );
			if( FAILED( hr ) )
			{
				file.Close();
				DeleteFileW( temporaryPath );
				return hr;
			}
			if( written != text.size() )
			{
				file.Close();
				DeleteFileW( temporaryPath );
				return HRESULT_FROM_WIN32( ERROR_WRITE_FAULT );
			}

			file.Flush();
			file.Close();
			if( !MoveFileExW( temporaryPath, reportPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ) )
			{
				hr = HRESULT_FROM_WIN32( GetLastError() );
				DeleteFileW( temporaryPath );
				return hr;
			}
			temporaryCreated = false;
			return S_OK;
		}
		catch( const std::bad_alloc& )
		{
			file.Close();
			if( temporaryCreated ) DeleteFileW( temporaryPath );
			return E_OUTOFMEMORY;
		}
		catch( ... )
		{
			file.Close();
			if( temporaryCreated ) DeleteFileW( temporaryPath );
			return E_FAIL;
		}
	}


	static std::wstring audioReviewWide( const std::string& value )
	{
		if( value.empty() )
			return {};
		const int required = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS,
			value.data(), static_cast<int>( value.size() ), nullptr, 0 );
		if( required <= 0 )
			return {};
		std::wstring result( static_cast<std::size_t>( required ), L'\0' );
		if( MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
			static_cast<int>( value.size() ), result.data(), required ) != required )
			return {};
		return result;
	}

	static bool ensureAudioReviewFolder( CString& folder, std::uint64_t jobId ) noexcept
	{
		if( !folder.IsEmpty() )
			return true;
		std::wstring path;
		if( FAILED( WhisperDesktop::AudioReviewStorage::ensureFolder( jobId, path ) ) )
			return false;
		folder = path.c_str();
		return true;
	}

	static void appendAudioReviewReport(
		std::vector<WhisperDesktop::AudioReviewItem>& items,
		CString& folder, std::uint64_t jobId,
		const WhisperDesktop::AudioVerify::Report& report,
		const float* pcm, std::size_t sampleCount ) noexcept
	{
		using namespace WhisperDesktop;
		try
		{
			if( report.entries.empty() )
			{
				if( !report.tooBroken && !report.verificationFailed && !report.audioNotChecked &&
					!report.unresolved && !report.decoderUnavailable )
					return;
				AudioReviewItem item;
				item.kind = AudioReviewKind::VerificationNotice;
				item.label = L"Audio verification notice";
				item.decision = report.audioNotChecked ? L"Not checked" :
					( report.verificationFailed ? L"Verification failed" :
						( report.tooBroken ? L"Too many suspicious spans" : L"Unresolved" ) );
				item.reason = audioReviewWide( report.summary() );
				if( item.reason.empty() )
					item.reason = L"Audio verification could not produce a span-level result.";
				items.push_back( std::move( item ) );
				return;
			}

			for( const auto& entry : report.entries )
			{
				AudioReviewItem item;
				item.kind = AudioReviewKind::RepeatedSpan;
				item.beginTicks = entry.suspect.begin;
				item.endTicks = entry.suspect.end;
				item.label = L"Repeated text: ";
				item.label += audioReviewWide( AudioVerify::Report::clock( entry.suspect.begin ) );
				item.label += L" – ";
				item.label += audioReviewWide( AudioVerify::Report::clock( entry.suspect.end ) );
				item.decision = entry.verdict == AudioVerify::Verdict::Replaced
					? L"Repaired" : entry.verdict == AudioVerify::Verdict::Kept
						? L"Preserved" : L"Not checked";
				item.reason = audioReviewWide( entry.reason );
				item.before = audioReviewWide( entry.before );
				item.after = audioReviewWide( entry.after );

				if( pcm != nullptr && sampleCount != 0 && ensureAudioReviewFolder( folder, jobId ) )
				{
					const std::wstring directory( (LPCWSTR)folder, static_cast<std::size_t>( folder.GetLength() ) );
					const std::wstring stem = L"review-" + std::to_wstring( items.size() );
					if( entry.hasAudioPair )
					{
						item.audioABeginTicks = entry.audioABegin;
						item.audioAEndTicks = entry.audioAEnd;
						item.audioBBeginTicks = entry.audioBBegin;
						item.audioBEndTicks = entry.audioBEnd;
						AudioReviewStorage::writeClip( directory, stem + L"-a.wav", pcm, sampleCount,
							entry.audioABegin, entry.audioAEnd, item.audioAPath );
						AudioReviewStorage::writeClip( directory, stem + L"-b.wav", pcm, sampleCount,
							entry.audioBBegin, entry.audioBEnd, item.audioBPath );
					}
					else
					{
						AudioReviewStorage::writeClip( directory, stem + L"-span.wav", pcm, sampleCount,
							entry.suspect.begin, entry.suspect.end, item.audioAPath );
					}
				}
				items.push_back( std::move( item ) );
			}
		}
		catch( ... )
		{
			// A review surface is optional. It must never affect transcript creation or publication.
		}
	}

	static void appendUncertainReviewIntervals(
		std::vector<WhisperDesktop::AudioReviewItem>& items,
		CString& folder, std::uint64_t jobId,
		const Whisper::sTimeInterval* intervals, std::uint32_t count,
		const float* pcm, std::size_t sampleCount ) noexcept
	{
		using namespace WhisperDesktop;
		if( intervals == nullptr || count == 0 )
			return;
		try
		{
			for( std::uint32_t i = 0; i < count; ++i )
			{
				if( intervals[ i ].end.ticks <= intervals[ i ].begin.ticks )
					continue;
				AudioReviewItem item;
				item.kind = AudioReviewKind::UncertainInterval;
				item.beginTicks = intervals[ i ].begin.ticks;
				item.endTicks = intervals[ i ].end.ticks;
				item.label = L"Uncertain decoder interval: ";
				item.label += audioReviewWide( AudioVerify::Report::clock( item.beginTicks ) );
				item.label += L" – ";
				item.label += audioReviewWide( AudioVerify::Report::clock( item.endTicks ) );
				item.decision = L"Needs review";
				item.reason = L"Whisper exhausted its retry attempts for this interval. It is not assumed to be silence.";
				if( pcm != nullptr && sampleCount != 0 && ensureAudioReviewFolder( folder, jobId ) )
				{
					const std::wstring directory( (LPCWSTR)folder, static_cast<std::size_t>( folder.GetLength() ) );
					const std::wstring fileName = L"uncertain-" + std::to_wstring( items.size() ) + L".wav";
					AudioReviewStorage::writeClip( directory, fileName, pcm, sampleCount,
						item.beginTicks, item.endTicks, item.audioAPath );
				}
				items.push_back( std::move( item ) );
			}
		}
		catch( ... )
		{
			// Preserve the transcription if optional review metadata cannot be allocated.
		}
	}

	void appendAuditWriteWarning( CString& notes, HRESULT hr )
	{
		if( FAILED( hr ) )
		{
			if( !notes.IsEmpty() ) notes += L"\n";
			notes += L"Warning: audio-verification details could not be written to the report file.";
		}
	}

	template<class OnProgress>
	HRESULT writeWavFromReader( const CString& path, Whisper::iAudioReader* audioReader,
		const std::atomic<bool>& cancel, int64_t durationTicks, OnProgress&& onProgress )
	{
		if( audioReader == nullptr )
			return E_POINTER;

		CComPtr<IMFSourceReader> reader;
		CHECK( audioReader->getReader( &reader ) );
		CHECK( reader->SetStreamSelection( MF_SOURCE_READER_ALL_STREAMS, FALSE ) );
		CHECK( reader->SetStreamSelection( MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE ) );

		CComPtr<IMFMediaType> nativeType;
		CHECK( reader->GetNativeMediaType( MF_SOURCE_READER_FIRST_AUDIO_STREAM, MF_SOURCE_READER_CURRENT_TYPE_INDEX, &nativeType ) );
		UINT32 nativeChannels = 0;
		CHECK( nativeType->GetUINT32( MF_MT_AUDIO_NUM_CHANNELS, &nativeChannels ) );
		const UINT32 outputChannels = nativeChannels > 1 ? 2u : 1u;

		CComPtr<IMFMediaType> mediaType;
		CHECK( MFCreateMediaType( &mediaType ) );
		CHECK( mediaType->SetGUID( MF_MT_MAJOR_TYPE, MFMediaType_Audio ) );
		CHECK( mediaType->SetGUID( MF_MT_SUBTYPE, MFAudioFormat_Float ) );
		CHECK( mediaType->SetUINT32( MF_MT_AUDIO_SAMPLES_PER_SECOND, vadAudioSampleRate ) );
		CHECK( mediaType->SetUINT32( MF_MT_AUDIO_NUM_CHANNELS, outputChannels ) );
		CHECK( mediaType->SetUINT32( MF_MT_AUDIO_BLOCK_ALIGNMENT, outputChannels * sizeof( float ) ) );
		CHECK( mediaType->SetUINT32( MF_MT_AUDIO_AVG_BYTES_PER_SECOND, outputChannels * sizeof( float ) * vadAudioSampleRate ) );
		CHECK( mediaType->SetUINT32( MF_MT_AUDIO_BITS_PER_SAMPLE, 32 ) );
		CHECK( mediaType->SetUINT32( MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE ) );
		CHECK( reader->SetCurrentMediaType( MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, mediaType ) );

		CAtlFile file;
		CHECK( file.Create( path, GENERIC_WRITE, FILE_SHARE_READ, CREATE_ALWAYS ) );
		const std::vector<uint8_t> emptyHeader = WhisperDesktop::VulkanCli::wavHeader( 0 );
		CHECK( file.Write( emptyHeader.data(), (DWORD)emptyHeader.size() ) );

		constexpr size_t chunkCapacity = 1u << 16;
		std::vector<int16_t> pcm( chunkCapacity );
		std::vector<float> downmix( outputChannels == 2 ? chunkCapacity : 0 );
		uint64_t totalSamples = 0;
		uint64_t dataBytes = 0;
		uint64_t expectedSamples = 0;
		if( durationTicks > 0 )
			expectedSamples = (uint64_t)( (long double)durationTicks * vadAudioSampleRate / 10'000'000.0L );

		while( true )
		{
			if( cancel.load( std::memory_order_relaxed ) )
				return HRESULT_FROM_WIN32( ERROR_CANCELLED );

			DWORD flags = 0;
			CComPtr<IMFSample> sample;
			HRESULT hr = reader->ReadSample( MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &flags, nullptr, &sample );
			if( FAILED( hr ) )
				return hr;

			if( flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED )
			{
				CComPtr<IMFMediaType> currentType;
				CHECK( reader->GetCurrentMediaType( MF_SOURCE_READER_FIRST_AUDIO_STREAM, &currentType ) );
				GUID major{}, subtype{};
				UINT32 rate = 0, channels = 0;
				CHECK( currentType->GetGUID( MF_MT_MAJOR_TYPE, &major ) );
				CHECK( currentType->GetGUID( MF_MT_SUBTYPE, &subtype ) );
				CHECK( currentType->GetUINT32( MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate ) );
				CHECK( currentType->GetUINT32( MF_MT_AUDIO_NUM_CHANNELS, &channels ) );
				if( major != MFMediaType_Audio || subtype != MFAudioFormat_Float ||
					rate != vadAudioSampleRate || channels != outputChannels )
					return E_UNEXPECTED;
			}

			if( flags & MF_SOURCE_READERF_ENDOFSTREAM )
				break;
			if( !sample )
				continue;

			CComPtr<IMFMediaBuffer> buffer;
			hr = sample->ConvertToContiguousBuffer( &buffer );
			if( FAILED( hr ) )
				return hr;
			BYTE* raw = nullptr;
			DWORD byteCount = 0;
			hr = buffer->Lock( &raw, nullptr, &byteCount );
			if( FAILED( hr ) )
				return hr;

			HRESULT writeHr = S_OK;
			if( byteCount % ( sizeof( float ) * outputChannels ) != 0 )
				writeHr = E_INVALIDARG;
			else
			{
				const float* samples = reinterpret_cast<const float*>( raw );
				const size_t sampleCount = byteCount / ( sizeof( float ) * outputChannels );
				for( size_t done = 0; done < sampleCount && SUCCEEDED( writeHr ); )
				{
					const size_t count = std::min( chunkCapacity, sampleCount - done );
					if( dataBytes > UINT32_MAX - 36ull ||
						count > ( UINT32_MAX - 36ull - dataBytes ) / sizeof( int16_t ) )
					{
						writeHr = HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
						break;
					}
					if( outputChannels == 1 )
						WhisperDesktop::VulkanCli::floatToPcm16( samples + done, count, pcm.data() );
					else
					{
						for( size_t i = 0; i < count; i++ )
							downmix[ i ] = ( samples[ ( done + i ) * 2 ] + samples[ ( done + i ) * 2 + 1 ] ) * 0.5f;
						WhisperDesktop::VulkanCli::floatToPcm16( downmix.data(), count, pcm.data() );
					}
					writeHr = file.Write( pcm.data(), (DWORD)( count * sizeof( int16_t ) ) );
					if( SUCCEEDED( writeHr ) )
					{
						dataBytes += count * sizeof( int16_t );
						totalSamples += count;
						done += count;
					}
				}
			}

			const HRESULT unlockHr = buffer->Unlock();
			if( FAILED( writeHr ) )
				return writeHr;
			if( FAILED( unlockHr ) )
				return unlockHr;

			if( expectedSamples != 0 )
				onProgress( std::min( 1.0, (double)totalSamples / (double)expectedSamples ) );
		}

		CHECK( file.Seek( 0, FILE_BEGIN ) );
		const std::vector<uint8_t> header = WhisperDesktop::VulkanCli::wavHeader( (uint32_t)dataBytes );
		CHECK( file.Write( header.data(), (DWORD)header.size() ) );
		onProgress( 1.0 );
		return S_OK;
	}
}

HRESULT TranscribeDlg::transcribeVulkan( int64_t durationTicks, CComPtr<Whisper::iAudioReader>& audioReader, CComPtr<Whisper::iAudioBuffer>& fullBuffer, CAtlFile& outputFile, eOutputFormat format )
{
	using namespace Whisper;
	using namespace WhisperDesktop;

	uint32_t magic = 0;
	{
		CAtlFile modelFile;
		DWORD got = 0;
		if( FAILED( modelFile.Create( appState.source.path, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING ) ) ||
			FAILED( modelFile.Read( &magic, 4, got ) ) || got != 4 )
		{
			transcribeArgs.vulkanSkipReason = L"could not inspect model header";
			return S_FALSE;
		}
	}
	const auto route = VulkanCli::route( magic, format == eOutputFormat::SubRipWords );
	if( route == VulkanCli::Route::Builtin )
	{
		transcribeArgs.vulkanSkipReason = format == eOutputFormat::SubRipWords ? L"word alignment uses the built-in engine" : L"unknown model header";
		return S_FALSE;
	}
	const bool gguf = route == VulkanCli::Route::Gguf;
	CString exePath;
	if( !findVulkanEngine( exePath, gguf ) )
	{
		transcribeArgs.vulkanSkipReason = gguf ? L"GGUF Vulkan engine not installed" : L"classic Vulkan engine not installed";
		return S_FALSE;
	}

	const float* const pcm = fullBuffer ? fullBuffer->getPcmMono() : nullptr;
	const size_t sampleCount = fullBuffer ? fullBuffer->countSamples() : 0;
	if( fullBuffer && ( pcm == nullptr || sampleCount == 0 ) )
	{
		transcribeArgs.errorMessage = L"The audio decoder returned an empty PCM buffer.";
		return E_FAIL;
	}
	if( transcribeArgs.useVad && !fullBuffer )
	{
		transcribeArgs.errorMessage = L"The audio buffer required for VAD is unavailable.";
		return E_FAIL;
	}

	// Silero VAD cuts out the long silences, the same way as for the built-in engine
	std::vector<VadPlan::Chunk> plan;
	std::vector<float> packed;
	const float* wavSamples = pcm;
	size_t wavCount = sampleCount;
	CString notes;
	// Kept after the VAD block: the audio check below reuses the detections
	std::vector<SpeechRegion> detectedSpeech;
	if( transcribeArgs.useVad )
	{
		std::wstring vadError;
		const HRESULT vadHr = detectSileroSpeech( transcribeArgs.pathVadModel, pcm, sampleCount, detectedSpeech, vadError, &transcribeArgs.cancelRequested );
		if( transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) || vadHr == HRESULT_FROM_WIN32( ERROR_CANCELLED ) )
			return S_OK;
		if( SUCCEEDED( vadHr ) )
		{
			plan = VadPlan::makePlan( detectedSpeech, sampleCount );
			if( VadPlan::worthUsing( plan, sampleCount ) )
			{
				packed = VadPlan::packAudio( plan, pcm );
				wavSamples = packed.data();
				wavCount = packed.size();
				notes.Format( L"\nSpeech detection skipped %.0f%% of the recording.", 100.0 * (double)( sampleCount - wavCount ) / (double)sampleCount );
			}
			else
			{
				notes = detectedSpeech.empty() ?
					L"\nNo speech was detected, the whole recording was transcribed." :
					L"\nSilence is under 10% of the recording, it was transcribed whole.";
				plan.clear();
			}
		}
		else
			notes = L"\nSpeech detection failed, the whole recording was transcribed.";
	}

	TempFolder folder;
	if( !folder.create() )
	{
		transcribeArgs.vulkanSkipReason = L"a temporary folder for the Vulkan engine could not be created";
		return S_FALSE;
	}
	const CString wavPath = folder.path + L"input.wav";
	postJobStage( transcribeStagePreparingAudio );
	HRESULT wavHr = S_OK;
	if( fullBuffer )
	{
		wavHr = writeWavFile( wavPath, wavSamples, wavCount );
		if( SUCCEEDED( wavHr ) )
			progressCallback( 0.1 );
	}
	else
		wavHr = writeWavFromReader( wavPath, audioReader, transcribeArgs.cancelRequested, durationTicks,
			[ this ]( double p ) { progressCallback( 0.1 * p ); } );
	if( FAILED( wavHr ) )
	{
		if( transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) ||
			wavHr == HRESULT_FROM_WIN32( ERROR_CANCELLED ) )
		{
			transcribeArgs.vulkanUsed = true;
			return S_OK;
		}
		transcribeArgs.vulkanSkipReason = L"the temporary audio file for the Vulkan engine could not be prepared";
		return S_FALSE;
	}
	if( transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) )
	{
		transcribeArgs.vulkanUsed = true;
		return S_OK;
	}

	VulkanCli::Options options;
	options.executable = std::wstring( (LPCWSTR)exePath );
	std::wstring modelPath, inputPath, outputPath;
	if( gguf )
	{
		// The child runs in this Unicode directory. Keep narrow CLI paths relative.
		CAtlFile list;
		if( FAILED( list.Create( folder.path + L"input.list", GENERIC_WRITE, 0, CREATE_NEW ) ) ||
			FAILED( list.Write( "input.wav\n", 10 ) ) )
		{
			transcribeArgs.vulkanSkipReason = L"cannot write GGUF batch list";
			return S_FALSE;
		}
		if( !toShortAnsiPath( appState.source.path, modelPath ) )
		{
			if( !CreateHardLinkW( folder.path + L"model.gguf", appState.source.path, nullptr ) )
			{
				transcribeArgs.vulkanSkipReason = L"model requires an ASCII alias on the temporary volume";
				return S_FALSE;
			}
			modelPath = L"model.gguf";
		}
	}
	else if( !toShortAnsiPath( appState.source.path, modelPath ) ||
		!toShortAnsiPath( wavPath, inputPath ) || !toShortAnsiPath( folder.path, outputPath ) )
	{
		transcribeArgs.vulkanSkipReason = L"a usable ASCII short path is unavailable for the model or temporary files";
		return S_FALSE;
	}
	options.model = std::move( modelPath );
	options.input = std::move( inputPath );
	options.outputPrefix = std::move( outputPath ) + L"out";
	options.language = VulkanCli::languageCode( transcribeArgs.language );
	options.translate = transcribeArgs.translate;
	options.wordLevel = ( format == eOutputFormat::SubRipWords );
	const LPCTSTR threadsSetting = gguf ? L"transcribeCppVulkanThreads" : L"whisperCppVulkanThreads";
	const LPCTSTR deviceSetting = gguf ? L"transcribeCppVulkanDevice" : L"whisperCppVulkanDevice";
	const uint32_t storedThreads = appState.dwordLoad( threadsSetting, 0u );
	options.threads = storedThreads <= 256u ? static_cast<int>( storedThreads ) : 0;
	const uint32_t storedDevice = appState.dwordLoad( deviceSetting, 0xFFFFFFFFu );
	options.device = storedDevice == 0xFFFFFFFFu ? -1 :
		( storedDevice <= 127u ? static_cast<int>( storedDevice ) : -1 );

	transcribeArgs.mediaDuration = durationTicks;

	// The two engines should not hold the model in the video memory at the same time
	postJobStage( transcribeStageLoadingVulkan );
	appState.model = nullptr;
	bool vulkanModelRestoreAttempted = false;
	HRESULT vulkanModelRestoreResult = E_PENDING;
	auto restoreVulkanModel = [&]() -> HRESULT
	{
		if( vulkanModelRestoreAttempted )
			return vulkanModelRestoreResult;
		vulkanModelRestoreAttempted = true;
		postJobStage( transcribeStageRestoringModel );
		vulkanModelRestoreResult = appState.reloadModel();
		if( FAILED( vulkanModelRestoreResult ) )
			getThreadError();
		return vulkanModelRestoreResult;
	};
	auto restoreVulkanModelOnExit = WhisperDesktop::makeScopeExit(
		[&] { (void)restoreVulkanModel(); } );

	std::uint64_t preparedFrames = 0, preparedDurationTicks = 0;
	const std::wstring preparedWavPath( (LPCWSTR)wavPath, (size_t)wavPath.GetLength() );
	const bool chunkedInput =
		SUCCEEDED( WavChunk::inspect( preparedWavPath, preparedFrames, preparedDurationTicks ) ) &&
		preparedDurationTicks > Chunking::defaultChunkTicks;

	DWORD exitCode = 0;
	HRESULT runHr = S_OK;
	HRESULT readHr = E_FAIL;
	std::deque<std::string> tail;
	std::vector<VulkanCli::Cue> oneShotCues;
	bool stopped = false;
	bool chunkStopped = false;
	HRESULT chunkHr = S_OK;
	std::vector<VulkanCli::Cue> cues;

	if( chunkedInput )
	{
		CString chunkSkipReason;
		std::vector<VulkanCli::Cue> chunkedCues;
		const std::wstring originalSource( (LPCWSTR)transcribeArgs.pathMedia, (size_t)transcribeArgs.pathMedia.GetLength() );
		const std::wstring originalModel( (LPCWSTR)appState.source.path, (size_t)appState.source.path.GetLength() );
		const std::wstring finalOutput( (LPCWSTR)transcribeArgs.pathFinalOutput, (size_t)transcribeArgs.pathFinalOutput.GetLength() );
		const std::wstring vadModel( (LPCWSTR)transcribeArgs.pathVadModel, (size_t)transcribeArgs.pathVadModel.GetLength() );
		const std::wstring executable( (LPCWSTR)exePath, (size_t)exePath.GetLength() );
		const std::wstring temporaryDirectory( (LPCWSTR)folder.path, (size_t)folder.path.GetLength() );

		VulkanChunkRunner::Request chunkRequest;
		chunkRequest.gguf = gguf;
		chunkRequest.wavPath = preparedWavPath;
		chunkRequest.sourcePath = originalSource;
		chunkRequest.modelPath = originalModel;
		chunkRequest.finalOutputPath = finalOutput;
		chunkRequest.vadModelPath = vadModel;
		chunkRequest.executablePath = executable;
		chunkRequest.workingDirectory = temporaryDirectory;
		chunkRequest.baseOptions = options;
		chunkRequest.vadPlan = plan;
		chunkRequest.vadEnabled = transcribeArgs.useVad;
		chunkRequest.outputFormat = static_cast<int>( format );
		chunkRequest.jobId = transcribeArgs.jobId;

		std::wstring chunkNotes, chunkRunnerSkipReason;
		auto runChunkProcess = []( const std::wstring& command, const std::wstring& directory,
			const VulkanCli::Options&, bool, const std::atomic<bool>& cancel, DWORD& childExitCode,
			auto&& onLine ) -> HRESULT
		{
			return ExternalProcess::runHiddenProcess( command, directory.c_str(), cancel,
				childExitCode, std::forward<decltype( onLine )>( onLine ) );
		};
		chunkHr = VulkanChunkRunner::run( chunkRequest, transcribeArgs.cancelRequested,
			resumeWorkspaceLease, resumeWorkspaceDirectory, chunkedCues, chunkNotes,
			chunkRunnerSkipReason, chunkStopped, runChunkProcess,
			[ this ]( WPARAM stage ) { postJobStage( stage == 1 ? transcribeStageVulkanRunning : stage ); },
			[ this ]( double value ) { progressCallback( value ); } );
		if( !chunkNotes.empty() )
		{
			if( !notes.IsEmpty() )
				notes += L"\n";
			notes += CString( chunkNotes.c_str() );
		}

		if( chunkHr == S_OK && !chunkStopped )
		{
			cues = std::move( chunkedCues );
			readHr = S_OK;
			runHr = S_OK;
			exitCode = 0;
		}
		else if( chunkHr == S_FALSE )
			transcribeArgs.vulkanSkipReason = CString( chunkRunnerSkipReason.c_str() );
	}
	else
	{
		VulkanEngineProcess::Services processServices;
		processServices.runProcess = [](
			const std::wstring& command,
			const std::wstring& directory,
			const CancellationToken& cancellation,
			std::uint32_t& childExitCode,
			const VulkanEngineProcess::LineHandler& onLine ) -> std::int32_t
		{
			const std::atomic<bool>* cancelFlag = cancellation.nativeFlag();
			if( cancelFlag == nullptr )
				return static_cast<std::int32_t>( E_POINTER );
			DWORD nativeExitCode = 0;
			const HRESULT processHr = ExternalProcess::runHiddenProcess(
				command, directory.c_str(), *cancelFlag, nativeExitCode, onLine );
			childExitCode = static_cast<std::uint32_t>( nativeExitCode );
			return static_cast<std::int32_t>( processHr );
		};
		processServices.readOutput = []( const std::wstring& path, std::string& contents ) -> std::int32_t
		{
			return static_cast<std::int32_t>( readWholeFile( CString( path.c_str() ), contents ) );
		};
		processServices.onRunning = [ this ] { postJobStage( transcribeStageVulkanRunning ); };
		processServices.onProgress = [ this ]( double fraction ) { progressCallback( fraction ); };

		const CancellationToken cancellation( transcribeArgs.cancelRequested );
		VulkanEngineProcess::Request processRequest;
		processRequest.options = options;
		processRequest.workingDirectory.assign( (LPCWSTR)folder.path,
			static_cast<std::size_t>( folder.path.GetLength() ) );
		VulkanEngineProcess::Result processResult;
		if( gguf )
		{
			processResult = TranscribeCppVulkanEngine::run(
				processRequest, cancellation, processServices );
		}
		else
		{
			const CString resultPath = folder.path + L"out.srt";
			processRequest.outputPath.assign( (LPCWSTR)resultPath,
				static_cast<std::size_t>( resultPath.GetLength() ) );
			processResult = ClassicVulkanEngine::run(
				std::move( processRequest ), cancellation, processServices );
		}
		runHr = static_cast<HRESULT>( processResult.processCode );
		exitCode = static_cast<DWORD>( processResult.exitCode );
		readHr = static_cast<HRESULT>( processResult.outputCode );
		tail = std::move( processResult.diagnosticTail );
		oneShotCues = std::move( processResult.cues );
		stopped = processResult.cancelled;
	}

	// Restore the model before audio verification or the built-in fallback.
	const HRESULT reloadHr = restoreVulkanModel();
	restoreVulkanModelOnExit.dismiss();
	if( FAILED( reloadHr ) )
		return reloadHr;

	if( chunkStopped || stopped || transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) )
	{
		transcribeArgs.vulkanUsed = true;
		transcribeArgs.vadNote = notes;
		transcribeArgs.vadNote.Trim();
		return S_OK;
	}
	if( chunkedInput && chunkHr != S_OK )
		return chunkHr;
	if( !chunkedInput && SUCCEEDED( readHr ) )
		cues = std::move( oneShotCues );
	// With the audio check on, repeats are verified against the audio further down, and only what cannot be
	// repaired goes back to the built-in engine. Registry value audioVerify = 0 restores the text-only rule.
	const bool verifyAudio = appState.dwordLoad( L"audioVerify", 1u ) != 0;
	if( ( !verifyAudio && VulkanCli::repeating( cues ) ) || ( cues.empty() && exitCode == 0 && runHr == S_OK ) )
	{
		transcribeArgs.vulkanSkipReason = cues.empty() ? L"missing or invalid Vulkan segments" : L"repeating Vulkan subtitles";
		return S_FALSE;
	}
	if( FAILED( readHr ) )
	{
		CString reason;
		if( !tail.empty() )
			reason = CString( CA2W( tail.back().c_str(), CP_UTF8 ) );
		if( FAILED( runHr ) )
			transcribeArgs.vulkanSkipReason.Format( L"the Vulkan tool could not be started (error 0x%08X)", (unsigned)runHr );
		else
			transcribeArgs.vulkanSkipReason.Format( L"the Vulkan engine failed (exit code %u)", (unsigned)exitCode );
		if( !reason.IsEmpty() )
		{
			transcribeArgs.vulkanSkipReason += L": ";
			transcribeArgs.vulkanSkipReason += reason;
		}
		return S_FALSE;
	}

	const uint64_t sourceTicks = fullBuffer ? (uint64_t)sampleCount * 10'000'000ULL / vadAudioSampleRate : (uint64_t)durationTicks;
	if( !plan.empty() )
		VulkanCli::remapCues( cues, plan, sourceTicks );

	if( verifyAudio )
	{
		using namespace WhisperDesktop::AudioVerify;
		// The text-only pre-scan must run before reading the temporary WAV into memory.
		const auto suspects = findSuspects( cues, nullptr, sourceTicks );
		if( !suspects.empty() )
		{
			// Without VAD the temporary WAV file is the recording itself.
			std::vector<float> wavPcm;
			const float* auditPcm = pcm;
			size_t auditSamples = sampleCount;
			if( auditPcm == nullptr || auditSamples == 0 )
			{
				if( SUCCEEDED( readWavSamples( wavPath, wavPcm ) ) && !wavPcm.empty() )
				{
					auditPcm = wavPcm.data();
					auditSamples = wavPcm.size();
				}
			}

			if( auditPcm != nullptr && auditSamples > 0 )
			{
				postJobStage( transcribeStageVerifyingAudio );
				const auto report = auditCues( cues, auditPcm, auditSamples, appState.model, transcribeArgs.language,
					transcribeArgs.translate, transcribeArgs.cancelRequested, &detectedSpeech );
				if( report.cancelled || transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) )
				{
					transcribeArgs.vulkanUsed = true;
					return S_OK;
				}
				appendAudioReviewReport( transcribeArgs.audioReviewItems, transcribeArgs.audioReviewFolder,
					transcribeArgs.jobId, report, auditPcm, auditSamples );
				if( ( report.tooBroken || report.decoderUnavailable || report.unresolved ) && VulkanCli::repeating( cues ) )
				{
					// Nothing could be checked, and the text does repeat: the whole file goes to the built-in engine as before.
					transcribeArgs.vulkanSkipReason = report.tooBroken ? L"repeating Vulkan subtitles, too many to repair from the audio" :
						L"repeating Vulkan subtitles, which could not be re-decoded from the audio";
					return S_FALSE;
				}
				const std::string summary = report.summary();
				if( !summary.empty() )
				{
					notes += L"\n";
					notes += CString( CA2W( summary.c_str(), CP_UTF8 ) );
				}
				appendAuditWriteWarning( notes, writeAuditReport( transcribeArgs.pathOutput, report ) );
			}
			else
			{
				Report skipped;
				skipped.audioNotChecked = true;
				skipped.statusReason = "the temporary source audio could not be loaded";
				const std::string summary = skipped.summary();
				appendAudioReviewReport( transcribeArgs.audioReviewItems, transcribeArgs.audioReviewFolder,
					transcribeArgs.jobId, skipped, nullptr, 0 );
				if( !notes.IsEmpty() ) notes += L"\n";
				notes += CString( CA2W( summary.c_str(), CP_UTF8 ) );
				appendAuditWriteWarning( notes, writeAuditReport( transcribeArgs.pathOutput, skipped ) );
				if( VulkanCli::repeating( cues ) )
				{
					transcribeArgs.vulkanSkipReason = L"repeating Vulkan subtitles, and the audio is unavailable to check them";
					return S_FALSE;
				}
			}
		}
	}

	transcribeArgs.outputUnits = cues.size();
	transcribeArgs.mediaDuration = durationTicks;
	transcribeArgs.vulkanUsed = true;
	transcribeArgs.vadNote = notes;
	transcribeArgs.vadNote.Trim();

	switch( format )
	{
	case eOutputFormat::Text:
		return writeTranscriptModelCues( cues.data(), cues.size(), outputFile,
			TranscriptSerializer::Format::Text );
	case eOutputFormat::TextTimestamps:
		return writeTranscriptModelCues( cues.data(), cues.size(), outputFile,
			TranscriptSerializer::Format::TextTimestamps );
	case eOutputFormat::SubRip:
	case eOutputFormat::SubRipWords:
		return writeTranscriptModelCues( cues.data(), cues.size(), outputFile,
			TranscriptSerializer::Format::SubRip );
	case eOutputFormat::WebVTT:
		return writeTranscriptModelCues( cues.data(), cues.size(), outputFile,
			TranscriptSerializer::Format::WebVtt );
	default: return E_FAIL;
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

HRESULT TranscribeDlg::transcribeCrispAsr( CComPtr<Whisper::iAudioReader>& audioReader, CAtlFile& outputFile, eOutputFormat format )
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
	HRESULT wavHr=writeWavFromReader(wav,audioReader,transcribeArgs.cancelRequested,duration,
		[this](double p){progressCallback(0.12*p);});
	if(transcribeArgs.cancelRequested.load(std::memory_order_relaxed)||wavHr==HRESULT_FROM_WIN32(ERROR_CANCELLED))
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
			WhisperDesktop::CancellationToken( transcribeArgs.cancelRequested ),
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

HRESULT TranscribeDlg::transcribe( CAtlFile& outputFile )
{
	transcribeArgs.outputUnits = 0;
	transcribeArgs.startTime = GetTickCount64();
	clearLastError();
	transcribeArgs.errorMessage = L"";
	transcribeArgs.mediaDuration = 0;
	transcribeArgs.vadNote = L"";
	transcribeArgs.vulkanUsed = false;
	transcribeArgs.crispAsrUsed = false;
	transcribeArgs.vulkanSkipReason = L"";
	transcribeArgs.plannedEngine = L"";
	transcribeArgs.progressTicks = 0;

	using namespace Whisper;
	const eOutputFormat format = transcribeArgs.format;
	CComPtr<iAudioReader> reader;
	CComPtr<iAudioBuffer> fullBuffer;

	CHECK_EX( appState.mediaFoundation->openAudioFile( transcribeArgs.pathMedia, false, &reader ) );
	if( transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) )
		return S_OK;

	if( !transcribeArgs.useCrispAsr && ( transcribeArgs.useVad || format == eOutputFormat::SubRipWords ) )
	{
		CHECK_EX( appState.mediaFoundation->loadAudioFile( transcribeArgs.pathMedia, false, &fullBuffer ) );
		if( transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) )
			return S_OK;
	}

	transcribeArgs.resultFlags = eResultFlags::Timestamps | eResultFlags::Tokens;

	WhisperDesktop::EngineRequest engineRequest;
	engineRequest.choice = transcribeArgs.engineChoice;
	engineRequest.useCrispAsr = transcribeArgs.useCrispAsr;
	engineRequest.useVulkan = transcribeArgs.useVulkan;
	engineRequest.hasWhisperModel = !appState.source.path.IsEmpty();
	engineRequest.hasOutput = format != eOutputFormat::None;
	engineRequest.wordTimestamps = format == eOutputFormat::SubRipWords;
	int64_t durationTicks = 0;
	const HRESULT durationHr = reader->getDuration( durationTicks );
	engineRequest.durationKnown = SUCCEEDED( durationHr ) && durationTicks >= 0;
	engineRequest.durationTicks = engineRequest.durationKnown ? static_cast<std::uint64_t>( durationTicks ) : 0;
	if( engineRequest.useVulkan )
	{
		engineRequest.modelFormat = inspectWhisperModelFormat( appState.source.path );
		CString classicVulkanExe, ggufVulkanExe, classicReason, ggufReason;
		engineRequest.hasClassicVulkan = findVulkanEngine( classicVulkanExe, false, &classicReason );
		engineRequest.hasGgufVulkan = findVulkanEngine( ggufVulkanExe, true, &ggufReason );
		if( engineRequest.modelFormat == WhisperDesktop::ModelFormat::Gguf && !ggufReason.IsEmpty() )
			transcribeArgs.vulkanSkipReason = ggufReason;
		else if( engineRequest.modelFormat == WhisperDesktop::ModelFormat::ClassicGgml && !classicReason.IsEmpty() )
			transcribeArgs.vulkanSkipReason = classicReason;
	}
	const WhisperDesktop::EnginePlan enginePlan = WhisperDesktop::planEngine( engineRequest );
	transcribeArgs.plannedEngine = CA2W( WhisperDesktop::engineName( enginePlan.selected ), CP_UTF8 );
	if( enginePlan.fallback != WhisperDesktop::EngineFallback::None && transcribeArgs.vulkanSkipReason.IsEmpty() )
		transcribeArgs.vulkanSkipReason = CA2W( WhisperDesktop::engineFallbackReason( enginePlan.fallback ), CP_UTF8 );
	postJobStage( transcribeStageEnginePlanned );
	if( enginePlan.fallback != WhisperDesktop::EngineFallback::None &&
		!enginePlan.allowBuiltinFallback )
	{
		transcribeArgs.errorMessage = L"The selected engine cannot run this job: ";
		transcribeArgs.errorMessage += CA2W( WhisperDesktop::engineFallbackReason( enginePlan.fallback ), CP_UTF8 );
		return HRESULT_FROM_WIN32( ERROR_NOT_SUPPORTED );
	}


	// The engine adapter registry invokes the chosen external engine once.
	WhisperDesktop::CallbackEngineAdapter builtinAdapter( WhisperDesktop::EngineKind::BuiltinWhisper,
		[ & ]() -> std::int32_t { return static_cast<std::int32_t>( transcribeBuiltin( reader, fullBuffer, outputFile, format ) ); } );
	WhisperDesktop::CallbackEngineAdapter classicAdapter( WhisperDesktop::EngineKind::WhisperCppVulkan,
		[ & ]() -> std::int32_t { return static_cast<std::int32_t>( transcribeVulkan( durationTicks, reader, fullBuffer, outputFile, format ) ); } );
	WhisperDesktop::CallbackEngineAdapter ggufAdapter( WhisperDesktop::EngineKind::TranscribeCppVulkan,
		[ & ]() -> std::int32_t { return static_cast<std::int32_t>( transcribeVulkan( durationTicks, reader, fullBuffer, outputFile, format ) ); } );
	WhisperDesktop::CallbackEngineAdapter crispAdapter( WhisperDesktop::EngineKind::CrispAsr,
		[ & ]() -> std::int32_t { return static_cast<std::int32_t>( transcribeCrispAsr( reader, outputFile, format ) ); } );

	WhisperDesktop::EngineAdapterRegistry adapters;
	if( !adapters.add( builtinAdapter ) || !adapters.add( classicAdapter ) ||
		!adapters.add( ggufAdapter ) || !adapters.add( crispAdapter ) )
		return E_UNEXPECTED;
	const WhisperDesktop::EngineInvocation invocation{ transcribeArgs.jobId,
		WhisperDesktop::CancellationToken( transcribeArgs.cancelRequested ), enginePlan };
	const WhisperDesktop::EngineResult engineResult = WhisperDesktop::EngineDispatch::dispatch(
		adapters, invocation, fullBuffer != nullptr,
		[&]() -> std::int32_t
		{
			reader.Release();
			return static_cast<std::int32_t>(
				appState.mediaFoundation->openAudioFile( transcribeArgs.pathMedia, false, &reader ) );
		} );

	if( engineResult.status == WhisperDesktop::EngineRunStatus::Cancelled )
		return S_OK;
	if( engineResult.status == WhisperDesktop::EngineRunStatus::Unsupported &&
		!enginePlan.allowBuiltinFallback )
	{
		transcribeArgs.errorMessage = L"The selected engine declined this input.";
		if( !transcribeArgs.vulkanSkipReason.IsEmpty() )
		{
			transcribeArgs.errorMessage += L" ";
			transcribeArgs.errorMessage += transcribeArgs.vulkanSkipReason;
		}
		return HRESULT_FROM_WIN32( ERROR_NOT_SUPPORTED );
	}
	return static_cast<HRESULT>( engineResult.nativeCode );

}

HRESULT TranscribeDlg::transcribeBuiltin( CComPtr<Whisper::iAudioReader>& reader,
	CComPtr<Whisper::iAudioBuffer>& fullBuffer, CAtlFile& outputFile, eOutputFormat format )
{
	using namespace Whisper;
	postJobStage( transcribeStageBuiltin );
	CHECK_EX( appState.reloadModel() );
	CComPtr<iContext> context;
	CHECK_EX( appState.model->createContext( &context ) );

	sFullParams fullParams;
	const WhisperDesktop::BuiltinWhisperParams::Configuration fullParamsConfig{
		transcribeArgs.language,
		transcribeArgs.translate,
		format == eOutputFormat::SubRipWords,
		&newSegmentCallbackStatic,
		static_cast<WhisperDesktop::IEngineExecutionEvents*>( activeExecutionContext.get() ),
		&encoderBeginCallback,
		static_cast<WhisperDesktop::IEngineExecutionEvents*>( activeExecutionContext.get() )
	};
	CHECK_EX( context->fullDefaultParams( eSamplingStrategy::Greedy, &fullParams ) );
	if( transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) )
		return S_OK;
	WhisperDesktop::BuiltinWhisperParams::apply( fullParams, fullParamsConfig );

	auto resetContext = [ & ]() -> HRESULT
	{
		// A fresh context forgets the state of the failed attempt
		context.Release();
		CHECK_EX( appState.model->createContext( &context ) );
		CHECK_EX( context->fullDefaultParams( eSamplingStrategy::Greedy, &fullParams ) );
		WhisperDesktop::BuiltinWhisperParams::apply( fullParams, fullParamsConfig );
		return S_OK;
	};

	// Optional audio check of the finished subtitles (registry value audioVerify, on by default). The word
	// level format keeps its own timing and is not touched. A repaired list replaces `segments` / `length`;
	// the text lives in auditedCues until the output is written.
	const bool verifyAudio = format != eOutputFormat::SubRipWords && format != eOutputFormat::None &&
		appState.dwordLoad( L"audioVerify", 1u ) != 0;
	std::vector<WhisperDesktop::VulkanCli::Cue> auditedCues;
	std::vector<sSegment> auditedSegments;
	auto auditResult = [ & ]( const sSegment*& segments, size_t& length, const float* pcm, size_t samples,
		const std::vector<WhisperDesktop::SpeechRegion>* speech )
	{
		using namespace WhisperDesktop::AudioVerify;
		if( !verifyAudio || length == 0 || transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) )
			return;

		std::vector<WhisperDesktop::VulkanCli::Cue> cues( length );
		for( size_t i = 0; i < length; i++ )
		{
			cues[ i ].begin = segments[ i ].time.begin.ticks;
			cues[ i ].end = segments[ i ].time.end.ticks;
			cues[ i ].text = segments[ i ].text ? segments[ i ].text : "";
		}

		// Most runs contain no suspicious text. Avoid decoding the entire source again
		// unless the inexpensive text-only scan finds a candidate that needs audio evidence.
		const uint64_t durationTicks = transcribeArgs.mediaDuration > 0 ? (uint64_t)transcribeArgs.mediaDuration : 0;
		if( findSuspects( cues, nullptr, durationTicks ).empty() )
			return;

		CComPtr<iAudioBuffer> loaded;
		if( pcm == nullptr || samples == 0 )
		{
			if( FAILED( appState.mediaFoundation->loadAudioFile( transcribeArgs.pathMedia, false, &loaded ) ) ||
				!loaded || !loaded->getPcmMono() || !loaded->countSamples() )
			{
				Report skipped;
				skipped.audioNotChecked = true;
				skipped.statusReason = "the source audio could not be loaded";
				const std::string summary = skipped.summary();
				if( !transcribeArgs.vadNote.IsEmpty() ) transcribeArgs.vadNote += L"\n";
				transcribeArgs.vadNote += CString( CA2W( summary.c_str(), CP_UTF8 ) );
				appendAuditWriteWarning( transcribeArgs.vadNote, writeAuditReport( transcribeArgs.pathOutput, skipped ) );
				return;
			}
			pcm = loaded->getPcmMono();
			samples = loaded->countSamples();
		}
		if( pcm == nullptr || samples == 0 )
		{
			Report skipped;
			skipped.audioNotChecked = true;
			skipped.statusReason = "the source audio decoder returned no samples";
			const std::string summary = skipped.summary();
			appendAudioReviewReport( transcribeArgs.audioReviewItems, transcribeArgs.audioReviewFolder,
				transcribeArgs.jobId, skipped, nullptr, 0 );
			if( !transcribeArgs.vadNote.IsEmpty() ) transcribeArgs.vadNote += L"\n";
			transcribeArgs.vadNote += CString( CA2W( summary.c_str(), CP_UTF8 ) );
			appendAuditWriteWarning( transcribeArgs.vadNote, writeAuditReport( transcribeArgs.pathOutput, skipped ) );
			return;
		}

		postJobStage( transcribeStageVerifyingAudio );
		const auto report = auditCues( cues, pcm, samples, appState.model, transcribeArgs.language,
			transcribeArgs.translate, transcribeArgs.cancelRequested, speech );
		appendAudioReviewReport( transcribeArgs.audioReviewItems, transcribeArgs.audioReviewFolder,
			transcribeArgs.jobId, report, pcm, samples );
		const std::string summary = report.summary();
		if( !summary.empty() )
		{
			if( !transcribeArgs.vadNote.IsEmpty() )
				transcribeArgs.vadNote += L"\n";
			transcribeArgs.vadNote += CString( CA2W( summary.c_str(), CP_UTF8 ) );
		}
		appendAuditWriteWarning( transcribeArgs.vadNote, writeAuditReport( transcribeArgs.pathOutput, report ) );
		if( report.cancelled || !report.changed() )
			return;
		auditedCues = std::move( cues );
		auditedSegments.assign( auditedCues.size(), sSegment{} );
		for( size_t i = 0; i < auditedCues.size(); i++ )
		{
			auditedSegments[ i ].text = auditedCues[ i ].text.c_str();
			auditedSegments[ i ].time.begin.ticks = auditedCues[ i ].begin;
			auditedSegments[ i ].time.end.ticks = auditedCues[ i ].end;
		}
		segments = auditedSegments.data();
		length = auditedSegments.size();
	};


	if( transcribeArgs.useVad )
	{
		const float* const pcm = fullBuffer->getPcmMono();
		const size_t sampleCount = fullBuffer->countSamples();
		if( pcm == nullptr || sampleCount == 0 )
		{
			transcribeArgs.errorMessage = L"The audio decoder returned an empty PCM buffer.";
			return E_FAIL;
		}

		std::vector<WhisperDesktop::SpeechRegion> detectedSpeech;
		std::wstring vadError;
		const HRESULT vadHr = WhisperDesktop::detectSileroSpeech(
			transcribeArgs.pathVadModel, pcm, sampleCount, detectedSpeech, vadError,
			&transcribeArgs.cancelRequested );
		const auto detectionDecision = WhisperDesktop::BuiltinVadPolicy::afterDetection(
			transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) ||
				vadHr == HRESULT_FROM_WIN32( ERROR_CANCELLED ),
			!FAILED( vadHr ) );
		if( detectionDecision.action == WhisperDesktop::BuiltinVadPolicy::Action::Cancelled )
			return S_OK;
		if( detectionDecision.reason == WhisperDesktop::BuiltinVadPolicy::Reason::DetectionFailed )
		{
			// VAD is advisory only: transcribe the original recording, and tell the user
			transcribeArgs.vadNote = L"Speech detection failed, the whole recording was transcribed";
			if( !vadError.empty() )
			{
				transcribeArgs.vadNote += L": ";
				transcribeArgs.vadNote += vadError.c_str();
			}
			goto fullFileTranscription;
		}
		// Cut out only the long silences and transcribe everything else in one pass. A single run
		// keeps the context between sentences, fills every 30 second window, and a short word
		// the detector missed stays inside the padding around its neighbours.
		const std::vector<WhisperDesktop::VadPlan::Chunk> plan = WhisperDesktop::VadPlan::makePlan( detectedSpeech, sampleCount );
		const auto planDecision = WhisperDesktop::BuiltinVadPolicy::afterPlan(
			!detectedSpeech.empty(), WhisperDesktop::VadPlan::worthUsing( plan, sampleCount ) );
		if( planDecision.reason == WhisperDesktop::BuiltinVadPolicy::Reason::NoSpeechDetected )
		{
			transcribeArgs.vadNote = L"No speech was detected, the whole recording was transcribed";
			goto fullFileTranscription;
		}
		if( planDecision.reason == WhisperDesktop::BuiltinVadPolicy::Reason::SavingsTooSmall )
		{
			transcribeArgs.vadNote = L"Silence is under 10% of the recording, it was transcribed whole";
			goto fullFileTranscription;
		}

		const std::vector<float> packed = WhisperDesktop::VadPlan::packAudio( plan, pcm );
		CComPtr<iAudioBuffer> speechBuffer;
		CHECK_EX( WhisperDesktop::BuiltinWhisperAudioBuffer::create( packed.data(), packed.size(), 0, speechBuffer ) );

		transcribeArgs.progressTicks = (uint64_t)packed.size() * 10'000'000ULL / vadAudioSampleRate;
		const HRESULT runHr = context->runFull( fullParams, speechBuffer );
		transcribeArgs.progressTicks = 0;
		const auto packedRunDecision = WhisperDesktop::BuiltinVadPolicy::afterPackedRun(
			transcribeArgs.cancelRequested.load( std::memory_order_relaxed ),
			runHr != S_FALSE && SUCCEEDED( runHr ) );
		if( packedRunDecision.reason == WhisperDesktop::BuiltinVadPolicy::Reason::Cancelled )
			return S_OK;
		if( packedRunDecision.reason == WhisperDesktop::BuiltinVadPolicy::Reason::PackedTranscriptionFailed )
		{
			transcribeArgs.vadNote = L"Transcribing the speech parts failed, the whole recording was transcribed";
			CHECK_EX( resetContext() );
			goto fullFileTranscription;
		}

		CComPtr<iTranscribeResult> part;
		CHECK_EX( context->getResults( transcribeArgs.resultFlags | eResultFlags::NewObject, &part ) );
		sTranscribeLength partLength{};
		CHECK_EX( part->getSize( partLength ) );
		const bool stopped = transcribeArgs.cancelRequested.load( std::memory_order_relaxed );
		const auto packedResultDecision = WhisperDesktop::BuiltinVadPolicy::afterPackedResult(
			stopped, partLength.countSegments > 0 );
		if( packedResultDecision.reason == WhisperDesktop::BuiltinVadPolicy::Reason::NoWordsInPackedAudio )
		{
			// Silero may select music or noise but no words
			transcribeArgs.vadNote = L"No words were found in the speech parts, the whole recording was transcribed";
			CHECK_EX( resetContext() );
			goto fullFileTranscription;
		}

		// The result is on the packed timeline, move the times back to the original one
		std::vector<sSegment> allSegments;
		std::vector<sToken> allTokens;
		if( partLength.countSegments > 0 )
			allSegments.assign( part->getSegments(), part->getSegments() + partLength.countSegments );
		if( partLength.countTokens > 0 && part->getTokens() != nullptr )
			allTokens.assign( part->getTokens(), part->getTokens() + partLength.countTokens );

		const uint64_t sourceDurationTicks = (uint64_t)sampleCount * 10'000'000ULL / vadAudioSampleRate;
		WhisperDesktop::BuiltinVadTimeline::remapSegments( allSegments, plan, sourceDurationTicks );
		WhisperDesktop::BuiltinVadTimeline::remapTokens( allTokens, plan, sourceDurationTicks );

		const size_t removed = sampleCount - std::min( sampleCount, WhisperDesktop::VadPlan::packedLength( plan ) );
		transcribeArgs.vadNote.Format( L"Speech detection skipped %.0f%% of the recording (silences over 2 seconds)", 100.0 * (double)removed / (double)sampleCount );

		const sTimeInterval* packedUncertain = nullptr;
		uint32_t packedUncertainCount = 0;
		CHECK_EX( context->getUncertainIntervals( packedUncertain, packedUncertainCount ) );
		std::vector<sTimeInterval> sourceUncertain;
		sourceUncertain.resize( packedUncertainCount );
		for( uint32_t i = 0; i < packedUncertainCount; ++i ) sourceUncertain[ i ] = packedUncertain[ i ];
		WhisperDesktop::BuiltinVadTimeline::remapIntervals( sourceUncertain, plan, sourceDurationTicks );
		appendUncertainIntervalsNote( transcribeArgs.vadNote,
			sourceUncertain.empty() ? nullptr : sourceUncertain.data(),
			static_cast<uint32_t>( sourceUncertain.size() ) );
		appendUncertainReviewIntervals( transcribeArgs.audioReviewItems, transcribeArgs.audioReviewFolder,
			transcribeArgs.jobId, sourceUncertain.empty() ? nullptr : sourceUncertain.data(),
			static_cast<uint32_t>( sourceUncertain.size() ), pcm, sampleCount );

		CHECK_EX( reader->getDuration( transcribeArgs.mediaDuration ) );
		CHECK_EX( context->timingsPrint() );
		if( format == eOutputFormat::None )
			return S_OK;

		const sSegment* outSegments = allSegments.data();
		size_t outCount = allSegments.size();
		auditResult( outSegments, outCount, pcm, sampleCount, &detectedSpeech );
		transcribeArgs.outputUnits = format == eOutputFormat::SubRipWords ? allSegments.size() : outCount;

		switch( format )
		{
		case eOutputFormat::Text: return writeTextFile( outSegments, outCount, outputFile, false );
		case eOutputFormat::TextTimestamps: return writeTextFile( outSegments, outCount, outputFile, true );
		case eOutputFormat::SubRip: return writeSubRip( outSegments, outCount, outputFile );
		case eOutputFormat::SubRipWords: return writeSubRipWords( allSegments.data(), allSegments.size(), allTokens.data(), outputFile );
		case eOutputFormat::WebVTT: return writeWebVTT( outSegments, outCount, outputFile );
		default: return E_FAIL;
		}
	}

fullFileTranscription:
	// VAD is only an optional accelerator. This original full-file Whisper path
	// remains the authority whenever VAD returns no reliable transcription.
	sProgressSink progressSink{ &progressCallbackStatic, static_cast<WhisperDesktop::IEngineExecutionEvents*>( activeExecutionContext.get() ) };
	HRESULT transcriptionHr = S_OK;
	if( format == eOutputFormat::SubRipWords )
	{
		// runFull() has no progress sink, the segment callback reports the progress instead
		transcribeArgs.progressTicks = (uint64_t)fullBuffer->countSamples() * 10'000'000ULL / vadAudioSampleRate;
		transcriptionHr = context->runFull( fullParams, fullBuffer );
		transcribeArgs.progressTicks = 0;
	}
	else
		transcriptionHr = context->runStreamed( fullParams, progressSink, reader );
	if( transcriptionHr == S_FALSE )
	{
		transcribeArgs.errorMessage = L"Whisper could not process this audio interval because it is shorter than one second.";
		return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
	}
	if( FAILED( transcriptionHr ) )
	{
		getThreadError();
		return transcriptionHr;
	}

	const sTimeInterval* uncertainIntervals = nullptr;
	uint32_t uncertainCount = 0;
	CHECK_EX( context->getUncertainIntervals( uncertainIntervals, uncertainCount ) );
	appendUncertainIntervalsNote( transcribeArgs.vadNote, uncertainIntervals, uncertainCount );
	appendUncertainReviewIntervals( transcribeArgs.audioReviewItems, transcribeArgs.audioReviewFolder,
		transcribeArgs.jobId, uncertainIntervals, uncertainCount,
		fullBuffer ? fullBuffer->getPcmMono() : nullptr,
		fullBuffer ? fullBuffer->countSamples() : 0 );

	CHECK_EX( reader->getDuration( transcribeArgs.mediaDuration ) );
	CHECK_EX( context->timingsPrint() );
	if( format == eOutputFormat::None )
		return S_OK;

	CComPtr<iTranscribeResult> result;
	CHECK_EX( context->getResults( transcribeArgs.resultFlags, &result ) );
	sTranscribeLength len{};
	CHECK_EX( result->getSize( len ) );
	const sSegment* const segments = result->getSegments();

	const sSegment* outSegments = segments;
	size_t outCount = len.countSegments;
	auditResult( outSegments, outCount, fullBuffer ? fullBuffer->getPcmMono() : nullptr, fullBuffer ? fullBuffer->countSamples() : 0, nullptr );
	transcribeArgs.outputUnits = format == eOutputFormat::SubRipWords ? len.countSegments : outCount;

	switch( format )
	{
	case eOutputFormat::Text: return writeTextFile( outSegments, outCount, outputFile, false );
	case eOutputFormat::TextTimestamps: return writeTextFile( outSegments, outCount, outputFile, true );
	case eOutputFormat::SubRip: return writeSubRip( outSegments, outCount, outputFile );
	case eOutputFormat::SubRipWords: return writeSubRipWords( segments, len.countSegments, result->getTokens(), outputFile );
	case eOutputFormat::WebVTT: return writeWebVTT( outSegments, outCount, outputFile );
	default: return E_FAIL;
	}
}
#undef CHECK_EX

inline HRESULT TranscribeDlg::progressCallback( double p ) noexcept
{
	constexpr double mul = progressMaxInteger;
	int pos = lround( mul * p );
	progressBar.PostMessage( PBM_SETPOS, pos, 0 );
	return S_OK;
}

HRESULT __cdecl TranscribeDlg::progressCallbackStatic( double p, Whisper::iContext* ctx, void* pv ) noexcept
{
	auto* events = static_cast<WhisperDesktop::IEngineExecutionEvents*>( pv );
	if( events == nullptr )
		return E_POINTER;
	return static_cast<HRESULT>( events->onProgress( p ) );
}

namespace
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


namespace
{
	HRESULT writeSegmentCues(
		const Whisper::sSegment* segments, size_t length, CAtlFile& file,
		WhisperDesktop::TranscriptSerializer::Format format )
	{
		using WhisperDesktop::TranscriptSerializer::CueView;
		if( length != 0 && segments == nullptr )
			return E_POINTER;

		HRESULT writeResult = S_OK;
		const bool complete = WhisperDesktop::TranscriptSerializer::writeSegments(
			segments, length, format,
			[&]( std::string_view bytes ) -> bool
			{
				if( bytes.empty() )
					return true;
				if( bytes.size() > MAXDWORD )
				{
					writeResult = HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
					return false;
				}
				writeResult = file.Write( bytes.data(), static_cast<DWORD>( bytes.size() ) );
				return SUCCEEDED( writeResult );
			} );
		if( !complete )
			return FAILED( writeResult ) ? writeResult : E_INVALIDARG;
		return S_OK;
	}

	HRESULT writeTranscriptModelCues(
		const WhisperDesktop::TranscriptModel::Cue* cues, size_t length, CAtlFile& file,
		WhisperDesktop::TranscriptSerializer::Format format )
	{
		if( length != 0 && cues == nullptr )
			return E_POINTER;

		HRESULT writeResult = S_OK;
		bool complete = false;
		try
		{
			complete = WhisperDesktop::TranscriptSerializer::writeModel(
				cues, length, format,
				[&]( std::string_view bytes ) -> bool
				{
					if( bytes.empty() )
						return true;
					if( bytes.size() > MAXDWORD )
					{
						writeResult = HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
						return false;
					}
					writeResult = file.Write( bytes.data(), static_cast<DWORD>( bytes.size() ) );
					return SUCCEEDED( writeResult );
				} );
		}
		catch( const std::bad_alloc& )
		{
			return E_OUTOFMEMORY;
		}
		catch( ... )
		{
			return E_FAIL;
		}

		if( !complete )
			return FAILED( writeResult ) ? writeResult : E_INVALIDARG;
		return S_OK;
	}
}

HRESULT TranscribeDlg::writeTextFile( const sSegment* const segments, const size_t length, CAtlFile& file, bool timestamps )
{
	return writeSegmentCues( segments, length, file, timestamps
		? WhisperDesktop::TranscriptSerializer::Format::TextTimestamps
		: WhisperDesktop::TranscriptSerializer::Format::Text );
}

HRESULT TranscribeDlg::writeSubRip( const sSegment* const segments, const size_t length, CAtlFile& file )
{
	return writeSegmentCues(
		segments, length, file, WhisperDesktop::TranscriptSerializer::Format::SubRip );
}

HRESULT TranscribeDlg::writeSubRipWords( const sSegment* const segments, const size_t length, const Whisper::sToken* const tokens, CAtlFile& file )
{
	using namespace Whisper;
	CHECK( writeUtf8Bom( file ) );
	uint32_t cue = 0;
	for( size_t i = 0; i < length; i++ )
	{
		const sSegment& seg = segments[ i ];
		CStringA wordText;
		const sToken* wordFirst = nullptr;
		const sToken* wordLast = nullptr;
		uint64_t totalFallbackWeight = 0;
		for( uint32_t j = 0; j < seg.countTokens; j++ )
		{
			const sToken& token = tokens[ seg.firstToken + j ];
			if( ( token.flags & eTokenFlags::Special ) || nullptr == token.text ) continue;
			const uint64_t weight = WhisperDesktop::Dtw::fallbackTokenWeight( token.vlen, token.text );
			if( weight > UINT64_MAX - totalFallbackWeight )
				totalFallbackWeight = UINT64_MAX;
			else
				totalFallbackWeight += weight;
		}
		if( 0 == totalFallbackWeight )
			totalFallbackWeight = 1;

		uint64_t wordFallbackOffset = 0;
		uint64_t wordFallbackWeight = 0;
		auto emitWord = [&]() -> HRESULT
		{
			if( nullptr == wordFirst || nullptr == wordLast || wordText.IsEmpty() ) return S_OK;
			const uint64_t weight = wordFallbackWeight ? wordFallbackWeight : 1;
			WhisperDesktop::Dtw::WordInterval interval;
			if( WhisperDesktop::Dtw::resolveWordIntervalPreservingText(
				wordFirst->timeDtwStart.ticks, wordLast->timeDtw.ticks,
				wordFirst->time.begin.ticks, wordLast->time.end.ticks,
				seg.time.begin.ticks, seg.time.end.ticks,
				wordFallbackOffset, weight, totalFallbackWeight, interval ) )
			{
				CStringA line;
				line.Format( "%u\r\n", cue + 1 );
				printTime( line, sTimeSpan{ interval.startTicks }, true );
				line += " --> ";
				printTime( line, sTimeSpan{ interval.endTicks }, true );
				line += "\r\n";
				line += skipBlank( wordText );
				line += "\r\n\r\n";
				CHECK( write( file, line ) );
				cue++;
			}
			if( wordFallbackOffset > totalFallbackWeight || weight > totalFallbackWeight - wordFallbackOffset )
				wordFallbackOffset = totalFallbackWeight;
			else
				wordFallbackOffset += weight;
			wordFallbackWeight = 0;
			wordText.Empty(); wordFirst = nullptr; wordLast = nullptr;
			return S_OK;
		};
		for( uint32_t j = 0; j < seg.countTokens; j++ )
		{
			const sToken& token = tokens[ seg.firstToken + j ];
			if( ( token.flags & eTokenFlags::Special ) || nullptr == token.text ) continue;
			const bool startsWord = nullptr == wordFirst || token.text[ 0 ] == ' ' ||
				WhisperDesktop::Dtw::startsWithCjkCodePoint( token.text );
			if( startsWord && nullptr != wordFirst ) CHECK( emitWord() );
			if( nullptr == wordFirst ) wordFirst = &token;
			wordLast = &token;
			const uint64_t weight = WhisperDesktop::Dtw::fallbackTokenWeight( token.vlen, token.text );
			if( weight > UINT64_MAX - wordFallbackWeight )
				wordFallbackWeight = UINT64_MAX;
			else
				wordFallbackWeight += weight;
			wordText += token.text;
		}
		CHECK( emitWord() );
	}
	return S_OK;
}

HRESULT TranscribeDlg::writeWebVTT( const sSegment* const segments, const size_t length, CAtlFile& file )
{
	return writeSegmentCues(
		segments, length, file, WhisperDesktop::TranscriptSerializer::Format::WebVtt );
}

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

std::int32_t TranscribeDlg::onNewSegments( Whisper::iContext* context, std::uint32_t count ) noexcept
{
	try { return newSegmentCallback( context, count ); }
	catch( ... ) { return E_FAIL; }
}

std::int32_t TranscribeDlg::onProgress( double fraction ) noexcept
{
	return progressCallback( fraction );
}

WhisperDesktop::EngineExecutionState TranscribeDlg::executionState() const noexcept
{
	switch( transcribeArgs.visualState.load( std::memory_order_acquire ) )
	{
	case eVisualState::Idle: return WhisperDesktop::EngineExecutionState::Idle;
	case eVisualState::Running: return WhisperDesktop::EngineExecutionState::Running;
	case eVisualState::Stopping: return WhisperDesktop::EngineExecutionState::Stopping;
	case eVisualState::Committing: return WhisperDesktop::EngineExecutionState::Committing;
	default: return WhisperDesktop::EngineExecutionState::Invalid;
	}
}

HRESULT __cdecl TranscribeDlg::newSegmentCallbackStatic( Whisper::iContext* ctx, uint32_t n_new, void* user_data ) noexcept
{
	auto* events = static_cast<WhisperDesktop::IEngineExecutionEvents*>( user_data );
	if( events == nullptr )
		return E_POINTER;
	return static_cast<HRESULT>( events->onNewSegments( ctx, n_new ) );
}

HRESULT __cdecl TranscribeDlg::encoderBeginCallback( Whisper::iContext* ctx, void* user_data ) noexcept
{
	auto* events = static_cast<WhisperDesktop::IEngineExecutionEvents*>( user_data );
	if( events == nullptr )
		return E_POINTER;
	switch( events->executionState() )
	{
	case WhisperDesktop::EngineExecutionState::Idle:
		return E_NOT_VALID_STATE;
	case WhisperDesktop::EngineExecutionState::Running:
		return S_OK;
	case WhisperDesktop::EngineExecutionState::Stopping:
		return S_FALSE;
	case WhisperDesktop::EngineExecutionState::Committing:
	case WhisperDesktop::EngineExecutionState::Invalid:
	default:
		return E_UNEXPECTED;
	}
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
