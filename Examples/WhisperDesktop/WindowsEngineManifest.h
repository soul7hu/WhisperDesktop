#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstdint>
#include <string>
#include <vector>
#include "EngineManifest.h"
#include "WindowsFileHash.h"

namespace WhisperDesktop::WindowsEngineManifest
{
	constexpr std::uint64_t maximumManifestBytes = 64ULL * 1024ULL;
	struct ManifestHandle
	{
		HANDLE value = INVALID_HANDLE_VALUE;
		~ManifestHandle() { if( value != INVALID_HANDLE_VALUE ) CloseHandle(value); }
	};

	inline bool verifyOptionalEngine( const std::wstring& directory, const std::wstring& executable,
		const std::string& relativePath, std::wstring& reason ) noexcept
	{
		reason.clear();
		try
		{
			const bool cudaEngine = relativePath == "cuda/whisper-cli.exe" ||
				relativePath == "gguf-cuda/transcribe-cli.exe";
			const std::size_t separator = relativePath.find_last_of( '/' );
			const std::string companionRelative = separator == std::string::npos
				? std::string( "cuda-backend.manifest" )
				: relativePath.substr( 0, separator + 1 ) + "cuda-backend.manifest";
			std::wstring manifestPath = directory;
			if( !manifestPath.empty() && manifestPath.back() != L'\\' ) manifestPath.push_back(L'\\');
			manifestPath += L"engines.manifest";
			ManifestHandle file;
			file.value = CreateFileW(manifestPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
				OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
			if( file.value == INVALID_HANDLE_VALUE )
			{
				const DWORD error = GetLastError();
					if( error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND )
					{
						if( cudaEngine ) reason = L"CUDA executables require a packaged engines.manifest that authenticates both the executable and cuda-backend.manifest";
						return !cudaEngine;
					}
				reason = L"could not open engines.manifest";
				return false;
			}
			LARGE_INTEGER size{};
			if( !GetFileSizeEx(file.value, &size) || size.QuadPart <= 0 ||
				static_cast<std::uint64_t>(size.QuadPart) > maximumManifestBytes )
			{
				reason = L"the engine manifest has an invalid size";
				return false;
			}
			std::string content(static_cast<std::size_t>(size.QuadPart), '\0');
			std::size_t offset = 0;
			while( offset < content.size() )
			{
				DWORD read = 0;
				if( !ReadFile(file.value, content.data() + offset,
					static_cast<DWORD>(content.size() - offset), &read, nullptr) || read == 0 )
				{
					reason = L"could not read the engine manifest";
					return false;
				}
				offset += read;
			}
			std::vector<EngineManifest::Entry> entries;
			if( !EngineManifest::parse(content, entries) )
			{
				reason = L"the engine manifest is invalid";
				return false;
			}
			std::string actualHash;
			if( FAILED(WindowsFileHash::sha256File(executable, actualHash)) )
			{
				reason = L"could not calculate the installed engine's SHA-256 hash";
				return false;
			}
				switch( EngineManifest::verify(entries, relativePath, actualHash) )
			{
				case EngineManifest::Verification::Verified:
					if( !cudaEngine ) return true;
					{
						std::wstring companionPath = directory;
						if( !companionPath.empty() && companionPath.back() != L'\\' ) companionPath.push_back( L'\\' );
						const std::string relativeDirectory = separator == std::string::npos
							? std::string{} : relativePath.substr( 0, separator );
						if( !relativeDirectory.empty() )
						{
							std::wstring wideDirectory( relativeDirectory.begin(), relativeDirectory.end() );
							companionPath += wideDirectory + L"\\";
						}
						companionPath += L"cuda-backend.manifest";
						std::string companionHash;
						if( FAILED( WindowsFileHash::sha256File( companionPath, companionHash ) ) )
						{
							reason = L"the CUDA build identity manifest is missing or unreadable";
							return false;
						}
						switch( EngineManifest::verify( entries, companionRelative, companionHash ) )
						{
						case EngineManifest::Verification::Verified: return true;
						case EngineManifest::Verification::MissingEntry: reason = L"cuda-backend.manifest is not authenticated by engines.manifest"; break;
						case EngineManifest::Verification::HashMismatch: reason = L"cuda-backend.manifest does not match its packaged SHA-256 hash"; break;
						default: reason = L"cuda-backend.manifest could not be verified"; break;
						}
						return false;
					}
			case EngineManifest::Verification::MissingEntry: reason = L"the engine is not listed in engines.manifest"; break;
			case EngineManifest::Verification::HashMismatch: reason = L"the installed engine does not match its packaged SHA-256 hash"; break;
			default: reason = L"the engine could not be verified against its manifest"; break;
			}
			return false;
		}
		catch( ... ) { reason = L"an error occurred while verifying the installed engine"; return false; }
	}
}
