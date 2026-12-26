#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <limits>
#include "../../Whisper/API/TranscribeStructs.h"
#include "../../Whisper/Whisper/DtwWordTiming.h"
#include "TranscriptModel.h"

namespace WhisperDesktop { namespace TranscriptSerializer
{
	enum class Format : std::uint8_t
	{
		Text,
		TextTimestamps,
		SubRip,
		WebVtt,
	};

	// Non-owning adapter used to stream Whisper sSegment or owned TranscriptModel::Cue
	// data without copying UTF-8 cue text.
	struct CueView
	{
		std::uint64_t begin;
		std::uint64_t end;
		std::string_view text;
	};

	namespace detail
	{
		// Append decimal digits from a bounded stack buffer. uint64_t needs at most
		// 20 decimal digits, so neither padding nor cue numbering creates a temporary string.
		inline void appendUnsigned(
			std::string& output, std::uint64_t value, std::size_t minimumWidth = 0 )
		{
			char reversedDigits[ 20 ];
			std::size_t digitCount = 0;
			do
			{
				reversedDigits[ digitCount++ ] =
					static_cast<char>( '0' + value % 10 );
				value /= 10;
			} while( value != 0 );

			if( digitCount < minimumWidth )
				output.append( minimumWidth - digitCount, '0' );
			while( digitCount != 0 )
				output.push_back( reversedDigits[ --digitCount ] );
		}

		inline void appendTimestamp(
			std::string& output, std::uint64_t ticks, char separator )
		{
			constexpr std::uint64_t ticksPerSecond = 10'000'000ull;
			constexpr std::uint64_t ticksPerMillisecond = 10'000ull;
			const std::uint64_t totalSeconds = ticks / ticksPerSecond;
			const std::uint64_t hours = totalSeconds / 3600;
			const std::uint64_t minutes = ( totalSeconds / 60 ) % 60;
			const std::uint64_t seconds = totalSeconds % 60;
			// Preserve the current writer contract: fractional milliseconds are truncated,
			// not rounded; hours have a minimum width of two, but are never capped at 99.
			const std::uint64_t milliseconds =
				( ticks % ticksPerSecond ) / ticksPerMillisecond;

			appendUnsigned( output, hours, 2 );
			output.push_back( ':' );
			appendUnsigned( output, minutes, 2 );
			output.push_back( ':' );
			appendUnsigned( output, seconds, 2 );
			output.push_back( separator );
			appendUnsigned( output, milliseconds, 3 );
		}

		inline std::string_view skipLeadingSpaceAndTab( std::string_view text ) noexcept
		{
			while( !text.empty() && ( text.front() == ' ' || text.front() == '\t' ) )
				text.remove_prefix( 1 );
			return text;
		}

		inline bool supported( Format format ) noexcept
		{
			switch( format )
			{
			case Format::Text:
			case Format::TextTimestamps:
			case Format::SubRip:
			case Format::WebVtt:
				return true;
			default:
				return false;
			}
		}
	}


	namespace detail
	{
		// Shared streaming core. The accessor returns only the current cue view, so
		// model-backed transcripts do not allocate a second O(n) array of CueView data.
		template<class CueAt, class Sink>
		inline bool writeRange(
			std::size_t count, Format format, CueAt& cueAt, Sink& sink )
		{
			if( !supported( format ) )
				return false;

			static constexpr char bom[] = { char( 0xEF ), char( 0xBB ), char( 0xBF ) };
			if( !sink( std::string_view( bom, sizeof( bom ) ) ) )
				return false;

			if( format == Format::WebVtt && !sink( std::string_view( "WEBVTT\r\n\r\n" ) ) )
				return false;

			// Reuse the same capacity for each cue instead of constructing a line string
			// and timestamp temporaries for every iteration.
			std::string line;
			for( std::size_t i = 0; i < count; ++i )
			{
				line.clear();
				const CueView cue = cueAt( i );
				const std::string_view text = skipLeadingSpaceAndTab( cue.text );

				switch( format )
				{
				case Format::Text:
					if( !text.empty() )
						line.append( text.data(), text.size() );
					line += "\r\n";
					break;
				case Format::TextTimestamps:
					line.push_back( '[' );
					appendTimestamp( line, cue.begin, '.' );
					line += " --> ";
					appendTimestamp( line, cue.end, '.' );
					line += "]  ";
					if( !text.empty() )
						line.append( text.data(), text.size() );
					line += "\r\n";
					break;
				case Format::SubRip:
					appendUnsigned( line, static_cast<std::uint64_t>( i + 1 ) );
					line += "\r\n";
					appendTimestamp( line, cue.begin, ',' );
					line += " --> ";
					appendTimestamp( line, cue.end, ',' );
					line += "\r\n";
					if( !text.empty() )
						line.append( text.data(), text.size() );
					line += "\r\n\r\n";
					break;
				case Format::WebVtt:
					appendTimestamp( line, cue.begin, '.' );
					line += " --> ";
					appendTimestamp( line, cue.end, '.' );
					line += "\r\n";
					if( !text.empty() )
						line.append( text.data(), text.size() );
					line += "\r\n\r\n";
					break;
				default:
					return false;
				}

				if( !sink( std::string_view( line ) ) )
					return false;
			}
			return true;
		}
	}

	// The sink receives small UTF-8 byte blocks (including the BOM) in output order.
	// Returning false stops immediately, allowing file errors/cancellation to propagate.
	template<class Sink>
	inline bool write( const CueView* cues, std::size_t count, Format format, Sink&& sink )
	{
		if( count != 0 && cues == nullptr )
			return false;
		auto cueAt = [cues]( std::size_t index ) noexcept { return cues[ index ]; };
		return detail::writeRange( count, format, cueAt, sink );
	}

	// Adapt the built-in Whisper segment shape on demand. This remains a template so
	// the portable serializer does not depend on the Whisper or Windows API headers.
	template<class Segment, class Sink>
	inline bool writeSegments(
		const Segment* segments, std::size_t count,
		Format format, Sink&& sink )
	{
		if( count != 0 && segments == nullptr )
			return false;
		auto cueAt = [segments]( std::size_t index ) noexcept
		{
			const Segment& segment = segments[ index ];
			return CueView{
				segment.time.begin.ticks,
				segment.time.end.ticks,
				std::string_view( segment.text ? segment.text : "" )
			};
		};
		return detail::writeRange( count, format, cueAt, sink );
	}

	// Adapt owned model cues one at a time; no temporary CueView array is allocated.
	template<class Sink>
	inline bool writeModel(
		const TranscriptModel::Cue* cues, std::size_t count,
		Format format, Sink&& sink )
	{
		if( count != 0 && cues == nullptr )
			return false;
		auto cueAt = [cues]( std::size_t index ) noexcept
		{
			const TranscriptModel::Cue& cue = cues[ index ];
			return CueView{
				cue.begin,
				cue.end,
				std::string_view( cue.text.data(), cue.text.size() )
			};
		};
		return detail::writeRange( count, format, cueAt, sink );
	}

	// Word-level SubRip preparation. Grouping and timing are portable; the host
	// retains BOM/file writes and the established Windows timestamp formatter.
	struct WordCueView
	{
		std::uint64_t begin;
		std::uint64_t end;
		std::string_view text;
	};

	template<class Segment, class Token, class Sink>
	inline bool forEachWordCue(
		const Segment* segments, std::size_t segmentCount,
		const Token* tokens, Sink&& sink )
	{
		if( segmentCount != 0 && ( segments == nullptr || tokens == nullptr ) )
			return false;
		for( std::size_t i = 0; i < segmentCount; ++i )
		{
			const Segment& segment = segments[ i ];
			std::uint64_t totalFallbackWeight = 0;
			for( std::uint32_t j = 0; j < segment.countTokens; ++j )
			{
				const Token& token = tokens[ segment.firstToken + j ];
				if( ( token.flags & Whisper::eTokenFlags::Special ) || token.text == nullptr )
					continue;
				const std::uint64_t weight = Dtw::fallbackTokenWeight( token.vlen, token.text );
				totalFallbackWeight = weight > ( std::numeric_limits<std::uint64_t>::max )() - totalFallbackWeight
					? ( std::numeric_limits<std::uint64_t>::max )() : totalFallbackWeight + weight;
			}
			if( totalFallbackWeight == 0 )
				totalFallbackWeight = 1;

			std::uint64_t wordFallbackOffset = 0;
			std::uint64_t wordFallbackWeight = 0;
			std::string wordText;
			const Token* wordFirst = nullptr;
			const Token* wordLast = nullptr;
			auto emitWord = [&]() -> bool
			{
				if( wordFirst == nullptr || wordLast == nullptr || wordText.empty() )
					return true;
				const std::uint64_t weight = wordFallbackWeight ? wordFallbackWeight : 1;
				Dtw::WordInterval interval;
				if( Dtw::resolveWordIntervalPreservingText(
					wordFirst->timeDtwStart.ticks, wordLast->timeDtw.ticks,
					wordFirst->time.begin.ticks, wordLast->time.end.ticks,
					segment.time.begin.ticks, segment.time.end.ticks,
					wordFallbackOffset, weight, totalFallbackWeight, interval ) )
				{
					const std::string_view text = detail::skipLeadingSpaceAndTab( wordText );
					if( !sink( WordCueView{ interval.startTicks, interval.endTicks, text } ) )
						return false;
				}
				if( wordFallbackOffset > totalFallbackWeight ||
					weight > totalFallbackWeight - wordFallbackOffset )
					wordFallbackOffset = totalFallbackWeight;
				else
					wordFallbackOffset += weight;
				wordFallbackWeight = 0;
				wordText.clear();
				wordFirst = nullptr;
				wordLast = nullptr;
				return true;
			};

			for( std::uint32_t j = 0; j < segment.countTokens; ++j )
			{
				const Token& token = tokens[ segment.firstToken + j ];
				if( ( token.flags & Whisper::eTokenFlags::Special ) || token.text == nullptr )
					continue;
				const bool startsWord = wordFirst == nullptr || token.text[ 0 ] == ' ' ||
					Dtw::startsWithCjkCodePoint( token.text );
				if( startsWord && wordFirst != nullptr && !emitWord() )
					return false;
				if( wordFirst == nullptr )
					wordFirst = &token;
				wordLast = &token;
				const std::uint64_t weight = Dtw::fallbackTokenWeight( token.vlen, token.text );
				wordFallbackWeight = weight > ( std::numeric_limits<std::uint64_t>::max )() - wordFallbackWeight
					? ( std::numeric_limits<std::uint64_t>::max )() : wordFallbackWeight + weight;
				wordText += token.text;
			}
			if( !emitWord() )
				return false;
		}
		return true;
	}

} }
