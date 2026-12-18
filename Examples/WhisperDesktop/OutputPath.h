#pragma once
#include <cstdint>
#include <string>

namespace WhisperDesktop
{
	// Insert a numbered suffix before the final extension, preserving dotted folders
	// and treating a leading dot in a hidden filename as part of the filename.
	inline std::wstring withNumberedSuffix( const std::wstring& path, uint32_t number )
	{
		const size_t separator = path.find_last_of( L"\\/" );
		const size_t base = separator == std::wstring::npos ? 0 : separator + 1;
		size_t extension = path.find_last_of( L'.' );
		if( extension == std::wstring::npos || extension <= base )
			extension = path.size();

		std::wstring result = path.substr( 0, extension );
		result += L" (" + std::to_wstring( number ) + L")";
		result += path.substr( extension );
		return result;
	}
}
