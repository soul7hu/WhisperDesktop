#include "stdafx.h"
#include "CaptureDlg.h"
#include "Win11Chrome.h"
#include "OutputPath.h"
#include "OutputTransaction.h"

HRESULT CaptureDlg::show()
{
	auto res = DoModal( nullptr );
	if( res == -1 )
		return HRESULT_FROM_WIN32( GetLastError() );
	switch( res )
	{
	case IDC_BACK:
		return SCREEN_MODEL;
	case IDC_TRANSCRIBE:
		return SCREEN_TRANSCRIBE;
	}
	return S_OK;
}

static const LPCTSTR regValDevice = L"captureDevice";
static const LPCTSTR regValOutPath = L"captureTextFile";
static const LPCTSTR regValOutFormat = L"captureTextFlags";

enum struct CaptureDlg::eTextFlags : uint32_t
{
	Save = 1,
	Append = 2,
	Timestamps = 4,
};

LRESULT CaptureDlg::OnInitDialog( UINT nMessage, WPARAM wParam, LPARAM lParam, BOOL& bHandled )
{
	WhisperDesktop::ApplyWindows11Chrome( m_hWnd );
	// First DDX call, hooks up variables to controls.
	DoDataExchange( false );

	languageSelector.initialize( m_hWnd, IDC_LANGUAGE, appState );
	cbTranslate.initialize( m_hWnd, IDC_TRANSLATE, appState );
	cbConsole.initialize( m_hWnd, IDC_CONSOLE, appState );

	pendingState.initialize(
		// Controls to disable while pending, re-enable afterwards
		{
			languageSelector, GetDlgItem( IDC_TRANSLATE ),
			cbCaptureDevice,
			checkSave, checkAppend, checkTimestamps, transcribeOutputPath, transcribeOutputBrowse,
			GetDlgItem( IDC_DEV_REFRESH ),
			GetDlgItem( IDC_BACK ),
			GetDlgItem( IDC_TRANSCRIBE ),
			GetDlgItem( IDCANCEL ),
		},
		// Controls to show while pending, hide afterwards
		{
			voiceActivity, GetDlgItem( IDC_VOICE_ACTIVITY_LBL ),
			transcribeActivity, GetDlgItem( IDC_TRANS_LBL ),
			stalled, GetDlgItem( IDC_STALL_LBL ),
			progressBar,
		} );

	stalled.setActiveColor( flipRgb( 0xffcc33 ) );

	HRESULT hr = work.create( this );
	if( FAILED( hr ) )
	{
		reportError( m_hWnd, L"CreateThreadpoolWork failed", nullptr, hr );
		EndDialog( IDCANCEL );
	}

	listDevices();
	selectDevice( appState.stringLoad( regValDevice ) );

	constexpr uint32_t defaultFlags = (uint32_t)eTextFlags::Append;
	uint32_t flags = appState.dwordLoad( regValOutFormat, defaultFlags );
	if( flags & (uint32_t)eTextFlags::Save )
		checkSave.SetCheck( BST_CHECKED );
	if( flags & (uint32_t)eTextFlags::Append )
		checkAppend.SetCheck( BST_CHECKED );
	if( flags & (uint32_t)eTextFlags::Timestamps )
		checkTimestamps.SetCheck( BST_CHECKED );

	transcribeOutputPath.SetWindowText( appState.stringLoad( regValOutPath ) );
	onSaveTextCheckbox();

	appState.lastScreenSave( SCREEN_CAPTURE );
	appState.setupIcon( this );
	return 0;
}

HRESULT __stdcall CaptureDlg::listDevicesCallback( int len, const Whisper::sCaptureDevice* buffer, void* pv ) noexcept
{
	std::vector<sCaptureDevice>& devices = *( std::vector<sCaptureDevice> * )pv;
	devices.resize( len );
	for( int i = 0; i < len; i++ )
	{
		devices[ i ].displayName = buffer[ i ].displayName;
		devices[ i ].endpoint = buffer[ i ].endpoint;
	}
	return S_OK;
}

bool CaptureDlg::listDevices()
{
	appState.mediaFoundation->listCaptureDevices( &listDevicesCallback, &devices );
	cbCaptureDevice.ResetContent();
	for( const auto& dev : devices )
		cbCaptureDevice.AddString( dev.displayName );
	return !devices.empty();
}

void CaptureDlg::onDeviceRefresh()
{
	// Save the current selection
	const int curSel = cbCaptureDevice.GetCurSel();
	CString str;
	if( curSel >= 0 && curSel < (int)devices.size() )
		str = std::move( devices[ curSel ].endpoint );

	// Refresh
	listDevices();

	// Restore the selection
	selectDevice( str );

	const size_t len = devices.size();
	if( len == 0 )
	{
		MessageBox( L"No capture devices found on this computer.\nIf you have a USB microphone, connect it to this PC,\nand press \"refresh\" button.",
			L"Capture Devices", MB_OK | MB_ICONWARNING );
	}
	else
	{
		const char* suffix = ( len != 1 ) ? "s" : "";
		str.Format( L"Detected %zu audio capture device%S.", len, suffix );
		MessageBox( str, L"Capture Devices", MB_OK | MB_ICONINFORMATION );
	}
}

bool CaptureDlg::selectDevice( LPCTSTR endpoint )
{
	if( nullptr != endpoint && 0 != *endpoint )
	{
		for( size_t i = 0; i < devices.size(); i++ )
		{
			if( devices[ i ].endpoint == endpoint )
			{
				cbCaptureDevice.SetCurSel( (int)i );
				return true;
			}
		}
	}

	if( !devices.empty() )
		cbCaptureDevice.SetCurSel( 0 );
	return false;
}

void CaptureDlg::onSaveTextCheckbox()
{
	const BOOL enabled = ( checkSave.GetCheck() == BST_CHECKED );
	std::array<HWND, 4> controls = { checkAppend, checkTimestamps, transcribeOutputPath, transcribeOutputBrowse };
	for( HWND w : controls )
		::EnableWindow( w, enabled );
}

void CaptureDlg::onBrowseResult()
{
	LPCTSTR title = L"Output Text File";
	LPCTSTR outputFilters = L"Text files (*.txt)\0*.txt\0\0";
	CString path;
	transcribeOutputPath.GetWindowText( path );
	if( !getSaveFileName( m_hWnd, title, outputFilters, path ) )
		return;

	LPCTSTR ext = PathFindExtension( path );
	if( 0 == *ext )
	{
		wchar_t* const buffer = path.GetBufferSetLength( path.GetLength() + 5 );
		PathRenameExtension( buffer, L".txt" );
		path.ReleaseBuffer();
	}

	transcribeOutputPath.SetWindowText( path );
}

CaptureDlg::eTextFlags CaptureDlg::getOutputFlags()
{
	uint32_t flags = 0;
	if( checkSave.GetCheck() == BST_CHECKED )
		flags |= (uint32_t)eTextFlags::Save;
	if( checkAppend.GetCheck() == BST_CHECKED )
		flags |= (uint32_t)eTextFlags::Append;
	if( checkTimestamps.GetCheck() == BST_CHECKED )
		flags |= (uint32_t)eTextFlags::Timestamps;
	return (eTextFlags)flags;
}

void CaptureDlg::setPending( bool nowPending )
{
	pendingState.setPending( nowPending );
	if( nowPending )
	{
		progressBar.SetMarquee( TRUE, 0 );
		btnRunCapture.SetWindowText( L"Stop" );
	}
	else
	{
		progressBar.SetMarquee( FALSE, 0 );
		btnRunCapture.SetWindowText( L"Capture" );
		btnRunCapture.EnableWindow( TRUE );
		captureRunning = false;
	}
}

void CaptureDlg::onRunCapture()
{
	if( captureRunning )
	{
		threadState.stopRequested.store( true, std::memory_order_release );
		btnRunCapture.EnableWindow( FALSE );
		return;
	}

	int dev = cbCaptureDevice.GetCurSel();
	if( dev < 0 || dev >= (int)devices.size() )
	{
		showError( L"Please select a capture device", S_FALSE );
		return;
	}
	threadState.endpoint = devices[ dev ].endpoint;
	threadState.language = languageSelector.selectedLanguage();
	threadState.translate = cbTranslate.checked();
	if( isInvalidTranslate( m_hWnd, threadState.language, threadState.translate ) )
		return;

	threadState.flags = getOutputFlags();
	threadState.replaceExisting = false;
	if( (uint32_t)threadState.flags & (uint32_t)eTextFlags::Save )
	{
		transcribeOutputPath.GetWindowText( threadState.textOutputPath );
		if( threadState.textOutputPath.GetLength() <= 0 )
		{
			showError( L"Please specify the output text file", S_FALSE );
			return;
		}
		if( !( (uint32_t)threadState.flags & (uint32_t)eTextFlags::Append ) &&
			GetFileAttributesW( threadState.textOutputPath ) != INVALID_FILE_ATTRIBUTES )
		{
			// A remembered output path must not be silently truncated by the next capture (audit F25).
			const int answer = MessageBox(
				L"The capture text file already exists.\n\nYes - replace it\nNo - save a numbered copy instead\nCancel - do not start capture",
				L"Output file exists", MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON3 );
			if( answer == IDCANCEL )
			{
				showError( L"Capture cancelled - the existing file was left unchanged", S_FALSE );
				return;
			}
			if( answer == IDYES )
				threadState.replaceExisting = true;
			if( answer == IDNO )
			{
				std::wstring numbered;
				const auto exists = []( const std::wstring& candidate ){ return GetFileAttributesW( candidate.c_str() ) != INVALID_FILE_ATTRIBUTES; };
				if( !WhisperDesktop::chooseUnusedOutputPath( threadState.textOutputPath.GetString(), exists, numbered ) )
				{
					showError( L"Could not find a free numbered copy name for the capture file", S_FALSE );
					return;
				}
				threadState.textOutputPath = numbered.c_str();
			}
		}
		appState.stringStore( regValOutPath, threadState.textOutputPath );
	}
	else
		cbConsole.ensureChecked();

	languageSelector.saveSelection( appState );
	cbTranslate.saveSelection( appState );
	appState.stringStore( regValDevice, threadState.endpoint );
	appState.dwordStore( regValOutFormat, (uint32_t)threadState.flags );

	captureRunning = true;
	threadState.errorMessage = L"";
	threadState.stopRequested.store( false, std::memory_order_release );
	threadState.captureParams.minDuration = 7;
	threadState.captureParams.maxDuration = 11;
	setPending( true );
	work.post();
}

void __declspec( noinline ) CaptureDlg::getThreadError()
{
	getLastError( threadState.errorMessage );
}

#define CHECK_EX( hr ) { const HRESULT __hr = ( hr ); if( FAILED( __hr ) ) { getThreadError(); return __hr; } }

static HRESULT appendDate( CString& str, const SYSTEMTIME& time )
{
	constexpr DWORD dateFlags = DATE_LONGDATE;
	int cc = GetDateFormatEx( LOCALE_NAME_USER_DEFAULT, dateFlags, &time, nullptr, nullptr, 0, nullptr );
	if( 0 == cc )
		return getLastHr();

	const int oldLength = str.GetLength();
	wchar_t* const buffer = str.GetBufferSetLength( oldLength + cc );
	cc = GetDateFormatEx( LOCALE_NAME_USER_DEFAULT, dateFlags, &time, nullptr, buffer + oldLength, cc, nullptr );
	if( 0 != cc )
	{
		str.ReleaseBuffer();
		return S_OK;
	}
	HRESULT hr = getLastHr();
	str.ReleaseBuffer();
	return hr;
}

static HRESULT appendTime( CString& str, const SYSTEMTIME& time )
{
	constexpr DWORD timeFlags = 0;
	int cc = GetTimeFormatEx( LOCALE_NAME_USER_DEFAULT, timeFlags, &time, nullptr, nullptr, 0 );
	if( 0 == cc )
		return getLastHr();

	const int oldLength = str.GetLength();
	wchar_t* const buffer = str.GetBufferSetLength( oldLength + cc );
	cc = GetTimeFormatEx( LOCALE_NAME_USER_DEFAULT, timeFlags, &time, nullptr, buffer + oldLength, cc );
	if( 0 != cc )
	{
		str.ReleaseBuffer();
		return S_OK;
	}
	HRESULT hr = getLastHr();
	str.ReleaseBuffer();
	return hr;
}

static HRESULT printDateTime( CAtlFile& file )
{
	SYSTEMTIME time;
	GetLocalTime( &time );

	CString str;
	str = L"==== Captured on ";
	CHECK( appendDate( str, time ) );
	str += L", ";
	CHECK( appendTime( str, time ) );
	str += L" ====\r\n";

	CStringA u8;
	makeUtf8( u8, str );
	return file.Write( cstr( u8 ), (DWORD)u8.GetLength() );
}

inline HRESULT CaptureDlg::runCapture()
{
	threadState.file = nullptr;
	clearLastError();
	if( threadState.stopRequested.load( std::memory_order_acquire ) )
		return HRESULT_FROM_WIN32( ERROR_CANCELLED );
	if( appState.model == nullptr )
	{
		threadState.errorMessage = L"Audio Capture requires a loaded built-in Whisper model.";
		return E_UNEXPECTED;
	}
	using namespace Whisper;
	CComPtr<iAudioCapture> capture;
	CHECK_EX( appState.mediaFoundation->openCaptureDevice( threadState.endpoint, threadState.captureParams, &capture ) );

	// The output file is created further below, only after the context and
	// parameters are ready, so a setup failure cannot truncate an existing
	// transcript (audit F25). Capture writes to a private transaction and only
	// publishes after the engine completes successfully; cancellation discards it.
	HRESULT hr;
	WhisperDesktop::OutputTransaction output;
	const uint32_t flags = (uint32_t)threadState.flags;

	CComPtr<iContext> context;
	CHECK_EX( appState.model->createContext( &context ) );

	sFullParams fullParams;
	CHECK_EX( context->fullDefaultParams( eSamplingStrategy::Greedy, &fullParams ) );
	fullParams.language = threadState.language;
	fullParams.setFlag( eFullParamsFlags::Translate, threadState.translate );
	fullParams.resetFlag( eFullParamsFlags::PrintRealtime );
	fullParams.new_segment_callback = &newSegmentCallback;
	fullParams.new_segment_callback_user_data = this;

	sCaptureCallbacks callbacks;
	callbacks.shouldCancel = &cbCancel;
	callbacks.captureStatus = &cbStatus;
	callbacks.pv = this;

	if( threadState.stopRequested.load( std::memory_order_acquire ) )
		return HRESULT_FROM_WIN32( ERROR_CANCELLED );

	if( flags & (uint32_t)eTextFlags::Save )
	{
		const bool append = 0 != ( flags & (uint32_t)eTextFlags::Append );
		bool appendTargetExisted = false;
		hr = append ? output.beginAppend( threadState.textOutputPath.GetString(), appendTargetExisted ) :
			output.begin( threadState.textOutputPath.GetString() );
		if( FAILED( hr ) )
		{
			threadState.errorMessage = L"Unable to create the output text file";
			return hr;
		}
		if( append )
		{
			ULONGLONG size;
			CHECK_EX( output.file().GetSize( size ) );
			if( size == 0 )
				CHECK_EX( writeUtf8Bom( output.file() ) );
		}
		else
		{
			CHECK_EX( writeUtf8Bom( output.file() ) );
		}

		if( flags & (uint32_t)eTextFlags::Timestamps )
			CHECK_EX( printDateTime( output.file() ) );

		threadState.file = &output.file();
		if( append )
			threadState.replaceExisting = appendTargetExisted;
	}
	else
		threadState.file = nullptr;

	hr = context->runCapture( fullParams, callbacks, capture );
	threadState.file = nullptr;
	if( hr == S_FALSE || hr == HRESULT_FROM_WIN32( ERROR_CANCELLED ) )
		return hr;
	CHECK_EX( hr );
	if( flags & (uint32_t)eTextFlags::Save )
		CHECK_EX( output.publishTranscript( threadState.replaceExisting ) );

	context->timingsPrint();
	return S_OK;
}

void __stdcall CaptureDlg::poolCallback() noexcept
{
	const HRESULT hr = runCapture();
	PostMessage( WM_CALLBACK_COMPLETION, hr );
}

void CaptureDlg::showError( LPCTSTR text, HRESULT hr )
{
	reportError( m_hWnd, text, L"Capture failed", hr );
}

LRESULT CaptureDlg::onThreadQuit( UINT nMessage, WPARAM wParam, LPARAM lParam, BOOL& bHandled )
{
	// The completion message is posted at the tail of poolCallback(). Wait for
	// that callback to return before allowing EndDialog to destroy its context.
	work.wait();
	setPending( false );
	if( closeWhenDone )
	{
		closeWhenDone = false;
		ATLVERIFY( EndDialog( IDCANCEL ) );
		return 0;
	}

	const HRESULT hr = (HRESULT)wParam;
	if( hr == S_FALSE || hr == HRESULT_FROM_WIN32( ERROR_CANCELLED ) )
	{
		// A cancelled capture is not a successful output and must never auto-open
		// the partial file in its default application.
		return 0;
	}
	if( FAILED( hr ) )
	{
		// AUDCLNT_E_DEVICE_INVALIDATED: the capture endpoint went away (USB/Bluetooth
		// microphone unplugged or device disabled). Spelled as a literal because the
		// audioclient.h macro is not reliably declared at this header version.
		LPCTSTR failMessage = hr == (HRESULT)0x88890004 ? L"Audio device disconnected" : L"Capture failed";

		if( threadState.errorMessage.GetLength() > 0 )
		{
			CString tmp = failMessage;
			tmp += L"\n";
			tmp += threadState.errorMessage;
			showError( tmp, hr );
		}
		else
			showError( failMessage, hr );

		return 0;
	}
	else
	{
		if( (uint32_t)threadState.flags & (uint32_t)eTextFlags::Save )
			ShellExecute( NULL, L"open", threadState.textOutputPath, NULL, NULL, SW_SHOW );
	}

	return 0;
}

LRESULT CaptureDlg::onThreadStatus( UINT nMessage, WPARAM wParam, LPARAM lParam, BOOL& bHandled )
{
	using namespace Whisper;
	const uint8_t newStatus = (uint8_t)wParam;
	// Update the GUI
	voiceActivity.setActive( 0 != ( newStatus & (uint8_t)eCaptureStatus::Voice ) );
	transcribeActivity.setActive( 0 != ( newStatus & (uint8_t)eCaptureStatus::Transcribing ) );
	stalled.setActive( 0 != ( newStatus & (uint8_t)eCaptureStatus::Stalled ) );
	return 0;
}

HRESULT __stdcall CaptureDlg::cbCancel( void* pv ) noexcept
{
	const bool stopRequested = ( (CaptureDlg*)pv )->threadState.stopRequested.load( std::memory_order_acquire );
	return stopRequested ? S_FALSE : S_OK;
}

HRESULT __stdcall CaptureDlg::cbStatus( void* pv, Whisper::eCaptureStatus status ) noexcept
{
	CaptureDlg& dialog = *(CaptureDlg*)pv;
	if( dialog.PostMessage( WM_CALLBACK_STATUS, (uint8_t)status ) )
		return S_OK;
	return getLastHr();
}

HRESULT __cdecl CaptureDlg::newSegmentCallback( Whisper::iContext* ctx, uint32_t n_new, void* user_data ) noexcept
{
	using namespace Whisper;
	CComPtr<iTranscribeResult> result;
	const eResultFlags flags = eResultFlags::Timestamps | eResultFlags::Tokens;
	CHECK( ctx->getResults( flags, &result ) );
	CHECK( logNewSegments( result, n_new ) );

	CaptureDlg& dialog = *(CaptureDlg*)user_data;
	return dialog.appendTextFile( result, n_new );
}

HRESULT CaptureDlg::appendTextFile( Whisper::iTranscribeResult* results, uint32_t newSegments )
{
	if( nullptr == threadState.file || 0 == newSegments )
		return S_OK;

	using namespace Whisper;
	sTranscribeLength length;
	CHECK( results->getSize( length ) );

	const size_t len = length.countSegments;
	size_t i = len - newSegments;

	const sSegment* const segments = results->getSegments();
	CStringA str;
	for( ; i < len; i++ )
	{
		const sSegment& seg = segments[ i ];
		if( 0 != ( (uint32_t)threadState.flags & (uint32_t)eTextFlags::Timestamps ) )
		{
			str = "[";
			printTime( str, seg.time.begin );
			str += " --> ";
			printTime( str, seg.time.end );
			str += "]  ";
		}
		else
			str = "";

		str += seg.text;
		str += "\r\n";

		CHECK( threadState.file->Write( cstr( str ), (DWORD)str.GetLength() ) );
	}

	CHECK( threadState.file->Flush() );
	return S_OK;
}
