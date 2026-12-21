#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <string>
#include <vector>
#include <cstdint>
#include <limits>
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

	inline HRESULT sha256File( const std::wstring& path, std::string& result ) noexcept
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
}
