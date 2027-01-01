#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#include <objbase.h>
#include <cstdint>
#include <cstddef>
#include <limits>
#include <string>
#include <string_view>
#include <vector>
#include <new>
#include <utility>
#include <cstring>
#include "ManagementLayer.h"
#include "ModelCatalogue.h"
#include "WindowsFileHash.h"

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

namespace WhisperDesktop::WindowsModelStore
{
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
			if( attributes != INVALID_FILE_ATTRIBUTES &&
				( attributes & FILE_ATTRIBUTE_DIRECTORY ) != 0 &&
				( attributes & FILE_ATTRIBUTE_REPARSE_POINT ) == 0 )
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
		if( FAILED( hr ) ) return hr;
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
		if( value.empty() || value.size() > static_cast<std::size_t>( ( std::numeric_limits<int>::max)() ) )
			return false;
		const int inputLength = static_cast<int>( value.size() );
		const int required = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS,
			value.data(), inputLength, nullptr, 0 );
		if( required <= 0 ) return false;
		try
		{
			result.resize( static_cast<std::size_t>( required ) );
			if( MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS,
				value.data(), inputLength, result.data(), required ) != required )
			{
				result.clear();
				return false;
			}
			return true;
		}
		catch( ... ) { result.clear(); return false; }
	}

	inline HRESULT openManagedDirectory( const std::wstring& directory, HANDLE& handle ) noexcept;

	inline HRESULT verifyFile( const ModelCatalogue::Record& record,
		const std::wstring& path, std::uint64_t& bytes,
		ModelCatalogue::Verification& verification,
		const std::atomic<bool>* cancellation = nullptr ) noexcept
	{
		bytes = 0;
		verification = ModelCatalogue::Verification::InvalidCatalogueEntry;
		const std::size_t slash = path.find_last_of(L'\\');
		if( slash == std::wstring::npos ) return E_INVALIDARG;
		HANDLE directoryHandle = INVALID_HANDLE_VALUE;
		const HRESULT directoryHr = openManagedDirectory(path.substr(0, slash), directoryHandle);
		if( FAILED(directoryHr) ) return directoryHr;
		HANDLE file = INVALID_HANDLE_VALUE;
		const HRESULT openHr = WindowsFileHash::openRegularFileForRead( path, file );
		if( FAILED( openHr ) ) { CloseHandle(directoryHandle); return openHr; }
		struct FileGuard
		{
			HANDLE value;
			~FileGuard() { if( value != INVALID_HANDLE_VALUE ) CloseHandle( value ); }
		} guard{ file };
		struct DirectoryGuard
		{
			HANDLE value;
			~DirectoryGuard() { if( value != INVALID_HANDLE_VALUE ) CloseHandle( value ); }
		} directoryGuard{ directoryHandle };
		LARGE_INTEGER size{};
		if( !GetFileSizeEx( file, &size ) || size.QuadPart < 0 ) return lastError();
		bytes = static_cast<std::uint64_t>( size.QuadPart );
		if( bytes < record.minimumBytes )
		{
			verification = ModelCatalogue::Verification::FileTooSmall;
			return HRESULT_FROM_WIN32( ERROR_FILE_INVALID );
		}
		if( bytes > record.maximumBytes )
		{
			verification = ModelCatalogue::Verification::FileTooLarge;
			return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
		}
		std::uint32_t magic = 0;
		DWORD read = 0;
		if( !ReadFile( file, &magic, sizeof( magic ), &read, nullptr ) ) return lastError();
		if( read != sizeof( magic ) )
		{
			verification = ModelCatalogue::Verification::FileTooSmall;
			return HRESULT_FROM_WIN32( ERROR_BAD_FORMAT );
		}
		std::string digest;
		const HRESULT hashHr = WindowsFileHash::sha256FileHandle( file, digest, cancellation );
		if( FAILED( hashHr ) ) return hashHr;
		verification = ModelCatalogue::verifyCatalogueFile( record, bytes, magic, digest );
		if( verification != ModelCatalogue::Verification::Verified )
			return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
		return S_OK;
	}
	inline HRESULT openVerifiedModelForLoad( const std::wstring& path, std::string_view expectedSha256,
		HANDLE& directoryHandle, HANDLE& fileHandle, std::uint64_t& bytes,
		const std::atomic<bool>* cancellation = nullptr ) noexcept
	{
		directoryHandle = INVALID_HANDLE_VALUE;
		fileHandle = INVALID_HANDLE_VALUE;
		bytes = 0;
		auto releaseHandles = [&]() noexcept
		{
			if( fileHandle != INVALID_HANDLE_VALUE ) CloseHandle(fileHandle);
			if( directoryHandle != INVALID_HANDLE_VALUE ) CloseHandle(directoryHandle);
			fileHandle = INVALID_HANDLE_VALUE;
			directoryHandle = INVALID_HANDLE_VALUE;
			bytes = 0;
		};
		try
		{
			if( path.empty() || expectedSha256.size() != 64 ||
				!ModelCatalogue::isHex(expectedSha256, expectedSha256.size()) )
				return E_INVALIDARG;
			const std::size_t slash = path.find_last_of(L'\\');
			if( slash == std::wstring::npos || slash == 0 ) return E_INVALIDARG;
			HRESULT hr = openManagedDirectory(path.substr(0, slash), directoryHandle);
			if( FAILED(hr) ) return hr;
			hr = WindowsFileHash::openRegularFileForRead(path, fileHandle);
			if( FAILED(hr) )
			{
				releaseHandles();
				return hr;
			}
			LARGE_INTEGER size{};
			if( !GetFileSizeEx(fileHandle, &size) )
				hr = lastError();
			else if( size.QuadPart < 4 )
				hr = HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
			else
			{
				bytes = static_cast<std::uint64_t>(size.QuadPart);
				std::string actualDigest;
				hr = WindowsFileHash::sha256FileHandle(fileHandle, actualDigest);
				if( SUCCEEDED(hr) && !ModelCatalogue::equalsHexNoCase(expectedSha256, actualDigest) )
					hr = HRESULT_FROM_WIN32(ERROR_CRC);
			}
			if( FAILED(hr) ) releaseHandles();
			return hr;
		}
		catch( const std::bad_alloc& )
		{
			releaseHandles();
			return E_OUTOFMEMORY;
		}
		catch( ... )
		{
			releaseHandles();
			return E_UNEXPECTED;
		}
	}

	inline HRESULT openManagedDirectory( const std::wstring& directory, HANDLE& handle ) noexcept
	{
		handle = INVALID_HANDLE_VALUE;
		if( directory.empty() ) return E_INVALIDARG;
		handle = CreateFileW(directory.c_str(), FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
			OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
		if( handle == INVALID_HANDLE_VALUE ) return lastError();
		BY_HANDLE_FILE_INFORMATION info{};
		if( !GetFileInformationByHandle(handle, &info) )
		{
			const HRESULT hr = lastError();
			CloseHandle(handle); handle = INVALID_HANDLE_VALUE; return hr;
		}
		if( (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 ||
			(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 )
		{
			CloseHandle(handle); handle = INVALID_HANDLE_VALUE;
			return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
		}
		return S_OK;
	}


		struct ManagedRevision
	{
		std::wstring path;
		std::string modelId;
		std::string digest;
		ModelCatalogue::FileFormat format = ModelCatalogue::FileFormat::ClassicGgml;
	};

	inline HRESULT enumerateManagedRevisions( const std::wstring& directory,
		std::vector<ManagedRevision>& revisions ) noexcept
	{
		revisions.clear();
		try
		{
			HANDLE directoryHandle = INVALID_HANDLE_VALUE;
			HRESULT hr = openManagedDirectory(directory, directoryHandle);
			if( FAILED(hr) ) return hr;
			struct DirectoryGuard { HANDLE value; ~DirectoryGuard(){ if(value != INVALID_HANDLE_VALUE) CloseHandle(value); } } guard{directoryHandle};
			std::wstring pattern = directory;
			if( !pattern.empty() && pattern.back() != L'\\' ) pattern.push_back(L'\\');
			pattern += L"*.*";
			WIN32_FIND_DATAW data{};
			HANDLE search = FindFirstFileW(pattern.c_str(), &data);
			if( search == INVALID_HANDLE_VALUE )
			{
				const DWORD error = GetLastError();
				return error == ERROR_FILE_NOT_FOUND ? S_OK : HRESULT_FROM_WIN32(error);
			}
			struct SearchGuard { HANDLE value; ~SearchGuard(){ if(value != INVALID_HANDLE_VALUE) FindClose(value); } } searchGuard{search};
			do
			{
				if( (data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0 )
					continue;
				const std::wstring leaf(data.cFileName);
				std::string utf8;
				if( FAILED(WindowsFileHash::toUtf8(leaf, utf8)) ) continue;
				for( const ModelCatalogue::Record& record : ModelCatalogue::records )
				{
					std::string digest;
					ModelCatalogue::FileFormat format{};
					if( !ModelCatalogue::parseManagedRevisionFileName(utf8, record.id, digest, format) )
						continue;
					const std::string currentDigest(record.sha256);
					if( format == record.format && digest.size() <= currentDigest.size() &&
						ModelCatalogue::equalsHexNoCase(digest,
							std::string_view(currentDigest).substr(0, digest.size())) )
						break;
					ManagedRevision entry;
					entry.path = directory;
					if( !entry.path.empty() && entry.path.back() != L'\\' ) entry.path.push_back(L'\\');
					entry.path += leaf;
					entry.modelId = record.id;
					entry.digest = std::move(digest);
					entry.format = format;
					revisions.push_back(std::move(entry));
					break;
				}
			} while( FindNextFileW(search, &data) );
			const DWORD enumerationError = GetLastError();
			return enumerationError == ERROR_NO_MORE_FILES ? S_OK : HRESULT_FROM_WIN32(enumerationError);
		}
		catch( const std::bad_alloc& ) { revisions.clear(); return E_OUTOFMEMORY; }
		catch( ... ) { revisions.clear(); return E_UNEXPECTED; }
	}

	inline HRESULT renameOpenFileNoReplace( HANDLE file, HANDLE directory, const std::wstring& leaf ) noexcept
	{
		if( file == INVALID_HANDLE_VALUE || directory == INVALID_HANDLE_VALUE )
			return HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE);
		if( leaf.empty() || leaf.find_first_of(L"\\/") != std::wstring::npos )
			return HRESULT_FROM_WIN32(ERROR_BAD_PATHNAME);
		try
		{
			// Win32 SetFileInformationByHandle(FileRenameInfo) rejects a non-null
			// FILE_RENAME_INFO::RootDirectory. Pin the validated destination directory
			// (opened without FILE_SHARE_DELETE) and use its final absolute path instead.
			const DWORD pathFlags = FILE_NAME_NORMALIZED | VOLUME_NAME_DOS;
			DWORD required = GetFinalPathNameByHandleW(directory, nullptr, 0, pathFlags);
			if( required == 0 ) return lastError();
			std::vector<wchar_t> pathBuffer(static_cast<std::size_t>(required) + 1);
			DWORD written = GetFinalPathNameByHandleW(directory, pathBuffer.data(),
				static_cast<DWORD>(pathBuffer.size()), pathFlags);
			if( written == 0 ) return lastError();
			if( written >= pathBuffer.size() )
			{
				pathBuffer.resize(static_cast<std::size_t>(written) + 1);
				written = GetFinalPathNameByHandleW(directory, pathBuffer.data(),
					static_cast<DWORD>(pathBuffer.size()), pathFlags);
				if( written == 0 || written >= pathBuffer.size() ) return lastError();
			}
			std::wstring destination(pathBuffer.data(), written);
			while( destination.size() > 4 &&
				(destination.back() == L'\\' || destination.back() == L'/') )
				destination.pop_back();
			destination.push_back(L'\\');
			destination += leaf;
			if( destination.size() > (std::numeric_limits<DWORD>::max)() / sizeof(wchar_t) )
				return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);

			const std::size_t nameBytes = destination.size() * sizeof(wchar_t);
			const std::size_t fixedSize = offsetof(FILE_RENAME_INFO, FileName);
			// Keep a terminating UTF-16 NUL in the backing buffer while
			// FileNameLength continues to describe only the path bytes.
			std::vector<BYTE> storage(fixedSize + nameBytes + sizeof(wchar_t));
			auto* rename = reinterpret_cast<FILE_RENAME_INFO*>(storage.data());
			std::memset(rename, 0, storage.size());
			rename->ReplaceIfExists = FALSE;
			rename->RootDirectory = nullptr;
			rename->FileNameLength = static_cast<DWORD>(nameBytes);
			std::memcpy(rename->FileName, destination.data(), nameBytes);
			if( !SetFileInformationByHandle(file, FileRenameInfo, rename, static_cast<DWORD>(storage.size())) )
				return lastError();
			return S_OK;
		}
		catch( const std::bad_alloc& ) { return E_OUTOFMEMORY; }
		catch( ... ) { return E_UNEXPECTED; }
	}

	inline std::wstring fullPath( const std::wstring& path )
	{
		if( path.empty() ) return {};
		const DWORD required = GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);
		if( required == 0 ) return {};
		std::vector<wchar_t> buffer(static_cast<std::size_t>(required) + 1);
		const DWORD length = GetFullPathNameW(path.c_str(), static_cast<DWORD>(buffer.size()), buffer.data(), nullptr);
		if( length == 0 || length >= buffer.size() ) return {};
		std::wstring result(buffer.data(), length);
		while( result.size() > 3 && result.back() == L'\\' ) result.pop_back();
		return result;
	}

	inline bool samePath( const std::wstring& left, const std::wstring& right )
	{
		const std::wstring a = fullPath(left), b = fullPath(right);
		return !a.empty() && !b.empty() && CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL;
	}

	enum class InstallStatus : std::uint8_t { Installed, AlreadyInstalled, Cancelled, Failed };
	struct InstallResult
	{
		InstallStatus status = InstallStatus::Failed;
		HRESULT error = E_FAIL;
		std::wstring path;
		std::uint64_t bytes = 0;
		ModelCatalogue::Verification verification = ModelCatalogue::Verification::InvalidCatalogueEntry;
	};
	using ProgressCallback = bool (*)(std::uint64_t, std::uint64_t, bool, void*) noexcept;

	struct StagedFile
	{
		HANDLE value = INVALID_HANDLE_VALUE;
		std::wstring path;
		bool keep = false;
		~StagedFile()
		{
			if( value != INVALID_HANDLE_VALUE ) CloseHandle(value);
			if( !keep && !path.empty() ) DeleteFileW(path.c_str());
		}
	};

	inline HRESULT makeStagedFile( const std::wstring& directory, StagedFile& staged )
	{
		for( unsigned attempt = 0; attempt < 8; ++attempt )
		{
			GUID id{}; HRESULT hr = CoCreateGuid(&id); if( FAILED(hr) ) return hr;
			wchar_t text[40]{};
			if( StringFromGUID2(id, text, static_cast<int>(_countof(text))) == 0 )
				return HRESULT_FROM_WIN32(ERROR_GEN_FAILURE);
			staged.path = directory;
			if( !staged.path.empty() && staged.path.back() != L'\\' ) staged.path.push_back(L'\\');
			staged.path += L"model-update-"; staged.path += text; staged.path += L".part";
			staged.value = CreateFileW(staged.path.c_str(), GENERIC_READ | GENERIC_WRITE | DELETE, 0, nullptr,
				CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
			if( staged.value != INVALID_HANDLE_VALUE ) return S_OK;
			const DWORD error = GetLastError();
			if( error != ERROR_FILE_EXISTS && error != ERROR_ALREADY_EXISTS ) return HRESULT_FROM_WIN32(error);
		}
		return HRESULT_FROM_WIN32(ERROR_FILE_EXISTS);
	}

	inline InstallResult installCatalogueRevisionFromFileToDirectory( const ModelCatalogue::Record& record,
		const std::wstring& sourcePath, const std::wstring& directory, const CancellationToken& cancellation,
		ProgressCallback progress = nullptr, void* context = nullptr ) noexcept
	{
		InstallResult result;
		try
		{
			if( !ModelCatalogue::isValidRecord(record) || !ModelCatalogue::validateCatalogue() ||
				sourcePath.empty() || directory.empty() ) { result.error = E_INVALIDARG; return result; }
			if( cancellation.requested() )
			{
				result.status = InstallStatus::Cancelled; result.error = HRESULT_FROM_WIN32(ERROR_CANCELLED); return result;
			}
			HANDLE directoryHandle = INVALID_HANDLE_VALUE;
			result.error = openManagedDirectory(directory, directoryHandle);
			if( FAILED(result.error) ) return result;
			struct Guard { HANDLE value; ~Guard(){ if(value != INVALID_HANDLE_VALUE) CloseHandle(value); } } directoryGuard{directoryHandle};

			HANDLE source = INVALID_HANDLE_VALUE;
			result.error = WindowsFileHash::openRegularFileForRead(sourcePath, source);
			if( FAILED(result.error) ) return result;
			Guard sourceGuard{source};
			LARGE_INTEGER sourceSize{};
			if( !GetFileSizeEx(source, &sourceSize) || sourceSize.QuadPart < 0 ) { result.error = lastError(); return result; }
			result.bytes = static_cast<std::uint64_t>(sourceSize.QuadPart);
			if( result.bytes < record.minimumBytes || result.bytes > record.maximumBytes )
			{
				result.verification = result.bytes < record.minimumBytes ? ModelCatalogue::Verification::FileTooSmall : ModelCatalogue::Verification::FileTooLarge;
				result.error = HRESULT_FROM_WIN32(ERROR_INVALID_DATA); return result;
			}
			const std::size_t extensionAt = sourcePath.find_last_of(L'.');
			if( extensionAt == std::wstring::npos ) { result.error = HRESULT_FROM_WIN32(ERROR_BAD_FORMAT); return result; }
			const std::wstring extension = sourcePath.substr(extensionAt);
			const bool extensionMatches = record.format == ModelCatalogue::FileFormat::ClassicGgml
				? CompareStringOrdinal(extension.c_str(), -1, L".bin", -1, TRUE) == CSTR_EQUAL
				: CompareStringOrdinal(extension.c_str(), -1, L".gguf", -1, TRUE) == CSTR_EQUAL;
			if( !extensionMatches ) { result.verification = ModelCatalogue::Verification::FormatMismatch; result.error = HRESULT_FROM_WIN32(ERROR_BAD_FORMAT); return result; }
			std::uint32_t magic = 0; DWORD read = 0;
			if( !ReadFile(source, &magic, sizeof(magic), &read, nullptr) ) { result.error = lastError(); return result; }
			if( read != sizeof(magic) || !ModelCatalogue::isRecognizedMagic(magic) ||
				ModelCatalogue::formatFromMagic(magic) != record.format )
			{
				result.verification = ModelCatalogue::Verification::FormatMismatch;
				result.error = HRESULT_FROM_WIN32(ERROR_BAD_FORMAT); return result;
			}

			const std::string leaf = ModelCatalogue::managedFileName(record);
			std::wstring wideLeaf;
			if( leaf.empty() || !toWideUtf8(leaf, wideLeaf) ) { result.error = E_INVALIDARG; return result; }
			result.path = directory;
			if( !result.path.empty() && result.path.back() != L'\\' ) result.path.push_back(L'\\');
			result.path += wideLeaf;
			const DWORD attributes = GetFileAttributesW(result.path.c_str());
			if( attributes != INVALID_FILE_ATTRIBUTES )
			{
				result.error = verifyFile(record, result.path, result.bytes, result.verification);
				if( SUCCEEDED(result.error) ) result.status = InstallStatus::AlreadyInstalled;
				else result.error = HRESULT_FROM_WIN32(ERROR_FILE_EXISTS);
				return result;
			}
			const DWORD targetError = GetLastError();
			if( targetError != ERROR_FILE_NOT_FOUND && targetError != ERROR_PATH_NOT_FOUND )
			{ result.error = HRESULT_FROM_WIN32(targetError); return result; }

			StagedFile staged;
			result.error = makeStagedFile(directory, staged);
			if( FAILED(result.error) ) return result;
			LARGE_INTEGER zero{};
			if( !SetFilePointerEx(source, zero, nullptr, FILE_BEGIN) ) { result.error = lastError(); return result; }
			std::vector<BYTE> buffer(1u << 20);
			std::uint64_t copied = 0;
			for( ;; )
			{
				if( cancellation.requested() ) { result.status = InstallStatus::Cancelled; result.error = HRESULT_FROM_WIN32(ERROR_CANCELLED); return result; }
				DWORD count = 0;
				if( !ReadFile(source, buffer.data(), static_cast<DWORD>(buffer.size()), &count, nullptr) ) { result.error = lastError(); return result; }
				if( count == 0 ) break;
				DWORD offset = 0;
				while( offset < count )
				{
					DWORD written = 0;
					if( !WriteFile(staged.value, buffer.data() + offset, count - offset, &written, nullptr) || written == 0 )
					{ result.error = lastError(); return result; }
					offset += written;
				}
				copied += count;
				if( progress && !progress(copied, result.bytes, true, context) )
				{ result.status = InstallStatus::Cancelled; result.error = HRESULT_FROM_WIN32(ERROR_CANCELLED); return result; }
			}
			if( copied != result.bytes || !FlushFileBuffers(staged.value) ) { result.error = HRESULT_FROM_WIN32(ERROR_WRITE_FAULT); return result; }
			std::string digest;
			result.error = WindowsFileHash::sha256FileHandle(staged.value, digest);
			if( FAILED(result.error) ) return result;
			result.verification = ModelCatalogue::verifyCatalogueFile(record, copied, magic, digest);
			if( result.verification != ModelCatalogue::Verification::Verified )
			{ result.error = HRESULT_FROM_WIN32(ERROR_INVALID_DATA); return result; }
			if( cancellation.requested() ) { result.status = InstallStatus::Cancelled; result.error = HRESULT_FROM_WIN32(ERROR_CANCELLED); return result; }
			const HRESULT publishHr = renameOpenFileNoReplace(staged.value, directoryHandle, wideLeaf);
			if( FAILED(publishHr) )
			{
				const DWORD error = HRESULT_FACILITY(publishHr) == FACILITY_WIN32 ? HRESULT_CODE(publishHr) : ERROR_GEN_FAILURE;
				if( error == ERROR_FILE_EXISTS || error == ERROR_ALREADY_EXISTS )
				{
					result.error = verifyFile(record, result.path, result.bytes, result.verification);
					if( SUCCEEDED(result.error) ) result.status = InstallStatus::AlreadyInstalled;
					else result.error = HRESULT_FROM_WIN32(ERROR_FILE_EXISTS);
					return result;
				}
				result.error = publishHr; return result;
			}
			staged.keep = true;
			result.status = InstallStatus::Installed; result.error = S_OK; return result;
		}
		catch( const std::bad_alloc& ) { result.error = E_OUTOFMEMORY; return result; }
		catch( ... ) { result.error = E_UNEXPECTED; return result; }
	}

	inline InstallResult installCatalogueRevisionFromFile( const ModelCatalogue::Record& record,
		const std::wstring& sourcePath, const CancellationToken& cancellation,
		ProgressCallback progress = nullptr, void* context = nullptr ) noexcept
	{
		std::wstring directory;
		InstallResult result;
		result.error = modelDirectory(directory);
		if( FAILED(result.error) ) return result;
		return installCatalogueRevisionFromFileToDirectory(record, sourcePath, directory, cancellation, progress, context);
	}

	inline HRESULT removeManagedFile( const std::wstring& path, const std::wstring& directory,
		const std::wstring& activeModelPath = {}, std::string_view expectedDigest = {} ) noexcept
	{
		if( path.empty() || directory.empty() ) return E_INVALIDARG;
		if( !activeModelPath.empty() && samePath(path, activeModelPath) ) return HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
		HANDLE directoryHandle = INVALID_HANDLE_VALUE;
		HRESULT hr = openManagedDirectory(directory, directoryHandle);
		if( FAILED(hr) ) return hr;
		struct Guard { HANDLE value; ~Guard(){ if(value != INVALID_HANDLE_VALUE) CloseHandle(value); } } directoryGuard{directoryHandle};
		const std::wstring full = fullPath(path), root = fullPath(directory);
		if( full.empty() || root.empty() || full.size() <= root.size() ||
			CompareStringOrdinal(full.c_str(), static_cast<int>(root.size()), root.c_str(), static_cast<int>(root.size()), TRUE) != CSTR_EQUAL ||
			full[root.size()] != L'\\' ) return HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
		const std::size_t slash = full.find_last_of(L'\\');
		if( slash == std::wstring::npos || !samePath(full.substr(0, slash), root) ) return HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
		if( !expectedDigest.empty() && ((expectedDigest.size() != 12 && expectedDigest.size() != 64) ||
			!ModelCatalogue::isHex(expectedDigest, expectedDigest.size())) )
			return E_INVALIDARG;
		HANDLE file = CreateFileW(path.c_str(), GENERIC_READ | DELETE | FILE_READ_ATTRIBUTES, FILE_SHARE_READ, nullptr,
			OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
		if( file == INVALID_HANDLE_VALUE ) return lastError();
		Guard fileGuard{file};
		BY_HANDLE_FILE_INFORMATION info{};
		if( !GetFileInformationByHandle(file, &info) ||
			(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0 )
			return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
		if( !expectedDigest.empty() )
		{
			std::string actualDigest;
			hr = WindowsFileHash::sha256FileHandle(file, actualDigest);
			if( FAILED(hr) ) return hr;
			if( !ModelCatalogue::equalsHexNoCase(expectedDigest,
				std::string_view(actualDigest).substr(0, expectedDigest.size())) )
				return HRESULT_FROM_WIN32(ERROR_CRC);
		}
		if( !activeModelPath.empty() && samePath(path, activeModelPath) ) return HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
		FILE_DISPOSITION_INFO disposition{};
		disposition.DeleteFile = TRUE;
		if( !SetFileInformationByHandle(file, FileDispositionInfo, &disposition, sizeof(disposition)) ) return lastError();
		return S_OK;
	}

}
