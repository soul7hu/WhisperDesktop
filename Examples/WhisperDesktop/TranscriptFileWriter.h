#pragma once
// WTL-free file adapter shared by built-in Whisper and Vulkan output publication.
#include <Windows.h>
#include <atlfile.h>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string>
#include <string_view>
#include "TranscriptSerializer.h"

namespace WhisperDesktop { namespace TranscriptFileWriter
{
	template<class Produce>
	inline HRESULT writeBlocks( CAtlFile& file, Produce&& produce ) noexcept
	{
		HRESULT writeResult = S_OK;
		try
		{
			auto sink = [&]( std::string_view bytes ) -> bool
			{
				if( bytes.empty() ) return true;
				if( bytes.size() > MAXDWORD )
				{
					writeResult = HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
					return false;
				}
				writeResult = file.Write( bytes.data(), static_cast<DWORD>( bytes.size() ) );
				return SUCCEEDED( writeResult );
			};
			const bool complete = produce( sink );
			if( !complete )
				return FAILED( writeResult ) ? writeResult : E_INVALIDARG;
			return S_OK;
		}
		catch( const std::bad_alloc& ) { return E_OUTOFMEMORY; }
		catch( ... ) { return E_FAIL; }
	}

	inline HRESULT writeModelCues( const TranscriptModel::Cue* cues, std::size_t count,
		CAtlFile& file, TranscriptSerializer::Format format ) noexcept
	{
		if( count != 0 && cues == nullptr ) return E_POINTER;
		return writeBlocks( file, [&]( auto&& sink )
		{
			return TranscriptSerializer::writeModel( cues, count, format, sink );
		} );
	}

	inline HRESULT writeSegments( const Whisper::sSegment* segments, std::size_t count,
		CAtlFile& file, TranscriptSerializer::Format format ) noexcept
	{
		if( count != 0 && segments == nullptr ) return E_POINTER;
		return writeBlocks( file, [&]( auto&& sink )
		{
			return TranscriptSerializer::writeSegments( segments, count, format, sink );
		} );
	}

	inline HRESULT writeWordSegments( const Whisper::sSegment* segments, std::size_t count,
		const Whisper::sToken* tokens, CAtlFile& file ) noexcept
	{
		if( count != 0 && ( segments == nullptr || tokens == nullptr ) )
			return E_POINTER;
		return writeBlocks( file, [&]( auto&& sink )
		{
			static constexpr char bom[] = { char( 0xEF ), char( 0xBB ), char( 0xBF ) };
			if( !sink( std::string_view( bom, sizeof( bom ) ) ) )
				return false;
			std::uint32_t cue = 0;
			std::string line;
			return TranscriptSerializer::forEachWordCue( segments, count, tokens,
				[&]( const TranscriptSerializer::WordCueView& word ) -> bool
				{
					line.clear();
					TranscriptSerializer::detail::appendUnsigned( line, ++cue );
					line += "\r\n";
					TranscriptSerializer::detail::appendTimestamp( line, word.begin, ',' );
					line += " --> ";
					TranscriptSerializer::detail::appendTimestamp( line, word.end, ',' );
					line += "\r\n";
					if( !word.text.empty() )
						line.append( word.text.data(), word.text.size() );
					line += "\r\n\r\n";
					return sink( std::string_view( line ) );
				} );
		} );
	}
} }
