#pragma once

// WTL-free orchestration for the built-in Whisper engine. The dialog maps the
// neutral result to its UI state; job-scoped services own COM, audio, review,
// and transcript-output lifetimes.

#include <atlbase.h>
#include <atlconv.h>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <string>
#include <vector>

#include "BuiltinWhisperAudioVerifier.h"
#include "BuiltinWhisperParams.h"
#include "BuiltinWhisperFullFileExecutor.h"
#include "BuiltinVadExecutor.h"
#include "BuiltinWhisperSession.h"
#include "EngineExecutionContext.h"
#include "TranscriptSerializer.h"
#include "VulkanJobServices.h"

namespace WhisperDesktop
{

#define WHISPERDESKTOP_BUILTIN_CHECK_EX( expression ) \
	do { const HRESULT builtinExecutionHr = ( expression ); if( FAILED( builtinExecutionHr ) ) { result.readThreadError = true; result.status = builtinExecutionHr; return result; } } while( 0 )

class BuiltinWhisperExecutionHost final
{
public:
	struct Result
	{
		HRESULT status = S_OK;
		std::int64_t mediaDuration = 0;
		std::size_t outputUnits = 0;
		std::wstring note;
		bool shortAudio = false;
		bool readThreadError = false;
	};

	static HRESULT __cdecl newSegmentCallbackStatic( Whisper::iContext* context, std::uint32_t count, void* pv ) noexcept
	{
		auto* const events = static_cast<IEngineExecutionEvents*>( pv );
		return events ? static_cast<HRESULT>( events->onNewSegments( context, count ) ) : S_OK;
	}

	static HRESULT __cdecl encoderBeginCallback( Whisper::iContext*, void* pv ) noexcept
	{
		auto* const events = static_cast<IEngineExecutionEvents*>( pv );
		if( !events ) return S_OK;
		switch( events->executionState() )
		{
		case EngineExecutionState::Running: return S_OK;
		case EngineExecutionState::Stopping: return S_FALSE;
		case EngineExecutionState::Idle: return E_NOT_VALID_STATE;
		case EngineExecutionState::Committing:
		case EngineExecutionState::Invalid: return E_UNEXPECTED;
		}
		return E_UNEXPECTED;
	}

	static void appendUncertainIntervalsNote( std::wstring& notes, const Whisper::sTimeInterval* intervals, std::uint32_t count )
	{
		if( !intervals || count == 0 ) return;
		if( !notes.empty() ) notes += L"\n";
		notes += L"Whisper could not confidently decode ";
		notes += std::to_wstring( count );
		notes += L" short interval(s): ";
		for( std::uint32_t i = 0; i < count; ++i )
		{
			if( i ) notes += L", ";
			wchar_t interval[64]{};
			swprintf_s( interval, sizeof( interval ) / sizeof( interval[0] ), L"%.2f-%.2f s",
				static_cast<double>( intervals[i].begin.ticks ) / 10000000.0,
				static_cast<double>( intervals[i].end.ticks ) / 10000000.0 );
			notes += interval;
		}
	}

	static void appendAuditWriteWarning( std::wstring& notes, HRESULT hr )
	{
		if( FAILED( hr ) )
		{
			if( !notes.empty() ) notes += L"\n";
			notes += L"Warning: audio-verification details could not be written to the report file.";
		}
	}

	static std::wstring utf8ToWide( const std::string& value )
	{
		if( value.empty() ) return {};
		CA2W converted( value.c_str(), CP_UTF8 );
		return std::wstring( static_cast<LPCWSTR>( converted ) );
	}

	static std::wstring formatSkippedPercentNote( double skippedPercent )
	{
		wchar_t note[160]{};
		swprintf_s( note, sizeof( note ) / sizeof( note[0] ),
			L"Speech detection skipped %.0f%% of the recording (silences over 2 seconds)", skippedPercent );
		return note;
	}

	static Result run(
		const EngineExecutionConfiguration& configuration,
		Whisper::eResultFlags resultFlags,
		CComPtr<Whisper::iAudioReader>& reader,
		CComPtr<Whisper::iAudioBuffer>& fullBuffer,
		VulkanJobServices& jobServices )
	{
		Result result;
		
			using namespace Whisper;
			jobServices.reportStage( WhisperDesktop::BuiltinWhisperHostStage::Starting );
		
			const WhisperDesktop::BuiltinWhisperParams::Configuration fullParamsConfig{
				configuration.language,
				configuration.translate,
				configuration.outputFormat == EngineOutputFormat::SubRipWords,
				&newSegmentCallbackStatic,
				jobServices.executionEvents(),
				&encoderBeginCallback,
				jobServices.executionEvents()
			};
			WhisperDesktop::BuiltinWhisperSession session;
			WHISPERDESKTOP_BUILTIN_CHECK_EX( session.initialize( jobServices, fullParamsConfig ) );
			if( jobServices.cancellationRequested() )
				return result;
			CComPtr<iContext>& context = session.context();
			// Optional audio check of the finished subtitles (registry value audioVerify, on by default). The word
			// level output format keeps its own timing and is not touched. A repaired list replaces `segments` / `length`;
			// the text lives in auditedCues until the output is written.
			const bool verifyAudio = configuration.outputFormat != EngineOutputFormat::SubRipWords && configuration.outputFormat != EngineOutputFormat::None &&
				configuration.verifyAudio;
			std::vector<WhisperDesktop::VulkanCli::Cue> auditedCues;
			std::vector<sSegment> auditedSegments;
			auto auditResult = [ & ]( const sSegment*& segments, size_t& length, const float* pcm, size_t samples,
				const std::vector<WhisperDesktop::SpeechRegion>* speech )
			{
				using namespace WhisperDesktop::AudioVerify;
				if( !verifyAudio || length == 0 || jobServices.cancellationRequested() )
					return;
		
				std::vector<WhisperDesktop::VulkanCli::Cue> cues( length );
				for( size_t i = 0; i < length; i++ )
				{
					cues[ i ].begin = segments[ i ].time.begin.ticks;
					cues[ i ].end = segments[ i ].time.end.ticks;
					cues[ i ].text = segments[ i ].text ? segments[ i ].text : "";
				}
		
				// Most runs contain no suspicious text. Avoid decoding the entire source again
				// unless the inexpensive text-only scan finds a candidate that needs audio evidence.
				const uint64_t durationTicks = result.mediaDuration > 0 ? (uint64_t)result.mediaDuration : 0;
				if( findSuspects( cues, nullptr, durationTicks ).empty() )
					return;
		
				CComPtr<iAudioBuffer> loaded;
				if( pcm == nullptr || samples == 0 )
				{
					if( FAILED( jobServices.loadAudioFile( configuration.inputPath, loaded ) ) ||
						!loaded || !loaded->getPcmMono() || !loaded->countSamples() )
					{
						Report skipped;
						skipped.audioNotChecked = true;
						skipped.statusReason = "the source audio could not be loaded";
						const std::string summary = skipped.summary();
						if( !result.note.empty() ) result.note += L"\n";
						result.note += utf8ToWide( summary );
						appendAuditWriteWarning( result.note, jobServices.persistAuditReport( skipped ) );
						return;
					}
					pcm = loaded->getPcmMono();
					samples = loaded->countSamples();
				}
				if( pcm == nullptr || samples == 0 )
				{
					Report skipped;
					skipped.audioNotChecked = true;
					skipped.statusReason = "the source audio decoder returned no samples";
					const std::string summary = skipped.summary();
					jobServices.publishVerificationReview( skipped, nullptr, 0 );
					if( !result.note.empty() ) result.note += L"\n";
						result.note += utf8ToWide( summary );
					appendAuditWriteWarning( result.note, jobServices.persistAuditReport( skipped ) );
					return;
				}
		
				jobServices.reportStage( WhisperDesktop::BuiltinWhisperHostStage::VerifyingAudio );
				const auto report = WhisperDesktop::BuiltinWhisperAudioVerifier::verifyWithBuiltinWhisper( cues, pcm, samples, jobServices.currentModel(), configuration.language,
					configuration.translate, jobServices, speech );
				jobServices.publishVerificationReview( report, pcm, samples );
				const std::string summary = report.summary();
				if( !summary.empty() )
				{
					if( !result.note.empty() ) result.note += L"\n";
					result.note += utf8ToWide( summary );
				}
				appendAuditWriteWarning( result.note, jobServices.persistAuditReport( report ) );
				if( report.cancelled || !report.changed() )
					return;
				auditedCues = std::move( cues );
				auditedSegments.assign( auditedCues.size(), sSegment{} );
				for( size_t i = 0; i < auditedCues.size(); i++ )
				{
					auditedSegments[ i ].text = auditedCues[ i ].text.c_str();
					auditedSegments[ i ].time.begin.ticks = auditedCues[ i ].begin;
					auditedSegments[ i ].time.end.ticks = auditedCues[ i ].end;
				}
				segments = auditedSegments.data();
				length = auditedSegments.size();
			};
		
		
			if( configuration.useVad )
			{
				WhisperDesktop::BuiltinVadExecutor::Result vadResult;
				WHISPERDESKTOP_BUILTIN_CHECK_EX( WhisperDesktop::BuiltinVadExecutor::run(
					session, fullBuffer, resultFlags, configuration.vadModelPath.c_str(),
					jobServices, vadResult ) );
		
				using VadStatus = WhisperDesktop::BuiltinVadExecutor::Status;
				using VadNote = WhisperDesktop::BuiltinVadExecutor::Note;
				if( vadResult.status == VadStatus::Cancelled )
					return result;
				if( vadResult.status == VadStatus::FullFileFallback )
				{
					switch( vadResult.note )
					{
					case VadNote::DetectionFailed:
						result.note = L"Speech detection failed, the whole recording was transcribed";
						if( !vadResult.detectionError.empty() )
						{
							result.note += L": ";
							result.note += vadResult.detectionError.c_str();
						}
						break;
					case VadNote::NoSpeechDetected:
						result.note = L"No speech was detected, the whole recording was transcribed";
						break;
					case VadNote::SavingsTooSmall:
						result.note = L"Silence is under 10% of the recording, it was transcribed whole";
						break;
					case VadNote::PackedTranscriptionFailed:
						result.note = L"Transcribing the speech parts failed, the whole recording was transcribed";
						break;
					case VadNote::NoWordsInPackedAudio:
						result.note = L"No words were found in the speech parts, the whole recording was transcribed";
						break;
					default:
						break;
					}
					goto fullFileTranscription;
				}
		
				result.note = formatSkippedPercentNote( vadResult.skippedPercent );
				appendUncertainIntervalsNote( result.note,
					vadResult.uncertainIntervals.empty() ? nullptr : vadResult.uncertainIntervals.data(),
					static_cast<uint32_t>( vadResult.uncertainIntervals.size() ) );
				jobServices.publishUncertainIntervals( vadResult.uncertainIntervals.empty() ? nullptr : vadResult.uncertainIntervals.data(),
					static_cast<uint32_t>( vadResult.uncertainIntervals.size() ),
					fullBuffer->getPcmMono(), fullBuffer->countSamples() );
		
				WHISPERDESKTOP_BUILTIN_CHECK_EX( reader->getDuration( result.mediaDuration ) );
				WHISPERDESKTOP_BUILTIN_CHECK_EX( context->timingsPrint() );
				if( configuration.outputFormat == EngineOutputFormat::None )
					return result;
		
				const sSegment* outSegments = vadResult.segments.data();
				size_t outCount = vadResult.segments.size();
				auditResult( outSegments, outCount, fullBuffer->getPcmMono(),
					fullBuffer->countSamples(), &vadResult.detectedSpeech );
				result.outputUnits = configuration.outputFormat == EngineOutputFormat::SubRipWords
					? vadResult.segments.size() : outCount;
		
				switch( configuration.outputFormat )
				{
				case EngineOutputFormat::Text:
					result.status = jobServices.writeSegments( outSegments, outCount, WhisperDesktop::TranscriptSerializer::Format::Text ); return result;
				case EngineOutputFormat::TextTimestamps:
					result.status = jobServices.writeSegments( outSegments, outCount, WhisperDesktop::TranscriptSerializer::Format::TextTimestamps ); return result;
				case EngineOutputFormat::SubRip:
					result.status = jobServices.writeSegments( outSegments, outCount, WhisperDesktop::TranscriptSerializer::Format::SubRip ); return result;
				case EngineOutputFormat::SubRipWords:
					result.status = jobServices.writeWordSegments( vadResult.segments.data(), vadResult.segments.size(), vadResult.tokens.data() ); return result;
				case EngineOutputFormat::WebVtt:
					result.status = jobServices.writeSegments( outSegments, outCount, WhisperDesktop::TranscriptSerializer::Format::WebVtt ); return result;
				default: result.status = E_FAIL; return result;
				}
			}
		
		fullFileTranscription:
			// VAD is only an optional accelerator. This original full-file Whisper path
			// remains the authority whenever VAD returns no reliable transcription.
			WhisperDesktop::BuiltinWhisperFullFileExecutor::Result fullFileResult;
			const HRESULT transcriptionHr = WhisperDesktop::BuiltinWhisperFullFileExecutor::run(
				session, reader, fullBuffer, configuration.outputFormat == EngineOutputFormat::SubRipWords,
				configuration.outputFormat != EngineOutputFormat::None, resultFlags,
				jobServices, fullFileResult );
			if( transcriptionHr == S_FALSE )
			{
				result.shortAudio = true;
				result.status = HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
				return result;
			}
			if( FAILED( transcriptionHr ) )
			{
				result.readThreadError = true; result.status = transcriptionHr; return result;
			}
		
			const auto& uncertainIntervals = fullFileResult.uncertainIntervals;
			appendUncertainIntervalsNote( result.note,
				uncertainIntervals.empty() ? nullptr : uncertainIntervals.data(),
				static_cast<uint32_t>( uncertainIntervals.size() ) );
			jobServices.publishUncertainIntervals( uncertainIntervals.empty() ? nullptr : uncertainIntervals.data(),
				static_cast<uint32_t>( uncertainIntervals.size() ),
				fullBuffer ? fullBuffer->getPcmMono() : nullptr,
				fullBuffer ? fullBuffer->countSamples() : 0 );
		
			WHISPERDESKTOP_BUILTIN_CHECK_EX( reader->getDuration( result.mediaDuration ) );
			WHISPERDESKTOP_BUILTIN_CHECK_EX( context->timingsPrint() );
			if( configuration.outputFormat == EngineOutputFormat::None )
				return result;
		
			CComPtr<iTranscribeResult>& transcriptionResult = fullFileResult.transcription;
			sTranscribeLength len{};
			WHISPERDESKTOP_BUILTIN_CHECK_EX( transcriptionResult->getSize( len ) );
			const sSegment* const segments = transcriptionResult->getSegments();
		
			const sSegment* outSegments = segments;
			size_t outCount = len.countSegments;
			auditResult( outSegments, outCount, fullBuffer ? fullBuffer->getPcmMono() : nullptr, fullBuffer ? fullBuffer->countSamples() : 0, nullptr );
			result.outputUnits = configuration.outputFormat == EngineOutputFormat::SubRipWords ? len.countSegments : outCount;
		
			switch( configuration.outputFormat )
			{
			case EngineOutputFormat::Text:
				result.status = jobServices.writeSegments( outSegments, outCount, WhisperDesktop::TranscriptSerializer::Format::Text ); return result;
			case EngineOutputFormat::TextTimestamps:
				result.status = jobServices.writeSegments( outSegments, outCount, WhisperDesktop::TranscriptSerializer::Format::TextTimestamps ); return result;
			case EngineOutputFormat::SubRip:
				result.status = jobServices.writeSegments( outSegments, outCount, WhisperDesktop::TranscriptSerializer::Format::SubRip ); return result;
			case EngineOutputFormat::SubRipWords:
				result.status = jobServices.writeWordSegments( segments, len.countSegments, transcriptionResult->getTokens() ); return result;
			case EngineOutputFormat::WebVtt:
				result.status = jobServices.writeSegments( outSegments, outCount, WhisperDesktop::TranscriptSerializer::Format::WebVtt ); return result;
			default: result.status = E_FAIL; return result;
			}
		
	}
};

#undef WHISPERDESKTOP_BUILTIN_CHECK_EX

} // namespace WhisperDesktop
