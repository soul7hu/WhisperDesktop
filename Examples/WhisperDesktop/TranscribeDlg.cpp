#include "stdafx.h"
#include "TranscribeDlg.h"
#include "Utils/logger.h"
#include "SileroVad.h"
#include "VadPlan.h"
#include "GgufCli.h"
#include "OutputPath.h"
#include "TechnicalRefinement.h"
#include <deque>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#pragma comment(lib, "Mfplat.lib")
#pragma comment(lib, "mfuuid.lib")
#include "../../Whisper/Whisper/DtwWordTiming.h"
#include <atlcom.h>
#include <richedit.h>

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
enum : WPARAM
{
	transcribeStageStarting = 1,
	transcribeStagePreparingAudio,
	transcribeStageLoadingVulkan,
	transcribeStageVulkanRunning,
	transcribeStageRestoringModel,
	transcribeStageBuiltin
};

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
static const LPCTSTR regValVulkanEnabled = L"vulkanEngineEnabled";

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
			transcribeOutFormat, useInputFolder, vulkanEnabled, GetDlgItem( IDC_REFINE_TERMS ),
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
		vulkanEnabled.SetCheck( appState.dwordLoad( regValVulkanEnabled, 0u ) ? BST_CHECKED : BST_UNCHECKED );

	if( appState.boolLoad( regValUseInputFolder ) )
		useInputFolder.SetCheck( BST_CHECKED );
	BOOL unused;
	onOutFormatChange( 0, 0, nullptr, unused );
	updateVadControls();
		updateVulkanControls();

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

static bool findVulkanEngine( CString& exePath, bool gguf = false )
{
	CString directory;
	if( !getApplicationDirectory( directory ) )
		return false;
	exePath = directory + ( gguf ? L"gguf-vulkan\\transcribe-cli.exe" : L"vulkan\\whisper-cli.exe" );
	return PathFileExists( exePath ) != FALSE;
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

	static HMODULE loadRefinementRichEdit() noexcept
	{
		// RICHEDIT50W is registered by Msftedit.dll. Keep the module loaded for
		// the lifetime of the process because the review dialog uses that class.
		static HMODULE module = ::LoadLibraryW( L"Msftedit.dll" );
		return module;
	}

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
		HWND transcript = nullptr;
		bool transcriptMode = false;
		bool originalHadBom = false;
		bool restoreLfOnly = false;
		std::string transcriptBaseline;
		std::string savedTranscript;

		static void insertColumn( HWND listView, int index, LPCTSTR title, int width )
		{
			LVCOLUMN column{};
			column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
			column.pszText = const_cast<LPTSTR>( title );
			column.cx = width;
			column.fmt = LVCFMT_LEFT;
			ListView_InsertColumn( listView, index, &column );
		}

		static std::string toCrlf( const std::string& source )
		{
			std::string result;
			result.reserve( source.size() + 16 );
			for( size_t i = 0; i < source.size(); ++i )
			{
				if( source[i] == '\r' ) continue;
				if( source[i] == '\n' ) result += "\r\n";
				else result += source[i];
			}
			return result;
		}

		static bool isRtlWideLine( const std::wstring& line ) noexcept
		{
			for( wchar_t ch : line )
			{
				const uint32_t c = (uint16_t)ch;
				if( ( c >= 0x0590 && c <= 0x08ff ) ||
					( c >= 0xfb1d && c <= 0xfdff ) ||
					( c >= 0xfe70 && c <= 0xfeff ) )
					return true;
			}
			return false;
		}

		std::wstring readRichLine( LONG start, LONG length ) const
		{
			if( length <= 0 ) return {};
			std::wstring line( (size_t)length + 1, L'\0' );
			TEXTRANGEW range{};
			range.chrg.cpMin = start;
			range.chrg.cpMax = start + length;
			range.lpstrText = line.data();
			::SendMessageW( transcript, EM_GETTEXTRANGE, 0, (LPARAM)&range );
			line.resize( (size_t)length );
			return line;
		}

		void setProtectedRange( LONG begin, LONG end )
		{
			if( end <= begin ) return;
			CHARRANGE range{ begin, end };
			::SendMessageW( transcript, EM_EXSETSEL, 0, (LPARAM)&range );

			CHARFORMAT2W formatInfo{};
			formatInfo.cbSize = sizeof( formatInfo );
			formatInfo.dwMask = CFM_PROTECTED;
			formatInfo.dwEffects = CFE_PROTECTED;
			::SendMessageW( transcript, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&formatInfo );
		}

		void applyTranscriptFormatting()
		{
			const LRESULT lineCount = ::SendMessageW( transcript, EM_GETLINECOUNT, 0, 0 );
			std::vector<LONG> starts( (size_t)std::max<LRESULT>( 0, lineCount ), -1 );
			std::vector<LONG> lengths( starts.size(), 0 );
			std::vector<std::wstring> lines( starts.size() );

			for( size_t i = 0; i < starts.size(); ++i )
			{
				starts[i] = (LONG)::SendMessageW( transcript, EM_LINEINDEX, (WPARAM)i, 0 );
				if( starts[i] < 0 ) continue;
				lengths[i] = (LONG)::SendMessageW( transcript, EM_LINELENGTH, (WPARAM)starts[i], 0 );
				lines[i] = readRichLine( starts[i], lengths[i] );

				if( lengths[i] > 0 )
				{
					CHARRANGE selected{ starts[i], starts[i] + lengths[i] };
					::SendMessageW( transcript, EM_EXSETSEL, 0, (LPARAM)&selected );

					PARAFORMAT2 paragraph{};
					paragraph.cbSize = sizeof( paragraph );
					paragraph.dwMask = PFM_RTLPARA | PFM_ALIGNMENT;
					const bool rtl = isRtlWideLine( lines[i] );
					paragraph.wEffects = rtl ? PFE_RTLPARA : 0;
					paragraph.wAlignment = rtl ? PFA_RIGHT : PFA_LEFT;
					::SendMessageW( transcript, EM_SETPARAFORMAT, 0, (LPARAM)&paragraph );
				}
			}

			// Clear inherited protected effects before marking the structural fields.
			CHARRANGE allText{ 0, -1 };
			::SendMessageW( transcript, EM_EXSETSEL, 0, (LPARAM)&allText );
			CHARFORMAT2W clearProtection{};
			clearProtection.cbSize = sizeof( clearProtection );
			clearProtection.dwMask = CFM_PROTECTED;
			clearProtection.dwEffects = 0;
			::SendMessageW( transcript, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&clearProtection );

			for( size_t i = 0; i < lines.size(); ++i )
			{
				if( starts[i] < 0 || lengths[i] <= 0 ) continue;
				const std::wstring& line = lines[i];
				const size_t arrow = line.find( L"-->" );

				if( format == WhisperDesktop::Refinement::Format::Text )
				{
					const size_t open = line.find( L'[' );
					const size_t close = open == std::wstring::npos ? std::wstring::npos : line.find( L']', open + 1 );
					if( open != std::wstring::npos && close != std::wstring::npos &&
						arrow != std::wstring::npos && arrow < close )
					{
						std::string stamp;
						for( size_t p = open + 1; p < close; ++p )
						{
							if( line[p] > 0x7f ) { stamp.clear(); break; }
							stamp.push_back( (char)line[p] );
						}
						uint64_t begin = 0, end = 0;
						if( !stamp.empty() && WhisperDesktop::Refinement::parseTimeRange( stamp, begin, end ) )
							setProtectedRange( starts[i] + (LONG)open, starts[i] + (LONG)close + 1 );
					}
				}
				else if( arrow != std::wstring::npos )
				{
					// Protect the entire timecode line and its paragraph break.
					const LONG end = i + 1 < starts.size() && starts[i + 1] >= 0 ?
						starts[i + 1] : starts[i] + lengths[i];
					setProtectedRange( starts[i], end );
				}
				else if( format == WhisperDesktop::Refinement::Format::Srt &&
					i + 1 < lines.size() && lines[i + 1].find( L"-->" ) != std::wstring::npos )
				{
					const bool onlyDigits = !line.empty() &&
						line.find_first_not_of( L"0123456789 \t" ) == std::wstring::npos;
					if( onlyDigits )
					{
						const LONG end = i + 1 < starts.size() && starts[i + 1] >= 0 ?
							starts[i + 1] : starts[i] + lengths[i];
						setProtectedRange( starts[i], end );
					}
				}
			}

			CHARRANGE caret{ 0, 0 };
			::SendMessageW( transcript, EM_EXSETSEL, 0, (LPARAM)&caret );
		}

		bool loadTranscriptControl()
		{
			std::string display = transcriptBaseline;
			if( originalHadBom ) display.erase( 0, 3 );
			display = toCrlf( display );

			const int wideLength = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS,
				display.data(), (int)display.size(), nullptr, 0 );
			if( wideLength < 0 || ( wideLength == 0 && !display.empty() ) ) return false;
			std::vector<wchar_t> wide( (size_t)wideLength + 1, L'\0' );
			if( wideLength > 0 && !MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS,
				display.data(), (int)display.size(), wide.data(), wideLength ) ) return false;

			// Rich Edit has a 64K default in older versions; raise the cap before
			// loading so a long subtitle file is never silently truncated.
			::SendMessageW( transcript, EM_EXLIMITTEXT, 0, 4 * 1024 * 1024 );
			if( !::SetWindowTextW( transcript, wide.data() ) ) return false;
			const LRESULT eventMask = ::SendMessageW( transcript, EM_GETEVENTMASK, 0, 0 );
			::SendMessageW( transcript, EM_SETEVENTMASK, 0, eventMask | ENM_PROTECTED );
			applyTranscriptFormatting();
			::SendMessageW( transcript, EM_EMPTYUNDOBUFFER, 0, 0 );

			transcriptMode = true;
			::ShowWindow( list, SW_HIDE );
			::ShowWindow( transcript, SW_SHOW );
			::ShowWindow( GetDlgItem( IDC_REFINEMENT_SELECT_ALL ), SW_HIDE );
			::ShowWindow( GetDlgItem( IDC_REFINEMENT_SELECT_NONE ), SW_HIDE );
			::ShowWindow( GetDlgItem( IDC_REFINEMENT_EDIT_ORIGINAL ), SW_HIDE );
			::ShowWindow( GetDlgItem( IDC_REFINEMENT_RESET ), SW_SHOW );
			SetDlgItemText( IDC_REFINEMENT_COUNT,
				L"Persian paragraphs are displayed right-to-left. Cue numbers and timestamps are locked; edit subtitle text only." );
			SetDlgItemText( IDOK, L"Save refined copy" );
			::SetFocus( transcript );
			return true;
		}

		bool showTranscript( const std::string& source )
		{
			transcriptBaseline = WhisperDesktop::Refinement::stripRtlMarks(
				WhisperDesktop::Refinement::stripBidiIsolates( source, format ) );
			originalHadBom = transcriptBaseline.compare( 0, 3, "\xef\xbb\xbf" ) == 0;
			restoreLfOnly = originalFile.find( "\r\n" ) == std::string::npos &&
				originalFile.find( '\n' ) != std::string::npos;
			return loadTranscriptControl();
		}

		bool finishTranscript()
		{
			const int capacity = ::GetWindowTextLengthW( transcript );
			if( capacity <= 0 ) return false;
			std::vector<wchar_t> wide( (size_t)capacity + 1, L'\0' );
			const int length = ::GetWindowTextW( transcript, wide.data(), capacity + 1 );
			if( length <= 0 ) return false;
			const int byteLength = WideCharToMultiByte( CP_UTF8, WC_ERR_INVALID_CHARS,
				wide.data(), length, nullptr, 0, nullptr, nullptr );
			if( byteLength <= 0 ) return false;
			std::string edited( (size_t)byteLength, '\0' );
			if( !WideCharToMultiByte( CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(), length,
				edited.data(), byteLength, nullptr, nullptr ) ) return false;
			if( restoreLfOnly )
			{
				std::string normalized;
				normalized.reserve( edited.size() );
				for( size_t i = 0; i < edited.size(); ++i )
				{
					if( edited[i] == '\r' && i + 1 < edited.size() && edited[i + 1] == '\n' )
						continue;
					normalized += edited[i];
				}
				edited.swap( normalized );
			}
			if( originalHadBom ) edited.insert( 0, "\xef\xbb\xbf" );
			if( edited.size() > 4 * 1024 * 1024 )
			{
				::MessageBox( m_hWnd, L"The edited transcript exceeds the 4 MiB safety limit.",
					L"Review transcript", MB_OK | MB_ICONWARNING );
				return false;
			}
			if( !WhisperDesktop::Refinement::sameSubtitleTiming( transcriptBaseline, edited, format ) )
			{
				SetDlgItemText( IDC_REFINEMENT_COUNT,
					L"Timing or cue numbering changed unexpectedly. Use Reset edits to restore the loaded version." );
				::MessageBox( m_hWnd,
					L"A subtitle cue number, timestamp, or cue boundary differs from the version loaded for editing. These fields are normally locked. Click 'Reset edits' to restore the loaded text and timing; then edit the subtitle wording only.",
					L"Subtitle structure changed", MB_OK | MB_ICONWARNING );
				return false;
			}

			std::string marked = WhisperDesktop::Refinement::addRtlMarks( edited, format );
			if( marked.size() > 4 * 1024 * 1024 )
			{
				::MessageBox( m_hWnd, L"The RTL-formatted transcript exceeds the 4 MiB safety limit.",
					L"Review transcript", MB_OK | MB_ICONWARNING );
				return false;
			}
			savedTranscript = std::move( marked );
			EndDialog( IDOK );
			return true;
		}

	public:
		static constexpr UINT IDD = IDD_REFINE_REVIEW;

		explicit RefinementReviewDlg( const std::vector<RefinementReviewRow>& reviewRows,
			size_t count, const std::string& source,
			const std::vector<WhisperDesktop::Refinement::EditGroup>& editGroups,
			WhisperDesktop::Refinement::Format sourceFormat ) :
			rows( reviewRows ), groups( editGroups ), originalFile( source ),
			format( sourceFormat ), totalOccurrences( count ) { }

		const std::string& editedTranscript() const noexcept { return savedTranscript; }

		BEGIN_MSG_MAP( RefinementReviewDlg )
			MESSAGE_HANDLER( WM_INITDIALOG, OnInitDialog )
			COMMAND_ID_HANDLER( IDC_REFINEMENT_SELECT_ALL, OnSelectAll )
			COMMAND_ID_HANDLER( IDC_REFINEMENT_SELECT_NONE, OnSelectNone )
			COMMAND_ID_HANDLER( IDC_REFINEMENT_EDIT_ORIGINAL, OnEditOriginal )
			COMMAND_ID_HANDLER( IDC_REFINEMENT_RESET, OnReset )
			MESSAGE_HANDLER( WM_NOTIFY, OnNotify )
			COMMAND_ID_HANDLER( IDOK, OnApply )
			COMMAND_ID_HANDLER( IDCANCEL, OnCancel )
		END_MSG_MAP()

		LRESULT OnInitDialog( UINT, WPARAM, LPARAM, BOOL& bHandled )
		{
			bHandled = TRUE;
			list = GetDlgItem( IDC_REFINEMENT_LIST );
			transcript = GetDlgItem( IDC_REFINEMENT_TRANSCRIPT );
			::ShowWindow( GetDlgItem( IDC_REFINEMENT_RESET ), SW_HIDE );
			if( !::IsWindow( list ) || !::IsWindow( transcript ) )
			{
				EndDialog( IDCANCEL );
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
			summary.Format( L"%zu distinct suggestions across %zu occurrences. Review suggestions or open the full transcript.",
				rows.size(), totalOccurrences );
			SetDlgItemText( IDC_REFINEMENT_COUNT, summary );
			::ShowWindow( GetDlgItem( IDC_REFINEMENT_RESET ), SW_HIDE );
			::ShowWindow( transcript, SW_HIDE );
			CenterWindow( GetParent() );
			if( rows.empty() )
			{
				if( !showTranscript( originalFile ) ) EndDialog( IDCANCEL );
				return FALSE;
			}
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
			if( !showTranscript( originalFile ) )
				::MessageBox( m_hWnd, L"Could not load the transcript into the editor.",
					L"Review transcript", MB_OK | MB_ICONERROR );
			return 0;
		}

		LRESULT OnApply( UINT, INT, HWND, BOOL& )
		{
			if( transcriptMode )
			{
				finishTranscript();
				return 0;
			}

			std::vector<size_t> selectedRows;
			for( int i = 0; i < ListView_GetItemCount( list ); ++i )
				if( ListView_GetCheckState( list, i ) )
					selectedRows.push_back( (size_t)i );
			if( selectedRows.empty() )
			{
				::MessageBox( m_hWnd, L"Select at least one suggestion, or choose Edit transcript.",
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
			output = WhisperDesktop::Refinement::stripBidiIsolates( output, format );
			if( !showTranscript( output ) )
				::MessageBox( m_hWnd, L"Could not load the refined transcript into the editor.",
					L"Review transcript", MB_OK | MB_ICONERROR );
			return 0;
		}


		LRESULT OnReset( UINT, INT, HWND, BOOL& )
		{
			const int answer = ::MessageBoxW( m_hWnd,
				L"Discard your manual transcript edits and restore the text and timing exactly as they were loaded into this editor?",
				L"Reset transcript edits", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2 );
			if( answer != IDYES ) return 0;

			if( !loadTranscriptControl() )
				::MessageBoxW( m_hWnd, L"Could not restore the transcript. The current text has not been saved.",
					L"Reset failed", MB_OK | MB_ICONERROR );
			return 0;
		}

		LRESULT OnNotify( UINT, WPARAM, LPARAM lParam, BOOL& bHandled )
		{
			const NMHDR* header = reinterpret_cast<const NMHDR*>( lParam );
			if( header && header->hwndFrom == transcript && header->code == EN_PROTECTED )
			{
				SetDlgItemText( IDC_REFINEMENT_COUNT,
					L"That field is locked. Cue numbers and timestamps cannot be edited; change the subtitle wording instead." );
				::MessageBeep( MB_ICONWARNING );
				bHandled = TRUE;
				return 1; // EN_PROTECTED: nonzero prevents the attempted edit.
			}
			bHandled = FALSE;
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
		if( FAILED( createVadSpeechBuffer( pcm + firstSample, lastSample - firstSample, 0, clip ) ) )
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

		if( !loadRefinementRichEdit() )
			return transcribeError( L"Windows Rich Edit (Msftedit.dll) is unavailable; the protected transcript editor cannot be opened." );

		RefinementReviewDlg reviewDialog( reviewRows, edits.size(), file, groups, format );
		const INT_PTR reviewResult = reviewDialog.DoModal( m_hWnd );
		if( reviewResult == -1 )
			return transcribeError( L"Could not open the terminology review window.", HRESULT_FROM_WIN32( GetLastError() ) );
		if( reviewResult != IDOK ) return;

		const std::string& output = reviewDialog.editedTranscript();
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

void TranscribeDlg::updateVulkanControls()
{
	CString exePath;
	const bool found = findVulkanEngine( exePath ) || findVulkanEngine( exePath, true );
	if( found )
		vulkanEnabled.SetWindowText( L"Use the Vulkan engine for long files (over 5 minutes)" );
	else
	{
		vulkanEnabled.SetCheck( BST_UNCHECKED );
		vulkanEnabled.SetWindowText( L"Optional Vulkan engines not installed" );
	}
	vulkanEnabled.EnableWindow( found ? TRUE : FALSE );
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
		transcribeArgs.replaceOutput = false;
		if( PathFileExists( transcribeArgs.pathOutput ) )
		{
			const int resp = MessageBox(
				L"The output file already exists.\n\nYes: replace it after successful transcription.\nNo: create a numbered copy.",
				L"Output file already exists", MB_ICONQUESTION | MB_YESNO );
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
	transcribeArgs.useVulkan = ( vulkanEnabled.GetCheck() == BST_CHECKED );
	appState.dwordStore( regValVulkanEnabled, transcribeArgs.useVulkan ? 1u : 0u );

	setPending( true );
	::SetWindowText( GetDlgItem( IDC_PENDING_TEXT ), L"Starting transcription..." );
	progressBar.PostMessage( PBM_SETPOS, 0, 0 );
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
			const DWORD moveFlags = transcribeArgs.replaceOutput ? MOVEFILE_REPLACE_EXISTING : 0;
			if( !MoveFileExW( transcribeArgs.pathOutput, finalPath, moveFlags ) )
			{
				hr = HRESULT_FROM_WIN32( GetLastError() );
				DeleteFileW( transcribeArgs.pathOutput );
			}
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
	updateVulkanControls();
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

		// The Vulkan engine releases the model while it runs. When it can't be loaded again, the model screen can
		if( nullptr == appState.model )
		EndDialog( IDC_BACK );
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

	if( prematurely && transcribeArgs.vulkanUsed )
	{
		MessageBox( L"Vulkan transcription was stopped before completion. This engine only saves its result at the end, so no output file was saved.", L"Transcription stopped", MB_OK | MB_ICONINFORMATION );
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
	// Which engine did the work. A stop before the engine was chosen leaves the line out
	if( transcribeArgs.vulkanUsed )
		message += L"\n\nEngine: Vulkan (whisper.cpp)";
	else if( !transcribeArgs.useVulkan )
		message += L"\n\nEngine: built-in WhisperDesktop";
	else if( !transcribeArgs.vulkanSkipReason.IsEmpty() )
	{
		message += L"\n\nEngine: built-in WhisperDesktop, not Vulkan\nReason: ";
		message += transcribeArgs.vulkanSkipReason;
	}
	if( !transcribeArgs.vadNote.IsEmpty() )
	{
		message += L"\n\n";
		message += transcribeArgs.vadNote;
	}

	MessageBox( message, L"Transcribe Completed", MB_OK | MB_ICONINFORMATION );
	return 0;
}

LRESULT TranscribeDlg::onCallbackStage( UINT, WPARAM stage, LPARAM, BOOL& )
{
	LPCTSTR text = L"Working...";
	switch( stage )
	{
	case transcribeStageStarting: text = L"Starting transcription..."; break;
	case transcribeStagePreparingAudio: text = L"Preparing audio for Vulkan..."; break;
	case transcribeStageLoadingVulkan: text = L"Loading the Vulkan model onto the GPU..."; break;
	case transcribeStageVulkanRunning: text = L"Transcribing with Vulkan..."; break;
	case transcribeStageRestoringModel: text = L"Finishing transcription and restoring the built-in model..."; break;
	case transcribeStageBuiltin: text = L"Transcribing with the built-in Whisper engine..."; break;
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
	// Runs a console program without a window and gives the lines it prints to the callback.
	// The callback returns false to stop the program. Returns S_FALSE when the program was stopped, S_OK when it finished.
	template<class OnLine>
	HRESULT runHiddenProcess( const std::wstring& commandLine, const wchar_t* directory, const std::atomic<bool>& cancel, DWORD& exitCode, OnLine&& onLine )
	{
		exitCode = 0;
		CHandle job( CreateJobObjectW( nullptr, nullptr ) );
		if( !job )
			return HRESULT_FROM_WIN32( GetLastError() );
		JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
		info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
		if( !SetInformationJobObject( job, JobObjectExtendedLimitInformation, &info, sizeof( info ) ) )
			return HRESULT_FROM_WIN32( GetLastError() );

		SECURITY_ATTRIBUTES sa{};
		sa.nLength = sizeof( sa );
		sa.bInheritHandle = TRUE;
		HANDLE readEnd = nullptr, writeEnd = nullptr;
		if( !CreatePipe( &readEnd, &writeEnd, &sa, 0 ) )
			return HRESULT_FROM_WIN32( GetLastError() );
		CHandle pipeRead( readEnd ), pipeWrite( writeEnd );
		if( !SetHandleInformation( readEnd, HANDLE_FLAG_INHERIT, 0 ) )
			return HRESULT_FROM_WIN32( GetLastError() );

		CHandle nullInput( CreateFileW( L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr ) );
		if( !nullInput )
			return HRESULT_FROM_WIN32( GetLastError() );
		STARTUPINFOW si{};
		si.cb = sizeof( si );
		si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
		si.wShowWindow = SW_HIDE;
		si.hStdInput = nullInput;
		si.hStdOutput = writeEnd;
		si.hStdError = writeEnd;
		PROCESS_INFORMATION pi{};
		std::wstring cmd = commandLine;
		if( !CreateProcessW( nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, directory, &si, &pi ) )
			return HRESULT_FROM_WIN32( GetLastError() );
		CHandle process( pi.hProcess ), mainThread( pi.hThread );

		// Keep the child tied to this process. Fail closed rather than leave an untracked CLI running.
		if( !AssignProcessToJobObject( job, pi.hProcess ) )
		{
			const HRESULT hr = HRESULT_FROM_WIN32( GetLastError() );
			TerminateProcess( pi.hProcess, 1 );
			WaitForSingleObject( pi.hProcess, 5000 );
			return hr;
		}
		if( ResumeThread( pi.hThread ) == (DWORD)-1 )
		{
			const HRESULT hr = HRESULT_FROM_WIN32( GetLastError() );
			TerminateProcess( pi.hProcess, 1 );
			WaitForSingleObject( pi.hProcess, 5000 );
			return hr;
		}
		pipeWrite.Close();

		std::string pending;
		char buffer[ 4096 ];
		bool exited = false;
		bool stopped = false;
		while( true )
		{
			const size_t scanned = pending.size();
			bool gotData = false;
			DWORD available = 0;
			if( PeekNamedPipe( readEnd, nullptr, 0, nullptr, &available, nullptr ) && available > 0 )
			{
				DWORD got = 0;
				if( ReadFile( readEnd, buffer, std::min<DWORD>( available, (DWORD)sizeof( buffer ) ), &got, nullptr ) && got > 0 )
				{
					pending.append( buffer, got );
					gotData = true;
				}
			}
			size_t from = 0;
			for( size_t i = scanned; i < pending.size(); i++ )
			{
				if( pending[ i ] != '\n' && pending[ i ] != '\r' )
					continue;
				if( i > from && !onLine( pending.substr( from, i - from ) ) )
					stopped = true;
				from = i + 1;
			}
			pending.erase( 0, from );
			if( pending.size() > 32u * 1024 * 1024 )
				stopped = true;

			if( stopped || cancel.load( std::memory_order_relaxed ) )
			{
				TerminateProcess( pi.hProcess, 1 );
				WaitForSingleObject( pi.hProcess, 5000 );
				GetExitCodeProcess( pi.hProcess, &exitCode );
				return S_FALSE;
			}
			if( gotData )
				continue;
			if( exited )
				break;
			exited = ( WaitForSingleObject( pi.hProcess, 50 ) == WAIT_OBJECT_0 );
		}
		if( !pending.empty() && !onLine( pending ) ) return S_FALSE;
		GetExitCodeProcess( pi.hProcess, &exitCode );
		return S_OK;
	}

	// whisper.cpp's Windows CLI uses narrow file paths. Use a real ASCII short path
	// or decline the optional engine; never pass an unrepresentable Unicode path.
	bool toShortAnsiPath( const CString& path, std::wstring& result )
	{
		std::vector<wchar_t> buffer( 32768 );
		const DWORD len = GetShortPathNameW( path, buffer.data(), (DWORD)buffer.size() );
		if( len == 0 || len >= buffer.size() )
			return false;
		result.assign( buffer.data(), len );
		return std::all_of( result.begin(), result.end(), []( wchar_t c ) { return c >= 0x20 && c <= 0x7E; } );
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
			DeleteFileW( path + L"input.wav" );
			DeleteFileW( path + L"input.list" );
			DeleteFileW( path + L"model.gguf" );
			DeleteFileW( path + L"out.srt" );
			RemoveDirectoryW( path );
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
	if( transcribeArgs.useVad )
	{
		std::vector<SpeechRegion> detectedSpeech;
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
	PostMessage( WM_CALLBACK_STAGE, transcribeStagePreparingAudio, 0 );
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

	transcribeArgs.mediaDuration = durationTicks;

	// The two engines should not hold the model in the video memory at the same time
	PostMessage( WM_CALLBACK_STAGE, transcribeStageLoadingVulkan, 0 );
	appState.model = nullptr;

	DWORD exitCode = 0;
	HRESULT runHr = S_OK;
	std::deque<std::string> tail;
	VulkanCli::Batch batch;
	bool reportedTranscribing = false;
	for( int attempt = 0; attempt < 2; attempt++ )
	{
		std::vector<VulkanCli::Device> devices;
		int declared = 0;
		int betterDevice = -1;
		tail.clear();
		runHr = runHiddenProcess( gguf ? VulkanCli::batchCommand( options ) : VulkanCli::buildCommandLine( options ), folder.path, transcribeArgs.cancelRequested, exitCode,
			[ & ]( const std::string& line )
			{
				if( gguf )
				{
					if( !line.empty() && line.front() == '{' )
					{
						if( !batch.parse( line ) ) return false;
						PostMessage( WM_CALLBACK_STAGE, transcribeStageVulkanRunning, 0 );
						progressCallback( batch.received ? 0.99 : 0.15 );
					}
					return true;
				}
				int percent = 0;
				if( VulkanCli::parseProgress( line, percent ) )
				{
					if( !reportedTranscribing )
					{
						PostMessage( WM_CALLBACK_STAGE, transcribeStageVulkanRunning, 0 );
						reportedTranscribing = true;
					}
					progressCallback( 0.1 + 0.9 * (double)percent / 100.0 );
					return true;
				}
				tail.push_back( line );
				if( tail.size() > 12 )
					tail.pop_front();
				int count = 0;
				VulkanCli::Device device;
				if( VulkanCli::parseDeviceCount( line, count ) )
					declared = count;
				else if( VulkanCli::parseDevice( line, device ) )
				{
					devices.push_back( device );
					// The tool starts on the first device. When that is an integrated GPU, restart on the discrete one
					if( attempt == 0 && options.device < 0 && declared > 0 && (int)devices.size() == declared )
					{
						betterDevice = VulkanCli::betterDevice( devices, 0 );
						if( betterDevice >= 0 )
							return false;
					}
				}
				return true;
			} );
		if( runHr == S_FALSE && betterDevice >= 0 && !transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) )
		{
			options.device = betterDevice;
			continue;
		}
		break;
	}

	const bool stopped = transcribeArgs.cancelRequested.load( std::memory_order_relaxed );
	std::string srt;
	HRESULT readHr = E_FAIL;
	if( !stopped && SUCCEEDED( runHr ) && runHr != S_FALSE && exitCode == 0 )
		readHr = gguf ? ( batch.complete() ? S_OK : E_FAIL ) : readWholeFile( folder.path + L"out.srt", srt );

	// Put the model back before anything else, the next steps need it
	PostMessage( WM_CALLBACK_STAGE, transcribeStageRestoringModel, 0 );
	const HRESULT reloadHr = appState.reloadModel();
	if( FAILED( reloadHr ) )
	{
		getThreadError();
		return reloadHr;
	}

	if( stopped || transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) )
	{
		transcribeArgs.vulkanUsed = true;
		return S_OK;
	}

	std::vector<VulkanCli::Cue> cues;
	if( SUCCEEDED( readHr ) )
		cues = gguf ? std::move( batch.cues ) : VulkanCli::parseSrt( srt );
	if( VulkanCli::repeating( cues ) || ( cues.empty() && exitCode == 0 && runHr == S_OK ) )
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

	std::vector<sSegment> segments( cues.size() );
	for( size_t i = 0; i < cues.size(); i++ )
	{
		segments[ i ].text = cues[ i ].text.c_str();
		segments[ i ].time.begin.ticks = cues[ i ].begin;
		segments[ i ].time.end.ticks = cues[ i ].end;
		segments[ i ].firstToken = 0;
		segments[ i ].countTokens = 0;
	}

	transcribeArgs.mediaDuration = durationTicks;
	transcribeArgs.vulkanUsed = true;
	transcribeArgs.vadNote = notes;
	transcribeArgs.vadNote.Trim();

	switch( format )
	{
	case eOutputFormat::Text: return writeTextFile( segments.data(), segments.size(), outputFile, false );
	case eOutputFormat::TextTimestamps: return writeTextFile( segments.data(), segments.size(), outputFile, true );
	case eOutputFormat::SubRip:
	case eOutputFormat::SubRipWords: return writeSubRip( segments.data(), segments.size(), outputFile );
	case eOutputFormat::WebVTT: return writeWebVTT( segments.data(), segments.size(), outputFile );
	default: return E_FAIL;
	}
}

HRESULT TranscribeDlg::transcribe()
{
	transcribeArgs.startTime = GetTickCount64();
	clearLastError();
	transcribeArgs.errorMessage = L"";
	transcribeArgs.mediaDuration = 0;
	transcribeArgs.vadNote = L"";
	transcribeArgs.vulkanUsed = false;
	transcribeArgs.vulkanSkipReason = L"";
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

	// Long recordings can use whisper.cpp with Vulkan. S_FALSE means the built-in engine takes over.
	if( transcribeArgs.useVulkan )
	{
		int64_t durationTicks = 0;
		CString vulkanExe;
		if( format == eOutputFormat::None )
			transcribeArgs.vulkanSkipReason = L"the Vulkan engine needs an output file, and the output format is None";
		else if( FAILED( reader->getDuration( durationTicks ) ) )
			transcribeArgs.vulkanSkipReason = L"the length of the recording is unknown";
		else if( !findVulkanEngine( vulkanExe ) && !findVulkanEngine( vulkanExe, true ) )
			transcribeArgs.vulkanSkipReason = L"the Vulkan engine is not installed";
		else if( !WhisperDesktop::VulkanCli::shouldUse( true, true, durationTicks ) )
			transcribeArgs.vulkanSkipReason = L"the recording is shorter than 5 minutes";
		else
		{
			const HRESULT vulkanHr = transcribeVulkan( durationTicks, reader, fullBuffer, outputFile, format );
			if( vulkanHr != S_FALSE )
				return vulkanHr;
			if( !fullBuffer )
			{
				// Vulkan preparation consumed the streaming reader; reopen it for built-in fallback.
				reader.Release();
				CHECK_EX( appState.mediaFoundation->openAudioFile( transcribeArgs.pathMedia, false, &reader ) );
			}
		}
	}

	PostMessage( WM_CALLBACK_STAGE, transcribeStageBuiltin, 0 );
	CHECK_EX( appState.reloadModel() );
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
		if( runHr == S_FALSE || FAILED( runHr ) )
		{
		// After Stop there is nothing worth retrying. A Stop which arrives during a successful run
		// is not handled here: runFull() returns S_OK with the partial result, which gets saved below.
		if( transcribeArgs.cancelRequested.load( std::memory_order_relaxed ) )
		return S_OK;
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