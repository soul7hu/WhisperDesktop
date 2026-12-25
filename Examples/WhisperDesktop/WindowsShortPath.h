#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <string>
#include <vector>

namespace WhisperDesktop { namespace WindowsShortPath
{
	inline bool isPrintableAsciiPath( const std::wstring& path ) noexcept
	{
		return std::all_of( path.begin(), path.end(), []( wchar_t character )
		{
			return character >= 0x20 && character <= 0x7E;
		} );
	}

	// The external Vulkan/CrispASR command-line tools require ASCII paths.
	// Use the filesystem's real 8.3 name when available; never pass an
	// unrepresentable Unicode path through unchanged.
	inline bool toShortAnsiPath( const std::wstring& path, std::wstring& result )
	{
		result.clear();
		if( path.empty() )
			return false;

		std::vector<wchar_t> buffer( 32768 );
		const DWORD length = GetShortPathNameW(
			path.c_str(), buffer.data(), static_cast<DWORD>( buffer.size() ) );
		if( length == 0 || length >= buffer.size() )
			return false;

		result.assign( buffer.data(), length );
		if( !isPrintableAsciiPath( result ) )
		{
			result.clear();
			return false;
		}
		return true;
	}
} }
