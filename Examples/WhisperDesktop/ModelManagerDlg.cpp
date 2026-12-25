#include "stdafx.h"
#include "ModelManagerDlg.h"
#include <shellapi.h>
#include <algorithm>
#include <vector>

using WhisperDesktop::ModelCatalogue::Record;
using WhisperDesktop::ModelCatalogue::Verification;
using WhisperDesktop::WindowsModelDownloader::Status;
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
		if( !WhisperDesktop::WindowsModelDownloader::toWideUtf8( url, wide ) )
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

bool ModelManagerDlg::show( HWND owner, CString& selectedPath )
{
	const INT_PTR result = DoModal( owner );
	if( result != IDOK || chosenPath.IsEmpty() ) return false;
	selectedPath = chosenPath;
	return true;
}

LRESULT ModelManagerDlg::OnInitDialog( UINT, WPARAM, LPARAM, BOOL& )
{
	DoDataExchange( false );
	progressBar.SetRange32( 0, 100 );
	progressBar.SetPos( 0 );
	progressBar.SetMarquee( FALSE, 0 );
	cancelDownloadButton.ShowWindow( SW_HIDE );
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
	if( FAILED( WhisperDesktop::WindowsModelDownloader::modelDirectory( directory ) ) ) return false;
	const std::string leaf = WhisperDesktop::ModelCatalogue::managedFileName( record );
	std::wstring wideLeaf;
	if( leaf.empty() || !WhisperDesktop::WindowsModelDownloader::toWideUtf8( leaf, wideLeaf ) ) return false;
	if( !directory.empty() && directory.back() != L'\\' ) directory.push_back( L'\\' );
	path = directory + wideLeaf;
	return true;
}

bool ModelManagerDlg::isActiveModelPath( const std::wstring& path ) const
{
	if( appState.source.path.IsEmpty() ) return appState.model.p != nullptr;
	return samePath( path, std::wstring( appState.source.path.GetString() ) );
}

void ModelManagerDlg::refreshInventory(){
 DWORD_PTR prev=static_cast<DWORD_PTR>(-1);int oldRow=modelList.GetCurSel();if(oldRow!=LB_ERR)prev=modelList.GetItemData(oldRow);modelList.ResetContent();localModels.clear();const auto& records=WhisperDesktop::ModelCatalogue::records;
 for(std::size_t i=0;i<records.size();++i){CString name,state=L"Unavailable";makeUtf16(name,records[i].displayName);std::wstring path;if(managedPathFor(records[i],path)){bool ex=false,reg=false;if(inspectFile(path,ex,reg))state=!ex?L"Not installed":(reg?L"Installed - verify before use":L"Path conflict");}int row=modelList.AddString(name+L"  ["+state+L"]");if(row!=LB_ERR&&row!=LB_ERRSPACE)modelList.SetItemData(row,static_cast<DWORD_PTR>(i));}
 std::wstring dir;if(SUCCEEDED(WhisperDesktop::WindowsModelDownloader::modelDirectory(dir))){std::wstring pattern=dir;if(!pattern.empty()&&pattern.back()!=L'\\')pattern.push_back(L'\\');pattern+=L"local-*.*";WIN32_FIND_DATAW data{};HANDLE find=FindFirstFileW(pattern.c_str(),&data);if(find!=INVALID_HANDLE_VALUE){do{if(data.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))continue;std::wstring leaf(data.cFileName);std::string utf8,digest;if(FAILED(WhisperDesktop::WindowsFileHash::toUtf8(leaf,utf8)))continue;WhisperDesktop::ModelCatalogue::FileFormat format{};if(!WhisperDesktop::LocalModelImportPolicy::parseManagedFileName(utf8,digest,format))continue;LocalModelEntry e;e.path=dir;if(!e.path.empty()&&e.path.back()!=L'\\')e.path.push_back(L'\\');e.path+=leaf;e.displayName=format==WhisperDesktop::ModelCatalogue::FileFormat::Gguf?L"Imported local GGUF model":L"Imported local GGML model";e.digest=digest;e.format=format;localModels.push_back(std::move(e));}while(FindNextFileW(find,&data));FindClose(find);}}
 for(std::size_t i=0;i<localModels.size();++i){CString d,s,label;makeUtf16(d,localModels[i].digest.substr(0,12).c_str());s.Format(L"  [%s]",d.GetString());label=localModels[i].displayName.c_str();label+=s;int row=modelList.AddString(label);if(row!=LB_ERR&&row!=LB_ERRSPACE)modelList.SetItemData(row,static_cast<DWORD_PTR>(records.size()+i));}
 if(modelList.GetCount()>0){int selected=LB_ERR;for(int r=0;r<modelList.GetCount();++r)if(modelList.GetItemData(r)==prev){selected=r;break;}modelList.SetCurSel(selected==LB_ERR?0:selected);}updateDetails();updateControls();
}

void ModelManagerDlg::updateDetails(){
 const Record* r=selectedRecord();const LocalModelEntry* l=selectedLocalModel();if(l){CString d,t;makeUtf16(d,l->digest.c_str());const wchar_t* f=l->format==WhisperDesktop::ModelCatalogue::FileFormat::Gguf?L"GGUF":L"GGML";t.Format(L"%s\nFormat: %s\nSHA-256: %s\n\nImported local copy. Digest is rechecked before use. This does not authenticate the publisher, validate the complete model, or guarantee engine compatibility. Original source file is untouched.",l->displayName.c_str(),f,d.GetString());detailsText.SetWindowText(t);return;}
 if(!r){detailsText.SetWindowText(L"Select a model to inspect its size, source, licence and installation status.");return;}CString n,f,v,d,lic;makeUtf16(n,r->displayName);makeUtf16(f,r->formatLabel);makeUtf16(v,r->sourceRevision);makeUtf16(d,r->sha256);makeUtf16(lic,r->licenseId);CString lo=sizeText(r->minimumBytes),hi=sizeText(r->maximumBytes),t;t.Format(L"%s\nFormat: %s\nApproximate size: %s - %s\nPinned source revision: %s\nSHA-256: %s\nLicence: %s\n\nOnly the exact managed copy can be removed.",n.GetString(),f.GetString(),lo.GetString(),hi.GetString(),v.GetString(),d.GetString(),lic.GetString());detailsText.SetWindowText(t);
}
void ModelManagerDlg::updateControls(){
 const Record* r=selectedRecord();const LocalModelEntry* l=selectedLocalModel();bool valid=false,exists=false,regular=false;std::wstring path;if(r&&managedPathFor(*r,path))valid=inspectFile(path,exists,regular);else if(l){path=l->path;valid=inspectFile(path,exists,regular);}bool canUse=!busy&&valid&&exists&&regular;
 modelList.EnableWindow(!busy);sourceButton.EnableWindow(r&&!busy);licenseButton.EnableWindow(r&&!busy);downloadButton.EnableWindow(!busy&&r&&valid&&!exists);importButton.EnableWindow(!busy);useButton.EnableWindow(canUse);removeButton.EnableWindow(canUse&&!isActiveModelPath(path));
 bool cancel=busy&&(task==Task::Download||task==Task::Import);cancelDownloadButton.ShowWindow(cancel?SW_SHOW:SW_HIDE);cancelDownloadButton.EnableWindow(cancel&&!cancellationFlag.load(std::memory_order_acquire));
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

void ModelManagerDlg::startDownload( const Record& record )
{
	std::wstring path;
	if( !managedPathFor( record, path ) )
	{
		setStatus( L"Unable to access the managed model folder." );
		return;
	}
	bool exists = false, regular = false;
	if( !inspectFile( path, exists, regular ) || exists )
	{
		setStatus( L"A file or path already exists for this catalogue entry. Inspect or remove the managed file first." );
		refreshInventory();
		return;
	}
	CString name;
	makeUtf16( name, record.displayName );
	const CString minSize = sizeText( record.minimumBytes ), maxSize = sizeText( record.maximumBytes );
	CString prompt;
	prompt.Format( L"Download %s from its pinned HTTPS source?\n\nExpected size: %s - %s.\nThe file is SHA-256 verified before installation.",
		name.GetString(), minSize.GetString(), maxSize.GetString() );
	if( ::MessageBoxW( m_hWnd, prompt, L"Download Whisper model", MB_OKCANCEL | MB_ICONINFORMATION ) != IDOK ) return;

	task = Task::Download;
	taskModelId = record.id;
	verificationPath.clear();
	downloadResult = {};
	cancellationFlag.store( false, std::memory_order_release );
	lastProgressPercent.store( -1, std::memory_order_relaxed );
	lastProgressTick.store( 0, std::memory_order_relaxed );
	busy = true;
	closeWhenDone = false;
	progressBar.SetPos( 0 );
	progressBar.SetMarquee( FALSE, 0 );
	progressText.SetWindowText( L"Preparing secure download..." );
	setStatus( L"Downloading after explicit confirmation. The partial file is cleaned up if cancelled." );
	updateControls();
	const HRESULT hr = work.post();
	if( FAILED( hr ) )
	{
		busy = false; task = Task::None;
		setStatus( L"Unable to start the download worker." );
		reportError( m_hWnd, L"Unable to start model download.", L"Model Manager", hr );
		updateControls();
	}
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

void ModelManagerDlg::onDownload()
{
	const Record* record = selectedRecord();
	if( record ) startDownload( *record );
}
void ModelManagerDlg::onCancelDownload()
{
	if( busy && ( task == Task::Download || task == Task::Import ) )
	{
		cancellationFlag.store( true, std::memory_order_release );
		cancelDownloadButton.EnableWindow( FALSE );
		setStatus( L"Cancellation requested. The temporary file is cleaned up before completion." );
	}
}
void ModelManagerDlg::onUse(){if(const LocalModelEntry*l=selectedLocalModel()){startLocalVerification(*l);return;}const Record*r=selectedRecord();if(!r)return;std::wstring p;bool ex=false,reg=false;if(!managedPathFor(*r,p)||!inspectFile(p,ex,reg)||!ex||!reg){setStatus(L"No regular managed model file is available to verify.");refreshInventory();return;}startVerification(*r,p);}
void ModelManagerDlg::onRemove(){
 if(const LocalModelEntry*l=selectedLocalModel()){bool ex=false,reg=false;if(!inspectFile(l->path,ex,reg)||!ex||!reg){setStatus(L"Only a regular imported copy inside the managed Models folder can be removed.");refreshInventory();return;}if(isActiveModelPath(l->path)){::MessageBoxW(m_hWnd,L"This is the active or selected model. Choose another model first; it cannot be removed.",L"Model is in use",MB_OK|MB_ICONWARNING);return;}if(::MessageBoxW(m_hWnd,L"Remove this imported copy? The original selected file will not be changed.",L"Remove imported model",MB_OKCANCEL|MB_ICONWARNING)!=IDOK)return;if(!DeleteFileW(l->path.c_str())){reportError(m_hWnd,L"Unable to remove the imported model copy.",L"Model Manager",HRESULT_FROM_WIN32(GetLastError()));return;}setStatus(L"Managed imported copy removed. Original source file untouched.");refreshInventory();return;}
 const Record*r=selectedRecord();if(!r)return;std::wstring p;bool ex=false,reg=false;if(!managedPathFor(*r,p)||!inspectFile(p,ex,reg)||!ex||!reg){setStatus(L"Only a regular catalogue-managed file can be removed.");refreshInventory();return;}if(isActiveModelPath(p)){::MessageBoxW(m_hWnd,L"This is the active or selected model. Choose another model first; it cannot be removed.",L"Model is in use",MB_OK|MB_ICONWARNING);return;}CString n,q;makeUtf16(n,r->displayName);q.Format(L"Remove only the managed copy of %s? Manual model paths are not touched.",n.GetString());if(::MessageBoxW(m_hWnd,q,L"Remove managed model",MB_OKCANCEL|MB_ICONWARNING)!=IDOK)return;if(!DeleteFileW(p.c_str())){reportError(m_hWnd,L"Unable to remove the managed model file.",L"Model Manager",HRESULT_FROM_WIN32(GetLastError()));return;}setStatus(L"The managed model file was removed.");refreshInventory();
}
void ModelManagerDlg::onImport(){CString p;LPCTSTR f=L"Whisper model files (*.bin;*.gguf)\0*.bin;*.gguf\0All files (*.*)\0*.*\0\0";if(!getOpenFileName(m_hWnd,L"Import a local Whisper model",f,p))return;importSourcePath.assign(p.GetString());importResult={};task=Task::Import;cancellationFlag.store(false,std::memory_order_release);lastProgressPercent.store(-1,std::memory_order_relaxed);lastProgressTick.store(0,std::memory_order_relaxed);busy=true;closeWhenDone=false;progressBar.SetPos(0);progressBar.SetMarquee(FALSE,0);progressText.SetWindowText(L"Copying and hashing local model...");setStatus(L"Importing a copy into the managed Models folder. Original file will remain unchanged.");updateControls();HRESULT hr=work.post();if(FAILED(hr)){busy=false;task=Task::None;setStatus(L"Unable to start the import worker.");reportError(m_hWnd,L"Unable to start local model import.",L"Model Manager",hr);updateControls();}}
void ModelManagerDlg::startLocalVerification(const LocalModelEntry&l){task=Task::VerifyLocal;verificationPath=l.path;localVerificationDigest=l.digest;localVerificationFormat=l.format;localVerificationResult=E_PENDING;cancellationFlag.store(false,std::memory_order_release);busy=true;closeWhenDone=false;progressBar.SetMarquee(TRUE,30);progressText.SetWindowText(L"Rechecking model header and SHA-256...");setStatus(L"Checking local-file integrity. Publisher identity and engine compatibility are not verified.");updateControls();HRESULT hr=work.post();if(FAILED(hr)){busy=false;task=Task::None;progressBar.SetMarquee(FALSE,0);reportError(m_hWnd,L"Unable to start local model verification.",L"Model Manager",hr);updateControls();}}

LRESULT ModelManagerDlg::OnSelectionChanged( UINT, INT, HWND, BOOL& )
{
	updateDetails(); updateControls(); return 0;
}
LRESULT ModelManagerDlg::OnProgress( UINT, WPARAM wParam, LPARAM lParam, BOOL& )
{
	if( !busy || ( task != Task::Download && task != Task::Import ) ) return 0;
	const std::uint64_t done = static_cast<std::uint64_t>( wParam );
	const std::uint64_t total = static_cast<std::uint64_t>( lParam );
	if( total )
	{
		const unsigned int percent = static_cast<unsigned int>(
			( std::min )( std::uint64_t( 100 ), done * 100 / total ) );
		progressBar.SetMarquee( FALSE, 0 );
		progressBar.SetRange32( 0, 100 );
		progressBar.SetPos( static_cast<int>( percent ) );
		CString d = sizeText( done ), t = sizeText( total ), text;
		text.Format( task == Task::Import ? L"Copied %s of %s (%u%%)" : L"Downloaded %s of %s (%u%%)", d.GetString(), t.GetString(), percent );
		progressText.SetWindowText( text );
	}
	else
	{
		progressBar.SetMarquee( TRUE, 30 );
		CString d = sizeText( done ), text;
		text.Format( task == Task::Import ? L"Copied %s (total size unavailable)" : L"Downloaded %s (total size unavailable)", d.GetString() );
		progressText.SetWindowText( text );
	}
	return 0;
}

LRESULT ModelManagerDlg::OnWorkerComplete(UINT,WPARAM,LPARAM,BOOL&){work.wait();Task done=task;busy=false;task=Task::None;progressBar.SetMarquee(FALSE,0);if(closeWhenDone){EndDialog(IDCANCEL);return 0;}
 if(done==Task::Download){if(downloadResult.status==Status::Installed||downloadResult.status==Status::AlreadyInstalled){setStatus(L"Download passed full checksum and format verification. Select Verify and Use to choose it.");progressText.SetWindowText(L"Model installed.");}else if(downloadResult.status==Status::Cancelled){setStatus(L"Download cancelled. Partial file removed.");progressText.SetWindowText(L"Cancelled.");}else{CString m=L"Model download or verification failed.\n";m+=formatErrorMessage(downloadResult.error);setStatus(m);progressText.SetWindowText(L"Download failed.");}}
 else if(done==Task::Import){if(importResult.status==ImportStatus::Imported||importResult.status==ImportStatus::AlreadyImported){setStatus(importResult.status==ImportStatus::Imported?L"Local copy imported. Digest will be rechecked before use; publisher identity is not authenticated.":L"This exact model copy is already in the managed folder.");progressText.SetWindowText(L"Import complete.");}else if(importResult.status==ImportStatus::Cancelled){setStatus(L"Import cancelled. Temporary copy removed; original untouched.");progressText.SetWindowText(L"Import cancelled.");}else{CString m=L"Local model import failed.\n";m+=formatErrorMessage(importResult.error);setStatus(m);progressText.SetWindowText(L"Import failed.");}}
 else if(done==Task::VerifyCatalogue){if(SUCCEEDED(verificationResult)&&verification==Verification::Verified){chosenPath=verificationPath.c_str();setStatus(L"Catalogue checksum and format verified. Continue in model chooser.");EndDialog(IDOK);return 0;}CString m=L"Catalogue model verification failed: ";m+=verificationText(verification);if(FAILED(verificationResult)){m+=L"\n";m+=formatErrorMessage(verificationResult);}setStatus(m);progressText.SetWindowText(L"Verification failed.");}
 else if(done==Task::VerifyLocal){if(SUCCEEDED(localVerificationResult)){chosenPath=verificationPath.c_str();setStatus(L"Local file integrity verified. Publisher identity and engine compatibility are not verified.");EndDialog(IDOK);return 0;}CString m=L"Local model integrity check failed.\n";m+=formatErrorMessage(localVerificationResult);setStatus(m);progressText.SetWindowText(L"Verification failed.");}
 refreshInventory();updateControls();return 0;}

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

void __stdcall ModelManagerDlg::poolCallback() noexcept{try{if(task==Task::Download)downloadResult=WhisperDesktop::WindowsModelDownloader::downloadAndInstall(taskModelId,WhisperDesktop::CancellationToken(cancellationFlag),&ModelManagerDlg::progressCallback,this);else if(task==Task::Import)importResult=WhisperDesktop::WindowsModelImporter::importFile(importSourcePath,WhisperDesktop::CancellationToken(cancellationFlag),&ModelManagerDlg::progressCallback,this);else if(task==Task::VerifyCatalogue){const Record*r=WhisperDesktop::ModelCatalogue::findById(taskModelId);verificationResult=r?WhisperDesktop::WindowsModelDownloader::verifyFile(*r,verificationPath,verifiedBytes,verification):E_INVALIDARG;}else if(task==Task::VerifyLocal)localVerificationResult=WhisperDesktop::WindowsModelImporter::verifyFile(verificationPath,localVerificationDigest,localVerificationFormat,verifiedBytes);else verificationResult=E_UNEXPECTED;}catch(...){verificationResult=E_UNEXPECTED;localVerificationResult=E_UNEXPECTED;importResult.status=ImportStatus::Failed;importResult.error=E_UNEXPECTED;downloadResult.status=Status::Failed;downloadResult.error=E_UNEXPECTED;}if(!PostMessage(WM_MODEL_COMPLETE,0,0))OutputDebugStringW(L"WhisperDesktop Model Manager: unable to post worker completion.\n");}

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
