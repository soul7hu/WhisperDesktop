#pragma once

// Synchronizes console-control cancellation with the lifetime of the active job.
// The handler holds a shared SRW lock while borrowing the job; teardown takes
// the exclusive lock before the job can be destroyed, preventing stale pointers.
#include <Windows.h>

namespace WhisperDesktop
{
	class IHeadlessCancellationTarget
	{
	public:
		virtual bool requestCancellation() noexcept = 0;
	protected:
		virtual ~IHeadlessCancellationTarget() = default;
	};

	class HeadlessCancellationGate final
	{
		SRWLOCK lock_ = SRWLOCK_INIT;
		IHeadlessCancellationTarget* target_ = nullptr;

	public:
		HeadlessCancellationGate() = default;
		HeadlessCancellationGate( const HeadlessCancellationGate& ) = delete;
		HeadlessCancellationGate& operator=( const HeadlessCancellationGate& ) = delete;

		bool publish( IHeadlessCancellationTarget& target ) noexcept
		{
			AcquireSRWLockExclusive( &lock_ );
			const bool available = target_ == nullptr;
			if( available ) target_ = &target;
			ReleaseSRWLockExclusive( &lock_ );
			return available;
		}

		void clear() noexcept
		{
			AcquireSRWLockExclusive( &lock_ );
			target_ = nullptr;
			ReleaseSRWLockExclusive( &lock_ );
		}

		bool requestCancellation() noexcept
		{
			AcquireSRWLockShared( &lock_ );
			IHeadlessCancellationTarget* target = target_;
			const bool accepted = target != nullptr && target->requestCancellation();
			ReleaseSRWLockShared( &lock_ );
			return accepted;
		}
	};

	class HeadlessCancellationRegistration final
	{
		inline static HeadlessCancellationGate activeJob_{};
		bool installed_ = false;

		static BOOL WINAPI consoleControl( DWORD type ) noexcept
		{
			if( type != CTRL_C_EVENT && type != CTRL_BREAK_EVENT && type != CTRL_CLOSE_EVENT )
				return FALSE;
			(void)activeJob_.requestCancellation();
			return TRUE;
		}

	public:
		HeadlessCancellationRegistration() = default;
		HeadlessCancellationRegistration( const HeadlessCancellationRegistration& ) = delete;
		HeadlessCancellationRegistration& operator=( const HeadlessCancellationRegistration& ) = delete;

		HRESULT install( IHeadlessCancellationTarget& target ) noexcept
		{
			if( installed_ ) return HRESULT_FROM_WIN32( ERROR_ALREADY_INITIALIZED );
			if( !activeJob_.publish( target ) ) return HRESULT_FROM_WIN32( ERROR_BUSY );
			if( !SetConsoleCtrlHandler( &consoleControl, TRUE ) )
			{
				const DWORD error = GetLastError();
				activeJob_.clear();
				return HRESULT_FROM_WIN32( error );
			}
			installed_ = true;
			return S_OK;
		}

		void reset() noexcept
		{
			if( !installed_ ) return;
			// Wait for any in-flight callback to finish before the job can die.
			activeJob_.clear();
			SetConsoleCtrlHandler( &consoleControl, FALSE );
			installed_ = false;
		}

		~HeadlessCancellationRegistration() { reset(); }
	};
}