#pragma once
#include <windows.h>
#include <atlfile.h>
#include <string>
namespace WhisperDesktop
{
	class OutputTransaction
	{
	public:
		OutputTransaction() = default;
		OutputTransaction( const OutputTransaction& ) = delete;
		OutputTransaction& operator=( const OutputTransaction& ) = delete;
		~OutputTransaction() noexcept { cleanup(); }
		HRESULT begin( const std::wstring& finalPath ) noexcept
		{
			if( finalPath.empty() ) return E_INVALIDARG;
			try { finalPath_ = finalPath; } catch( ... ) { return E_OUTOFMEMORY; }
			static volatile LONG sequence = 0;
			for( unsigned attempt = 0; attempt < 32; ++attempt )
			{
				std::wstring candidate;
				try {
					candidate = finalPath_ + L".part." + std::to_wstring( GetCurrentProcessId() ) + L"." +
						std::to_wstring( GetTickCount64() ) + L"." +
						std::to_wstring( static_cast<unsigned long>( InterlockedIncrement( &sequence ) ) );
				} catch( ... ) { return E_OUTOFMEMORY; }
				const HRESULT hr = file_.Create( candidate.c_str(), GENERIC_WRITE, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL );
				if( SUCCEEDED( hr ) ) { stagingPath_.swap( candidate ); return S_OK; }
				if( hr != HRESULT_FROM_WIN32( ERROR_FILE_EXISTS ) && hr != HRESULT_FROM_WIN32( ERROR_ALREADY_EXISTS ) ) return hr;
			}
			return HRESULT_FROM_WIN32( ERROR_FILE_EXISTS );
		}
			// Start an append transaction by copying the existing destination into
			// the private staging file. The caller publishes with replaceExisting
			// set to destinationExisted, so a file created during capture is never
			// overwritten when the destination was initially absent.
			HRESULT beginAppend( const std::wstring& finalPath, bool& destinationExisted ) noexcept
		{
			destinationExisted = false;
			HRESULT hr = begin( finalPath );
			if( FAILED( hr ) ) return hr;
			file_.Close();
			appendTransaction_ = true;
			const DWORD attributes = GetFileAttributesW( finalPath_.c_str() );
			if( attributes != INVALID_FILE_ATTRIBUTES )
			{
				appendGuard_ = CreateFileW( finalPath_.c_str(), GENERIC_READ,
					FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
					FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr );
				if( appendGuard_ == INVALID_HANDLE_VALUE )
					return HRESULT_FROM_WIN32( GetLastError() );
				if( !GetFileInformationByHandle( appendGuard_, &appendIdentity_ ) )
					return HRESULT_FROM_WIN32( GetLastError() );
				if( ( appendIdentity_.dwFileAttributes &
					( FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT ) ) != 0 )
					return HRESULT_FROM_WIN32( ERROR_ACCESS_DENIED );
				destinationExisted = true;
				appendDestinationExisted_ = true;
				if( !CopyFileW( finalPath_.c_str(), stagingPath_.c_str(), FALSE ) )
					return HRESULT_FROM_WIN32( GetLastError() );
			}
			else
			{
				const DWORD error = GetLastError();
				if( error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND )
					return HRESULT_FROM_WIN32( error );
			}
			hr = file_.Create( stagingPath_.c_str(), GENERIC_WRITE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL );
			if( FAILED( hr ) ) return hr;
			return file_.Seek( 0, SEEK_END );
		}

		CAtlFile& file() noexcept { return file_; }
		const std::wstring& stagingPath() const noexcept { return stagingPath_; }
		HRESULT publishTranscript( bool replaceExisting ) noexcept
		{
			return publishTranscriptWithFlush( replaceExisting, [this]() { return file_.Flush(); } );
		}
		template<class Flush>
		HRESULT publishTranscriptWithFlush( bool replaceExisting, Flush&& flush ) noexcept
		{
			if( stagingPath_.empty() || finalPath_.empty() ) return E_UNEXPECTED;
			if( appendTransaction_ )
			{
				if( replaceExisting != appendDestinationExisted_ )
					return E_INVALIDARG;
				if( appendDestinationExisted_ )
				{
					HANDLE current = CreateFileW( finalPath_.c_str(), FILE_READ_ATTRIBUTES,
						FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
						FILE_FLAG_OPEN_REPARSE_POINT, nullptr );
					if( current == INVALID_HANDLE_VALUE )
						return HRESULT_FROM_WIN32( GetLastError() );
					BY_HANDLE_FILE_INFORMATION identity{};
					const BOOL readIdentity = GetFileInformationByHandle( current, &identity );
					const DWORD identityError = readIdentity ? ERROR_SUCCESS : GetLastError();
					CloseHandle( current );
					if( !readIdentity ) return HRESULT_FROM_WIN32( identityError );
					if( ( identity.dwFileAttributes & ( FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT ) ) != 0 ||
						identity.dwVolumeSerialNumber != appendIdentity_.dwVolumeSerialNumber ||
						identity.nFileIndexHigh != appendIdentity_.nFileIndexHigh ||
						identity.nFileIndexLow != appendIdentity_.nFileIndexLow ||
						identity.nFileSizeHigh != appendIdentity_.nFileSizeHigh ||
						identity.nFileSizeLow != appendIdentity_.nFileSizeLow ||
						CompareFileTime( &identity.ftLastWriteTime, &appendIdentity_.ftLastWriteTime ) != 0 )
						return HRESULT_FROM_WIN32( ERROR_FILE_INVALID );
				}
			}
			ULONGLONG size = 0;
			HRESULT hr = file_.GetSize( size );
			if( FAILED( hr ) ) return hr;
			if( size == 0 ) return HRESULT_FROM_WIN32( ERROR_NO_DATA );
			try { hr = flush(); }
			catch( ... ) { return E_FAIL; }
			if( FAILED( hr ) ) return hr;
			file_.Close();
			if( appendGuard_ != INVALID_HANDLE_VALUE )
			{
				CloseHandle( appendGuard_ );
				appendGuard_ = INVALID_HANDLE_VALUE;
			}
			const DWORD flags = MOVEFILE_WRITE_THROUGH | ( replaceExisting ? MOVEFILE_REPLACE_EXISTING : 0 );
			if( !MoveFileExW( stagingPath_.c_str(), finalPath_.c_str(), flags ) ) return HRESULT_FROM_WIN32( GetLastError() );
			transcriptPublished_ = true; return S_OK;
		}

		HRESULT publishAuditReport( bool replaceExisting ) noexcept
		{
			if( stagingPath_.empty() || finalPath_.empty() ) return E_UNEXPECTED;
			try
			{
				const std::wstring staged = stagingPath_ + L".audit.txt", destination = finalPath_ + L".audit.txt";
				WIN32_FILE_ATTRIBUTE_DATA info{};
				if( !GetFileAttributesExW( staged.c_str(), GetFileExInfoStandard, &info ) )
				{
					const DWORD e = GetLastError();
					if( e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND )
					{
						// A no-replace transaction must never remove a pre-existing audit sidecar.
						if( replaceExisting && !DeleteFileW( destination.c_str() ) )
						{
							const DWORD de = GetLastError();
							if( de != ERROR_FILE_NOT_FOUND && de != ERROR_PATH_NOT_FOUND ) return HRESULT_FROM_WIN32( de );
						}
						return S_FALSE;
					}
					return HRESULT_FROM_WIN32( e );
				}
				if( info.nFileSizeHigh == 0 && info.nFileSizeLow == 0 ) return HRESULT_FROM_WIN32( ERROR_NO_DATA );
				const DWORD flags = MOVEFILE_WRITE_THROUGH | ( replaceExisting ? MOVEFILE_REPLACE_EXISTING : 0 );
				if( !MoveFileExW( staged.c_str(), destination.c_str(), flags ) )
					return HRESULT_FROM_WIN32( GetLastError() );
				auditPublished_ = true; return S_OK;
			}
			catch( ... ) { return E_OUTOFMEMORY; }
		}
	private:
		void cleanup() noexcept
		{
			file_.Close();
			if( appendGuard_ != INVALID_HANDLE_VALUE )
			{
				CloseHandle( appendGuard_ );
				appendGuard_ = INVALID_HANDLE_VALUE;
			}
			if( !transcriptPublished_ && !stagingPath_.empty() ) DeleteFileW( stagingPath_.c_str() );
			if( !auditPublished_ && !stagingPath_.empty() )
			{
				try
				{
					const std::wstring reportPath = stagingPath_ + L".audit.txt";
					const std::wstring writingPath = reportPath + L".writing";
					DeleteFileW( reportPath.c_str() );
					DeleteFileW( writingPath.c_str() );
				}
				catch( ... ) { }
			}
		}
		std::wstring finalPath_, stagingPath_;
		CAtlFile file_;
		HANDLE appendGuard_ = INVALID_HANDLE_VALUE;
		BY_HANDLE_FILE_INFORMATION appendIdentity_{};
		bool appendTransaction_ = false, appendDestinationExisted_ = false;
		bool transcriptPublished_ = false, auditPublished_ = false;
	};
}
