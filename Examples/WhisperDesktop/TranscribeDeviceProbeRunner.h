#pragma once
// Bounded, isolated child-process adapter for the pinned transcribe.cpp device query.
// Call only from a worker thread; this function waits for the child process.
#include <atomic>
#include <string>

#include "ExternalProcessRunner.h"
#include "TranscribeDeviceProbe.h"
#include "TranscribeDeviceProbeState.h"

namespace WhisperDesktop { namespace TranscribeDeviceProbeRunner
{
	constexpr DWORD defaultTimeoutMs = 10000;

	struct Result
	{
		HRESULT processStatus = E_PENDING;
		DWORD exitCode = STILL_ACTIVE;
		bool timedOut = false;
		TranscribeDeviceProbe::Parser parser;

		bool hasVulkanDevice() const noexcept
		{
			return TranscribeDeviceProbeState::confirmsVulkanDevice(
				processStatus == S_OK, static_cast<int>( exitCode ), parser.hasVulkanDevice() );
		}
	};

	inline Result run( const std::wstring& executable,
		const std::atomic<bool>& cancel, DWORD timeoutMs = defaultTimeoutMs )
	{
		Result result;
		if( executable.empty() )
		{
			result.processStatus = E_INVALIDARG;
			return result;
		}

		const std::size_t slash = executable.find_last_of( L"\\/" );
		const std::wstring directory = slash == std::wstring::npos
			? std::wstring( L"." ) : executable.substr( 0, slash );
		const std::wstring command = L"\"" + executable + L"\" --list-devices";
		result.processStatus = ExternalProcess::runHiddenProcess(
			command, directory.c_str(), cancel, result.exitCode,
			[&]( const std::string& line )
			{
				result.parser.consumeLine( line );
				return true;
			}, timeoutMs );
		result.timedOut = result.processStatus == HRESULT_FROM_WIN32( ERROR_TIMEOUT );
		if( result.processStatus == S_OK )
			result.parser.finish( static_cast<int>( result.exitCode ) );
		return result;
	}
} }
