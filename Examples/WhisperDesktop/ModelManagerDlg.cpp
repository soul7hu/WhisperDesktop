#include "stdafx.h"
#include "ModelManagerDlg.h"
#include "Win11Chrome.h"
#include <shellapi.h>
#include <algorithm>
#include <vector>

using WhisperDesktop::ModelCatalogue::Record;
using WhisperDesktop::ModelCatalogue::Verification;
using ImportStatus = WhisperDesktop::WindowsModelImporter::Status;

namespace
{
	CString sizeText( std::uint64_t bytes )
	{
		CString value;
		value.Format( L"%.0f MiB", static_cast<double>( bytes ) / ( 1024.0 * 1024.0 ) );
		return value;
	}
	CString verificationText( Verification result )
	{
		switch( result )
		{
		case Verification::Verified: return L"Verified";
		case Verification::InvalidCatalogueEntry: return L"invalid catalogue entry";
		case Verification::FileTooSmall: return L"file is smaller than the approved range";
		case Verification::FileTooLarge: return L"file is larger than the approved range";
		case Verification::FormatMismatch: return L"file format mismatch";
		case Verification::HashMismatch: return L"SHA-256 mismatch";
		default: return L"unknown verification result";
		}
	}
	std::wstring absolutePath( const std::wstring& value )
	{
		if( value.empty() ) return {};
		const DWORD required = GetFullPathNameW( value.c_str(), 0, nullptr, nullptr );
		if( required == 0 ) return {};
		std::vector<wchar_t> buffer( static_cast<std::size_t>( required ) + 1 );
		const DWORD length = GetFullPathNameW( value.c_str(), static_cast<DWORD>( buffer.size() ), buffer.data(), nullptr );
		if( length == 0 || length >= buffer.size() ) return {};
		std::wstring result( buffer.data(), length );
		while( result.size() > 3 && result.back() == L'\\' ) result.pop_back();
		return result;
	}
	bool samePath( const std::wstring& a, const std::wstring& b )
	{
		const auto left = absolutePath( a ), right = absolutePath( b );
		return !left.empty() && !right.empty() &&
			CompareStringOrdinal( left.c_str(), -1, right.c_str(), -1, TRUE ) == CSTR_EQUAL;
	}
	bool inspectFile( const std::wstring& path, bool& exists, bool& regular )
	{
		exists = regular = false;
		const DWORD attributes = GetFileAttributesW( path.c_str() );
		if( attributes == INVALID_FILE_ATTRIBUTES )
		{
			const DWORD error = GetLastError();
			return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
		}
		exists = true;
		regular = ( attributes & ( FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT ) ) == 0;
		return true;
	}
	void openPage( HWND owner, const char* url )
	{
		std::wstring wide;
		if( !WhisperDesktop::WindowsModelStore::toWideUtf8( url, wide ) )
		{
			reportError( owner, L"Unable to read the model catalogue URL.", L"Model Manager" );
			return;
		}
		const HINSTANCE result = ShellExecuteW( owner, L"open", wide.c_str(), nullptr, nullptr, SW_SHOWNORMAL );
		if( reinterpret_cast<INT_PTR>( result ) <= 32 )
			reportError( owner, L"Unable to open the model information page.", L"Model Manager",
				HRESULT_FROM_WIN32( ERROR_ACCESS_DENIED ) );
	}
}

bool ModelManagerDlg::show( HWND owner, CString& selectedPath, std::string& selectedDigest )
{
	const INT_PTR result = DoModal( owner );
	if( result != IDOK || chosenPath.IsEmpty() || chosenDigest.empty() ) return false;
	selectedPath = chosenPath;
	selectedDigest = chosenDigest;
	return true;
}

LRESULT ModelManagerDlg::OnInitDialog( UINT, WPARAM, LPARAM, BOOL& )
{
	WhisperDesktop::ApplyWindows11Chrome( m_hWnd );
	DoDataExchange( false );
	progressBar.SetRange32( 0, 100 );
	progressBar.SetPos( 0 );
	progressBar.SetMarquee( FALSE, 0 );
	cancelOperationButton.ShowWindow( SW_HIDE );
	const HRESULT hr = work.create( this );
	if( FAILED( hr ) )
	{
		CString message = L"Unable to create the model worker.\n";
		message += formatErrorMessage( hr );
		::MessageBoxW( m_hWnd, message, L"Model Manager", MB_OK | MB_ICONWARNING );
		EndDialog( IDCANCEL );
		return TRUE;
	}
	refreshInventory();
	CenterWindow( GetParent() );
	return TRUE;
}

const Record* ModelManagerDlg::selectedRecord()
{
	const int row = modelList.GetCurSel();
	if( row == LB_ERR ) return nullptr;
	const DWORD_PTR item = modelList.GetItemData( row );
	if( item >= WhisperDesktop::ModelCatalogue::records.size() ) return nullptr;
	return &WhisperDesktop::ModelCatalogue::records[ static_cast<std::size_t>( item ) ];
}

const ModelManagerDlg::LocalModelEntry* ModelManagerDlg::selectedLocalModel(){int row=modelList.GetCurSel();if(row==LB_ERR)return nullptr;DWORD_PTR item=modelList.GetItemData(row);std::size_t n=WhisperDesktop::ModelCatalogue::records.size();if(item<n||item-n>=localModels.size())return nullptr;return &localModels[static_cast<std::size_t>(item-n)];}

bool ModelManagerDlg::managedPathFor( const Record& record, std::wstring& path ) const
{
	path.clear();
	std::wstring directory;
	if( FAILED( WhisperDesktop::WindowsModelStore::modelDirectory( directory ) ) ) return false;
	HANDLE directoryHandle = INVALID_HANDLE_VALUE;
	if( FAILED(WhisperDesktop::WindowsModelStore::openManagedDirectory(directory, directoryHandle)) ) return false;
	struct DirectoryGuard { HANDLE value; ~DirectoryGuard(){ if(value!=INVALID_HANDLE_VALUE) CloseHandle(value); } } directoryGuard{directoryHandle};
	const std::string leaf = WhisperDesktop::ModelCatalogue::managedFileName( record );
	std::wstring wideLeaf;
	if( leaf.empty() || !WhisperDesktop::WindowsModelStore::toWideUtf8( leaf, wideLeaf ) ) return false;
	if( !directory.empty() && directory.back() != L'\\' ) directory.push_back( L'\\' );
	path = directory + wideLeaf;
	if( GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES ) return true;
	const std::string legacyLeaf = WhisperDesktop::ModelCatalogue::legacyManagedFileName(record);
	std::wstring legacyWide;
	if( legacyLeaf.empty() || !WhisperDesktop::WindowsModelStore::toWideUtf8(legacyLeaf, legacyWide) ) return true;
	const std::wstring legacyPath = directory + legacyWide;
	if( GetFileAttributesW(legacyPath.c_str()) != INVALID_FILE_ATTRIBUTES ) path = legacyPath;
	return true;
}

bool ModelManagerDlg::isActiveModelPath( const std::wstring& path ) const
{
	if( appState.source.path.IsEmpty() ) return appState.model.p != nullptr;
	return samePath( path, std::wstring( appState.source.path.GetString() ) );
}

void ModelManagerDlg::refreshInventory()
{
	DWORD_PTR previous = static_cast<DWORD_PTR>(-1);
	const int oldRow = modelList.GetCurSel();
	if( oldRow != LB_ERR ) previous = modelList.GetItemData(oldRow);
	modelList.ResetContent();
	localModels.clear();
	const auto& records = WhisperDesktop::ModelCatalogue::records;
	for( std::size_t i = 0; i < records.size(); ++i )
	{
		CString name, state = L"Not installed";
		makeUtf16(name, records[i].displayName);
		std::wstring path;
		if( managedPathFor(records[i], path) )
		{
			bool exists = false, regular = false;
			if( inspectFile(path, exists, regular) )
				state = !exists ? L"Not installed" : (regular ? L"Installed - verify before use" : L"Path conflict");
		}
		const int row = modelList.AddString(name + L"  [" + state + L"]");
		if( row != LB_ERR && row != LB_ERRSPACE ) modelList.SetItemData(row, static_cast<DWORD_PTR>(i));
	}
	std::wstring directory;
	if( SUCCEEDED(WhisperDesktop::WindowsModelStore::modelDirectory(directory)) )
	{
		std::vector<WhisperDesktop::WindowsModelStore::ManagedRevision> revisions;
		const HRESULT inventoryHr = WhisperDesktop::WindowsModelStore::enumerateManagedRevisions(directory, revisions);
		if( FAILED(inventoryHr) )
			setStatus(L"Unable to safely enumerate managed model revisions.");
		else
		{
			for( const auto& revision : revisions )
			{
				LocalModelEntry entry;
				entry.path = revision.path;
				entry.displayName = L"Previous managed revision";
				entry.digest = revision.digest;
				entry.modelId = revision.modelId;
				entry.format = revision.format;
				entry.managedRevision = true;
				localModels.push_back(std::move(entry));
			}
		}
		HANDLE inventoryDirectory = INVALID_HANDLE_VALUE;
		if( FAILED(WhisperDesktop::WindowsModelStore::openManagedDirectory(directory, inventoryDirectory)) ) return;
		struct InventoryDirectoryGuard { HANDLE value; ~InventoryDirectoryGuard(){ if(value!=INVALID_HANDLE_VALUE) CloseHandle(value); } } inventoryGuard{inventoryDirectory};
		std::wstring pattern = directory;
		if( !pattern.empty() && pattern.back() != L'\\' ) pattern.push_back(L'\\');
		pattern += L"*.*";
		WIN32_FIND_DATAW data{};
		HANDLE search = FindFirstFileW(pattern.c_str(), &data);
		if( search != INVALID_HANDLE_VALUE )
		{
			do
			{
				if( (data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0 ) continue;
				const std::wstring leaf(data.cFileName);
				std::string utf8;
				if( FAILED(WhisperDesktop::WindowsFileHash::toUtf8(leaf, utf8)) ) continue;
				std::string digest;
				WhisperDesktop::ModelCatalogue::FileFormat format{};
				if( !WhisperDesktop::LocalModelImportPolicy::parseManagedFileName(utf8, digest, format) ) continue;
				LocalModelEntry entry;
				entry.path = directory;
				if( !entry.path.empty() && entry.path.back() != L'\\' ) entry.path.push_back(L'\\');
				entry.path += leaf;
				entry.displayName = format == WhisperDesktop::ModelCatalogue::FileFormat::Gguf
					? L"Imported local GGUF model" : L"Imported local GGML model";
				entry.digest = digest;
				entry.format = format;
				localModels.push_back(std::move(entry));
			} while( FindNextFileW(search, &data) );
			FindClose(search);
		}
	}
	for( std::size_t i = 0; i < localModels.size(); ++i )
	{
		CString digest, suffix, label;
		makeUtf16(digest, localModels[i].digest.substr(0, 12).c_str());
		suffix.Format(L"  [%s]", digest.GetString());
		label = localModels[i].displayName.c_str();
		if( localModels[i].managedRevision )
		{
			CString modelId;
			makeUtf16(modelId, localModels[i].modelId.c_str());
			label += L": ";
			label += modelId;
		}
		label += suffix;
		const int row = modelList.AddString(label);
		if( row != LB_ERR && row != LB_ERRSPACE )
			modelList.SetItemData(row, static_cast<DWORD_PTR>(records.size() + i));
	}
	if( modelList.GetCount() > 0 )
	{
		int selected = LB_ERR;
		for( int row = 0; row < modelList.GetCount(); ++row )
			if( modelList.GetItemData(row) == previous ) { selected = row; break; }
		modelList.SetCurSel(selected == LB_ERR ? 0 : selected);
	}
	updateDetails();
	updateControls();
}

void ModelManagerDlg::updateDetails()
{
	const Record* record = selectedRecord();
	const LocalModelEntry* local = selectedLocalModel();
	if( local )
	{
		CString digest, modelId, details;
		makeUtf16(digest, local->digest.c_str());
		makeUtf16(modelId, local->modelId.c_str());
		const wchar_t* format = local->format == WhisperDesktop::ModelCatalogue::FileFormat::Gguf ? L"GGUF" : L"GGML";
		if( local->managedRevision )
			details.Format(L"Previous managed catalogue revision\nModel ID: %s\nFormat: %s\nSHA-256 in managed filename: %s\n\nFull-digest revisions are identified by their complete SHA-256. Legacy 12-character names are rehashed and checked against the full digest before use. The previous version is retained for rollback; publisher authenticity is not inferred from its filename.",
				modelId.GetString(), format, digest.GetString());
		else
			details.Format(L"%s\nFormat: %s\nSHA-256: %s\n\nImported local copy. Digest is rechecked before use; publisher identity and engine compatibility are not authenticated.",
				local->displayName.c_str(), format, digest.GetString());
		detailsText.SetWindowText(details);
		return;
	}
	if( !record )
	{
		detailsText.SetWindowText(L"Select a model to inspect its format, source, licence and installed revisions.");
		return;
	}
	CString name, format, revision, digest, licence, details;
	makeUtf16(name, record->displayName);
	makeUtf16(format, record->formatLabel);
	makeUtf16(revision, record->sourceRevision);
	makeUtf16(digest, record->sha256);
	makeUtf16(licence, record->licenseId);
	const CString minimum = sizeText(record->minimumBytes), maximum = sizeText(record->maximumBytes);
	details.Format(L"%s\nFormat: %s\nApproximate size: %s - %s\nPinned source revision: %s\nSHA-256: %s\nLicence: %s\n\nUpdate from a local file stages a new copy and retains older managed revisions.",
		name.GetString(), format.GetString(), minimum.GetString(), maximum.GetString(),
		revision.GetString(), digest.GetString(), licence.GetString());
	detailsText.SetWindowText(details);
}

void ModelManagerDlg::updateControls()
{
	const Record* record = selectedRecord();
	const LocalModelEntry* local = selectedLocalModel();
	bool valid = false, exists = false, regular = false;
	std::wstring path;
	if( record && managedPathFor( *record, path ) )
		valid = inspectFile( path, exists, regular );
	else if( local )
	{
		path = local->path;
		valid = inspectFile( path, exists, regular );
	}
	const bool canUseOrRemove = !busy && valid && exists && regular;
	modelList.EnableWindow( !busy );
	sourceButton.EnableWindow( record != nullptr && !busy );
	licenseButton.EnableWindow( record != nullptr && !busy );
	updateButton.EnableWindow( record != nullptr && !busy );
	importButton.EnableWindow( !busy );
	useButton.EnableWindow( canUseOrRemove );
	removeButton.EnableWindow( canUseOrRemove && !isActiveModelPath( path ) );
	const bool canCancelImport = busy && (task == Task::Import || task == Task::Update ||
		task == Task::VerifyCatalogue || task == Task::VerifyLocal);
	cancelOperationButton.ShowWindow( canCancelImport ? SW_SHOW : SW_HIDE );
	cancelOperationButton.EnableWindow(
		canCancelImport && !cancellationFlag.load( std::memory_order_acquire ) );
}

void ModelManagerDlg::setStatus( LPCTSTR message )
{
	statusText.SetWindowText( message );
}

void ModelManagerDlg::onOpenSource()
{
	const Record* record = selectedRecord();
	if( record ) openPage( m_hWnd, record->sourcePageUrl );
}
void ModelManagerDlg::onOpenLicense()
{
	const Record* record = selectedRecord();
	if( record ) openPage( m_hWnd, record->licenseUrl );
}

void ModelManagerDlg::startVerification( const Record& record, const std::wstring& path )
{
	task = Task::VerifyCatalogue;
	taskModelId = record.id;
	verificationPath = path;
	verificationResult = E_PENDING;
	verifiedBytes = 0;
	verification = Verification::InvalidCatalogueEntry;
	cancellationFlag.store( false, std::memory_order_release );
	busy = true;
	closeWhenDone = false;
	progressBar.SetMarquee( TRUE, 30 );
	progressText.SetWindowText( L"Verifying full SHA-256 and model format..." );
	setStatus( L"The file is not selected for loading until verification succeeds." );
	updateControls();
	const HRESULT hr = work.post();
	if( FAILED( hr ) )
	{
		busy = false; task = Task::None;
		progressBar.SetMarquee( FALSE, 0 );
		reportError( m_hWnd, L"Unable to start model verification.", L"Model Manager", hr );
		updateControls();
	}
}

void ModelManagerDlg::onUpdate()
{
	const Record* record = selectedRecord();
	if( !record || busy ) return;
	CString source;
	const wchar_t* filter = record->format == WhisperDesktop::ModelCatalogue::FileFormat::ClassicGgml
		? L"Whisper GGML models (*.bin)\0*.bin\0All files (*.*)\0*.*\0\0"
		: L"Whisper GGUF models (*.gguf)\0*.gguf\0All files (*.*)\0*.*\0\0";
	if( !getOpenFileName(m_hWnd, L"Select the current catalogue revision", filter, source) ) return;
	CString name, prompt;
	makeUtf16(name, record->displayName);
	prompt.Format(L"Stage the selected file as the current revision of %s?\n\nThe existing managed revision will not be overwritten or removed. The new copy is published only after its size, format and full SHA-256 match.", name.GetString());
	if( ::MessageBoxW(m_hWnd, prompt, L"Update managed model", MB_OKCANCEL | MB_ICONINFORMATION) != IDOK ) return;
	task = Task::Update;
	taskModelId = record->id;
	updateSourcePath.assign(source.GetString());
	updateResult = {};
	cancellationFlag.store(false, std::memory_order_release);
	lastProgressPercent.store(-1, std::memory_order_relaxed);
	lastProgressTick.store(0, std::memory_order_relaxed);
	busy = true;
	closeWhenDone = false;
	progressBar.SetPos(0);
	progressBar.SetMarquee(FALSE, 0);
	progressText.SetWindowText(L"Staging and verifying the new catalogue revision...");
	setStatus(L"Copying to a temporary file. The previous working revision remains untouched until verification and publication complete.");
	updateControls();
	const HRESULT hr = work.post();
	if( FAILED(hr) )
	{
		busy = false; task = Task::None;
		setStatus(L"Unable to start the update worker.");
		reportError(m_hWnd, L"Unable to start model update.", L"Model Manager", hr);
		updateControls();
	}
}

void ModelManagerDlg::onCancelOperation()
{
	if( !busy || (task != Task::Import && task != Task::Update &&
		task != Task::VerifyCatalogue && task != Task::VerifyLocal) )
		return;
	cancellationFlag.store(true, std::memory_order_release);
	cancelOperationButton.EnableWindow(FALSE);
	if( task == Task::VerifyCatalogue || task == Task::VerifyLocal )
		setStatus(L"Cancellation requested. SHA-256 verification will stop after the current chunk.");
	else
		setStatus(L"Cancellation requested. The staged copy will be removed; the previous managed revision remains unchanged.");
}

void ModelManagerDlg::onUse(){if(const LocalModelEntry*l=selectedLocalModel()){startLocalVerification(*l);return;}const Record*r=selectedRecord();if(!r)return;std::wstring p;bool ex=false,reg=false;if(!managedPathFor(*r,p)||!inspectFile(p,ex,reg)||!ex||!reg){setStatus(L"No regular managed model file is available to verify.");refreshInventory();return;}startVerification(*r,p);}
void ModelManagerDlg::onRemove()
{
	const LocalModelEntry* local = selectedLocalModel();
	const Record* record = selectedRecord();
	if( !local && !record ) return;
	std::wstring path;
	if( local ) path = local->path;
	else if( !managedPathFor(*record, path) ) return;
	bool exists = false, regular = false;
	if( !inspectFile(path, exists, regular) || !exists || !regular )
	{
		setStatus(L"Only a regular file in the managed Models folder can be removed.");
		refreshInventory();
		return;
	}
	if( isActiveModelPath(path) || (appState.model.p != nullptr && appState.source.path.IsEmpty()) )
	{
		::MessageBoxW(m_hWnd, L"This is the active or selected model. Choose another model first; it cannot be removed.",
			L"Model is in use", MB_OK | MB_ICONWARNING);
		return;
	}
	const wchar_t* prompt = local && local->managedRevision
		? L"Remove this previous managed revision? The active model and all other revisions will remain untouched."
		: (local ? L"Remove this imported copy? The original selected file will not be changed."
			: L"Remove only this managed catalogue copy? Other revisions and manual model paths are not touched.");
	if( ::MessageBoxW(m_hWnd, prompt, L"Remove managed model", MB_OKCANCEL | MB_ICONWARNING) != IDOK ) return;
	std::wstring directory, activePath(appState.source.path.GetString());
	HRESULT hr = WhisperDesktop::WindowsModelStore::modelDirectory(directory);
	if( SUCCEEDED(hr) )
		hr = WhisperDesktop::WindowsModelStore::removeManagedFile(path, directory, activePath,
			local ? std::string_view(local->digest) : std::string_view(record->sha256));
	if( FAILED(hr) )
	{
		reportError(m_hWnd, L"Unable to remove the exact managed model file. It may be active, replaced, or protected by another open handle.",
			L"Model Manager", hr);
		return;
	}
	setStatus(L"The selected managed copy was removed. Other revisions and original files are untouched.");
	refreshInventory();
}

void ModelManagerDlg::onImport(){CString p;LPCTSTR f=L"Whisper model files (*.bin;*.gguf)\0*.bin;*.gguf\0All files (*.*)\0*.*\0\0";if(!getOpenFileName(m_hWnd,L"Import a local Whisper model",f,p))return;importSourcePath.assign(p.GetString());importResult={};task=Task::Import;cancellationFlag.store(false,std::memory_order_release);lastProgressPercent.store(-1,std::memory_order_relaxed);lastProgressTick.store(0,std::memory_order_relaxed);busy=true;closeWhenDone=false;progressBar.SetPos(0);progressBar.SetMarquee(FALSE,0);progressText.SetWindowText(L"Copying and hashing local model...");setStatus(L"Importing a copy into the managed Models folder. Original file will remain unchanged.");updateControls();HRESULT hr=work.post();if(FAILED(hr)){busy=false;task=Task::None;setStatus(L"Unable to start the import worker.");reportError(m_hWnd,L"Unable to start local model import.",L"Model Manager",hr);updateControls();}}
void ModelManagerDlg::startLocalVerification(const LocalModelEntry&l){task=Task::VerifyLocal;verificationPath=l.path;localVerificationDigest=l.digest;localVerificationActualDigest.clear();localVerificationFormat=l.format;localVerificationResult=E_PENDING;cancellationFlag.store(false,std::memory_order_release);busy=true;closeWhenDone=false;progressBar.SetMarquee(TRUE,30);progressText.SetWindowText(L"Rechecking model header and SHA-256...");setStatus(L"Checking local-file integrity. Publisher identity and engine compatibility are not verified.");updateControls();HRESULT hr=work.post();if(FAILED(hr)){busy=false;task=Task::None;progressBar.SetMarquee(FALSE,0);reportError(m_hWnd,L"Unable to start local model verification.",L"Model Manager",hr);updateControls();}}

LRESULT ModelManagerDlg::OnSelectionChanged( UINT, INT, HWND, BOOL& )
{
	updateDetails(); updateControls(); return 0;
}
LRESULT ModelManagerDlg::OnProgress( UINT, WPARAM wParam, LPARAM lParam, BOOL& )
{
	if( !busy || (task != Task::Import && task != Task::Update) ) return 0;
	const std::uint64_t copied = static_cast<std::uint64_t>( wParam );
	const std::uint64_t total = static_cast<std::uint64_t>( lParam );
	if( total )
	{
		const unsigned int percent = static_cast<unsigned int>(
			( std::min )( std::uint64_t( 100 ), copied * 100 / total ) );
		progressBar.SetMarquee( FALSE, 0 );
		progressBar.SetRange32( 0, 100 );
		progressBar.SetPos( static_cast<int>( percent ) );
		CString doneText = sizeText( copied ), totalText = sizeText( total ), text;
		text.Format( task == Task::Update ? L"Staged %s of %s (%u%%)" : L"Imported %s of %s (%u%%)", doneText.GetString(), totalText.GetString(), percent );
		progressText.SetWindowText( text );
	}
	else
	{
		progressBar.SetMarquee( TRUE, 30 );
		CString doneText = sizeText( copied ), text;
		text.Format( task == Task::Update ? L"Staged %s (total size unavailable)" : L"Imported %s (total size unavailable)", doneText.GetString() );
		progressText.SetWindowText( text );
	}
	return 0;
}

LRESULT ModelManagerDlg::OnWorkerComplete( UINT, WPARAM, LPARAM, BOOL& )
{
	work.wait();
	const Task completedTask = task;
	busy = false;
	task = Task::None;
	progressBar.SetMarquee( FALSE, 0 );
	if( closeWhenDone )
	{
		EndDialog( IDCANCEL );
		return 0;
	}
	if( completedTask == Task::Import )
	{
		if( importResult.status == ImportStatus::Imported ||
			importResult.status == ImportStatus::AlreadyImported )
		{
			setStatus( importResult.status == ImportStatus::Imported
				? L"Local copy imported. Its digest will be rechecked before use; publisher identity is not authenticated."
				: L"This exact model copy is already in the managed folder." );
			progressText.SetWindowText( L"Import complete." );
		}
		else if( importResult.status == ImportStatus::Cancelled )
		{
			setStatus( L"Import cancelled. Temporary copy removed; original file untouched." );
			progressText.SetWindowText( L"Import cancelled." );
		}
		else
		{
			CString message = L"Local model import failed.\n";
			message += formatErrorMessage( importResult.error );
			setStatus( message );
			progressText.SetWindowText( L"Import failed." );
		}
	}
	else if( completedTask == Task::Update )
	{
		if( updateResult.status == WhisperDesktop::WindowsModelStore::InstallStatus::Installed ||
			updateResult.status == WhisperDesktop::WindowsModelStore::InstallStatus::AlreadyInstalled )
		{
			setStatus(updateResult.status == WhisperDesktop::WindowsModelStore::InstallStatus::Installed
				? L"Current catalogue revision installed and verified. Previous managed revisions were retained for rollback. Select Verify and Use to load it."
				: L"The current catalogue revision is already installed and verified. Previous revisions remain available.");
			progressText.SetWindowText(L"Update complete.");
		}
		else if( updateResult.status == WhisperDesktop::WindowsModelStore::InstallStatus::Cancelled )
		{
			setStatus(L"Update cancelled. The staged file was removed; the previous managed revision is unchanged.");
			progressText.SetWindowText(L"Update cancelled.");
		}
		else
		{
			CString message = L"Model update failed. The previous managed revision was not changed.\n";
			message += formatErrorMessage(updateResult.error);
			setStatus(message);
			progressText.SetWindowText(L"Update failed.");
		}
	}
	else if( completedTask == Task::VerifyCatalogue )
	{
		if( verificationResult == HRESULT_FROM_WIN32( ERROR_CANCELLED ) )
		{
			setStatus( L"Catalogue verification cancelled. No model was selected." );
			progressText.SetWindowText( L"Verification cancelled." );
		}
		else if( SUCCEEDED( verificationResult ) && verification == Verification::Verified )
		{
			chosenPath = verificationPath.c_str();
			if( const Record* record = WhisperDesktop::ModelCatalogue::findById(taskModelId) ) chosenDigest = record->sha256;
			setStatus( L"Catalogue checksum and format verified. Continue in model chooser." );
			EndDialog( IDOK );
			return 0;
		}
		CString message = L"Catalogue model verification failed: ";
		message += verificationText( verification );
		if( FAILED( verificationResult ) )
		{
			message += L"\n";
			message += formatErrorMessage( verificationResult );
		}
		setStatus( message );
		progressText.SetWindowText( L"Verification failed." );
	}
	else if( completedTask == Task::VerifyLocal )
	{
		if( localVerificationResult == HRESULT_FROM_WIN32( ERROR_CANCELLED ) )
		{
			setStatus( L"Local model verification cancelled. No model was selected." );
			progressText.SetWindowText( L"Verification cancelled." );
		}
		else if( SUCCEEDED( localVerificationResult ) )
		{
			chosenPath = verificationPath.c_str();
			chosenDigest = localVerificationActualDigest;
			setStatus( L"Local file integrity verified. Publisher identity and engine compatibility are not verified." );
			EndDialog( IDOK );
			return 0;
		}
		CString message = L"Local model integrity check failed.\n";
		message += formatErrorMessage( localVerificationResult );
		setStatus( message );
		progressText.SetWindowText( L"Verification failed." );
	}
	refreshInventory();
	updateControls();
	return 0;
}

LRESULT ModelManagerDlg::OnCancel( UINT, INT, HWND, BOOL& )
{
	if( busy )
	{
		closeWhenDone = true;
		cancellationFlag.store( true, std::memory_order_release );
		setStatus( L"Closing after the operation has stopped and its worker has returned..." );
		updateControls();
		return 0;
	}
	EndDialog( IDCANCEL ); return 0;
}
LRESULT ModelManagerDlg::OnClose( UINT, WPARAM, LPARAM, BOOL& )
{
	if( busy )
	{
		closeWhenDone = true;
		cancellationFlag.store( true, std::memory_order_release );
		setStatus( L"Closing after the operation has stopped and its worker has returned..." );
		updateControls();
		return 0;
	}
	EndDialog( IDCANCEL ); return 0;
}

void __stdcall ModelManagerDlg::poolCallback() noexcept
{
	try
	{
		const WhisperDesktop::CancellationToken cancellation( cancellationFlag );
		if( task == Task::Import )
			importResult = WhisperDesktop::WindowsModelImporter::importFile(
				importSourcePath, cancellation, &ModelManagerDlg::progressCallback, this );
		else if( task == Task::Update )
		{
			const Record* record = WhisperDesktop::ModelCatalogue::findById(taskModelId);
			updateResult = record
				? WhisperDesktop::WindowsModelStore::installCatalogueRevisionFromFile(
					*record, updateSourcePath, cancellation, &ModelManagerDlg::progressCallback, this )
				: WhisperDesktop::WindowsModelStore::InstallResult{};
		}
		else if( task == Task::VerifyCatalogue )
		{
			const Record* record = WhisperDesktop::ModelCatalogue::findById( taskModelId );
			verificationResult = record
				? WhisperDesktop::WindowsModelStore::verifyFile(
					*record, verificationPath, verifiedBytes, verification, &cancellationFlag )
				: E_INVALIDARG;
		}
		else if( task == Task::VerifyLocal )
			localVerificationResult = WhisperDesktop::WindowsModelImporter::verifyFile(
				verificationPath, localVerificationDigest, localVerificationFormat, verifiedBytes, &localVerificationActualDigest, &cancellationFlag );
		else
			verificationResult = E_UNEXPECTED;
	}
	catch( ... )
	{
		verificationResult = E_UNEXPECTED;
		localVerificationResult = E_UNEXPECTED;
		updateResult.status = WhisperDesktop::WindowsModelStore::InstallStatus::Failed;
		updateResult.error = E_UNEXPECTED;
		importResult.status = ImportStatus::Failed;
		importResult.error = E_UNEXPECTED;
	}
	if( !PostMessage( WM_MODEL_COMPLETE, 0, 0 ) )
		OutputDebugStringW( L"WhisperDesktop Model Manager: unable to post worker completion.\n" );
}

bool ModelManagerDlg::progressCallback( std::uint64_t received, std::uint64_t expected,
	bool expectedKnown, void* context ) noexcept
{
	ModelManagerDlg& dlg = *static_cast<ModelManagerDlg*>( context );
	if( dlg.cancellationFlag.load( std::memory_order_acquire ) ) return false;
	bool post = false;
	if( expectedKnown && expected )
	{
		const int percent = static_cast<int>( ( std::min )( std::uint64_t( 100 ), received * 100 / expected ) );
		post = dlg.lastProgressPercent.exchange( percent, std::memory_order_relaxed ) != percent;
	}
	else
	{
		const ULONGLONG now = GetTickCount64();
		ULONGLONG last = dlg.lastProgressTick.load( std::memory_order_relaxed );
		if( now >= last + 250 && dlg.lastProgressTick.compare_exchange_strong( last, now, std::memory_order_relaxed ) )
			post = true;
	}
	if( !post ) return !dlg.cancellationFlag.load( std::memory_order_acquire );
	if( !dlg.PostMessage( WM_MODEL_PROGRESS, static_cast<WPARAM>( received ),
		expectedKnown ? static_cast<LPARAM>( expected ) : 0 ) ) return false;
	return !dlg.cancellationFlag.load( std::memory_order_acquire );
}
