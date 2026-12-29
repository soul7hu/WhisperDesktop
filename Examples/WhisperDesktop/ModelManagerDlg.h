#pragma once
#include "AppState.h"
#include "Utils/WTL/atlddx.h"
#include "Utils/miscUtils.h"
#include "WindowsModelStore.h"
#include "WindowsModelImporter.h"
#include <vector>
#include <atomic>
#include <string>

class ModelManagerDlg :
	public CDialogImpl<ModelManagerDlg>,
	public CWinDataExchange<ModelManagerDlg>,
	public iThreadPoolCallback
{
	enum class Task : std::uint8_t { None, Import, Update, VerifyCatalogue, VerifyLocal };
	AppState& appState;
	ThreadPoolWork work;
	std::atomic<bool> cancellationFlag{ false };
	std::atomic<int> lastProgressPercent{ -1 };
	std::atomic<ULONGLONG> lastProgressTick{ 0 };
	Task task = Task::None;
	std::string taskModelId;
	std::wstring verificationPath;
	std::wstring importSourcePath;
	std::wstring updateSourcePath;
	std::string localVerificationDigest;
	std::string localVerificationActualDigest;
	std::string chosenDigest;
	WhisperDesktop::WindowsModelStore::InstallResult updateResult;
	WhisperDesktop::ModelCatalogue::FileFormat localVerificationFormat = WhisperDesktop::ModelCatalogue::FileFormat::ClassicGgml;
	HRESULT localVerificationResult = E_PENDING;
	WhisperDesktop::WindowsModelImporter::Result importResult;
	struct LocalModelEntry
	{
		std::wstring path;
		std::wstring displayName;
		std::string digest;
		std::string modelId;
		WhisperDesktop::ModelCatalogue::FileFormat format = WhisperDesktop::ModelCatalogue::FileFormat::ClassicGgml;
		bool managedRevision = false;
	};
	std::vector<LocalModelEntry> localModels;

	HRESULT verificationResult = E_PENDING;
	std::uint64_t verifiedBytes = 0;
	WhisperDesktop::ModelCatalogue::Verification verification =
		WhisperDesktop::ModelCatalogue::Verification::InvalidCatalogueEntry;
	bool busy = false;
	bool closeWhenDone = false;
	CString chosenPath;
	CButton updateButton;
	CListBox modelList;
	CStatic detailsText, statusText, progressText;
	CProgressBarCtrl progressBar;
	CButton sourceButton, licenseButton, cancelOperationButton, useButton, removeButton, importButton;
public:
	static constexpr UINT IDD = IDD_MODEL_MANAGER;
	static constexpr UINT WM_MODEL_PROGRESS = WM_APP + 20;
	static constexpr UINT WM_MODEL_COMPLETE = WM_APP + 21;
	explicit ModelManagerDlg( AppState& state ) : appState( state ) { }
	bool show( HWND owner, CString& selectedPath, std::string& selectedDigest );

	BEGIN_MSG_MAP( ModelManagerDlg )
		MESSAGE_HANDLER( WM_INITDIALOG, OnInitDialog )
		MESSAGE_HANDLER( WM_MODEL_PROGRESS, OnProgress )
		MESSAGE_HANDLER( WM_MODEL_COMPLETE, OnWorkerComplete )
		MESSAGE_HANDLER( WM_CLOSE, OnClose )
		COMMAND_ID_HANDLER( IDCANCEL, OnCancel )
		COMMAND_HANDLER( IDC_MM_MODELS, LBN_SELCHANGE, OnSelectionChanged )
		ON_BUTTON_CLICK( IDC_MM_SOURCE, onOpenSource )
		ON_BUTTON_CLICK( IDC_MM_LICENSE, onOpenLicense )
		ON_BUTTON_CLICK( IDC_MM_CANCEL_OPERATION, onCancelOperation )
		ON_BUTTON_CLICK( IDC_MM_UPDATE, onUpdate )
		ON_BUTTON_CLICK( IDC_MM_USE, onUse )
		ON_BUTTON_CLICK( IDC_MM_REMOVE, onRemove )
		ON_BUTTON_CLICK( IDC_MM_IMPORT, onImport )
	END_MSG_MAP()

	BEGIN_DDX_MAP( ModelManagerDlg )
		DDX_CONTROL_HANDLE( IDC_MM_MODELS, modelList )
		DDX_CONTROL_HANDLE( IDC_MM_DETAILS, detailsText )
		DDX_CONTROL_HANDLE( IDC_MM_STATUS, statusText )
		DDX_CONTROL_HANDLE( IDC_MM_PROGRESS_TEXT, progressText )
		DDX_CONTROL_HANDLE( IDC_MM_PROGRESS, progressBar )
		DDX_CONTROL_HANDLE( IDC_MM_SOURCE, sourceButton )
		DDX_CONTROL_HANDLE( IDC_MM_LICENSE, licenseButton )
		DDX_CONTROL_HANDLE( IDC_MM_UPDATE, updateButton )
		DDX_CONTROL_HANDLE( IDC_MM_CANCEL_OPERATION, cancelOperationButton )
		DDX_CONTROL_HANDLE( IDC_MM_USE, useButton )
		DDX_CONTROL_HANDLE( IDC_MM_REMOVE, removeButton )
		DDX_CONTROL_HANDLE( IDC_MM_IMPORT, importButton )
	END_DDX_MAP()
private:
	LRESULT OnInitDialog( UINT, WPARAM, LPARAM, BOOL& );
	LRESULT OnProgress( UINT, WPARAM, LPARAM, BOOL& );
	LRESULT OnWorkerComplete( UINT, WPARAM, LPARAM, BOOL& );
	LRESULT OnClose( UINT, WPARAM, LPARAM, BOOL& );
	LRESULT OnCancel( UINT, INT, HWND, BOOL& );
	LRESULT OnSelectionChanged( UINT, INT, HWND, BOOL& );
	void onOpenSource();
	void onOpenLicense();
	void onCancelOperation();
	void onUpdate();
	void onUse();
	void onRemove();
	void onImport();
	void __stdcall poolCallback() noexcept override final;
	static bool progressCallback( std::uint64_t, std::uint64_t, bool, void* ) noexcept;
	const WhisperDesktop::ModelCatalogue::Record* selectedRecord();
	const LocalModelEntry* selectedLocalModel();
	bool managedPathFor( const WhisperDesktop::ModelCatalogue::Record&, std::wstring& ) const;
	bool isActiveModelPath( const std::wstring& ) const;
	void refreshInventory();
	void updateDetails();
	void updateControls();
	void setStatus( LPCTSTR );
	void startVerification( const WhisperDesktop::ModelCatalogue::Record&, const std::wstring& );
	void startLocalVerification( const LocalModelEntry& );
};
