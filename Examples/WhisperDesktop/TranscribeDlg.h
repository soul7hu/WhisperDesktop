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
#include "TranscriptionReviewHost.h"
#include "EngineExecutionContext.h"
#include "JobQueue.h"

namespace WhisperDesktop { class VulkanExecutionHost; class VulkanJobServices; }

class TranscribeDlg :
	public CDialogImpl<TranscribeDlg>,
	public CWinDataExchange<TranscribeDlg>,
	public iThreadPoolCallback
{
	AppState& appState;

public:
	static constexpr UINT IDD = IDD_TRANSCRIBE_DIALOG;
	static constexpr UINT WM_CALLBACK_STATUS = WM_APP + 1;
	static constexpr UINT WM_CALLBACK_STAGE = WM_APP + 2;
	static constexpr UINT WM_DEVICE_PROBE = WM_APP + 3;
	static constexpr UINT WM_QUEUE_ADVANCE = WM_APP + 4;
	static constexpr UINT WM_QUEUE_ROW_ACTION = WM_APP + 5;
	static constexpr UINT WM_CUDA_PROBE = WM_APP + 6;

	explicit TranscribeDlg( AppState& app );
	~TranscribeDlg();

	// Show this dialog modally, without parent.
	HRESULT show();

	BEGIN_MSG_MAP( LoadModelDlg )
		MESSAGE_HANDLER( WM_INITDIALOG, OnInitDialog )
		ON_BUTTON_CLICK( IDC_CONSOLE, cbConsole.click )
		ON_BUTTON_CLICK( IDCANCEL, onClose )
		COMMAND_ID_HANDLER( IDOK, onIgnoreDefaultButton )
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
		MESSAGE_HANDLER( WM_CUDA_PROBE, onCudaProbeComplete )
		MESSAGE_HANDLER( WM_QUEUE_ADVANCE, onQueueAdvance )
		MESSAGE_HANDLER( WM_DRAWITEM, onQueueDrawItem )
		MESSAGE_HANDLER( WM_QUEUE_ROW_ACTION, onQueueRowAction )
		MESSAGE_HANDLER( WM_DROPFILES, onDropFiles )
		MESSAGE_HANDLER( WM_DESTROY, onDeviceProbeDestroy )
		MESSAGE_HANDLER( WM_SIZE, onSize )
		MESSAGE_HANDLER( WM_VSCROLL, onSize )
		MESSAGE_HANDLER( WM_MOUSEWHEEL, onSize )
		MESSAGE_HANDLER( WM_DPICHANGED, onSize )
		MESSAGE_HANDLER( WM_GETMINMAXINFO, onGetMinMaxInfo )
		MSG_WM_CLOSE( onWmClose )
	END_MSG_MAP()

	BEGIN_DDX_MAP( LoadModelDlg )
		DDX_CONTROL_HANDLE( IDC_MODEL_DESC, modelDesc )
		DDX_CONTROL_HANDLE( IDC_PATH_MEDIA, sourceMediaPath )
		DDX_CONTROL_HANDLE( IDC_OUTPUT_FORMAT, transcribeOutFormat )
		DDX_CONTROL_HANDLE( IDC_ENGINE_SELECTION, engineSelector )
		DDX_CONTROL_HANDLE( IDC_ENGINE_READINESS, engineReadiness )
		DDX_CONTROL_HANDLE( IDC_USE_INPUT_FOLDER, useInputFolder )
		DDX_CONTROL_HANDLE( IDC_AUTO_OPEN_EDITOR, autoOpenEditor )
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
	class LegacyCrispAsrAdapter;
	class EngineJobUiObserverAdapter;
	class EngineJobUiEventAdapter;
	class TranscriptionJobObserverAdapter;
	WhisperDesktop::JobCoordinator jobCoordinator;
	std::shared_ptr<WhisperDesktop::TranscriptionReviewHost> reviewSnapshot;
	// The execution context borrows this WTL adapter; declaration order ensures it is destroyed first.
	std::unique_ptr<EngineJobUiEventAdapter> engineJobUiEventAdapter;
	std::unique_ptr<WhisperDesktop::EngineExecutionContext> activeExecutionContext;
	WhisperDesktop::SequentialJobQueue jobQueue;
	std::uint64_t activeQueueItemId = 0;
	bool queueDispatching = false;
	// Values of the global engine settings overwritten while dispatching queued jobs,
	// restored when the queue drains so a job cannot leak its threads/device/audioVerify
	// choices into later manual runs (audit F26).
	struct SavedQueueSetting { CString key; uint32_t value = 0xFFFFFFFFu; };
	SavedQueueSetting queueSavedSettings[5];
	bool queueSettingsSaved = false;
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
	// CUDA readiness (binary locator + resolver scan: recursive DLL scan,
	// SHA-256 of large DLLs, driver enumeration) runs on this worker so
	// selecting a CUDA engine cannot freeze the UI thread.
	struct CudaProbeResult
	{
		uint64_t generation = 0;
		bool available = false;
		CString reason;
	};
	std::thread cudaProbeWorker;
	std::atomic<bool> cudaProbeRunning{ false };
	std::atomic<bool> cudaProbeCancel{ false };
	uint64_t cudaProbeGeneration = 0;
	bool cudaProbeComplete = false;
	bool cudaProbeConfirmed = false;
	CString cudaProbeReason;
	WhisperDesktop::EngineChoice cudaProbeChoice = WhisperDesktop::EngineChoice::Legacy;
	WhisperDesktop::ModelFormat cudaProbeFormat = WhisperDesktop::ModelFormat::Unknown;
	// UI-thread close request state. A status message can arrive inside the close confirmation dialog.
	bool closeWhenDone = false;
	bool closePromptActive = false;
	bool deferredCallbackStatus = false;
	WPARAM deferredCallbackResult = 0;
	void setPending( bool nowPending );
	void onAddToQueue();
	void onStartQueue();
	void onCancelQueuedItem();
	LRESULT onQueueDrawItem( UINT message, WPARAM wParam, LPARAM lParam, BOOL& bHandled );
	LRESULT onQueueRowAction( UINT message, WPARAM wParam, LPARAM lParam, BOOL& bHandled );
	void queueRowButtonRects( const RECT& itemRect, WhisperDesktop::QueueItemState state, RECT* cancelRect, RECT* retryRect, RECT* removeRect ) const;
	void refreshQueueList();
	void startNextQueuedJob();
	void saveQueueSetting( const wchar_t* key );
	void restoreQueueSettings();
	LRESULT onQueueAdvance( UINT, WPARAM, LPARAM, BOOL& );
	LRESULT onDropFiles( UINT, WPARAM, LPARAM, BOOL& );
	void transcribeError( LPCTSTR text, HRESULT hr = S_FALSE );

	LRESULT OnInitDialog( UINT nMessage, WPARAM wParam, LPARAM lParam, BOOL& bHandled );

	void onClose()
	{
		// Esc/IDCANCEL must follow the same active-job confirmation and worker-lifetime
		// path as the title-bar X; never destroy this dialog under poolCallback.
		onWmClose();
	}
	// UI-05: this dialog intentionally has no default button. Enter in an
	// edit/list control makes the dialog manager send IDOK; swallow it so
	// Enter can neither close the dialog nor (via DM_SETDEFID) activate
	// Transcribe - that button is Stop while a job runs.
	LRESULT onIgnoreDefaultButton( UINT, INT, HWND, BOOL& )
	{
		return 0;
	}
	void onBack()
	{
		jobQueue.cancelPending();
		ATLVERIFY( EndDialog( IDC_BACK ) );
	}

	void printModelDescription();
	// Selector indices: 0 Built-in, 1 Auto Vulkan, 2 Vulkan (auto by model),
	// 3 CUDA (auto by model), 4 CrispASR (when present).
	// Both persisted Vulkan choices and both persisted CUDA choices map to
	// their single auto entries; the concrete engines are resolved from the
	// loaded model format in the .cpp.
	static int engineChoiceSelectionIndex( WhisperDesktop::EngineChoice choice ) noexcept
	{
			switch( choice )
			{
			case WhisperDesktop::EngineChoice::WhisperCppVulkan:
			case WhisperDesktop::EngineChoice::TranscribeCppVulkan: return 2;
			case WhisperDesktop::EngineChoice::WhisperCppCuda:
			case WhisperDesktop::EngineChoice::TranscribeCppCuda: return 3;
			case WhisperDesktop::EngineChoice::CrispAsr: return 4;
			default: return static_cast<int>( choice );
			}
	}
	WhisperDesktop::EngineChoice selectedEngineChoice() const;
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
		void scheduleCudaProbe( bool gguf );
		LRESULT onCudaProbeComplete( UINT, WPARAM, LPARAM lParam, BOOL& handled );
		LRESULT onDeviceProbeDestroy( UINT, WPARAM, LPARAM, BOOL& handled );
		void updateEngineSelectionControls();
		bool selectedVulkanUsesGguf() const;
		LRESULT onEngineSelectionChange( UINT, INT, HWND, BOOL& bHandled );
	void onBrowseVadModel();
	void onRefineOutput();
	void openPostEditor( const CString& path, const CString& audioHintPath );
	void onOpenResult();
	void onReviewAudio();
	void onVulkanOptions();
	void onCrispAsrOptions();
	void clearAudioReview() noexcept;
	void onVadChange();
	void updateVadControls();
	CButton useInputFolder;
	CButton autoOpenEditor;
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
	std::vector<WhisperDesktop::QueueItem> queueItemsCache_;
	bool crispAsrAvailable_ = false; // CrispASR item shown only when crispasr.exe sits next to the app
	// Anchored-resize snapshot of the template layout (see captureResizeLayout).
	struct ResizeAnchor
	{
		HWND hwnd = nullptr;
		RECT orig{};
		bool growRight = false;
		bool anchorRight = false;
		bool growBottom = false;
		bool anchorBottom = false;
		bool fixedFooter = false;
		int minHeight = 0;	// floor height for growBottom elements (0 = half the captured height)
	};
	std::vector<ResizeAnchor> resizeAnchors_;
	int resizeBaseClientWidth_ = 0;
	int resizeBaseClientHeight_ = 0;
	int resizeMinWindowWidth_ = 0;
	int resizeMinWindowHeight_ = 0;
	int resizeShrinkCapacity_ = 0;	// audit2 H5: max vertical shrink before anchored bottom controls collide
	int resizeScrollOffset_ = 0;
	int resizeScrollMax_ = 0;
	bool resizeScrollBarVisible_ = false;
	void captureResizeLayout();
	LRESULT onSize( UINT nMessage, WPARAM wParam, LPARAM lParam, BOOL& bHandled );
	LRESULT onGetMinMaxInfo( UINT nMessage, WPARAM wParam, LPARAM lParam, BOOL& bHandled );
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
		std::atomic<bool> noSpeechDetected{ false };
		uint64_t startTime;
		int64_t mediaDuration;
		uint64_t jobId = 0;
		CString plannedEngine;
		CString errorMessage;
		bool useVad = false;
		// CrispASR runs out-of-process and does not require a Whisper model.
		bool useCrispAsr = false;
		// External-only runs may start with no built-in model loaded; only a
		// job that started with one should bounce back to the model screen
		// when its restore fails.
		bool builtinModelLoadedAtStart = false;
		WhisperDesktop::EngineChoice engineChoice = WhisperDesktop::EngineChoice::BuiltinWhisper;
		bool crispAsrUsed = false;
		// Run long recordings with the whisper.cpp command line tool built with Vulkan
		bool useVulkan = false;
		// Set when the Vulkan engine produced the result. When it was requested but not used, this says why
		bool vulkanUsed = false;
		bool cudaUsed = false;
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
	void __stdcall poolCallback() noexcept override final;

	LRESULT onCallbackStatus( UINT, WPARAM wParam, LPARAM, BOOL& bHandled );
	LRESULT onCallbackStage( UINT, WPARAM stage, LPARAM, BOOL& bHandled );

	HRESULT transcribeCrispAsr( CComPtr<Whisper::iAudioReader>& audioReader, CAtlFile& outputFile, eOutputFormat format, WhisperDesktop::VulkanJobServices& jobServices );
		// S_OK: done, or stopped. S_FALSE: the engine is not usable here, transcribeArgs.vadNote tells why, the caller continues with the built-in engine
	void getThreadError();
	void postJobStage( WPARAM stage ) noexcept;

	// [EXPERIMENTAL] word-level SubRip subtitles from the DTW token timestamps
	HRESULT newSegmentCallback( Whisper::iContext* ctx, uint32_t n_new );

	HRESULT progressCallback( double p ) noexcept;

	void onWmClose();
	// Populate output path based on the provided input media path
	void setOutputPath( const CString& input );
	// Populate output path based on the input media path in the edit box
	void setOutputPath();
};
