#include "stdafx.h"
#include "TranscribeDlg.h"
#include "Utils/logger.h"
#include "SileroVad.h"
#include "VadPlan.h"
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
constexpr uint32_t vadAudioSampleRate = 16000;

namespace
{
	// An in-memory mono PCM interval. Its media time is the interval's original
	// position in the source recording, so Whisper's normal result timestamps
	// remain aligned with the full file.
	class VadSpeechAudioBuffer :
		public CComObjectRootEx<CComMultiThreadModel>,
		public Whisper::iAudioBuffer
	{
		std::vector<float> pcm;
		int64_t mediaTime = 0;

	public:
		BEGIN_COM_MAP( VadSpeechAudioBuffer )
			COM_INTERFACE_ENTRY( Whisper::iAudioBuffer )
		END_COM_MAP()

		HRESULT initialize( const float* samples, size_t count, size_t minimumSamples, int64_t startTicks )
		{
			if( samples == nullptr || count == 0 || count > UINT32_MAX )
				return E_INVALIDARG;
			try
			{
				pcm.assign( samples, samples + count );
				const size_t paddedLength = std::max( minimumSamples, count + (size_t)vadAudioSampleRate );
				if( paddedLength > UINT32_MAX )
					return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
				pcm.resize( paddedLength, 0.0f );
			}
			catch( const std::bad_alloc& )
			{
				return E_OUTOFMEMORY;
			}
			mediaTime = startTicks;
			return S_OK;
		}

		uint32_t __stdcall countSamples() const noexcept override final
		{
			return (uint32_t)pcm.size();
		}
		const float* __stdcall getPcmMono() const noexcept override final
		{
			return pcm.empty() ? nullptr : pcm.data();
		}
		const float* __stdcall getPcmStereo() const noexcept override final
		{
			return nullptr;
		}
		HRESULT __stdcall getTime( int64_t& rdi ) const noexcept override final
		{
			rdi = mediaTime;
			return S_OK;
		}
	};

	HRESULT createVadSpeechBuffer(
		const float* samples, size_t count, size_t startSample,
		CComPtr<Whisper::iAudioBuffer>& result )
	{
		CComObject<VadSpeechAudioBuffer>* object = nullptr;
		HRESULT hr = CComObject<VadSpeechAudioBuffer>::CreateInstance( &object );
		if( FAILED( hr ) )
			return hr;

		object->AddRef();
		const int64_t startTicks = (int64_t)( (uint64_t)startSample * 10'000'000ULL / vadAudioSampleRate );
		hr = object->initialize( samples, count, vadAudioSampleRate * 13 / 10, startTicks );
		if( SUCCEEDED( hr ) )
			hr = object->QueryInterface(
				__uuidof( Whisper::iAudioBuffer ), reinterpret_cast<void**>( &result ) );
		object->Release();
		return hr;
	}
}


static const LPCTSTR regValInput = L"sourceMedia";
static const LPCTSTR regValOutFormat = L"resultFormat";
static const LPCTSTR regValOutPath = L"resultPath";
static const LPCTSTR regValUseInputFolder = L"useInputFolder";
static const LPCTSTR regValVadModel = L"sileroVadModel";
static const LPCTSTR regValVadEnabled = L"sileroVadEnabledV2";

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
	printModelDescription();
	languageSelector.initialize( m_hWnd, IDC_LANGUAGE, appState );
	cbConsole.initialize( m_hWnd, IDC_CONSOLE, appState );
	cbTranslate.initialize( m_hWnd, IDC_TRANSLATE, appState );
	populateOutputFormats();

	pendingState.initialize(
		{
			languageSelector, GetDlgItem( IDC_TRANSLATE ),
			sourceMediaPath, GetDlgItem( IDC_BROWSE_MEDIA ),
			transcribeOutFormat, useInputFolder,
			transcribeOutputPath, GetDlgItem( IDC_BROWSE_RESULT ),
			GetDlgItem( IDCANCEL ),
			GetDlgItem( IDC_BACK ),
			GetDlgItem( IDC_CAPTURE )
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
	updateVadControls();

	appState.lastScreenSave( SCREEN_TRANSCRIBE );
	appState.setupIcon( this );
	ATLVERIFY( CenterWindow() );
	return 0;
}

void TranscribeDlg::printModelDescription()
{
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
	transcribeOutFormat.AddString( L"Text with timestamps" );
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
	Stopping = 2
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

	return 0;
}

// EN_CHANGE notification for IDC_PATH_MEDIA edit box
LRESULT TranscribeDlg::onInputChange( UINT, INT, HWND, BOOL& )
{
	if( !useInputFolder.IsWindowEnabled() )
		return 0;
	if( !isChecked( useInputFolder ) )
		return 0;
	setOutputPath();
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
}

static const LPCTSTR outputFilters = L"Text files (*.txt)\0*.txt\0Text with timestamps (*.txt)\0*.txt\0SubRip subtitles (*.srt)\0*.srt\0WebVTT subtitles (*.vtt)\0*.vtt\0SubRip subtitles, word level (*.srt)\0*.srt\0\0";
static const std::array<LPCTSTR, 5> outputExtensions =
{
	L".txt", L".txt", L".srt", L".vtt", L".srt"
};

void TranscribeDlg::setOutputPath( const CString& input )
{
	const int format = transcribeOutFormat.GetCurSel() - 1;
	if( format < 0 || format >= outputExtensions.size() )
		return;
	const LPCTSTR ext = outputExtensions[ format ];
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

	if( !checked )
		return;
	setOutputPath();
}

void TranscribeDlg::onBrowseOutput()
{
	const DWORD origFilterIndex = (DWORD)transcribeOutFormat.GetCurSel() - 1;

	LPCTSTR title = L"Output Text File";
	CString path;
	transcribeOutputPath.GetWindowText( path );
	DWORD filterIndex = origFilterIndex;
	if( !getSaveFileName( m_hWnd, title, outputFilters, path, &filterIndex ) )
		return;

	LPCTSTR ext = PathFindExtension( path );
	if( 0 == *ext && filterIndex < outputExtensions.size() )
	{
		wchar_t* const buffer = path.GetBufferSetLength( path.GetLength() + 5 );
		PathRenameExtension( buffer, outputExtensions[ filterIndex ] );
		path.ReleaseBuffer();
	}

	transcribeOutputPath.SetWindowText( path );
	if( filterIndex != origFilterIndex )
		transcribeOutFormat.SetCurSel( filterIndex + 1 );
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
	const bool runtimeAvailable = loadOnnxRuntimeFromApplicationFolder() != nullptr;
	if( !runtimeAvailable )
	{
		vadEnabled.SetCheck( BST_UNCHECKED );
		vadEnabled.SetWindowText( L"Silero VAD unavailable (onnxruntime.dll missing)" );
	}
	else
		vadEnabled.SetWindowText( L"Use Silero VAD (experimental; speech only)" );

	const BOOL enabled = runtimeAvailable && isChecked( vadEnabled ) ? TRUE : FALSE;
	vadEnabled.EnableWindow( runtimeAvailable ? TRUE : FALSE );
	vadModelPath.EnableWindow( enabled );
	vadModelBrowse.EnableWindow( enabled );
}

void TranscribeDlg::onVadChange()
{
	updateVadControls();
}

void TranscribeDlg::setPending( bool nowPending )
{
	pendingState.setPending( nowPending );
}

void TranscribeDlg::transcribeError( LPCTSTR text, HRESULT hr )
{
	reportError( m_hWnd, text, L"Unable to transcribe audio", hr );
}

void TranscribeDlg::onTranscribe()
{
	switch( transcribeArgs.visualState.load( std::memory_order_relaxed ) )
	{
	case eVisualState::Running:
		transcribeArgs.visualState.store( eVisualState::Stopping, std::memory_order_relaxed );
		transcribeArgs.cancelRequested.store( true, std::memory_order_relaxed );
		transcribeButton.EnableWindow( FALSE );
		return;
	case eVisualState::Stopping:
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

	transcribeArgs.language = languageSelector.selectedLanguage();
	transcribeArgs.translate = cbTranslate.checked();
	if( isInvalidTranslate( m_hWnd, transcribeArgs.language, transcribeArgs.translate ) )
		return;

	transcribeArgs.format = (eOutputFormat)(uint8_t)transcribeOutFormat.GetCurSel();
	if( transcribeArgs.format != eOutputFormat::None )
	{
		transcribeOutputPath.GetWindowText( transcribeArgs.pathOutput );
		if( transcribeArgs.pathOutput.GetLength() <= 0 )
		{
			transcribeError( L"Please select an output text file" );
			return;
		}
		if( PathFileExists( transcribeArgs.pathOutput ) )
		{
			const int resp = MessageBox( L"The output file is already there.\nOverwrite the file?", L"Confirm Overwrite", MB_ICONQUESTION | MB_YESNO );
			if( resp != IDYES )
				return;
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

	transcribeArgs.useVad = ( vadEnabled.GetCheck() == BST_CHECKED );
	transcribeArgs.cancelRequested.store( false, std::memory_order_relaxed );
	transcribeArgs.noSpeechDetected.store( false, std::memory_order_relaxed );
	vadModelPath.GetWindowText( transcribeArgs.pathVadModel );
	if( transcribeArgs.useVad && ( transcribeArgs.pathVadModel.IsEmpty() || !PathFileExists( transcribeArgs.pathVadModel ) ) )
	{
		transcribeError( L"Silero VAD model not found. Select the silero_vad.onnx model file.", HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ) );
		return;
	}
	appState.stringStore( regValVadModel, transcribeArgs.pathVadModel );
	appState.dwordStore( regValVadEnabled, transcribeArgs.useVad ? 1u : 0u );

	setPending( true );
	transcribeArgs.visualState.store( eVisualState::Running, std::memory_order_relaxed );
	transcribeButton.SetWindowText( L"Stop" );
	work.post();
}

void __stdcall TranscribeDlg::poolCallback() noexcept
{
	// Write into a temporary file, so a failed or cancelled run can't destroy an existing result
	const CString finalPath = transcribeArgs.pathOutput;
	const bool hasOutput = transcribeArgs.format != eOutputFormat::None;
	if( hasOutput )
		transcribeArgs.pathOutput = finalPath + L".part";
	HRESULT hr = transcribe();
	if( hasOutput )
	{
		WIN32_FILE_ATTRIBUTE_DATA info{};
		// Every writer emits at least the UTF-8 BOM, an empty file means nothing was written
		const bool written = GetFileAttributesExW( transcribeArgs.pathOutput, GetFileExInfoStandard, &info ) && info.nFileSizeLow != 0;
		if( SUCCEEDED( hr ) && written )
		{
			if( !MoveFileExW( transcribeArgs.pathOutput, finalPath, MOVEFILE_REPLACE_EXISTING ) )
				hr = HRESULT_FROM_WIN32( GetLastError() );
		}
		else
			DeleteFileW( transcribeArgs.pathOutput );
		transcribeArgs.pathOutput = finalPath;
	}
	PostMessage( WM_CALLBACK_STATUS, (WPARAM)hr );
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

LRESULT TranscribeDlg::onCallbackStatus( UINT, WPARAM wParam, LPARAM, BOOL& bHandled )
{
	setPending( false );
	transcribeButton.SetWindowText( L"Transcribe" );
	transcribeButton.EnableWindow( TRUE );
	const bool prematurely = ( transcribeArgs.visualState.load( std::memory_order_relaxed ) == eVisualState::Stopping );
	const bool noSpeech = transcribeArgs.noSpeechDetected.load( std::memory_order_relaxed );
	transcribeArgs.visualState.store( eVisualState::Idle, std::memory_order_relaxed );

	const HRESULT hr = (HRESULT)wParam;
	if( FAILED( hr ) )
	{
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

		return 0;
	}

	if( noSpeech && !prematurely )
	{
		CString message = L"No speech detected.";
		if( transcribeArgs.format != eOutputFormat::None )
			message += L" An empty output file was created.";
		MessageBox( message, L"Silero VAD", MB_OK | MB_ICONINFORMATION );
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
	if( !transcribeArgs.vadNote.IsEmpty() )
	{
		message += L"\n\n";
		message += transcribeArgs.vadNote;
	}

	MessageBox( message, L"Transcribe Completed", MB_OK | MB_ICONINFORMATION );
	return 0;
}

void TranscribeDlg::getThreadError()
{
	getLastError( transcribeArgs.errorMessage );
}

#define CHECK_EX( hr ) do { const HRESULT __hr = ( hr ); if( FAILED( __hr ) ) { getThreadError(); return __hr; } } while( 0 )

HRESULT TranscribeDlg::transcribe()
{
	transcribeArgs.startTime = GetTickCount64();
	clearLastError();
	transcribeArgs.errorMessage = L"";
	transcribeArgs.mediaDuration = 0;
	transcribeArgs.vadNote = L"";
	transcribeArgs.progressTicks = 0;

	using namespace Whisper;
	const eOutputFormat format = transcribeArgs.format;
	CComPtr<iAudioReader> reader;
	CComPtr<iAudioBuffer> fullBuffer;

	CHECK_EX( appState.mediaFoundation->openAudioFile( transcribeArgs.pathMedia, false, &reader ) );
	if( transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) )
		return S_OK;

	if( transcribeArgs.useVad || format == eOutputFormat::SubRipWords )
	{
		CHECK_EX( appState.mediaFoundation->loadAudioFile( transcribeArgs.pathMedia, false, &fullBuffer ) );
		if( transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) )
			return S_OK;
	}

	CAtlFile outputFile;
	if( format != eOutputFormat::None )
		CHECK( outputFile.Create( transcribeArgs.pathOutput, GENERIC_WRITE, 0, CREATE_ALWAYS ) );

	transcribeArgs.resultFlags = eResultFlags::Timestamps | eResultFlags::Tokens;

	CComPtr<iContext> context;
	CHECK_EX( appState.model->createContext( &context ) );

	sFullParams fullParams;
	CHECK_EX( context->fullDefaultParams( eSamplingStrategy::Greedy, &fullParams ) );
	if( transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) )
		return S_OK;
	fullParams.language = transcribeArgs.language;
	fullParams.setFlag( eFullParamsFlags::Translate, transcribeArgs.translate );
	fullParams.resetFlag( eFullParamsFlags::PrintRealtime );
	if( format == eOutputFormat::SubRipWords )
		fullParams.setFlag( eFullParamsFlags::TokenTimestamps );

	fullParams.new_segment_callback = &newSegmentCallbackStatic;
	fullParams.new_segment_callback_user_data = this;
	fullParams.encoder_begin_callback = &encoderBeginCallback;
	fullParams.encoder_begin_callback_user_data = this;

	auto resetContext = [ & ]() -> HRESULT
	{
		// A fresh context forgets the state of the failed attempt
		context.Release();
		CHECK_EX( appState.model->createContext( &context ) );
		CHECK_EX( context->fullDefaultParams( eSamplingStrategy::Greedy, &fullParams ) );
		fullParams.language = transcribeArgs.language;
		fullParams.setFlag( eFullParamsFlags::Translate, transcribeArgs.translate );
		fullParams.resetFlag( eFullParamsFlags::PrintRealtime );
		if( format == eOutputFormat::SubRipWords )
			fullParams.setFlag( eFullParamsFlags::TokenTimestamps );
		fullParams.new_segment_callback = &newSegmentCallbackStatic;
		fullParams.new_segment_callback_user_data = this;
		fullParams.encoder_begin_callback = &encoderBeginCallback;
		fullParams.encoder_begin_callback_user_data = this;
		return S_OK;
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
		if( transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) ||
			vadHr == HRESULT_FROM_WIN32( ERROR_CANCELLED ) )
			return S_OK;
		if( FAILED( vadHr ) )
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
		if( !WhisperDesktop::VadPlan::worthUsing( plan, sampleCount ) )
		{
			transcribeArgs.vadNote = detectedSpeech.empty() ?
				L"No speech was detected, the whole recording was transcribed" :
				L"Silence is under 10% of the recording, it was transcribed whole";
			goto fullFileTranscription;
		}

		const std::vector<float> packed = WhisperDesktop::VadPlan::packAudio( plan, pcm );
		CComPtr<iAudioBuffer> speechBuffer;
		CHECK_EX( createVadSpeechBuffer( packed.data(), packed.size(), 0, speechBuffer ) );

		transcribeArgs.progressTicks = (uint64_t)packed.size() * 10'000'000ULL / vadAudioSampleRate;
		const HRESULT runHr = context->runFull( fullParams, speechBuffer );
		transcribeArgs.progressTicks = 0;
		if( transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) ||
			runHr == HRESULT_FROM_WIN32( ERROR_CANCELLED ) )
			return S_OK;
		if( runHr == S_FALSE || FAILED( runHr ) )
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
		if( partLength.countSegments == 0 && !stopped )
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
		auto toSource = [ & ]( uint64_t& ticks, bool isEnd )
		{
			ticks = std::min( WhisperDesktop::VadPlan::toSourceTicks( plan, ticks, isEnd ), sourceDurationTicks );
		};
		for( sSegment& seg : allSegments )
		{
			toSource( seg.time.begin.ticks, false );
			toSource( seg.time.end.ticks, true );
			if( seg.time.end.ticks < seg.time.begin.ticks )
				seg.time.end.ticks = seg.time.begin.ticks;
		}
		for( sToken& tok : allTokens )
		{
			toSource( tok.time.begin.ticks, false );
			toSource( tok.time.end.ticks, true );
			if( tok.timeDtw.ticks > 0 )
				toSource( tok.timeDtw.ticks, true );
			// Zero is a valid DTW start at the beginning of the packed audio.
			if( tok.timeDtwStart.ticks != UINT64_MAX )
				toSource( tok.timeDtwStart.ticks, false );
		}

		const size_t removed = sampleCount - std::min( sampleCount, WhisperDesktop::VadPlan::packedLength( plan ) );
		transcribeArgs.vadNote.Format( L"Speech detection skipped %.0f%% of the recording (silences over 2 seconds)", 100.0 * (double)removed / (double)sampleCount );

		CHECK_EX( reader->getDuration( transcribeArgs.mediaDuration ) );
		CHECK_EX( context->timingsPrint() );
		if( format == eOutputFormat::None )
			return S_OK;

		switch( format )
		{
		case eOutputFormat::Text: return writeTextFile( allSegments.data(), allSegments.size(), outputFile, false );
		case eOutputFormat::TextTimestamps: return writeTextFile( allSegments.data(), allSegments.size(), outputFile, true );
		case eOutputFormat::SubRip: return writeSubRip( allSegments.data(), allSegments.size(), outputFile );
		case eOutputFormat::SubRipWords: return writeSubRipWords( allSegments.data(), allSegments.size(), allTokens.data(), outputFile );
		case eOutputFormat::WebVTT: return writeWebVTT( allSegments.data(), allSegments.size(), outputFile );
		default: return E_FAIL;
		}
	}

fullFileTranscription:
	// VAD is only an optional accelerator. This original full-file Whisper path
	// remains the authority whenever VAD returns no reliable transcription.
	sProgressSink progressSink{ &progressCallbackStatic, this };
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

	CHECK_EX( reader->getDuration( transcribeArgs.mediaDuration ) );
	CHECK_EX( context->timingsPrint() );
	if( format == eOutputFormat::None )
		return S_OK;

	CComPtr<iTranscribeResult> result;
	CHECK_EX( context->getResults( transcribeArgs.resultFlags, &result ) );
	sTranscribeLength len{};
	CHECK_EX( result->getSize( len ) );
	const sSegment* const segments = result->getSegments();

	switch( format )
	{
	case eOutputFormat::Text: return writeTextFile( segments, len.countSegments, outputFile, false );
	case eOutputFormat::TextTimestamps: return writeTextFile( segments, len.countSegments, outputFile, true );
	case eOutputFormat::SubRip: return writeSubRip( segments, len.countSegments, outputFile );
	case eOutputFormat::SubRipWords: return writeSubRipWords( segments, len.countSegments, result->getTokens(), outputFile );
	case eOutputFormat::WebVTT: return writeWebVTT( segments, len.countSegments, outputFile );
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
	TranscribeDlg* dlg = (TranscribeDlg*)pv;
	return dlg->progressCallback( p );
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


HRESULT TranscribeDlg::writeTextFile( const sSegment* const segments, const size_t length, CAtlFile& file, bool timestamps )
{
	using namespace Whisper;
	CHECK( writeUtf8Bom( file ) );
	CStringA line;
	for( size_t i = 0; i < length; i++ )
	{
		const sSegment& seg = segments[ i ];

		if( timestamps )
		{
			line = "[";
			printTime( line, seg.time.begin );
			line += " --> ";
			printTime( line, seg.time.end );
			line += "]  ";
		}
		else
			line = "";

		line += skipBlank( seg.text );
		line += "\r\n";
		CHECK( write( file, line ) );
	}
	return S_OK;
}

HRESULT TranscribeDlg::writeSubRip( const sSegment* const segments, const size_t length, CAtlFile& file )
{
	CHECK( writeUtf8Bom( file ) );
	CStringA line;
	for( size_t i = 0; i < length; i++ )
	{
		const sSegment& seg = segments[ i ];

		line.Format( "%zu\r\n", i + 1 );
		printTime( line, seg.time.begin, true );
		line += " --> ";
		printTime( line, seg.time.end, true );
		line += "\r\n";
		line += skipBlank( seg.text );
		line += "\r\n\r\n";
		CHECK( write( file, line ) );
	}
	return S_OK;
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
	CHECK( writeUtf8Bom( file ) );
	CStringA line;
	line = "WEBVTT\r\n\r\n";
	CHECK( write( file, line ) );

	for( size_t i = 0; i < length; i++ )
	{
		const sSegment& seg = segments[ i ];
		line = "";

		printTime( line, seg.time.begin, false );
		line += " --> ";
		printTime( line, seg.time.end, false );
		line += "\r\n";
		line += skipBlank( seg.text );
		line += "\r\n\r\n";
		CHECK( write( file, line ) );
	}
	return S_OK;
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

HRESULT __cdecl TranscribeDlg::newSegmentCallbackStatic( Whisper::iContext* ctx, uint32_t n_new, void* user_data ) noexcept
{
	TranscribeDlg* dlg = (TranscribeDlg*)user_data;
	return dlg->newSegmentCallback( ctx, n_new );
}

HRESULT __cdecl TranscribeDlg::encoderBeginCallback( Whisper::iContext* ctx, void* user_data ) noexcept
{
	TranscribeDlg* dlg = (TranscribeDlg*)user_data;
	const eVisualState visualState = dlg->transcribeArgs.visualState.load( std::memory_order_relaxed );
	switch( visualState )
	{
	case eVisualState::Idle:
		return E_NOT_VALID_STATE;
	case eVisualState::Running:
		return S_OK;
	case eVisualState::Stopping:
		return S_FALSE;
	default:
		return E_UNEXPECTED;
	}
}

void TranscribeDlg::onWmClose()
{
	if( GetDlgItem( IDCANCEL ).IsWindowEnabled() )
	{
		EndDialog( IDCANCEL );
		return;
	}

	constexpr UINT flags = MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2;
	const int res = this->MessageBox( L"Transcribe is in progress.\nDo you want to quit anyway?", L"Confirm exit", flags );
	if( res != IDYES )
		return;

	// TODO: instead of ExitProcess(), implement another callback in the DLL API, for proper cancellation of the background task
	ExitProcess( 1 );
}