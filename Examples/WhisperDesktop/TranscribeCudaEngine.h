#pragma once

#include <Windows.h>
#include <cstdint>
#include <charconv>
#include <algorithm>
#include <charconv>
#include <cctype>
#include <functional>
#include <cmath>
#include <cstring>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "ManagementLayer.h"
#include "TranscribeCudaCli.h"

namespace WhisperDesktop::TranscribeCudaEngine
{
	using LineHandler = std::function<bool( const std::string& )>;
	using ProcessRunner = std::function<std::int32_t(
		const std::wstring&, const std::wstring&, const std::wstring&,
		const CancellationToken&, std::uint32_t&, const LineHandler&, const LineHandler& )>;

	struct Request
	{
		TranscribeCudaCli::Options options;
		std::wstring workingDirectory, dllSearchPath;
		std::string expectedFile = "input.wav";
		bool allowEmptySegments = false;
	};

	struct Services
	{
		ProcessRunner runProcess;
		std::function<void()> onRunning;
		std::function<void( double )> onProgress;
	};

	struct Result
	{
		std::int32_t processCode = -1;
		std::uint32_t exitCode = 0;
		std::int32_t outputCode = -1;
		int selectedDevice = -1;
		bool cancelled = false;
		bool partial = false;
		std::vector<TranscriptModel::Cue> cues;
		std::string statusMessage, diagnosticTail, jsonlOutput;
	};

	struct Device
	{
		int index = -1; // global GGML device-registry index; may include CPU/Vulkan entries
		std::string description, name, uuid, deviceId;
		std::uint64_t memoryTotal = 0, memoryFree = 0;
	};

	inline std::string fieldValue( const std::string& line, const char* field )
	{
		const std::string prefix = std::string( field ) + "=";
		std::size_t position = 0;
		while( position < line.size() )
		{
			position = line.find_first_not_of( " \t", position );
			if( position == std::string::npos ) break;
			const std::size_t end = line.find_first_of( " \t", position );
			const std::string token = line.substr( position,
				end == std::string::npos ? std::string::npos : end - position );
			if( token.size() > prefix.size() && _strnicmp( token.c_str(), prefix.c_str(), prefix.size() ) == 0 )
				return token.substr( prefix.size() );
			if( end == std::string::npos ) break;
			position = end + 1;
		}
		return {};
	}

	inline bool validUuid( const std::string& value )
	{
		std::size_t offset = 0;
		if( value.size() >= 4 && _strnicmp( value.c_str(), "GPU-", 4 ) == 0 )
			offset = 4;
		std::string normalized;
		normalized.reserve( 32 );
		for( std::size_t i = offset; i < value.size(); ++i )
		{
			const unsigned char c = static_cast<unsigned char>( value[i] );
			if( c == '-' ) continue;
			if( !std::isxdigit( c ) ) return false;
			normalized.push_back( static_cast<char>( std::tolower( c ) ) );
		}
		return normalized.size() == 32 && normalized.find_first_not_of( '0' ) != std::string::npos;
	}

	inline void appendDiagnostic( std::string& tail, const std::string& line )
	{
		if( line.empty() ) return;
		const std::string bounded = line.size() > 2048 ? line.substr( line.size() - 2048 ) : line;
		if( !tail.empty() ) tail.push_back( '\n' );
		tail += bounded;
		if( tail.size() > 8192 )
		{
			const std::size_t remove = tail.size() - 8192;
			const std::size_t nextLine = tail.find( '\n', remove );
			tail.erase( 0, nextLine == std::string::npos ? remove : nextLine + 1 );
		}
	}

	inline HRESULT listCudaDevices( const std::wstring& executable,
		const std::wstring& workingDirectory, const std::wstring& dllSearchPath,
		const CancellationToken& cancellation, const Services& services,
		std::vector<Device>& devices, std::string* diagnosticTail = nullptr )
	{
		devices.clear();
		if( diagnosticTail != nullptr ) diagnosticTail->clear();
		if( !services.runProcess || executable.empty() ) return E_POINTER;
		int currentIndex = -1;
		std::string currentDescription;
		std::set<int> seenIndices;
		std::set<std::string> seenUuids;
		std::string diagnostics;
		std::uint32_t exitCode = 0;
		std::int32_t processCode = -1;
		bool runningReported = false;
		try
		{
			const std::wstring command = TranscribeCudaCli::quote( executable ) + L" --list-devices";
			processCode = services.runProcess( command, workingDirectory, dllSearchPath,
				cancellation, exitCode, [&]( const std::string& line )
				{
					if( !runningReported && services.onRunning ) { services.onRunning(); runningReported = true; }
					const std::size_t first = line.find_first_not_of( " \t" );
					if( first == std::string::npos ) return !cancellation.requested();
					if( line[first] == '[' )
					{
						const std::size_t right = line.find( ']', first + 1 );
						if( right == std::string::npos ) return false;
						int index = -1;
						const char* numberBegin = line.data() + first + 1;
						const char* numberEnd = line.data() + right;
						const auto parsed = std::from_chars( numberBegin, numberEnd, index );
						if( parsed.ec != std::errc{} || parsed.ptr != numberEnd || index < 0 || currentIndex >= 0 ) return false;
						currentIndex = index;
						currentDescription = line.substr( right + 1 );
						const std::size_t descriptionStart = currentDescription.find_first_not_of( " \t" );
						if( descriptionStart == std::string::npos ) currentDescription.clear();
						else currentDescription.erase( 0, descriptionStart );
						return !cancellation.requested();
					}
					const std::string kind = fieldValue( line, "kind" );
					if( currentIndex >= 0 && !kind.empty() )
					{
						std::string normalizedKind = kind, type = fieldValue( line, "type" );
						std::transform( normalizedKind.begin(), normalizedKind.end(), normalizedKind.begin(),
							[]( unsigned char c ) { return static_cast<char>( std::tolower( c ) ); } );
						std::transform( type.begin(), type.end(), type.begin(),
							[]( unsigned char c ) { return static_cast<char>( std::tolower( c ) ); } );
						if( normalizedKind == "cuda" && ( type == "gpu" || type == "igpu" ) )
						{
							Device device;
							device.index = currentIndex;
							device.description = currentDescription;
							device.name = fieldValue( line, "name" );
							device.uuid = fieldValue( line, "uuid" );
							device.deviceId = fieldValue( line, "id" );
							if( device.name.empty() || device.deviceId.empty() ||
								!validUuid( device.uuid ) || !seenIndices.insert( device.index ).second ) return false;
							std::string normalizedUuid = device.uuid;
							std::transform( normalizedUuid.begin(), normalizedUuid.end(), normalizedUuid.begin(),
								[]( unsigned char c ) { return static_cast<char>( std::tolower( c ) ); } );
							if( !seenUuids.insert( normalizedUuid ).second ) return false;
						devices.push_back( std::move( device ) );
						}
						currentIndex = -1;
						currentDescription.clear();
					}
					return !cancellation.requested();
				}, [&]( const std::string& line )
				{
					appendDiagnostic( diagnostics, line );
					if( !runningReported && services.onRunning ) { services.onRunning(); runningReported = true; }
					return !cancellation.requested();
				} );
		}
		catch( ... ) { return E_FAIL; }
		if( diagnosticTail != nullptr ) *diagnosticTail = diagnostics;
		if( cancellation.requested() ) return HRESULT_FROM_WIN32( ERROR_CANCELLED );
		if( processCode != S_OK || exitCode != 0 || currentIndex >= 0 ) return FAILED( static_cast<HRESULT>( processCode ) )
			? static_cast<HRESULT>( processCode ) : E_FAIL;
		return devices.empty() ? HRESULT_FROM_WIN32( ERROR_DEVICE_NOT_AVAILABLE ) : S_OK;
	}

	inline Result run( const Request& request, const CancellationToken& cancellation,
		const Services& services )
	{
		Result result;
		result.selectedDevice = request.options.device;
		if( cancellation.requested() ) { result.cancelled = true; result.processCode = S_FALSE; return result; }
		if( !TranscribeCudaCli::valid( request.options ) || !services.runProcess ) return result;
		TranscribeCudaCli::Batch batch;
		try
		{
			const std::wstring command = TranscribeCudaCli::buildCommandLine( request.options );
			bool runningReported = false;
			bool protocolFailure = false;
			result.processCode = services.runProcess( command, request.workingDirectory,
				request.dllSearchPath, cancellation, result.exitCode,
				[&]( const std::string& line )
				{
					const std::size_t first = line.find_first_not_of( " \t" );
					if( first == std::string::npos ) return !cancellation.requested();
					if( line[first] != '{' )
					{
						appendDiagnostic( result.diagnosticTail, "unexpected stdout: " + line );
						protocolFailure = true;
						return false;
					}
					if( !batch.parse( line, request.expectedFile, request.allowEmptySegments ) )
					{
						appendDiagnostic( result.diagnosticTail, "invalid JSONL stdout: " + line );
						protocolFailure = true;
						return false;
					}
					result.jsonlOutput += line;
					result.jsonlOutput.push_back( '\n' );
					if( !runningReported && services.onRunning ) { services.onRunning(); runningReported = true; }
					if( services.onProgress ) services.onProgress( batch.received ? 0.95 : 0.1 );
					return !cancellation.requested();
				}, [&]( const std::string& line )
				{
					appendDiagnostic( result.diagnosticTail, line );
					if( !runningReported && services.onRunning ) { services.onRunning(); runningReported = true; }
					return !cancellation.requested();
				} );
			if( cancellation.requested() ) { result.cancelled = true; return result; }
			if( protocolFailure )
			{
				result.outputCode = E_FAIL;
				result.statusMessage = "transcribe-cli stdout violated the batch JSONL protocol";
				return result;
			}
			if( result.processCode != S_OK || result.exitCode != 0 )
			{
				result.outputCode = FAILED( static_cast<HRESULT>( result.processCode ) )
					? result.processCode : static_cast<std::int32_t>( E_FAIL );
				result.statusMessage = result.diagnosticTail;
				return result;
			}
			if( !batch.complete( request.allowEmptySegments ) )
			{
				result.outputCode = E_FAIL;
				result.statusMessage = "transcribe-cli did not emit one complete header/result JSONL pair";
				return result;
			}
			if( batch.partial )
			{
				result.partial = true;
				result.statusMessage = std::move( batch.statusMessage );
				result.outputCode = S_FALSE;
				result.cues = std::move( batch.cues );
				return result;
			}
			result.outputCode = S_OK;
			result.cues = std::move( batch.cues );
			if( services.onProgress ) services.onProgress( 0.99 );
		}
		catch( ... ) { result.processCode = static_cast<std::int32_t>( E_FAIL ); }
		return result;
	}
}
