#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

namespace WhisperDesktop::WavChunk
{
	constexpr std::uint64_t ticksPerSampleFrame = 625; // One 16 kHz sample frame, in 100 ns units.
	constexpr DWORD headerBytes = 44;

	struct FileHandle
	{
		HANDLE value = INVALID_HANDLE_VALUE;
		~FileHandle() { if( value != INVALID_HANDLE_VALUE ) CloseHandle( value ); }
	};

	inline std::uint16_t read16( const unsigned char* value )
	{
		return static_cast<std::uint16_t>( value[0] | ( static_cast<std::uint16_t>( value[1] ) << 8 ) );
	}

	inline std::uint32_t read32( const unsigned char* value )
	{
		return static_cast<std::uint32_t>( value[0] ) |
			( static_cast<std::uint32_t>( value[1] ) << 8 ) |
			( static_cast<std::uint32_t>( value[2] ) << 16 ) |
			( static_cast<std::uint32_t>( value[3] ) << 24 );
	}

	inline void write32( unsigned char* output, std::uint32_t value )
	{
		output[0] = static_cast<unsigned char>( value );
		output[1] = static_cast<unsigned char>( value >> 8 );
		output[2] = static_cast<unsigned char>( value >> 16 );
		output[3] = static_cast<unsigned char>( value >> 24 );
	}

	inline HRESULT inspect( const std::wstring& path, std::uint64_t& sampleFrames,
		std::uint64_t& durationTicks ) noexcept
	{
		sampleFrames = 0;
		durationTicks = 0;
		FileHandle file;
		file.value = CreateFileW( path.c_str(), GENERIC_READ, FILE_SHARE_READ,
			nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr );
		if( file.value == INVALID_HANDLE_VALUE )
			return HRESULT_FROM_WIN32( GetLastError() );

		unsigned char header[ headerBytes ]{};
		DWORD read = 0;
		if( !ReadFile( file.value, header, headerBytes, &read, nullptr ) )
			return HRESULT_FROM_WIN32( GetLastError() );
		if( read != headerBytes || std::memcmp( header, "RIFF", 4 ) != 0 ||
			std::memcmp( header + 8, "WAVE", 4 ) != 0 ||
			std::memcmp( header + 12, "fmt ", 4 ) != 0 ||
			read32( header + 16 ) != 16 || read16( header + 20 ) != 1 ||
			read32( header + 24 ) != 16000 || read16( header + 34 ) != 16 ||
			std::memcmp( header + 36, "data", 4 ) != 0 )
			return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );

		const std::uint16_t channels = read16( header + 22 );
		if( channels != 1 && channels != 2 )
			return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
		const std::uint16_t blockAlign = static_cast<std::uint16_t>( channels * 2 );
		if( read16( header + 32 ) != blockAlign || read32( header + 28 ) != 16000u * blockAlign )
			return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );

		const std::uint32_t dataBytes = read32( header + 40 );
		if( static_cast<std::uint64_t>( read32( header + 4 ) ) !=
			static_cast<std::uint64_t>( dataBytes ) + 36ULL )
			return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
		LARGE_INTEGER fileSize{};
		if( !GetFileSizeEx( file.value, &fileSize ) )
			return HRESULT_FROM_WIN32( GetLastError() );
		if( dataBytes == 0 || dataBytes % blockAlign != 0 ||
			fileSize.QuadPart != static_cast<LONGLONG>( headerBytes ) + dataBytes )
			return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );

		sampleFrames = dataBytes / blockAlign;
		if( sampleFrames > ( std::numeric_limits<std::uint64_t>::max )() / ticksPerSampleFrame )
			return HRESULT_FROM_WIN32( ERROR_ARITHMETIC_OVERFLOW );
		durationTicks = sampleFrames * ticksPerSampleFrame;
		return S_OK;
	}

	inline HRESULT writeSlice( const std::wstring& sourcePath, const std::wstring& destinationPath,
		std::uint64_t beginFrame, std::uint64_t endFrame ) noexcept
	{
		if( endFrame <= beginFrame )
			return E_INVALIDARG;

		std::uint64_t totalFrames = 0, duration = 0;
		HRESULT hr = inspect( sourcePath, totalFrames, duration );
		if( FAILED( hr ) )
			return hr;
		if( beginFrame >= totalFrames || endFrame > totalFrames )
			return E_INVALIDARG;

		FileHandle source, destination;
		source.value = CreateFileW( sourcePath.c_str(), GENERIC_READ, FILE_SHARE_READ,
			nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr );
		if( source.value == INVALID_HANDLE_VALUE )
			return HRESULT_FROM_WIN32( GetLastError() );
		destination.value = CreateFileW( destinationPath.c_str(), GENERIC_WRITE, 0,
			nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr );
		if( destination.value == INVALID_HANDLE_VALUE )
			return HRESULT_FROM_WIN32( GetLastError() );

		unsigned char header[ headerBytes ]{};
		DWORD read = 0;
		if( !ReadFile( source.value, header, headerBytes, &read, nullptr ) )
			return HRESULT_FROM_WIN32( GetLastError() );
		if( read != headerBytes )
			return HRESULT_FROM_WIN32( ERROR_HANDLE_EOF );

		const std::uint32_t blockAlign = read16( header + 32 );
		const std::uint64_t frameCount = endFrame - beginFrame;
		if( frameCount > ( ( std::numeric_limits<std::uint32_t>::max )() - 36u ) / blockAlign )
			return E_INVALIDARG;
		const std::uint32_t dataBytes = static_cast<std::uint32_t>( frameCount * blockAlign );
		write32( header + 4, 36u + dataBytes );
		write32( header + 40, dataBytes );

		DWORD written = 0;
		if( !WriteFile( destination.value, header, headerBytes, &written, nullptr ) )
			return HRESULT_FROM_WIN32( GetLastError() );
		if( written != headerBytes )
			return HRESULT_FROM_WIN32( ERROR_WRITE_FAULT );

		LARGE_INTEGER offset{};
		offset.QuadPart = static_cast<LONGLONG>( headerBytes + beginFrame * blockAlign );
		if( !SetFilePointerEx( source.value, offset, nullptr, FILE_BEGIN ) )
			return HRESULT_FROM_WIN32( GetLastError() );

		std::vector<unsigned char> buffer;
		try { buffer.resize( 1u << 20 ); }
		catch( ... ) { return E_OUTOFMEMORY; }
		std::uint64_t remaining = dataBytes;
		while( remaining != 0 )
		{
			const DWORD requested = static_cast<DWORD>( std::min<std::uint64_t>( remaining, buffer.size() ) );
			read = written = 0;
			if( !ReadFile( source.value, buffer.data(), requested, &read, nullptr ) )
				return HRESULT_FROM_WIN32( GetLastError() );
			if( read != requested )
				return HRESULT_FROM_WIN32( ERROR_HANDLE_EOF );
			if( !WriteFile( destination.value, buffer.data(), read, &written, nullptr ) )
				return HRESULT_FROM_WIN32( GetLastError() );
			if( written != read )
				return HRESULT_FROM_WIN32( ERROR_WRITE_FAULT );
			remaining -= written;
		}
		if( !FlushFileBuffers( destination.value ) )
			return HRESULT_FROM_WIN32( GetLastError() );
		return S_OK;
	}
}
