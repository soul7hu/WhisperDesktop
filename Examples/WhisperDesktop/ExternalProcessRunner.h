#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <string>

namespace WhisperDesktop { namespace ExternalProcess
{
	class ScopedHandle final
	{
		HANDLE value_ = nullptr;
	public:
		ScopedHandle() noexcept = default;
		explicit ScopedHandle( HANDLE value ) noexcept : value_( value ) { }
		ScopedHandle( const ScopedHandle& ) = delete;
		ScopedHandle& operator=( const ScopedHandle& ) = delete;
		~ScopedHandle() noexcept { close(); }

		HANDLE get() const noexcept { return value_; }
		bool valid() const noexcept
		{
			return value_ != nullptr && value_ != INVALID_HANDLE_VALUE;
		}
		void close() noexcept
		{
			if( valid() )
				CloseHandle( value_ );
			value_ = nullptr;
		}
	};

	// Runs a console program without a window and passes each output line to the callback.
	// Returning false from the callback, or requesting cancellation, stops the child.
	// Returns S_FALSE for a stopped child and S_OK when the process exits normally.
	template<class OnLine>
	HRESULT runHiddenProcess( const std::wstring& commandLine, const wchar_t* directory,
		const std::atomic<bool>& cancel, DWORD& exitCode, OnLine&& onLine,
		DWORD timeoutMs = INFINITE )
	{
		exitCode = 0;
		ScopedHandle job( CreateJobObjectW( nullptr, nullptr ) );
		if( !job.valid() )
			return HRESULT_FROM_WIN32( GetLastError() );
		JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
		info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
		if( !SetInformationJobObject( job.get(), JobObjectExtendedLimitInformation, &info, sizeof( info ) ) )
			return HRESULT_FROM_WIN32( GetLastError() );

		SECURITY_ATTRIBUTES sa{};
		sa.nLength = sizeof( sa );
		sa.bInheritHandle = TRUE;
		HANDLE rawRead = nullptr, rawWrite = nullptr;
		if( !CreatePipe( &rawRead, &rawWrite, &sa, 0 ) )
			return HRESULT_FROM_WIN32( GetLastError() );
		ScopedHandle pipeRead( rawRead ), pipeWrite( rawWrite );
		if( !SetHandleInformation( pipeRead.get(), HANDLE_FLAG_INHERIT, 0 ) )
			return HRESULT_FROM_WIN32( GetLastError() );

		ScopedHandle nullInput( CreateFileW( L"NUL", GENERIC_READ,
			FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr ) );
		if( !nullInput.valid() )
			return HRESULT_FROM_WIN32( GetLastError() );
		STARTUPINFOW si{};
		si.cb = sizeof( si );
		si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
		si.wShowWindow = SW_HIDE;
		si.hStdInput = nullInput.get();
		si.hStdOutput = pipeWrite.get();
		si.hStdError = pipeWrite.get();

		PROCESS_INFORMATION pi{};
		std::wstring command = commandLine;
		if( !CreateProcessW( nullptr, command.data(), nullptr, nullptr, TRUE,
			CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, directory, &si, &pi ) )
			return HRESULT_FROM_WIN32( GetLastError() );
		ScopedHandle process( pi.hProcess ), mainThread( pi.hThread );

		// Keep every child in a kill-on-close job. Fail closed if containment fails.
		if( !AssignProcessToJobObject( job.get(), process.get() ) )
		{
			const HRESULT hr = HRESULT_FROM_WIN32( GetLastError() );
			TerminateProcess( process.get(), 1 );
			WaitForSingleObject( process.get(), 5000 );
			return hr;
		}
		if( ResumeThread( mainThread.get() ) == (DWORD)-1 )
		{
			const HRESULT hr = HRESULT_FROM_WIN32( GetLastError() );
			TerminateProcess( process.get(), 1 );
			WaitForSingleObject( process.get(), 5000 );
			return hr;
		}
		pipeWrite.close();
		const ULONGLONG startedAt = GetTickCount64();

		std::string pending;
		char buffer[ 4096 ];
		bool exited = false;
		bool stopped = false;
		while( true )
		{
			if( timeoutMs != INFINITE && GetTickCount64() - startedAt >= timeoutMs )
			{
				TerminateProcess( process.get(), ERROR_TIMEOUT );
				WaitForSingleObject( process.get(), 5000 );
				GetExitCodeProcess( process.get(), &exitCode );
				return HRESULT_FROM_WIN32( ERROR_TIMEOUT );
			}
			const std::size_t scanned = pending.size();
			bool gotData = false;
			DWORD available = 0;
			if( PeekNamedPipe( pipeRead.get(), nullptr, 0, nullptr, &available, nullptr ) && available > 0 )
			{
				DWORD got = 0;
				if( ReadFile( pipeRead.get(), buffer,
					std::min<DWORD>( available, static_cast<DWORD>( sizeof( buffer ) ) ), &got, nullptr ) && got > 0 )
				{
					pending.append( buffer, got );
					gotData = true;
				}
			}

			std::size_t from = 0;
			for( std::size_t i = scanned; i < pending.size(); ++i )
			{
				if( pending[ i ] != '\n' && pending[ i ] != '\r' )
					continue;
				if( i > from && !onLine( pending.substr( from, i - from ) ) )
					stopped = true;
				from = i + 1;
			}
			pending.erase( 0, from );
			if( pending.size() > 32u * 1024u * 1024u )
				stopped = true;

			if( stopped || cancel.load( std::memory_order_relaxed ) )
			{
				TerminateProcess( process.get(), 1 );
				WaitForSingleObject( process.get(), 5000 );
				GetExitCodeProcess( process.get(), &exitCode );
				return S_FALSE;
			}
			if( gotData )
				continue;
			if( exited )
				break;
			exited = ( WaitForSingleObject( process.get(), 50 ) == WAIT_OBJECT_0 );
		}
		if( !pending.empty() && !onLine( pending ) )
			return S_FALSE;
		GetExitCodeProcess( process.get(), &exitCode );
		return S_OK;
	}
} }
