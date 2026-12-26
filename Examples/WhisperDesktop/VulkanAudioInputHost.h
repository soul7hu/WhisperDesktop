#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <objbase.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <atlcom.h>
#include <atlfile.h>
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <functional>
#include <iterator>
#include <new>
#include <string>
#include <vector>
#include "ManagementLayer.h"
#include "VulkanCli.h"

#pragma comment(lib, "Ole32.lib")
#pragma comment(lib, "Mfplat.lib")
#pragma comment(lib, "Mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")

namespace WhisperDesktop { namespace VulkanAudioInput
{
	inline void removeDirectoryTree( const std::wstring& directory ) noexcept
	{
		if( directory.empty() )
			return;
		HANDLE search = INVALID_HANDLE_VALUE;
		try
		{
			WIN32_FIND_DATAW entry{};
			const std::wstring pattern = directory + L"\\*";
			search = FindFirstFileW( pattern.c_str(), &entry );
			if( search != INVALID_HANDLE_VALUE )
			{
				try
				{
					do
					{
						if( std::wcscmp( entry.cFileName, L"." ) == 0 ||
							std::wcscmp( entry.cFileName, L".." ) == 0 )
							continue;
						const std::wstring child = directory + L"\\" + entry.cFileName;
						if( ( entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0 )
						{
							if( ( entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT ) != 0 )
								RemoveDirectoryW( child.c_str() );
							else
								removeDirectoryTree( child );
						}
						else
							DeleteFileW( child.c_str() );
					} while( FindNextFileW( search, &entry ) );
				}
				catch( ... ) { }
				FindClose( search );
				search = INVALID_HANDLE_VALUE;
			}
		}
		catch( ... )
		{
			if( search != INVALID_HANDLE_VALUE )
				FindClose( search );
		}
		RemoveDirectoryW( directory.c_str() );
	}
	class Workspace final
	{
		std::wstring directory_;
	public:
		Workspace() = default;
		Workspace( const Workspace& ) = delete;
		Workspace& operator=( const Workspace& ) = delete;
		Workspace( Workspace&& other ) noexcept : directory_( std::move( other.directory_ ) )
		{
			other.directory_.clear();
		}
		Workspace& operator=( Workspace&& other ) noexcept
		{
			if( this != &other )
			{
				cleanup();
				directory_ = std::move( other.directory_ );
				other.directory_.clear();
			}
			return *this;
		}
		~Workspace() { cleanup(); }

		HRESULT create()
		{
			try
			{
			if( !directory_.empty() )
				return S_FALSE;
			wchar_t tempPath[MAX_PATH + 1]{};
			const DWORD capacity = static_cast<DWORD>( std::size( tempPath ) );
			const DWORD length = GetTempPathW( capacity, tempPath );
			if( length == 0 )
				return HRESULT_FROM_WIN32( GetLastError() );
			if( length >= capacity )
				return HRESULT_FROM_WIN32( ERROR_INSUFFICIENT_BUFFER );
			std::wstring root( tempPath, length );
			if( !root.empty() && root.back() != L'\\' && root.back() != L'/' )
				root.push_back( L'\\' );
			for( unsigned attempt = 0; attempt < 8; ++attempt )
			{
				GUID id{};
				const HRESULT guidHr = CoCreateGuid( &id );
				if( FAILED( guidHr ) )
					return guidHr;
				wchar_t text[40]{};
				if( StringFromGUID2( id, text, static_cast<int>( std::size( text ) ) ) == 0 )
					return E_FAIL;
				std::wstring candidate = root + L"WhisperDesktop-vulkan-" + text;
				if( CreateDirectoryW( candidate.c_str(), nullptr ) )
				{
					directory_ = std::move( candidate );
					return S_OK;
				}
				const DWORD error = GetLastError();
				if( error != ERROR_ALREADY_EXISTS )
					return HRESULT_FROM_WIN32( error );
			}
			return HRESULT_FROM_WIN32( ERROR_ALREADY_EXISTS );
			}
			catch( const std::bad_alloc& ) { return E_OUTOFMEMORY; }
			catch( ... ) { return E_FAIL; }
		}

		bool valid() const noexcept { return !directory_.empty(); }
		const std::wstring& path() const noexcept { return directory_; }
		std::wstring file( const wchar_t* name ) const
		{
			return directory_.empty() ? std::wstring{} : directory_ + L"\\" + name;
		}
		void cleanup() noexcept
		{
			if( !directory_.empty() )
			{
				removeDirectoryTree( directory_ );
				directory_.clear();
			}
		}
	};

	class Host final
	{
		static HRESULT writeHeader( CAtlFile& file, std::uint32_t dataBytes )
		{
			const std::vector<std::uint8_t> header = VulkanCli::wavHeader( dataBytes );
			return file.Write( header.data(), static_cast<DWORD>( header.size() ) );
		}

	public:
		static HRESULT writeWavFromPcm( const std::wstring& path,
			const float* samples, std::size_t count,
			const CancellationToken& cancellation = CancellationToken{},
			const std::function<void( double )>& onProgress = std::function<void( double )>{} ) noexcept
		{
			if( cancellation.requested() )
				return HRESULT_FROM_WIN32( ERROR_CANCELLED );
			if( count != 0 && samples == nullptr )
				return E_POINTER;
			if( count > ( UINT32_MAX - 64u ) / 2u )
				return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
			try
			{
				CAtlFile file;
				HRESULT hr = file.Create( path.c_str(), GENERIC_WRITE, 0, CREATE_ALWAYS );
				if( FAILED( hr ) ) return hr;
				const std::uint32_t dataBytes = static_cast<std::uint32_t>( count * 2u );
				hr = writeHeader( file, dataBytes );
				if( FAILED( hr ) ) return hr;
				std::vector<std::int16_t> chunk( 1u << 16 );
				for( std::size_t done = 0; done < count; )
				{
					if( cancellation.requested() )
						return HRESULT_FROM_WIN32( ERROR_CANCELLED );
					const std::size_t n = std::min( chunk.size(), count - done );
					VulkanCli::floatToPcm16( samples + done, n, chunk.data() );
					hr = file.Write( chunk.data(), static_cast<DWORD>( n * sizeof( std::int16_t ) ) );
					if( FAILED( hr ) ) return hr;
					done += n;
					if( onProgress ) onProgress( static_cast<double>( done ) / static_cast<double>( count ) );
				}
				if( cancellation.requested() )
					return HRESULT_FROM_WIN32( ERROR_CANCELLED );
				if( count == 0 && onProgress ) onProgress( 1.0 );
				return file.Flush();
			}
			catch( const std::bad_alloc& ) { return E_OUTOFMEMORY; }
			catch( ... ) { return E_FAIL; }
		}

		static HRESULT writeWavFromSourceReader( const std::wstring& path,
			IMFSourceReader* sourceReader, const CancellationToken& cancellation,
			std::int64_t durationTicks, const std::function<void( double )>& onProgress = {} ) noexcept
		{
			if( sourceReader == nullptr ) return E_POINTER;
			if( cancellation.requested() ) return HRESULT_FROM_WIN32( ERROR_CANCELLED );
			try
			{
				CComPtr<IMFSourceReader> reader;
				reader = sourceReader;
				HRESULT hr = reader->SetStreamSelection( static_cast<DWORD>( MF_SOURCE_READER_ALL_STREAMS ), FALSE );
				if( FAILED( hr ) ) return hr;
				hr = reader->SetStreamSelection( static_cast<DWORD>( MF_SOURCE_READER_FIRST_AUDIO_STREAM ), TRUE );
				if( FAILED( hr ) ) return hr;

				CComPtr<IMFMediaType> nativeType;
				hr = reader->GetNativeMediaType( static_cast<DWORD>( MF_SOURCE_READER_FIRST_AUDIO_STREAM ),
					static_cast<DWORD>( MF_SOURCE_READER_CURRENT_TYPE_INDEX ), &nativeType );
				if( FAILED( hr ) ) return hr;
				UINT32 nativeChannels = 0;
				hr = nativeType->GetUINT32( MF_MT_AUDIO_NUM_CHANNELS, &nativeChannels );
				if( FAILED( hr ) ) return hr;
				if( nativeChannels == 0 ) return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
				const UINT32 outputChannels = nativeChannels > 1 ? 2u : 1u;

				CComPtr<IMFMediaType> mediaType;
				hr = MFCreateMediaType( &mediaType );
				if( FAILED( hr ) ) return hr;
				hr = mediaType->SetGUID( MF_MT_MAJOR_TYPE, MFMediaType_Audio );
				if( FAILED( hr ) ) return hr;
				hr = mediaType->SetGUID( MF_MT_SUBTYPE, MFAudioFormat_Float );
				if( FAILED( hr ) ) return hr;
				hr = mediaType->SetUINT32( MF_MT_AUDIO_SAMPLES_PER_SECOND, 16000 );
				if( FAILED( hr ) ) return hr;
				hr = mediaType->SetUINT32( MF_MT_AUDIO_NUM_CHANNELS, outputChannels );
				if( FAILED( hr ) ) return hr;
				hr = mediaType->SetUINT32( MF_MT_AUDIO_BLOCK_ALIGNMENT, outputChannels * sizeof( float ) );
				if( FAILED( hr ) ) return hr;
				hr = mediaType->SetUINT32( MF_MT_AUDIO_AVG_BYTES_PER_SECOND, outputChannels * sizeof( float ) * 16000 );
				if( FAILED( hr ) ) return hr;
				hr = mediaType->SetUINT32( MF_MT_AUDIO_BITS_PER_SAMPLE, 32 );
				if( FAILED( hr ) ) return hr;
				hr = mediaType->SetUINT32( MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE );
				if( FAILED( hr ) ) return hr;
				hr = reader->SetCurrentMediaType( static_cast<DWORD>( MF_SOURCE_READER_FIRST_AUDIO_STREAM ), nullptr, mediaType );
				if( FAILED( hr ) ) return hr;

				CAtlFile file;
				hr = file.Create( path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, CREATE_ALWAYS );
				if( FAILED( hr ) ) return hr;
				hr = writeHeader( file, 0 );
				if( FAILED( hr ) ) return hr;

				constexpr std::size_t chunkCapacity = 1u << 16;
				std::vector<std::int16_t> pcm( chunkCapacity );
				std::vector<float> downmix( outputChannels == 2 ? chunkCapacity : 0 );
				std::uint64_t totalSamples = 0, dataBytes = 0, expectedSamples = 0;
				if( durationTicks > 0 )
					expectedSamples = static_cast<std::uint64_t>(
						static_cast<long double>( durationTicks ) * 16000 / 10'000'000.0L );

				while( true )
				{
					if( cancellation.requested() )
						return HRESULT_FROM_WIN32( ERROR_CANCELLED );
					DWORD flags = 0;
					CComPtr<IMFSample> sample;
					hr = reader->ReadSample( static_cast<DWORD>( MF_SOURCE_READER_FIRST_AUDIO_STREAM ), 0,
						nullptr, &flags, nullptr, &sample );
					if( FAILED( hr ) ) return hr;

					if( ( flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED ) != 0 )
					{
						CComPtr<IMFMediaType> currentType;
						hr = reader->GetCurrentMediaType( static_cast<DWORD>( MF_SOURCE_READER_FIRST_AUDIO_STREAM ), &currentType );
						if( FAILED( hr ) ) return hr;
						GUID major{}, subtype{};
						UINT32 rate = 0, channels = 0;
						hr = currentType->GetGUID( MF_MT_MAJOR_TYPE, &major ); if( FAILED( hr ) ) return hr;
						hr = currentType->GetGUID( MF_MT_SUBTYPE, &subtype ); if( FAILED( hr ) ) return hr;
						hr = currentType->GetUINT32( MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate ); if( FAILED( hr ) ) return hr;
						hr = currentType->GetUINT32( MF_MT_AUDIO_NUM_CHANNELS, &channels ); if( FAILED( hr ) ) return hr;
						if( major != MFMediaType_Audio || subtype != MFAudioFormat_Float ||
							rate != 16000 || channels != outputChannels )
							return E_UNEXPECTED;
					}
					if( ( flags & MF_SOURCE_READERF_ENDOFSTREAM ) != 0 )
						break;
					if( !sample )
						continue;

					CComPtr<IMFMediaBuffer> buffer;
					hr = sample->ConvertToContiguousBuffer( &buffer );
					if( FAILED( hr ) ) return hr;
					BYTE* raw = nullptr;
					DWORD byteCount = 0;
					hr = buffer->Lock( &raw, nullptr, &byteCount );
					if( FAILED( hr ) ) return hr;

					HRESULT writeHr = S_OK;
					if( byteCount % ( sizeof( float ) * outputChannels ) != 0 )
						writeHr = E_INVALIDARG;
					else
					{
						const float* input = reinterpret_cast<const float*>( raw );
						const std::size_t sampleCount = byteCount / ( sizeof( float ) * outputChannels );
						for( std::size_t done = 0; done < sampleCount && SUCCEEDED( writeHr ); )
						{
							if( cancellation.requested() )
							{
								writeHr = HRESULT_FROM_WIN32( ERROR_CANCELLED );
								break;
							}
							const std::size_t count = std::min( chunkCapacity, sampleCount - done );
							if( dataBytes > UINT32_MAX - 36ull ||
								count > ( UINT32_MAX - 36ull - dataBytes ) / sizeof( std::int16_t ) )
							{
								writeHr = HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
								break;
							}
							if( outputChannels == 1 )
								VulkanCli::floatToPcm16( input + done, count, pcm.data() );
							else
							{
								for( std::size_t i = 0; i < count; ++i )
									downmix[i] = ( input[( done + i ) * 2] + input[( done + i ) * 2 + 1] ) * 0.5f;
								VulkanCli::floatToPcm16( downmix.data(), count, pcm.data() );
							}
							writeHr = file.Write( pcm.data(), static_cast<DWORD>( count * sizeof( std::int16_t ) ) );
							if( SUCCEEDED( writeHr ) )
							{
								dataBytes += count * sizeof( std::int16_t );
								totalSamples += count;
								done += count;
							}
						}
					}
					const HRESULT unlockHr = buffer->Unlock();
					if( FAILED( writeHr ) ) return writeHr;
					if( FAILED( unlockHr ) ) return unlockHr;
					if( expectedSamples != 0 && onProgress )
						onProgress( std::min( 1.0, static_cast<double>( totalSamples ) /
							static_cast<double>( expectedSamples ) ) );
				}

				hr = file.Seek( 0, FILE_BEGIN );
				if( FAILED( hr ) ) return hr;
				hr = writeHeader( file, static_cast<std::uint32_t>( dataBytes ) );
				if( FAILED( hr ) ) return hr;
				if( onProgress ) onProgress( 1.0 );
				return file.Flush();
			}
			catch( const std::bad_alloc& ) { return E_OUTOFMEMORY; }
			catch( ... ) { return E_FAIL; }
		}

		static HRESULT readWavSamples( const std::wstring& path, std::vector<float>& samples,
			const CancellationToken& cancellation = CancellationToken{},
			const std::function<void( double )>& onProgress = std::function<void( double )>{} ) noexcept
		{
			if( cancellation.requested() )
			{
				samples.clear();
				return HRESULT_FROM_WIN32( ERROR_CANCELLED );
			}
			try
			{
				CAtlFile file;
				HRESULT hr = file.Create( path.c_str(), GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING );
				if( FAILED( hr ) ) return hr;
				ULONGLONG size = 0;
				hr = file.GetSize( size );
				if( FAILED( hr ) ) return hr;
				if( size <= 44 || size > 4ull * 1024 * 1024 * 1024 )
					return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
				const std::size_t count = static_cast<std::size_t>( ( size - 44 ) / 2 );
				samples.resize( count );
				hr = file.Seek( 44, FILE_BEGIN );
				if( FAILED( hr ) ) return hr;
				std::vector<std::int16_t> chunk( 1u << 16 );
				for( std::size_t done = 0; done < count; )
				{
					if( cancellation.requested() )
					{
						samples.clear();
						return HRESULT_FROM_WIN32( ERROR_CANCELLED );
					}
					const std::size_t n = std::min( chunk.size(), count - done );
					DWORD got = 0;
					hr = file.Read( chunk.data(), static_cast<DWORD>( n * sizeof( std::int16_t ) ), got );
					if( FAILED( hr ) ) return hr;
					if( got != n * sizeof( std::int16_t ) )
						return HRESULT_FROM_WIN32( ERROR_HANDLE_EOF );
					for( std::size_t i = 0; i < n; ++i )
						samples[done + i] = static_cast<float>( chunk[i] ) / 32768.0f;
					done += n;
					if( onProgress ) onProgress( static_cast<double>( done ) / static_cast<double>( count ) );
				}
				if( cancellation.requested() )
				{
					samples.clear();
					return HRESULT_FROM_WIN32( ERROR_CANCELLED );
				}
				if( count == 0 && onProgress ) onProgress( 1.0 );
				return S_OK;
			}
			catch( const std::bad_alloc& ) { samples.clear(); return E_OUTOFMEMORY; }
			catch( ... ) { samples.clear(); return E_FAIL; }
		}
	};
} }
