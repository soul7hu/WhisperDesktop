#include "stdafx.h"
#include "LoadModelDlg.h"
#include "CrispAsrOptions.h"
#include "Utils/miscUtils.h"
#include "Utils/logger.h"
#include "ModelAdvancedDlg.h"
#include "ModelManagerDlg.h"

namespace
{
	static CString crispReadText( HWND parent, int id )
	{
		HWND control = ::GetDlgItem( parent, id );
		if( !control ) return CString();
		const int length = ::GetWindowTextLengthW( control );
		CString value;
		::GetWindowTextW( control, value.GetBuffer( length + 1 ), length + 1 );
		value.ReleaseBuffer();
		return value;
	}
	static void crispWriteText( HWND parent, int id, const CString& value )
	{
		::SetDlgItemTextW( parent, id, value );
	}
	static void crispPopulateCombo( HWND parent, int id, const wchar_t* const* items, size_t count, const CString& selected )
	{
		for( size_t i = 0; i < count; ++i )
			::SendDlgItemMessageW( parent, id, CB_ADDSTRING, 0, (LPARAM)items[i] );
		int index = (int)::SendDlgItemMessageW( parent, id, CB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)(LPCWSTR)selected );
		if( index == CB_ERR )
			index = (int)::SendDlgItemMessageW( parent, id, CB_ADDSTRING, 0, (LPARAM)(LPCWSTR)selected );
		::SendDlgItemMessageW( parent, id, CB_SETCURSEL, index, 0 );
	}
	class CrispAsrOptionsDlg : public CDialogImpl<CrispAsrOptionsDlg>
	{
		AppState& appState;
	public:
		static constexpr UINT IDD = IDD_CRISP_OPTIONS;
		explicit CrispAsrOptionsDlg( AppState& state ) : appState( state ) { }
		BEGIN_MSG_MAP( CrispAsrOptionsDlg )
			MESSAGE_HANDLER( WM_INITDIALOG, OnInitDialog )
			COMMAND_ID_HANDLER( IDOK, OnOk )
			COMMAND_ID_HANDLER( IDCANCEL, OnCancel )
		END_MSG_MAP()
		LRESULT OnInitDialog( UINT, WPARAM, LPARAM, BOOL& )
		{
			static const wchar_t* quants[] = { L"default", L"q4_k", L"q8_0", L"f16" };
			static const wchar_t* gpuBackends[] = { L"auto", L"vulkan", L"cpu" };
			CString quant=appState.stringLoad(L"crispAsrQuant"); if(quant.IsEmpty()) quant=L"default";
			CString gpu=appState.stringLoad(L"crispAsrGpu"); if(gpu.IsEmpty()) gpu=L"auto";
			static const wchar_t* languages[] = { L"auto", L"fa", L"en", L"de", L"fr", L"es", L"it", L"tr", L"ar", L"ru", L"ja", L"zh" };
			CString language=appState.stringLoad(L"crispAsrLanguage"); if(language.IsEmpty()) language=L"auto";
			crispPopulateCombo(m_hWnd,IDC_CASR_LANGUAGE,languages,_countof(languages),language);
			crispPopulateCombo(m_hWnd,IDC_CASR_QUANT,quants,_countof(quants),quant);
			crispPopulateCombo(m_hWnd,IDC_CASR_GPU,gpuBackends,_countof(gpuBackends),gpu);
			CString threads=appState.stringLoad(L"crispAsrThreads"); if(threads.IsEmpty()) threads=L"4";
			crispWriteText(m_hWnd,IDC_CASR_THREADS,threads);
			crispWriteText(m_hWnd,IDC_CASR_DEVICE,appState.stringLoad(L"crispAsrDevice"));
			crispWriteText(m_hWnd,IDC_CASR_ALIGNER,appState.stringLoad(L"crispAsrAligner"));
			crispWriteText(m_hWnd,IDC_CASR_CHUNK_SECONDS,appState.stringLoad(L"crispAsrChunkSeconds"));
			crispWriteText(m_hWnd,IDC_CASR_BEAM_SIZE,appState.stringLoad(L"crispAsrBeamSize"));
			crispWriteText(m_hWnd,IDC_CASR_TEMPERATURE,appState.stringLoad(L"crispAsrTemperature"));
			crispWriteText(m_hWnd,IDC_CASR_VAD_MODEL,appState.stringLoad(L"crispAsrVadModel"));
			crispWriteText(m_hWnd,IDC_CASR_HOTWORDS,appState.stringLoad(L"crispAsrHotwords"));
			crispWriteText(m_hWnd,IDC_CASR_EXTRA_FLAGS,appState.stringLoad(L"crispAsrExtraFlags"));
			::CheckDlgButton(m_hWnd,IDC_CASR_AUTO_DOWNLOAD,appState.dwordLoad( L"crispAsrAutoDownload", 0u )?BST_CHECKED:BST_UNCHECKED);
			::CheckDlgButton(m_hWnd,IDC_CASR_VAD,appState.dwordLoad(L"crispAsrVad",0u)?BST_CHECKED:BST_UNCHECKED);
			::CheckDlgButton(m_hWnd,IDC_CASR_SPLIT_PUNCT,appState.dwordLoad(L"crispAsrSplitPunct",1u)?BST_CHECKED:BST_UNCHECKED);
			::CheckDlgButton(m_hWnd,IDC_CASR_WARMUP,appState.dwordLoad(L"crispAsrWarmup",0u)?BST_CHECKED:BST_UNCHECKED);
			::CheckDlgButton(m_hWnd,IDC_CASR_FORCE_ALIGNER,appState.dwordLoad(L"crispAsrForceAligner",0u)?BST_CHECKED:BST_UNCHECKED);
			::CheckDlgButton(m_hWnd,IDC_CASR_NO_FALLBACK,appState.dwordLoad(L"crispAsrNoFallback",0u)?BST_CHECKED:BST_UNCHECKED);
			::CheckDlgButton(m_hWnd,IDC_CASR_FLASH_ATTN,appState.dwordLoad(L"crispAsrFlashAttention",0u)?BST_CHECKED:BST_UNCHECKED);
			::CheckDlgButton(m_hWnd,IDC_CASR_STRICT_PIPELINE,appState.dwordLoad(L"crispAsrStrictPipeline",0u)?BST_CHECKED:BST_UNCHECKED);
			::CheckDlgButton(m_hWnd,IDC_CASR_VERBOSE,appState.dwordLoad(L"crispAsrVerbose",0u)?BST_CHECKED:BST_UNCHECKED);
			::CheckDlgButton(m_hWnd,IDC_CASR_NO_GPU,appState.dwordLoad(L"crispAsrNoGpu",0u)?BST_CHECKED:BST_UNCHECKED);
			CenterWindow(GetParent());
			return TRUE;
		}
		LRESULT OnOk( UINT, INT, HWND, BOOL& )
		{
			appState.stringStore(L"crispAsrQuant",crispReadText(m_hWnd,IDC_CASR_QUANT));
			appState.stringStore(L"crispAsrLanguage",crispReadText(m_hWnd,IDC_CASR_LANGUAGE));
			appState.stringStore(L"crispAsrThreads",crispReadText(m_hWnd,IDC_CASR_THREADS));
			appState.stringStore(L"crispAsrGpu",crispReadText(m_hWnd,IDC_CASR_GPU));
			appState.stringStore(L"crispAsrDevice",crispReadText(m_hWnd,IDC_CASR_DEVICE));
			appState.stringStore(L"crispAsrAligner",crispReadText(m_hWnd,IDC_CASR_ALIGNER));
			appState.stringStore(L"crispAsrChunkSeconds",crispReadText(m_hWnd,IDC_CASR_CHUNK_SECONDS));
			appState.stringStore(L"crispAsrBeamSize",crispReadText(m_hWnd,IDC_CASR_BEAM_SIZE));
			appState.stringStore(L"crispAsrTemperature",crispReadText(m_hWnd,IDC_CASR_TEMPERATURE));
			appState.stringStore(L"crispAsrVadModel",crispReadText(m_hWnd,IDC_CASR_VAD_MODEL));
			appState.stringStore(L"crispAsrHotwords",crispReadText(m_hWnd,IDC_CASR_HOTWORDS));
			appState.stringStore(L"crispAsrExtraFlags",crispReadText(m_hWnd,IDC_CASR_EXTRA_FLAGS));
			appState.dwordStore(L"crispAsrAutoDownload",::IsDlgButtonChecked(m_hWnd,IDC_CASR_AUTO_DOWNLOAD)==BST_CHECKED?1u:0u);
			appState.dwordStore(L"crispAsrVad",::IsDlgButtonChecked(m_hWnd,IDC_CASR_VAD)==BST_CHECKED?1u:0u);
			appState.dwordStore(L"crispAsrSplitPunct",::IsDlgButtonChecked(m_hWnd,IDC_CASR_SPLIT_PUNCT)==BST_CHECKED?1u:0u);
			appState.dwordStore(L"crispAsrWarmup",::IsDlgButtonChecked(m_hWnd,IDC_CASR_WARMUP)==BST_CHECKED?1u:0u);
			appState.dwordStore(L"crispAsrForceAligner",::IsDlgButtonChecked(m_hWnd,IDC_CASR_FORCE_ALIGNER)==BST_CHECKED?1u:0u);
			appState.dwordStore(L"crispAsrNoFallback",::IsDlgButtonChecked(m_hWnd,IDC_CASR_NO_FALLBACK)==BST_CHECKED?1u:0u);
			appState.dwordStore(L"crispAsrFlashAttention",::IsDlgButtonChecked(m_hWnd,IDC_CASR_FLASH_ATTN)==BST_CHECKED?1u:0u);
			appState.dwordStore(L"crispAsrStrictPipeline",::IsDlgButtonChecked(m_hWnd,IDC_CASR_STRICT_PIPELINE)==BST_CHECKED?1u:0u);
			appState.dwordStore(L"crispAsrVerbose",::IsDlgButtonChecked(m_hWnd,IDC_CASR_VERBOSE)==BST_CHECKED?1u:0u);
			appState.dwordStore(L"crispAsrNoGpu",::IsDlgButtonChecked(m_hWnd,IDC_CASR_NO_GPU)==BST_CHECKED?1u:0u);
			EndDialog(IDOK);
			return 0;
		}
		LRESULT OnCancel( UINT, INT, HWND, BOOL& )
		{
			EndDialog(IDCANCEL);
			return 0;
		}
	};
}

void showCrispAsrOptions( AppState& state, HWND owner )
{
	CrispAsrOptionsDlg dialog{ state };
	dialog.DoModal( owner );
}

constexpr int progressMaxInteger = 1024 * 8;


HRESULT LoadModelDlg::show()
{
	auto res = DoModal( nullptr );
	if( res == -1 )
		return HRESULT_FROM_WIN32( GetLastError() );
	if( res == IDOK )
	{
		if( crispAsrOnly )
			return SCREEN_TRANSCRIBE;
		HRESULT hr = appState.lastScreenLoad();
		switch( hr )
		{
		case SCREEN_TRANSCRIBE:
		case SCREEN_CAPTURE:
			return hr;
		default:
			return SCREEN_TRANSCRIBE;
		}
	}
	return S_OK;
}

LRESULT LoadModelDlg::OnInitDialog( UINT nMessage, WPARAM wParam, LPARAM lParam, BOOL& bHandled )
{
	DoDataExchange( false );
	cbConsole.initialize( m_hWnd, IDC_CONSOLE, appState );
	implPopulateCombobox( cbModelType, appState.source.impl );
	engineSelector.AddString( L"Built-in Whisper" );
	engineSelector.AddString( L"Auto (use Vulkan when eligible)" );
	engineSelector.AddString( L"classic whisper.cpp Vulkan (GGML)" );
	engineSelector.AddString( L"transcribe.cpp Vulkan (GGUF)" );
	engineSelector.AddString( L"classic whisper.cpp CUDA (GGML)" );
	engineSelector.AddString( L"transcribe.cpp CUDA (GGUF)" );
	// Legacy CrispASR settings must never restore a selectable first-class engine.
	const std::uint32_t savedEngineChoice = appState.dwordLoad( L"transcriptionEngineChoice", 0xFFFFFFFFu );
	if( !WhisperDesktop::isWhisperEngineChoiceValue( savedEngineChoice ) )
	{
		const auto settings = appState.loadSettings();
		const std::uint32_t normalizedChoice = WhisperDesktop::resolveWhisperEngineChoice(
			savedEngineChoice, appState.dwordLoad( L"lastWhisperEngineChoice", 0xFFFFFFFFu ),
			settings.vulkanEnabled );
		appState.dwordStore( L"transcriptionEngineChoice", normalizedChoice );
	}
	appState.dwordStore( L"transcribeEngine", 0u );
	crispAsrOnly = false;
	engineSelector.SetCurSel( WhisperDesktop::modelScreenEngineIndexForChoice(
		appState.dwordLoad( L"transcriptionEngineChoice", 0u )) );
	crispBackendSelector.ShowWindow( SW_HIDE );
	crispOptionsButton.ShowWindow( SW_HIDE );
	::ShowWindow( GetDlgItem( IDC_LOAD_BACKEND_LABEL ), SW_HIDE );
	HRESULT hr = work.create( this );
	if( FAILED( hr ) )
	{
		CString text = L"CreateThreadpoolWork failed\n";
		text += formatErrorMessage( hr );
		::MessageBox( m_hWnd, text, L"Unable to load the model", MB_OK | MB_ICONWARNING );
		return TRUE;
	}
	editorsWindows = {
		engineSelector, modelPath, GetDlgItem( IDC_BROWSE ), cbModelType,
		GetDlgItem( IDC_MODEL_ADV ), GetDlgItem( IDC_MODEL_MANAGER ),
		GetDlgItem( IDC_MODEL_HINT ),
		GetDlgItem( IDC_MODEL_PATH_LABEL ), GetDlgItem( IDC_MODEL_IMPL_LABEL ),
		GetDlgItem( IDC_HYPERLINKS ), GetDlgItem( IDOK ), GetDlgItem( IDCANCEL )
	};
	pendingWindows = { GetDlgItem( IDC_PENDING_TEXT ), progressBar };
	progressBar.SetRange32( 0, progressMaxInteger );
	progressBar.SetStep( 1 );
	appState.setupIcon( this );
	modelPath.SetWindowText( appState.source.path );
	updateEngineControls();
	ATLVERIFY( CenterWindow() );
	// Always show the engine/model landing page with the last choices preselected.
	return 0;
}

LRESULT LoadModelDlg::OnBrowse( UINT, INT, HWND, BOOL& bHandled )
{
	bHandled = TRUE;
	CString selectedPath;
	modelPath.GetWindowText( selectedPath );
	LPCTSTR filter = L"All supported model files (*.gguf;*.bin)\0*.gguf;*.bin\0All files (*.*)\0*.*\0\0";
	LPCTSTR title = L"Select a CrispASR model file";
	if( crispAsrOnly )
	{
		CString backend;
		crispBackendSelector.GetWindowText( backend );
		if( backend.CompareNoCase( L"whisper" ) == 0 )
		{
			filter = L"Whisper GGML models (*.bin)\0*.bin\0All files (*.*)\0*.*\0\0";
			title = L"Select a legacy Whisper GGML model (.bin)";
		}
		else if( backend.CompareNoCase( L"auto" ) != 0 )
		{
			filter = L"GGUF model files (*.gguf)\0*.gguf\0All files (*.*)\0*.*\0\0";
			title = L"Select a CrispASR GGUF model";
		}
	}
	else
	{
		filter = L"Whisper model files (*.bin;*.gguf)\0*.bin;*.gguf\0All files (*.*)\0*.*\0\0";
		title = L"Select a Whisper model file";
	}
	if( !getOpenFileName( m_hWnd, title, filter, selectedPath ) )
		return 0;
	managerSelectedPath.Empty();
	managerSelectedDigest.clear();
	modelPath.SetWindowText( selectedPath );
	return 0;
}

LRESULT LoadModelDlg::validationError( LPCTSTR message )
{
	reportError( m_hWnd, message, L"Unable to load the model" );
	return 0;
}

LRESULT LoadModelDlg::validationError( LPCTSTR message, HRESULT hr )
{
	reportError( m_hWnd, message, L"Unable to load the model", hr );
	return 0;
}

void LoadModelDlg::setPending( bool nowPending )
{
	const BOOL enable = nowPending ? FALSE : TRUE;
	for( HWND w : editorsWindows )
		::EnableWindow( w, enable );

	const int show = nowPending ? SW_NORMAL : SW_HIDE;
	for( HWND w : pendingWindows )
		::ShowWindow( w, show );

	if( nowPending )
		progressBar.SetMarquee( TRUE, 0 );
	else
		progressBar.SetMarquee( FALSE, 0 );
}

LRESULT LoadModelDlg::OnOk( UINT, INT, HWND, BOOL& bHandled )
{
	modelPath.GetWindowText( path );
	path.Trim();
	crispAsrOnly = false;
	selectedEngineChoice = WhisperDesktop::modelScreenEngineChoiceFromIndex( engineSelector.GetCurSel() );
	if( path.GetLength() <= 0 )
		return validationError( L"Please select a Whisper model file (.bin or .gguf)" );
	impl = implGetValue( cbModelType );
	if( impl == (Whisper::eModelImplementation)0 )
		return validationError( L"Please select a Whisper model implementation" );
	{
		const CString extension = ::PathFindExtension( path );
		if( ( selectedEngineChoice == WhisperDesktop::EngineChoice::WhisperCppVulkan ||
			selectedEngineChoice == WhisperDesktop::EngineChoice::WhisperCppCuda ) &&
			extension.CompareNoCase( L".bin" ) != 0 )
			return validationError( L"classic whisper.cpp requires a GGML .bin model." );
		if( ( selectedEngineChoice == WhisperDesktop::EngineChoice::TranscribeCppVulkan ||
			selectedEngineChoice == WhisperDesktop::EngineChoice::TranscribeCppCuda ) &&
			extension.CompareNoCase( L".gguf" ) != 0 )
			return validationError( L"transcribe.cpp requires a GGUF model." );
	}
	{
		if( protectedModelFile != INVALID_HANDLE_VALUE ) { CloseHandle(protectedModelFile); protectedModelFile = INVALID_HANDLE_VALUE; }
		if( protectedModelDirectory != INVALID_HANDLE_VALUE ) { CloseHandle(protectedModelDirectory); protectedModelDirectory = INVALID_HANDLE_VALUE; }
		const bool selectedByManager = !managerSelectedDigest.empty() && managerSelectedPath.CompareNoCase(path) == 0;
		if( selectedByManager )
		{
			const std::wstring selectedPath(path.GetString());
			const std::size_t slash = selectedPath.find_last_of(L'\\');
			if( slash == std::wstring::npos ) return validationError(L"Invalid managed model path.");
			HRESULT hr = WhisperDesktop::WindowsModelStore::openManagedDirectory(
				selectedPath.substr(0, slash), protectedModelDirectory );
			if( FAILED(hr) ) return validationError(L"Unable to lock the managed model directory.", hr);
			hr = WhisperDesktop::WindowsFileHash::openRegularFileForRead(
				selectedPath, protectedModelFile );
			if( FAILED(hr) )
			{
				CloseHandle(protectedModelDirectory);
				protectedModelDirectory = INVALID_HANDLE_VALUE;
				return validationError(L"Unable to open the verified managed model without following a reparse point", hr);
			}
			LARGE_INTEGER size{};
			if( !GetFileSizeEx(protectedModelFile, &size) || size.QuadPart < 4 )
			{
				hr = HRESULT_FROM_WIN32(GetLastError() == ERROR_SUCCESS ? ERROR_BAD_FORMAT : GetLastError());
				CloseHandle(protectedModelFile); protectedModelFile = INVALID_HANDLE_VALUE;
				CloseHandle(protectedModelDirectory); protectedModelDirectory = INVALID_HANDLE_VALUE;
				return validationError(L"Unable to read the model file size", hr);
			}
			appState.source.sizeInBytes = static_cast<ULONGLONG>(size.QuadPart);
			std::string actualDigest;
			hr = WhisperDesktop::WindowsFileHash::sha256FileHandle(protectedModelFile, actualDigest);
			if( FAILED(hr) || !WhisperDesktop::ModelCatalogue::equalsHexNoCase(managerSelectedDigest, actualDigest) )
			{
				if( SUCCEEDED(hr) ) hr = HRESULT_FROM_WIN32(ERROR_CRC);
				CloseHandle(protectedModelFile); protectedModelFile = INVALID_HANDLE_VALUE;
				CloseHandle(protectedModelDirectory); protectedModelDirectory = INVALID_HANDLE_VALUE;
				return validationError(L"The selected managed model changed after verification. Verify it again before loading.", hr);
			}
		}
		else
		{
			// Preserve the existing manual-browse behavior, including normal Windows path resolution.
			CAtlFile file;
			HRESULT hr = file.Create(path, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING);
			if( FAILED(hr) ) return validationError(L"Unable to open the Whisper model file", hr);
			ULONGLONG cb = 0;
			file.GetSize(cb);
			appState.source.sizeInBytes = cb;
		}
	}
	appState.dwordStore( L"transcribeEngine", 0u );
	setPending( true );
	const HRESULT postHr = work.post();
	if( FAILED(postHr) )
	{
		setPending(false);
		if( protectedModelFile != INVALID_HANDLE_VALUE ) { CloseHandle(protectedModelFile); protectedModelFile = INVALID_HANDLE_VALUE; }
		if( protectedModelDirectory != INVALID_HANDLE_VALUE ) { CloseHandle(protectedModelDirectory); protectedModelDirectory = INVALID_HANDLE_VALUE; }
		return validationError(L"Unable to start the model loading worker.", postHr);
	}
	return 0;
}

static HRESULT loadModel( const wchar_t* path, Whisper::sModelSetup setup, const Whisper::sLoadModelCallbacks* callbacks, Whisper::iModel** pp )
{
	constexpr bool dbgTestClone = false;

	if constexpr( dbgTestClone )
		setup.flags |= (uint32_t)Whisper::eGpuModelFlags::Cloneable;

	CComPtr<Whisper::iModel> res;
	CHECK( Whisper::loadModel( path, setup, callbacks, &res ) );

	if constexpr( dbgTestClone )
	{
		CComPtr<Whisper::iModel> clone;
		CHECK( res->clone( &clone ) );
		*pp = clone.Detach();
		return S_OK;
	}
	else
	{
		*pp = res.Detach();
		return S_OK;
	}
}

void __stdcall LoadModelDlg::poolCallback() noexcept
{
	CComPtr<Whisper::iModel> model;
	clearLastError();
	loadError = L"";
	Whisper::sLoadModelCallbacks lmcb;
	lmcb.cancel = nullptr;
	lmcb.progress = &LoadModelDlg::progressCallback;
	lmcb.pv = this;
	Whisper::sModelSetup setup;
	setup.impl = impl;
	setup.flags = appState.gpuFlagsLoad();
	CString adapter = appState.stringLoad( L"gpu" );
	setup.adapter = adapter;
	HANDLE loadGuard = protectedModelFile;
	HANDLE directoryGuard = protectedModelDirectory;
	protectedModelFile = INVALID_HANDLE_VALUE;
	protectedModelDirectory = INVALID_HANDLE_VALUE;
	HRESULT hr = ::loadModel( path, setup, &lmcb, &model );
	if( loadGuard != INVALID_HANDLE_VALUE ) CloseHandle(loadGuard);
	if( directoryGuard != INVALID_HANDLE_VALUE ) CloseHandle(directoryGuard);
	if( SUCCEEDED( hr ) )
		appState.model = model;
	else
		getLastError( loadError );

	this->PostMessage( WM_CALLBACK_STATUS, (WPARAM)hr );
}

HRESULT __stdcall LoadModelDlg::progressCallback( double val, void* pv ) noexcept
{
	LoadModelDlg& dialog = *(LoadModelDlg*)pv;
	constexpr double mul = progressMaxInteger;
	int pos = lround( mul * val );
	dialog.progressBar.PostMessage( PBM_SETPOS, pos, 0 );
	return S_OK;
}

LRESULT LoadModelDlg::OnCallbackStatus( UINT, WPARAM wParam, LPARAM, BOOL& bHandled )
{
	setPending( false );

	bHandled = TRUE;
	const HRESULT hr = (HRESULT)wParam;
	if( FAILED( hr ) )
	{
		LPCTSTR failMessage = L"Error loading the model";
		if( loadError.GetLength() > 0 )
		{
			CString tmp = failMessage;
			tmp += L"\n";
			tmp += loadError;
			return validationError( tmp, hr );
		}
		else
			return validationError( failMessage, hr );
	}

	appState.source.path = path;
	appState.source.impl = impl;
	const auto transition = WhisperDesktop::planEngineChoiceTransition(
		appState.dwordLoad( L"transcriptionEngineChoice", 0xFFFFFFFFu ),
		appState.dwordLoad( L"lastWhisperEngineChoice", 0xFFFFFFFFu ),
		selectedEngineChoice, appState.dwordLoad( L"vulkanEngineEnabled", 0u ) != 0u );
	appState.dwordStore( L"transcribeEngine", 0u );
	appState.dwordStore( L"lastWhisperEngineChoice", transition.lastWhisperChoice );
	appState.dwordStore( L"transcriptionEngineChoice", transition.selectedChoice );
	if( transition.updateLegacyVulkanEnabled )
		appState.dwordStore( L"vulkanEngineEnabled", transition.legacyVulkanEnabled ? 1u : 0u );
	appState.saveModelSource();

	EndDialog( IDOK );
	return 0;
}

LRESULT LoadModelDlg::OnHyperlink( int idCtrl, LPNMHDR pnmh, BOOL& bHandled )
{
	const UINT code = pnmh->code;
	switch( code )
	{
	case NM_CLICK:
	case NM_RETURN:
		break;
	default:
		return 0;
	}

	PNMLINK pNMLink = (PNMLINK)pnmh;
	LPCTSTR url = pNMLink->item.szUrl;
	ShellExecute( NULL, L"open", url, NULL, NULL, SW_SHOW );
	bHandled = TRUE;
	return 0;
}

void LoadModelDlg::onModelAdvanced()
{
	ModelAdvancedDlg dlg{ appState };
	dlg.show( m_hWnd );
}

void LoadModelDlg::onModelManager()
{
	CString selectedPath;
	std::string selectedDigest;
	ModelManagerDlg dlg{ appState };
	if( dlg.show( m_hWnd, selectedPath, selectedDigest ) && !selectedPath.IsEmpty() )
	{
		managerSelectedPath = selectedPath;
		managerSelectedDigest = std::move(selectedDigest);
		modelPath.SetWindowText( selectedPath );
	}
}

void LoadModelDlg::updateCrispModelHint()
{
	CString backend;
	crispBackendSelector.GetWindowText( backend );
	LPCTSTR hint = L"Choose a backend-compatible GGUF model, or leave the model blank to download its default.";
	if( backend.CompareNoCase( L"auto" ) == 0 )
		hint = L"Auto detects the backend for a local model. With a blank model, CrispASR downloads the default Parakeet model.";
	else if( backend.CompareNoCase( L"parakeet" ) == 0 )
		hint = L"Use CrispASR's NeMo-derived Parakeet GGUF. Parakeet files exported by transcribe.cpp use a different, unsupported layout.";
	else if( backend.CompareNoCase( L"whisper" ) == 0 )
		hint = L"The standard Whisper backend requires a legacy GGML .bin model, not a GGUF file.";
	else if( backend.CompareNoCase( L"thewhisper" ) == 0 )
		hint = L"TheWhisper is specifically for TheStageAI/thewhisper-large-v3-turbo GGUF; it is not a generic Whisper GGUF backend.";
	::SetDlgItemTextW( m_hWnd, IDC_MODEL_HINT, hint );
}

LRESULT LoadModelDlg::OnBackendChange( UINT, INT, HWND, BOOL& )
{
	updateCrispModelHint();
	return 0;
}

void LoadModelDlg::updateEngineControls()
{
	crispAsrOnly = false;
	crispBackendSelector.ShowWindow( SW_HIDE );
	crispOptionsButton.ShowWindow( SW_HIDE );
	::ShowWindow( GetDlgItem( IDC_LOAD_BACKEND_LABEL ), SW_HIDE );
	::ShowWindow( GetDlgItem( IDC_MODEL_IMPL_LABEL ), SW_SHOW );
	cbModelType.ShowWindow( SW_SHOW );
	::ShowWindow( GetDlgItem( IDC_MODEL_ADV ), SW_SHOW );
	::ShowWindow( GetDlgItem( IDC_MODEL_MANAGER ), SW_SHOW );
	::ShowWindow( GetDlgItem( IDC_HYPERLINKS ), SW_SHOW );
	::SetWindowTextW( m_hWnd, L"Choose Engine and Model" );
	::SetDlgItemTextW( m_hWnd, IDC_MODEL_PATH_LABEL, L"Whisper model:" );
	LPCTSTR hint = L"Choose a model and one of the five supported execution variants, or Auto to select Vulkan when eligible.";
	switch( WhisperDesktop::modelScreenEngineChoiceFromIndex( engineSelector.GetCurSel() ) )
	{
	case WhisperDesktop::EngineChoice::AutoVulkan:
		hint = L"Automatically use the matching Vulkan engine when the model, output format and audio duration are eligible; otherwise use built-in Whisper.";
		break;
	case WhisperDesktop::EngineChoice::WhisperCppVulkan:
		hint = L"classic whisper.cpp Vulkan uses a GGML .bin model.";
		break;
	case WhisperDesktop::EngineChoice::TranscribeCppVulkan:
		hint = L"transcribe.cpp Vulkan uses a GGUF model.";
		break;
	case WhisperDesktop::EngineChoice::WhisperCppCuda:
		hint = L"classic whisper.cpp CUDA uses a GGML .bin model. CUDA execution requires its separate CUDA CLI/runtime.";
		break;
		case WhisperDesktop::EngineChoice::TranscribeCppCuda:
			hint = L"transcribe.cpp CUDA uses a GGUF model and its own CUDA executable, device registry and runtime identity.";
			break;
	default:
		break;
	}
	::SetDlgItemTextW( m_hWnd, IDC_MODEL_HINT, hint );
}
LRESULT LoadModelDlg::OnEngineChange( UINT, INT, HWND, BOOL& )
{
	updateEngineControls();
	return 0;
}
void LoadModelDlg::onCrispAsrOptions()
{
	showCrispAsrOptions( appState, m_hWnd );
}
