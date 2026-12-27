#pragma once
// UI/event notifications for a transcription transaction. The transaction host
// depends on this neutral contract, not on WTL or a dialog implementation.
#include "TranscriptionJobRunner.h"
#include <cstdint>
#include <string>

namespace WhisperDesktop
{
	class ITranscriptionJobObserver
	{
	public:
		virtual void onFinalPathSnapshot( const std::wstring& finalPath ) = 0;
		virtual void onStagingPath( const std::wstring& stagingPath ) = 0;
		virtual void onBeginOutputFailed( std::int32_t code ) = 0;
		virtual void onPublishOutputFailed( std::int32_t code ) = 0;
		virtual void onAuditWarning( std::int32_t code ) = 0;
		virtual void onCommitBoundary() = 0;
		virtual void onResourcesReleased( bool transcriptPublished, const std::wstring& finalPath ) = 0;
		virtual void onEvent( const JobEvent& event ) = 0;

	protected:
		virtual ~ITranscriptionJobObserver() = default;
	};
}
