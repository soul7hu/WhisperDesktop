#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <limits>
#include <string>
#include <vector>
#include "VulkanCli.h"

namespace WhisperDesktop::AudioReviewStorage
{
	constexpr std::uint64_t ticksPerSample = 625; // 16 kHz, 100 ns media ticks.

	struct FileHandle
	{
		HANDLE value = INVALID_HANDLE_VALUE;
		~FileHandle() { if( value != INVALID_HANDLE_VALUE ) CloseHandle( value ); }
		void close() noexcept
		{
			if( value != INVALID_HANDLE_VALUE )
			{
				CloseHandle( value );
				value = INVALID_HANDLE_VALUE;
			}
		}
	};

	inline HRESULT ensureFolder( std::uint64_t jobId, std::wstring& folder ) noexcept
	{
		folder.clear();
		try
		{
			std::vector<wchar_t> buffer( 32768 );
			const DWORD length = GetTempPathW( static_cast<DWORD>( buffer.size() ), buffer.data() );
			if( length == 0 || length >= buffer.size() )
				return HRESULT_FROM_WIN32( GetLastError() );
			folder.assign( buffer.data(), length );
			// Unpredictable per-job name: pid+tick can be pre-created by another
			// user to deny the review folder (fail-closed), a GUID cannot.
			GUID guid{};
			if( FAILED( CoCreateGuid( &guid ) ) ) { folder.clear(); return E_FAIL; }
			wchar_t guidText[ 40 ] = {};
			if( StringFromGUID2( guid, guidText, (int)_countof( guidText ) ) <= 0 ) { folder.clear(); return E_FAIL; }
			folder += L"WhisperDesktopReview-" + std::to_wstring( jobId ) + L"-" + std::wstring( guidText );
			if( CreateDirectoryW( folder.c_str(), nullptr ) )
				return S_OK;
			const DWORD finalError = GetLastError();
			folder.clear();
			return finalError ? HRESULT_FROM_WIN32( finalError ) : E_FAIL;
		}
		catch( ... )
		{
			folder.clear();
			return E_OUTOFMEMORY;
		}
	}

	inline HRESULT writeClip( const std::wstring& folder, const std::wstring& fileName,
		const float* pcm, std::size_t sampleCount, std::uint64_t beginTicks,
		std::uint64_t endTicks, std::wstring& outputPath ) noexcept
	{
		outputPath.clear();
		if( folder.empty() || fileName.empty() || pcm == nullptr || sampleCount == 0 ||
			endTicks <= beginTicks )
			return E_INVALIDARG;
		try
		{
			std::uint64_t begin = beginTicks / ticksPerSample;
			std::uint64_t end = endTicks / ticksPerSample;
			if( endTicks % ticksPerSample )
				++end;
			begin = std::min<std::uint64_t>( begin, sampleCount );
			end = std::min<std::uint64_t>( end, sampleCount );
			if( end <= begin || end - begin > 60ULL * 16000ULL )
				return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );

			const std::uint64_t frames = end - begin;
			const std::uint64_t byteCount = frames * sizeof( std::int16_t );
			if( byteCount > ( std::numeric_limits<std::uint32_t>::max )() - 36 )
				return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );

			std::vector<std::int16_t> samples( static_cast<std::size_t>( frames ) );
			VulkanCli::floatToPcm16( pcm + static_cast<std::size_t>( begin ),
				static_cast<std::size_t>( frames ), samples.data() );
			const auto header = VulkanCli::wavHeader( static_cast<std::uint32_t>( byteCount ) );
			if( header.size() != 44 )
				return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );

			outputPath = folder + L"\\" + fileName;
			FileHandle file;
			file.value = CreateFileW( outputPath.c_str(), GENERIC_WRITE, 0, nullptr,
				CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_WRITE_THROUGH, nullptr );
			if( file.value == INVALID_HANDLE_VALUE )
			{
				const HRESULT hr = HRESULT_FROM_WIN32( GetLastError() );
				outputPath.clear();
				return hr;
			}
			auto fail = [&]( HRESULT hr ) -> HRESULT
			{
				file.close();
				DeleteFileW( outputPath.c_str() );
				outputPath.clear();
				return hr;
			};

			DWORD written = 0;
			if( !WriteFile( file.value, header.data(), static_cast<DWORD>( header.size() ), &written, nullptr ) )
				return fail( HRESULT_FROM_WIN32( GetLastError() ) );
			if( written != header.size() )
				return fail( HRESULT_FROM_WIN32( ERROR_WRITE_FAULT ) );

			const DWORD dataBytes = static_cast<DWORD>( byteCount );
			written = 0;
			if( !WriteFile( file.value, samples.data(), dataBytes, &written, nullptr ) )
				return fail( HRESULT_FROM_WIN32( GetLastError() ) );
			if( written != dataBytes )
				return fail( HRESULT_FROM_WIN32( ERROR_WRITE_FAULT ) );
			if( !FlushFileBuffers( file.value ) )
				return fail( HRESULT_FROM_WIN32( GetLastError() ) );
			file.close();
			return S_OK;
		}
		catch( ... )
		{
			if( !outputPath.empty() )
				DeleteFileW( outputPath.c_str() );
			outputPath.clear();
			return E_OUTOFMEMORY;
		}
	}

	inline void removeFolder( const std::wstring& folder ) noexcept
	{
		if( folder.empty() )
			return;
		WIN32_FIND_DATAW entry{};
		const std::wstring pattern = folder + L"\\*";
		HANDLE search = FindFirstFileW( pattern.c_str(), &entry );
		if( search != INVALID_HANDLE_VALUE )
		{
			do
			{
				if( wcscmp( entry.cFileName, L"." ) == 0 ||
					wcscmp( entry.cFileName, L".." ) == 0 )
					continue;
				const std::wstring child = folder + L"\\" + entry.cFileName;
				if( ( entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0 )
					RemoveDirectoryW( child.c_str() );
				else
					DeleteFileW( child.c_str() );
			} while( FindNextFileW( search, &entry ) );
			FindClose( search );
		}
		RemoveDirectoryW( folder.c_str() );
	}
}
