#pragma once
#include <iContext.h>
#include <functional>
#include "logger.h"

CString formatErrorMessage( HRESULT hr );

void reportFatalError( const char* what, HRESULT hr );

#define CHECK( hr ) { const HRESULT __hr = ( hr ); if( FAILED( __hr ) ) return __hr; }

HRESULT implParse( const CString& s, Whisper::eModelImplementation& rdi );

LPCTSTR implString( Whisper::eModelImplementation i );

void implPopulateCombobox( CComboBox& cb, Whisper::eModelImplementation impl );

Whisper::eModelImplementation implGetValue( CComboBox& cb );

__interface iThreadPoolCallback
{
	void __stdcall poolCallback() noexcept;
};

class ThreadPoolWork
{
	PTP_WORK work = nullptr;
	static void __stdcall callback( PTP_CALLBACK_INSTANCE Instance, PVOID Context, PTP_WORK Work );

public:

	~ThreadPoolWork();
	HRESULT create( iThreadPoolCallback* cb );
	HRESULT post();
	// Wait until the submitted callback has returned. Call from a different thread.
	void wait() const;
};

void makeUtf16( CString& rdi, const char* utf8 );
void makeUtf8( CStringA& rdi, const CString& utf16 );

bool getOpenFileName( HWND owner, LPCTSTR title, LPCTSTR filter, CString& path );

bool getSaveFileName( HWND owner, LPCTSTR title, LPCTSTR filter, CString& path, DWORD* filterIndex = nullptr );

// Runs modal shell-dialog work on a dedicated STA thread whose dialog owner
// window lives on that same thread, while the calling (UI) thread disables
// ownerToDisable and keeps pumping messages until the work finishes. Passing
// a window owned by the blocked UI thread as the dialog owner deadlocks
// against shell cross-thread messages and gets the window ghosted as hung.
// work receives the worker-owned dialog owner window, never a UI-thread one.
bool runModalDialogOnStaThread( HWND ownerToDisable, const std::function<void( HWND )>& work );

#define ON_BUTTON_CLICK( id, func )  \
	if( uMsg == WM_COMMAND &&        \
         id == LOWORD( wParam ) )    \
	{                                \
		bHandled = TRUE;             \
		func();                      \
		lResult = 0;                 \
		return TRUE;                 \
	}

void reportError( HWND owner, LPCTSTR text, LPCTSTR title, HRESULT hr = S_FALSE );

inline const wchar_t* cstr( const CString& s ) { return s; }
inline const char* cstr( const CStringA& s ) { return s; }

inline HRESULT getLastHr()
{
	return HRESULT_FROM_WIN32( GetLastError() );
}

HRESULT writeUtf8Bom( CAtlFile& file );

// Flip order of bytes from RGB to BGR, or vice versa
inline uint32_t flipRgb( uint32_t val )
{
	val = _byteswap_ulong( val );
	return val >> 8;
}

bool isInvalidTranslate( HWND owner, uint32_t lang, bool translate );

inline bool isChecked( CButton& btn )
{
	return btn.GetCheck() == BST_CHECKED;
}