#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winnt.h>
#include <winver.h>
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <cwctype>
#include <iterator>
#include <utility>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>
#pragma comment(lib, "Version.lib")

// WTL-free CUDA runtime discovery for the classic whisper.cpp CUDA backend.
// It inspects only the executable's recursive PE import closure. It never
// copies Toolkit DLLs and never loads Toolkit DLLs into the desktop process.
// The returned child PATH contains only directories holding resolved imports.
// This narrows PATH but is not a complete Windows DLL allowlist: the loader also
// considers the application directory, System32, KnownDLLs and dynamic loads.
namespace WhisperDesktop { namespace CudaRuntimeResolver
{
	struct Device
	{
		int index = -1;
		std::wstring name;
		int computeMajor = 0;
		int computeMinor = 0;
	};

	struct Result
	{
		bool ready = false;
		std::wstring reason;
		std::wstring searchPath;
		std::vector<std::wstring> resolvedFiles;
		// The dynamically loaded ggml CUDA backend must come from the same app bundle as the executable.
		std::wstring backendPluginPath;
		std::vector<Device> devices;
		int driverVersion = 0;
	};

	struct PeImage
	{
		std::vector<unsigned char> bytes;
		std::vector<std::wstring> imports;
		std::vector<IMAGE_SECTION_HEADER> sections;
		IMAGE_NT_HEADERS64 nt{};
		WORD machine = 0;
	};

	struct FileVersion
	{
		unsigned major = 0, minor = 0, build = 0, revision = 0;
	};

	struct CaseInsensitiveLess
	{
		bool operator()( const std::wstring& a, const std::wstring& b ) const noexcept
		{
			return _wcsicmp( a.c_str(), b.c_str() ) < 0;
		}
	};

	template<class T>
	inline bool readStruct( const std::vector<unsigned char>& bytes,
		std::size_t offset, T& value ) noexcept
	{
		if( offset > bytes.size() || sizeof( T ) > bytes.size() - offset )
			return false;
		std::memcpy( &value, bytes.data() + offset, sizeof( T ) );
		return true;
	}

	inline std::wstring lower( std::wstring value )
	{
		std::transform( value.begin(), value.end(), value.begin(),
			[]( wchar_t c ) { return static_cast<wchar_t>( towlower( c ) ); } );
		return value;
	}

	inline std::wstring join( const std::wstring& a, const std::wstring& b )
	{
		if( a.empty() ) return b;
		if( a.back() == L'\\' || a.back() == L'/' ) return a + b;
		return a + L"\\" + b;
	}

	inline std::wstring parentDirectory( const std::wstring& path )
	{
		const std::size_t p = path.find_last_of( L"\\/" );
		return p == std::wstring::npos ? std::wstring() : path.substr( 0, p );
	}

	inline bool fileExists( const std::wstring& path ) noexcept
	{
		const DWORD attributes = GetFileAttributesW( path.c_str() );
		return attributes != INVALID_FILE_ATTRIBUTES &&
			( attributes & FILE_ATTRIBUTE_DIRECTORY ) == 0;
	}

	inline bool directoryExists( const std::wstring& path ) noexcept
	{
		const DWORD attributes = GetFileAttributesW( path.c_str() );
		return attributes != INVALID_FILE_ATTRIBUTES &&
			( attributes & FILE_ATTRIBUTE_DIRECTORY ) != 0;
	}

	inline bool readCString( const std::vector<unsigned char>& bytes,
		std::size_t offset, std::size_t available, std::wstring& value )
	{
		if( offset >= bytes.size() || available == 0 ) return false;
		const std::size_t limit = (std::min)( available,
			(std::min)( bytes.size() - offset, static_cast<std::size_t>( 260 ) ) );
		std::string narrow;
		for( std::size_t i = 0; i < limit; ++i )
		{
			const unsigned char c = bytes[offset + i];
			if( c == 0 )
			{
				if( narrow.empty() ) return false;
				value.assign( narrow.begin(), narrow.end() );
				return true;
			}
			if( c < 0x20 || c > 0x7e ) return false;
			narrow.push_back( static_cast<char>( c ) );
		}
		return false;
	}

	inline bool isSafeDllName( const std::wstring& name ) noexcept
	{
		if( name.empty() || name.size() > 260 ||
			name.find_first_of( L"\\/:;") != std::wstring::npos ||
			name == L"." || name == L".." )
			return false;
		for( wchar_t c : name )
			if( c < 0x20 || c > 0x7e ) return false;
		const std::wstring normalized = lower( name );
		return normalized.size() > 4 &&
			normalized.substr( normalized.size() - 4 ) == L".dll";
	}

	inline bool rvaToOffset( const PeImage& image, DWORD rva,
		std::size_t requiredBytes, std::size_t& offset,
		std::size_t& availableBytes ) noexcept
	{
		offset = 0;
		availableBytes = 0;
		const std::uint64_t address = rva;
		if( address < image.nt.OptionalHeader.SizeOfHeaders )
		{
			if( address >= image.bytes.size() ) return false;
			const std::uint64_t headerAvailable = image.nt.OptionalHeader.SizeOfHeaders - address;
			const std::uint64_t fileAvailable = image.bytes.size() - static_cast<std::size_t>( address );
			const std::uint64_t available = (std::min)( headerAvailable, fileAvailable );
			if( requiredBytes > available ) return false;
			offset = static_cast<std::size_t>( address );
			availableBytes = static_cast<std::size_t>( available );
			return true;
		}
		for( const IMAGE_SECTION_HEADER& section : image.sections )
		{
			if( address < section.VirtualAddress ) continue;
			const std::uint64_t delta = address - section.VirtualAddress;
			// A mapped RVA must be backed by bytes in the file, not merely by
			// the section's virtual size (which may describe zero-filled memory).
			if( delta >= section.SizeOfRawData ) continue;
			const std::uint64_t raw = static_cast<std::uint64_t>( section.PointerToRawData ) + delta;
			if( raw >= image.bytes.size() ) return false;
			const std::uint64_t sectionAvailable = section.SizeOfRawData - delta;
			const std::uint64_t fileAvailable = image.bytes.size() - static_cast<std::size_t>( raw );
			const std::uint64_t available = (std::min)( sectionAvailable, fileAvailable );
			if( requiredBytes > available ) return false;
			offset = static_cast<std::size_t>( raw );
			availableBytes = static_cast<std::size_t>( available );
			return true;
		}
		return false;
	}

	inline bool appendImportNames( PeImage& image,
		const IMAGE_DATA_DIRECTORY& directory )
	{
		if( directory.VirtualAddress == 0 && directory.Size == 0 ) return true;
		if( directory.VirtualAddress == 0 || directory.Size < sizeof( IMAGE_IMPORT_DESCRIPTOR ) ||
			directory.Size > 16u * 1024u * 1024u ) return false;
		std::size_t offset = 0, available = 0;
		if( !rvaToOffset( image, directory.VirtualAddress, directory.Size, offset, available ) )
			return false;
		const std::size_t limit = offset + directory.Size;
		for( std::size_t p = offset, count = 0;
			p <= limit - sizeof( IMAGE_IMPORT_DESCRIPTOR ) && count < 4096;
			p += sizeof( IMAGE_IMPORT_DESCRIPTOR ), ++count )
		{
			IMAGE_IMPORT_DESCRIPTOR descriptor{};
			if( !readStruct( image.bytes, p, descriptor ) ) return false;
			if( descriptor.Name == 0 ) return true;
			std::size_t nameOffset = 0, nameAvailable = 0;
			std::wstring name;
			if( !rvaToOffset( image, descriptor.Name, 1, nameOffset, nameAvailable ) ||
				!readCString( image.bytes, nameOffset, nameAvailable, name ) ||
				!isSafeDllName( name ) )
				return false;
			image.imports.push_back( std::move( name ) );
		}
		// An import table without a bounded null descriptor is malformed.
		return false;
	}

	inline bool appendDelayImportNames( PeImage& image,
		const IMAGE_DATA_DIRECTORY& directory )
	{
		struct DelayDescriptor
		{
			DWORD attributes, name, module, iat, names, boundIat, unloadIat, timestamp;
		};
		if( directory.VirtualAddress == 0 && directory.Size == 0 ) return true;
		if( directory.VirtualAddress == 0 || directory.Size < sizeof( DelayDescriptor ) ||
			directory.Size > 16u * 1024u * 1024u ) return false;
		std::size_t offset = 0, available = 0;
		if( !rvaToOffset( image, directory.VirtualAddress, directory.Size, offset, available ) )
			return false;
		const std::size_t limit = offset + directory.Size;
		for( std::size_t p = offset, count = 0;
			p <= limit - sizeof( DelayDescriptor ) && count < 4096;
			p += sizeof( DelayDescriptor ), ++count )
		{
			DelayDescriptor descriptor{};
			if( !readStruct( image.bytes, p, descriptor ) ) return false;
			if( descriptor.name == 0 ) return true;
			DWORD nameRva = descriptor.name;
			if( ( descriptor.attributes & 1u ) == 0 )
			{
				if( descriptor.name < image.nt.OptionalHeader.ImageBase ) return false;
				const ULONGLONG delta = static_cast<ULONGLONG>( descriptor.name ) -
					image.nt.OptionalHeader.ImageBase;
				if( delta > MAXDWORD ) return false;
				nameRva = static_cast<DWORD>( delta );
			}
			std::size_t nameOffset = 0, nameAvailable = 0;
			std::wstring name;
			if( !rvaToOffset( image, nameRva, 1, nameOffset, nameAvailable ) ||
				!readCString( image.bytes, nameOffset, nameAvailable, name ) ||
				!isSafeDllName( name ) )
				return false;
			image.imports.push_back( std::move( name ) );
		}
		return false;
	}

	inline bool inspectPe( const std::wstring& path, PeImage& image, std::wstring& reason )
	{
		std::ifstream stream( path, std::ios::binary | std::ios::ate );
		if( !stream )
		{
			reason = L"Cannot open dependency: " + path;
			return false;
		}
		const std::streamoff length = stream.tellg();
		if( length < static_cast<std::streamoff>( sizeof( IMAGE_DOS_HEADER ) ) ||
			length > 512ll * 1024 * 1024 )
		{
			reason = L"Invalid or oversized PE image: " + path;
			return false;
		}
		image = {};
		image.bytes.resize( static_cast<std::size_t>( length ) );
		stream.seekg( 0 );
		stream.read( reinterpret_cast<char*>( image.bytes.data() ), length );
		if( !stream )
		{
			reason = L"Could not read PE image: " + path;
			return false;
		}
		IMAGE_DOS_HEADER dos{};
		if( !readStruct( image.bytes, 0, dos ) ||
			dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < 0 )
		{
			reason = L"File is not a valid Windows PE image: " + path;
			return false;
		}
		const std::size_t ntOffset = static_cast<std::size_t>( dos.e_lfanew );
		DWORD signature = 0;
		IMAGE_FILE_HEADER fileHeader{};
		if( !readStruct( image.bytes, ntOffset, signature ) ||
			signature != IMAGE_NT_SIGNATURE ||
			!readStruct( image.bytes, ntOffset + sizeof( DWORD ), fileHeader ) )
		{
			reason = L"Truncated PE file header: " + path;
			return false;
		}
		if( fileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
			fileHeader.SizeOfOptionalHeader < sizeof( IMAGE_OPTIONAL_HEADER64 ) ||
			fileHeader.SizeOfOptionalHeader > 4096 ||
			fileHeader.NumberOfSections == 0 || fileHeader.NumberOfSections > 96 )
		{
			reason = L"CUDA runtime dependency has an unsupported PE architecture or header layout: " + path;
			return false;
		}
		const std::size_t optionalOffset = ntOffset + sizeof( DWORD ) + sizeof( IMAGE_FILE_HEADER );
		if( optionalOffset > image.bytes.size() ||
			fileHeader.SizeOfOptionalHeader > image.bytes.size() - optionalOffset )
		{
			reason = L"Truncated PE optional header: " + path;
			return false;
		}
		IMAGE_OPTIONAL_HEADER64 optional{};
		std::memcpy( &optional, image.bytes.data() + optionalOffset, sizeof( optional ) );
		if( optional.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC )
		{
			reason = L"CUDA runtime dependency is not a 64-bit PE image: " + path;
			return false;
		}
		const std::size_t directoryOffset = offsetof( IMAGE_OPTIONAL_HEADER64, DataDirectory );
		if( fileHeader.SizeOfOptionalHeader < directoryOffset )
		{
			reason = L"PE optional header omits the data-directory table: " + path;
			return false;
		}
		const std::size_t availableDirectories =
			( fileHeader.SizeOfOptionalHeader - directoryOffset ) / sizeof( IMAGE_DATA_DIRECTORY );
		if( optional.NumberOfRvaAndSizes > availableDirectories ||
			optional.NumberOfRvaAndSizes > IMAGE_NUMBEROF_DIRECTORY_ENTRIES )
		{
			reason = L"PE data-directory count exceeds the optional-header bounds: " + path;
			return false;
		}
		const std::size_t sectionOffset = optionalOffset + fileHeader.SizeOfOptionalHeader;
		const std::size_t sectionBytes =
			static_cast<std::size_t>( fileHeader.NumberOfSections ) * sizeof( IMAGE_SECTION_HEADER );
		if( sectionOffset > image.bytes.size() ||
			sectionBytes > image.bytes.size() - sectionOffset )
		{
			reason = L"Truncated PE section table: " + path;
			return false;
		}
		image.nt.Signature = signature;
		image.nt.FileHeader = fileHeader;
		image.nt.OptionalHeader = optional;
		image.machine = fileHeader.Machine;
		image.sections.resize( fileHeader.NumberOfSections );
		for( std::size_t i = 0; i < image.sections.size(); ++i )
		{
			if( !readStruct( image.bytes, sectionOffset + i * sizeof( IMAGE_SECTION_HEADER ),
				image.sections[i] ) )
			{
				reason = L"Could not read PE section table: " + path;
				return false;
			}
			const auto& section = image.sections[i];
			if( section.SizeOfRawData != 0 &&
				( section.PointerToRawData > image.bytes.size() ||
					section.SizeOfRawData > image.bytes.size() - section.PointerToRawData ) )
			{
				reason = L"PE section raw data extends beyond the file: " + path;
				return false;
			}
		}
		IMAGE_DATA_DIRECTORY imports{}, delayImports{};
		if( optional.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_IMPORT )
			imports = optional.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
		if( optional.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT )
			delayImports = optional.DataDirectory[IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT];
		if( !appendImportNames( image, imports ) ||
			!appendDelayImportNames( image, delayImports ) )
		{
			reason = L"Could not safely parse the bounded PE dependency table: " + path;
			return false;
		}
		return true;
	}

	inline bool getFileVersion( const std::wstring& path, FileVersion& version )
	{
		DWORD ignored = 0;
		const DWORD size = GetFileVersionInfoSizeW( path.c_str(), &ignored );
		if( size == 0 ) return false;
		std::vector<unsigned char> data( size );
		if( !GetFileVersionInfoW( path.c_str(), 0, size, data.data() ) ) return false;
		VS_FIXEDFILEINFO* fixed = nullptr;
		UINT fixedSize = 0;
		if( !VerQueryValueW( data.data(), L"\\", reinterpret_cast<void**>( &fixed ), &fixedSize ) ||
			fixed == nullptr || fixedSize < sizeof( VS_FIXEDFILEINFO ) )
			return false;
		version.major = HIWORD( fixed->dwFileVersionMS );
		version.minor = LOWORD( fixed->dwFileVersionMS );
		version.build = HIWORD( fixed->dwFileVersionLS );
		version.revision = LOWORD( fixed->dwFileVersionLS );
		return true;
	}

	inline bool isApiSet( const std::wstring& name ) noexcept
	{
		const std::wstring value = lower( name );
		return value.rfind( L"api-ms-win-", 0 ) == 0 ||
			value.rfind( L"ext-ms-win-", 0 ) == 0;
	}

	inline bool isCudaCoreDll( const std::wstring& name ) noexcept
	{
		const std::wstring value = lower( name );
		return value == L"cudart64_12.dll" ||
			value == L"cublas64_12.dll" || value == L"cublaslt64_12.dll";
	}

	inline bool canonicalPath( const std::wstring& path, std::wstring& canonical )
	{
		canonical.clear();
		if( path.empty() || path.find( L';' ) != std::wstring::npos ) return false;
		std::vector<wchar_t> buffer( 32768 );
		const DWORD length = GetFullPathNameW( path.c_str(),
			static_cast<DWORD>( buffer.size() ), buffer.data(), nullptr );
		if( length == 0 || length >= buffer.size() ) return false;
		canonical.assign( buffer.data(), length );
		return canonical.find( L';' ) == std::wstring::npos;
	}

	inline bool isReparsePoint( const std::wstring& path ) noexcept
	{
		const DWORD attributes = GetFileAttributesW( path.c_str() );
		return attributes == INVALID_FILE_ATTRIBUTES ||
			( attributes & FILE_ATTRIBUTE_REPARSE_POINT ) != 0;
	}

	// whisper.cpp's modern GGML builds may load ggml-cuda.dll dynamically, so
	// that DLL is not necessarily present in the executable's PE import table.
	// Only accept the plugin beside the selected whisper.cpp executable; never
	// borrow a same-named plugin from the user's external llama.cpp runtime folder.
	inline bool locateBundledBackendPlugin( const std::wstring& applicationDirectory,
		std::wstring& pluginPath, std::wstring& reason )
	{
		pluginPath.clear();
		reason.clear();
		const std::wstring candidate = join( applicationDirectory, L"ggml-cuda.dll" );
		const DWORD attributes = GetFileAttributesW( candidate.c_str() );
		if( attributes == INVALID_FILE_ATTRIBUTES )
		{
			const DWORD error = GetLastError();
			if( error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND )
				return true; // Static CUDA builds need no dynamic backend plugin.
			reason = L"The bundled CUDA backend plugin could not be inspected safely.";
			return false;
		}
		if( ( attributes & ( FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT ) ) != 0 )
		{
			reason = L"The bundled ggml-cuda.dll must be a regular file, not a directory or reparse point.";
			return false;
		}
		if( !canonicalPath( candidate, pluginPath ) )
		{
			reason = L"The bundled CUDA backend plugin path could not be canonicalized safely.";
			return false;
		}
		return true;
	}

	// A selected folder may be either a normal Toolkit root or a runtime bundle
	// containing the CUDA DLLs directly. Prefer direct DLLs when present; otherwise
	// use the conventional Toolkit bin directory, or recursively scan the root.
	inline bool hasDirectDlls( const std::wstring& directory )
	{
		WIN32_FIND_DATAW data{};
		HANDLE find = FindFirstFileW( join( directory, L"*.dll" ).c_str(), &data );
		if( find == INVALID_HANDLE_VALUE ) return false;
		bool found = false;
		do
		{
			if( ( data.dwFileAttributes &
				( FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT ) ) == 0 )
			{
				found = true;
				break;
			}
		} while( FindNextFileW( find, &data ) );
		FindClose( find );
		return found;
	}

	inline bool selectRuntimeDirectory( const std::wstring& selectedRoot,
		std::wstring& runtimeDirectory, std::wstring& reason )
	{
		runtimeDirectory.clear();
		reason.clear();
		std::wstring canonicalRoot;
		if( selectedRoot.empty() || !canonicalPath( selectedRoot, canonicalRoot ) ||
			!directoryExists( canonicalRoot ) || isReparsePoint( canonicalRoot ) )
		{
			reason = L"Select an existing, non-reparse CUDA runtime DLL folder or Toolkit root.";
			return false;
		}
		if( hasDirectDlls( canonicalRoot ) )
		{
			runtimeDirectory = std::move( canonicalRoot );
			return true;
		}
		const std::wstring toolkitBin = join( canonicalRoot, L"bin" );
		if( directoryExists( toolkitBin ) )
		{
			if( isReparsePoint( toolkitBin ) )
			{
				reason = L"The selected CUDA Toolkit bin directory is a reparse point and cannot be scanned safely.";
				return false;
			}
			runtimeDirectory = toolkitBin;
		}
		else
			runtimeDirectory = std::move( canonicalRoot );
		return true;
	}

	inline bool collectDlls( const std::wstring& directory,
		std::map<std::wstring, std::vector<std::wstring>, CaseInsensitiveLess>& files,
		unsigned depth, std::size_t& count )
	{
		if( depth > 10 || count > 32768 || isReparsePoint( directory ) ) return false;
		WIN32_FIND_DATAW data{};
		HANDLE find = FindFirstFileW( join( directory, L"*" ).c_str(), &data );
		if( find == INVALID_HANDLE_VALUE ) return false;
		do
		{
			if( wcscmp( data.cFileName, L"." ) == 0 || wcscmp( data.cFileName, L".." ) == 0 )
				continue;
			if( ( data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT ) != 0 )
				continue;
			const std::wstring full = join( directory, data.cFileName );
			if( ( data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0 )
			{
				if( !collectDlls( full, files, depth + 1, count ) )
				{
					FindClose( find );
					return false;
				}
				continue;
			}
			if( ++count > 32768 )
			{
				FindClose( find );
				return false;
			}
			const std::wstring name = lower( data.cFileName );
			if( name.size() > 4 && name.substr( name.size() - 4 ) == L".dll" )
				files[name].push_back( full );
		} while( FindNextFileW( find, &data ) );
		const DWORD error = GetLastError();
		FindClose( find );
		return error == ERROR_NO_MORE_FILES;
	}

	inline bool probeDriver( Result& result )
	{
		struct DriverModule
		{
			HMODULE value = nullptr;
			~DriverModule() { if( value != nullptr ) FreeLibrary( value ); }
		} driver;
		driver.value = LoadLibraryExW( L"nvcuda.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32 );
		if( driver.value == nullptr )
		{
			result.reason = L"The NVIDIA display driver DLL nvcuda.dll was not found in Windows System32.";
			return false;
		}
		using CuInit = int ( __stdcall* )( unsigned int );
		using CuCount = int ( __stdcall* )( int* );
		using CuVersion = int ( __stdcall* )( int* );
		using CuName = int ( __stdcall* )( char*, int, int );
		using CuCapability = int ( __stdcall* )( int*, int*, int );
		const auto init = reinterpret_cast<CuInit>( GetProcAddress( driver.value, "cuInit" ) );
		const auto count = reinterpret_cast<CuCount>( GetProcAddress( driver.value, "cuDeviceGetCount" ) );
		const auto version = reinterpret_cast<CuVersion>( GetProcAddress( driver.value, "cuDriverGetVersion" ) );
		const auto name = reinterpret_cast<CuName>( GetProcAddress( driver.value, "cuDeviceGetName" ) );
		const auto capability = reinterpret_cast<CuCapability>( GetProcAddress( driver.value, "cuDeviceComputeCapability" ) );
		if( init == nullptr || count == nullptr || version == nullptr ||
			name == nullptr || capability == nullptr )
		{
			result.reason = L"The NVIDIA driver does not expose the complete CUDA Driver API required for device verification.";
			return false;
		}
		int driverVersion = 0, deviceCount = 0;
		if( init( 0 ) != 0 || version( &driverVersion ) != 0 ||
			count( &deviceCount ) != 0 || deviceCount <= 0 || deviceCount > 64 )
		{
			result.reason = L"The NVIDIA driver could not initialize or enumerate a bounded CUDA device list.";
			return false;
		}
		result.driverVersion = driverVersion;
		// Require the CUDA 12.4 Driver API level for the full 12.4 runtime feature set.
		// This is cuDriverGetVersion's API capability value, not the display-driver package version.
		if( driverVersion < 12040 )
		{
			result.reason = L"The NVIDIA driver exposes an older CUDA Driver API; full CUDA 12.4 runtime compatibility requires API level 12.4 or newer.";
			return false;
		}
		for( int i = 0; i < deviceCount; ++i )
		{
			Device device;
			device.index = i;
			char deviceName[ 256 ]{};
			if( name( deviceName, static_cast<int>( sizeof( deviceName ) ), i ) != 0 ||
				deviceName[0] == '\0' ||
				capability( &device.computeMajor, &device.computeMinor, i ) != 0 ||
				device.computeMajor <= 0 || device.computeMinor < 0 )
			{
				result.devices.clear();
				result.reason = L"The NVIDIA driver could not return a valid name and compute capability for every CUDA device.";
				return false;
			}
			device.name.assign( deviceName, deviceName + strlen( deviceName ) );
			result.devices.push_back( std::move( device ) );
		}
		return true;
	}

	inline bool scan( const std::wstring& executablePath, std::wstring toolkitRoot,
		const std::wstring& applicationDirectory, bool requireDevice, Result& result )
	{
		result = {};
		if( toolkitRoot.empty() )
		{
			std::vector<wchar_t> env( 32768 );
			const DWORD length = GetEnvironmentVariableW( L"CUDA_PATH", env.data(),
				static_cast<DWORD>( env.size() ) );
			if( length > 0 && length < env.size() )
				toolkitRoot.assign( env.data(), length );
		}
		std::wstring runtimeDirectory;
		if( !selectRuntimeDirectory( toolkitRoot, runtimeDirectory, result.reason ) )
			return false;
		if( !fileExists( executablePath ) )
		{
			result.reason = L"The bundled classic whisper.cpp CUDA executable is missing.";
			return false;
		}
		std::wstring canonicalExecutable, canonicalAppDir;
		if( !canonicalPath( executablePath, canonicalExecutable ) ||
			!canonicalPath( applicationDirectory.empty() ? parentDirectory( executablePath ) : applicationDirectory,
				canonicalAppDir ) || isReparsePoint( canonicalAppDir ) )
		{
			result.reason = L"The CUDA executable or application directory could not be canonicalized safely.";
			return false;
		}
		const std::wstring appDir = std::move( canonicalAppDir );
		wchar_t systemBuffer[ 32768 ]{};
		const UINT systemLength = GetSystemDirectoryW( systemBuffer, static_cast<UINT>( std::size( systemBuffer ) ) );
		if( systemLength == 0 || systemLength >= std::size( systemBuffer ) )
		{
			result.reason = L"Windows System32 could not be resolved.";
			return false;
		}
		const std::wstring systemDirectory( systemBuffer, systemLength );

		std::map<std::wstring, std::vector<std::wstring>, CaseInsensitiveLess> candidates;
		std::size_t fileCount = 0;
		if( !collectDlls( runtimeDirectory, candidates, 0, fileCount ) )
		{
			result.reason = L"The selected CUDA DLL folder could not be scanned safely (reparse points are not followed; folder depth and file count are bounded).";
			return false;
		}

		std::wstring backendPluginPath;
		if( !locateBundledBackendPlugin( appDir, backendPluginPath, result.reason ) )
			return false;
		if( !backendPluginPath.empty() )
		{
			PeImage pluginImage;
			if( !inspectPe( backendPluginPath, pluginImage, result.reason ) )
				return false;
			result.backendPluginPath = backendPluginPath;
			result.resolvedFiles.push_back( backendPluginPath );
		}
		std::vector<std::wstring> pending{ canonicalExecutable };
		if( !backendPluginPath.empty() )
			pending.push_back( backendPluginPath );
		std::set<std::wstring, CaseInsensitiveLess> visited;
		std::set<std::wstring, CaseInsensitiveLess> searchDirectories;
		if( !backendPluginPath.empty() )
			searchDirectories.insert( appDir );
		bool sawCudaRuntime = false;
		for( std::size_t cursor = 0; cursor < pending.size(); ++cursor )
		{
			const std::wstring current = pending[cursor];
			if( !visited.insert( current ).second ) continue;
			if( visited.size() > 4096 )
			{
				result.reason = L"The CUDA dependency graph exceeded its safety bound.";
				return false;
			}
			PeImage image;
			if( !inspectPe( current, image, result.reason ) ) return false;
			for( const std::wstring& imported : image.imports )
			{
				const std::wstring name = lower( imported );
				if( isApiSet( name ) ) continue;
				if( name == L"nvcuda.dll" )
				{
					// The driver DLL belongs to the installed display driver, never the Toolkit.
					if( !fileExists( join( systemDirectory, name ) ) && requireDevice )
					{
						result.reason = L"The NVIDIA driver-owned nvcuda.dll is missing from System32; it must not be copied from the Toolkit.";
						return false;
					}
					continue;
				}
				const std::wstring appCandidate = join( appDir, imported );
				if( fileExists( appCandidate ) )
				{
					pending.push_back( appCandidate );
					continue;
				}
				const std::wstring systemCandidate = join( systemDirectory, imported );
				if( fileExists( systemCandidate ) ) continue;

				auto found = candidates.find( name );
				if( found == candidates.end() || found->second.empty() )
				{
					result.reason = L"Missing CUDA dependency in the selected runtime folder: " + imported;
					return false;
				}
				if( found->second.size() != 1 )
				{
					result.reason = L"Multiple copies of " + imported +
						L" exist under the selected folder. Select the exact runtime/version folder, not a parent containing multiple copies.";
					return false;
				}
				const std::wstring dependencyPath = found->second.front();
				PeImage dependency;
				if( !inspectPe( dependencyPath, dependency, result.reason ) ) return false;
				if( isCudaCoreDll( name ) )
				{
					FileVersion version;
					if( !getFileVersion( dependencyPath, version ) ||
						version.major != 12 || version.minor < 4 )
					{
						result.reason = L"CUDA runtime version mismatch for " + imported +
							L"; CUDA 12.4 or newer within major version 12 is required.";
						return false;
					}
					sawCudaRuntime = true;
				}
				searchDirectories.insert( parentDirectory( dependencyPath ) );
				result.resolvedFiles.push_back( dependencyPath );
				pending.push_back( dependencyPath );
			}
		}
		if( !sawCudaRuntime )
		{
			result.reason = L"The CUDA executable dependency closure does not contain a CUDA 12.4 runtime library (cudart or cuBLAS).";
			return false;
		}
		if( requireDevice && !probeDriver( result ) ) return false;

		for( const auto& directory : searchDirectories )
		{
			std::wstring canonicalDirectory;
			if( !canonicalPath( directory, canonicalDirectory ) ||
				canonicalDirectory.find( L';' ) != std::wstring::npos )
			{
				result.reason = L"A resolved CUDA DLL directory cannot be represented safely in the child PATH.";
				return false;
			}
			if( !result.searchPath.empty() ) result.searchPath.push_back( L';' );
			result.searchPath += canonicalDirectory;
		}
		result.ready = true;
		result.reason = L"CUDA 12.4+ dependency closure and x64 architecture verified";
		if( requireDevice )
		{
			result.reason += L"; NVIDIA driver ready; devices: ";
			result.reason += std::to_wstring( result.devices.size() );
		}
		return true;
	}
} }
