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

	// Keep the window fully inside the work area of the monitor it is on:
	// shrink it when it is larger than the work area and center it there.
	// At high display scaling (for example 150% on a 2560x1440 screen) tall
	// dialogs would otherwise extend below the taskbar/screen edge.
	inline void FitWindowToWorkArea( HWND hWnd )
	{
		if( !hWnd || !IsWindow( hWnd ) )
			return;
		RECT work{};
		if( const HMONITOR monitor = MonitorFromWindow( hWnd, MONITOR_DEFAULTTONEAREST ) )
		{
			MONITORINFO info{};
			info.cbSize = sizeof( info );
			if( GetMonitorInfoW( monitor, &info ) )
				work = info.rcWork;
		}
		if( work.right <= work.left || work.bottom <= work.top )
			SystemParametersInfoW( SPI_GETWORKAREA, 0, &work, 0 );
		if( work.right <= work.left || work.bottom <= work.top )
			return;
		RECT rect{};
		if( !GetWindowRect( hWnd, &rect ) )
			return;
		const int width = rect.right - rect.left;
		const int height = rect.bottom - rect.top;
		const int maxWidth = work.right - work.left;
		const int maxHeight = work.bottom - work.top;
		const int newWidth = width < maxWidth ? width : maxWidth;
		const int newHeight = height < maxHeight ? height : maxHeight;
		const int x = work.left + ( maxWidth - newWidth ) / 2;
		const int y = work.top + ( maxHeight - newHeight ) / 2;
		SetWindowPos( hWnd, nullptr, x, y, newWidth, newHeight, SWP_NOZORDER | SWP_NOACTIVATE );
	}

	// Follows the operating system when the window moves to a monitor with a
	// different DPI (or the display scaling changes): apply the suggested
	// rect, then re-fit to the (possibly new) monitor work area. Resizable
	// dialogs relayout through their normal WM_SIZE handling. Installed by
	// InstallDpiFixups; comctl32 entry points are resolved dynamically.
	inline LRESULT CALLBACK DpiChangedSubclassProc(
		HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR subclassId, DWORD_PTR refData )
	{
		(void)refData;
		using DefSubclassProcFn = LRESULT( WINAPI* )( HWND, UINT, WPARAM, LPARAM );
		using RemoveWindowSubclassFn = BOOL( WINAPI* )( HWND, void*, UINT_PTR );
		static DefSubclassProcFn defSubclassProc = [] {
			HMODULE comctl32 = LoadSystemLibrary( L"comctl32.dll" );
			return comctl32 ? reinterpret_cast<DefSubclassProcFn>( GetProcAddress( comctl32, "DefSubclassProc" ) ) : nullptr;
		}();
		static RemoveWindowSubclassFn removeWindowSubclass = [] {
			HMODULE comctl32 = LoadSystemLibrary( L"comctl32.dll" );
			return comctl32 ? reinterpret_cast<RemoveWindowSubclassFn>( GetProcAddress( comctl32, "RemoveWindowSubclass" ) ) : nullptr;
		}();
		if( msg == 0x02E0 /* WM_DPICHANGED */ )
		{
			if( const RECT* suggested = reinterpret_cast<const RECT*>( lParam ) )
			{
				SetWindowPos( hWnd, nullptr, suggested->left, suggested->top,
					suggested->right - suggested->left, suggested->bottom - suggested->top,
					SWP_NOZORDER | SWP_NOACTIVATE );
			}
			FitWindowToWorkArea( hWnd );
		}
		else if( msg == WM_NCDESTROY )
		{
			if( removeWindowSubclass )
				removeWindowSubclass( hWnd, reinterpret_cast<void*>( &DpiChangedSubclassProc ), subclassId );
			RemovePropW( hWnd, L"WhisperDesktop.DpiFixup" );
		}
		return defSubclassProc ? defSubclassProc( hWnd, msg, wParam, lParam ) : DefWindowProcW( hWnd, msg, wParam, lParam );
	}

	inline void InstallDpiFixups( HWND hWnd )
	{
		if( !hWnd || !IsWindow( hWnd ) )
			return;
		if( GetPropW( hWnd, L"WhisperDesktop.DpiFixup" ) )
			return;
		// Crisp non-client area (title bar) at the window's DPI (Windows 10 1607+).
		using EnableNonClientDpiScalingFn = BOOL( WINAPI* )( HWND );
		static EnableNonClientDpiScalingFn enableNonClientDpiScaling = [] {
			HMODULE user32 = LoadSystemLibrary( L"user32.dll" );
			return user32 ? reinterpret_cast<EnableNonClientDpiScalingFn>( GetProcAddress( user32, "EnableNonClientDpiScaling" ) ) : nullptr;
		}();
		if( enableNonClientDpiScaling )
			enableNonClientDpiScaling( hWnd );
		using SetWindowSubclassFn = BOOL( WINAPI* )( HWND, void*, UINT_PTR, DWORD_PTR );
		static SetWindowSubclassFn setWindowSubclass = [] {
			HMODULE comctl32 = LoadSystemLibrary( L"comctl32.dll" );
			return comctl32 ? reinterpret_cast<SetWindowSubclassFn>( GetProcAddress( comctl32, "SetWindowSubclass" ) ) : nullptr;
		}();
		if( setWindowSubclass &&
			setWindowSubclass( hWnd, reinterpret_cast<void*>( &DpiChangedSubclassProc ), 1, 0 ) )
			SetPropW( hWnd, L"WhisperDesktop.DpiFixup", reinterpret_cast<HANDLE>( INT_PTR( 1 ) ) );
	}

	inline void ApplyWindows11Chrome( HWND hWnd )
	{
		if( !hWnd || !IsWindow( hWnd ) )
			return;

		const bool darkMode = IsSystemDarkMode();

		// uxtheme ordinal 135 is the app-level dark-mode preference
		// (SetPreferredAppMode on 1903+, AllowDarkModeForApp on 1809).
		// Ordinal 133 is per-window AllowDarkModeForWindow(HWND, BOOL);
		// ordinal 136 flushes menu/control theme caches. Keep uxtheme pinned
		// because these undocumented entry points are used by every dialog.
		static HMODULE uxtheme = LoadSystemLibrary( L"uxtheme.dll" );
		if( uxtheme )
		{
			using SetPreferredAppModeFn = int( WINAPI* )( int );
			using AllowDarkModeForWindowFn = BOOL( WINAPI* )( HWND, BOOL );
			using FlushMenuThemesFn = void( WINAPI* )();
			static auto setPreferredAppMode = reinterpret_cast<SetPreferredAppModeFn>(
				GetProcAddress( uxtheme, MAKEINTRESOURCEA( 135 ) ) );
			static auto allowDarkModeForWindow = reinterpret_cast<AllowDarkModeForWindowFn>(
				GetProcAddress( uxtheme, MAKEINTRESOURCEA( 133 ) ) );
			static auto flushMenuThemes = reinterpret_cast<FlushMenuThemesFn>(
				GetProcAddress( uxtheme, MAKEINTRESOURCEA( 136 ) ) );
			if( setPreferredAppMode )
				setPreferredAppMode( darkMode ? 1 : 0 ); // AllowDark / Default
			if( allowDarkModeForWindow )
				allowDarkModeForWindow( hWnd, darkMode ? TRUE : FALSE );
			if( flushMenuThemes )
				flushMenuThemes();
		}

		// DWM window attributes (numeric ids from dwmapi.h; older DWM
		// versions ignore attributes they do not know).
		HMODULE dwmapi = LoadSystemLibrary( L"dwmapi.dll" );
		if( dwmapi )
		{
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

		// Standard display adaptation for every dialog: fit inside the
		// monitor work area now, and follow DPI changes afterwards.
		FitWindowToWorkArea( hWnd );
		InstallDpiFixups( hWnd );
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
