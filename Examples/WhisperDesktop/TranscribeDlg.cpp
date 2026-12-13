#include "stdafx.h"
#include "TranscribeDlg.h"
#include "Utils/logger.h"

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

static const LPCTSTR regValInput = L"sourceMedia";
static const LPCTSTR regValOutFormat = L"resultFormat";
static const LPCTSTR regValOutPath = L"resultPath";
static const LPCTSTR regValUseInputFolder = L"useInputFolder";
static const LPCTSTR regValCliModel = L"whisperCliModel";
static const LPCTSTR regValCliVadModel = L"whisperCliVadModel";
static const LPCTSTR regValCliVadEnabled = L"whisperCliVadEnabled";
static const LPCTSTR regValCliLanguage = L"whisperCliLanguage";
static const LPCTSTR regValCliOutputFormat = L"whisperCliOutputFormat";
static const LPCTSTR regValCliOutputPath = L"whisperCliOutputPath";
static const LPCTSTR regValCliAdvancedArgs = L"whisperCliAdvancedArguments";
static const std::array<LPCTSTR, 3> cliOutputExtensions = { L".srt", L".vtt", L".txt" };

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

static CString quoteCliPath( const CString& path )
{
	CString quoted = L"\"";
	quoted += path;
	quoted += L"\"";
	return quoted;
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
		cliOutputFormat.AddString( L"SubRip subtitles (.srt)" );
		cliOutputFormat.AddString( L"WebVTT subtitles (.vtt)" );
		cliOutputFormat.AddString( L"Text file (.txt)" );
		cliOutputFormat.AddString( L"No output file" );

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

	// Restore CLI settings independently from the built-in Whisper model.
	CString applicationDirectory;
	CString cliModel = appState.stringLoad( regValCliModel );
	CString cliVadModel = appState.stringLoad( regValCliVadModel );
	if( getApplicationDirectory( applicationDirectory ) )
	{
		if( cliModel.IsEmpty() )
		{
			CString candidate = applicationDirectory + L"ggml-large-v3-turbo.bin";
			if( !PathFileExists( candidate ) )
				candidate = applicationDirectory + L"WhisperCLI\\ggml-large-v3-turbo.bin";
			if( PathFileExists( candidate ) )
				cliModel = candidate;
		}
		if( cliVadModel.IsEmpty() )
		{
			CString candidate = applicationDirectory + L"ggml-silero-v6.2.0.bin";
			if( !PathFileExists( candidate ) )
				candidate = applicationDirectory + L"WhisperCLI\\ggml-silero-v6.2.0.bin";
			if( PathFileExists( candidate ) )
				cliVadModel = candidate;
		}
	}
	cliModelPath.SetWindowText( cliModel );
	cliVadModelPath.SetWindowText( cliVadModel );
	const uint32_t useVad = appState.dwordLoad( regValCliVadEnabled, cliVadModel.IsEmpty() ? 0u : 1u );
	cliVadEnabled.SetCheck( useVad ? BST_CHECKED : BST_UNCHECKED );

	CString cliLanguage = appState.stringLoad( regValCliLanguage );
	if( cliLanguage.IsEmpty() )
		cliLanguage = L"auto";
	cliLanguagePath.SetWindowText( cliLanguage );

	uint32_t cliFormat = appState.dwordLoad( regValCliOutputFormat, 0 );
	if( cliFormat > 3 )
		cliFormat = 0;
	cliOutputFormat.SetCurSel( (int)cliFormat );

	CString cliOutput = appState.stringLoad( regValCliOutputPath );
	if( cliOutput.IsEmpty() )
	{
		sourceMediaPath.GetWindowText( cliOutput );
		if( !cliOutput.IsEmpty() )
		{
			wchar_t* const buffer = cliOutput.GetBufferSetLength( cliOutput.GetLength() + 5 );
			PathRenameExtension( buffer, cliOutputExtensions[ cliFormat < 3 ? cliFormat : 0 ] );
			cliOutput.ReleaseBuffer();
		}
	}
	cliOutputPath.SetWindowText( cliOutput );
	cliArguments.SetWindowText( appState.stringLoad( regValCliAdvancedArgs ) );
	if( appState.boolLoad( regValUseInputFolder ) )
		useInputFolder.SetCheck( BST_CHECKED );
	BOOL unused;
	onOutFormatChange( 0, 0, nullptr, unused );
	updateCliOutputControls();
	updateCliVadControls();
	updateCliPreview();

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
	updateCliPreview();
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
	if( cliOutputPath.GetWindowTextLength() == 0 )
		setCliOutputPathExtension();
	updateCliPreview();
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


static const LPCTSTR cliModelFilter =
	L"Whisper model files (*.bin;*.gguf)\0*.bin;*.gguf\0All files (*.*)\0*.*\0\0";
static const LPCTSTR cliVadModelFilter =
	L"VAD model files (*.bin)\0*.bin\0All files (*.*)\0*.*\0\0";
static const LPCTSTR cliOutputFilters =
	L"SubRip subtitles (*.srt)\0*.srt\0WebVTT subtitles (*.vtt)\0*.vtt\0Text files (*.txt)\0*.txt\0\0";

void TranscribeDlg::onBrowseCliModel()
{
	CString path;
	cliModelPath.GetWindowText( path );
	if( getOpenFileName( m_hWnd, L"Select Whisper CLI model", cliModelFilter, path ) )
	{
		cliModelPath.SetWindowText( path );
		updateCliPreview();
	}
}

void TranscribeDlg::onBrowseCliVadModel()
{
	CString path;
	cliVadModelPath.GetWindowText( path );
	if( getOpenFileName( m_hWnd, L"Select Silero VAD model", cliVadModelFilter, path ) )
	{
		cliVadModelPath.SetWindowText( path );
		updateCliPreview();
	}
}

void TranscribeDlg::setCliOutputPathExtension()
{
	const int format = cliOutputFormat.GetCurSel();
	if( format < 0 || format >= (int)cliOutputExtensions.size() )
		return;

	CString path;
	cliOutputPath.GetWindowText( path );
	if( path.IsEmpty() )
		sourceMediaPath.GetWindowText( path );
	if( path.IsEmpty() )
		return;

	wchar_t* const buffer = path.GetBufferSetLength( path.GetLength() + 5 );
	const BOOL renamed = PathRenameExtension( buffer, cliOutputExtensions[ format ] );
	path.ReleaseBuffer();
	if( renamed )
		cliOutputPath.SetWindowText( path );
}

void TranscribeDlg::onBrowseCliOutput()
{
	DWORD filterIndex = (DWORD)cliOutputFormat.GetCurSel();
	if( filterIndex > 2 )
		filterIndex = 0;

	CString path;
	cliOutputPath.GetWindowText( path );
	if( path.IsEmpty() )
	{
		sourceMediaPath.GetWindowText( path );
		if( !path.IsEmpty() )
		{
			wchar_t* const buffer = path.GetBufferSetLength( path.GetLength() + 5 );
			PathRenameExtension( buffer, cliOutputExtensions[ filterIndex ] );
			path.ReleaseBuffer();
		}
	}

	if( !getSaveFileName( m_hWnd, L"Whisper CLI output file", cliOutputFilters, path, &filterIndex ) )
		return;

	if( filterIndex < cliOutputExtensions.size() )
	{
		wchar_t* const buffer = path.GetBufferSetLength( path.GetLength() + 5 );
		PathRenameExtension( buffer, cliOutputExtensions[ filterIndex ] );
		path.ReleaseBuffer();
		cliOutputFormat.SetCurSel( (int)filterIndex );
	}
	cliOutputPath.SetWindowText( path );
	updateCliOutputControls();
	updateCliPreview();
}

void TranscribeDlg::updateCliVadControls()
{
	const BOOL enabled = isChecked( cliVadEnabled ) ? TRUE : FALSE;
	cliVadModelPath.EnableWindow( enabled );
	cliVadModelBrowse.EnableWindow( enabled );
}

void TranscribeDlg::updateCliOutputControls()
{
	const BOOL enabled = cliOutputFormat.GetCurSel() != 3 ? TRUE : FALSE;
	cliOutputPath.EnableWindow( enabled );
	cliOutputBrowse.EnableWindow( enabled );
}

void TranscribeDlg::onCliVadChange()
{
	updateCliVadControls();
	updateCliPreview();
}

LRESULT TranscribeDlg::onCliSettingChange( UINT, INT, HWND, BOOL& )
{
	updateCliPreview();
	return 0;
}

LRESULT TranscribeDlg::onCliOutputChange( UINT, INT, HWND, BOOL& )
{
	setCliOutputPathExtension();
	updateCliOutputControls();
	updateCliPreview();
	return 0;
}

CString TranscribeDlg::makeCliArguments()
{
	CString model, audio, language, vadModel, outputPath, advanced;
	cliModelPath.GetWindowText( model );
	sourceMediaPath.GetWindowText( audio );
	cliLanguagePath.GetWindowText( language );
	cliVadModelPath.GetWindowText( vadModel );
	cliOutputPath.GetWindowText( outputPath );
	cliArguments.GetWindowText( advanced );
	model.Trim();
	audio.Trim();
	language.Trim();
	vadModel.Trim();
	outputPath.Trim();
	advanced.Trim();

	CString arguments;
	if( !model.IsEmpty() )
	{
		arguments += L"-m ";
		arguments += quoteCliPath( model );
		arguments += L" ";
	}
	if( !audio.IsEmpty() )
	{
		arguments += L"-f ";
		arguments += quoteCliPath( audio );
		arguments += L" ";
	}
	if( language.IsEmpty() )
		language = L"auto";
	arguments += L"-l ";
	arguments += language;
	arguments += L" ";
	if( isChecked( cliVadEnabled ) && !vadModel.IsEmpty() )
	{
		arguments += L"--vad -vm ";
		arguments += quoteCliPath( vadModel );
		arguments += L" ";
	}

	const int format = cliOutputFormat.GetCurSel();
	if( format >= 0 && format < 3 )
	{
		static const LPCTSTR outputFlags[] = { L"-osrt", L"-ovtt", L"-otxt" };
		arguments += outputFlags[ format ];
		arguments += L" ";
		if( !outputPath.IsEmpty() )
		{
			CString prefix = outputPath;
			wchar_t* const buffer = prefix.GetBuffer();
			PathRemoveExtension( buffer );
			prefix.ReleaseBuffer();
			arguments += L"-of ";
			arguments += quoteCliPath( prefix );
			arguments += L" ";
		}
	}
	if( !advanced.IsEmpty() )
	{
		arguments += advanced;
		arguments += L" ";
	}
	arguments.TrimRight();
	return arguments;
}

void TranscribeDlg::updateCliPreview()
{
	CString preview = L"WhisperCLI\\whisper-cli.exe ";
	preview += makeCliArguments();
	cliPreview.SetWindowText( preview );
}

void TranscribeDlg::onRunCli()
{
	CString model, audio, vadModel, outputPath;
	cliModelPath.GetWindowText( model );
	sourceMediaPath.GetWindowText( audio );
	cliVadModelPath.GetWindowText( vadModel );
	cliOutputPath.GetWindowText( outputPath );
	model.Trim();
	audio.Trim();
	vadModel.Trim();
	outputPath.Trim();

	if( model.IsEmpty() || !PathFileExists( model ) )
	{
		MessageBox( L"Select an existing Whisper model file.", L"Whisper CLI", MB_OK | MB_ICONWARNING );
		return;
	}
	if( audio.IsEmpty() || !PathFileExists( audio ) )
	{
		MessageBox( L"Select an existing audio file in the Transcribe File section.", L"Whisper CLI", MB_OK | MB_ICONWARNING );
		return;
	}
	if( isChecked( cliVadEnabled ) && ( vadModel.IsEmpty() || !PathFileExists( vadModel ) ) )
	{
		MessageBox( L"VAD is enabled, but the Silero VAD model file is missing. Select the model or disable VAD.", L"Whisper CLI", MB_OK | MB_ICONWARNING );
		return;
	}

	const int format = cliOutputFormat.GetCurSel();
	if( format < 0 || format > 3 )
	{
		MessageBox( L"Select a CLI output format.", L"Whisper CLI", MB_OK | MB_ICONWARNING );
		return;
	}
	if( format < 3 )
	{
		if( outputPath.IsEmpty() )
		{
			setCliOutputPathExtension();
			cliOutputPath.GetWindowText( outputPath );
			outputPath.Trim();
		}
		if( outputPath.IsEmpty() )
		{
			MessageBox( L"Choose an output file path.", L"Whisper CLI", MB_OK | MB_ICONWARNING );
			return;
		}
		if( PathFileExists( outputPath ) )
		{
			const int response = MessageBox( L"The CLI output file already exists.\nOverwrite it?", L"Confirm Overwrite", MB_ICONQUESTION | MB_YESNO );
			if( response != IDYES )
				return;
		}
	}

	if( cliProcess != nullptr )
	{
		DWORD exitCode = 0;
		if( GetExitCodeProcess( cliProcess, &exitCode ) && exitCode == STILL_ACTIVE )
		{
			MessageBox( L"Whisper CLI is already running.", L"Whisper CLI", MB_OK | MB_ICONINFORMATION );
			return;
		}
		CloseHandle( cliProcess );
		cliProcess = nullptr;
	}

	CString applicationDirectory;
	if( !getApplicationDirectory( applicationDirectory ) )
	{
		reportError( m_hWnd, L"Unable to determine the application folder", L"Whisper CLI", getLastHr() );
		return;
	}
	const CString cliDirectory = applicationDirectory + L"WhisperCLI\\";
	const CString cliPath = cliDirectory + L"whisper-cli.exe";
	if( !PathFileExists( cliPath ) )
	{
		reportError(
			m_hWnd,
			L"whisper-cli.exe was not found in the WhisperCLI subfolder. Create a folder named WhisperCLI beside WhisperDesktop.exe, then extract the contents of the ZIP's Release folder into it.",
			L"Whisper CLI",
			HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ) );
		return;
	}

	CString arguments = makeCliArguments();
	CString commandLine = L"\"";
	commandLine += cliPath;
	commandLine += L"\" ";
	commandLine += arguments;

	STARTUPINFOW startup{};
	startup.cb = sizeof( startup );
	PROCESS_INFORMATION process{};
	const BOOL created = CreateProcessW(
		cliPath, commandLine.GetBuffer(), nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE,
		nullptr, cliDirectory, &startup, &process );
	commandLine.ReleaseBuffer();
	if( !created )
	{
		const DWORD error = GetLastError();
		reportError( m_hWnd, L"Unable to start whisper-cli.exe", L"Whisper CLI", HRESULT_FROM_WIN32( error ) );
		return;
	}

	CloseHandle( process.hThread );
	cliProcess = process.hProcess;

	appState.stringStore( regValCliModel, model );
	appState.stringStore( regValCliVadModel, vadModel );
	appState.dwordStore( regValCliVadEnabled, isChecked( cliVadEnabled ) ? 1u : 0u );
	CString language;
	cliLanguagePath.GetWindowText( language );
	appState.stringStore( regValCliLanguage, language );
	appState.dwordStore( regValCliOutputFormat, (uint32_t)format );
	appState.stringStore( regValCliOutputPath, outputPath );
	CString advanced;
	cliArguments.GetWindowText( advanced );
	appState.stringStore( regValCliAdvancedArgs, advanced );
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
	switch( transcribeArgs.visualState )
	{
	case eVisualState::Running:
		transcribeArgs.visualState = eVisualState::Stopping;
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

	setPending( true );
	transcribeArgs.visualState = eVisualState::Running;
	transcribeButton.SetWindowText( L"Stop" );
	work.post();
}

void __stdcall TranscribeDlg::poolCallback() noexcept
{
	HRESULT hr = transcribe();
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
	const bool prematurely = ( transcribeArgs.visualState == eVisualState::Stopping );
	transcribeArgs.visualState = eVisualState::Idle;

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

	MessageBox( message, L"Transcribe Completed", MB_OK | MB_ICONINFORMATION );
	return 0;
}

void TranscribeDlg::getThreadError()
{
	getLastError( transcribeArgs.errorMessage );
}

#define CHECK_EX( hr ) { const HRESULT __hr = ( hr ); if( FAILED( __hr ) ) { getThreadError(); return __hr; } }

HRESULT TranscribeDlg::transcribe()
{
	transcribeArgs.startTime = GetTickCount64();
	clearLastError();
	transcribeArgs.errorMessage = L"";

	using namespace Whisper;
	const eOutputFormat format = transcribeArgs.format;
	CComPtr<iAudioReader> reader;
	CComPtr<iAudioBuffer> fullBuffer;

	CHECK_EX( appState.mediaFoundation->openAudioFile( transcribeArgs.pathMedia, false, &reader ) );
	if( format == eOutputFormat::SubRipWords )
	    CHECK_EX( appState.mediaFoundation->loadAudioFile( transcribeArgs.pathMedia, false, &fullBuffer ) );
	CAtlFile outputFile;
	if( format != eOutputFormat::None )
		CHECK( outputFile.Create( transcribeArgs.pathOutput, GENERIC_WRITE, 0, CREATE_ALWAYS ) );

	transcribeArgs.resultFlags = eResultFlags::Timestamps | eResultFlags::Tokens;

	CComPtr<iContext> context;
	CHECK_EX( appState.model->createContext( &context ) );

	sFullParams fullParams;
	CHECK_EX( context->fullDefaultParams( eSamplingStrategy::Greedy, &fullParams ) );
	fullParams.language = transcribeArgs.language;
	fullParams.setFlag( eFullParamsFlags::Translate, transcribeArgs.translate );
	fullParams.resetFlag( eFullParamsFlags::PrintRealtime );
	// The word-level subtitles need the token-level DTW timestamps; they cost one
	// extra decode pass per 30 seconds window, so only pay it for that output format.
	if( transcribeArgs.format == eOutputFormat::SubRipWords )
		fullParams.setFlag( eFullParamsFlags::TokenTimestamps );

	// Setup the callbacks
	fullParams.new_segment_callback = &newSegmentCallbackStatic;
	fullParams.new_segment_callback_user_data = this;
	fullParams.encoder_begin_callback = &encoderBeginCallback;
	fullParams.encoder_begin_callback_user_data = this;

	// Setup the progress indication sink
	sProgressSink progressSink{ &progressCallbackStatic, this };
	// Run the transcribe
	if( format == eOutputFormat::SubRipWords )
	{
	    CHECK_EX( context->runFull( fullParams, fullBuffer ) );
	}
	else
	{
	    CHECK_EX( context->runStreamed( fullParams, progressSink, reader ) );
	}

	// Once finished, query duration of the audio.
	// The duration before the processing is sometimes different, by 20 seconds for the file in that issue:
	// https://github.com/Const-me/Whisper/issues/4
	CHECK_EX( reader->getDuration( transcribeArgs.mediaDuration ) );

	context->timingsPrint();

	if( format == eOutputFormat::None )
		return S_OK;

	CComPtr<iTranscribeResult> result;
	CHECK_EX( context->getResults( transcribeArgs.resultFlags, &result ) );

	sTranscribeLength len;
	CHECK_EX( result->getSize( len ) );
	const sSegment* const segments = result->getSegments();

	switch( format )
	{
	case eOutputFormat::Text:
		return writeTextFile( segments, len.countSegments, outputFile, false );
	case eOutputFormat::TextTimestamps:
		return writeTextFile( segments, len.countSegments, outputFile, true );
	case eOutputFormat::SubRip:
		return writeSubRip( segments, len.countSegments, outputFile );
	case eOutputFormat::SubRipWords:
	{
		const sToken* const tokens = result->getTokens();
		return writeSubRipWords( segments, len.countSegments, tokens, outputFile );
	}
	case eOutputFormat::WebVTT:
		return writeWebVTT( segments, len.countSegments, outputFile );
	default:
		return E_FAIL;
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
	CStringA line;
	uint32_t cue = 0;
	for( size_t i = 0; i < length; i++ )
	{
		const sSegment& seg = segments[ i ];

		// Group the text tokens of the segment into words: a new word starts at a token
		// which begins with a space. The DTW times of the tokens are the cue bounds;
		// when the segment has none (the flag was off, or the model has no preset),
		// fall back to one cue per segment, like the plain SubRip writer.
		bool hasDtw = false;
		for( uint32_t j = 0; j < seg.countTokens; j++ )
		{
			if( tokens[ seg.firstToken + j ].timeDtw.ticks > 0 )
			{
				hasDtw = true;
				break;
			}
		}
		if( !hasDtw )
		{
			cue++;
			line.Format( "%u\r\n", cue );
			printTime( line, seg.time.begin, true );
			line += " --> ";
			printTime( line, seg.time.end, true );
			line += "\r\n";
			line += skipBlank( seg.text );
			line += "\r\n\r\n";
			CHECK( write( file, line ) );
			continue;
		}

		uint64_t wordBegin = 0;
		CStringA wordText;
		for( uint32_t j = 0; j < seg.countTokens; j++ )
		{
			const sToken& tok = tokens[ seg.firstToken + j ];
			if( ( tok.flags & eTokenFlags::Special ) || nullptr == tok.text )
				continue;

			const bool startsWord = ( 0 == j ) || ( tok.text[ 0 ] == ' ' );
			if( startsWord && !wordText.IsEmpty() )
			{
				// Emit the previous word
				cue++;
				uint64_t wordEnd = tok.timeDtw.ticks;
				if( wordEnd < wordBegin )
					wordEnd = wordBegin;
				if( wordEnd > wordBegin )
				{
					line.Format( "%u\r\n", cue );
					printTime( line, sTimeSpan{ wordBegin }, true );
					line += " --> ";
					printTime( line, sTimeSpan{ wordEnd }, true );
					line += "\r\n";
					line += skipBlank( wordText );
					line += "\r\n\r\n";
					CHECK( write( file, line ) );
				}
				wordText.Empty();
			}
			if( 0 == wordText.GetLength() )
				wordBegin = tok.timeDtw.ticks;
			wordText += tok.text;
		}
		if( !wordText.IsEmpty() )
		{
			cue++;
			uint64_t wordEnd = seg.time.end.ticks;
			if( wordEnd < wordBegin )
				wordEnd = wordBegin;
			line.Format( "%u\r\n", cue );
			printTime( line, sTimeSpan{ wordBegin }, true );
			line += " --> ";
			printTime( line, sTimeSpan{ wordEnd }, true );
			line += "\r\n";
			line += skipBlank( wordText );
			line += "\r\n\r\n";
			CHECK( write( file, line ) );
		}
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
	const eVisualState visualState = dlg->transcribeArgs.visualState;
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