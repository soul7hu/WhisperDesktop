#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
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

} }
