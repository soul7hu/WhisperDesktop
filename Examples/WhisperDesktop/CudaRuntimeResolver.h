#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <winnt.h>
#include <winver.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstddef>
#include <cwctype>
#include <iterator>
#include <limits>
#include <utility>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "WindowsFileHash.h"
#pragma comment(lib, "Version.lib")

// WTL-free CUDA runtime discovery for pinned whisper.cpp and transcribe.cpp builds.
// It inspects only the executable's recursive PE import closure. It never
// copies Toolkit DLLs and never loads Toolkit DLLs into the desktop process.
// scan() returns a hashed closure but deliberately leaves PATH empty. The host
// creates same-volume hard links for only the resolved runtime DLLs and exposes
// those private staging directories; it never exposes the 1.4 GB source folder.
// A build manifest explicitly lists LoadLibrary-only dependencies.
namespace WhisperDesktop { namespace CudaRuntimeResolver
{
	struct BuildSpec
	{
		const char* engineName;
		const char* engineCommit;
		const char* ggmlIdentity;
		const char* requiredCudaArchitecture;
	};
	constexpr BuildSpec classicWhisperBuildSpec() noexcept
	{
		return { "whisper.cpp", "96ec4d9823e9d0211944172da35f9f29134af990",
				"tree:95cd75075ba54801c6e80258f78719fa594fd18c", "86" };
	}
	constexpr BuildSpec transcribeCppBuildSpec() noexcept
	{
		return { "transcribe.cpp", "fcdf11ce393741db1bf7a84c9d3b6d74c6684866",
				"tree:ecd3d8ca0a60305f2be05597782071fdac5850eb", "86" };
	}
	struct Device
	{
		int index = -1; // CUDA Driver API ordinal, not a transcribe.cpp registry index
		std::wstring name;
		int computeMajor = 0;
		int computeMinor = 0;
		std::string uuid;
		std::string pciBusId;
	};

	inline std::string normalizeDeviceUuid( const std::string& value )
	{
		std::string normalized;
		normalized.reserve( 32 );
		for( const unsigned char c : value )
		{
			if( c >= '0' && c <= '9' ) normalized.push_back( static_cast<char>( c ) );
			else if( c >= 'a' && c <= 'f' ) normalized.push_back( static_cast<char>( c ) );
			else if( c >= 'A' && c <= 'F' ) normalized.push_back( static_cast<char>( c - 'A' + 'a' ) );
		}
		return normalized;
	}

	inline bool supportsDevice( const Device& device,
		const std::vector<std::pair<int, int>>& architectures ) noexcept
	{
		return std::any_of( architectures.begin(), architectures.end(),
			[&]( const std::pair<int, int>& architecture )
			{
				return device.computeMajor == architecture.first &&
					device.computeMinor >= architecture.second;
			} );
	}

	struct Result
	{
		bool ready = false;
		std::wstring reason;
		std::wstring searchPath;
		std::vector<std::wstring> resolvedFiles;
		std::vector<std::wstring> runtimeFiles;
		std::vector<std::string> resolvedFileHashes;
		std::vector<WindowsFileHash::FileIdentity> resolvedFileIdentities;
		// The dynamically loaded ggml CUDA backend must come from the same app bundle as the executable.
		std::wstring backendPluginPath;
		std::vector<Device> devices;
		int driverVersion = 0;
		std::string fingerprint;
		std::string pluginBuildIdentity;
		std::string minimumRuntimeVersion;
		std::vector<std::pair<int, int>> supportedComputeArchitectures;
		std::wstring runtimeDirectory;
		bool skippedUnreadableRuntimeDirectories = false;
	};

	struct PeImage
	{
		HANDLE file = INVALID_HANDLE_VALUE;
		HANDLE mapping = nullptr;
		const unsigned char* bytes = nullptr;
		std::size_t length = 0;
		std::vector<std::wstring> imports;
		std::vector<IMAGE_SECTION_HEADER> sections;
		IMAGE_NT_HEADERS64 nt{};
		WORD machine = 0;

		PeImage() = default;
		PeImage( const PeImage& ) = delete;
		PeImage& operator=( const PeImage& ) = delete;
		~PeImage() { reset(); }
		void reset() noexcept
		{
			if( bytes != nullptr ) UnmapViewOfFile( bytes );
			if( mapping != nullptr ) CloseHandle( mapping );
			if( file != INVALID_HANDLE_VALUE ) CloseHandle( file );
			bytes = nullptr; length = 0; mapping = nullptr; file = INVALID_HANDLE_VALUE;
			imports.clear(); sections.clear(); nt = {}; machine = 0;
		}
	};

	struct FileVersion
	{
		unsigned major = 0, minor = 0, build = 0, revision = 0;
	};

	inline bool isNullImportDescriptor( const IMAGE_IMPORT_DESCRIPTOR& descriptor ) noexcept
	{
		return descriptor.Characteristics == 0 && descriptor.TimeDateStamp == 0 &&
			descriptor.ForwarderChain == 0 && descriptor.Name == 0 && descriptor.FirstThunk == 0;
	}

	struct DelayImportDescriptor
	{
		DWORD attributes, name, module, iat, names, boundIat, unloadIat, timestamp;
	};
	static_assert( sizeof( DelayImportDescriptor ) == 8 * sizeof( DWORD ),
		"PE delay-import descriptor layout must be eight DWORDs" );

	inline bool isNullDelayImportDescriptor( const DelayImportDescriptor& descriptor ) noexcept
	{
		return descriptor.attributes == 0 && descriptor.name == 0 && descriptor.module == 0 &&
			descriptor.iat == 0 && descriptor.names == 0 && descriptor.boundIat == 0 &&
			descriptor.unloadIat == 0 && descriptor.timestamp == 0;
	}

	// NVIDIA's Windows CUDA DLL VERSIONINFO commonly uses 6.14.11.12040 for
	// CUDA 12.4.0 (cudart) or 6.14.11.1245 for CUDA 12.4.5 (cuBLAS). The CUDA
	// release is encoded in the product-private/revision word, not the leading
	// 6.14 resource-version components.
	inline bool decodeCudaDllVersion( unsigned productMajor, unsigned productMinor,
		unsigned productBuild, unsigned productRevision, FileVersion& version ) noexcept
	{
		version = {};
		if( productMajor >= 10 )
		{
			version = { productMajor, productMinor, productBuild, productRevision };
			return true;
		}
		if( productRevision >= 10000 )
		{
			version.major = productRevision / 1000;
			version.minor = ( productRevision % 1000 ) / 10;
			version.build = productRevision % 10;
		}
		else if( productRevision >= 1000 )
		{
			version.major = productRevision / 100;
			version.minor = ( productRevision / 10 ) % 10;
			version.build = productRevision % 10;
		}
		return version.major >= 10;
	}

	inline bool parseMinimumRuntimeVersion( const std::string& value, FileVersion& version ) noexcept
	{
		version = {};
		const std::size_t dot = value.find( '.' );
		if( dot == std::string::npos || dot == 0 || dot + 1 == value.size() ||
			value.find( '.', dot + 1 ) != std::string::npos ) return false;
		const auto parsePart = [&]( std::size_t first, std::size_t last, unsigned& output ) noexcept
		{
			output = 0;
			for( std::size_t i = first; i < last; ++i )
			{
				const char c = value[i];
				if( c < '0' || c > '9' ) return false;
				const unsigned digit = static_cast<unsigned>( c - '0' );
				if( output > ( (std::numeric_limits<unsigned>::max)() - digit ) / 10u ) return false;
				output = output * 10u + digit;
			}
			return true;
		};
		if( !parsePart( 0, dot, version.major ) ||
			!parsePart( dot + 1, value.size(), version.minor ) ) return false;
		return version.major > 12 || ( version.major == 12 && version.minor >= 4 );
	}

	inline bool versionAtLeast( const FileVersion& actual, const FileVersion& required ) noexcept
	{
		return actual.major > required.major ||
			( actual.major == required.major && actual.minor >= required.minor );
	}

	inline bool parseCudaArchitectureList( const std::string& value,
		std::vector<std::pair<int, int>>& architectures )
	{
		architectures.clear();
		if( value.empty() || value.back() == ';' ) return false;
		std::set<unsigned> seen;
		std::size_t offset = 0;
		while( offset < value.size() )
		{
			const std::size_t end = value.find( ';', offset );
			const std::string token = value.substr( offset,
				end == std::string::npos ? std::string::npos : end - offset );
			if( token.size() < 2 || token.size() > 3 ) return false;
			unsigned architecture = 0;
			for( const char c : token )
			{
				if( c < '0' || c > '9' ) return false;
				architecture = architecture * 10u + static_cast<unsigned>( c - '0' );
			}
			if( architecture < 50 || architecture > 999 || !seen.insert( architecture ).second ) return false;
			architectures.emplace_back( static_cast<int>( architecture / 10u ),
				static_cast<int>( architecture % 10u ) );
			if( end == std::string::npos ) break;
			offset = end + 1;
		}
		std::sort( architectures.begin(), architectures.end() );
		return !architectures.empty();
	}

	struct CaseInsensitiveLess
	{
		bool operator()( const std::wstring& a, const std::wstring& b ) const noexcept
		{
			return _wcsicmp( a.c_str(), b.c_str() ) < 0;
		}
	};

	template<class T>
	inline bool readStruct( const PeImage& image, std::size_t offset, T& value ) noexcept
	{
		if( image.bytes == nullptr || offset > image.length || sizeof( T ) > image.length - offset )
			return false;
		std::memcpy( &value, image.bytes + offset, sizeof( T ) );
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

	inline bool readCString( const PeImage& image,
		std::size_t offset, std::size_t available, std::wstring& value )
	{
		if( image.bytes == nullptr || offset >= image.length || available == 0 ) return false;
		const std::size_t limit = (std::min)( available,
			(std::min)( image.length - offset, static_cast<std::size_t>( 260 ) ) );
		std::string narrow;
		for( std::size_t i = 0; i < limit; ++i )
		{
			const unsigned char c = image.bytes[offset + i];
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
			if( address >= image.length ) return false;
			const std::uint64_t headerAvailable = image.nt.OptionalHeader.SizeOfHeaders - address;
			const std::uint64_t fileAvailable = image.length - static_cast<std::size_t>( address );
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
			if( raw >= image.length ) return false;
			const std::uint64_t sectionAvailable = section.SizeOfRawData - delta;
			const std::uint64_t fileAvailable = image.length - static_cast<std::size_t>( raw );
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
			if( !readStruct( image, p, descriptor ) ) return false;
				if( descriptor.Name == 0 )
					return isNullImportDescriptor( descriptor );
			std::size_t nameOffset = 0, nameAvailable = 0;
			std::wstring name;
			if( !rvaToOffset( image, descriptor.Name, 1, nameOffset, nameAvailable ) ||
				!readCString( image, nameOffset, nameAvailable, name ) ||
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
		if( directory.VirtualAddress == 0 && directory.Size == 0 ) return true;
		if( directory.VirtualAddress == 0 || directory.Size < sizeof( DelayImportDescriptor ) ||
			directory.Size > 16u * 1024u * 1024u ) return false;
		std::size_t offset = 0, available = 0;
		if( !rvaToOffset( image, directory.VirtualAddress, directory.Size, offset, available ) )
			return false;
		const std::size_t limit = offset + directory.Size;
		for( std::size_t p = offset, count = 0;
			p <= limit - sizeof( DelayImportDescriptor ) && count < 4096;
			p += sizeof( DelayImportDescriptor ), ++count )
		{
			DelayImportDescriptor descriptor{};
			if( !readStruct( image, p, descriptor ) ) return false;
			if( descriptor.name == 0 )
				return isNullDelayImportDescriptor( descriptor );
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
				!readCString( image, nameOffset, nameAvailable, name ) ||
				!isSafeDllName( name ) )
				return false;
			image.imports.push_back( std::move( name ) );
		}
		return false;
	}

	inline bool inspectPe( const std::wstring& path, PeImage& image, std::wstring& reason )
	{
		image.reset();
		const DWORD attributes = GetFileAttributesW( path.c_str() );
		if( attributes == INVALID_FILE_ATTRIBUTES ||
			( attributes & ( FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT ) ) != 0 )
		{
			reason = L"Dependency is missing, a directory, or a reparse point: " + path;
			return false;
		}
		image.file = CreateFileW( path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
			OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, nullptr );
		if( image.file == INVALID_HANDLE_VALUE )
		{
			reason = L"Cannot open dependency: " + path;
			return false;
		}
		LARGE_INTEGER fileSize{};
		if( !GetFileSizeEx( image.file, &fileSize ) || fileSize.QuadPart <
			static_cast<LONGLONG>( sizeof( IMAGE_DOS_HEADER ) ) ||
			static_cast<unsigned long long>( fileSize.QuadPart ) > 16ULL * 1024ULL * 1024ULL * 1024ULL ||
			static_cast<unsigned long long>( fileSize.QuadPart ) > (std::numeric_limits<std::size_t>::max)() )
		{
			reason = L"Invalid or excessively large PE image: " + path;
			return false;
		}
		image.length = static_cast<std::size_t>( fileSize.QuadPart );
		image.mapping = CreateFileMappingW( image.file, nullptr, PAGE_READONLY, 0, 0, nullptr );
		if( image.mapping == nullptr )
		{
			reason = L"Could not create a read-only PE mapping: " + path;
			return false;
		}
		image.bytes = static_cast<const unsigned char*>( MapViewOfFile( image.mapping, FILE_MAP_READ, 0, 0, 0 ) );
		if( image.bytes == nullptr )
		{
			reason = L"Could not map PE headers without allocating a whole-file buffer: " + path;
			return false;
		}
		IMAGE_DOS_HEADER dos{};
		if( !readStruct( image, 0, dos ) ||
			dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < 0 )
		{
			reason = L"File is not a valid Windows PE image: " + path;
			return false;
		}
		const std::size_t ntOffset = static_cast<std::size_t>( dos.e_lfanew );
		DWORD signature = 0;
		IMAGE_FILE_HEADER fileHeader{};
		if( !readStruct( image, ntOffset, signature ) ||
			signature != IMAGE_NT_SIGNATURE ||
			!readStruct( image, ntOffset + sizeof( DWORD ), fileHeader ) )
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
		if( optionalOffset > image.length ||
			fileHeader.SizeOfOptionalHeader > image.length - optionalOffset )
		{
			reason = L"Truncated PE optional header: " + path;
			return false;
		}
		IMAGE_OPTIONAL_HEADER64 optional{};
		std::memcpy( &optional, image.bytes + optionalOffset, sizeof( optional ) );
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
		if( sectionOffset > image.length ||
			sectionBytes > image.length - sectionOffset )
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
			if( !readStruct( image, sectionOffset + i * sizeof( IMAGE_SECTION_HEADER ),
				image.sections[i] ) )
			{
				reason = L"Could not read PE section table: " + path;
				return false;
			}
			const auto& section = image.sections[i];
			if( section.SizeOfRawData != 0 &&
				( section.PointerToRawData > image.length ||
					section.SizeOfRawData > image.length - section.PointerToRawData ) )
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

		inline bool inspectDllImage( const std::wstring& path, std::wstring& reason )
		{
			PeImage image;
			if( !inspectPe( path, image, reason ) ) return false;
			if( ( image.nt.FileHeader.Characteristics & IMAGE_FILE_DLL ) == 0 )
			{
				reason = L"A dependency named as a DLL is not marked as a Windows DLL: " + path;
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
			if( decodeCudaDllVersion( HIWORD( fixed->dwProductVersionMS ),
				LOWORD( fixed->dwProductVersionMS ), HIWORD( fixed->dwProductVersionLS ),
				LOWORD( fixed->dwProductVersionLS ), version ) )
				return true;
			return decodeCudaDllVersion( HIWORD( fixed->dwFileVersionMS ),
				LOWORD( fixed->dwFileVersionMS ), HIWORD( fixed->dwFileVersionLS ),
				LOWORD( fixed->dwFileVersionLS ), version );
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

	inline bool isCudaRuntimeDllName( const std::wstring& name )
	{
		const std::wstring value = lower( name );
		if( value == L"nvcuda.dll" ) return false; // Driver-owned; resolved only from System32.
		static const wchar_t* const prefixes[] = {
			L"cudart", L"cublas", L"nvrtc", L"nvjitlink", L"nvtoolsext", L"nvtx",
			L"cufft", L"curand", L"cusolver", L"cusparse", L"npp", L"nvjpeg", L"nvblas"
		};
		for( const wchar_t* prefix : prefixes )
			if( value.rfind( prefix, 0 ) == 0 ) return true;
		return false;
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

	// Pinned GGML builds may load ggml-cuda.dll dynamically, so
	// that DLL is not necessarily present in the executable's PE import table.
	// Only accept the plugin beside the selected engine executable; never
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

	inline bool readBoundedTextFile( const std::wstring& path, std::string& content )
	{
		content.clear();
		HANDLE file = CreateFileW( path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
			OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr );
		if( file == INVALID_HANDLE_VALUE ) return false;
		LARGE_INTEGER size{};
		const bool sized = GetFileSizeEx( file, &size ) != FALSE;
		if( !sized || size.QuadPart <= 0 || size.QuadPart > 16 * 1024 )
		{
			CloseHandle( file );
			return false;
		}
		try { content.resize( static_cast<std::size_t>( size.QuadPart ) ); }
		catch( ... ) { CloseHandle( file ); return false; }
		std::size_t offset = 0;
		while( offset < content.size() )
		{
			DWORD read = 0;
			const DWORD requested = static_cast<DWORD>( (std::min)( content.size() - offset,
				static_cast<std::size_t>( MAXDWORD ) ) );
			if( !ReadFile( file, content.data() + offset, requested, &read, nullptr ) || read == 0 )
			{
				CloseHandle( file ); content.clear(); return false;
			}
			offset += read;
		}
		CloseHandle( file );
		return true;
	}

	inline bool validSha256Text( const std::string& value ) noexcept
	{
		if( value.size() != 64 ) return false;
		for( char c : value )
			if( !( ( c >= '0' && c <= '9' ) || ( c >= 'a' && c <= 'f' ) ) ) return false;
		return true;
	}

	// This sidecar is generated beside a pinned CUDA executable. Exact source-tree
	// identity plus executable/plugin/companion hashes prevent accidentally loading
	// an unrelated llama.cpp GGML backend DLL; v5 also pins official-release provenance.
	inline bool validateBuildManifest( const std::wstring& executablePath,
		const std::wstring& applicationDirectory, const std::wstring& pluginPath,
		std::string& buildIdentity, std::vector<std::wstring>& runtimeAllowlist,
		std::vector<std::wstring>& dynamicDependencies, std::vector<std::wstring>& runtimeClosure,
		std::vector<std::wstring>& engineDependencies,
		std::vector<std::pair<int, int>>& cudaArchitectures, FileVersion& minimumRuntime, std::wstring& reason,
		const BuildSpec& buildSpec = classicWhisperBuildSpec(),
		const std::atomic<bool>* cancellation = nullptr )
	{
		const auto isCancelled = [&]() noexcept
		{
			return cancellation != nullptr && cancellation->load( std::memory_order_acquire );
		};
		if( isCancelled() )
		{
			reason = L"CUDA runtime verification was cancelled.";
			return false;
		}
		std::string content;
		const std::wstring manifestPath = join( applicationDirectory, L"cuda-backend.manifest" );
		const DWORD manifestAttributes = GetFileAttributesW( manifestPath.c_str() );
		if( manifestAttributes == INVALID_FILE_ATTRIBUTES )
		{
			reason = L"The CUDA executable has no readable cuda-backend.manifest; its pinned engine/GGML backend ABI cannot be authenticated.";
			return false;
		}
		if( ( manifestAttributes & ( FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT ) ) != 0 )
		{
			reason = L"The CUDA backend manifest must be a regular file, not a directory or reparse point.";
			return false;
		}
		if( isReparsePoint( executablePath ) )
		{
			reason = L"The selected CUDA executable must be a regular file, not a reparse point.";
			return false;
		}
		if( !readBoundedTextFile( manifestPath, content ) )
		{
			reason = L"The CUDA executable has no readable cuda-backend.manifest; its pinned engine/GGML backend ABI cannot be authenticated.";
			return false;
		}
		std::map<std::string, std::string> fields;
		std::size_t begin = 0;
		while( begin < content.size() )
		{
			const std::size_t end = content.find( '\n', begin );
			std::string line = content.substr( begin, end == std::string::npos ? std::string::npos : end - begin );
			if( !line.empty() && line.back() == '\r' ) line.pop_back();
			begin = end == std::string::npos ? content.size() : end + 1;
			if( line.empty() ) continue;
			const std::size_t equal = line.find( '=' );
			if( equal == std::string::npos || equal == 0 || equal + 1 == line.size() ||
				!fields.emplace( line.substr( 0, equal ), line.substr( equal + 1 ) ).second )
			{
				reason = L"The CUDA backend manifest is malformed or contains duplicate fields.";
				return false;
			}
		}
			const auto get = [&]( const char* key ) -> const std::string*
		{
			auto found = fields.find( key );
			return found == fields.end() ? nullptr : &found->second;
		};
			const std::string* format = get( "format" );
		const std::string* engine = get( "engine" );
		const std::string* engineCommit = get( "engine_commit" );
		const std::string* ggmlIdentity = get( "ggml_identity" );
		const std::string* mode = get( "mode" );
		const std::string* executableHash = get( "executable_sha256" );
		const std::string* pluginName = get( "plugin" );
		const std::string* pluginHash = get( "plugin_sha256" );
		const std::string* runtimeDlls = get( "runtime_dlls" );
		const std::string* dynamicDlls = get( "dynamic_dlls" );
		const std::string* runtimeClosureField = get( "runtime_closure" );
			const std::string* engineDlls = get( "engine_dlls" );
			const std::string* minimumRuntimeVersion = get( "cuda_min_runtime" );
			const std::string* cudaArchitectureList = get( "cuda_architectures" );
			const bool officialReleaseManifest = format != nullptr &&
				*format == "WhisperDesktop-CUDA-Backend-v5";
			if( format == nullptr ||
				( *format != "WhisperDesktop-CUDA-Backend-v4" && !officialReleaseManifest ) ||
			engine == nullptr || *engine != buildSpec.engineName ||
			engineCommit == nullptr || *engineCommit != buildSpec.engineCommit ||
			ggmlIdentity == nullptr || *ggmlIdentity != buildSpec.ggmlIdentity ||
			mode == nullptr || ( *mode != "static" && *mode != "dynamic" ) ||
			executableHash == nullptr || !validSha256Text( *executableHash ) ||
				pluginName == nullptr || pluginHash == nullptr || runtimeDlls == nullptr || dynamicDlls == nullptr || runtimeClosureField == nullptr ||
				engineDlls == nullptr || minimumRuntimeVersion == nullptr || cudaArchitectureList == nullptr ||
				!parseMinimumRuntimeVersion( *minimumRuntimeVersion, minimumRuntime ) )
		{
				reason = L"The CUDA backend manifest does not match the pinned engine/GGML build identity.";
			return false;
		}
			if( !parseCudaArchitectureList( *cudaArchitectureList, cudaArchitectures ) )
			{
				reason = L"The CUDA backend manifest contains an invalid CUDA architecture list.";
				return false;
			}
			if( officialReleaseManifest )
			{
				const std::string* provenance = get( "provenance" );
				const std::string* buildToolkit = get( "cuda_build_toolkit" );
				const std::string* upstreamMinimum = get( "cuda_upstream_min_runtime" );
				const std::string* bundleHash = get( "bundle_sha256" );
				const std::string* bundleSize = get( "bundle_size" );
				const std::string* bundleVersion = get( "bundle_version" );
				const std::string* bundleHeaderHash = get( "bundle_header_hash" );
				const std::string* bundleAsset = get( "bundle_asset" );
				const std::string* bundleContractLane = get( "bundle_contract_lane" );
				if( *engine != "transcribe.cpp" || *mode != "dynamic" || *pluginName != "ggml-cuda.dll" ||
					*cudaArchitectureList != "75;80;86;89;90" ||
					provenance == nullptr || *provenance != "official-release" ||
					buildToolkit == nullptr || *buildToolkit != "12.9.0" ||
					upstreamMinimum == nullptr || *upstreamMinimum != "12.1" ||
					bundleHash == nullptr || *bundleHash != "6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246" ||
					bundleSize == nullptr || *bundleSize != "260549781" ||
					bundleVersion == nullptr || *bundleVersion != "0.6.0" ||
					bundleHeaderHash == nullptr || *bundleHeaderHash != "bbf5386cbd965136" ||
					bundleAsset == nullptr || *bundleAsset != "windows-x86_64-cuda" ||
					bundleContractLane == nullptr || *bundleContractLane != "none" ||
					minimumRuntime.major < 12 || ( minimumRuntime.major == 12 && minimumRuntime.minor < 4 ) )
				{
					reason = L"The official transcribe.cpp CUDA release provenance is incomplete or does not match the pinned v0.6.0 native bundle.";
					return false;
				}
			}
			else if( get( "provenance" ) != nullptr || get( "bundle_sha256" ) != nullptr ||
				get( "cuda_build_toolkit" ) != nullptr || get( "cuda_upstream_min_runtime" ) != nullptr ||
				get( "bundle_size" ) != nullptr || get( "bundle_version" ) != nullptr ||
				get( "bundle_header_hash" ) != nullptr || get( "bundle_asset" ) != nullptr ||
				get( "bundle_contract_lane" ) != nullptr )
			{
				reason = L"The legacy CUDA backend manifest contains unversioned release-provenance fields.";
				return false;
			}
			std::vector<std::pair<int, int>> requiredArchitectures;
			if( buildSpec.requiredCudaArchitecture == nullptr ||
				!parseCudaArchitectureList( buildSpec.requiredCudaArchitecture, requiredArchitectures ) ||
				std::find( cudaArchitectures.begin(), cudaArchitectures.end(), requiredArchitectures.front() ) == cudaArchitectures.end() )
			{
				reason = L"The CUDA backend was not built for the required RTX 3050 Ti compute capability (8.6).";
				return false;
			}
		runtimeAllowlist.clear();
		if( *runtimeDlls == "none" || runtimeDlls->empty() || runtimeDlls->back() == ';' )
		{
			reason = L"The CUDA backend manifest must declare a non-empty CUDA runtime DLL allowlist.";
			return false;
		}
			std::size_t offset = 0;
			std::set<std::wstring, CaseInsensitiveLess> uniqueNames;
			while( offset < runtimeDlls->size() )
			{
				const std::size_t end = runtimeDlls->find( ';', offset );
				const std::string token = runtimeDlls->substr(
					offset, end == std::string::npos ? std::string::npos : end - offset );
					if( token.empty() || token.find_first_of( "\\/:" ) != std::string::npos ||
						token.find( ".." ) != std::string::npos || token.size() < 5 ||
						_stricmp( token.c_str() + token.size() - 4, ".dll" ) != 0 )
				{
					reason = L"The CUDA backend manifest contains an unsafe CUDA runtime allowlist DLL name.";
					return false;
				}
				const std::wstring name( token.begin(), token.end() );
				if( _wcsicmp( name.c_str(), L"nvcuda.dll" ) == 0 || !isCudaRuntimeDllName( name ) )
				{
					reason = L"The CUDA runtime allowlist contains a driver-owned or non-CUDA DLL name: " + name;
					return false;
				}
				if( !uniqueNames.insert( lower( name ) ).second )
				{
					reason = L"The CUDA backend manifest repeats a CUDA runtime allowlist DLL name.";
					return false;
				}
				runtimeAllowlist.push_back( name );
				if( end == std::string::npos ) break;
				offset = end + 1;
			}
		const auto allowlisted = [&]( const wchar_t* name )
		{
			return std::any_of( runtimeAllowlist.begin(), runtimeAllowlist.end(),
				[&]( const std::wstring& value ) { return _wcsicmp( value.c_str(), name ) == 0; } );
		};
		if( !allowlisted( L"cudart64_12.dll" ) || !allowlisted( L"cublas64_12.dll" ) ||
			!allowlisted( L"cublasLt64_12.dll" ) )
		{
			reason = L"The Windows CUDA runtime allowlist must explicitly include cudart64_12.dll, cublas64_12.dll and cublasLt64_12.dll.";
			return false;
		}
		dynamicDependencies.clear();
		if( *dynamicDlls != "none" )
		{
			if( dynamicDlls->empty() || dynamicDlls->back() == ';' )
			{
				reason = L"The CUDA backend manifest explicit dynamic DLL list has an empty entry.";
				return false;
			}
			offset = 0;
			std::set<std::wstring, CaseInsensitiveLess> uniqueDynamicNames;
			while( offset < dynamicDlls->size() )
			{
				const std::size_t end = dynamicDlls->find( ';', offset );
				const std::string token = dynamicDlls->substr(
					offset, end == std::string::npos ? std::string::npos : end - offset );
				if( token.empty() || token.find_first_of( "\\/:" ) != std::string::npos ||
					token.find( ".." ) != std::string::npos || token.size() < 5 ||
					_stricmp( token.c_str() + token.size() - 4, ".dll" ) != 0 )
				{
					reason = L"The CUDA backend manifest contains an unsafe explicitly dynamic DLL name.";
					return false;
				}
				const std::wstring name( token.begin(), token.end() );
				if( !isCudaRuntimeDllName( name ) || !uniqueDynamicNames.insert( lower( name ) ).second ||
					std::none_of( runtimeAllowlist.begin(), runtimeAllowlist.end(),
						[&]( const std::wstring& allowed ) { return _wcsicmp( allowed.c_str(), name.c_str() ) == 0; } ) )
				{
					reason = L"Every explicitly dynamic CUDA DLL must be unique and included in the runtime DLL allowlist.";
					return false;
				}
				dynamicDependencies.push_back( name );
				if( end == std::string::npos ) break;
				offset = end + 1;
			}
		}
		runtimeClosure.clear();
		if( *runtimeClosureField == "none" || runtimeClosureField->empty() || runtimeClosureField->back() == ';' )
		{
			reason = L"The CUDA backend manifest must declare the generated runtime dependency closure.";
			return false;
		}
		offset = 0;
		std::set<std::wstring, CaseInsensitiveLess> uniqueRuntimeClosure;
		while( offset < runtimeClosureField->size() )
		{
			const std::size_t end = runtimeClosureField->find( ';', offset );
			const std::string token = runtimeClosureField->substr(
				offset, end == std::string::npos ? std::string::npos : end - offset );
			if( token.empty() || token.find_first_of( "\\/:" ) != std::string::npos ||
				token.find( ".." ) != std::string::npos || token.size() < 5 ||
				_stricmp( token.c_str() + token.size() - 4, ".dll" ) != 0 )
			{
				reason = L"The CUDA backend manifest contains an unsafe runtime closure DLL name.";
				return false;
			}
			const std::wstring name( token.begin(), token.end() );
			if( !isCudaRuntimeDllName( name ) || !uniqueRuntimeClosure.insert( lower( name ) ).second ||
				std::none_of( runtimeAllowlist.begin(), runtimeAllowlist.end(),
					[&]( const std::wstring& allowed ) { return _wcsicmp( allowed.c_str(), name.c_str() ) == 0; } ) )
			{
				reason = L"The generated runtime closure must contain unique CUDA DLLs from the runtime allowlist.";
				return false;
			}
			runtimeClosure.push_back( name );
			if( end == std::string::npos ) break;
			offset = end + 1;
		}
		const auto coreInClosure = [&]( const wchar_t* name )
		{
			return std::any_of( runtimeClosure.begin(), runtimeClosure.end(),
				[&]( const std::wstring& value ) { return _wcsicmp( value.c_str(), name ) == 0; } );
		};
		if( !coreInClosure( L"cudart64_12.dll" ) && !coreInClosure( L"cublas64_12.dll" ) &&
			!coreInClosure( L"cublasLt64_12.dll" ) )
		{
			reason = L"The generated runtime dependency closure does not reach cudart, cuBLAS or cuBLASLt.";
			return false;
		}
		for( const auto& dynamicName : dynamicDependencies )
		{
			if( std::none_of( runtimeClosure.begin(), runtimeClosure.end(),
					[&]( const std::wstring& value ) { return _wcsicmp( value.c_str(), dynamicName.c_str() ) == 0; } ) )
			{
				reason = L"Every explicit dynamic CUDA dependency must be present in the generated runtime closure.";
				return false;
			}
		}
			engineDependencies.clear();
			if( *engineDlls != "none" )
			{
				if( engineDlls->back() == ';' )
				{
					reason = L"The CUDA backend manifest engine DLL list has an empty trailing entry.";
					return false;
				}
				std::size_t offset = 0;
				std::set<std::wstring, CaseInsensitiveLess> uniqueNames;
				while( offset < engineDlls->size() )
				{
					const std::size_t end = engineDlls->find( ';', offset );
					const std::string token = engineDlls->substr(
						offset, end == std::string::npos ? std::string::npos : end - offset );
					const std::size_t separator = token.find( ':' );
					if( token.empty() || separator == std::string::npos || separator == 0 ||
						token.find( ':', separator + 1 ) != std::string::npos ||
						!validSha256Text( token.substr( separator + 1 ) ) )
					{
						reason = L"The CUDA backend manifest contains a malformed engine companion DLL entry.";
						return false;
					}
					const std::string dllName = token.substr( 0, separator );
					if( dllName.find_first_of( "\\/:" ) != std::string::npos ||
						dllName.find( ".." ) != std::string::npos || dllName.size() < 5 ||
						_stricmp( dllName.c_str() + dllName.size() - 4, ".dll" ) != 0 )
					{
						reason = L"The CUDA backend manifest contains an unsafe engine companion DLL name.";
						return false;
					}
					const std::wstring wideName( dllName.begin(), dllName.end() );
					if( !uniqueNames.insert( wideName ).second ||
						( *mode == "dynamic" && _stricmp( dllName.c_str(), pluginName->c_str() ) == 0 ) )
					{
						reason = L"The CUDA backend manifest repeats a plugin or engine companion DLL name.";
						return false;
					}
					for( const auto& runtimeName : runtimeAllowlist )
					{
						if( _wcsicmp( runtimeName.c_str(), wideName.c_str() ) == 0 )
						{
							reason = L"A DLL cannot be declared as both an engine companion and a CUDA runtime dependency.";
							return false;
						}
					}
					const std::wstring path = join( applicationDirectory, wideName );
					if( !fileExists( path ) || isReparsePoint( path ) )
					{
						reason = L"A declared CUDA engine companion DLL is missing or is a reparse point: " + wideName;
						return false;
					}
					std::string actualHash;
					if( FAILED( WindowsFileHash::sha256File( path, actualHash, cancellation ) ) ||
						actualHash != token.substr( separator + 1 ) )
					{
						reason = isCancelled() ? L"CUDA runtime verification was cancelled." :
						L"A CUDA engine companion DLL SHA-256 does not match its backend manifest: " + wideName;
						return false;
					}
					engineDependencies.push_back( path );
					if( end == std::string::npos ) break;
					offset = end + 1;
				}
			}
		std::string actualExecutableHash;
		if( FAILED( WindowsFileHash::sha256File( executablePath, actualExecutableHash, cancellation ) ) ||
			actualExecutableHash != *executableHash )
		{
			reason = isCancelled() ? L"CUDA runtime verification was cancelled." :
			L"The CUDA executable SHA-256 does not match its backend build manifest.";
			return false;
		}
		if( *mode == "dynamic" )
		{
			if( pluginPath.empty() || *pluginName != "ggml-cuda.dll" || !validSha256Text( *pluginHash ) )
			{
				reason = L"The dynamic CUDA backend manifest does not identify the bundled ggml-cuda.dll.";
				return false;
			}
			std::string actualPluginHash;
			if( FAILED( WindowsFileHash::sha256File( pluginPath, actualPluginHash, cancellation ) ) ||
				actualPluginHash != *pluginHash )
			{
				reason = isCancelled() ? L"CUDA runtime verification was cancelled." :
				L"The bundled ggml-cuda.dll SHA-256 does not match the CUDA backend build manifest.";
				return false;
			}
			buildIdentity = std::string( buildSpec.engineName ) + "@" + *engineCommit + ";ggml=" + *ggmlIdentity +
				";mode=dynamic;plugin=" + actualPluginHash + ";engine-dlls=" + *engineDlls +
				";cuda-arch=" + *cudaArchitectureList + ";cuda-min-runtime=" + *minimumRuntimeVersion +
				";runtime-allowlist=" + *runtimeDlls + ";dynamic-dlls=" + *dynamicDlls +
				";runtime-closure=" + *runtimeClosureField;
				if( officialReleaseManifest )
				{
					buildIdentity += ";provenance=official-release;cuda-build-toolkit=" + *get( "cuda_build_toolkit" ) +
						";cuda-upstream-min-runtime=" + *get( "cuda_upstream_min_runtime" ) +
						";bundle-version=" + *get( "bundle_version" ) + ";bundle-sha256=" + *get( "bundle_sha256" ) +
						";bundle-size=" + *get( "bundle_size" ) + ";bundle-header-hash=" + *get( "bundle_header_hash" ) +
						";bundle-asset=" + *get( "bundle_asset" ) + ";bundle-contract-lane=" + *get( "bundle_contract_lane" );
				}
		}
		else
		{
			if( !pluginPath.empty() || *pluginName != "none" || *pluginHash != "none" )
			{
				reason = L"The static CUDA backend manifest conflicts with a dynamically bundled ggml-cuda.dll.";
				return false;
			}
			buildIdentity = std::string( buildSpec.engineName ) + "@" + *engineCommit + ";ggml=" + *ggmlIdentity +
				";mode=static;engine-dlls=" + *engineDlls + ";cuda-arch=" + *cudaArchitectureList +
				";cuda-min-runtime=" + *minimumRuntimeVersion + ";runtime-allowlist=" + *runtimeDlls +
				";dynamic-dlls=" + *dynamicDlls + ";runtime-closure=" + *runtimeClosureField;
				if( officialReleaseManifest )
				{
					buildIdentity += ";provenance=official-release;cuda-build-toolkit=" + *get( "cuda_build_toolkit" ) +
						";cuda-upstream-min-runtime=" + *get( "cuda_upstream_min_runtime" ) +
						";bundle-version=" + *get( "bundle_version" ) + ";bundle-sha256=" + *get( "bundle_sha256" ) +
						";bundle-size=" + *get( "bundle_size" ) + ";bundle-header-hash=" + *get( "bundle_header_hash" ) +
						";bundle-asset=" + *get( "bundle_asset" ) + ";bundle-contract-lane=" + *get( "bundle_contract_lane" );
				}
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
				reason = L"The selected CUDA runtime directory is a reparse point and cannot be scanned safely.";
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
		unsigned depth, std::size_t& count, bool& skippedUnreadable )
	{
		if( depth > 10 || count > 32768 || isReparsePoint( directory ) ) return false;
		WIN32_FIND_DATAW data{};
		HANDLE find = FindFirstFileW( join( directory, L"*" ).c_str(), &data );
		if( find == INVALID_HANDLE_VALUE )
		{
			const DWORD error = GetLastError();
			// A user-selected root must be readable. An unrelated child folder
			// may be protected by ACLs or disappear during a scan; skip that
			// child, but keep a warning so missing required DLLs still fail the
			// later dependency-closure validation with a precise diagnostic.
			if( depth != 0 && ( error == ERROR_ACCESS_DENIED ||
				error == ERROR_PATH_NOT_FOUND || error == ERROR_FILE_NOT_FOUND ) )
			{
				skippedUnreadable = true;
				return true;
			}
			return false;
		}
		do
		{
			if( wcscmp( data.cFileName, L"." ) == 0 || wcscmp( data.cFileName, L".." ) == 0 )
				continue;
			if( ( data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT ) != 0 )
				continue;
			const std::wstring full = join( directory, data.cFileName );
			if( ( data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0 )
			{
				if( _wcsicmp( data.cFileName, L".whisperdesktop-runtime-stage" ) == 0 )
					continue;
				if( !collectDlls( full, files, depth + 1, count, skippedUnreadable ) )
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

	// probeDriver() is called only by CudaDeviceProbe's short-lived child mode.
	// These foreign-code entry points are SEH-guarded as a second containment
	// boundary; a driver fault terminates the helper, not the desktop process.
	using CuInitFn = int( __stdcall* )( unsigned int );
	using CuCountFn = int( __stdcall* )( int* );
	using CuVersionFn = int( __stdcall* )( int* );
	using CuNameFn = int( __stdcall* )( char*, int, int );
	using CuCapabilityFn = int( __stdcall* )( int*, int*, int );
	struct DriverUuidBytes { unsigned char bytes[ 16 ]{}; };
	using CuUuidFn = int( __stdcall* )( DriverUuidBytes*, int );
	using CuPciBusIdFn = int( __stdcall* )( char*, int, int );

	inline HMODULE loadDriverLibrary() noexcept
	{
#if defined( _MSC_VER )
		__try
		{
			return LoadLibraryExW( L"nvcuda.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32 );
		}
		__except( EXCEPTION_EXECUTE_HANDLER )
		{
			return nullptr;
		}
#else
		return LoadLibraryExW( L"nvcuda.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32 );
#endif
	}

	template <typename Function, typename... Arguments>
	inline int callDriverApi( Function function, Arguments... arguments ) noexcept
	{
#if defined( _MSC_VER )
		__try
		{
			return function( arguments... );
		}
		__except( EXCEPTION_EXECUTE_HANDLER )
		{
			return -1;
		}
#else
		return function( arguments... );
#endif
	}

	inline bool probeDriver( Result& result, const FileVersion& minimumRuntime,
		const std::vector<std::pair<int, int>>& cudaArchitectures )
	{
		// Keep nvcuda.dll loaded for the lifetime of this helper process. The
		// Driver API may create worker threads and process-wide state during cuInit;
		// process exit safely reclaims them after the probe result is returned.
		static std::atomic<HMODULE> pinnedDriver{ nullptr };
		HMODULE driver = pinnedDriver.load( std::memory_order_acquire );
		if( driver == nullptr )
		{
			HMODULE loaded = loadDriverLibrary();
			if( loaded == nullptr )
			{
				result.reason = L"The NVIDIA display driver DLL nvcuda.dll was not found in Windows System32.";
				return false;
			}
			HMODULE expected = nullptr;
			if( pinnedDriver.compare_exchange_strong( expected, loaded,
				std::memory_order_acq_rel, std::memory_order_acquire ) )
				driver = loaded;
			else
			{
				// Another probe pinned its own reference concurrently. Release only
				// this unused extra LoadLibrary reference; the pinned one stays loaded.
				FreeLibrary( loaded );
				driver = expected;
			}
		}
		if( driver == nullptr )
		{
			result.reason = L"The NVIDIA display driver DLL nvcuda.dll was not found in Windows System32.";
			return false;
		}
		const auto init = reinterpret_cast<CuInitFn>( GetProcAddress( driver, "cuInit" ) );
		const auto count = reinterpret_cast<CuCountFn>( GetProcAddress( driver, "cuDeviceGetCount" ) );
		const auto version = reinterpret_cast<CuVersionFn>( GetProcAddress( driver, "cuDriverGetVersion" ) );
		const auto name = reinterpret_cast<CuNameFn>( GetProcAddress( driver, "cuDeviceGetName" ) );
		const auto capability = reinterpret_cast<CuCapabilityFn>( GetProcAddress( driver, "cuDeviceComputeCapability" ) );
		auto getUuid = reinterpret_cast<CuUuidFn>( GetProcAddress( driver, "cuDeviceGetUuid_v2" ) );
		if( getUuid == nullptr )
			getUuid = reinterpret_cast<CuUuidFn>( GetProcAddress( driver, "cuDeviceGetUuid" ) );
		const auto getPciBusId = reinterpret_cast<CuPciBusIdFn>( GetProcAddress( driver, "cuDeviceGetPCIBusId" ) );
		if( init == nullptr || count == nullptr || version == nullptr ||
			name == nullptr || capability == nullptr )
		{
			result.reason = L"The NVIDIA driver does not expose the complete CUDA Driver API required for device verification.";
			return false;
		}
		if( getUuid == nullptr )
		{
			result.reason = L"The NVIDIA driver does not expose cuDeviceGetUuid; CUDA device identity cannot be matched safely.";
			return false;
		}
		int driverVersion = 0, deviceCount = 0;
		if( callDriverApi( init, 0u ) != 0 || callDriverApi( version, &driverVersion ) != 0 ||
			callDriverApi( count, &deviceCount ) != 0 || deviceCount <= 0 || deviceCount > 64 )
		{
			result.reason = L"The NVIDIA driver could not initialize or enumerate a bounded CUDA device list.";
			return false;
		}
		result.driverVersion = driverVersion;
			// cuDriverGetVersion reports CUDA API capability as e.g. 12040 for 12.4.
			// Match the minimum runtime declared by this exact executable build.
			const int minimumDriverVersion = static_cast<int>( minimumRuntime.major * 1000u + minimumRuntime.minor * 10u );
			if( driverVersion < minimumDriverVersion )
		{
				result.reason = L"The NVIDIA driver exposes an older CUDA Driver API than this executable requires.";
			return false;
		}
		std::set<std::string> seenDeviceUuids;
		for( int i = 0; i < deviceCount; ++i )
		{
			Device device;
			device.index = i;
			char deviceName[ 256 ]{};
			if( callDriverApi( name, deviceName, static_cast<int>( sizeof( deviceName ) ), i ) != 0 ||
				deviceName[0] == '\0' ||
				callDriverApi( capability, &device.computeMajor, &device.computeMinor, i ) != 0 ||
				device.computeMajor <= 0 || device.computeMinor < 0 )
			{
				result.devices.clear();
				result.reason = L"The NVIDIA driver could not return a valid name and compute capability for every CUDA device.";
				return false;
			}
			device.name.assign( deviceName, deviceName + strlen( deviceName ) );
			{
				DriverUuidBytes uuid{};
				if( callDriverApi( getUuid, &uuid, i ) != 0 )
			{
					result.devices.clear();
					result.reason = L"The NVIDIA driver failed to return a stable UUID for every CUDA device.";
					return false;
				}
				static constexpr char hex[] = "0123456789abcdef";
				bool nonZeroUuid = false;
				device.uuid.reserve( 32 );
				for( unsigned char byte : uuid.bytes )
				{
					nonZeroUuid = nonZeroUuid || byte != 0;
					device.uuid.push_back( hex[byte >> 4] );
					device.uuid.push_back( hex[byte & 0x0F] );
				}
				if( !nonZeroUuid || !seenDeviceUuids.insert( device.uuid ).second )
				{
					result.devices.clear();
					result.reason = L"The NVIDIA driver returned an empty or duplicate CUDA device UUID.";
					return false;
				}
			}
			if( getPciBusId != nullptr )
			{
				char pciBusId[64]{};
				if( callDriverApi( getPciBusId, pciBusId, static_cast<int>( sizeof( pciBusId ) ), i ) == 0 )
					device.pciBusId = pciBusId;
			}
			result.devices.push_back( std::move( device ) );
		}
			if( std::none_of( result.devices.begin(), result.devices.end(),
				[&]( const Device& device ) { return supportsDevice( device, cudaArchitectures ); } ) )
			{
				result.reason = L"No detected CUDA device supports the executable's declared compute architecture (RTX 3050 Ti requires 8.6).";
				return false;
			}
			return true;
	}

	inline bool scan( const std::wstring& executablePath, std::wstring runtimeRoot,
		const std::wstring& applicationDirectory, Result& result,
		const BuildSpec& buildSpec = classicWhisperBuildSpec(),
		const std::atomic<bool>* cancellation = nullptr )
	{
		result = {};
		auto isCancelled = [&]() noexcept
		{
			return cancellation != nullptr && cancellation->load(std::memory_order_acquire);
		};
		if (isCancelled())
		{
			result.reason = L"CUDA runtime verification was cancelled.";
			return false;
		}
		if( runtimeRoot.empty() )
		{
			std::vector<wchar_t> env( 32768 );
			const DWORD length = GetEnvironmentVariableW( L"CUDA_PATH", env.data(),
				static_cast<DWORD>( env.size() ) );
			if( length > 0 && length < env.size() )
			runtimeRoot.assign( env.data(), length );
		}
		std::wstring runtimeDirectory;
		if( !selectRuntimeDirectory( runtimeRoot, runtimeDirectory, result.reason ) )
			return false;
		result.runtimeDirectory = runtimeDirectory;
		if( !fileExists( executablePath ) )
		{
				result.reason = L"The selected pinned CUDA executable is missing.";
			return false;
		}
		if( isReparsePoint( executablePath ) )
		{
			result.reason = L"The selected CUDA executable is a reparse point; select a regular authenticated engine file.";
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
		bool skippedUnreadableRuntimeDirectories = false;
		if( !collectDlls( runtimeDirectory, candidates, 0, fileCount,
			skippedUnreadableRuntimeDirectories ) )
		{
			result.reason = L"The selected CUDA DLL folder could not be scanned safely (reparse points are not followed; folder depth and file count are bounded).";
			return false;
		}

		std::wstring backendPluginPath;
		if( !locateBundledBackendPlugin( appDir, backendPluginPath, result.reason ) )
			return false;
		std::vector<std::wstring> runtimeAllowlist;
		std::vector<std::wstring> dynamicDependencies;
		std::vector<std::wstring> expectedRuntimeClosure;
		std::vector<std::wstring> engineDependencies;
			std::vector<std::pair<int, int>> cudaArchitectures;
		FileVersion minimumRuntime;
		if( !validateBuildManifest( canonicalExecutable, appDir, backendPluginPath,
				result.pluginBuildIdentity, runtimeAllowlist, dynamicDependencies, expectedRuntimeClosure,
				engineDependencies, cudaArchitectures, minimumRuntime,
			result.reason, buildSpec, cancellation ) )
			return false;
		result.minimumRuntimeVersion = std::to_string( minimumRuntime.major ) + "." +
			std::to_string( minimumRuntime.minor );
			result.supportedComputeArchitectures = cudaArchitectures;
		if( !backendPluginPath.empty() )
		{
			PeImage pluginImage;
			if( !inspectPe( backendPluginPath, pluginImage, result.reason ) )
				return false;
			if( ( pluginImage.nt.FileHeader.Characteristics & IMAGE_FILE_DLL ) == 0 )
			{
				result.reason = L"The bundled ggml-cuda backend plugin is not marked as a Windows DLL.";
				return false;
			}
			result.backendPluginPath = backendPluginPath;
			result.resolvedFiles.push_back( backendPluginPath );
		}
		result.resolvedFiles.push_back( canonicalExecutable );
		std::vector<std::wstring> pending{ canonicalExecutable };
		if( !backendPluginPath.empty() )
			pending.push_back( backendPluginPath );
		for( const auto& engineDependency : engineDependencies )
		{
			result.resolvedFiles.push_back( engineDependency );
			pending.push_back( engineDependency );
		}
		auto isDeclaredEngineDependency = [&]( const std::wstring& path )
		{
			return std::any_of( engineDependencies.begin(), engineDependencies.end(),
				[&]( const std::wstring& declared ) { return _wcsicmp( declared.c_str(), path.c_str() ) == 0; } );
		};
		auto isDeclaredRuntimeDependency = [&]( const std::wstring& name )
		{
			return std::any_of( runtimeAllowlist.begin(), runtimeAllowlist.end(),
				[&]( const std::wstring& declared ) { return _wcsicmp( declared.c_str(), name.c_str() ) == 0; } );
		};
			auto validateRuntimeDependencyVersion = [&]( const std::wstring& path,
				const std::wstring& imported )
			{
				FileVersion version;
				if( getFileVersion( path, version ) && versionAtLeast( version, minimumRuntime ) )
					return true;
				result.reason = L"CUDA runtime dependency version mismatch for " + imported +
					L"; the executable requires a newer CUDA runtime.";
				return false;
			};
		bool sawCudaRuntime = false;
		for( const auto& imported : dynamicDependencies )
		{
			const std::wstring name = lower( imported );
			if( isApiSet( name ) ) continue;
			if( !isDeclaredRuntimeDependency( imported ) )
			{
				result.reason = L"An explicitly dynamic CUDA dependency is not present in the runtime DLL allowlist: " + imported;
				return false;
			}
			auto found = candidates.find( name );
			if( found == candidates.end() || found->second.empty() )
			{
				result.reason = L"An explicitly dynamic CUDA dependency is missing from the selected runtime folder: " + imported;
				return false;
			}
			if( found->second.size() != 1 )
			{
				result.reason = L"Multiple copies of dynamically loaded CUDA dependency " + imported +
					L" exist under the selected folder; choose the exact runtime/version folder.";
				return false;
			}
			const std::wstring dependencyPath = found->second.front();
			PeImage dependency;
			if( !inspectPe( dependencyPath, dependency, result.reason ) ) return false;
			if( !validateRuntimeDependencyVersion( dependencyPath, imported ) ) return false;
				if( isCudaCoreDll( name ) ) sawCudaRuntime = true;
			result.runtimeFiles.push_back( dependencyPath );
			result.resolvedFiles.push_back( dependencyPath );
			pending.push_back( dependencyPath );
		}
		std::set<std::wstring, CaseInsensitiveLess> visited;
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
				if( _wcsicmp( current.c_str(), canonicalExecutable.c_str() ) != 0 &&
					( image.nt.FileHeader.Characteristics & IMAGE_FILE_DLL ) == 0 )
				{
					result.reason = L"A dependency named as a DLL is not marked as a Windows DLL: " + current;
					return false;
				}
			for( const std::wstring& imported : image.imports )
			{
				const std::wstring name = lower( imported );
				if( isApiSet( name ) ) continue;
				if( name == L"nvcuda.dll" )
				{
					// The driver DLL belongs to the installed display driver, never the Toolkit.
					const std::wstring driverPath = join( systemDirectory, name );
					if( !fileExists( driverPath ) )
					{
						result.reason = L"The NVIDIA driver-owned nvcuda.dll is missing from System32; it must not be copied from the Toolkit.";
						return false;
					}
					if( !inspectDllImage( driverPath, result.reason ) ) return false;
					result.resolvedFiles.push_back( driverPath );
					continue;
				}
				const std::wstring appCandidate = join( appDir, imported );
				if( fileExists( appCandidate ) )
				{
					if( isDeclaredRuntimeDependency( imported ) || isCudaRuntimeDllName( name ) )
					{
						result.reason = L"A CUDA runtime DLL is shadowed by the engine directory; runtime DLLs must come from the selected allowlisted folder: " + imported;
						return false;
					}
						const bool declaredPlugin = !backendPluginPath.empty() &&
							_wcsicmp( backendPluginPath.c_str(), appCandidate.c_str() ) == 0;
						if( !declaredPlugin && !isDeclaredEngineDependency( appCandidate ) &&
							!isDeclaredRuntimeDependency( imported ) )
						{
							result.reason = L"An application-directory DLL dependency is not authenticated by the CUDA backend manifest: " + imported;
							return false;
						}
						if( isCudaCoreDll( name ) ) sawCudaRuntime = true;
					result.resolvedFiles.push_back( appCandidate );
					pending.push_back( appCandidate );
					continue;
				}
				const std::wstring systemCandidate = join( systemDirectory, imported );
					if( fileExists( systemCandidate ) )
					{
						if( isDeclaredRuntimeDependency( imported ) || isCudaRuntimeDllName( name ) )
						{
							result.reason = L"A CUDA runtime DLL cannot be satisfied by System32; only the NVIDIA driver DLL may come from System32: " + imported;
							return false;
						}
						if( !inspectDllImage( systemCandidate, result.reason ) ) return false;
						result.resolvedFiles.push_back( systemCandidate );
						continue;
					}

				auto found = candidates.find( name );
				if( found == candidates.end() || found->second.empty() )
				{
					result.reason = L"Missing CUDA dependency in the selected runtime folder: " + imported;
					return false;
				}
					if( !isDeclaredRuntimeDependency( imported ) || !isCudaRuntimeDllName( name ) )
					{
						result.reason = L"A dependency resolved from the selected CUDA runtime folder is not a declared CUDA runtime DLL: " + imported;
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
				if( !validateRuntimeDependencyVersion( dependencyPath, imported ) ) return false;
					if( isCudaCoreDll( name ) ) sawCudaRuntime = true;
				result.runtimeFiles.push_back( dependencyPath );
				result.resolvedFiles.push_back( dependencyPath );
				pending.push_back( dependencyPath );
			}
		}
			// The manifest's generated runtime closure must exactly match the PE
			// static/delay imports plus explicit dynamic dependencies we resolved.
			std::map<std::wstring, std::wstring, CaseInsensitiveLess> actualRuntimePaths;
			for( const auto& path : result.runtimeFiles )
			{
				const std::size_t slash = path.find_last_of( L"\\/" );
				const std::wstring name = lower( slash == std::wstring::npos ? path : path.substr( slash + 1 ) );
				actualRuntimePaths[name] = path;
			}
			std::set<std::wstring, CaseInsensitiveLess> expectedRuntimeNames(
				expectedRuntimeClosure.begin(), expectedRuntimeClosure.end() );
			if( actualRuntimePaths.size() != expectedRuntimeNames.size() )
			{
				result.reason = L"The runtime DLL closure generated at build time does not match the runtime dependency closure found by the resolver.";
				return false;
			}
			result.runtimeFiles.clear();
			for( const auto& name : expectedRuntimeNames )
			{
				auto found = actualRuntimePaths.find( name );
				if( found == actualRuntimePaths.end() )
				{
					result.reason = L"The generated runtime closure contains a DLL not reached by the executable/plugin dependency scan: " + name;
					return false;
				}
				result.runtimeFiles.push_back( found->second );
			}

			if( !sawCudaRuntime )
		{
			result.reason = L"The CUDA executable dependency closure does not contain a declared CUDA runtime library (cudart or cuBLAS).";
			return false;
		}
		if( isCancelled() )
		{
			result.reason = L"CUDA runtime verification was cancelled.";
			return false;
		}

		// CUDA Runtime may load nvcuda.dll dynamically rather than through a
		// static PE import. Always include the System32 driver in the verified
		// snapshot so it is hashed and pinned through engine execution.
		const std::wstring verifiedDriverPath = join( systemDirectory, L"nvcuda.dll" );
		if( !fileExists( verifiedDriverPath ) || !inspectDllImage( verifiedDriverPath, result.reason ) )
		{
			if( result.reason.empty() )
				result.reason = L"The NVIDIA driver-owned nvcuda.dll is missing from System32.";
			return false;
		}
		result.resolvedFiles.push_back( verifiedDriverPath );

		// Hash every concrete file in the executable/plugin/runtime closure. Sort
		// by canonical case-insensitive path so the identity is deterministic even
		// when PE import traversal order changes between builds.
		std::map<std::wstring, std::wstring, CaseInsensitiveLess> orderedFiles;
		for( const auto& file : result.resolvedFiles )
		{
			std::wstring canonical;
			if( !canonicalPath( file, canonical ) )
			{
				result.reason = L"A resolved CUDA dependency path could not be canonicalized for identity.";
				return false;
			}
			orderedFiles.emplace( canonical, canonical );
		}
		result.resolvedFiles.clear();
		result.resolvedFileHashes.clear();
		result.resolvedFileIdentities.clear();
		std::string identity = "cuda-runtime-v5\n" + result.pluginBuildIdentity + "\n";
		for( const auto& entry : orderedFiles )
		{
			const std::wstring& file = entry.second;
			std::string digest, utf8Path;
			WindowsFileHash::FileIdentity fileIdentity;
			if( isCancelled() )
			{
				result.reason = L"CUDA runtime verification was cancelled.";
				return false;
			}
			if( FAILED( WindowsFileHash::sha256FileCached( file, digest, &fileIdentity, cancellation ) ) ||
				FAILED( WindowsFileHash::toUtf8( lower( file ), utf8Path ) ) )
			{
				result.reason = L"A resolved CUDA executable, plugin or runtime DLL could not be identity-verified and hashed.";
				return false;
			}
			FileVersion version{};
			const bool hasVersion = getFileVersion( file, version );
			identity += utf8Path + "\t" + digest + "\t" +
				( hasVersion ? std::to_string( version.major ) + "." +
					std::to_string( version.minor ) + "." + std::to_string( version.build ) + "." +
					std::to_string( version.revision ) : "no-version-resource" ) + "\n";
			result.resolvedFiles.push_back( file );
			result.resolvedFileHashes.push_back( std::move( digest ) );
			result.resolvedFileIdentities.push_back( fileIdentity );
		}
		if( FAILED( WindowsFileHash::sha256Text( identity, result.fingerprint ) ) )
		{
			result.reason = L"The CUDA runtime/plugin fingerprint could not be computed.";
			return false;
		}

		// Do not add the selected runtime root to PATH. The execution host stages
		// hard links for only the resolved DLL files immediately before launch.
		result.searchPath.clear();
		result.ready = true;
		result.reason = L"Pinned CUDA build identity, x64 dependency closure and required CUDA runtime " +
			std::wstring( result.minimumRuntimeVersion.begin(), result.minimumRuntimeVersion.end() ) + L"+ verified";
		result.skippedUnreadableRuntimeDirectories = skippedUnreadableRuntimeDirectories;
		if( skippedUnreadableRuntimeDirectories )
			result.reason += L"; warning: one or more inaccessible CUDA runtime subfolders were skipped";
		return true;
	}


	// Apply device identity returned by the isolated probe child. The static
	// scan above never loads nvcuda.dll or calls the CUDA Driver API.
	inline bool applyDriverIdentity( Result& result, int driverVersion, std::vector<Device> devices )
	{
		auto fail = [&]( const wchar_t* message )
		{
			result.ready = false;
			result.driverVersion = 0;
			result.devices.clear();
			result.reason = message;
			return false;
		};
		if( !result.ready || driverVersion <= 0 || devices.empty() )
			return fail( L"The isolated CUDA probe returned no valid driver or devices." );
		std::set<int> ordinals;
		std::set<std::string> uuids;
		bool compatible = false;
		for( const Device& device : devices )
		{
			const std::string uuid = normalizeDeviceUuid( device.uuid );
			const bool validPci = device.pciBusId.empty() ||
				( device.pciBusId.size() <= 64 && std::all_of( device.pciBusId.begin(), device.pciBusId.end(),
					[]( char c ) { return ( c >= '0' && c <= '9' ) || ( c >= 'a' && c <= 'f' ) ||
						( c >= 'A' && c <= 'F' ) || c == ':' || c == '.'; } ) );
			if( device.index < 0 || device.index >= 64 || device.name.empty() ||
				device.computeMajor <= 0 || device.computeMajor > 99 ||
				device.computeMinor < 0 || device.computeMinor > 99 ||
				uuid.size() != 32 || uuid != device.uuid || !validPci ||
				std::all_of( uuid.begin(), uuid.end(), []( char c ) { return c == '0'; } ) ||
				!std::all_of( uuid.begin(), uuid.end(), []( char c )
					{ return ( c >= '0' && c <= '9' ) || ( c >= 'a' && c <= 'f' ); } ) ||
				!ordinals.insert( device.index ).second || !uuids.insert( uuid ).second )
				return fail( L"The isolated CUDA probe returned an invalid or duplicate GPU identity." );
			if( supportsDevice( device, result.supportedComputeArchitectures ) ) compatible = true;
		}
		if( !compatible )
			return fail( L"No detected CUDA device supports the executable's declared compute architecture." );
		result.driverVersion = driverVersion;
		result.devices = std::move( devices );
		std::string identity = result.fingerprint + "\ndriver-api=" + std::to_string( driverVersion ) + "\n";
		for( const Device& device : result.devices )
		{
			std::string nameUtf8;
			if( FAILED( WindowsFileHash::toUtf8( device.name, nameUtf8 ) ) )
				return fail( L"The CUDA device identity could not be encoded safely." );
			identity += "device=" + std::to_string( device.index ) + "," + nameUtf8 + "," +
				std::to_string( device.computeMajor ) + "." + std::to_string( device.computeMinor ) +
				",uuid=" + device.uuid + ",pci=" + device.pciBusId + "\n";
		}
		if( FAILED( WindowsFileHash::sha256Text( identity, result.fingerprint ) ) )
			return fail( L"The CUDA runtime/plugin/device fingerprint could not be computed." );
		result.reason = L"CUDA runtime, plugin dependencies, NVIDIA driver and device identity verified; devices: ";
		result.reason += std::to_wstring( result.devices.size() );
		return true;
	}

	inline void cleanupSelectiveDependencies( std::vector<std::wstring>& stagedDirectories ) noexcept;


	inline void closePinnedFiles( std::vector<HANDLE>& pinnedFiles ) noexcept
	{
		for( HANDLE file : pinnedFiles )
			if( file != nullptr && file != INVALID_HANDLE_VALUE ) CloseHandle( file );
		pinnedFiles.clear();
	}

	inline HRESULT stageSelectiveDependencies( const Result& runtime,
		std::wstring& searchPath, std::vector<std::wstring>& stagedDirectories,
		std::vector<HANDLE>& pinnedFiles ) noexcept
	{
		searchPath.clear();
		stagedDirectories.clear();
		pinnedFiles.clear();
		struct Rollback
		{
			std::vector<std::wstring>& directories;
			std::vector<HANDLE>& files;
			bool committed = false;
			~Rollback()
			{
				if( !committed )
				{
					closePinnedFiles( files );
					cleanupSelectiveDependencies( directories );
				}
			}
		} rollback{ stagedDirectories, pinnedFiles };
		struct ScopedHandle
		{
			HANDLE value = INVALID_HANDLE_VALUE;
			~ScopedHandle() { if( value != INVALID_HANDLE_VALUE && value != nullptr ) CloseHandle( value ); }
			void release() noexcept { value = INVALID_HANDLE_VALUE; }
		};
		try
		{
			if( !runtime.ready || runtime.driverVersion <= 0 || runtime.devices.empty() ||
				runtime.runtimeFiles.empty() || runtime.resolvedFiles.empty() ||
				runtime.resolvedFiles.size() != runtime.resolvedFileHashes.size() ||
				runtime.resolvedFiles.size() != runtime.resolvedFileIdentities.size() )
				return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );

			pinnedFiles.reserve( runtime.resolvedFiles.size() + runtime.runtimeFiles.size() );
			for( std::size_t i = 0; i < runtime.resolvedFiles.size(); ++i )
			{
				ScopedHandle file;
				HRESULT openHr = WindowsFileHash::openRegularFileForStaging( runtime.resolvedFiles[i], file.value );
				if( FAILED( openHr ) ) return openHr;
				WindowsFileHash::FileIdentity identity;
				const auto& expectedIdentity = runtime.resolvedFileIdentities[i];
				if( !WindowsFileHash::getFileIdentity( file.value, identity ) ||
					!identity.sameStableIdentity( expectedIdentity ) )
					return HRESULT_FROM_WIN32( ERROR_FILE_INVALID );
				// ChangeTime is useful when stable, but some filesystems/drivers
				// report it inconsistently across handles. If it differs, retain
				// the stable file-ID/size/time checks and prove content identity
				// with SHA-256 rather than rejecting or trusting the cache.
				if( identity.changeTime.QuadPart == 0 || expectedIdentity.changeTime.QuadPart == 0 ||
					identity.changeTime.QuadPart != expectedIdentity.changeTime.QuadPart )
				{
					std::string currentHash;
					const HRESULT hashHr = WindowsFileHash::sha256FileHandle( file.value, currentHash );
					if( FAILED( hashHr ) || currentHash != runtime.resolvedFileHashes[i] )
						return FAILED( hashHr ) ? hashHr : HRESULT_FROM_WIN32( ERROR_FILE_INVALID );
				}
				pinnedFiles.push_back( file.value );
				file.release();
			}

			std::map<std::wstring, std::wstring, CaseInsensitiveLess> stageBySourceDirectory;
			std::set<std::wstring, CaseInsensitiveLess> stagedSources;
			GUID guid{};
			if( FAILED( CoCreateGuid( &guid ) ) ) return E_FAIL;
			wchar_t guidText[ 40 ] = {};
			if( StringFromGUID2( guid, guidText, (int)_countof( guidText ) ) <= 0 ) return E_FAIL;
			const std::wstring nonce = guidText;
			for( const auto& source : runtime.runtimeFiles )
			{
				std::wstring canonicalSource;
				if( !canonicalPath( source, canonicalSource ) || isReparsePoint( canonicalSource ) )
					return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
				if( !stagedSources.insert( canonicalSource ).second ) continue;
				auto expected = std::find_if( runtime.resolvedFiles.begin(), runtime.resolvedFiles.end(),
					[&]( const std::wstring& path ) { return _wcsicmp( path.c_str(), canonicalSource.c_str() ) == 0; } );
				if( expected == runtime.resolvedFiles.end() ) return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
				const std::size_t expectedIndex = static_cast<std::size_t>( expected - runtime.resolvedFiles.begin() );
				const std::wstring sourceDirectory = parentDirectory( canonicalSource );
				auto found = stageBySourceDirectory.find( sourceDirectory );
				if( found == stageBySourceDirectory.end() )
				{
					std::vector<wchar_t> tempBuffer( 32768 );
					const DWORD tempLength = GetTempPathW( static_cast<DWORD>( tempBuffer.size() ), tempBuffer.data() );
					if( tempLength == 0 || tempLength >= tempBuffer.size() )
						return HRESULT_FROM_WIN32( GetLastError() );
					const std::wstring stageRoot = join( std::wstring( tempBuffer.data(), tempLength ), L".whisperdesktop-runtime-stage" );
					DWORD attributes = GetFileAttributesW( stageRoot.c_str() );
					if( attributes == INVALID_FILE_ATTRIBUTES )
					{
						DWORD error = GetLastError();
						if( error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND )
							return HRESULT_FROM_WIN32( error );
						if( CreateDirectoryW( stageRoot.c_str(), nullptr ) )
						{
							SetFileAttributesW( stageRoot.c_str(), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_DIRECTORY );
							attributes = GetFileAttributesW( stageRoot.c_str() );
						}
						else
						{
							error = GetLastError();
							if( error != ERROR_ALREADY_EXISTS && error != ERROR_FILE_EXISTS )
								return HRESULT_FROM_WIN32( error );
							attributes = GetFileAttributesW( stageRoot.c_str() );
						}
						if( attributes == INVALID_FILE_ATTRIBUTES )
							return HRESULT_FROM_WIN32( GetLastError() );
					}
					if( ( attributes & FILE_ATTRIBUTE_DIRECTORY ) == 0 ||
						( attributes & FILE_ATTRIBUTE_REPARSE_POINT ) != 0 )
						return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
					const std::wstring stageDirectory = join( stageRoot,
						nonce + L"-" + std::to_wstring( stagedDirectories.size() ) );
					if( !CreateDirectoryW( stageDirectory.c_str(), nullptr ) )
						return HRESULT_FROM_WIN32( GetLastError() );
					SetFileAttributesW( stageDirectory.c_str(), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_DIRECTORY );
					stageBySourceDirectory.emplace( sourceDirectory, stageDirectory );
					stagedDirectories.push_back( stageDirectory );
					found = stageBySourceDirectory.find( sourceDirectory );
				}
				const std::wstring stagedFile = join( found->second,
					canonicalSource.substr( canonicalSource.find_last_of( L"\\/" ) + 1 ) );
				const bool sourceReadOnly =
					( runtime.resolvedFileIdentities[expectedIndex].attributes & FILE_ATTRIBUTE_READONLY ) != 0;
				const bool linked = !sourceReadOnly &&
					CreateHardLinkW( stagedFile.c_str(), canonicalSource.c_str(), nullptr ) != FALSE;
				if( !linked )
				{
					if( !CopyFileW( canonicalSource.c_str(), stagedFile.c_str(), FALSE ) )
						return HRESULT_FROM_WIN32( GetLastError() );
					if( !SetFileAttributesW( stagedFile.c_str(), FILE_ATTRIBUTE_NORMAL ) )
						return HRESULT_FROM_WIN32( GetLastError() );
				}
				// Verify the actual staged path in both cases. This closes the race
				// where the source path is replaced after the original handle was
				// pinned but before CreateHardLinkW resolves that path.
				ScopedHandle staged;
				HRESULT stagedHr = WindowsFileHash::openRegularFileForRead( stagedFile, staged.value );
				if( FAILED( stagedHr ) ) return stagedHr;
				std::string stagedHash;
				stagedHr = WindowsFileHash::sha256FileHandle( staged.value, stagedHash );
				if( FAILED( stagedHr ) || stagedHash != runtime.resolvedFileHashes[expectedIndex] )
					return FAILED( stagedHr ) ? stagedHr : HRESULT_FROM_WIN32( ERROR_CRC );
				if( !linked )
				{
					pinnedFiles.push_back( staged.value );
					staged.release();
				}
			}
			for( const auto& entry : stageBySourceDirectory )
			{
				if( entry.second.find( L';' ) != std::wstring::npos ) return E_INVALIDARG;
				if( !searchPath.empty() ) searchPath.push_back( L';' );
				searchPath += entry.second;
			}
			rollback.committed = true;
			return S_OK;
		}
		catch( ... ) { return E_OUTOFMEMORY; }
	}

	inline void cleanupSelectiveDependencies( std::vector<std::wstring>& stagedDirectories ) noexcept
	{
		for( const auto& directory : stagedDirectories )
		{
			WIN32_FIND_DATAW entry{};
			const std::wstring pattern = join( directory, L"*" );
			HANDLE find = FindFirstFileW( pattern.c_str(), &entry );
			if( find != INVALID_HANDLE_VALUE )
			{
				do
				{
					if( wcscmp( entry.cFileName, L"." ) == 0 || wcscmp( entry.cFileName, L".." ) == 0 ) continue;
					DeleteFileW( join( directory, entry.cFileName ).c_str() );
				} while( FindNextFileW( find, &entry ) );
				FindClose( find );
			}
			RemoveDirectoryW( directory.c_str() );
			// Keep the shared staging root persistent. Removing it here races
			// another process between its root check and creation of its GUID
			// child directory (ERROR_PATH_NOT_FOUND). Only this call's private
			// child is removed; an empty hidden root under %TEMP% is harmless.
		}
		stagedDirectories.clear();
	}
} }
