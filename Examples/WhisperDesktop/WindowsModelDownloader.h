#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#include <shlobj.h>
#include <objbase.h>
#include <array>
#include <cerrno>
#include <cstdint>
#include <cwchar>
#include <limits>
#include <new>
#include <string>
#include <string_view>
#include "ManagementLayer.h"
#include "ModelCatalogue.h"
#include "ModelDownloadPolicy.h"
#include "WindowsFileHash.h"

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

namespace WhisperDesktop::WindowsModelDownloader
{
	enum class Status : std::uint8_t { Installed, AlreadyInstalled, Cancelled, Failed };

	struct Result
	{
		Status status = Status::Failed;
		HRESULT error = E_FAIL;
		std::wstring path;
		std::uint64_t bytes = 0;
		ModelCatalogue::Verification verification = ModelCatalogue::Verification::InvalidCatalogueEntry;
	};

	using ProgressCallback = bool (*)( std::uint64_t received, std::uint64_t expected,
		bool expectedKnown, void* context ) noexcept;

	struct InternetHandle
	{
		HINTERNET value = nullptr;
		InternetHandle() = default;
		explicit InternetHandle( HINTERNET handle ) noexcept : value( handle ) { }
		InternetHandle( const InternetHandle& ) = delete;
		InternetHandle& operator=( const InternetHandle& ) = delete;
		~InternetHandle() { if( value ) WinHttpCloseHandle( value ); }
	};

	struct TemporaryFile
	{
		HANDLE value = INVALID_HANDLE_VALUE;
		std::wstring path;
		bool keep = false;
		~TemporaryFile()
		{
			if( value != INVALID_HANDLE_VALUE ) CloseHandle( value );
			if( !keep && !path.empty() ) DeleteFileW( path.c_str() );
		}
	};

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
			if( attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0 )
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
		if( FAILED(hr) ) return hr;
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
		if( value.empty() || value.size() > static_cast<std::size_t>((std::numeric_limits<int>::max)()) )
			return false;
		const int inputLength = static_cast<int>( value.size() );
		const int required = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS,
			value.data(), inputLength, nullptr, 0 );
		if( required <= 0 ) return false;
		try
		{
			result.resize( static_cast<std::size_t>(required) );
			if( MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
				inputLength, result.data(), required ) != required )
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
		HANDLE file = CreateFileW( path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
			OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr );
		if( file == INVALID_HANDLE_VALUE ) return lastError();
		LARGE_INTEGER size{};
		if( !GetFileSizeEx( file, &size ) || size.QuadPart < 0 )
		{
			const HRESULT hr = lastError();
			CloseHandle( file );
			return hr;
		}
		bytes = static_cast<std::uint64_t>( size.QuadPart );
		if( bytes < record.minimumBytes )
		{
			verification = ModelCatalogue::Verification::FileTooSmall;
			CloseHandle( file );
			return HRESULT_FROM_WIN32( ERROR_FILE_INVALID );
		}
		if( bytes > record.maximumBytes )
		{
			verification = ModelCatalogue::Verification::FileTooLarge;
			CloseHandle( file );
			return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
		}
		std::uint32_t magic = 0;
		DWORD read = 0;
		const BOOL readOk = ReadFile( file, &magic, sizeof(magic), &read, nullptr );
		const DWORD readError = readOk ? ERROR_SUCCESS : GetLastError();
		CloseHandle( file );
		if( !readOk ) return HRESULT_FROM_WIN32( readError );
		if( read != sizeof(magic) )
		{
			verification = ModelCatalogue::Verification::FileTooSmall;
			return HRESULT_FROM_WIN32( ERROR_BAD_FORMAT );
		}
		std::string digest;
		const HRESULT hashHr = WindowsFileHash::sha256File( path, digest );
		if( FAILED(hashHr) ) return hashHr;
		verification = ModelCatalogue::verifyDownloadedModel( record, bytes, magic, digest );
		if( verification != ModelCatalogue::Verification::Verified )
			return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
		return S_OK;
	}

	inline HRESULT makeTemporaryFile( const std::wstring& target,
		TemporaryFile& temporary ) noexcept
	{
		for( unsigned attempt = 0; attempt < 8; ++attempt )
		{
			GUID guid{};
			const HRESULT hr = CoCreateGuid( &guid );
			if( FAILED(hr) ) return hr;
			wchar_t guidText[40]{};
			if( StringFromGUID2( guid, guidText, static_cast<int>(_countof(guidText)) ) == 0 )
				return HRESULT_FROM_WIN32( ERROR_GEN_FAILURE );
			temporary.path = target + L".part-" + guidText;
			temporary.value = CreateFileW( temporary.path.c_str(), GENERIC_WRITE, 0,
				nullptr, CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_SEQUENTIAL_SCAN, nullptr );
			if( temporary.value != INVALID_HANDLE_VALUE ) return S_OK;
			const DWORD error = GetLastError();
			if( error != ERROR_FILE_EXISTS && error != ERROR_ALREADY_EXISTS )
				return HRESULT_FROM_WIN32( error );
		}
		return HRESULT_FROM_WIN32( ERROR_FILE_EXISTS );
	}

	inline HRESULT queryContentLength( HINTERNET request,
		bool& known, std::uint64_t& expected ) noexcept
	{
		known = false;
		expected = 0;
		wchar_t header[64]{};
		DWORD bytes = sizeof(header);
		if( !WinHttpQueryHeaders( request, WINHTTP_QUERY_CONTENT_LENGTH,
			WINHTTP_HEADER_NAME_BY_INDEX, header, &bytes, WINHTTP_NO_HEADER_INDEX ) )
		{
			const DWORD error = GetLastError();
			if( error == ERROR_WINHTTP_HEADER_NOT_FOUND ) return S_OK;
			return HRESULT_FROM_WIN32( error );
		}
		errno = 0;
		wchar_t* end = nullptr;
		const unsigned long long parsed = std::wcstoull( header, &end, 10 );
		if( errno == ERANGE || end == header )
			return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
		while( end && (*end == L' ' || *end == L'\\t' || *end == L'\\r' || *end == L'\\n') )
			++end;
		if( end == nullptr || *end != L'\\0' )
			return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
		expected = static_cast<std::uint64_t>( parsed );
		known = true;
		return S_OK;
	}

	inline HRESULT writeChunk( HANDLE file, const BYTE* data, DWORD count ) noexcept
	{
		DWORD written = 0;
		if( !WriteFile( file, data, count, &written, nullptr ) )
			return lastError();
		if( written != count ) return HRESULT_FROM_WIN32( ERROR_WRITE_FAULT );
		return S_OK;
	}

	// Downloads only an immutable ModelCatalogue entry. The caller cannot supply a
	// network URL or destination and an existing target is never replaced.
	inline Result downloadAndInstall( std::string_view modelId,
		const CancellationToken& cancellation, ProgressCallback progress = nullptr,
		void* progressContext = nullptr ) noexcept
	{
		Result result;
		try
		{
			const ModelCatalogue::Record* record = ModelCatalogue::findById( modelId );
			if( record == nullptr || !ModelCatalogue::isValidRecord( *record ) ||
				!ModelCatalogue::validateCatalogue() )
			{
				result.error = E_INVALIDARG;
				return result;
			}
			if( cancellation.requested() )
			{
				result.status = Status::Cancelled;
				result.error = HRESULT_FROM_WIN32( ERROR_CANCELLED );
				return result;
			}

			std::wstring directory;
			result.error = modelDirectory( directory );
			if( FAILED(result.error) ) return result;
			const std::string managedName = ModelCatalogue::managedFileName( *record );
			std::wstring fileName;
			if( managedName.empty() || !toWideUtf8( managedName, fileName ) )
			{
				result.error = E_INVALIDARG;
				return result;
			}
			result.path = directory;
			if( !result.path.empty() && result.path.back() != L'\\' )
				result.path.push_back( L'\\' );
			result.path += fileName;

			const DWORD targetAttributes = GetFileAttributesW( result.path.c_str() );
			if( targetAttributes != INVALID_FILE_ATTRIBUTES )
			{
				result.error = verifyFile( *record, result.path, result.bytes, result.verification );
				if( SUCCEEDED(result.error) )
				{
					result.status = Status::AlreadyInstalled;
					return result;
				}
				result.error = HRESULT_FROM_WIN32( ERROR_FILE_EXISTS );
				return result;
			}
			const DWORD targetError = GetLastError();
			if( targetError != ERROR_FILE_NOT_FOUND && targetError != ERROR_PATH_NOT_FOUND )
			{
				result.error = HRESULT_FROM_WIN32( targetError );
				return result;
			}

			TemporaryFile temporary;
			result.error = makeTemporaryFile( result.path, temporary );
			if( FAILED(result.error) ) return result;

			const std::string_view url( record->downloadUrl );
			constexpr std::string_view trustedOrigin = "https://huggingface.co";
			if( url.substr( 0, trustedOrigin.size() ) != trustedOrigin ||
				url.size() <= trustedOrigin.size() || url[trustedOrigin.size()] != '/' )
			{
				result.error = E_INVALIDARG;
				return result;
			}
			std::wstring requestPath;
			if( !toWideUtf8( url.substr( trustedOrigin.size() ), requestPath ) )
			{
				result.error = HRESULT_FROM_WIN32( ERROR_NO_UNICODE_TRANSLATION );
				return result;
			}

			InternetHandle session( WinHttpOpen( L"WhisperDesktop-ModelManager/1.0",
				WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
				WINHTTP_NO_PROXY_BYPASS, 0 ) );
			if( !session.value ) { result.error = lastError(); return result; }
			if( !WinHttpSetTimeouts( session.value, 15000, 15000, 10000, 10000 ) )
			{
				result.error = lastError();
				return result;
			}
			DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
			if( !WinHttpSetOption( session.value, WINHTTP_OPTION_REDIRECT_POLICY,
				&redirectPolicy, sizeof(redirectPolicy) ) )
			{
				result.error = lastError();
				return result;
			}
			InternetHandle connection( WinHttpConnect( session.value, L"huggingface.co",
				INTERNET_DEFAULT_HTTPS_PORT, 0 ) );
			if( !connection.value ) { result.error = lastError(); return result; }
			InternetHandle request( WinHttpOpenRequest( connection.value, L"GET",
				requestPath.c_str(), nullptr, WINHTTP_NO_REFERER,
				WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE ) );
			if( !request.value ) { result.error = lastError(); return result; }
			const wchar_t headers[] = L"Accept: application/octet-stream\\r\\nAccept-Encoding: identity\\r\\n";
			if( !WinHttpSendRequest( request.value, headers, static_cast<DWORD>(-1L),
				WINHTTP_NO_REQUEST_DATA, 0, 0, 0 ) ||
				!WinHttpReceiveResponse( request.value, nullptr ) )
			{
				result.error = lastError();
				return result;
			}

			DWORD statusCode = 0;
			DWORD statusBytes = sizeof(statusCode);
			if( !WinHttpQueryHeaders( request.value,
				WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
				WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusBytes,
				WINHTTP_NO_HEADER_INDEX ) )
			{
				result.error = lastError();
				return result;
			}
			if( statusCode != HTTP_STATUS_OK )
			{
				result.error = HRESULT_FROM_WIN32( ERROR_BAD_NET_RESP );
				return result;
			}

			bool lengthKnown = false;
			std::uint64_t expectedLength = 0;
			result.error = queryContentLength( request.value, lengthKnown, expectedLength );
			if( FAILED(result.error) ) return result;
			const auto declaredCheck = ModelDownloadPolicy::validateDeclaredLength(
				*record, lengthKnown, expectedLength );
			if( declaredCheck != ModelDownloadPolicy::ContentCheck::Accepted )
			{
				result.error = HRESULT_FROM_WIN32( ERROR_FILE_INVALID );
				return result;
			}
			if( progress && !progress( 0, expectedLength, lengthKnown, progressContext ) )
			{
				result.status = Status::Cancelled;
				result.error = HRESULT_FROM_WIN32( ERROR_CANCELLED );
				return result;
			}

			std::array<BYTE, 256 * 1024> buffer{};
			std::uint64_t received = 0;
			for( ;; )
			{
				if( cancellation.requested() )
				{
					result.status = Status::Cancelled;
					result.error = HRESULT_FROM_WIN32( ERROR_CANCELLED );
					return result;
				}
				DWORD read = 0;
				if( !WinHttpReadData( request.value, buffer.data(),
					static_cast<DWORD>(buffer.size()), &read ) )
				{
					result.error = lastError();
					return result;
				}
				if( read == 0 ) break;
				if( received > (std::numeric_limits<std::uint64_t>::max)() - read )
				{
					result.error = HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
					return result;
				}
				const std::uint64_t nextReceived = received + read;
				const auto receivedCheck = ModelDownloadPolicy::validateReceivedBytes(
					*record, nextReceived, lengthKnown, expectedLength );
				if( receivedCheck != ModelDownloadPolicy::ContentCheck::Accepted )
				{
					result.error = HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
					return result;
				}
				result.error = writeChunk( temporary.value, buffer.data(), read );
				if( FAILED(result.error) ) return result;
				received = nextReceived;
				result.bytes = received;
				if( progress && !progress( received, expectedLength, lengthKnown, progressContext ) )
				{
					result.status = Status::Cancelled;
					result.error = HRESULT_FROM_WIN32( ERROR_CANCELLED );
					return result;
				}
			}
			const auto finalCheck = ModelDownloadPolicy::validateCompletedBytes(
				*record, received, lengthKnown, expectedLength );
			if( finalCheck != ModelDownloadPolicy::ContentCheck::Accepted )
			{
				result.error = HRESULT_FROM_WIN32( ERROR_HANDLE_EOF );
				return result;
			}
			if( cancellation.requested() )
			{
				result.status = Status::Cancelled;
				result.error = HRESULT_FROM_WIN32( ERROR_CANCELLED );
				return result;
			}
			if( !FlushFileBuffers( temporary.value ) )
			{
				result.error = lastError();
				return result;
			}
			CloseHandle( temporary.value );
			temporary.value = INVALID_HANDLE_VALUE;

			result.error = verifyFile( *record, temporary.path, result.bytes, result.verification );
			if( FAILED(result.error) ) return result;
			if( cancellation.requested() )
			{
				result.status = Status::Cancelled;
				result.error = HRESULT_FROM_WIN32( ERROR_CANCELLED );
				return result;
			}
			if( !MoveFileExW( temporary.path.c_str(), result.path.c_str(), MOVEFILE_WRITE_THROUGH ) )
			{
				const DWORD moveError = GetLastError();
				if( moveError == ERROR_FILE_EXISTS || moveError == ERROR_ALREADY_EXISTS )
				{
					std::uint64_t existingBytes = 0;
					ModelCatalogue::Verification existingVerification{};
					const HRESULT existingHr = verifyFile(
						*record, result.path, existingBytes, existingVerification );
					if( SUCCEEDED(existingHr) )
					{
						result.status = Status::AlreadyInstalled;
						result.bytes = existingBytes;
						result.verification = existingVerification;
						result.error = S_OK;
						return result;
					}
				}
				result.error = HRESULT_FROM_WIN32( moveError );
				return result;
			}
			temporary.keep = true;
			result.status = Status::Installed;
			result.error = S_OK;
			return result;
		}
		catch( const std::bad_alloc& )
		{
			result.status = Status::Failed;
			result.error = E_OUTOFMEMORY;
			return result;
		}
		catch( ... )
		{
			result.status = Status::Failed;
			result.error = E_UNEXPECTED;
			return result;
		}
	}
}
