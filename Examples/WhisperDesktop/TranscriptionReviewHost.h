#pragma once
// Owns per-job review metadata, optional audio clips and the staged audit sidecar.
// No WTL/dialog dependency: UI reads the immutable review-item snapshot after the job ends.
#include "AudioReview.h"
#include "AudioReviewStorage.h"
#include "AudioVerify.h"
#include "TranscriptionReviewServices.h"
#include <atlfile.h>
#include <climits>
#include <cstdint>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace WhisperDesktop
{
	class TranscriptionReviewHost final : public ITranscriptionReviewServices
	{
		std::vector<AudioReviewItem> items_;
		// Keep every engine's audit in the same job sidecar. A Vulkan fallback may
		// be followed by built-in verification; replacing the file would erase the
		// original unresolved/decoder-unavailable evidence.
		std::string auditDetails_;
		std::wstring folder_;
		std::wstring auditOutputPath_;
		std::uint64_t jobId_ = 0;

		static std::wstring toWide( const std::string& value )
		{
			if( value.empty() || value.size() > static_cast<std::size_t>( INT_MAX ) )
				return {};
			const int required = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS,
				value.data(), static_cast<int>( value.size() ), nullptr, 0 );
			if( required <= 0 ) return {};
			std::wstring result( static_cast<std::size_t>( required ), L'\0' );
			if( MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
				static_cast<int>( value.size() ), result.data(), required ) != required )
				return {};
			return result;
		}

		bool ensureFolder() noexcept
		{
			if( !folder_.empty() ) return true;
			return SUCCEEDED( AudioReviewStorage::ensureFolder( jobId_, folder_ ) );
		}

		void appendReport( const AudioVerify::Report& report,
			const float* pcm, std::size_t sampleCount ) noexcept
		{
			try
			{
				if( report.entries.empty() )
				{
					if( !report.tooBroken && !report.verificationFailed && !report.audioNotChecked &&
						!report.unresolved && !report.decoderUnavailable )
						return;
					AudioReviewItem item;
					item.kind = AudioReviewKind::VerificationNotice;
					item.label = L"Audio verification notice";
					item.decision = report.audioNotChecked ? L"Not checked" :
						( report.verificationFailed ? L"Verification failed" :
							( report.tooBroken ? L"Too many suspicious spans" : L"Unresolved" ) );
					item.reason = toWide( report.summary() );
					if( item.reason.empty() )
						item.reason = L"Audio verification could not produce a span-level result.";
					items_.push_back( std::move( item ) );
					return;
				}

				for( const auto& entry : report.entries )
				{
					AudioReviewItem item;
					item.kind = AudioReviewKind::RepeatedSpan;
					item.beginTicks = entry.suspect.begin;
					item.endTicks = entry.suspect.end;
					item.label = L"Repeated text: ";
					item.label += toWide( AudioVerify::Report::clock( entry.suspect.begin ) );
					item.label += L" – ";
					item.label += toWide( AudioVerify::Report::clock( entry.suspect.end ) );
					item.decision = entry.verdict == AudioVerify::Verdict::Replaced
						? L"Repaired" : entry.verdict == AudioVerify::Verdict::Kept
							? L"Preserved" : L"Not checked";
					item.reason = toWide( entry.reason );
					item.before = toWide( entry.before );
					item.after = toWide( entry.after );

					if( pcm != nullptr && sampleCount != 0 && ensureFolder() )
					{
						const std::wstring stem = L"review-" + std::to_wstring( items_.size() );
						if( entry.hasAudioPair )
						{
							item.audioABeginTicks = entry.audioABegin;
							item.audioAEndTicks = entry.audioAEnd;
							item.audioBBeginTicks = entry.audioBBegin;
							item.audioBEndTicks = entry.audioBEnd;
							AudioReviewStorage::writeClip( folder_, stem + L"-a.wav", pcm, sampleCount,
								entry.audioABegin, entry.audioAEnd, item.audioAPath );
							AudioReviewStorage::writeClip( folder_, stem + L"-b.wav", pcm, sampleCount,
								entry.audioBBegin, entry.audioBEnd, item.audioBPath );
						}
						else
							AudioReviewStorage::writeClip( folder_, stem + L"-span.wav", pcm, sampleCount,
								entry.suspect.begin, entry.suspect.end, item.audioAPath );
					}
					items_.push_back( std::move( item ) );
				}
			}
			catch( ... )
			{
				// Optional review metadata must never invalidate a transcript.
			}
		}

	public:
		TranscriptionReviewHost() = default;
		TranscriptionReviewHost( const TranscriptionReviewHost& ) = delete;
		TranscriptionReviewHost& operator=( const TranscriptionReviewHost& ) = delete;
		~TranscriptionReviewHost() { clear(); }

		void beginJob( std::uint64_t jobId ) noexcept
		{
			clear();
			jobId_ = jobId;
		}

		void setAuditOutputPath( const std::wstring& stagingPath ) noexcept
		{
			try { auditOutputPath_ = stagingPath; }
			catch( ... ) { auditOutputPath_.clear(); }
		}

		void clear() noexcept
		{
			try { AudioReviewStorage::removeFolder( folder_ ); }
			catch( ... ) { }
			folder_.clear();
			items_.clear();
			auditDetails_.clear();
			auditOutputPath_.clear();
			jobId_ = 0;
		}

		const std::vector<AudioReviewItem>& items() const noexcept { return items_; }
		const std::wstring& folder() const noexcept { return folder_; }

		void publishVerificationReview( const AudioVerify::Report& report,
			const float* pcm, std::size_t sampleCount ) noexcept override
		{
			appendReport( report, pcm, sampleCount );
		}

		void publishUncertainIntervals( const Whisper::sTimeInterval* intervals,
			std::uint32_t count, const float* pcm, std::size_t sampleCount ) noexcept override
		{
			if( intervals == nullptr || count == 0 ) return;
			try
			{
				for( std::uint32_t i = 0; i < count; ++i )
				{
					if( intervals[ i ].end.ticks <= intervals[ i ].begin.ticks ) continue;
					AudioReviewItem item;
					item.kind = AudioReviewKind::UncertainInterval;
					item.beginTicks = intervals[ i ].begin.ticks;
					item.endTicks = intervals[ i ].end.ticks;
					item.label = L"Uncertain decoder interval: ";
					item.label += toWide( AudioVerify::Report::clock( item.beginTicks ) );
					item.label += L" – ";
					item.label += toWide( AudioVerify::Report::clock( item.endTicks ) );
					item.decision = L"Needs review";
					item.reason = L"Whisper exhausted its retry attempts for this interval. It is not assumed to be silence.";
					if( pcm != nullptr && sampleCount != 0 && ensureFolder() )
					{
						const std::wstring fileName = L"uncertain-" + std::to_wstring( items_.size() ) + L".wav";
						AudioReviewStorage::writeClip( folder_, fileName, pcm, sampleCount,
							item.beginTicks, item.endTicks, item.audioAPath );
					}
					items_.push_back( std::move( item ) );
				}
			}
			catch( ... )
			{
				// Optional review metadata must never invalidate a transcript.
			}
		}

		HRESULT persistAuditReport( const AudioVerify::Report& report ) noexcept override
		{
			if( ( report.entries.empty() && !report.verificationFailed && !report.audioNotChecked &&
				!report.tooBroken && !report.unresolved && !report.decoderUnavailable ) ||
				auditOutputPath_.empty() )
				return S_FALSE;

			CAtlFile file;
			std::wstring reportPath, temporaryPath;
			bool temporaryCreated = false;
			try
			{
				const std::string text = report.detail();
				std::string combined = auditDetails_;
				if( !combined.empty() ) combined += "\r\n\r\n";
				combined += text;
				if( combined.size() > MAXDWORD )
					return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
				reportPath = auditOutputPath_ + L".audit.txt";
				temporaryPath = reportPath + L".writing";
				HRESULT hr = file.Create( temporaryPath.c_str(), GENERIC_WRITE, 0, CREATE_NEW );
				if( FAILED( hr ) ) return hr;
				temporaryCreated = true;

				DWORD written = 0;
				hr = file.Write( combined.data(), static_cast<DWORD>( combined.size() ), &written );
				if( FAILED( hr ) || written != combined.size() )
				{
					file.Close();
					DeleteFileW( temporaryPath.c_str() );
					return FAILED( hr ) ? hr : HRESULT_FROM_WIN32( ERROR_WRITE_FAULT );
				}
				hr = file.Flush();
				file.Close();
				if( FAILED( hr ) )
				{
					DeleteFileW( temporaryPath.c_str() );
					return hr;
				}
				if( !MoveFileExW( temporaryPath.c_str(), reportPath.c_str(),
					MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ) )
				{
					hr = HRESULT_FROM_WIN32( GetLastError() );
					DeleteFileW( temporaryPath.c_str() );
					return hr;
				}
				temporaryCreated = false;
				auditDetails_.swap( combined );
				return S_OK;
			}
			catch( const std::bad_alloc& )
			{
				file.Close();
				if( temporaryCreated ) DeleteFileW( temporaryPath.c_str() );
				return E_OUTOFMEMORY;
			}
			catch( ... )
			{
				file.Close();
				if( temporaryCreated ) DeleteFileW( temporaryPath.c_str() );
				return E_FAIL;
			}
		}
	};
}
