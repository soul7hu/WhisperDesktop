#pragma once
// Windows 11 native window chrome and system dark-mode opt-in for the
// top-level dialogs. Every effect is feature-detected at runtime and is a
// no-op on older Windows versions:
//   * rounded corners and Mica backdrop (DWM, Windows 11)
//   * immersive dark title bar following the system light/dark setting
//   * dark mode for standard controls (uxtheme AllowDarkModeForWindow,
//     only when the system appearance is dark; this app has no
//     owner-drawn controls, so standard-control theming is safe)
// DWM and uxtheme entry points are loaded dynamically, so the app needs
// no extra link dependencies. Call once from each dialog's OnInitDialog.

#include <windows.h>

namespace WhisperDesktop
{
	// Load a known system DLL by its full System32 path (with the safe search
	// flag as fallback), never by bare name through the default search order (audit F30).
	inline HMODULE LoadSystemLibrary( const wchar_t* name )
	{
		wchar_t systemPath[ MAX_PATH ];
		const UINT length = GetSystemDirectoryW( systemPath, MAX_PATH );
		if( length > 0 && length < MAX_PATH )
		{
			wcscat_s( systemPath, L"\\" );
			wcscat_s( systemPath, name );
			if( HMODULE module = LoadLibraryW( systemPath ) )
				return module;
		}
		return LoadLibraryExW( name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32 );
	}

	// True when the user-selected Windows appearance is dark.
	inline bool IsSystemDarkMode()
	{
		DWORD appsUseLightTheme = 1;
		DWORD size = sizeof( appsUseLightTheme );
		const LONG result = RegGetValueW( HKEY_CURRENT_USER,
			L"Software\Microsoft\Windows\CurrentVersion\Themes\Personalize",
			L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &appsUseLightTheme, &size );
		return result == ERROR_SUCCESS && appsUseLightTheme == 0;
	}

	inline void ApplyWindows11Chrome( HWND hWnd )
	{
		if( !hWnd || !IsWindow( hWnd ) )
			return;

		const bool darkMode = IsSystemDarkMode();

		// Dark mode for standard controls. uxtheme ordinal 135 is
		// AllowDarkModeForWindow (Windows 10 1809+ / Windows 11).
		if( darkMode )
		{
			HMODULE uxtheme = LoadSystemLibrary( L"uxtheme.dll" );
			if( uxtheme )
			{
				using AllowDarkModeForWindowFn = BOOL( WINAPI* )( HWND );
				auto allowDarkModeForWindow = reinterpret_cast<AllowDarkModeForWindowFn>( GetProcAddress( uxtheme, MAKEINTRESOURCEA( 135 ) ) );
				if( allowDarkModeForWindow )
					allowDarkModeForWindow( hWnd );
				FreeLibrary( uxtheme );
			}
		}

		// DWM window attributes (numeric ids from dwmapi.h; older DWM
		// versions ignore attributes they do not know).
		HMODULE dwmapi = LoadSystemLibrary( L"dwmapi.dll" );
		if( !dwmapi )
			return;
		using DwmSetWindowAttributeFn = HRESULT( WINAPI* )( HWND, DWORD, LPCVOID, DWORD );
		auto setWindowAttribute = reinterpret_cast<DwmSetWindowAttributeFn>( GetProcAddress( dwmapi, "DwmSetWindowAttribute" ) );
		if( setWindowAttribute )
		{
			const int cornerPreference = 2;	// DWMWCP_ROUND (Windows 11)
			setWindowAttribute( hWnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &cornerPreference, sizeof( cornerPreference ) );
			const int backdropType = 2;	// DWMSBT_MAINWINDOW (Mica, Windows 11)
			setWindowAttribute( hWnd, 38 /* DWMWA_SYSTEMBACKDROP_TYPE */, &backdropType, sizeof( backdropType ) );
			const int immersiveDarkMode = darkMode ? 1 : 0;
			if( FAILED( setWindowAttribute( hWnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &immersiveDarkMode, sizeof( immersiveDarkMode ) ) ) )
				setWindowAttribute( hWnd, 19, &immersiveDarkMode, sizeof( immersiveDarkMode ) );
		}
		FreeLibrary( dwmapi );
	}

	// The project compiles against headers that do not declare GetDpiForWindow
	// (Windows 10+) or GetTextMetricW, so resolve both dynamically from the
	// system DLLs instead of adding link dependencies. The DLL handles are
	// intentionally not freed: user32/gdi32 stay loaded for the process life.
	inline UINT GetWindowDpi( HWND hWnd )
	{
		if( hWnd )
		{
			using GetDpiForWindowFn = UINT( WINAPI* )( HWND );
			static GetDpiForWindowFn getDpiForWindow = [] {
				HMODULE user32 = LoadSystemLibrary( L"user32.dll" );
				return user32 ? reinterpret_cast<GetDpiForWindowFn>( GetProcAddress( user32, "GetDpiForWindow" ) ) : nullptr;
			}();
			if( getDpiForWindow )
				if( const UINT dpi = getDpiForWindow( hWnd ) )
					return dpi;
		}
		if( HDC dc = ::GetDC( hWnd ) )
		{
			using GetDeviceCapsFn = int( WINAPI* )( HDC, int );
			static GetDeviceCapsFn getDeviceCaps = [] {
				HMODULE gdi32 = LoadSystemLibrary( L"gdi32.dll" );
				return gdi32 ? reinterpret_cast<GetDeviceCapsFn>( GetProcAddress( gdi32, "GetDeviceCaps" ) ) : nullptr;
			}();
			const int dpi = getDeviceCaps ? getDeviceCaps( dc, 88 /* LOGPIXELSY */ ) : 0;
			::ReleaseDC( hWnd, dc );
			if( dpi > 0 )
				return static_cast<UINT>( dpi );
		}
		return 96;
	}

	// Height of the window's current font including external leading, via a
	// dynamically resolved GetTextMetricW (tmHeight at offset 0 and
	// tmExternalLeading at offset 16 of TEXTMETRICW). False when unavailable.
	inline bool TryGetWindowFontHeight( HWND hWnd, int& heightPlusLeading )
	{
		heightPlusLeading = 0;
		HDC dc = hWnd ? ::GetDC( hWnd ) : nullptr;
		if( !dc )
			return false;
		HFONT font = reinterpret_cast<HFONT>( ::SendMessageW( hWnd, WM_GETFONT, 0, 0 ) );
		HGDIOBJ previous = font ? ::SelectObject( dc, font ) : nullptr;
		using GetTextMetricWFn = int( WINAPI* )( HDC, void* );
		static GetTextMetricWFn getTextMetricW = [] {
			HMODULE gdi32 = LoadSystemLibrary( L"gdi32.dll" );
			return gdi32 ? reinterpret_cast<GetTextMetricWFn>( GetProcAddress( gdi32, "GetTextMetricW" ) ) : nullptr;
		}();
		bool ok = false;
		if( getTextMetricW )
		{
			alignas( 8 ) unsigned char buffer[ 512 ]{};
			if( getTextMetricW( dc, buffer ) )
			{
				const LONG tmHeight = *reinterpret_cast<LONG*>( buffer );
				const LONG tmExternalLeading = *reinterpret_cast<LONG*>( buffer + 16 );
				heightPlusLeading = static_cast<int>( tmHeight + tmExternalLeading );
				ok = heightPlusLeading > 0;
			}
		}
		if( previous ) ::SelectObject( dc, previous );
		::ReleaseDC( hWnd, dc );
		return ok;
	}
}
