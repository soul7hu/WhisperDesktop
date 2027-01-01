#include "stdafx.h"
#include "miscUtils.h"
#include <algorithm>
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
		HWND owner = nullptr;
		std::wstring title;
		std::wstring filter;
		std::wstring initialPath;
		DWORD flags = 0;
		DWORD filterIndex = 1;
		std::wstring resultPath;
		DWORD resultFilterIndex = 0;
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

	bool performFileDialog( FileDialogRequest& request, bool save )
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
		ofn.hwndOwner = request.owner;
		ofn.lpstrFilter = request.filter.empty() ? nullptr : request.filter.c_str();
		ofn.lpstrTitle = request.title.empty() ? nullptr : request.title.c_str();
		ofn.Flags = request.flags;
		ofn.lpstrFile = buffer.data();
		ofn.nMaxFile = static_cast<DWORD>( buffer.size() - 1 );
		ofn.nFilterIndex = request.filterIndex;
		const BOOL shown = save ? GetSaveFileNameW( &ofn ) : GetOpenFileNameW( &ofn );
		if( !shown )
			return false;
		request.resultPath.assign( buffer.data() );
		request.resultFilterIndex = ofn.nFilterIndex > 0 ? ofn.nFilterIndex - 1 : 0;
		request.succeeded = true;
		return true;
	}

	// The app initializes COM as MTA on its UI thread. Shell/common-dialog UI
	// is an STA citizen: calling the file dialogs on the MTA thread can hang
	// or crash the picker. Run each dialog on a dedicated STA thread and join
	// it before touching the result (same pattern as the CUDA folder picker).
	bool runFileDialogOnStaThread( FileDialogRequest& request, bool save )
	{
		try
		{
			std::thread worker( [&]() noexcept
			{
				bool initialized = false;
				try
				{
					const HRESULT coInit = CoInitializeEx( nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE );
					initialized = SUCCEEDED( coInit );
					performFileDialog( request, save );
				}
				catch( ... ) { }
				if( initialized )
					CoUninitialize();
			} );
			worker.join();
			return request.succeeded;
		}
		catch( ... )
		{
			// Thread creation failed; fall back to calling the dialog directly
			// rather than failing the picker outright.
			return performFileDialog( request, save );
		}
	}
}

bool getOpenFileName( HWND owner, LPCTSTR title, LPCTSTR filter, CString& path )
{
	FileDialogRequest request;
	request.owner = owner;
	request.title = title != nullptr ? title : L"";
	request.filter = copyDialogFilter( filter );
	request.initialPath.assign( path.GetString(), static_cast<size_t>( path.GetLength() ) );
	request.flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
	if( !runFileDialogOnStaThread( request, false ) )
	{
		path = L"";
		return false;
	}
	path = request.resultPath.c_str();
	return true;
}

bool getSaveFileName( HWND owner, LPCTSTR title, LPCTSTR filter, CString& path, DWORD* filterIndex )
{
	FileDialogRequest request;
	request.owner = owner;
	request.title = title != nullptr ? title : L"";
	request.filter = copyDialogFilter( filter );
	request.initialPath.assign( path.GetString(), static_cast<size_t>( path.GetLength() ) );
	request.flags = OFN_EXPLORER | OFN_PATHMUSTEXIST;
	request.filterIndex = filterIndex != nullptr ? *filterIndex + 1 : 1;
	if( !runFileDialogOnStaThread( request, true ) )
		return false;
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