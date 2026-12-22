#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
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
		inline void appendPadded( std::string& output, std::uint64_t value, std::size_t width )
		{
			const std::string digits = std::to_string( value );
			if( digits.size() < width )
				output.append( width - digits.size(), '0' );
			output.append( digits );
		}

		inline std::string timestamp( std::uint64_t ticks, char separator )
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

			std::string result;
			result.reserve( 32 );
			appendPadded( result, hours, 2 );
			result.push_back( ':' );
			appendPadded( result, minutes, 2 );
			result.push_back( ':' );
			appendPadded( result, seconds, 2 );
			result.push_back( separator );
			appendPadded( result, milliseconds, 3 );
			return result;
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

	// The sink receives small UTF-8 byte blocks (including the BOM) in output order.
	// Returning false stops immediately, allowing file errors/cancellation to propagate.
	template<class Sink>
	inline bool write( const CueView* cues, std::size_t count, Format format, Sink&& sink )
	{
		if( ( count != 0 && cues == nullptr ) || !detail::supported( format ) )
			return false;

		static constexpr char bom[] = { char( 0xEF ), char( 0xBB ), char( 0xBF ) };
		if( !sink( std::string_view( bom, sizeof( bom ) ) ) )
			return false;

		if( format == Format::WebVtt && !sink( std::string_view( "WEBVTT\r\n\r\n" ) ) )
			return false;

		for( std::size_t i = 0; i < count; ++i )
		{
			const CueView& cue = cues[ i ];
			const std::string_view text = detail::skipLeadingSpaceAndTab( cue.text );
			std::string line;

			switch( format )
			{
			case Format::Text:
				if( !text.empty() )
					line.append( text.data(), text.size() );
				line += "\r\n";
				break;
			case Format::TextTimestamps:
				line = "[";
				line += detail::timestamp( cue.begin, '.' );
				line += " --> ";
				line += detail::timestamp( cue.end, '.' );
				line += "]  ";
				if( !text.empty() )
					line.append( text.data(), text.size() );
				line += "\r\n";
				break;
			case Format::SubRip:
				line = std::to_string( i + 1 );
				line += "\r\n";
				line += detail::timestamp( cue.begin, ',' );
				line += " --> ";
				line += detail::timestamp( cue.end, ',' );
				line += "\r\n";
				if( !text.empty() )
					line.append( text.data(), text.size() );
				line += "\r\n\r\n";
				break;
			case Format::WebVtt:
				line = detail::timestamp( cue.begin, '.' );
				line += " --> ";
				line += detail::timestamp( cue.end, '.' );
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

	// Vulkan and other segment-level engines already own TranscriptModel::Cue values.
	// Adapt them to the serializer's non-owning views without changing cue bytes or
	// retaining references beyond this synchronous write call.
	template<class Sink>
	inline bool writeModel(
		const TranscriptModel::Cue* cues, std::size_t count,
		Format format, Sink&& sink )
	{
		if( count != 0 && cues == nullptr )
			return false;

		std::vector<CueView> views;
		views.reserve( count );
		for( std::size_t i = 0; i < count; ++i )
		{
			const TranscriptModel::Cue& cue = cues[ i ];
			views.push_back( {
				cue.begin,
				cue.end,
				std::string_view( cue.text.data(), cue.text.size() )
			} );
		}
		return write( views.data(), views.size(), format, std::forward<Sink>( sink ) );
	}

} }
