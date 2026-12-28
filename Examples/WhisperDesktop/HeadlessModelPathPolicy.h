#pragma once

// WTL-free policy for synchronizing AppState model-source metadata with a
// canonical model path that has already passed Windows path validation.
#include <Windows.h>
#include <cstdint>
#include <string>

namespace WhisperDesktop
{
	class HeadlessModelPathPolicy final
	{
	public:
		template<class ModelSource>
		static HRESULT applyValidatedPath( ModelSource& source, const std::wstring& canonicalPath )
		{
			if( canonicalPath.empty() ) return E_INVALIDARG;
			WIN32_FILE_ATTRIBUTE_DATA data{};
			if( !GetFileAttributesExW( canonicalPath.c_str(), GetFileExInfoStandard, &data ) )
				return HRESULT_FROM_WIN32( GetLastError() );
			if( ( data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0 )
				return HRESULT_FROM_WIN32( ERROR_DIRECTORY );

			const std::uint64_t size =
				( static_cast<std::uint64_t>( data.nFileSizeHigh ) << 32 ) | data.nFileSizeLow;
			source.path = canonicalPath.c_str();
			source.sizeInBytes = size;
			source.found = true;
			return S_OK;
		}
	};
}
