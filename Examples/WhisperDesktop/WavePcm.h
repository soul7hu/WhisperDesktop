#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace WhisperDesktop::WavePcm
{
	// 44-byte header for a 16 kHz, mono, signed 16-bit PCM WAV file.
	inline std::vector<std::uint8_t> wavHeader( std::uint32_t dataBytes )
	{
		std::vector<std::uint8_t> header( 44 );
		auto put32 = [&]( std::size_t at, std::uint32_t value )
		{ for( int i = 0; i < 4; ++i ) header[at + i] = static_cast<std::uint8_t>( value >> ( 8 * i ) ); };
		auto put16 = [&]( std::size_t at, std::uint16_t value )
		{ header[at] = static_cast<std::uint8_t>( value ); header[at + 1] = static_cast<std::uint8_t>( value >> 8 ); };
		std::copy_n( "RIFF", 4, header.begin() );
		put32( 4, 36 + dataBytes );
		std::copy_n( "WAVEfmt ", 8, header.begin() + 8 );
		put32( 16, 16 ); put16( 20, 1 ); put16( 22, 1 );
		put32( 24, 16000 ); put32( 28, 32000 );
		put16( 32, 2 ); put16( 34, 16 );
		std::copy_n( "data", 4, header.begin() + 36 );
		put32( 40, dataBytes );
		return header;
	}

	inline void floatToPcm16( const float* input, std::size_t count, std::int16_t* output )
	{
		for( std::size_t i = 0; i < count; ++i )
		{
			float value = input[i];
			if( !( value == value ) ) value = 0;
			value = (std::max)( -1.0f, (std::min)( 1.0f, value ) );
			output[i] = static_cast<std::int16_t>( value * 32767.0f + ( value >= 0 ? 0.5f : -0.5f ) );
		}
	}
}
