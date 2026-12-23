#include "stdafx.h"
#include "ModelManagerDlg.h"
#include <shellapi.h>
#include <algorithm>
#include <vector>

using WhisperDesktop::ModelCatalogue::Record;
using WhisperDesktop::ModelCatalogue::Verification;
using WhisperDesktop::WindowsModelDownloader::Status;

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

void ModelManagerDlg::refreshInventory()
{
	const int previous = modelList.GetCurSel();
	modelList.ResetContent();
	const auto& records = WhisperDesktop::ModelCatalogue::records;
	for( std::size_t i = 0; i < records.size(); ++i )
	{
		CString name, state = L"Unavailable";
		makeUtf16( name, records[i].displayName );
		std::wstring path;
		if( managedPathFor( records[i], path ) )
		{
			bool exists = false, regular = false;
			if( inspectFile( path, exists, regular ) )
				state = !exists ? L"Not installed" : ( regular ? L"Installed - verify before use" : L"Path conflict" );
		}
		CString label = name + L"  [" + state + L"]";
		const int row = modelList.AddString( label );
		if( row != LB_ERR && row != LB_ERRSPACE ) modelList.SetItemData( row, static_cast<DWORD_PTR>( i ) );
	}
	if( modelList.GetCount() > 0 )
		modelList.SetCurSel( previous >= 0 && previous < modelList.GetCount() ? previous : 0 );
	updateDetails();
	updateControls();
}

void ModelManagerDlg::updateDetails()
{
	const Record* record = selectedRecord();
	if( record == nullptr )
	{
		detailsText.SetWindowText( L"Select a model to inspect its size, source, licence and installation status." );
		return;
	}
	CString name, format, revision, digest, license;
	makeUtf16( name, record->displayName );
	makeUtf16( format, record->formatLabel );
	makeUtf16( revision, record->sourceRevision );
	makeUtf16( digest, record->sha256 );
	makeUtf16( license, record->licenseId );
	const CString minSize = sizeText( record->minimumBytes ), maxSize = sizeText( record->maximumBytes );
	CString details;
	details.Format( L"%s\nFormat: %s\nApproximate size: %s - %s\nPinned source revision: %s\nSHA-256: %s\nLicence: %s\n\nOnly the exact managed copy can be removed.",
		name.GetString(), format.GetString(), minSize.GetString(), maxSize.GetString(),
		revision.GetString(), digest.GetString(), license.GetString() );
	detailsText.SetWindowText( details );
}

void ModelManagerDlg::updateControls()
{
	const Record* record = selectedRecord();
	bool valid = false, exists = false, regular = false;
	std::wstring path;
	if( record && managedPathFor( *record, path ) ) valid = inspectFile( path, exists, regular );
	const bool canSelect = record != nullptr;
	const bool canUse = !busy && valid && exists && regular;
	modelList.EnableWindow( !busy );
	sourceButton.EnableWindow( canSelect && !busy );
	licenseButton.EnableWindow( canSelect && !busy );
	downloadButton.EnableWindow( !busy && valid && !exists );
	useButton.EnableWindow( canUse );
	removeButton.EnableWindow( canUse && !isActiveModelPath( path ) );
	const bool downloading = busy && task == Task::Download;
	cancelDownloadButton.ShowWindow( downloading ? SW_SHOW : SW_HIDE );
	cancelDownloadButton.EnableWindow( downloading && !cancellationFlag.load( std::memory_order_acquire ) );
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
	task = Task::Verify;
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
	if( busy && task == Task::Download )
	{
		cancellationFlag.store( true, std::memory_order_release );
		cancelDownloadButton.EnableWindow( FALSE );
		setStatus( L"Cancellation requested. The temporary file is cleaned up before completion." );
	}
}
void ModelManagerDlg::onUse()
{
	const Record* record = selectedRecord();
	if( !record ) return;
	std::wstring path;
	bool exists = false, regular = false;
	if( !managedPathFor( *record, path ) || !inspectFile( path, exists, regular ) || !exists || !regular )
	{
		setStatus( L"No regular managed model file is available to verify." );
		refreshInventory();
		return;
	}
	startVerification( *record, path );
}

void ModelManagerDlg::onRemove()
{
	const Record* record = selectedRecord();
	if( !record ) return;
	std::wstring path;
	bool exists = false, regular = false;
	if( !managedPathFor( *record, path ) || !inspectFile( path, exists, regular ) || !exists || !regular )
	{
		setStatus( L"Only a regular catalogue-managed file can be removed." );
		refreshInventory();
		return;
	}
	if( isActiveModelPath( path ) )
	{
		::MessageBoxW( m_hWnd, L"This is the active or selected model. Choose another model first; it cannot be removed.",
			L"Model is in use", MB_OK | MB_ICONWARNING );
		return;
	}
	CString name, prompt;
	makeUtf16( name, record->displayName );
	prompt.Format( L"Remove only the managed copy of %s?\n\nManual model paths and files outside the WhisperDesktop Models folder are not touched.",
		name.GetString() );
	if( ::MessageBoxW( m_hWnd, prompt, L"Remove managed model", MB_OKCANCEL | MB_ICONWARNING ) != IDOK ) return;
	if( !DeleteFileW( path.c_str() ) )
	{
		reportError( m_hWnd, L"Unable to remove the managed model file.", L"Model Manager",
			HRESULT_FROM_WIN32( GetLastError() ) );
		return;
	}
	setStatus( L"The managed model file was removed." );
	refreshInventory();
}

LRESULT ModelManagerDlg::OnSelectionChanged( UINT, INT, HWND, BOOL& )
{
	updateDetails(); updateControls(); return 0;
}
LRESULT ModelManagerDlg::OnProgress( UINT, WPARAM wParam, LPARAM lParam, BOOL& )
{
	if( !busy || task != Task::Download ) return 0;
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
		text.Format( L"Downloaded %s of %s (%u%%)", d.GetString(), t.GetString(), percent );
		progressText.SetWindowText( text );
	}
	else
	{
		progressBar.SetMarquee( TRUE, 30 );
		CString d = sizeText( done ), text;
		text.Format( L"Downloaded %s (total size unavailable)", d.GetString() );
		progressText.SetWindowText( text );
	}
	return 0;
}

LRESULT ModelManagerDlg::OnWorkerComplete( UINT, WPARAM, LPARAM, BOOL& )
{
	work.wait();
	const Task finished = task;
	busy = false; task = Task::None;
	progressBar.SetMarquee( FALSE, 0 );
	if( closeWhenDone ) { EndDialog( IDCANCEL ); return 0; }
	if( finished == Task::Download )
	{
		if( downloadResult.status == Status::Installed || downloadResult.status == Status::AlreadyInstalled )
		{
			setStatus( L"Download passed full checksum and format verification. Select Verify and Use to choose it." );
			progressText.SetWindowText( L"Model installed." );
		}
		else if( downloadResult.status == Status::Cancelled )
		{
			setStatus( L"Download cancelled. Any partial file has been removed." );
			progressText.SetWindowText( L"Cancelled." );
		}
		else
		{
			CString message = L"Model download or verification failed.\n";
			message += formatErrorMessage( downloadResult.error );
			setStatus( message ); progressText.SetWindowText( L"Download failed." );
		}
	}
	else if( finished == Task::Verify )
	{
		if( SUCCEEDED( verificationResult ) && verification == Verification::Verified )
		{
			chosenPath = verificationPath.c_str();
			setStatus( L"Verified. Continue in the model chooser to load using the selected Whisper implementation." );
			EndDialog( IDOK );
			return 0;
		}
		CString message = L"Model verification failed: ";
		message += verificationText( verification );
		if( FAILED( verificationResult ) ) { message += L"\n"; message += formatErrorMessage( verificationResult ); }
		setStatus( message ); progressText.SetWindowText( L"Verification failed." );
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
		if( task == Task::Download )
			downloadResult = WhisperDesktop::WindowsModelDownloader::downloadAndInstall(
				taskModelId, WhisperDesktop::CancellationToken( cancellationFlag ),
				&ModelManagerDlg::progressCallback, this );
		else if( task == Task::Verify )
		{
			const Record* record = WhisperDesktop::ModelCatalogue::findById( taskModelId );
			verificationResult = record ? WhisperDesktop::WindowsModelDownloader::verifyFile(
				*record, verificationPath, verifiedBytes, verification ) : E_INVALIDARG;
		}
		else verificationResult = E_UNEXPECTED;
	}
	catch( ... )
	{
		verificationResult = E_UNEXPECTED;
		downloadResult.status = Status::Failed;
		downloadResult.error = E_UNEXPECTED;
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
