#pragma once
#include "AppState.h"
#include "Utils/WTL/atlddx.h"
#include "Utils/WTL/atlcrack.h"
#include "Utils/miscUtils.h"
#include "Utils/LanguageDropdown.h"
#include "Utils/TranslateCheckbox.h"
#include "Utils/PendingState.h"

class TranscribeDlg :
	public CDialogImpl<TranscribeDlg>,
	public CWinDataExchange<TranscribeDlg>,
	public iThreadPoolCallback
{
	AppState& appState;

public:
	static constexpr UINT IDD = IDD_TRANSCRIBE_DIALOG;
	static constexpr UINT WM_CALLBACK_STATUS = WM_APP + 1;

	TranscribeDlg( AppState& app ) : appState( app ) { }
	~TranscribeDlg() { if( cliProcess ) CloseHandle( cliProcess ); }

	// Show this dialog modally, without parent.
	HRESULT show();

	BEGIN_MSG_MAP( LoadModelDlg )
		MESSAGE_HANDLER( WM_INITDIALOG, OnInitDialog )
		ON_BUTTON_CLICK( IDC_CONSOLE, cbConsole.click )
		ON_BUTTON_CLICK( IDCANCEL, onClose )
		ON_BUTTON_CLICK( IDC_BACK, onBack )
		ON_BUTTON_CLICK( IDC_USE_INPUT_FOLDER, onInputFolderCheck )
		ON_BUTTON_CLICK( IDC_BROWSE_MEDIA, onBrowseMedia )
		ON_BUTTON_CLICK( IDC_BROWSE_RESULT, onBrowseOutput )
		ON_BUTTON_CLICK( IDC_TRANSCRIBE, onTranscribe )
		ON_BUTTON_CLICK( IDC_RUN_CLI, onRunCli )
		ON_BUTTON_CLICK( IDC_CLI_MODEL_BROWSE, onBrowseCliModel )
		ON_BUTTON_CLICK( IDC_CLI_VAD_BROWSE, onBrowseCliVadModel )
		ON_BUTTON_CLICK( IDC_CLI_OUTPUT_BROWSE, onBrowseCliOutput )
		ON_BUTTON_CLICK( IDC_CLI_VAD_ENABLE, onCliVadChange )
		COMMAND_HANDLER( IDC_CLI_MODEL, EN_CHANGE, onCliSettingChange )
		COMMAND_HANDLER( IDC_CLI_VAD_MODEL, EN_CHANGE, onCliSettingChange )
		COMMAND_HANDLER( IDC_CLI_LANGUAGE, EN_CHANGE, onCliSettingChange )
		COMMAND_HANDLER( IDC_CLI_OUTPUT_PATH, EN_CHANGE, onCliSettingChange )
		COMMAND_HANDLER( IDC_CLI_ARGUMENTS, EN_CHANGE, onCliSettingChange )
		COMMAND_HANDLER( IDC_CLI_OUTPUT_FORMAT, CBN_SELCHANGE, onCliOutputChange )
		ON_BUTTON_CLICK( IDC_CAPTURE, onCapture )
		COMMAND_HANDLER( IDC_OUTPUT_FORMAT, CBN_SELCHANGE, onOutFormatChange )
		COMMAND_HANDLER( IDC_PATH_MEDIA, EN_CHANGE, onInputChange )
		MESSAGE_HANDLER( WM_CALLBACK_STATUS, onCallbackStatus )
		MSG_WM_CLOSE( onWmClose )
	END_MSG_MAP()

	BEGIN_DDX_MAP( LoadModelDlg )
		DDX_CONTROL_HANDLE( IDC_MODEL_DESC, modelDesc )
		DDX_CONTROL_HANDLE( IDC_PATH_MEDIA, sourceMediaPath )
		DDX_CONTROL_HANDLE( IDC_OUTPUT_FORMAT, transcribeOutFormat )
		DDX_CONTROL_HANDLE( IDC_USE_INPUT_FOLDER, useInputFolder )
		DDX_CONTROL_HANDLE( IDC_PATH_RESULT, transcribeOutputPath )
		DDX_CONTROL_HANDLE( IDC_BROWSE_RESULT, transcribeOutputBrowse );
		DDX_CONTROL_HANDLE( IDC_TRANSCRIBE, transcribeButton );
		DDX_CONTROL_HANDLE( IDC_CLI_MODEL, cliModelPath );
		DDX_CONTROL_HANDLE( IDC_CLI_MODEL_BROWSE, cliModelBrowse );
		DDX_CONTROL_HANDLE( IDC_CLI_VAD_ENABLE, cliVadEnabled );
		DDX_CONTROL_HANDLE( IDC_CLI_VAD_MODEL, cliVadModelPath );
		DDX_CONTROL_HANDLE( IDC_CLI_VAD_BROWSE, cliVadModelBrowse );
		DDX_CONTROL_HANDLE( IDC_CLI_LANGUAGE, cliLanguagePath );
		DDX_CONTROL_HANDLE( IDC_CLI_OUTPUT_FORMAT, cliOutputFormat );
		DDX_CONTROL_HANDLE( IDC_CLI_OUTPUT_PATH, cliOutputPath );
		DDX_CONTROL_HANDLE( IDC_CLI_OUTPUT_BROWSE, cliOutputBrowse );
		DDX_CONTROL_HANDLE( IDC_CLI_ARGUMENTS, cliArguments );
		DDX_CONTROL_HANDLE( IDC_CLI_PREVIEW, cliPreview );
		DDX_CONTROL_HANDLE( IDC_TRANSCRIBE_PROGRESS, progressBar );
	END_DDX_MAP()

private:
	PendingState pendingState;
	void setPending( bool nowPending );
	void transcribeError( LPCTSTR text, HRESULT hr = S_FALSE );

	LRESULT OnInitDialog( UINT nMessage, WPARAM wParam, LPARAM lParam, BOOL& bHandled );

	void onClose()
	{
		ATLVERIFY( EndDialog( IDCANCEL ) );
	}
	void onBack()
	{
		ATLVERIFY( EndDialog( IDC_BACK ) );
	}

	void printModelDescription();
	CStatic modelDesc;
	ConsoleCheckbox cbConsole;

	LanguageDropdown languageSelector;
	TranslateCheckbox cbTranslate;

	CEdit sourceMediaPath;
		CEdit cliModelPath;
	CButton cliModelBrowse;
	CButton cliVadEnabled;
	CEdit cliVadModelPath;
	CButton cliVadModelBrowse;
	CEdit cliLanguagePath;
	CComboBox cliOutputFormat;
	CEdit cliOutputPath;
	CButton cliOutputBrowse;
	CEdit cliArguments;
	CEdit cliPreview;
	HANDLE cliProcess = nullptr;

	void onBrowseCliModel();
	void onBrowseCliVadModel();
	void onBrowseCliOutput();
	void onCliVadChange();
	LRESULT onCliSettingChange( UINT, INT, HWND, BOOL& );
	LRESULT onCliOutputChange( UINT, INT, HWND, BOOL& );
	void setCliOutputPathExtension();
	void updateCliVadControls();
	void updateCliOutputControls();
	CString makeCliArguments();
	void updateCliPreview();
	void onRunCli();
	CButton useInputFolder;
	CEdit transcribeOutputPath;
	CButton transcribeOutputBrowse;
	CComboBox transcribeOutFormat;
	CButton transcribeButton;
	CProgressBarCtrl progressBar;
	void populateOutputFormats();

	LRESULT onOutFormatChange( UINT, INT, HWND, BOOL& bHandled );
	LRESULT onInputChange( UINT, INT, HWND, BOOL& );
	void onInputFolderCheck();
	void onBrowseMedia();
	void onBrowseOutput();
	// Despite the name, the method also handles the "Stop" button
	void onTranscribe();
	void onCapture()
	{
		EndDialog( IDC_CAPTURE );
	}

	ThreadPoolWork work;

	enum struct eOutputFormat : uint8_t;
	enum struct eVisualState : uint8_t;

	struct TranscribeArgs
	{
		CString pathMedia;
		CString pathOutput;
		uint32_t language;
		bool translate;
		eOutputFormat format;
		Whisper::eResultFlags resultFlags;
		volatile eVisualState visualState = (eVisualState)0;
		uint64_t startTime;
		int64_t mediaDuration;
		CString errorMessage;
	};
	TranscribeArgs transcribeArgs;

	void __stdcall poolCallback() noexcept override final;

	LRESULT onCallbackStatus( UINT, WPARAM wParam, LPARAM, BOOL& bHandled );

	HRESULT transcribe();
	void getThreadError();
	
	static HRESULT writeTextFile( const Whisper::sSegment* const segments, const size_t length, CAtlFile& file, bool timestamps );
	static HRESULT writeSubRip( const Whisper::sSegment* const segments, const size_t length, CAtlFile& file );
	// [EXPERIMENTAL] word-level SubRip subtitles from the DTW token timestamps
	static HRESULT writeSubRipWords( const Whisper::sSegment* const segments, const size_t length, const Whisper::sToken* const tokens, CAtlFile& file );
	static HRESULT writeWebVTT( const Whisper::sSegment* const segments, const size_t length, CAtlFile& file );

	static HRESULT __cdecl newSegmentCallbackStatic( Whisper::iContext* ctx, uint32_t n_new, void* user_data ) noexcept;
	static HRESULT __cdecl encoderBeginCallback( Whisper::iContext* ctx, void* user_data ) noexcept;
	HRESULT newSegmentCallback( Whisper::iContext* ctx, uint32_t n_new );

	static HRESULT __cdecl progressCallbackStatic( double p, Whisper::iContext* ctx, void* pv ) noexcept;
	HRESULT progressCallback( double p ) noexcept;

	void onWmClose();
	// Populate output path based on the provided input media path
	void setOutputPath( const CString& input );
	// Populate output path based on the input media path in the edit box
	void setOutputPath();
};