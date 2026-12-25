#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <limits>
#include <string>
#include "JobJournal.h"
#include "WindowsFileHash.h"

namespace WhisperDesktop::JournalStore
{
	constexpr std::uint64_t maximumJournalBytes = 8ULL * 1024ULL * 1024ULL;

	struct FileHandle
	{
		HANDLE value = INVALID_HANDLE_VALUE;
		~FileHandle() { if( value != INVALID_HANDLE_VALUE ) CloseHandle( value ); }
	};

	inline HRESULT saveAtomic( const std::wstring& path, const Journal::Record& record ) noexcept
	{
		try
		{
			const std::string content = Journal::serialize( record );
			if( content.empty() || content.size() > maximumJournalBytes )
				return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );

			static volatile LONG sequence = 0;
			std::wstring temporary;
			FileHandle file;
			for( unsigned attempt = 0; attempt < 32; ++attempt )
			{
				temporary = path + L".writing." + std::to_wstring( GetCurrentProcessId() ) + L"." +
					std::to_wstring( GetTickCount64() ) + L"." +
					std::to_wstring( static_cast<unsigned long>( InterlockedIncrement( &sequence ) ) );
				file.value = CreateFileW( temporary.c_str(), GENERIC_WRITE, 0, nullptr,
					CREATE_NEW, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr );
				if( file.value != INVALID_HANDLE_VALUE )
					break;
				const DWORD error = GetLastError();
				if( error != ERROR_FILE_EXISTS && error != ERROR_ALREADY_EXISTS )
					return HRESULT_FROM_WIN32( error );
			}
			if( file.value == INVALID_HANDLE_VALUE )
				return HRESULT_FROM_WIN32( ERROR_FILE_EXISTS );

			std::size_t offset = 0;
			while( offset < content.size() )
			{
				const DWORD requested = static_cast<DWORD>( std::min<std::size_t>(
					content.size() - offset, ( std::numeric_limits<DWORD>::max )() ) );
				DWORD written = 0;
				if( !WriteFile( file.value, content.data() + offset, requested, &written, nullptr ) )
				{
					const HRESULT hr = HRESULT_FROM_WIN32( GetLastError() );
					CloseHandle( file.value );
					file.value = INVALID_HANDLE_VALUE;
					DeleteFileW( temporary.c_str() );
					return hr;
				}
				if( written == 0 )
				{
					CloseHandle( file.value );
					file.value = INVALID_HANDLE_VALUE;
					DeleteFileW( temporary.c_str() );
					return HRESULT_FROM_WIN32( ERROR_WRITE_FAULT );
				}
				offset += written;
			}
			if( !FlushFileBuffers( file.value ) )
			{
				const HRESULT hr = HRESULT_FROM_WIN32( GetLastError() );
				CloseHandle( file.value );
				file.value = INVALID_HANDLE_VALUE;
				DeleteFileW( temporary.c_str() );
				return hr;
			}

			CloseHandle( file.value );
			file.value = INVALID_HANDLE_VALUE;
			if( !MoveFileExW( temporary.c_str(), path.c_str(),
				MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ) )
			{
				const HRESULT hr = HRESULT_FROM_WIN32( GetLastError() );
				DeleteFileW( temporary.c_str() );
				return hr;
			}
			return S_OK;
		}
		catch( ... ) { return E_OUTOFMEMORY; }
	}

	inline HRESULT load( const std::wstring& path, Journal::Record& record ) noexcept
	{
		FileHandle file;
		file.value = CreateFileW( path.c_str(), GENERIC_READ, FILE_SHARE_READ,
			nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr );
		if( file.value == INVALID_HANDLE_VALUE )
			return HRESULT_FROM_WIN32( GetLastError() );

		LARGE_INTEGER size{};
		if( !GetFileSizeEx( file.value, &size ) )
			return HRESULT_FROM_WIN32( GetLastError() );
		if( size.QuadPart <= 0 ||
			static_cast<std::uint64_t>( size.QuadPart ) > maximumJournalBytes )
			return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );

		try
		{
			std::string content( static_cast<std::size_t>( size.QuadPart ), '\0' );
			std::size_t offset = 0;
			while( offset < content.size() )
			{
				const DWORD requested = static_cast<DWORD>( std::min<std::size_t>(
					content.size() - offset, ( std::numeric_limits<DWORD>::max )() ) );
				DWORD read = 0;
				if( !ReadFile( file.value, content.data() + offset, requested, &read, nullptr ) )
					return HRESULT_FROM_WIN32( GetLastError() );
				if( read == 0 )
					return HRESULT_FROM_WIN32( ERROR_HANDLE_EOF );
				offset += read;
			}
			return Journal::parse( content, record ) ? S_OK : HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
		}
		catch( ... ) { return E_OUTOFMEMORY; }
	}

	inline HRESULT verifyCheckpointFiles( const std::wstring& directory,
		Journal::Record& record, bool& changed ) noexcept
	{
		changed = false;
		try
		{
			for( auto& checkpoint : record.chunks )
			{
				if( !checkpoint.complete )
					continue;
				if( !Journal::safeResultName( checkpoint.resultFile ) )
					return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );

				const std::wstring path = directory + L"\\" +
					std::wstring( checkpoint.resultFile.begin(), checkpoint.resultFile.end() );
				std::string actualHash;
				const HRESULT hr = WindowsFileHash::sha256File( path, actualHash );
				if( FAILED( hr ) || actualHash != checkpoint.resultSha256 )
				{
					checkpoint.complete = false;
					checkpoint.resultFile.clear();
					checkpoint.resultSha256.clear();
					changed = true;
				}
			}
			return S_OK;
		}
		catch( ... ) { return E_OUTOFMEMORY; }
	}
}
