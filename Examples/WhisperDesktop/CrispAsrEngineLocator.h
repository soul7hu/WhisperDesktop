#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <utility>

namespace WhisperDesktop { namespace CrispAsrEngineLocator
{
	inline std::wstring combineApplicationPath(
		const std::wstring& applicationDirectory, const wchar_t* relativePath )
	{
		std::wstring result = applicationDirectory;
		if( !result.empty() && result.back() != L'\\' && result.back() != L'/' )
			result += L'\\';
		result += relativePath;
		return result;
	}

	// Probe-based core makes the legacy search order deterministic and testable,
	// including filesystems where directory-name case sensitivity differs.
	template<class Exists>
	inline bool findInDirectoryWithProbe(
		const std::wstring& applicationDirectory, std::wstring& executablePath, Exists&& exists )
	{
		executablePath.clear();
		if( applicationDirectory.empty() )
			return false;

		const std::wstring preferred = combineApplicationPath(
			applicationDirectory, L"CrispASR\\crispasr.exe" );
		if( exists( preferred ) )
		{
			executablePath = preferred;
			return true;
		}

		const std::wstring alternate = combineApplicationPath(
			applicationDirectory, L"crispasr\\crispasr.exe" );
		if( exists( alternate ) )
		{
			executablePath = alternate;
			return true;
		}
		return false;
	}

	inline bool findInDirectory(
		const std::wstring& applicationDirectory, std::wstring& executablePath )
	{
		return findInDirectoryWithProbe(
			applicationDirectory, executablePath,
			[]( const std::wstring& path )
			{
				return GetFileAttributesW( path.c_str() ) != INVALID_FILE_ATTRIBUTES;
			} );
	}
} }
