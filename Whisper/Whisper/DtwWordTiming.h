#pragma once

#include <cmath>
#include <cstdint>
#include <limits>

namespace WhisperDesktop
{
	namespace Dtw
	{
		struct WordInterval
		{
			uint64_t startTicks = 0;
			uint64_t endTicks = 0;
		};

		// Incomplete UTF-8 prefixes are not word boundaries: keep them with the
		// following token so Whisper tokens that split a code point stay intact.
		inline bool startsWithCjkCodePoint( const char* text ) noexcept
		{
			if( nullptr == text || '\0' == text[ 0 ] )
				return false;
			const auto* p = reinterpret_cast<const unsigned char*>( text );
			uint32_t codePoint = 0;
			size_t length = 0;
			if( p[ 0 ] >= 0xC2 && p[ 0 ] <= 0xDF )
			{
				codePoint = p[ 0 ] & 0x1F;
				length = 2;
			}
			else if( p[ 0 ] >= 0xE0 && p[ 0 ] <= 0xEF )
			{
				codePoint = p[ 0 ] & 0x0F;
				length = 3;
			}
			else if( p[ 0 ] >= 0xF0 && p[ 0 ] <= 0xF4 )
			{
				codePoint = p[ 0 ] & 0x07;
				length = 4;
			}
			else
				return false;

			for( size_t i = 1; i < length; i++ )
			{
				if( '\0' == p[ i ] || ( p[ i ] & 0xC0 ) != 0x80 )
					return false;
				codePoint = ( codePoint << 6 ) | ( p[ i ] & 0x3F );
			}
			if( ( length == 2 && codePoint < 0x80 ) ||
				( length == 3 && codePoint < 0x800 ) ||
				( length == 4 && codePoint < 0x10000 ) ||
				codePoint > 0x10FFFF ||
				( codePoint >= 0xD800 && codePoint <= 0xDFFF ) )
				return false;

			return
				( codePoint >= 0x2E80 && codePoint <= 0x2FFF ) ||
				( codePoint >= 0x3000 && codePoint <= 0x30FF ) ||
				( codePoint >= 0x3100 && codePoint <= 0x312F ) ||
				( codePoint >= 0x31A0 && codePoint <= 0x31FF ) ||
				( codePoint >= 0x3400 && codePoint <= 0x4DBF ) ||
				( codePoint >= 0x4E00 && codePoint <= 0x9FFF ) ||
				( codePoint >= 0xAC00 && codePoint <= 0xD7AF ) ||
				( codePoint >= 0xF900 && codePoint <= 0xFAFF ) ||
				( codePoint >= 0xFF65 && codePoint <= 0xFF9F ) ||
				( codePoint >= 0x1100 && codePoint <= 0x11FF ) ||
				( codePoint >= 0x20000 && codePoint <= 0x323AF );
		}

		inline uint64_t countUtf8CodePoints( const char* text ) noexcept
		{
			if( nullptr == text )
				return 0;
			uint64_t count = 0;
			for( const auto* p = reinterpret_cast<const unsigned char*>( text ); *p; ++p )
				if( ( *p & 0xC0 ) != 0x80 )
					++count;
			return count;
		}

		// Reuse Whisper's existing voice-length heuristic; use text length when absent.
		inline uint64_t fallbackTokenWeight( float voiceLength, const char* text ) noexcept
		{
			if( std::isfinite( voiceLength ) && voiceLength > 0.0f )
			{
				const double scaled = static_cast<double>( voiceLength ) * 1000.0;
				if( scaled < static_cast<double>( std::numeric_limits<uint64_t>::max() ) )
				{
					const uint64_t value = static_cast<uint64_t>( scaled );
					return value ? value : 1;
				}
			}
			return countUtf8CodePoints( text );
		}

		inline bool resolveWordInterval(
			uint64_t dtwStart, uint64_t dtwEnd,
			uint64_t fallbackStart, uint64_t fallbackEnd,
			uint64_t segmentStart, uint64_t segmentEnd,
			WordInterval& result ) noexcept
		{
			if( segmentEnd <= segmentStart )
				return false;
			const auto clamp = [segmentStart, segmentEnd]( uint64_t value ) noexcept
			{
				return value < segmentStart ? segmentStart : ( value > segmentEnd ? segmentEnd : value );
			};
			const bool hasDtw = dtwEnd > 0 && dtwStart != UINT64_MAX && dtwStart <= dtwEnd;
			uint64_t start = clamp( hasDtw ? dtwStart : fallbackStart );
			uint64_t end = clamp( hasDtw ? dtwEnd : fallbackEnd );
			if( end <= start && hasDtw )
			{
				start = clamp( fallbackStart );
				end = clamp( fallbackEnd );
			}
			if( end <= start )
				return false;
			result.startTicks = start;
			result.endTicks = end;
			return true;
		}

		// If neither token timing source is usable, spread cues across the segment.
		inline bool resolveWordIntervalPreservingText(
			uint64_t dtwStart, uint64_t dtwEnd,
			uint64_t fallbackStart, uint64_t fallbackEnd,
			uint64_t segmentStart, uint64_t segmentEnd,
			uint64_t wordOffset, uint64_t wordWeight, uint64_t totalWeight,
			WordInterval& result ) noexcept
		{
			if( resolveWordInterval( dtwStart, dtwEnd, fallbackStart, fallbackEnd,
				segmentStart, segmentEnd, result ) )
				return true;
			if( segmentEnd <= segmentStart || 0 == totalWeight || 0 == wordWeight ||
				wordOffset > totalWeight || wordWeight > totalWeight - wordOffset )
				return false;

			const uint64_t duration = segmentEnd - segmentStart;
			const auto scaledOffset = [duration, totalWeight]( uint64_t weight ) noexcept
			{
				const uint64_t whole = duration / totalWeight;
				const uint64_t remainder = duration % totalWeight;
				return whole * weight +
					static_cast<uint64_t>( static_cast<long double>( remainder ) * weight / totalWeight );
			};
			result.startTicks = segmentStart + scaledOffset( wordOffset );
			result.endTicks = segmentStart + scaledOffset( wordOffset + wordWeight );
			return result.endTicks > result.startTicks;
		}
	}
}
