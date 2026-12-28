#pragma once
// The optional Vulkan engine: whisper.cpp's command line tool, built with its Vulkan backend, runs
// long recordings on the GPU without CUDA. This header has the parts which don't touch Windows:
// the command line, parsing of the tool's output, conversion of its subtitles, mapping of times.
// Portable C++17, tested by Tools/PortableTests
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <algorithm>
#include <cctype>
#include "VadPlan.h"
#include "TranscriptModel.h"

namespace WhisperDesktop { namespace VulkanCli
{
	// Short recordings don't pay for loading the model a second time
	constexpr int64_t minimumTicks = 5ll * 60 * 10'000'000;

	inline bool shouldUse( bool enabled, bool engineFound, int64_t durationTicks )
	{
		return enabled && engineFound && durationTicks >= minimumTicks;
	}

	// The application stores the language as up to 4 characters packed in a 32-bit integer, first character in the low byte
	inline std::string languageCode( uint32_t key )
	{
		if( key == UINT32_MAX )
			return "auto";
		std::string res;
		for( int i = 0; i < 4; i++ )
		{
			const char c = (char)( ( key >> ( 8 * i ) ) & 0xFF );
			if( c == '\0' )
				break;
			res.push_back( c );
		}
		if( res.empty() )
			res = "auto";
		return res;
	}

	// Quote one argument for CreateProcess: backslashes only matter in front of a quote
	inline std::wstring quoteArgument( const std::wstring& arg )
	{
		std::wstring res = L"\"";
		size_t backslashes = 0;
		for( wchar_t c : arg )
		{
			if( c == L'\\' )
			{
				backslashes++;
				continue;
			}
			if( c == L'"' )
			{
				res.append( backslashes * 2 + 1, L'\\' );
				res.push_back( L'"' );
			}
			else
			{
				res.append( backslashes, L'\\' );
				res.push_back( c );
			}
			backslashes = 0;
		}
		res.append( backslashes * 2, L'\\' );
		res.push_back( L'"' );
		return res;
	}

	struct Options
	{
		std::wstring executable, model, input, outputPrefix;
		// Only the recursively resolved CUDA DLL dependency directories are passed to the child.
		std::wstring dllSearchPath;
		std::wstring batchList = L"input.list";
		std::string language = "auto";
		bool translate = false;
		// One word per subtitle cue
		bool wordLevel = false;
		int device = -1;
		int threads = 0;
	};

	inline std::wstring buildCommandLine( const Options& o )
	{
		std::wstring cmd = quoteArgument( o.executable );
		cmd += L" -m " + quoteArgument( o.model );
		cmd += L" -f " + quoteArgument( o.input );
		cmd += L" -of " + quoteArgument( o.outputPrefix );
		cmd += L" -osrt -pp";
		cmd += L" -l " + std::wstring( o.language.begin(), o.language.end() );
		if( o.translate )
			cmd += L" -tr";
		if( o.wordLevel )
			cmd += L" -ml 1 -sow";
		if( o.threads > 0 )
			cmd += L" -t " + std::to_wstring( o.threads );
		if( o.device >= 0 )
			cmd += L" -dev " + std::to_wstring( o.device );
		return cmd;
	}

	// "whisper_print_progress_callback: progress =  42%"
	inline bool parseProgress( const std::string& line, int& percent )
	{
		const size_t p = line.find( "progress =" );
		if( p == std::string::npos )
			return false;
		size_t i = p + 10;
		while( i < line.size() && line[ i ] == ' ' )
			i++;
		int value = 0;
		size_t digits = 0;
		while( i < line.size() && std::isdigit( (unsigned char)line[ i ] ) && digits < 4 )
		{
			value = value * 10 + ( line[ i ] - '0' );
			i++;
			digits++;
		}
		if( digits == 0 || i >= line.size() || line[ i ] != '%' )
			return false;
		percent = std::min( value, 100 );
		return true;
	}

	struct Device
	{
		int index = -1;
		std::string name;
		// Integrated GPUs share the system memory
		bool unified = false;
	};

	// "ggml_vulkan: 0 = NVIDIA GeForce RTX 3050 Ti Laptop GPU (NVIDIA) | uma: 0 | fp16: 1 | ..."
	inline bool parseDevice( const std::string& line, Device& device )
	{
		static const char key[] = "ggml_vulkan: ";
		const size_t p = line.find( key );
		if( p == std::string::npos )
			return false;
		size_t i = p + sizeof( key ) - 1;
		int index = 0;
		size_t digits = 0;
		while( i < line.size() && std::isdigit( (unsigned char)line[ i ] ) && digits < 3 )
		{
			index = index * 10 + ( line[ i ] - '0' );
			i++;
			digits++;
		}
		if( digits == 0 || line.compare( i, 3, " = " ) != 0 )
			return false;
		i += 3;
		const size_t end = line.find( " | ", i );
		if( end == std::string::npos )
			return false;
		device.index = index;
		device.name = line.substr( i, end - i );
		device.unified = line.find( "uma: 1" ) != std::string::npos;
		return true;
	}

	// "ggml_vulkan: Found 2 Vulkan devices:"
	inline bool parseDeviceCount( const std::string& line, int& count )
	{
		static const char key[] = "ggml_vulkan: Found ";
		const size_t p = line.find( key );
		if( p == std::string::npos )
			return false;
		size_t i = p + sizeof( key ) - 1;
		int value = 0;
		size_t digits = 0;
		while( i < line.size() && std::isdigit( (unsigned char)line[ i ] ) && digits < 3 )
		{
			value = value * 10 + ( line[ i ] - '0' );
			i++;
			digits++;
		}
		if( digits == 0 )
			return false;
		count = value;
		return true;
	}

	// The device to run on when the tool's default is an integrated GPU, -1 to keep the default
	inline int betterDevice( const std::vector<Device>& devices, int current )
	{
		for( const Device& d : devices )
			if( d.index == current && !d.unified )
				return -1;
		for( const Device& d : devices )
			if( !d.unified && d.index != current )
				return d.index;
		return -1;
	}

	// Source-compatible alias: parser, chunk, and checkpoint APIs keep their
	// established VulkanCli::Cue spelling while the data model is engine-neutral.
	using Cue = WhisperDesktop::TranscriptModel::Cue;

	inline bool parseTimestamp( const std::string& s, size_t& pos, uint64_t& ticks )
	{
		auto number = [ & ]( uint64_t& v, size_t maxDigits ) -> bool
		{
			size_t digits = 0;
			v = 0;
			while( pos < s.size() && std::isdigit( (unsigned char)s[ pos ] ) && digits < maxDigits )
			{
				v = v * 10 + (uint64_t)( s[ pos ] - '0' );
				pos++;
				digits++;
			}
			return digits > 0;
		};
		uint64_t h, m, sec, ms;
		if( !number( h, 6 ) || pos >= s.size() || s[ pos ] != ':' ) return false;
		pos++;
		if( !number( m, 2 ) || pos >= s.size() || s[ pos ] != ':' ) return false;
		pos++;
		if( !number( sec, 2 ) || pos >= s.size() || ( s[ pos ] != ',' && s[ pos ] != '.' ) ) return false;
		pos++;
		if( !number( ms, 3 ) ) return false;
		ticks = ( ( h * 3600 + m * 60 + sec ) * 1000 + ms ) * 10'000;
		return true;
	}

	// SubRip text as written by whisper.cpp, UTF-8, with or without a BOM
	inline std::vector<Cue> parseSrt( const std::string& srt )
	{
		std::vector<Cue> res;
		size_t pos = 0;
		if( srt.compare( 0, 3, "\xEF\xBB\xBF" ) == 0 )
			pos = 3;
		bool inText = false;
		while( pos < srt.size() )
		{
			size_t eol = srt.find( '\n', pos );
			if( eol == std::string::npos )
				eol = srt.size();
			std::string line = srt.substr( pos, eol - pos );
			pos = eol + 1;
			while( !line.empty() && ( line.back() == '\r' || line.back() == ' ' ) )
				line.pop_back();

			const size_t arrow = line.find( " --> " );
			if( arrow != std::string::npos )
			{
				Cue cue;
				size_t p = 0;
				const std::string left = line.substr( 0, arrow );
				const std::string right = line.substr( arrow + 5 );
				if( parseTimestamp( left, p, cue.begin ) )
				{
					p = 0;
					if( parseTimestamp( right, p, cue.end ) )
					{
						res.push_back( std::move( cue ) );
						inText = true;
						continue;
					}
				}
			}
			if( line.empty() )
			{
				inText = false;
				continue;
			}
			if( inText && !res.empty() )
			{
				std::string& text = res.back().text;
				size_t start = 0;
				while( start < line.size() && line[ start ] == ' ' )
					start++;
				if( !text.empty() )
					text.push_back( ' ' );
				text.append( line, start, std::string::npos );
			}
		}
		return res;
	}

	// Move the times of the recognized cues from the packed audio to the original recording
	inline void remapCues( std::vector<Cue>& cues, const std::vector<VadPlan::Chunk>& plan, uint64_t sourceDurationTicks )
	{
		for( Cue& c : cues )
		{
			c.begin = std::min( VadPlan::toSourceTicks( plan, c.begin, false ), sourceDurationTicks );
			c.end = std::min( VadPlan::toSourceTicks( plan, c.end, true ), sourceDurationTicks );
			if( c.end < c.begin )
				c.end = c.begin;
		}
	}

	// 44 bytes of the header of a 16 kHz mono 16-bit WAV file
	inline std::vector<uint8_t> wavHeader( uint32_t dataBytes )
	{
		std::vector<uint8_t> h( 44 );
		auto put32 = [ & ]( size_t at, uint32_t v ) { for( int i = 0; i < 4; i++ ) h[ at + i ] = (uint8_t)( v >> ( 8 * i ) ); };
		auto put16 = [ & ]( size_t at, uint16_t v ) { h[ at ] = (uint8_t)v; h[ at + 1 ] = (uint8_t)( v >> 8 ); };
		std::copy_n( "RIFF", 4, h.begin() );
		put32( 4, 36 + dataBytes );
		std::copy_n( "WAVEfmt ", 8, h.begin() + 8 );
		put32( 16, 16 );
		put16( 20, 1 );
		put16( 22, 1 );
		put32( 24, 16000 );
		put32( 28, 32000 );
		put16( 32, 2 );
		put16( 34, 16 );
		std::copy_n( "data", 4, h.begin() + 36 );
		put32( 40, dataBytes );
		return h;
	}

	inline void floatToPcm16( const float* in, size_t count, int16_t* out )
	{
		for( size_t i = 0; i < count; i++ )
		{
			float v = in[ i ];
			if( !( v == v ) )
				v = 0;
			v = std::max( -1.0f, std::min( 1.0f, v ) );
			out[ i ] = (int16_t)( v * 32767.0f + ( v >= 0 ? 0.5f : -0.5f ) );
		}
	}
} }
