#pragma once
#include <atomic>
#include <cstddef>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#include <atlfile.h>
#include "AudioReview.h"
#include "AppState.h"
#include "Utils/WTL/atlddx.h"
#include "Utils/WTL/atlcrack.h"
#include "Utils/miscUtils.h"
#include "Utils/LanguageDropdown.h"
#include "Utils/TranslateCheckbox.h"
#include "Utils/PendingState.h"
#include "ManagementLayer.h"
#include "EngineExecutionEvents.h"
#include "BuiltinWhisperHostServices.h"
#include "TranscriptionReviewHost.h"
#include "EngineExecutionContext.h"
#include "JobQueue.h"

namespace WhisperDesktop { class VulkanExecutionHost; class VulkanJobServices; }

class TranscribeDlg :
	public CDialogImpl<TranscribeDlg>,
	public CWinDataExchange<TranscribeDlg>,
	public iThreadPoolCallback,
	public WhisperDesktop::IEngineExecutionEvents,
	public WhisperDesktop::IBuiltinWhisperHostServices,
	public WhisperDesktop::ITranscriptionReviewServices
{
	AppState& appState;

public:
	static constexpr UINT IDD = IDD_TRANSCRIBE_DIALOG;
	static constexpr UINT WM_CALLBACK_STATUS = WM_APP + 1;
	static constexpr UINT WM_CALLBACK_STAGE = WM_APP + 2;
	static constexpr UINT WM_DEVICE_PROBE = WM_APP + 3;
	static constexpr UINT WM_QUEUE_ADVANCE = WM_APP + 4;

	TranscribeDlg( AppState& app ) : appState( app ) { }
	~TranscribeDlg();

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
		ON_BUTTON_CLICK( IDC_QUEUE_ADD, onAddToQueue )
		ON_BUTTON_CLICK( IDC_QUEUE_START, onStartQueue )
		ON_BUTTON_CLICK( IDC_QUEUE_CANCEL, onCancelQueuedItem )
		ON_BUTTON_CLICK( IDC_REFINE_TERMS, onRefineOutput )
		ON_BUTTON_CLICK( IDC_OPEN_RESULT, onOpenResult )
		ON_BUTTON_CLICK( IDC_REVIEW_AUDIO, onReviewAudio )
		ON_BUTTON_CLICK( IDC_VAD_ENABLE, onVadChange )
		ON_BUTTON_CLICK( IDC_VAD_BROWSE, onBrowseVadModel )
		ON_BUTTON_CLICK( IDC_CAPTURE, onCapture )
		ON_BUTTON_CLICK( IDC_VULKAN_OPTIONS, onVulkanOptions )
		ON_BUTTON_CLICK( IDC_CRISP_OPTIONS, onCrispAsrOptions )
		COMMAND_HANDLER( IDC_OUTPUT_FORMAT, CBN_SELCHANGE, onOutFormatChange )
		COMMAND_HANDLER( IDC_ENGINE_SELECTION, CBN_SELCHANGE, onEngineSelectionChange )
		COMMAND_HANDLER( IDC_PATH_MEDIA, EN_CHANGE, onInputChange )
		COMMAND_HANDLER( IDC_PATH_RESULT, EN_CHANGE, onOutputChange )
		MESSAGE_HANDLER( WM_CALLBACK_STATUS, onCallbackStatus )
		MESSAGE_HANDLER( WM_CALLBACK_STAGE, onCallbackStage )
		MESSAGE_HANDLER( WM_DEVICE_PROBE, onDeviceProbeComplete )
		MESSAGE_HANDLER( WM_QUEUE_ADVANCE, onQueueAdvance )
		MESSAGE_HANDLER( WM_DROPFILES, onDropFiles )
		MESSAGE_HANDLER( WM_DESTROY, onDeviceProbeDestroy )
		MSG_WM_CLOSE( onWmClose )
	END_MSG_MAP()

	BEGIN_DDX_MAP( LoadModelDlg )
		DDX_CONTROL_HANDLE( IDC_MODEL_DESC, modelDesc )
		DDX_CONTROL_HANDLE( IDC_PATH_MEDIA, sourceMediaPath )
		DDX_CONTROL_HANDLE( IDC_OUTPUT_FORMAT, transcribeOutFormat )
		DDX_CONTROL_HANDLE( IDC_ENGINE_SELECTION, engineSelector )
		DDX_CONTROL_HANDLE( IDC_ENGINE_READINESS, engineReadiness )
		DDX_CONTROL_HANDLE( IDC_USE_INPUT_FOLDER, useInputFolder )
		DDX_CONTROL_HANDLE( IDC_PATH_RESULT, transcribeOutputPath )
		DDX_CONTROL_HANDLE( IDC_BROWSE_RESULT, transcribeOutputBrowse );
		DDX_CONTROL_HANDLE( IDC_TRANSCRIBE, transcribeButton );
		DDX_CONTROL_HANDLE( IDC_VAD_ENABLE, vadEnabled )
		DDX_CONTROL_HANDLE( IDC_VAD_MODEL, vadModelPath )
		DDX_CONTROL_HANDLE( IDC_VAD_BROWSE, vadModelBrowse )
				DDX_CONTROL_HANDLE( IDC_TRANSCRIBE_PROGRESS, progressBar );
		DDX_CONTROL_HANDLE( IDC_RESULT_GROUP, resultGroup )
		DDX_CONTROL_HANDLE( IDC_RESULT_SUMMARY, resultSummary )
		DDX_CONTROL_HANDLE( IDC_OPEN_RESULT, openResultButton )
		DDX_CONTROL_HANDLE( IDC_REVIEW_AUDIO, reviewAudioButton )
		DDX_CONTROL_HANDLE( IDC_QUEUE_LIST, queueList )
	END_DDX_MAP()

private:
	WhisperDesktop::JobCoordinator jobCoordinator;
	WhisperDesktop::TranscriptionReviewHost reviewHost;
	std::shared_ptr<WhisperDesktop::TranscriptionReviewHost> reviewSnapshot;
	std::unique_ptr<WhisperDesktop::EngineExecutionContext> activeExecutionContext;
	WhisperDesktop::SequentialJobQueue jobQueue;
	std::uint64_t activeQueueItemId = 0;
	bool queueDispatching = false;
	bool queuedReplaceOutput = false;
	PendingState pendingState;
	bool engineReadinessProbeValid = false;
	WhisperDesktop::EngineChoice engineReadinessProbeChoice = WhisperDesktop::EngineChoice::Legacy;
	WhisperDesktop::ModelFormat engineReadinessProbeModelFormat = WhisperDesktop::ModelFormat::Unknown;
	bool engineReadinessProbeAvailable = false;
	CString engineReadinessProbeReason;
	std::thread transcribeDeviceProbeWorker;
	std::atomic<bool> transcribeDeviceProbeCancel{ false };
	std::atomic<bool> transcribeDeviceProbeRunning{ false };
	uint64_t transcribeDeviceProbeGeneration = 0;
	bool transcribeDeviceProbeComplete = false;
	bool transcribeDeviceProbeConfirmed = false;
	CString transcribeDeviceProbeExecutable;
	// UI-thread close request state. A status message can arrive inside the close confirmation dialog.
	bool closeWhenDone = false;
	bool closePromptActive = false;
	bool deferredCallbackStatus = false;
	WPARAM deferredCallbackResult = 0;
	void setPending( bool nowPending );
	void onAddToQueue();
	void onStartQueue();
	void onCancelQueuedItem();
	void refreshQueueList();
	void startNextQueuedJob();
	LRESULT onQueueAdvance( UINT, WPARAM, LPARAM, BOOL& );
	LRESULT onDropFiles( UINT, WPARAM, LPARAM, BOOL& );
	void transcribeError( LPCTSTR text, HRESULT hr = S_FALSE );

	LRESULT OnInitDialog( UINT nMessage, WPARAM wParam, LPARAM lParam, BOOL& bHandled );

	void onClose()
	{
		jobQueue.cancelPending();
		ATLVERIFY( EndDialog( IDCANCEL ) );
	}
	void onBack()
	{
		jobQueue.cancelPending();
		ATLVERIFY( EndDialog( IDC_BACK ) );
	}

	void printModelDescription();
	WhisperDesktop::EngineChoice selectedEngineChoice() const
	{
		const int selection = engineSelector.GetCurSel();
		if( selection >= 0 && selection <= static_cast<int>( WhisperDesktop::EngineChoice::CrispAsr ) )
			return static_cast<WhisperDesktop::EngineChoice>( selection );
		const auto settings = appState.loadSettings( appState.model == nullptr );
		if( settings.preferredEngine == WhisperDesktop::PreferredEngine::CrispAsr )
			return WhisperDesktop::EngineChoice::CrispAsr;
		return settings.vulkanEnabled ? WhisperDesktop::EngineChoice::AutoVulkan
			: WhisperDesktop::EngineChoice::BuiltinWhisper;
	}
	bool isCrispAsr() const
	{
		return selectedEngineChoice() == WhisperDesktop::EngineChoice::CrispAsr;
	}
	CStatic modelDesc;
	ConsoleCheckbox cbConsole;

	LanguageDropdown languageSelector;
	TranslateCheckbox cbTranslate;

	CEdit sourceMediaPath;
		CButton vadEnabled;
	CEdit vadModelPath;
	CButton vadModelBrowse;
		CComboBox engineSelector;
		CStatic engineReadiness;
		WhisperDesktop::EnginePlan engineReadinessPlan( CString& detail, bool refreshProbe = false );
		void updateEngineReadiness( bool refreshProbe = false );
		void scheduleTranscribeDeviceProbe( const CString& executable );
		void invalidateTranscribeDeviceProbe() noexcept;
		void cancelTranscribeDeviceProbe() noexcept;
		LRESULT onDeviceProbeComplete( UINT, WPARAM generation, LPARAM confirmed, BOOL& handled );
		LRESULT onDeviceProbeDestroy( UINT, WPARAM, LPARAM, BOOL& handled );
		void updateEngineSelectionControls();
		bool selectedVulkanUsesGguf() const;
		LRESULT onEngineSelectionChange( UINT, INT, HWND, BOOL& bHandled );
	void onBrowseVadModel();
	void onRefineOutput();
	void onOpenResult();
	void onReviewAudio();
	void onVulkanOptions();
	void onCrispAsrOptions();
	void clearAudioReview() noexcept;
	void onVadChange();
	void updateVadControls();
	CButton useInputFolder;
	CEdit transcribeOutputPath;
	CButton transcribeOutputBrowse;
	CComboBox transcribeOutFormat;
	CButton transcribeButton;
	CProgressBarCtrl progressBar;
	CStatic resultGroup;
	CEdit resultSummary;
	CButton openResultButton;
	CButton reviewAudioButton;
	CWindow queueList;
	void populateOutputFormats();

	LRESULT onOutFormatChange( UINT, INT, HWND, BOOL& bHandled );
	LRESULT onInputChange( UINT, INT, HWND, BOOL& );
	LRESULT onOutputChange( UINT, INT, HWND, BOOL& );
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
		CString pathFinalOutput;
		uint32_t language;
		bool translate;
		eOutputFormat format;
		Whisper::eResultFlags resultFlags;
		std::atomic<eVisualState> visualState{ (eVisualState)0 };
		std::atomic<bool> cancelRequested{ false };
		std::atomic<bool> noSpeechDetected{ false };
		uint64_t startTime;
		int64_t mediaDuration;
		uint64_t jobId = 0;
		CString plannedEngine;
		CString errorMessage;
		bool useVad = false;
		// CrispASR runs out-of-process and does not require a Whisper model.
		bool useCrispAsr = false;
		WhisperDesktop::EngineChoice engineChoice = WhisperDesktop::EngineChoice::BuiltinWhisper;
		bool crispAsrUsed = false;
		// Run long recordings with the whisper.cpp command line tool built with Vulkan
		bool useVulkan = false;
		// Set when the Vulkan engine produced the result. When it was requested but not used, this says why
		bool vulkanUsed = false;
		// The final destination may be replaced only after an explicit Yes response.
		bool replaceOutput = false;
		std::size_t outputUnits = 0;
		CString vulkanSkipReason;
		CString pathVadModel;
		// Shown after the run: what the speech detection did
		CString vadNote;
		// Length of the audio of a runFull() call, in ticks, to report progress from the segment callback
		uint64_t progressTicks = 0;
	};
	TranscribeArgs transcribeArgs;
	std::int32_t onNewSegments( Whisper::iContext* context, std::uint32_t count ) noexcept override;
	std::int32_t onProgress( double fraction ) noexcept override;
	void onStage( WhisperDesktop::EngineExecutionStage stage, std::uint64_t jobId ) noexcept override;
	WhisperDesktop::EngineExecutionState executionState() const noexcept override;
	HRESULT reloadModel( Whisper::iModel** model ) noexcept override;
	bool cancellationRequested() const noexcept override;
	WhisperDesktop::IEngineExecutionEvents* executionEvents() noexcept override;
	HRESULT reportProgress( double fraction ) noexcept override;
	const std::atomic<bool>& cancellationFlag() const noexcept override;
	Whisper::pfnReportProgress progressCallback() noexcept override;
	std::uint64_t& progressTicks() noexcept override;
	void reportStage( WhisperDesktop::BuiltinWhisperHostStage stage ) noexcept override;
	void publishVerificationReview( const WhisperDesktop::AudioVerify::Report& report,
		const float* pcm, std::size_t sampleCount ) noexcept override;
	void publishUncertainIntervals( const Whisper::sTimeInterval* intervals, std::uint32_t count,
		const float* pcm, std::size_t sampleCount ) noexcept override;
	HRESULT persistAuditReport( const WhisperDesktop::AudioVerify::Report& report ) noexcept override;

	void __stdcall poolCallback() noexcept override final;

	LRESULT onCallbackStatus( UINT, WPARAM wParam, LPARAM, BOOL& bHandled );
	LRESULT onCallbackStage( UINT, WPARAM stage, LPARAM, BOOL& bHandled );

	HRESULT transcribe( CAtlFile& outputFile, WhisperDesktop::VulkanExecutionHost& vulkanExecutionHost, WhisperDesktop::VulkanJobServices& jobServices );
	HRESULT transcribeBuiltin( CComPtr<Whisper::iAudioReader>& reader, CComPtr<Whisper::iAudioBuffer>& fullBuffer, CAtlFile& outputFile, eOutputFormat format, WhisperDesktop::VulkanJobServices& jobServices, bool verifyAudioSetting );
	HRESULT transcribeCrispAsr( CComPtr<Whisper::iAudioReader>& audioReader, CAtlFile& outputFile, eOutputFormat format );
		// S_OK: done, or stopped. S_FALSE: the engine is not usable here, transcribeArgs.vadNote tells why, the caller continues with the built-in engine
		HRESULT transcribeVulkan( int64_t durationTicks, CComPtr<Whisper::iAudioReader>& audioReader, CComPtr<Whisper::iAudioBuffer>& fullBuffer, CAtlFile& outputFile, eOutputFormat format, WhisperDesktop::VulkanExecutionHost& vulkanExecutionHost, WhisperDesktop::VulkanJobServices& jobServices );
	void getThreadError();
	void postJobStage( WPARAM stage ) noexcept;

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
