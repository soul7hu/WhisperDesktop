#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <atomic>
#include <bcrypt.h>
#include <algorithm>
#include <string>
#include <vector>
#include <cstdint>
#include <limits>
#include <map>
#include <mutex>
#pragma comment(lib, "bcrypt.lib")

namespace WhisperDesktop::WindowsFileHash
{
	struct Resources
	{
		BCRYPT_ALG_HANDLE algorithm = nullptr;
		BCRYPT_HASH_HANDLE hash = nullptr;
		HANDLE file = INVALID_HANDLE_VALUE;
		~Resources()
		{
			if( file != INVALID_HANDLE_VALUE ) CloseHandle( file );
			if( hash ) BCryptDestroyHash( hash );
			if( algorithm ) BCryptCloseAlgorithmProvider( algorithm, 0 );
		}
	};
	// Stable file identity used to key verified runtime digests. ChangeTime
	// catches in-place edits that preserve file ID and size when the filesystem
	// exposes it. Filesystems without ChangeTime fall back to hashing each time.
	struct FileIdentity
	{
		DWORD volumeSerialNumber = 0;
		DWORD fileIndexHigh = 0;
		DWORD fileIndexLow = 0;
		DWORD fileSizeHigh = 0;
		DWORD fileSizeLow = 0;
		DWORD attributes = 0;
		LARGE_INTEGER creationTime{};
		LARGE_INTEGER lastWriteTime{};
		LARGE_INTEGER changeTime{};
		bool valid = false;

		bool sameStableIdentity( const FileIdentity& other ) const noexcept
		{
			return valid && other.valid && volumeSerialNumber == other.volumeSerialNumber &&
				fileIndexHigh == other.fileIndexHigh && fileIndexLow == other.fileIndexLow &&
				fileSizeHigh == other.fileSizeHigh && fileSizeLow == other.fileSizeLow &&
				attributes == other.attributes && creationTime.QuadPart == other.creationTime.QuadPart &&
				lastWriteTime.QuadPart == other.lastWriteTime.QuadPart;
		}
		bool operator==( const FileIdentity& other ) const noexcept
		{
			return sameStableIdentity( other ) && changeTime.QuadPart == other.changeTime.QuadPart;
		}
	};

	inline bool getFileIdentity( HANDLE file, FileIdentity& identity ) noexcept
	{
		identity = {};
		if( file == nullptr || file == INVALID_HANDLE_VALUE ) return false;
		BY_HANDLE_FILE_INFORMATION info{};
		if( !GetFileInformationByHandle( file, &info ) ) return false;
		FILE_BASIC_INFO basic{};
		identity.volumeSerialNumber = info.dwVolumeSerialNumber;
		identity.fileIndexHigh = info.nFileIndexHigh;
		identity.fileIndexLow = info.nFileIndexLow;
		identity.fileSizeHigh = info.nFileSizeHigh;
		identity.fileSizeLow = info.nFileSizeLow;
		identity.attributes = info.dwFileAttributes;
		if( GetFileInformationByHandleEx( file, FileBasicInfo, &basic, sizeof( basic ) ) )
		{
			identity.creationTime = basic.CreationTime;
			identity.lastWriteTime = basic.LastWriteTime;
			identity.changeTime = basic.ChangeTime;
		}
		else
		{
			identity.creationTime.HighPart = static_cast<LONG>( info.ftCreationTime.dwHighDateTime );
			identity.creationTime.LowPart = info.ftCreationTime.dwLowDateTime;
			identity.lastWriteTime.HighPart = static_cast<LONG>( info.ftLastWriteTime.dwHighDateTime );
			identity.lastWriteTime.LowPart = info.ftLastWriteTime.dwLowDateTime;
			identity.changeTime.QuadPart = 0;
		}
		identity.valid = true;
		return true;
	}


	inline HRESULT openRegularFileWithSharing( const std::wstring& path, HANDLE& file, DWORD shareMode ) noexcept
	{
		file = INVALID_HANDLE_VALUE;
		if( path.empty() ) return E_INVALIDARG;
		file = CreateFileW( path.c_str(), GENERIC_READ, shareMode, nullptr,
			OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr );
		if( file == INVALID_HANDLE_VALUE )
			return HRESULT_FROM_WIN32( GetLastError() );
		BY_HANDLE_FILE_INFORMATION info{};
		if( !GetFileInformationByHandle( file, &info ) )
		{
			const HRESULT hr = HRESULT_FROM_WIN32( GetLastError() );
			CloseHandle( file );
			file = INVALID_HANDLE_VALUE;
			return hr;
		}
		if( GetFileType( file ) != FILE_TYPE_DISK ||
			( info.dwFileAttributes & ( FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT ) ) != 0 )
		{
			CloseHandle( file );
			file = INVALID_HANDLE_VALUE;
			return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
		}
		return S_OK;
	}

	// Normal model-store handles deny both writes and deletes so verified model
	// files remain pinned for the duration of their use.
	inline HRESULT openRegularFileForRead( const std::wstring& path, HANDLE& file ) noexcept
	{
		return openRegularFileWithSharing( path, file, FILE_SHARE_READ );
	}

	// Runtime staging may need to create a hard link. It still denies writes,
	// but permits source-path deletion/replacement; the staged path is separately
	// SHA-256 verified and then pinned with openRegularFileForRead.
	inline HRESULT openRegularFileForStaging( const std::wstring& path, HANDLE& file ) noexcept
	{
		return openRegularFileWithSharing( path, file, FILE_SHARE_READ | FILE_SHARE_DELETE );
	}

	inline HRESULT sha256FileHandle( HANDLE file, std::string& result,
		const std::atomic<bool>* cancellation = nullptr ) noexcept
	{
		result.clear();
		if( file == nullptr || file == INVALID_HANDLE_VALUE ) return E_HANDLE;
		LARGE_INTEGER zero{}, originalPosition{};
		if( !SetFilePointerEx( file, zero, &originalPosition, FILE_CURRENT ) )
			return HRESULT_FROM_WIN32( GetLastError() );
		struct RestorePosition
		{
			HANDLE file;
			LARGE_INTEGER position;
			~RestorePosition() { SetFilePointerEx( file, position, nullptr, FILE_BEGIN ); }
		} restore{ file, originalPosition };
		if( !SetFilePointerEx( file, zero, nullptr, FILE_BEGIN ) )
			return HRESULT_FROM_WIN32( GetLastError() );

		struct HashHandles
		{
			BCRYPT_ALG_HANDLE algorithm = nullptr;
			BCRYPT_HASH_HANDLE hash = nullptr;
			~HashHandles()
			{
				if( hash ) BCryptDestroyHash( hash );
				if( algorithm ) BCryptCloseAlgorithmProvider( algorithm, 0 );
			}
		} handles;
		try
		{
			NTSTATUS status = BCryptOpenAlgorithmProvider( &handles.algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0 );
			if( status < 0 ) return HRESULT_FROM_WIN32( ERROR_FUNCTION_FAILED );
			DWORD objectLength = 0, hashLength = 0, bytes = 0;
			status = BCryptGetProperty( handles.algorithm, BCRYPT_OBJECT_LENGTH,
				reinterpret_cast<PUCHAR>( &objectLength ), sizeof( objectLength ), &bytes, 0 );
			if( status < 0 || bytes != sizeof( objectLength ) )
				return HRESULT_FROM_WIN32( ERROR_FUNCTION_FAILED );
			status = BCryptGetProperty( handles.algorithm, BCRYPT_HASH_LENGTH,
				reinterpret_cast<PUCHAR>( &hashLength ), sizeof( hashLength ), &bytes, 0 );
			if( status < 0 || bytes != sizeof( hashLength ) || hashLength != 32 )
				return HRESULT_FROM_WIN32( ERROR_FUNCTION_FAILED );
			std::vector<UCHAR> object( objectLength ), digest( hashLength );
			status = BCryptCreateHash( handles.algorithm, &handles.hash, object.data(), objectLength, nullptr, 0, 0 );
			if( status < 0 ) return HRESULT_FROM_WIN32( ERROR_FUNCTION_FAILED );
			std::vector<UCHAR> buffer( 1u << 20 );
			for( ;; )
			{
				if( cancellation != nullptr && cancellation->load( std::memory_order_acquire ) )
					return HRESULT_FROM_WIN32( ERROR_CANCELLED );
				DWORD read = 0;
				if( !ReadFile( file, buffer.data(), static_cast<DWORD>( buffer.size() ), &read, nullptr ) )
					return HRESULT_FROM_WIN32( GetLastError() );
				if( read == 0 ) break;
				status = BCryptHashData( handles.hash, buffer.data(), read, 0 );
				if( status < 0 ) return HRESULT_FROM_WIN32( ERROR_FUNCTION_FAILED );
			}
			status = BCryptFinishHash( handles.hash, digest.data(), hashLength, 0 );
			if( status < 0 ) return HRESULT_FROM_WIN32( ERROR_FUNCTION_FAILED );
			static constexpr char hex[] = "0123456789abcdef";
			result.reserve( hashLength * 2 );
			for( UCHAR value : digest )
			{
				result.push_back( hex[ value >> 4 ] );
				result.push_back( hex[ value & 15 ] );
			}
			return S_OK;
		}
		catch( ... )
		{
			result.clear();
			return E_OUTOFMEMORY;
		}
	}

	inline HRESULT sha256File( const std::wstring& path, std::string& result, const std::atomic<bool>* cancellation = nullptr ) noexcept
	{
		result.clear();
		Resources resources;
		try
		{
			NTSTATUS status = BCryptOpenAlgorithmProvider(&resources.algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0);
			if( status < 0 ) return HRESULT_FROM_WIN32(ERROR_FUNCTION_FAILED);
			DWORD objectLength = 0, hashLength = 0, bytes = 0;
			status = BCryptGetProperty(resources.algorithm, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&objectLength), sizeof(objectLength), &bytes, 0);
			if( status < 0 || bytes != sizeof(objectLength) ) return HRESULT_FROM_WIN32(ERROR_FUNCTION_FAILED);
			status = BCryptGetProperty(resources.algorithm, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&hashLength), sizeof(hashLength), &bytes, 0);
			if( status < 0 || bytes != sizeof(hashLength) || hashLength != 32 ) return HRESULT_FROM_WIN32(ERROR_FUNCTION_FAILED);
			std::vector<UCHAR> object(objectLength), digest(hashLength);
			status = BCryptCreateHash(resources.algorithm, &resources.hash, object.data(), objectLength, nullptr, 0, 0);
			if( status < 0 ) return HRESULT_FROM_WIN32(ERROR_FUNCTION_FAILED);
			resources.file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
				OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
			if( resources.file == INVALID_HANDLE_VALUE ) return HRESULT_FROM_WIN32(GetLastError());
			std::vector<UCHAR> buffer(1u << 20);
			for( ;; )
			{
				if( cancellation != nullptr && cancellation->load( std::memory_order_acquire ) )
					return HRESULT_FROM_WIN32(ERROR_CANCELLED);
				DWORD read = 0;
				if( !ReadFile(resources.file, buffer.data(), static_cast<DWORD>(buffer.size()), &read, nullptr) )
					return HRESULT_FROM_WIN32(GetLastError());
				if( read == 0 ) break;
				status = BCryptHashData(resources.hash, buffer.data(), read, 0);
				if( status < 0 ) return HRESULT_FROM_WIN32(ERROR_FUNCTION_FAILED);
			}
			status = BCryptFinishHash(resources.hash, digest.data(), hashLength, 0);
			if( status < 0 ) return HRESULT_FROM_WIN32(ERROR_FUNCTION_FAILED);
			static constexpr char hex[] = "0123456789abcdef";
			result.reserve(hashLength * 2);
			for( UCHAR value : digest )
			{
				result.push_back(hex[value >> 4]);
				result.push_back(hex[value & 15]);
			}
			return S_OK;
		}
		catch( ... ) { result.clear(); return E_OUTOFMEMORY; }
	}

	inline HRESULT toUtf8( const std::wstring& value, std::string& result ) noexcept
	{
		result.clear();
		if( value.empty() )
			return S_OK;
		if( value.size() > static_cast<std::size_t>( ( std::numeric_limits<int>::max )() ) )
			return E_INVALIDARG;
		const int length = static_cast<int>( value.size() );
		const int required = WideCharToMultiByte( CP_UTF8, WC_ERR_INVALID_CHARS,
			value.data(), length, nullptr, 0, nullptr, nullptr );
		if( required <= 0 )
			return HRESULT_FROM_WIN32( GetLastError() );
		try
		{
			result.resize( static_cast<std::size_t>( required ) );
			if( WideCharToMultiByte( CP_UTF8, WC_ERR_INVALID_CHARS,
				value.data(), length, result.data(), required, nullptr, nullptr ) != required )
			{
				result.clear();
				return HRESULT_FROM_WIN32( GetLastError() );
			}
			return S_OK;
		}
		catch( ... )
		{
			result.clear();
			return E_OUTOFMEMORY;
		}
	}

	// Hash a deterministic UTF-8 identity record without creating a temporary file.
	// Used to bind a resolved runtime/plugin closure to chunk-resume identity.
	inline HRESULT sha256Text( const std::string& value, std::string& result ) noexcept
	{
		result.clear();
		BCRYPT_ALG_HANDLE algorithm = nullptr;
		BCRYPT_HASH_HANDLE hash = nullptr;
		try
		{
			NTSTATUS status = BCryptOpenAlgorithmProvider( &algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0 );
			if( status < 0 ) return HRESULT_FROM_WIN32( ERROR_FUNCTION_FAILED );
			DWORD objectLength = 0, hashLength = 0, bytes = 0;
			status = BCryptGetProperty( algorithm, BCRYPT_OBJECT_LENGTH,
				reinterpret_cast<PUCHAR>( &objectLength ), sizeof( objectLength ), &bytes, 0 );
			if( status < 0 || bytes != sizeof( objectLength ) )
			{
				BCryptCloseAlgorithmProvider( algorithm, 0 );
				return HRESULT_FROM_WIN32( ERROR_FUNCTION_FAILED );
			}
			status = BCryptGetProperty( algorithm, BCRYPT_HASH_LENGTH,
				reinterpret_cast<PUCHAR>( &hashLength ), sizeof( hashLength ), &bytes, 0 );
			if( status < 0 || bytes != sizeof( hashLength ) || hashLength != 32 )
			{
				BCryptCloseAlgorithmProvider( algorithm, 0 );
				return HRESULT_FROM_WIN32( ERROR_FUNCTION_FAILED );
			}
			std::vector<UCHAR> object( objectLength ), digest( hashLength );
			status = BCryptCreateHash( algorithm, &hash, object.data(), objectLength, nullptr, 0, 0 );
			if( status < 0 )
			{
				BCryptCloseAlgorithmProvider( algorithm, 0 );
				return HRESULT_FROM_WIN32( ERROR_FUNCTION_FAILED );
			}
			std::size_t offset = 0;
			while( offset < value.size() )
			{
				const ULONG count = static_cast<ULONG>( ( std::min )( value.size() - offset,
					static_cast<std::size_t>( ( std::numeric_limits<ULONG>::max )() ) ) );
				status = BCryptHashData( hash,
					reinterpret_cast<PUCHAR>( const_cast<char*>( value.data() + offset ) ), count, 0 );
				if( status < 0 )
				{
					BCryptDestroyHash( hash );
					BCryptCloseAlgorithmProvider( algorithm, 0 );
					return HRESULT_FROM_WIN32( ERROR_FUNCTION_FAILED );
				}
				offset += count;
			}
			status = BCryptFinishHash( hash, digest.data(), hashLength, 0 );
			BCryptDestroyHash( hash );
			BCryptCloseAlgorithmProvider( algorithm, 0 );
			if( status < 0 ) return HRESULT_FROM_WIN32( ERROR_FUNCTION_FAILED );
			static constexpr char hex[] = "0123456789abcdef";
			result.reserve( hashLength * 2 );
			for( UCHAR byte : digest )
			{
				result.push_back( hex[ byte >> 4 ] );
				result.push_back( hex[ byte & 15 ] );
			}
			return S_OK;
		}
		catch( ... )
		{
			if( hash ) BCryptDestroyHash( hash );
			if( algorithm ) BCryptCloseAlgorithmProvider( algorithm, 0 );
			result.clear();
			return E_OUTOFMEMORY;
		}
	}


	// Reuse SHA-256 only when the open handle proves the same file object,
	// size, timestamps and NTFS ChangeTime. PE/import/version validation still
	// runs on every resolver scan; this cache avoids rereading unchanged DLLs.
	inline HRESULT sha256FileCached( const std::wstring& path, std::string& result,
		FileIdentity* identityOut = nullptr, const std::atomic<bool>* cancellation = nullptr ) noexcept
	{
		result.clear();
		if( identityOut != nullptr ) *identityOut = {};
		if( cancellation != nullptr && cancellation->load( std::memory_order_acquire ) )
			return HRESULT_FROM_WIN32( ERROR_CANCELLED );
		HANDLE file = INVALID_HANDLE_VALUE;
		HRESULT hr = openRegularFileForRead( path, file );
		if( FAILED( hr ) ) return hr;
		struct CloseFile { HANDLE value; ~CloseFile() { if( value != INVALID_HANDLE_VALUE ) CloseHandle( value ); } } close{ file };
		FileIdentity identity;
		if( !getFileIdentity( file, identity ) )
			return HRESULT_FROM_WIN32( GetLastError() ? GetLastError() : ERROR_INVALID_DATA );
		struct CachedDigest { FileIdentity identity; std::string digest; };
		struct PathLess
		{
			bool operator()( const std::wstring& left, const std::wstring& right ) const noexcept
			{
				return CompareStringOrdinal( left.c_str(), -1, right.c_str(), -1, TRUE ) == CSTR_LESS_THAN;
			}
		};
		static std::mutex cacheMutex;
		static std::map<std::wstring, CachedDigest, PathLess> cache;
		const bool cacheable = identity.changeTime.QuadPart != 0;
		try
		{
			if( cacheable )
			{
				std::lock_guard<std::mutex> lock( cacheMutex );
				auto found = cache.find( path );
				if( found != cache.end() && found->second.identity == identity )
				{
					if( cancellation != nullptr && cancellation->load( std::memory_order_acquire ) )
						return HRESULT_FROM_WIN32( ERROR_CANCELLED );
					result = found->second.digest;
					if( identityOut != nullptr ) *identityOut = identity;
					return S_OK;
				}
			}
			hr = sha256FileHandle( file, result, cancellation );
			if( FAILED( hr ) ) return hr;
			FileIdentity afterHash;
			if( !getFileIdentity( file, afterHash ) || !( afterHash == identity ) )
			{
				result.clear();
				return HRESULT_FROM_WIN32( ERROR_FILE_INVALID );
			}
			if( cacheable )
			{
				std::lock_guard<std::mutex> lock( cacheMutex );
				cache[path] = CachedDigest{ identity, result };
				while( cache.size() > 256 ) cache.erase( cache.begin() );
			}
			if( identityOut != nullptr ) *identityOut = identity;
			return S_OK;
		}
		catch( ... )
		{
			result.clear();
			if( identityOut != nullptr ) *identityOut = {};
			return E_OUTOFMEMORY;
		}
	}

}
