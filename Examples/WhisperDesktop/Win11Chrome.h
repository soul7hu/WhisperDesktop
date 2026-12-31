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
}
