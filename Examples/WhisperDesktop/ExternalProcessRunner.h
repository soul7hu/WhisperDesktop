#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <string>
#include <vector>
#include <cwchar>
#include <iterator>
#include <utility>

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

	inline bool buildRestrictedEnvironmentBlock( const std::wstring& dllSearchPath,
	std::vector<wchar_t>& block )
	{
		LPWCH raw = GetEnvironmentStringsW();
		if( raw == nullptr ) return false;
		std::vector<std::wstring> entries;
		for( const wchar_t* item = raw; *item; item += wcslen( item ) + 1 )
		{
			std::wstring entry( item );
			const std::size_t keyStart = !entry.empty() && entry[0] == L'=' ? 1u : 0u;
			const std::size_t keyEnd = entry.find( L'=', keyStart );
			if( keyEnd != std::wstring::npos &&
				_wcsicmp( entry.substr( keyStart, keyEnd - keyStart ).c_str(), L"PATH" ) == 0 )
				continue;
			entries.push_back( std::move( entry ) );
		}
		FreeEnvironmentStringsW( raw );

		std::wstring restrictedPath = dllSearchPath;
		wchar_t systemPath[ 32768 ]{}, windowsPath[ 32768 ]{};
		const UINT systemLength = GetSystemDirectoryW( systemPath, static_cast<UINT>( std::size( systemPath ) ) );
		const UINT windowsLength = GetWindowsDirectoryW( windowsPath, static_cast<UINT>( std::size( windowsPath ) ) );
		if( systemLength == 0 || systemLength >= std::size( systemPath ) ||
			windowsLength == 0 || windowsLength >= std::size( windowsPath ) )
			return false;
		auto appendPath = [&]( const std::wstring& value )
		{
			if( value.empty() ) return;
			if( !restrictedPath.empty() ) restrictedPath.push_back( L';' );
			restrictedPath += value;
		};
		appendPath( systemPath );
		appendPath( windowsPath );
		entries.push_back( L"PATH=" + restrictedPath );
		std::sort( entries.begin(), entries.end(), []( const auto& a, const auto& b )
			{ return _wcsicmp( a.c_str(), b.c_str() ) < 0; } );
		block.clear();
		for( const auto& entry : entries )
		{
			block.insert( block.end(), entry.begin(), entry.end() );
			block.push_back( L'\0' );
		}
		block.push_back( L'\0' );
		return true;
	}

	// Runs a console program without a window and passes each output line to the callback.
	// Returning false from the callback, or requesting cancellation, stops the child.
	// Returns S_FALSE for a stopped child and S_OK when the process exits normally.
	template<class OnLine>
	HRESULT runHiddenProcess( const std::wstring& commandLine, const wchar_t* directory,
		const std::atomic<bool>& cancel, DWORD& exitCode, OnLine&& onLine,
		DWORD timeoutMs = INFINITE, const std::wstring& dllSearchPath = L"" )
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
		std::vector<wchar_t> environmentBlock;
		LPVOID environment = nullptr;
		DWORD creationFlags = CREATE_NO_WINDOW | CREATE_SUSPENDED;
		if( !dllSearchPath.empty() )
		{
			if( !buildRestrictedEnvironmentBlock( dllSearchPath, environmentBlock ) )
				return HRESULT_FROM_WIN32( GetLastError() == ERROR_SUCCESS ? ERROR_INVALID_DATA : GetLastError() );
			environment = environmentBlock.data();
			creationFlags |= CREATE_UNICODE_ENVIRONMENT;
		}
		if( !CreateProcessW( nullptr, command.data(), nullptr, nullptr, TRUE,
			creationFlags, environment, directory, &si, &pi ) )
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
				{
					stopped = true;
					break; // handler asked to stop: do not keep scanning this chunk
				}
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

		// Variant for protocols whose stdout is machine-readable and whose stderr
		// carries diagnostics. Keeping the pipes separate prevents a log line from
		// being mistaken for a JSONL result record.
		template<class OnStdout, class OnStderr>
		HRESULT runHiddenProcessSeparated( const std::wstring& commandLine, const wchar_t* directory,
			const std::atomic<bool>& cancel, DWORD& exitCode, OnStdout&& onStdout,
			OnStderr&& onStderr, DWORD timeoutMs = INFINITE, const std::wstring& dllSearchPath = L"" )
		{
			exitCode = 0;
			ScopedHandle job( CreateJobObjectW( nullptr, nullptr ) );
			if( !job.valid() ) return HRESULT_FROM_WIN32( GetLastError() );
			JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
			info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
			if( !SetInformationJobObject( job.get(), JobObjectExtendedLimitInformation, &info, sizeof( info ) ) )
				return HRESULT_FROM_WIN32( GetLastError() );

			SECURITY_ATTRIBUTES sa{};
			sa.nLength = sizeof( sa );
			sa.bInheritHandle = TRUE;
			HANDLE rawOutRead = nullptr, rawOutWrite = nullptr, rawErrRead = nullptr, rawErrWrite = nullptr;
			if( !CreatePipe( &rawOutRead, &rawOutWrite, &sa, 0 ) ) return HRESULT_FROM_WIN32( GetLastError() );
			ScopedHandle stdoutRead( rawOutRead ), stdoutWrite( rawOutWrite );
			if( !CreatePipe( &rawErrRead, &rawErrWrite, &sa, 0 ) ) return HRESULT_FROM_WIN32( GetLastError() );
			ScopedHandle stderrRead( rawErrRead ), stderrWrite( rawErrWrite );
			if( !SetHandleInformation( stdoutRead.get(), HANDLE_FLAG_INHERIT, 0 ) ||
				!SetHandleInformation( stderrRead.get(), HANDLE_FLAG_INHERIT, 0 ) )
				return HRESULT_FROM_WIN32( GetLastError() );

			ScopedHandle nullInput( CreateFileW( L"NUL", GENERIC_READ,
				FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr ) );
			if( !nullInput.valid() ) return HRESULT_FROM_WIN32( GetLastError() );
			STARTUPINFOW si{};
			si.cb = sizeof( si );
			si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
			si.wShowWindow = SW_HIDE;
			si.hStdInput = nullInput.get();
			si.hStdOutput = stdoutWrite.get();
			si.hStdError = stderrWrite.get();

			PROCESS_INFORMATION pi{};
			std::wstring command = commandLine;
			std::vector<wchar_t> environmentBlock;
			LPVOID environment = nullptr;
			DWORD creationFlags = CREATE_NO_WINDOW | CREATE_SUSPENDED;
			if( !dllSearchPath.empty() )
			{
				if( !buildRestrictedEnvironmentBlock( dllSearchPath, environmentBlock ) )
					return HRESULT_FROM_WIN32( GetLastError() == ERROR_SUCCESS ? ERROR_INVALID_DATA : GetLastError() );
				environment = environmentBlock.data();
				creationFlags |= CREATE_UNICODE_ENVIRONMENT;
			}
			if( !CreateProcessW( nullptr, command.data(), nullptr, nullptr, TRUE,
				creationFlags, environment, directory, &si, &pi ) )
				return HRESULT_FROM_WIN32( GetLastError() );
			ScopedHandle process( pi.hProcess ), mainThread( pi.hThread );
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
			stdoutWrite.close();
			stderrWrite.close();

			std::string stdoutPending, stderrPending;
			char buffer[ 4096 ];
			bool exited = false;
			bool stopped = false;
			const auto drain = [&]( HANDLE pipe, std::string& pending, auto&& handler, bool& gotData )
			{
				DWORD available = 0;
				if( !PeekNamedPipe( pipe, nullptr, 0, nullptr, &available, nullptr ) )
				{
					const DWORD error = GetLastError();
					return error == ERROR_BROKEN_PIPE;
				}
				if( available == 0 ) return true;
				DWORD got = 0;
				if( !ReadFile( pipe, buffer, std::min<DWORD>( available, static_cast<DWORD>( sizeof( buffer ) ) ), &got, nullptr ) )
				{
					const DWORD error = GetLastError();
					return error == ERROR_BROKEN_PIPE;
				}
				if( got == 0 ) return true;
				gotData = true;
				const std::size_t scanned = pending.size();
				pending.append( buffer, got );
				std::size_t from = 0;
				for( std::size_t i = scanned; i < pending.size(); ++i )
				{
					if( pending[i] != '\n' && pending[i] != '\r' ) continue;
					if( i > from && !handler( pending.substr( from, i - from ) ) ) return false;
					from = i + 1;
				}
				pending.erase( 0, from );
				return pending.size() <= 32u * 1024u * 1024u;
			};
			const ULONGLONG startedAt = GetTickCount64();
			while( true )
			{
				if( timeoutMs != INFINITE && GetTickCount64() - startedAt >= timeoutMs )
				{
					TerminateProcess( process.get(), ERROR_TIMEOUT );
					WaitForSingleObject( process.get(), 5000 );
					GetExitCodeProcess( process.get(), &exitCode );
					return HRESULT_FROM_WIN32( ERROR_TIMEOUT );
				}
				bool gotData = false;
				if( !drain( stdoutRead.get(), stdoutPending, onStdout, gotData ) ||
					!drain( stderrRead.get(), stderrPending, onStderr, gotData ) )
					stopped = true;
				if( stopped || cancel.load( std::memory_order_relaxed ) )
				{
					TerminateProcess( process.get(), 1 );
					WaitForSingleObject( process.get(), 5000 );
					GetExitCodeProcess( process.get(), &exitCode );
					return S_FALSE;
				}
				if( gotData ) continue;
				if( exited ) break;
				exited = ( WaitForSingleObject( process.get(), 50 ) == WAIT_OBJECT_0 );
			}
			if( !stdoutPending.empty() && !onStdout( stdoutPending ) ) return S_FALSE;
			if( !stderrPending.empty() && !onStderr( stderrPending ) ) return S_FALSE;
			GetExitCodeProcess( process.get(), &exitCode );
			return S_OK;
		}
} }
