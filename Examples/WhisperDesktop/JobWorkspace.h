#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#include <knownfolders.h>
#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <limits>
#include <string>
#include <utility>
#include "JobJournalStore.h"
#pragma comment(lib, "shell32.lib")

namespace WhisperDesktop::JobWorkspace
{
	struct MemoryHandle
	{
		HANDLE value = INVALID_HANDLE_VALUE;
		~MemoryHandle() { if( value != INVALID_HANDLE_VALUE ) CloseHandle( value ); }
	};
	struct FindHandle
	{
		HANDLE value = INVALID_HANDLE_VALUE;
		~FindHandle() { if( value != INVALID_HANDLE_VALUE ) FindClose( value ); }
	};

	inline HRESULT fingerprint( const std::wstring& path, Journal::FileFingerprint& output ) noexcept
	{
		WIN32_FILE_ATTRIBUTE_DATA data{};
		if( !GetFileAttributesExW( path.c_str(), GetFileExInfoStandard, &data ) )
			return HRESULT_FROM_WIN32( GetLastError() );
		if( ( data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0 )
			return HRESULT_FROM_WIN32( ERROR_DIRECTORY );

		Journal::FileFingerprint result;
		HRESULT hr = WindowsFileHash::toUtf8( path, result.path );
		if( FAILED( hr ) )
			return hr;
		result.sizeBytes = ( static_cast<std::uint64_t>( data.nFileSizeHigh ) << 32 ) | data.nFileSizeLow;
		result.lastWriteTicks =
			( static_cast<std::uint64_t>( data.ftLastWriteTime.dwHighDateTime ) << 32 ) |
			data.ftLastWriteTime.dwLowDateTime;
		output = std::move( result );
		return S_OK;
	}

	inline std::uint64_t stableKey( const Journal::Record& record )
	{
		std::uint64_t hash = 14695981039346656037ULL;
		auto add = [&]( const std::string& value )
		{
			for( unsigned char c : value )
			{
				hash ^= c;
				hash *= 1099511628211ULL;
			}
			hash ^= 0xff;
			hash *= 1099511628211ULL;
		};
		add( record.input.path );
		add( std::to_string( record.input.sizeBytes ) );
		add( std::to_string( record.input.lastWriteTicks ) );
		add( record.model.path );
		add( std::to_string( record.model.sizeBytes ) );
		add( std::to_string( record.model.lastWriteTicks ) );
		add( record.outputPath );
		add( record.language );
		add( record.profile );
		add( std::to_string( static_cast<unsigned>( record.engine ) ) );
		add( record.translate ? "1" : "0" );
		for( const auto& checkpoint : record.chunks )
		{
			add( std::to_string( checkpoint.range.inputBeginTicks ) );
			add( std::to_string( checkpoint.range.inputEndTicks ) );
			add( std::to_string( checkpoint.range.coreBeginTicks ) );
			add( std::to_string( checkpoint.range.coreEndTicks ) );
		}
		return hash;
	}

	inline void releaseLease( HANDLE& lease ) noexcept
	{
		if( lease != INVALID_HANDLE_VALUE )
		{
			CloseHandle( lease );
			lease = INVALID_HANDLE_VALUE;
		}
	}

	inline HRESULT prepare( Journal::Record request, std::wstring& directory,
		std::wstring& journalPath, Journal::Record& active, HANDLE& lease ) noexcept
	{
		lease = INVALID_HANDLE_VALUE;
		try
		{
			if( !Journal::valid( request ) )
				return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );

			PWSTR localAppData = nullptr;
			HRESULT hr = SHGetKnownFolderPath( FOLDERID_LocalAppData, KF_FLAG_CREATE,
				nullptr, &localAppData );
			if( FAILED( hr ) )
				return hr;
			std::wstring root( localAppData );
			CoTaskMemFree( localAppData );
			root += L"\\WhisperDesktop\\Jobs";

			int result = SHCreateDirectoryExW( nullptr, root.c_str(), nullptr );
			if( result != ERROR_SUCCESS && result != ERROR_ALREADY_EXISTS && result != ERROR_FILE_EXISTS )
				return HRESULT_FROM_WIN32( result );

			wchar_t key[ 17 ]{};
			swprintf_s( key, L"%016llx", static_cast<unsigned long long>( stableKey( request ) ) );
			directory = root + L"\\" + key;
			result = SHCreateDirectoryExW( nullptr, directory.c_str(), nullptr );
			if( result != ERROR_SUCCESS && result != ERROR_ALREADY_EXISTS && result != ERROR_FILE_EXISTS )
				return HRESULT_FROM_WIN32( result );

			lease = CreateFileW( ( directory + L"\\job.lock" ).c_str(),
				GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
				FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_WRITE_THROUGH, nullptr );
			if( lease == INVALID_HANDLE_VALUE )
				return HRESULT_FROM_WIN32( GetLastError() );

			journalPath = directory + L"\\job.journal";
			const DWORD attributes = GetFileAttributesW( journalPath.c_str() );
			if( attributes != INVALID_FILE_ATTRIBUTES )
			{
				Journal::Record stored;
				hr = JournalStore::load( journalPath, stored );
				bool changed = false;
				if( SUCCEEDED( hr ) && Journal::matchesRequest( stored, request ) )
				{
					hr = JournalStore::verifyCheckpointFiles( directory, stored, changed );
					if( FAILED( hr ) )
					{
						releaseLease( lease );
						return hr;
					}
					stored.jobId = request.jobId;
					active = std::move( stored );
					hr = JournalStore::saveAtomic( journalPath, active );
					if( FAILED( hr ) )
						releaseLease( lease );
					return hr;
				}
				// A mismatched or invalid journal is never partially reused. A fresh
				// record is atomically installed below; old result files are ignored.
			}
			else
			{
				const DWORD error = GetLastError();
				if( error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND )
				{
					releaseLease( lease );
					return HRESULT_FROM_WIN32( error );
				}
			}

			active = std::move( request );
			hr = JournalStore::saveAtomic( journalPath, active );
			if( FAILED( hr ) )
				releaseLease( lease );
			return hr;
		}
		catch( ... )
		{
			releaseLease( lease );
			return E_OUTOFMEMORY;
		}
	}

	inline HRESULT writeCheckpointAtomic( const std::wstring& directory,
		const std::string& fileName, const std::string& content, std::string& sha256 ) noexcept
	{
		sha256.clear();
		if( !Journal::safeResultName( fileName ) || content.size() > 64ULL * 1024ULL * 1024ULL )
			return E_INVALIDARG;
		try
		{
			const std::wstring destination = directory + L"\\" +
				std::wstring( fileName.begin(), fileName.end() );
			static volatile LONG sequence = 0;
			const std::wstring temporary = destination + L".writing." +
				std::to_wstring( GetCurrentProcessId() ) + L"." +
				std::to_wstring( GetTickCount64() ) + L"." +
				std::to_wstring( InterlockedIncrement( &sequence ) );

			MemoryHandle file;
			file.value = CreateFileW( temporary.c_str(), GENERIC_WRITE, 0, nullptr,
				CREATE_NEW, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr );
			if( file.value == INVALID_HANDLE_VALUE )
				return HRESULT_FROM_WIN32( GetLastError() );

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
			if( !MoveFileExW( temporary.c_str(), destination.c_str(),
				MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ) )
			{
				const HRESULT hr = HRESULT_FROM_WIN32( GetLastError() );
				DeleteFileW( temporary.c_str() );
				return hr;
			}
			return WindowsFileHash::sha256File( destination, sha256 );
		}
		catch( ... ) { return E_OUTOFMEMORY; }
	}

	inline void cleanupCompletedWorkspace( const std::wstring& directory ) noexcept
	{
		if( directory.empty() )
			return;
		try
		{
			WIN32_FIND_DATAW entry{};
			const std::wstring pattern = directory + L"\\*";
			FindHandle find;
			find.value = FindFirstFileW( pattern.c_str(), &entry );
			if( find.value == INVALID_HANDLE_VALUE )
				return;
			do
			{
				if( wcscmp( entry.cFileName, L"." ) == 0 || wcscmp( entry.cFileName, L".." ) == 0 )
					continue;
				const std::wstring path = directory + L"\\" + entry.cFileName;
				if( ( entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0 )
					RemoveDirectoryW( path.c_str() );
				else
					DeleteFileW( path.c_str() );
			} while( FindNextFileW( find.value, &entry ) );
			FindClose( find.value );
			find.value = INVALID_HANDLE_VALUE;
			RemoveDirectoryW( directory.c_str() );
		}
		catch( ... )
		{
			// Cleanup is best-effort; never let allocation failure terminate a completed job.
		}
	}
}
