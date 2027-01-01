#include "stdafx.h"
#include "miscUtils.h"
#include <algorithm>
#include <atomic>
#include <string>
#include <thread>
#include <vector>

namespace
{
	wchar_t* formatMessage( HRESULT hr )
	{
		wchar_t* err;
		if( FormatMessage( FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM,
			NULL,
			hr,
			MAKELANGID( LANG_NEUTRAL, SUBLANG_DEFAULT ),
			(LPTSTR)&err,
			0,
			NULL ) )
			return err;
		return nullptr;
	}
}

CString formatErrorMessage( HRESULT hr )
{
	CString message;
	const wchar_t* err = formatMessage( hr );
	if( nullptr != err )
	{
		message = err;
		LocalFree( (HLOCAL)err );
		message.TrimRight();
	}
	else
		message.Format( L"Error code %i (0x%08X)", hr, hr );

	return message;
}

void reportFatalError( const char* what, HRESULT hr )
{
	CString message;
	message.Format( L"%S\n%S\n", "Unable to start the application.", what );
	message += formatErrorMessage( hr );
	::MessageBox( nullptr, message, L"Whisper Desktop Startup", MB_OK | MB_ICONERROR );
}

namespace
{
	using Whisper::eModelImplementation;

	struct sImplString
	{
		eModelImplementation val;
		LPCTSTR str;
	};
	// Only the implementations which the library provides. The library refuses the other ones,
	// so they are not offered. A build with BUILD_HYBRID_VERSION needs the Hybrid entry here.
	static const std::array<sImplString, 1> s_implStrings =
	{
		sImplString{ eModelImplementation::GPU, L"GPU" },
	};
}

HRESULT implParse( const CString& s, eModelImplementation& rdi )
{
	for( const auto& is : s_implStrings )
	{
		if( 0 != s.CompareNoCase( is.str ) )
			continue;
		rdi = is.val;;
		return S_OK;
	}
	return E_INVALIDARG;
}

LPCTSTR implString( eModelImplementation i )
{
	for( const auto& is : s_implStrings )
		if( is.val == i )
			return is.str;
	return nullptr;
}

void implPopulateCombobox( CComboBox& cb, Whisper::eModelImplementation impl )
{
	int curSel = 0;
	int idx = 0;
	for( const auto& is : s_implStrings )
	{
		cb.AddString( is.str );
		if( is.val == impl )
			curSel = idx;
		idx++;
	}
	cb.SetCurSel( curSel );
}

Whisper::eModelImplementation implGetValue( CComboBox& cb )
{
	int curSel = cb.GetCurSel();
	if( curSel < 0 )
		return (Whisper::eModelImplementation)0;
	return s_implStrings[ curSel ].val;
}

ThreadPoolWork::~ThreadPoolWork()
{
	if( nullptr != work )
	{
		CloseThreadpoolWork( work );
		work = nullptr;
	}
}

void __stdcall ThreadPoolWork::callback( PTP_CALLBACK_INSTANCE Instance, PVOID Context, PTP_WORK Work )
{
	iThreadPoolCallback* cb = (iThreadPoolCallback*)Context;
	cb->poolCallback();
}

HRESULT ThreadPoolWork::create( iThreadPoolCallback* cb )
{
	if( nullptr == cb )
		return E_POINTER;
	if( nullptr != work )
		return HRESULT_FROM_WIN32( ERROR_ALREADY_INITIALIZED );

	work = CreateThreadpoolWork( &callback, cb, nullptr );
	if( nullptr != work )
		return S_OK;

	return HRESULT_FROM_WIN32( GetLastError() );
}

HRESULT ThreadPoolWork::post()
{
	if( nullptr == work )
		return OLE_E_BLANK;
	SubmitThreadpoolWork( work );
	return S_OK;
}

void ThreadPoolWork::wait() const
{
	if( nullptr != work )
		WaitForThreadpoolWorkCallbacks( work, FALSE );
}

void makeUtf16( CString& rdi, const char* utf8 )
{
	const size_t length = strlen( utf8 );
	int count = MultiByteToWideChar( CP_UTF8, 0, utf8, (int)length, nullptr, 0 );
	wchar_t* p = rdi.GetBufferSetLength( count );
	MultiByteToWideChar( CP_UTF8, 0, utf8, (int)length, p, count );
	rdi.ReleaseBuffer();
}

void makeUtf8( CStringA& rdi, const CString& utf16 )
{
	int count = WideCharToMultiByte( CP_UTF8, 0, utf16, utf16.GetLength(), nullptr, 0, nullptr, nullptr );
	char* s = rdi.GetBufferSetLength( count + 1 );
	count = WideCharToMultiByte( CP_UTF8, 0, utf16, utf16.GetLength(), s, count, nullptr, nullptr );
	rdi.ReleaseBufferSetLength( count );
}

namespace
{
	struct FileDialogRequest
	{
		std::wstring title;
		std::wstring filter;
		std::wstring initialPath;
		DWORD flags = 0;
		DWORD filterIndex = 1;
		std::wstring resultPath;
		DWORD resultFilterIndex = 0;
		DWORD extendedError = 0;
		bool succeeded = false;
	};

	// OPENFILENAME filters are double-null terminated; copy the whole sequence,
	// not just the first label (std::wstring construction would stop there).
	std::wstring copyDialogFilter( LPCTSTR filter )
	{
		if( filter == nullptr )
			return std::wstring();
		constexpr size_t maxFilterLength = 32768;
		size_t length = 0;
		while( length + 1 < maxFilterLength && !( filter[ length ] == L'\0' && filter[ length + 1 ] == L'\0' ) )
			++length;
		return std::wstring( filter, length + 2 );
	}

	std::wstring normalizeDialogInitialPath( const CString& path )
	{
		CString normalized( path );
		normalized.Trim();
		if( normalized.GetLength() >= 2 && normalized[0] == L'"' &&
			normalized[normalized.GetLength() - 1] == L'"' )
			normalized = normalized.Mid( 1, normalized.GetLength() - 2 );
		return std::wstring( normalized.GetString(),
			static_cast<std::size_t>( normalized.GetLength() ) );
	}

	bool performFileDialog( FileDialogRequest& request, bool save, HWND dialogOwner )
	{
		std::vector<wchar_t> buffer( 32768, L'\0' );
		if( !request.initialPath.empty() )
		{
			const size_t count = std::min( request.initialPath.size(), buffer.size() - 1 );
			std::copy( request.initialPath.begin(), request.initialPath.begin() + static_cast<std::ptrdiff_t>( count ), buffer.begin() );
		}
		OPENFILENAMEW ofn;
		memset( &ofn, 0, sizeof( ofn ) );
		ofn.lStructSize = sizeof( OPENFILENAMEW );
		ofn.hwndOwner = dialogOwner;
		ofn.lpstrFilter = request.filter.empty() ? nullptr : request.filter.c_str();
		ofn.lpstrTitle = request.title.empty() ? nullptr : request.title.c_str();
		ofn.Flags = request.flags;
		ofn.lpstrFile = buffer.data();
		ofn.nMaxFile = static_cast<DWORD>( buffer.size() - 1 );
		ofn.nFilterIndex = request.filterIndex;
		const BOOL shown = save ? GetSaveFileNameW( &ofn ) : GetOpenFileNameW( &ofn );
		if( !shown )
		{
			// A user cancellation is reported as zero. Preserve real common-
			// dialog failures so callers can distinguish them from Cancel.
			request.extendedError = CommDlgExtendedError();
			return false;
		}
		request.resultPath.assign( buffer.data() );
		request.resultFilterIndex = ofn.nFilterIndex > 0 ? ofn.nFilterIndex - 1 : 0;
		request.succeeded = true;
		return true;
	}

	LRESULT CALLBACK staDialogOwnerProc( HWND window, UINT message, WPARAM wParam, LPARAM lParam )
	{
		return DefWindowProcW( window, message, wParam, lParam );
	}

	// Hidden top-level window created (and destroyed) on the picker thread.
	// The modal dialog is owned by this window, so every owner-directed shell
	// message stays on the thread that is running the dialog message loop.
	HWND createStaDialogOwnerWindow( HWND applicationOwner )
	{
		static std::atomic<unsigned int> counter{ 0 };
		const unsigned int id = counter.fetch_add( 1, std::memory_order_relaxed );
		wchar_t className[ 96 ]{};
		swprintf_s( className, L"WhisperDesktopStaDialogOwner.%u.%u",
			static_cast<unsigned>( GetCurrentProcessId() ), id );
		WNDCLASSEXW windowClass{};
		windowClass.cbSize = sizeof( windowClass );
		windowClass.lpfnWndProc = &staDialogOwnerProc;
		windowClass.hInstance = GetModuleHandleW( nullptr );
		windowClass.lpszClassName = className;
		if( RegisterClassExW( &windowClass ) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS )
			return nullptr;
		// Keep the worker-owned popup in the application's owned-window
		// z-order group. The shell dialog itself remains owned by this STA
		// window, so shell messages never target the UI thread directly.
		const HWND owner = applicationOwner != nullptr && IsWindow( applicationOwner )
			? applicationOwner : nullptr;
		return CreateWindowExW( 0, className, L"", WS_POPUP, 0, 0, 1, 1,
			owner, nullptr, GetModuleHandleW( nullptr ), nullptr );
	}
}

bool runModalDialogOnStaThread( HWND ownerToDisable, const std::function<void( HWND )>& work )
{
	if( !work )
		return false;
	HANDLE done = CreateEventW( nullptr, TRUE, FALSE, nullptr );
	if( done == nullptr )
		return false; // Never run shell-dialog work on the caller's MTA thread.
	std::atomic<bool> staInitialized{ false };
	bool started = false;
	try
	{
		std::thread worker( [&]() noexcept
		{
			bool initialized = false;
			HWND dialogOwner = nullptr;
			try
			{
				const HRESULT coInit = CoInitializeEx( nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE );
				if( SUCCEEDED( coInit ) )
				{
					initialized = true;
					staInitialized.store( true, std::memory_order_release );
					dialogOwner = createStaDialogOwnerWindow( ownerToDisable );
					if( dialogOwner != nullptr )
						work( dialogOwner );
				}
			}
			catch( ... ) { }
			if( dialogOwner != nullptr )
				DestroyWindow( dialogOwner );
			SetEvent( done );
			if( initialized )
				CoUninitialize();
		} );
		started = true;
		const BOOL wasEnabled = ownerToDisable != nullptr ? IsWindowEnabled( ownerToDisable ) : FALSE;
		const HWND foregroundBefore = GetForegroundWindow();
		const bool restoreForeground = ownerToDisable != nullptr &&
			( foregroundBefore == ownerToDisable ||
				( foregroundBefore != nullptr && IsChild( ownerToDisable, foregroundBefore ) ) );
		if( ownerToDisable != nullptr )
			EnableWindow( ownerToDisable, FALSE );
		// Pump queued messages while the modal dialog runs on the worker
		// thread. Blocking in join() without pumping deadlocks against
		// shell messages aimed at this thread's windows and makes Windows
		// ghost this process's windows as hung. The owner dialog stays
		// disabled, so input cannot re-enter it; posted completions (CUDA
		// probe results, progress) still dispatch normally.
		bool pumping = true;
		bool closeDeferred = false;
		while( pumping )
		{
			const DWORD wait = MsgWaitForMultipleObjects( 1, &done, FALSE, INFINITE, QS_ALLINPUT );
			if( wait == WAIT_OBJECT_0 || wait == WAIT_FAILED )
				break;
			if( wait != WAIT_OBJECT_0 + 1 )
				break;
			MSG message;
			while( PeekMessageW( &message, nullptr, 0, 0, PM_REMOVE ) )
			{
				if( message.message == WM_QUIT )
				{
					PostQuitMessage( static_cast<int>( message.wParam ) );
					pumping = false;
					break;
				}
				// Never let a close request destroy the dialog while its
				// browse handler is still on the stack below the picker.
				if( ownerToDisable != nullptr && message.hwnd == ownerToDisable &&
					message.message == WM_CLOSE )
				{
					closeDeferred = true;
					continue;
				}
				TranslateMessage( &message );
				DispatchMessageW( &message );
			}
		}
		worker.join();
		if( ownerToDisable != nullptr && wasEnabled )
			EnableWindow( ownerToDisable, TRUE );
		// A shell picker can activate another top-level window as it closes.
		// Restore the app only when it owned the foreground before this
		// user-initiated modal operation; do not steal focus from other apps.
		if( restoreForeground && ownerToDisable != nullptr && IsWindow( ownerToDisable ) )
			SetForegroundWindow( ownerToDisable );
		if( closeDeferred && ownerToDisable != nullptr )
			PostMessageW( ownerToDisable, WM_CLOSE, 0, 0 );
	}
	catch( ... )
	{
		// Thread creation failed. Fail closed rather than invoking shell UI
		// on the caller's MTA thread and reintroducing the original hang.
	}
	CloseHandle( done );
	return started && staInitialized.load( std::memory_order_acquire );
}

namespace
{
	// The app initializes COM as MTA on its UI thread. Shell/common-dialog UI
	// is an STA citizen: calling the file dialogs on the MTA thread can hang
	// or crash the picker. Run each dialog on a dedicated STA thread (with a
	// worker-owned dialog owner) and join it before touching the result.
	bool runFileDialogOnStaThread( FileDialogRequest& request, bool save, HWND ownerToDisable )
	{
		runModalDialogOnStaThread( ownerToDisable,
			[&]( HWND dialogOwner ) { performFileDialog( request, save, dialogOwner ); } );
		return request.succeeded;
	}
}

bool getOpenFileName( HWND owner, LPCTSTR title, LPCTSTR filter, CString& path )
{
	FileDialogRequest request;
	request.title = title != nullptr ? title : L"";
	request.filter = copyDialogFilter( filter );
	request.initialPath = normalizeDialogInitialPath( path );
	request.flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
	if( !runFileDialogOnStaThread( request, false, owner ) )
	{
		path = L"";
		if( request.extendedError != 0 )
			reportError( owner, L"The file picker could not be opened.", L"File dialog error",
				HRESULT_FROM_WIN32( request.extendedError ) );
		return false;
	}
	path = request.resultPath.c_str();
	return true;
}

bool getSaveFileName( HWND owner, LPCTSTR title, LPCTSTR filter, CString& path, DWORD* filterIndex )
{
	FileDialogRequest request;
	request.title = title != nullptr ? title : L"";
	request.filter = copyDialogFilter( filter );
	request.initialPath = normalizeDialogInitialPath( path );
	request.flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
	request.filterIndex = filterIndex != nullptr ? *filterIndex + 1 : 1;
	if( !runFileDialogOnStaThread( request, true, owner ) )
	{
		if( request.extendedError != 0 )
			reportError( owner, L"The save picker could not be opened.", L"File dialog error",
				HRESULT_FROM_WIN32( request.extendedError ) );
		return false;
	}
	path = request.resultPath.c_str();
	if( nullptr != filterIndex )
		*filterIndex = request.resultFilterIndex;
	return true;
}

void reportError( HWND owner, LPCTSTR text, LPCTSTR title, HRESULT hr )
{
	if( nullptr == title )
		title = L"Operation Failed";

	CString message = text;
	message.TrimRight();
	if( FAILED( hr ) )
	{
		message += L"\n";
		message += formatErrorMessage( hr );
	}

	::MessageBox( owner, message, title, MB_OK | MB_ICONWARNING );
}

HRESULT writeUtf8Bom( CAtlFile& file )
{
	const std::array<uint8_t, 3> bom = { 0xEF, 0xBB, 0xBF };
	return file.Write( bom.data(), 3 );
}

bool isInvalidTranslate( HWND owner, uint32_t lang, bool translate )
{
	if( !translate )
		return false;
	constexpr uint32_t english = 0x6E65;
	if( lang != english )
		return false;

	LPCTSTR message = L"The translate feature translates speech to English.\nIt’s not available when the audio language is already English.";
	MessageBox( owner, message, L"Incompatible parameters", MB_OK | MB_ICONINFORMATION );
	return true;
}