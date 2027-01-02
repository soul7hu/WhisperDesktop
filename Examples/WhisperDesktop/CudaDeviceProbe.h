#pragma once

// The desktop process never enters NVIDIA Driver API code. It asks this
// short-lived child mode to enumerate devices, then validates a bounded,
// versioned stdout protocol before using the returned UUID/ordinal mapping.

#include <Windows.h>
#include <chrono>
#include <algorithm>
#include <atomic>
#include <charconv>
#include <cstdint>
#include <map>
#include <mutex>
#include <cwchar>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "CudaRuntimeResolver.h"
#include "ExternalProcessRunner.h"

namespace WhisperDesktop::CudaDeviceProbe
{
	inline constexpr char protocolHeader[] = "WHISPERDESKTOP-CUDA-PROBE\t1";
	inline constexpr wchar_t commandLineSwitch[] = L"--internal-cuda-device-probe";
	inline constexpr std::size_t maximumLineBytes = 4096;
	inline constexpr std::size_t maximumOutputBytes = 128 * 1024;
	inline constexpr std::size_t maximumDevices = 64;

	struct Result
	{
		int driverVersion = 0;
		std::vector<CudaRuntimeResolver::Device> devices;
	};
	class DriverIdentityCache final
	{
	public:
		using Clock = std::chrono::steady_clock;
		explicit DriverIdentityCache( std::chrono::seconds maximumAge = std::chrono::seconds( 30 ) )
			: maximumAge_( maximumAge ) {}

		bool tryGet( const std::string& key, Result& result, Clock::time_point now = Clock::now() )
		{
			if( key.empty() ) return false;
			std::lock_guard<std::mutex> lock( mutex_ );
			auto found = entries_.find( key );
			if( found == entries_.end() ) return false;
			if( now < found->second.validatedAt || now - found->second.validatedAt > maximumAge_ )
			{
				entries_.erase( found );
				return false;
			}
			result = found->second.identity;
			return true;
		}

		void store( const std::string& key, const Result& result, Clock::time_point now = Clock::now() )
		{
			if( key.empty() || result.driverVersion <= 0 || result.devices.empty() ) return;
			std::lock_guard<std::mutex> lock( mutex_ );
			pruneExpired( now );
			entries_[ key ] = Entry{ result, now };
			while( entries_.size() > maximumEntries )
			{
				auto oldest = std::min_element( entries_.begin(), entries_.end(),
					[]( const auto& a, const auto& b ) { return a.second.validatedAt < b.second.validatedAt; } );
				if( oldest == entries_.end() ) break;
				entries_.erase( oldest );
			}
		}

		void erase( const std::string& key )
		{
			std::lock_guard<std::mutex> lock( mutex_ );
			entries_.erase( key );
		}

		void clear()
		{
			std::lock_guard<std::mutex> lock( mutex_ );
			entries_.clear();
		}

	private:
		struct Entry
		{
			Result identity;
			Clock::time_point validatedAt;
		};
		static constexpr std::size_t maximumEntries = 16;
		std::chrono::seconds maximumAge_;
		std::mutex mutex_;
		std::map<std::string, Entry> entries_;

		void pruneExpired( Clock::time_point now )
		{
			for( auto it = entries_.begin(); it != entries_.end(); )
			{
				if( now < it->second.validatedAt || now - it->second.validatedAt > maximumAge_ )
					it = entries_.erase( it );
				else
					++it;
			}
		}
	};

	inline std::string identityCacheKey( const CudaRuntimeResolver::Result& runtime )
	{
		if( runtime.fingerprint.empty() || runtime.minimumRuntimeVersion.empty() ||
			runtime.supportedComputeArchitectures.empty() )
			return {};
		std::string key = runtime.fingerprint + "\nminimum-driver=" + runtime.minimumRuntimeVersion;
		for( const auto& architecture : runtime.supportedComputeArchitectures )
			key += "\nsm=" + std::to_string( architecture.first ) + "." + std::to_string( architecture.second );
		return key;
	}

	inline DriverIdentityCache& sharedDriverIdentityCache()
	{
		static DriverIdentityCache cache;
		return cache;
	}

	inline bool applyCachedDriverIdentity( CudaRuntimeResolver::Result& runtime, DriverIdentityCache& cache )
	{
		const std::string key = identityCacheKey( runtime );
		if( key.empty() ) return false;
		Result cached;
		if( !cache.tryGet( key, cached ) ) return false;
		CudaRuntimeResolver::Result cachedRuntime = runtime;
		if( !CudaRuntimeResolver::applyDriverIdentity(
			cachedRuntime, cached.driverVersion, std::move( cached.devices ) ) )
		{
			cache.erase( key );
			return false;
		}
		runtime = std::move( cachedRuntime );
		return true;
	}

	inline std::string hexEncode( std::string_view value )
	{
		static constexpr char hex[] = "0123456789abcdef";
		std::string encoded;
		encoded.reserve( value.size() * 2 );
		for( unsigned char byte : value )
		{
			encoded.push_back( hex[ byte >> 4 ] );
			encoded.push_back( hex[ byte & 15 ] );
		}
		return encoded;
	}

	inline bool hexDecode( std::string_view value, std::string& decoded )
	{
		decoded.clear();
		if( ( value.size() & 1u ) != 0 ) return false;
		auto digit = []( char c ) noexcept -> int
		{
			if( c >= '0' && c <= '9' ) return c - '0';
			if( c >= 'a' && c <= 'f' ) return c - 'a' + 10;
			if( c >= 'A' && c <= 'F' ) return c - 'A' + 10;
			return -1;
		};
		try
		{
			decoded.reserve( value.size() / 2 );
			for( std::size_t i = 0; i < value.size(); i += 2 )
			{
				const int high = digit( value[i] );
				const int low = digit( value[i + 1] );
				if( high < 0 || low < 0 ) { decoded.clear(); return false; }
				decoded.push_back( static_cast<char>( ( high << 4 ) | low ) );
			}
			return true;
		}
		catch( ... ) { decoded.clear(); return false; }
	}

	inline bool fromUtf8( const std::string& value, std::wstring& decoded )
	{
		decoded.clear();
		if( value.empty() ) return true;
		const int required = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS,
			value.data(), static_cast<int>( value.size() ), nullptr, 0 );
		if( required <= 0 ) return false;
		try
		{
			decoded.resize( static_cast<std::size_t>( required ) );
			return MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS,
				value.data(), static_cast<int>( value.size() ), decoded.data(), required ) == required;
		}
		catch( ... ) { decoded.clear(); return false; }
	}

	inline std::vector<std::string_view> splitTabs( const std::string& line )
	{
		std::vector<std::string_view> fields;
		std::size_t start = 0;
		for( ;; )
		{
			const std::size_t tab = line.find( '\t', start );
			if( tab == std::string::npos )
			{
				fields.emplace_back( line.data() + start, line.size() - start );
				break;
			}
			fields.emplace_back( line.data() + start, tab - start );
			start = tab + 1;
		}
		return fields;
	}

	inline bool parseInteger( std::string_view value, int& parsed ) noexcept
	{
		parsed = 0;
		if( value.empty() ) return false;
		const auto result = std::from_chars( value.data(), value.data() + value.size(), parsed );
		return result.ec == std::errc{} && result.ptr == value.data() + value.size();
	}

	inline bool parseOutput( const std::vector<std::string>& lines, Result& result, std::wstring& reason )
	{
		result = {};
		reason.clear();
		if( lines.empty() || lines.size() > maximumDevices + 1 )
		{
			reason = L"The isolated CUDA driver probe returned an empty or oversized response.";
			return false;
		}
		std::size_t totalBytes = 0;
		for( const auto& line : lines )
		{
			if( line.size() > maximumLineBytes || totalBytes > maximumOutputBytes - line.size() )
			{
				reason = L"The isolated CUDA driver probe response exceeded its size limit.";
				return false;
			}
			totalBytes += line.size();
		}
		const auto header = splitTabs( lines.front() );
		// protocolHeader includes the version field, so splitting the line on
		// tabs yields two protocol fields before the status field.
		if( header.size() == 4 && header[0] == "WHISPERDESKTOP-CUDA-PROBE" &&
			header[1] == "1" && header[2] == "ERROR" )
		{
			std::string message;
			if( !hexDecode( header[3], message ) || !fromUtf8( message, reason ) || reason.empty() )
				reason = L"The isolated CUDA driver probe reported an invalid error response.";
			return false;
		}
		if( header.size() != 5 || header[0] != "WHISPERDESKTOP-CUDA-PROBE" ||
			header[1] != "1" || header[2] != "OK" )
		{
			reason = L"The isolated CUDA driver probe returned an unknown protocol header.";
			return false;
		}
		int driverVersion = 0, deviceCount = 0;
		if( !parseInteger( header[3], driverVersion ) || driverVersion <= 0 ||
			!parseInteger( header[4], deviceCount ) || deviceCount <= 0 ||
			static_cast<std::size_t>( deviceCount ) > maximumDevices ||
			lines.size() != static_cast<std::size_t>( deviceCount ) + 1 )
		{
			reason = L"The isolated CUDA driver probe returned an invalid driver version or device count.";
			return false;
		}
		std::set<int> ordinals;
		std::set<std::string> uuids;
		for( std::size_t i = 1; i < lines.size(); ++i )
		{
			const auto fields = splitTabs( lines[i] );
			int ordinal = -1, major = 0, minor = 0;
			if( fields.size() != 7 || fields[0] != "D" ||
				!parseInteger( fields[1], ordinal ) || ordinal < 0 || ordinal >= deviceCount ||
				!parseInteger( fields[2], major ) || major <= 0 || major > 99 ||
				!parseInteger( fields[3], minor ) || minor < 0 || minor > 99 )
			{
				reason = L"The isolated CUDA driver probe returned a malformed device record.";
				return false;
			}
			const std::string uuid( fields[4] );
			if( uuid.size() != 32 || CudaRuntimeResolver::normalizeDeviceUuid( uuid ) != uuid ||
				std::all_of( uuid.begin(), uuid.end(), []( char c ) { return c == '0'; } ) ||
				!std::all_of( uuid.begin(), uuid.end(), []( char c )
					{ return ( c >= '0' && c <= '9' ) || ( c >= 'a' && c <= 'f' ); } ) )
			{
				reason = L"The isolated CUDA driver probe returned an invalid GPU UUID.";
				return false;
			}
			if( fields[5].size() > 64 ||
				( !fields[5].empty() && !std::all_of( fields[5].begin(), fields[5].end(), []( char c )
					{ return ( c >= '0' && c <= '9' ) || ( c >= 'a' && c <= 'f' ) ||
						( c >= 'A' && c <= 'F' ) || c == ':' || c == '.'; } ) ) )
			{
				reason = L"The isolated CUDA driver probe returned an invalid PCI bus identity.";
				return false;
			}
			if( !ordinals.insert( ordinal ).second || !uuids.insert( uuid ).second )
			{
				reason = L"The isolated CUDA driver probe returned duplicate device ordinals or UUIDs.";
				return false;
			}
			std::string nameUtf8;
			std::wstring name;
			if( !hexDecode( fields[6], nameUtf8 ) || !fromUtf8( nameUtf8, name ) || name.empty() )
			{
				reason = L"The isolated CUDA driver probe returned an invalid device name.";
				return false;
			}
			CudaRuntimeResolver::Device device;
			device.index = ordinal;
			device.name = std::move( name );
			device.computeMajor = major;
			device.computeMinor = minor;
			device.uuid = uuid;
			device.pciBusId.assign( fields[5] );
			result.devices.push_back( std::move( device ) );
		}
		result.driverVersion = driverVersion;
		return true;
	}

	inline bool makeSuccessLines( const Result& result, std::vector<std::string>& lines )
	{
		lines.clear();
		if( result.driverVersion <= 0 || result.devices.empty() || result.devices.size() > maximumDevices )
			return false;
		try
		{
			lines.push_back( std::string( protocolHeader ) + "\tOK\t" +
				std::to_string( result.driverVersion ) + "\t" + std::to_string( result.devices.size() ) );
			for( const auto& device : result.devices )
			{
				std::string name;
				if( FAILED( WindowsFileHash::toUtf8( device.name, name ) ) ) return false;
				const std::string line = "D\t" + std::to_string( device.index ) + "\t" +
					std::to_string( device.computeMajor ) + "\t" + std::to_string( device.computeMinor ) +
					"\t" + device.uuid + "\t" + device.pciBusId + "\t" + hexEncode( name );
				if( line.size() > maximumLineBytes ) return false;
				lines.push_back( line );
			}
			return true;
		}
		catch( ... ) { lines.clear(); return false; }
	}

	inline std::string makeErrorLine( const std::wstring& reason )
	{
		std::string message;
		if( FAILED( WindowsFileHash::toUtf8( reason, message ) ) || message.empty() )
			message = "CUDA driver probe failed.";
		return std::string( protocolHeader ) + "\tERROR\t" + hexEncode( message );
	}

	inline bool writeChildOutput( const std::string& line ) noexcept
	{
		try
		{
			HANDLE output = GetStdHandle( STD_OUTPUT_HANDLE );
			if( output == nullptr || output == INVALID_HANDLE_VALUE ) return false;
			std::string record = line;
			record += "\r\n";
			DWORD written = 0;
			return WriteFile( output, record.data(), static_cast<DWORD>( record.size() ), &written, nullptr ) != FALSE &&
				written == static_cast<DWORD>( record.size() );
		}
		catch( ... ) { return false; }
	}

	inline bool isCommandLineMode( int argumentCount, wchar_t** arguments ) noexcept
	{
		return argumentCount == 4 && arguments != nullptr && arguments[1] != nullptr &&
			wcscmp( arguments[1], commandLineSwitch ) == 0;
	}

	inline int runChildMode( int argumentCount, wchar_t** arguments ) noexcept
	{
		SetErrorMode( SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX );
		try
		{
			if( !isCommandLineMode( argumentCount, arguments ) ) return 2;
			const std::wstring minimumText( arguments[2] );
			std::string minimumUtf8;
			if( FAILED( WindowsFileHash::toUtf8( minimumText, minimumUtf8 ) ) )
			{
				writeChildOutput( makeErrorLine( L"The CUDA runtime minimum version is invalid." ) );
				return 3;
			}
			CudaRuntimeResolver::FileVersion minimumRuntime;
			std::vector<std::pair<int, int>> architectures;
			if( !CudaRuntimeResolver::parseMinimumRuntimeVersion( minimumUtf8, minimumRuntime ) ||
				!WindowsFileHash::toUtf8( std::wstring( arguments[3] ), minimumUtf8 ) ||
				!CudaRuntimeResolver::parseCudaArchitectureList( minimumUtf8, architectures ) )
			{
				writeChildOutput( makeErrorLine( L"The CUDA runtime or architecture requirements are invalid." ) );
				return 3;
			}
			CudaRuntimeResolver::Result runtime;
			if( !CudaRuntimeResolver::probeDriver( runtime, minimumRuntime, architectures ) )
			{
				writeChildOutput( makeErrorLine( runtime.reason ) );
				return 4;
			}
			Result output;
			output.driverVersion = runtime.driverVersion;
			output.devices = std::move( runtime.devices );
			std::vector<std::string> lines;
			if( !makeSuccessLines( output, lines ) )
			{
				writeChildOutput( makeErrorLine( L"The CUDA driver probe result could not be encoded." ) );
				return 5;
			}
			for( const auto& line : lines )
				if( !writeChildOutput( line ) ) return 6;
			return 0;
		}
		catch( ... )
		{
			try { writeChildOutput( makeErrorLine( L"The isolated CUDA driver probe failed unexpectedly." ) ); }
			catch( ... ) {}
			return 7;
		}
	}

	inline bool probe( CudaRuntimeResolver::Result& runtime,
		const std::wstring& applicationDirectory, const std::atomic<bool>* cancellation,
		std::wstring& reason, DriverIdentityCache* identityCache = nullptr )
	{
		reason.clear();
		auto fail = [&]( const wchar_t* message ) noexcept
		{
			runtime.ready = false;
			runtime.driverVersion = 0;
			runtime.devices.clear();
			try
			{
				const std::wstring copy = message != nullptr ? message : L"CUDA driver verification failed.";
				runtime.reason = copy;
				reason = copy;
			}
			catch( ... ) {}
			return false;
		};
		try
		{
			if( !runtime.ready || runtime.minimumRuntimeVersion.empty() ||
				runtime.supportedComputeArchitectures.empty() || applicationDirectory.empty() )
				return fail( L"The verified CUDA runtime snapshot is incomplete." );
			if( cancellation != nullptr && cancellation->load( std::memory_order_acquire ) )
				return fail( L"CUDA driver verification was cancelled." );

			DriverIdentityCache& cache = identityCache != nullptr ? *identityCache : sharedDriverIdentityCache();
			const std::string cacheKey = identityCacheKey( runtime );
			if( !cacheKey.empty() && applyCachedDriverIdentity( runtime, cache ) )
			{
				reason = runtime.reason;
				return true;
			}

			std::vector<wchar_t> modulePath( 32768 );
			const DWORD moduleLength = GetModuleFileNameW( nullptr, modulePath.data(),
				static_cast<DWORD>( modulePath.size() ) );
			if( moduleLength == 0 || moduleLength >= modulePath.size() )
				return fail( L"The application executable path could not be resolved for the isolated CUDA probe." );

			std::string architectures;
			for( const auto& item : runtime.supportedComputeArchitectures )
			{
				if( !architectures.empty() ) architectures.push_back( ';' );
				architectures += std::to_string( item.first * 10 + item.second );
			}
			if( architectures.empty() )
				return fail( L"The verified CUDA architecture list could not be encoded for the isolated probe." );

			const std::wstring executable( modulePath.data(), moduleLength );
			std::wstring commandLine = L"\"" + executable + L"\" ";
			commandLine += commandLineSwitch;
			commandLine += L" " + std::wstring( runtime.minimumRuntimeVersion.begin(), runtime.minimumRuntimeVersion.end() );
			commandLine += L" " + std::wstring( architectures.begin(), architectures.end() );

			std::vector<std::string> outputLines;
			std::string diagnostics;
			std::size_t totalBytes = 0;
			bool responseRejected = false;
			DWORD exitCode = 0;
			std::atomic<bool> neverCancel{ false };
			const std::atomic<bool>& cancel = cancellation != nullptr ? *cancellation : neverCancel;
			const HRESULT processHr = ExternalProcess::runHiddenProcessSeparated(
				commandLine, applicationDirectory.c_str(), cancel, exitCode,
				[&]( const std::string& line )
				{
					if( line.size() > maximumLineBytes || outputLines.size() >= maximumDevices + 1 ||
						totalBytes > maximumOutputBytes - line.size() )
					{
						responseRejected = true;
						return false;
					}
					totalBytes += line.size();
					outputLines.push_back( line );
					return true;
				},
				[&]( const std::string& line )
				{
					if( diagnostics.size() < maximumOutputBytes )
						diagnostics.append( line.data(), ( std::min )( line.size(), maximumOutputBytes - diagnostics.size() ) );
					return true;
				},
				30000, applicationDirectory );
			if( processHr == S_FALSE || ( cancellation != nullptr && cancellation->load( std::memory_order_acquire ) ) )
				return fail( responseRejected
					? L"The isolated CUDA driver probe returned an oversized response."
					: L"CUDA driver verification was cancelled." );
			if( FAILED( processHr ) )
				return fail( processHr == HRESULT_FROM_WIN32( ERROR_TIMEOUT )
					? L"The isolated CUDA driver probe timed out."
					: L"The isolated CUDA driver probe could not be started or completed." );

			Result probed;
			if( !parseOutput( outputLines, probed, reason ) )
				return fail( reason.c_str() );
			if( exitCode != 0 )
				return fail( L"The isolated CUDA driver probe exited with a non-zero status." );
			const Result verifiedIdentity = probed;
			if( !CudaRuntimeResolver::applyDriverIdentity( runtime, probed.driverVersion,
				std::move( probed.devices ) ) )
				return fail( runtime.reason.c_str() );
			if( !cacheKey.empty() ) cache.store( cacheKey, verifiedIdentity );
			reason = runtime.reason;
			return true;
		}
		catch( ... )
		{
			return fail( L"The isolated CUDA probe failed while processing its result." );
		}
	}
}
