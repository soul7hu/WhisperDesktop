#pragma once

// Machine-readable JSON Lines event sink. Output is best-effort and must never
// change transcription HRESULTs or cancellation/commit ordering.
#ifdef _WIN32
#include <Windows.h>
#endif
#include <algorithm>
#include <cstdint>
#include <mutex>
#include <string>
#include "EngineExecutionEvents.h"
#include "ManagementLayer.h"

namespace WhisperDesktop
{
	class HeadlessEngineExecutionEvents final : public IEngineExecutionEvents
	{
		static std::mutex& mutex() noexcept { static std::mutex value; return value; }

		static std::string escape( const std::string& value )
		{
			std::string result;
			for( unsigned char ch : value )
			{
				switch( ch )
				{
				case '"': result += "\\\""; break;
				case '\\': result += "\\\\"; break;
				case '\n': result += "\\n"; break;
				case '\r': result += "\\r"; break;
				case '\t': result += "\\t"; break;
				default: if( ch < 0x20 ) result += ' '; else result += static_cast<char>( ch );
				}
			}
			return result;
		}

		static std::string utf8( const std::wstring& value )
		{
			if( value.empty() ) return {};
#ifdef _WIN32
			const int count = WideCharToMultiByte( CP_UTF8, 0, value.data(),
				static_cast<int>( value.size() ), nullptr, 0, nullptr, nullptr );
			if( count <= 0 ) return {};
			std::string result( static_cast<std::size_t>( count ), '\0' );
			if( WideCharToMultiByte( CP_UTF8, 0, value.data(), static_cast<int>( value.size() ),
				result.data(), count, nullptr, nullptr ) != count ) return {};
			return result;
#else
			std::string result;
			result.reserve( value.size() );
			for( wchar_t ch : value ) result += ch >= 0 && ch <= 0x7F ? static_cast<char>( ch ) : '?';
			return result;
#endif
		}
	public:
		static bool attachParentConsole() noexcept
		{
#ifdef _WIN32
			// Attach to the parent console so Ctrl+C/Break reaches the registered
			// cancellation handler, but restore inherited redirected handles after
			// AttachConsole replaces the process standard handles with console handles.
			HANDLE savedOutput = GetStdHandle( STD_OUTPUT_HANDLE );
			HANDLE savedError = GetStdHandle( STD_ERROR_HANDLE );
			DWORD handleFlags = 0;
			const bool keepOutput = savedOutput != nullptr && savedOutput != INVALID_HANDLE_VALUE &&
				GetHandleInformation( savedOutput, &handleFlags );
			const bool keepError = savedError != nullptr && savedError != INVALID_HANDLE_VALUE &&
				GetHandleInformation( savedError, &handleFlags );
			if( !AttachConsole( ATTACH_PARENT_PROCESS ) && GetLastError() != ERROR_ACCESS_DENIED )
				return keepOutput;
			if( keepOutput && !SetStdHandle( STD_OUTPUT_HANDLE, savedOutput ) ) return false;
			if( keepError && !SetStdHandle( STD_ERROR_HANDLE, savedError ) ) return false;
			HANDLE activeOutput = GetStdHandle( STD_OUTPUT_HANDLE );
			return activeOutput != nullptr && activeOutput != INVALID_HANDLE_VALUE &&
				GetHandleInformation( activeOutput, &handleFlags );
#else
			return false;
#endif
		}
		static bool writeLine( const std::string& value ) noexcept
		{
#ifdef _WIN32
			try
			{
				std::lock_guard<std::mutex> lock( mutex() );
				const HANDLE handle = GetStdHandle( STD_OUTPUT_HANDLE );
				if( handle == nullptr || handle == INVALID_HANDLE_VALUE ) return false;
				std::string line = value + "\n";
				std::size_t offset = 0;
				while( offset < line.size() )
				{
					DWORD written = 0;
					const DWORD amount = static_cast<DWORD>( ( std::min )( line.size() - offset,
						static_cast<std::size_t>( 0x7FFFFFFF ) ) );
					if( !WriteFile( handle, line.data() + offset, amount, &written, nullptr ) || written == 0 ) return false;
					offset += written;
				}
				return true;
			}
			catch( ... ) { return false; }
#else
			(void)value;
			return false;
#endif
		}
		static void emitError( std::int32_t code, const std::wstring& message ) noexcept
		{
			try { writeLine( "{\"type\":\"error\",\"code\":" + std::to_string( code ) +
				",\"message\":\"" + escape( utf8( message ) ) + "\"}" ); } catch( ... ) { }
		}

		void emitJobEvent( const JobEvent& event ) noexcept
		{
			try
			{
				writeLine( "{\"type\":\"job_event\",\"jobId\":" + std::to_string( event.jobId ) +
					",\"kind\":" + std::to_string( static_cast<unsigned>( event.kind ) ) +
					",\"state\":" + std::to_string( static_cast<unsigned>( event.state ) ) +
					",\"message\":\"" + escape( event.message ) + "\"}" );
			}
			catch( ... ) { }
		}

		void emitResult( std::uint64_t jobId, unsigned status, std::int32_t code,
			bool published, bool auditWarning, const std::wstring& path, const std::wstring& error ) noexcept
		{
			try
			{
				writeLine( "{\"type\":\"result\",\"jobId\":" + std::to_string( jobId ) +
					",\"status\":" + std::to_string( status ) + ",\"exitCode\":" + std::to_string( code ) +
					",\"transcriptPublished\":" + std::string( published ? "true" : "false" ) +
					",\"auditWarning\":" + std::string( auditWarning ? "true" : "false" ) +
					",\"path\":\"" + escape( utf8( path ) ) +
					"\",\"error\":\"" + escape( utf8( error ) ) + "\"}" );
			}
			catch( ... ) { }
		}

		std::int32_t onNewSegments( Whisper::iContext*, std::uint32_t count ) noexcept override
		{
			try { writeLine( "{\"type\":\"segments\",\"count\":" + std::to_string( count ) + "}" ); } catch( ... ) { }
			return 0;
		}
		std::int32_t onProgress( double fraction ) noexcept override
		{
			try { writeLine( "{\"type\":\"progress\",\"fraction\":" + std::to_string( fraction ) + "}" ); } catch( ... ) { }
			return 0;
		}
		void onStage( EngineExecutionStage stage, std::uint64_t jobId ) noexcept override
		{
			try { writeLine( "{\"type\":\"stage\",\"jobId\":" + std::to_string( jobId ) +
				",\"stage\":" + std::to_string( static_cast<unsigned>( stage ) ) + "}" ); } catch( ... ) { }
		}
		EngineExecutionState executionState() const noexcept override { return EngineExecutionState::Invalid; }
	};
}
