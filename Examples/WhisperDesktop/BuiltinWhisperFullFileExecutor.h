#pragma once
// Runs the original full-file built-in Whisper path without depending on WTL or dialog state.
// Audio verification, review publication, timing diagnostics and transcript serialization
// remain host responsibilities.
#include "BuiltinWhisperSession.h"
#include "BuiltinWhisperHostServices.h"
#include "BuiltinWhisperAudioBuffer.h"
#include <cstdint>
#include <vector>

namespace WhisperDesktop { namespace BuiltinWhisperFullFileExecutor
{
	struct Result
	{
		// The result owns the strings referenced by getSegments()/getTokens().
		CComPtr<Whisper::iTranscribeResult> transcription;
		std::vector<Whisper::sTimeInterval> uncertainIntervals;
	};

	inline HRESULT run(
		BuiltinWhisperSession& session,
		Whisper::iAudioReader* reader,
		Whisper::iAudioBuffer* fullBuffer,
		bool wordLevel,
		bool collectResults,
		Whisper::eResultFlags resultFlags,
		IBuiltinWhisperHostServices& host,
		Result& result )
	{
		result = Result{};
		Whisper::iContext* const context = session.context();
		if( context == nullptr )
			return E_POINTER;

		HRESULT hr = S_OK;
		if( wordLevel )
		{
			if( fullBuffer == nullptr )
				return E_POINTER;
			// runFull() has no progress sink; the segment callback reports progress.
			host.progressTicks() = static_cast<std::uint64_t>( fullBuffer->countSamples() ) *
				BuiltinWhisperAudioBuffer::ticksPerSecond / BuiltinWhisperAudioBuffer::sampleRate;
			hr = context->runFull( session.params(), fullBuffer );
			host.progressTicks() = 0;
		}
		else
		{
			if( reader == nullptr || host.progressCallback() == nullptr )
				return E_POINTER;
			const Whisper::sProgressSink progressSink{ host.progressCallback(), host.executionEvents() };
			hr = context->runStreamed( session.params(), progressSink, reader );
		}

		// Preserve S_FALSE (short input) and all native failures for host-side reporting.
		if( hr == S_FALSE || FAILED( hr ) )
			return hr;

		const Whisper::sTimeInterval* uncertain = nullptr;
		std::uint32_t uncertainCount = 0;
		hr = context->getUncertainIntervals( uncertain, uncertainCount );
		if( FAILED( hr ) )
			return hr;
		if( uncertainCount != 0 )
		{
			if( uncertain == nullptr )
				return E_POINTER;
			result.uncertainIntervals.assign( uncertain, uncertain + uncertainCount );
		}

		if( !collectResults )
			return S_OK;

		hr = context->getResults( resultFlags, &result.transcription );
		if( FAILED( hr ) )
			return hr;
		return result.transcription ? S_OK : E_POINTER;
	}
} }
