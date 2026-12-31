#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include <utility>

namespace WhisperDesktop::Refinement
{
	using std::size_t;
	using std::string;

	enum class Format { Text, Srt, Vtt };
	struct Edit { size_t begin, end; string term; bool observed; bool dictionary; };
	using Edits = std::vector<Edit>;

	struct EditGroup
	{
		string source;
		string term;
		Edits occurrences;
		bool observed = false;
		bool dictionary = false;
	};

	// Combine identical replacements so one review decision covers every
	// occurrence of the same spoken phrase in the transcript.
	inline std::vector<EditGroup> groupEdits( const string& file, const Edits& edits )
	{
		std::vector<EditGroup> groups;
		std::map<std::pair<string, string>, size_t> lookup;
		for( const Edit& edit : edits )
		{
			if( edit.begin > edit.end || edit.end > file.size() ) continue;
			string source = file.substr( edit.begin, edit.end - edit.begin );
			auto key = std::make_pair( source, edit.term );
			auto found = lookup.find( key );
			if( found == lookup.end() )
			{
				const size_t index = groups.size();
				lookup.emplace( key, index );
				groups.push_back( { source, edit.term, {}, edit.observed, edit.dictionary } );
				found = lookup.find( key );
			}
			EditGroup& group = groups[ found->second ];
			group.occurrences.push_back( edit );
			group.observed |= edit.observed;
			group.dictionary |= edit.dictionary;
		}
		return groups;
	}

	// Visit only transcript payload. Original file bytes, timestamps and line endings
	// are never reconstructed from parsed subtitle structures.
	template<class F> void payload( const string& file, Format format, F visit )
	{
		bool first = true, body = false, metadata = false;
		for( size_t at = file.compare( 0, 3, "\xef\xbb\xbf" ) == 0 ? 3 : 0; at < file.size(); )
		{
			const size_t nl = file.find( '\n', at );
			const size_t offset = at;
			string line = file.substr( at, nl == string::npos ? string::npos : nl - at );
			at = nl == string::npos ? file.size() : nl + 1;
			if( !line.empty() && line.back() == '\r' ) line.pop_back();

			if( format == Format::Text )
			{
				const size_t close = line.find( ']' );
				const size_t arrow = line.find( " --> " );
				const size_t skip = !line.empty() && line[0] == '[' && close != string::npos &&
					arrow != string::npos && arrow < close ? close + 1 : 0;
				visit( offset + skip, line.substr( skip ) );
				continue;
			}
			if( line.find_first_not_of( " \t" ) == string::npos )
			{
				first = true;
				body = metadata = false;
				continue;
			}
			if( first && format == Format::Vtt )
				metadata = line.find( "WEBVTT" ) == 0 || line.find( "NOTE" ) == 0 ||
					line == "STYLE" || line == "REGION";
			first = false;
			if( metadata ) continue;
			if( line.find( "-->" ) != string::npos ) { body = true; continue; }
			if( body && line.find_first_of( "<>" ) == string::npos ) visit( offset, line );
		}
	}

	// Remove the isolate controls written by the earlier, faulty RTL attempt.
	// These controls are not retained in editable text; the editor sets paragraph
	// direction itself and saved RTL lines receive RLM boundary marks.
	inline string stripBidiIsolates( const string& file, Format )
	{
		string result;
		result.reserve( file.size() );
		for( size_t i = 0; i < file.size(); )
		{
			if( i + 2 < file.size() && (unsigned char)file[i] == 0xe2 &&
				(unsigned char)file[i + 1] == 0x81 &&
				(unsigned char)file[i + 2] >= 0xa6 &&
				(unsigned char)file[i + 2] <= 0xa9 )
			{
				i += 3;
				continue;
			}
			result += file[i++];
		}
		return result;
	}

	inline void normalizeLine( string& line )
	{
		for( size_t i = 0; i < line.size(); ++i )
		{
			const unsigned char c = (unsigned char)line[i];
			if( c < 128 && !( ( c >= 'A' && c <= 'Z' ) || ( c >= 'a' && c <= 'z' ) ||
				( c >= '0' && c <= '9' ) || c == '_' ) )
				line[i] = ' ';

			if( c == 0xe2 && i + 2 < line.size() )
			{
				const unsigned char second = (unsigned char)line[i + 1];
				const unsigned char third = (unsigned char)line[i + 2];
				const bool bidiControl =
					( second == 0x80 && ( third == 0x8c || third == 0x8e || third == 0x8f ||
						( third >= 0xaa && third <= 0xae ) ) ) ||
					( second == 0x81 && third >= 0xa6 && third <= 0xa9 );
				if( bidiControl )
				{
					line[i] = line[i + 1] = line[i + 2] = ' ';
					i += 2;
					continue;
				}
			}
			if( i + 1 >= line.size() ) continue;
			const unsigned char d = (unsigned char)line[i + 1];
			if( ( c == 0xd8 && ( d == 0x8c || d == 0x9b || d == 0x9c || d == 0x9f ) ) ||
				( c == 0xc2 && ( d == 0xab || d == 0xbb ) ) )
			{
				line[i] = line[i + 1] = ' ';
				++i;
			}
			else if( c == 0xd9 && ( d == 0x8a || d == 0x83 ) )
			{
				line[i] = char( d == 0x8a ? 0xdb : 0xda );
				line[i + 1] = char( d == 0x8a ? 0x8c : 0xa9 );
				++i;
			}
		}
	}

	// Collapse repeated spaces for phrase lookup while retaining a byte-for-byte
	// map to the normalized line. This keeps edit offsets valid for UTF-8.
	inline string compactSpaces( const string& source, std::vector<size_t>* offsets = nullptr )
	{
		string result;
		if( offsets ) offsets->clear();
		for( size_t i = 0; i < source.size(); ++i )
		{
			if( source[i] == ' ' && ( result.empty() || result.back() == ' ' ) ) continue;
			result += source[i];
			if( offsets ) offsets->push_back( i );
		}
		if( !result.empty() && result.back() == ' ' )
		{
			result.pop_back();
			if( offsets ) offsets->pop_back();
		}
		return result;
	}

	inline bool isSpelledAcronym( const string& term )
	{
		return !term.empty() && std::all_of( term.begin(), term.end(),
			[]( unsigned char c ) { return c >= 'A' && c <= 'Z'; } );
	}

	inline Edits suggest( const string& file, Format format )
	{
		// UTF-8 literals are independent of the MSVC execution code page.
		static const char* const letters[] = {
#define WD_NAME(x) reinterpret_cast<const char*>(u8##x)
			WD_NAME("ای"),WD_NAME("بی"),WD_NAME("سی"),WD_NAME("دی"),WD_NAME("ای"),WD_NAME("اف"),
			WD_NAME("جی"),WD_NAME("اچ"),WD_NAME("آی"),WD_NAME("جی"),WD_NAME("کی"),WD_NAME("ال"),
			WD_NAME("ام"),WD_NAME("ان"),WD_NAME("او"),WD_NAME("پی"),WD_NAME("کیو"),WD_NAME("آر"),
			WD_NAME("اس"),WD_NAME("تی"),WD_NAME("یو"),WD_NAME("وی"),WD_NAME("دبلیو"),WD_NAME("ایکس"),
			WD_NAME("وای"),WD_NAME("زد")
#undef WD_NAME
		};
		struct Target { string term; bool observed = false; };
		std::map<string, Target> index;
		auto add = [&]( const string& term, bool observed )
		{
			if( !isSpelledAcronym( term ) ) return;
			string key;
			for( char c : term )
			{
				if( !key.empty() ) key += ' ';
				key += letters[c - 'A'];
			}
			auto& entry = index[key];
			if( entry.term.empty() ) entry.term = term;
			else if( entry.term != term ) entry.term = "?";
			entry.observed |= observed;
		};
		for( auto term : {
			"VPN", "DNS", "HTTP", "HTTPS", "API", "CPU", "GPU", "USB", "TCP", "UDP",
			"SSH", "SSL", "TLS", "SQL", "HTML", "CSS", "URL", "RAM", "VRAM", "SDK",
			"CDN", "PDF", "AES", "VAD", "GGUF", "SRT", "VTT", "CLI", "GUI", "JSON",
			"YAML", "XML", "OCR", "ASR", "RTF", "WAV", "FLAC"
		} ) add( term, false );

		auto scan = [&]( auto fn )
		{
			payload( file, format, [&]( size_t base, string line )
			{
				normalizeLine( line );
				for( size_t a = 0; ( a = line.find_first_not_of( ' ', a ) ) != string::npos; )
				{
					size_t b = line.find( ' ', a );
					if( b == string::npos ) b = line.size();
					fn( base + a, base + b, line.substr( a, b - a ) );
					a = b;
				}
			} );
		};

		// An uppercase occurrence elsewhere in this file is only supporting context,
		// not evidence that the specific Persian occurrence matches the audio.
		scan( [&]( size_t, size_t, const string& word )
		{
			if( word.size() >= 3 && word.size() <= 8 &&
				word.find_first_not_of( "ABCDEFGHIJKLMNOPQRSTUVWXYZ" ) == string::npos )
				add( word, true );
		} );

		Edits edits;
		string run;
		size_t start = 0, last = 0;
		auto flush = [&]
		{
			if( run.empty() ) return;
			auto it = index.find( run );
			if( it != index.end() && it->second.term != "?" )
				edits.push_back( { start, last, it->second.term, it->second.observed, false } );
			run.clear();
		};
		scan( [&]( size_t a, size_t b, const string& word )
		{
			bool name = false;
			for( auto letter : letters ) if( word == letter ) { name = true; break; }
			if( !name || a != last + 1 || last >= file.size() || file[last] != ' ' ) flush();
			if( !name ) return;
			if( run.empty() ) start = a;
			else run += ' ';
			run += word;
			last = b;
		} );
		flush();

		// Curated, exact Persian phonetic aliases. These are suggestions, never
		// automatic replacements. Keep this starter list conservative and reviewable.
#define WD_TEXT(x) reinterpret_cast<const char*>(u8##x)
		struct Alias { const char* spoken; const char* replacement; };
		static const Alias aliases[] = {
			{ WD_TEXT("ای اس"), "AES" },
			{ WD_TEXT("ریوز"), "Reuse" },
			{ WD_TEXT("یوزج"), "Usage" },
			{ WD_TEXT("فیک یوآرلز"), "Fake URLs" },
			{ WD_TEXT("تیلش اف"), "tail -f" }
		};
#undef WD_TEXT
		payload( file, format, [&]( size_t base, string line )
		{
			normalizeLine( line );
			std::vector<size_t> offsets;
			const string compact = compactSpaces( line, &offsets );
			for( const Alias& alias : aliases )
			{
				string needle = alias.spoken;
				normalizeLine( needle );
				needle = compactSpaces( needle );
				if( needle.empty() ) continue;
				for( size_t at = 0; ( at = compact.find( needle, at ) ) != string::npos; ++at )
				{
					const size_t after = at + needle.size();
					const bool left = at == 0 || compact[at - 1] == ' ';
					const bool right = after == compact.size() || compact[after] == ' ';
					if( left && right )
					{
						const size_t begin = offsets[at];
						const size_t end = offsets[after - 1] + 1;
						edits.push_back( { base + begin, base + end, alias.replacement, false, true } );
					}
				}
			}
		} );

		// Sort and reject overlapping/competing suggestions. This guarantees the
		// writer can apply edits in one forward pass without offset underflow.
		std::sort( edits.begin(), edits.end(), []( const Edit& a, const Edit& b )
		{
			return a.begin != b.begin ? a.begin < b.begin : a.end < b.end;
		} );
		Edits safe;
		for( size_t i = 0; i < edits.size(); )
		{
			size_t j = i + 1;
			size_t groupEnd = edits[i].end;
			while( j < edits.size() && edits[j].begin < groupEnd )
			{
				groupEnd = std::max( groupEnd, edits[j].end );
				++j;
			}
			bool identical = true;
			for( size_t k = i + 1; k < j; ++k )
				identical &= edits[k].begin == edits[i].begin && edits[k].end == edits[i].end &&
					edits[k].term == edits[i].term;
			if( j == i + 1 || identical ) safe.push_back( edits[i] );
			i = j;
		}
		return safe;
	}

	// Parse the timestamp formats emitted by this application (SRT comma,
	// VTT/TXT period). Also accepts WebVTT's MM:SS.mmm form.
	inline bool parseClock( const string& value, uint64_t& ticks )
	{
		size_t p = 0;
		while( p < value.size() && ( value[p] == ' ' || value[p] == '\t' || value[p] == '[' ) ) ++p;
		auto readNumber = [&]( uint64_t& number ) -> bool
		{
			const size_t begin = p;
			number = 0;
			while( p < value.size() && value[p] >= '0' && value[p] <= '9' )
			{
				const uint64_t digit = (uint64_t)( value[p++] - '0' );
				if( number > ( UINT64_MAX - digit ) / 10 ) return false;
				number = number * 10 + digit;
			}
			return p > begin;
		};

		uint64_t first = 0, second = 0, third = 0;
		if( !readNumber( first ) || p >= value.size() || value[p++] != ':' || !readNumber( second ) )
			return false;
		uint64_t hours = 0, minutes = first, seconds = second;
		if( p < value.size() && value[p] == ':' )
		{
			++p;
			hours = first;
			minutes = second;
			if( !readNumber( third ) ) return false;
			seconds = third;
		}
		if( minutes >= 60 || seconds >= 60 || p >= value.size() ||
			( value[p] != ',' && value[p] != '.' ) ) return false;
		++p;

		uint64_t millis = 0;
		size_t fractionalDigits = 0;
		while( p < value.size() && value[p] >= '0' && value[p] <= '9' )
		{
			if( fractionalDigits < 3 ) millis = millis * 10 + (uint64_t)( value[p] - '0' );
			++fractionalDigits;
			++p;
		}
		if( fractionalDigits == 0 ) return false;
		if( fractionalDigits == 1 ) millis *= 100;
		else if( fractionalDigits == 2 ) millis *= 10;

		if( hours > ( UINT64_MAX / 1000 - 3599999 ) / 3600 ) return false;
		const uint64_t totalSeconds = hours * 3600 + minutes * 60 + seconds;
		if( totalSeconds > ( UINT64_MAX / 10000 - millis ) / 1000 ) return false;
		ticks = ( totalSeconds * 1000 + millis ) * 10000;
		return true;
	}

	inline bool parseTimeRange( const string& line, uint64_t& begin, uint64_t& end )
	{
		const size_t arrow = line.find( "-->" );
		if( arrow == string::npos ) return false;
		if( !parseClock( line.substr( 0, arrow ), begin ) ) return false;
		if( !parseClock( line.substr( arrow + 3 ), end ) ) return false;
		return end > begin;
	}

	// Locate the cue timestamp belonging to a payload byte offset. Plain TXT
	// without timestamps deliberately returns false rather than guessing timing.
	inline bool cueTimeAt( const string& file, Format format, size_t offset,
		uint64_t& begin, uint64_t& end )
	{
		if( offset > file.size() ) return false;
		const size_t lineStartAt = offset == 0 ? 0 : file.rfind( '\n', offset - 1 );
		const size_t lineStart = lineStartAt == string::npos ? 0 : lineStartAt + 1;
		if( format == Format::Text )
		{
			const size_t lineEnd = file.find_first_of( "\r\n", lineStart );
			return parseTimeRange( file.substr( lineStart,
				lineEnd == string::npos ? string::npos : lineEnd - lineStart ), begin, end );
		}

		size_t cursor = lineStart;
		for( unsigned depth = 0; depth < 8 && cursor > 0; ++depth )
		{
			const size_t previousEnd = cursor - 1;
			const size_t previousBreak = previousEnd == 0 ? string::npos : file.rfind( '\n', previousEnd - 1 );
			const size_t previousStart = previousBreak == string::npos ? 0 : previousBreak + 1;
			const string line = file.substr( previousStart, previousEnd - previousStart );
			if( parseTimeRange( line, begin, end ) ) return true;
			cursor = previousStart;
		}
		return false;
	}

	// Extract timing/numbering information that transcript editing must preserve.
	// Payload text is intentionally excluded so ordinary transcription fixes remain editable.
	inline std::vector<string> subtitleTimingStructure( const string& file, Format format )
	{
		std::vector<string> structure;
		string previousNonEmpty;
		for( size_t at = file.compare( 0, 3, "\xef\xbb\xbf" ) == 0 ? 3 : 0; at < file.size(); )
		{
			const size_t nl = file.find( '\n', at );
			string line = file.substr( at, nl == string::npos ? string::npos : nl - at );
			at = nl == string::npos ? file.size() : nl + 1;
			if( !line.empty() && line.back() == '\r' ) line.pop_back();

			if( format == Format::Text )
			{
				const size_t open = line.find( '[' );
				const size_t close = open == string::npos ? string::npos : line.find( ']', open + 1 );
				if( open != string::npos && close != string::npos )
				{
					const string stamp = line.substr( open, close - open + 1 );
					uint64_t begin = 0, end = 0;
					if( parseTimeRange( stamp, begin, end ) )
						structure.push_back( "T:" + stamp );
				}
			}
			else if( line.find( "-->" ) != string::npos )
			{
				uint64_t begin = 0, end = 0;
				if( parseTimeRange( line, begin, end ) )
				{
					if( format == Format::Srt && !previousNonEmpty.empty() &&
						previousNonEmpty.find_first_not_of( "0123456789" ) == string::npos )
						structure.push_back( "N:" + previousNonEmpty );
					structure.push_back( "T:" + line );
				}
			}
			if( line.find_first_not_of( " \t" ) != string::npos )
				previousNonEmpty = line;
			else
				previousNonEmpty.clear();
		}
		return structure;
	}

	inline bool sameSubtitleTiming( const string& before, const string& after, Format format )
	{
		return subtitleTimingStructure( before, format ) == subtitleTimingStructure( after, format );
	}

	// A deliberate Toolbox structure operation (auto-split, timing repair,
	// merge/split, added segment) rewrites numbering/timings on purpose, so the
	// strict equality above does not apply. Validate the regenerated file
	// structurally instead: at least one cue, every timing line parses (which
	// already requires end after begin), cue begins are non-decreasing, and SRT
	// cue numbers run sequentially from 1.
	inline bool validRegeneratedTiming( const string& after, Format format, uint64_t maxViolations = 0, uint64_t* firstBadCue = nullptr, uint64_t* violationsFound = nullptr )
	{
		if( format == Format::Text )
		{
			if( violationsFound ) *violationsFound = 0;
			return after.find_first_not_of( " \t\r\n" ) != string::npos;
		}
		// Zero-length or out-of-order cues are violations, not automatic failures:
		// a structural save may keep problems the loaded file already had (audit
		// F20) but must not introduce new ones beyond maxViolations.
		uint64_t violations = 0;
		bool havePrevious = false;
		uint64_t previousBegin = 0;
		uint64_t expectIndex = 1;
		uint64_t cueOrdinal = 0;
		string previousNonEmpty;
		size_t at = 0;
		auto noteViolation = [&]()
		{
			if( violations == 0 && firstBadCue )
				*firstBadCue = cueOrdinal;
			++violations;
		};
		while( at < after.size() )
		{
			const size_t nl = after.find( '\n', at );
			string line = after.substr( at, nl == string::npos ? string::npos : nl - at );
			at = nl == string::npos ? after.size() : nl + 1;
			if( !line.empty() && line.back() == '\r' ) line.pop_back();

			if( line.find( "-->" ) != string::npos )
			{
				++cueOrdinal;
				uint64_t begin = 0, end = 0;
				if( !parseTimeRange( line, begin, end ) )
					noteViolation();
				else
				{
					if( havePrevious && begin < previousBegin )
						noteViolation();
					previousBegin = begin;
					havePrevious = true;
				}
				if( format == Format::Srt )
				{
					if( previousNonEmpty.empty() ||
						previousNonEmpty.find_first_not_of( "0123456789" ) != string::npos )
					{
						if( violationsFound ) *violationsFound = violations;
						return false;
					}
					uint64_t index = 0;
					for( char ch : previousNonEmpty ) index = index * 10 + (uint64_t)( ch - '0' );
					if( index != expectIndex )
					{
						if( violationsFound ) *violationsFound = violations;
						return false;
					}
					++expectIndex;
				}
				if( violations > maxViolations )
				{
					if( violationsFound ) *violationsFound = violations;
					return false;
				}
			}
			if( line.find_first_not_of( " \t" ) != string::npos )
				previousNonEmpty = line;
			else
				previousNonEmpty.clear();
		}
		if( violationsFound ) *violationsFound = violations;
		return cueOrdinal > 0 && violations <= maxViolations;
	}

	// How many cues in a file already break the regenerated-timing rules
	// (audit F20). A structural save may keep pre-existing problems; it may
	// not introduce new ones.
	inline uint64_t countTimingViolations( const string& text, Format format, uint64_t* firstBadCue = nullptr )
	{
		uint64_t violations = 0;
		validRegeneratedTiming( text, format, (uint64_t)-1, firstBadCue, &violations );
		return violations;
	}

	// RLM is a zero-width strong RTL character. SRT/VTT do not carry a paragraph
	// direction field, so add one at both ends of each RTL subtitle text line.
	// Timing lines and cue numbers are never altered.
	// Remove our RLM / RLE / PDF controls before editing or re-exporting.
	inline string stripRtlMarks( const string& file )
	{
		const string mark = "\xE2\x80\x8F";
		string result;
		result.reserve( file.size() );
		for( size_t i = 0; i < file.size(); )
		{
			if( i + mark.size() <= file.size() &&
				( file.compare( i, mark.size(), mark ) == 0 ||
				  file.compare( i, 3, "\xE2\x80\xAB" ) == 0 ||
				  file.compare( i, 3, "\xE2\x80\xAC" ) == 0 ) )
			{
				i += mark.size();
				continue;
			}
			result += file[i++];
		}
		return result;
	}

	inline bool containsRtlScript( const string& value )
	{
		for( size_t i = 0; i < value.size(); )
		{
			const unsigned char first = (unsigned char)value[i];
			uint32_t codepoint = 0;
			size_t width = 1;
			if( first < 0x80 ) codepoint = first;
			else if( ( first & 0xe0 ) == 0xc0 && i + 1 < value.size() )
			{
				codepoint = ( first & 0x1f ) << 6 | ( (unsigned char)value[i + 1] & 0x3f );
				width = 2;
			}
			else if( ( first & 0xf0 ) == 0xe0 && i + 2 < value.size() )
			{
				codepoint = ( first & 0x0f ) << 12 |
					( ( (unsigned char)value[i + 1] & 0x3f ) << 6 ) |
					( (unsigned char)value[i + 2] & 0x3f );
				width = 3;
			}
			else if( ( first & 0xf8 ) == 0xf0 && i + 3 < value.size() )
			{
				codepoint = ( first & 0x07 ) << 18 |
					( ( (unsigned char)value[i + 1] & 0x3f ) << 12 ) |
					( ( (unsigned char)value[i + 2] & 0x3f ) << 6 ) |
					( (unsigned char)value[i + 3] & 0x3f );
				width = 4;
			}
			else
			{
				++i;
				continue;
			}

			if( ( codepoint >= 0x0590 && codepoint <= 0x08ff ) ||
				( codepoint >= 0xfb1d && codepoint <= 0xfdff ) ||
				( codepoint >= 0xfe70 && codepoint <= 0xfeff ) ||
				( codepoint >= 0x1ee00 && codepoint <= 0x1eeff ) )
				return true;
			i += width;
		}
		return false;
	}

	inline string addRtlMarks( const string& file, Format format )
	{
		const string mark = "\xE2\x80\x8F";
		string result;
		result.reserve( file.size() + 64 );
		bool inCue = false;
		bool firstVttLine = true;
		bool vttMetadata = false;

		for( size_t at = 0; at < file.size(); )
		{
			const size_t newline = file.find( '\n', at );
			const size_t lineEnd = newline == string::npos ? file.size() : newline;
			const size_t newlineSize = newline == string::npos ? 0 : 1;
			string line = file.substr( at, lineEnd - at );
			at = lineEnd + newlineSize;
			const bool hadCr = !line.empty() && line.back() == '\r';
			if( hadCr ) line.pop_back();

			bool payloadLine = false;
			size_t contentStart = 0;

			if( format == Format::Text )
			{
				payloadLine = true;
				if( line.compare( 0, 3, "\xef\xbb\xbf" ) == 0 )
					contentStart = 3;

				const size_t open = line.find( '[', contentStart );
				const size_t close = open == string::npos ? string::npos : line.find( ']', open + 1 );
				if( close != string::npos )
				{
					uint64_t begin = 0, end = 0;
					if( parseTimeRange( line.substr( open + 1, close - open - 1 ), begin, end ) )
					{
						contentStart = close + 1;
						while( contentStart < line.size() && ( line[contentStart] == ' ' || line[contentStart] == '\t' ) )
							++contentStart;
					}
				}
			}
			else
			{
				const bool blank = line.find_first_not_of( " \t" ) == string::npos;
				if( blank )
				{
					inCue = false;
					firstVttLine = true;
					vttMetadata = false;
				}
				else
				{
					if( format == Format::Vtt && firstVttLine )
					{
						vttMetadata = line.find( "WEBVTT" ) == 0 || line.find( "NOTE" ) == 0 ||
							line == "STYLE" || line == "REGION";
					}
					firstVttLine = false;

					if( !vttMetadata && line.find( "-->" ) != string::npos )
						inCue = true;
					else if( !vttMetadata && inCue )
						payloadLine = true;
				}
			}

			if( payloadLine )
			{
				const string text = stripRtlMarks( stripBidiIsolates( line.substr( contentStart ), format ) );
				line.resize( contentStart );
				// RLM hints auto direction; RLE ... PDF sets an odd embedding level
				// even in LTR hosts. Never override the direction of Latin runs.
				if( containsRtlScript( text ) )
					line += mark + "\xE2\x80\xAB" + text + "\xE2\x80\xAC" + mark;
				else
					line += text;
			}

			result += line;
			if( hadCr ) result += '\r';
			if( newlineSize ) result += '\n';
		}
		return result;
	}


	inline std::vector<string> matchingWords( const string& source )
	{
		string normalized = source;
		normalizeLine( normalized );
		normalized = compactSpaces( normalized );
		std::vector<string> result;
		for( size_t at = 0; at < normalized.size(); )
		{
			const size_t end = normalized.find( ' ', at );
			string word = normalized.substr( at, end == string::npos ? string::npos : end - at );
			for( char& c : word ) if( c >= 'A' && c <= 'Z' ) c = char( c + ( 'a' - 'A' ) );
			if( !word.empty() ) result.push_back( std::move( word ) );
			if( end == string::npos ) break;
			at = end + 1;
		}
		return result;
	}

	// The second decode must contain the exact dictionary target, a unique
	// alignment, and at least two unchanged neighboring words. This is evidence
	// for a human reviewer, never permission to replace text automatically.
	inline bool audioSupportsCandidate( const string& before, const string& after,
		const string& target, const string& heard )
	{
		const auto left = matchingWords( before );
		const auto right = matchingWords( after );
		const auto wanted = matchingWords( target );
		const auto output = matchingWords( heard );
		if( wanted.empty() || output.size() < wanted.size() ) return false;

		// A repeated target in the second decode is ambiguous even if one copy
		// happens to sit beside matching context words.
		size_t occurrence = string::npos;
		for( size_t at = 0; at + wanted.size() <= output.size(); ++at )
		{
			bool same = true;
			for( size_t j = 0; j < wanted.size(); ++j )
				if( output[ at + j ] != wanted[j] ) { same = false; break; }
			if( !same ) continue;
			if( occurrence != string::npos ) return false;
			occurrence = at;
		}
		if( occurrence == string::npos ) return false;

		const size_t afterAt = occurrence + wanted.size();
		const size_t leftAvailable = std::min<size_t>( 2, std::min( left.size(), occurrence ) );
		const size_t rightAvailable = std::min<size_t>( 2, std::min( right.size(), output.size() - afterAt ) );
		auto leftMatches = [&]() -> bool
		{
			if( leftAvailable < 2 ) return false;
			return left[ left.size() - 1 ] == output[ occurrence - 1 ] &&
				left[ left.size() - 2 ] == output[ occurrence - 2 ];
		};
		auto rightMatches = [&]() -> bool
		{
			if( rightAvailable < 2 ) return false;
			return right[0] == output[ afterAt ] && right[1] == output[ afterAt + 1 ];
		};

		if( leftAvailable >= 2 || rightAvailable >= 2 )
			return leftMatches() || rightMatches();

		// When neither side alone has two words, require every available
		// neighboring word on both sides to agree, with two matches total.
		size_t anchors = 0;
		for( size_t distance = 1; distance <= leftAvailable; ++distance )
		{
			if( left[ left.size() - distance ] != output[ occurrence - distance ] ) return false;
			++anchors;
		}
		for( size_t distance = 0; distance < rightAvailable; ++distance )
		{
			if( right[ distance ] != output[ afterAt + distance ] ) return false;
			++anchors;
		}
		return anchors >= 2;
	}
}
