#pragma once
// Re-decodes suspicious subtitle spans with the existing built-in Whisper model.
// This component has no WTL, dialog, registry, file-publication or review-UI dependency.
#include "AudioVerify.h"
#include "BuiltinWhisperHostServices.h"
#include "BuiltinWhisperAudioBuffer.h"
#include "SileroVad.h"
#include "VulkanCli.h"
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <exception>
#include <string>
#include <vector>

namespace WhisperDesktop { namespace BuiltinWhisperAudioVerifier
{
	class AuditDecoder
	{
		Whisper::iModel* const model_;
		const float* const pcm_;
		const size_t samples_;
		const uint32_t language_;
		const bool translate_;
		CComPtr<Whisper::iContext> context_;

	public:
		AuditDecoder( Whisper::iModel* model, const float* pcm, size_t samples,
			uint32_t language, bool translate ) :
			model_( model ), pcm_( pcm ), samples_( samples ),
			language_( language ), translate_( translate ) { }

		bool decode( uint64_t beginTicks, uint64_t endTicks, AudioVerify::Candidate& out )
		{
			using namespace Whisper;
			out = AudioVerify::Candidate{};
			try
			{
				constexpr uint64_t ticksPerSample =
					BuiltinWhisperAudioBuffer::ticksPerSecond / BuiltinWhisperAudioBuffer::sampleRate;
				const size_t first = static_cast<size_t>( std::min<uint64_t>(
					beginTicks / ticksPerSample, static_cast<uint64_t>( samples_ ) ) );
				const size_t last = static_cast<size_t>( std::min<uint64_t>(
					endTicks / ticksPerSample, static_cast<uint64_t>( samples_ ) ) );
				out.ok = true;
				// Under half a second there is nothing to recognize.
				if( last <= first + BuiltinWhisperAudioBuffer::sampleRate / 2 )
					return true;

				CComPtr<iAudioBuffer> clip;
				if( FAILED( BuiltinWhisperAudioBuffer::create( pcm_ + first, last - first, 0, clip ) ) )
					return false;
				// Reuse one context for all clips, but prevent text from one clip leaking into another.
				if( !context_ && ( model_ == nullptr || FAILED( model_->createContext( &context_ ) ) ) )
					return false;

				sFullParams params{};
				if( FAILED( context_->fullDefaultParams( eSamplingStrategy::Greedy, &params ) ) )
					return false;
				params.language = language_;
				params.setFlag( eFullParamsFlags::NoContext );
				params.setFlag( eFullParamsFlags::Translate, translate_ );
				params.resetFlag( eFullParamsFlags::PrintRealtime );
				if( context_->runFull( params, clip ) != S_OK )
					return false;

				CComPtr<iTranscribeResult> result;
				sTranscribeLength length{};
				if( FAILED( context_->getResults(
					eResultFlags::Tokens | eResultFlags::Timestamps, &result ) ) ||
					!result || FAILED( result->getSize( length ) ) )
					return false;

				// Times in the result start at the beginning of the clip.
				const uint64_t origin = static_cast<uint64_t>( first ) *
					BuiltinWhisperAudioBuffer::ticksPerSecond /
					BuiltinWhisperAudioBuffer::sampleRate;
				const sSegment* const segments = result->getSegments();
				for( uint32_t i = 0; segments != nullptr && i < length.countSegments; i++ )
				{
					std::string text = segments[ i ].text ? segments[ i ].text : "";
					const size_t a = text.find_first_not_of( " \t\r\n" );
					if( a == std::string::npos )
						continue;
					text = text.substr( a, text.find_last_not_of( " \t\r\n" ) - a + 1 );
					AudioVerify::Cue cue;
					cue.begin = origin + segments[ i ].time.begin.ticks;
					cue.end = origin + segments[ i ].time.end.ticks;
					cue.text = std::move( text );
					out.cues.push_back( std::move( cue ) );
				}
				const sToken* const tokens = result->getTokens();
				double sum = 0;
				for( uint32_t i = 0; tokens != nullptr && i < length.countTokens; i++ )
				{
					if( ( tokens[ i ].flags & eTokenFlags::Special ) ||
						!( tokens[ i ].probability >= 0.0f && tokens[ i ].probability <= 1.0f ) )
						continue;
					sum += tokens[ i ].probability;
					out.tokens++;
				}
				out.meanProbability = out.tokens ? sum / static_cast<double>( out.tokens ) : 0.0;
				return true;
			}
			catch( const std::exception& )
			{
				return false;
			}
		}
	};

	// Check finished subtitles against the audio; cues are repaired in place.
	// Silero detections are combined with the energy map when both are available.
	inline AudioVerify::Report verifyWithBuiltinWhisper(
		std::vector<VulkanCli::Cue>& cues,
		const float* pcm,
		size_t samples,
		Whisper::iModel* model,
		uint32_t language,
		bool translate,
		const IBuiltinWhisperHostServices& host,
		const std::vector<SpeechRegion>* speech )
	{
		AudioVerify::Report report;
		try
		{
			AudioVerify::SpeechMap map = AudioVerify::analyseEnergy( pcm, samples );
			if( speech != nullptr && !speech->empty() )
			{
				const AudioVerify::SpeechMap detected = AudioVerify::fromRegions( *speech, samples );
				map = map.reliable ? AudioVerify::unionOf( map, detected ) : detected;
			}
			AuditDecoder decoder( model, pcm, samples, language, translate );
			report = AudioVerify::verify( cues, pcm, samples, map,
				[&decoder]( uint64_t begin, uint64_t end, AudioVerify::Candidate& candidate )
					{ return decoder.decode( begin, end, candidate ); },
				[&host]() { return host.cancellationRequested(); } );
		}
		catch( ... )
		{
			// Fail closed: preserve the original cues and report the verification failure.
			report = AudioVerify::Report{};
			report.decodes = report.failedDecodes = 1;
			report.decoderUnavailable = true;
			report.unresolved = true;
			report.verificationFailed = true;
		}
		return report;
	}
} }
