#pragma once

// Windows path validation for the headless entry point. Uses resolved filesystem
// paths and file IDs so aliases and hard links cannot overwrite the input audio.

#include <Windows.h>
#include <string>
#include <vector>

namespace WhisperDesktop
{
	class HeadlessWindowsPathValidation final
	{
		struct Handle final
		{
			HANDLE value = INVALID_HANDLE_VALUE;
			~Handle() { if( value != INVALID_HANDLE_VALUE ) CloseHandle( value ); }
			Handle() = default;
			Handle( const Handle& ) = delete;
			Handle& operator=( const Handle& ) = delete;
		};

		struct Identity
		{
			DWORD volume = 0, indexHigh = 0, indexLow = 0;
		};

		static HRESULT finalPath( HANDLE handle, std::wstring& path ) noexcept
		{
			try
			{
				std::vector<wchar_t> buffer( 32768 );
				const DWORD length = GetFinalPathNameByHandleW( handle, buffer.data(),
					static_cast<DWORD>( buffer.size() ), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS );
				if( length == 0 ) return HRESULT_FROM_WIN32( GetLastError() );
				if( length >= buffer.size() ) return HRESULT_FROM_WIN32( ERROR_INSUFFICIENT_BUFFER );
				path.assign( buffer.data(), length );

				// GetFinalPathNameByHandle returns the extended \\?\ prefix for DOS
				// paths. Media Foundation's URL-based source reader rejects that prefix
				// with ERROR_BAD_NETPATH even for ordinary local files. Preserve the
				// resolved target path, but return the conventional DOS/UNC spelling
				// whenever it fits MAX_PATH. Keep the extended form only for long paths.
				if( path.compare( 0, 8, L"\\\\?\\UNC\\" ) == 0 )
				{
					std::wstring compatible = L"\\\\";
					compatible.append( path, 8, std::wstring::npos );
					if( compatible.size() < MAX_PATH ) path.swap( compatible );
				}
				else if( path.compare( 0, 4, L"\\\\?\\" ) == 0 &&
					path.size() > 6 && path[5] == L':' && path[6] == L'\\' )
				{
					std::wstring compatible = path.substr( 4 );
					if( compatible.size() < MAX_PATH ) path.swap( compatible );
				}
				return S_OK;
			}
			catch( ... ) { return E_OUTOFMEMORY; }
		}

		static HRESULT identity( HANDLE handle, Identity& id ) noexcept
		{
			BY_HANDLE_FILE_INFORMATION info{};
			if( !GetFileInformationByHandle( handle, &info ) )
				return HRESULT_FROM_WIN32( GetLastError() );
			id = { info.dwVolumeSerialNumber, info.nFileIndexHigh, info.nFileIndexLow };
			return S_OK;
		}

		static bool sameIdentity( const Identity& a, const Identity& b ) noexcept
		{
			return a.volume == b.volume && a.indexHigh == b.indexHigh && a.indexLow == b.indexLow;
		}

		static HRESULT fullPath( const std::wstring& value, std::wstring& path ) noexcept
		{
			if( value.empty() ) return E_INVALIDARG;
			try
			{
				std::vector<wchar_t> buffer( 32768 );
				const DWORD length = GetFullPathNameW( value.c_str(), static_cast<DWORD>( buffer.size() ), buffer.data(), nullptr );
				if( length == 0 ) return HRESULT_FROM_WIN32( GetLastError() );
				if( length >= buffer.size() ) return HRESULT_FROM_WIN32( ERROR_INSUFFICIENT_BUFFER );
				path.assign( buffer.data(), length );
				return S_OK;
			}
			catch( ... ) { return E_OUTOFMEMORY; }
		}

		static bool equalPath( const std::wstring& a, const std::wstring& b ) noexcept
		{
			return CompareStringOrdinal( a.c_str(), static_cast<int>( a.size() ),
				b.c_str(), static_cast<int>( b.size() ), TRUE ) == CSTR_EQUAL;
		}

		static HRESULT existingFile( const std::wstring& value, std::wstring& canonical,
			Identity& id ) noexcept
		{
			std::wstring absolute;
			HRESULT hr = fullPath( value, absolute );
			if( FAILED( hr ) ) return hr;
			Handle file;
			file.value = CreateFileW( absolute.c_str(), GENERIC_READ | FILE_READ_ATTRIBUTES,
				FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
				FILE_ATTRIBUTE_NORMAL, nullptr );
			if( file.value == INVALID_HANDLE_VALUE ) return HRESULT_FROM_WIN32( GetLastError() );
			BY_HANDLE_FILE_INFORMATION info{};
			if( !GetFileInformationByHandle( file.value, &info ) ) return HRESULT_FROM_WIN32( GetLastError() );
			if( ( info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0 ) return HRESULT_FROM_WIN32( ERROR_DIRECTORY );
			hr = identity( file.value, id );
			if( FAILED( hr ) ) return hr;
			return finalPath( file.value, canonical );
		}

		static HRESULT outputPath( const std::wstring& value, std::wstring& canonical,
			bool& exists, Identity& id ) noexcept
		{
			std::wstring absolute;
			HRESULT hr = fullPath( value, absolute );
			if( FAILED( hr ) ) return hr;
			const std::size_t slash = absolute.find_last_of( L"\\/" );
			if( slash == std::wstring::npos || slash + 1 >= absolute.size() ) return E_INVALIDARG;
			const std::wstring parent = absolute.substr( 0, slash );
			const std::wstring leaf = absolute.substr( slash + 1 );
			Handle directory;
			directory.value = CreateFileW( parent.c_str(), FILE_READ_ATTRIBUTES,
				FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
				FILE_FLAG_BACKUP_SEMANTICS, nullptr );
			if( directory.value == INVALID_HANDLE_VALUE ) return HRESULT_FROM_WIN32( GetLastError() );
			std::wstring canonicalParent;
			hr = finalPath( directory.value, canonicalParent );
			if( FAILED( hr ) ) return hr;
			try { canonical = canonicalParent + L"\\" + leaf; }
			catch( ... ) { return E_OUTOFMEMORY; }

			Handle file;
			file.value = CreateFileW( absolute.c_str(), FILE_READ_ATTRIBUTES,
				FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
				FILE_ATTRIBUTE_NORMAL, nullptr );
			if( file.value == INVALID_HANDLE_VALUE )
			{
				const DWORD error = GetLastError();
				if( error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND )
				{ exists = false; id = {}; return S_OK; }
				return HRESULT_FROM_WIN32( error );
			}
			exists = true;
			if( ( hr = identity( file.value, id ) ) != S_OK ) return hr;
			return finalPath( file.value, canonical );
		}

	public:
		struct Result
		{
			HRESULT status = E_FAIL;
			std::wstring inputPath, outputPath, modelPath, vadModelPath;
			bool outputExists = false;
		};

		static Result validate( const std::wstring& input, const std::wstring& output,
			const std::wstring& model, const std::wstring& vad, bool hasOutput,
			bool replaceExisting ) noexcept
		{
			Result result;
			Identity inputId{};
			result.status = existingFile( input, result.inputPath, inputId );
			if( FAILED( result.status ) ) return result;
			if( !model.empty() )
			{
				Identity ignored{};
				result.status = existingFile( model, result.modelPath, ignored );
				if( FAILED( result.status ) ) return result;
			}
			if( !vad.empty() )
			{
				Identity ignored{};
				result.status = existingFile( vad, result.vadModelPath, ignored );
				if( FAILED( result.status ) ) return result;
			}
			if( !hasOutput )
			{
				result.status = S_OK;
				return result;
			}
			Identity outputId{};
			result.status = outputPath( output, result.outputPath, result.outputExists, outputId );
			if( FAILED( result.status ) ) return result;
			if( result.outputExists && sameIdentity( inputId, outputId ) )
			{
				result.status = HRESULT_FROM_WIN32( ERROR_INVALID_PARAMETER );
				return result;
			}
			if( equalPath( result.inputPath, result.outputPath ) )
			{
				result.status = HRESULT_FROM_WIN32( ERROR_INVALID_PARAMETER );
				return result;
			}
			if( result.outputExists && !replaceExisting )
			{
				result.status = HRESULT_FROM_WIN32( ERROR_FILE_EXISTS );
				return result;
			}
			result.status = S_OK;
			return result;
		}
	};
}
