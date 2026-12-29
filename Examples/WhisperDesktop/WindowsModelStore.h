#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#include <objbase.h>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include "ModelCatalogue.h"
#include "WindowsFileHash.h"

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

namespace WhisperDesktop::WindowsModelStore
{
	inline HRESULT lastError() noexcept
	{
		const DWORD error = GetLastError();
		return HRESULT_FROM_WIN32( error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error );
	}

	inline bool createDirectory( const std::wstring& path, HRESULT& error ) noexcept
	{
		if( CreateDirectoryW( path.c_str(), nullptr ) ) return true;
		const DWORD code = GetLastError();
		if( code == ERROR_ALREADY_EXISTS )
		{
			const DWORD attributes = GetFileAttributesW( path.c_str() );
			if( attributes != INVALID_FILE_ATTRIBUTES &&
				( attributes & FILE_ATTRIBUTE_DIRECTORY ) != 0 &&
				( attributes & FILE_ATTRIBUTE_REPARSE_POINT ) == 0 )
				return true;
			error = HRESULT_FROM_WIN32( ERROR_DIRECTORY );
			return false;
		}
		error = HRESULT_FROM_WIN32( code );
		return false;
	}

	inline HRESULT modelDirectory( std::wstring& directory ) noexcept
	{
		directory.clear();
		PWSTR knownFolder = nullptr;
		const HRESULT hr = SHGetKnownFolderPath( FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &knownFolder );
		if( FAILED( hr ) ) return hr;
		try
		{
			directory.assign( knownFolder );
			CoTaskMemFree( knownFolder );
			knownFolder = nullptr;
			if( !directory.empty() && directory.back() != L'\\' ) directory.push_back( L'\\' );
			directory += L"WhisperDesktop";
			HRESULT error = S_OK;
			if( !createDirectory( directory, error ) ) return error;
			directory += L"\\Models";
			if( !createDirectory( directory, error ) ) return error;
			return S_OK;
		}
		catch( ... )
		{
			if( knownFolder ) CoTaskMemFree( knownFolder );
			directory.clear();
			return E_OUTOFMEMORY;
		}
	}

	inline bool toWideUtf8( std::string_view value, std::wstring& result ) noexcept
	{
		result.clear();
		if( value.empty() || value.size() > static_cast<std::size_t>( ( std::numeric_limits<int>::max)() ) )
			return false;
		const int inputLength = static_cast<int>( value.size() );
		const int required = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS,
			value.data(), inputLength, nullptr, 0 );
		if( required <= 0 ) return false;
		try
		{
			result.resize( static_cast<std::size_t>( required ) );
			if( MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS,
				value.data(), inputLength, result.data(), required ) != required )
			{
				result.clear();
				return false;
			}
			return true;
		}
		catch( ... ) { result.clear(); return false; }
	}

	inline HRESULT verifyFile( const ModelCatalogue::Record& record,
		const std::wstring& path, std::uint64_t& bytes,
		ModelCatalogue::Verification& verification ) noexcept
	{
		bytes = 0;
		verification = ModelCatalogue::Verification::InvalidCatalogueEntry;
		HANDLE file = INVALID_HANDLE_VALUE;
		const HRESULT openHr = WindowsFileHash::openRegularFileForRead( path, file );
		if( FAILED( openHr ) ) return openHr;
		struct FileGuard
		{
			HANDLE value;
			~FileGuard() { if( value != INVALID_HANDLE_VALUE ) CloseHandle( value ); }
		} guard{ file };
		LARGE_INTEGER size{};
		if( !GetFileSizeEx( file, &size ) || size.QuadPart < 0 ) return lastError();
		bytes = static_cast<std::uint64_t>( size.QuadPart );
		if( bytes < record.minimumBytes )
		{
			verification = ModelCatalogue::Verification::FileTooSmall;
			return HRESULT_FROM_WIN32( ERROR_FILE_INVALID );
		}
		if( bytes > record.maximumBytes )
		{
			verification = ModelCatalogue::Verification::FileTooLarge;
			return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
		}
		std::uint32_t magic = 0;
		DWORD read = 0;
		if( !ReadFile( file, &magic, sizeof( magic ), &read, nullptr ) ) return lastError();
		if( read != sizeof( magic ) )
		{
			verification = ModelCatalogue::Verification::FileTooSmall;
			return HRESULT_FROM_WIN32( ERROR_BAD_FORMAT );
		}
		std::string digest;
		const HRESULT hashHr = WindowsFileHash::sha256FileHandle( file, digest );
		if( FAILED( hashHr ) ) return hashHr;
		verification = ModelCatalogue::verifyCatalogueFile( record, bytes, magic, digest );
		if( verification != ModelCatalogue::Verification::Verified )
			return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
		return S_OK;
	}
}
