#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace WhisperDesktop::EngineManifest
{
	struct Entry { std::string relativePath, sha256; };

	inline bool validHash( const std::string& value )
	{
		if( value.size() != 64 ) return false;
		for( char c : value )
			if( !( ( c >= '0' && c <= '9' ) || ( c >= 'a' && c <= 'f' ) ) )
				return false;
		return true;
	}

	inline bool validRelativePath( const std::string& value )
	{
		if( value.empty() || value.front() == '/' || value.front() == '\\' ||
			value.find(':') != std::string::npos || value.find('\\') != std::string::npos )
			return false;
		std::size_t start = 0;
		while( start < value.size() )
		{
			const std::size_t end = value.find('/', start);
			const std::string part = value.substr(start, end == std::string::npos ? std::string::npos : end - start);
			if( part.empty() || part == "." || part == ".." ) return false;
			for( unsigned char c : part )
				if( !( ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ) ||
					( c >= '0' && c <= '9' ) || c == '.' || c == '_' || c == '-' ) )
					return false;
			if( end == std::string::npos ) break;
			start = end + 1;
		}
		return true;
	}

	inline bool parse( const std::string& text, std::vector<Entry>& result )
	{
		std::vector<Entry> parsed;
		std::size_t position = 0, lineNumber = 0;
		while( position < text.size() )
		{
			const std::size_t end = text.find('\n', position);
			const std::size_t length = end == std::string::npos ? text.size() - position : end - position;
			std::string line = text.substr(position, length);
			if( !line.empty() && line.back() == '\r' ) line.pop_back();
			position = end == std::string::npos ? text.size() : end + 1;
			++lineNumber;
			if( lineNumber == 1 )
			{
				if( line != "WHEM\t1" ) return false;
				continue;
			}
			if( line.empty() ) return false;
			const std::size_t separator = line.find('\t');
			if( separator == std::string::npos || line.find('\t', separator + 1) != std::string::npos )
				return false;
			Entry entry{ line.substr(0, separator), line.substr(separator + 1) };
			if( !validRelativePath(entry.relativePath) || !validHash(entry.sha256) ) return false;
			if( std::find_if(parsed.begin(), parsed.end(), [&](const Entry& prior) {
				return prior.relativePath == entry.relativePath;
			}) != parsed.end() ) return false;
			parsed.push_back(std::move(entry));
			if( parsed.size() > 32 ) return false;
		}
		if( lineNumber == 0 ) return false;
		result = std::move(parsed);
		return true;
	}

	inline const Entry* find( const std::vector<Entry>& entries, const std::string& path )
	{
		const auto it = std::find_if(entries.begin(), entries.end(), [&](const Entry& entry) {
			return entry.relativePath == path;
		});
		return it == entries.end() ? nullptr : &*it;
	}

	enum class Verification { Verified, MissingEntry, HashMismatch, InvalidActualHash };
	inline Verification verify( const std::vector<Entry>& entries, const std::string& path,
		const std::string& actualHash )
	{
		const Entry* entry = find(entries, path);
		if( entry == nullptr ) return Verification::MissingEntry;
		if( !validHash(actualHash) ) return Verification::InvalidActualHash;
		return entry->sha256 == actualHash ? Verification::Verified : Verification::HashMismatch;
	}
}
