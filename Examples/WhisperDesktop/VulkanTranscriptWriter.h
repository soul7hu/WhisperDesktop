#pragma once
// WTL-free serializer adapter for the transaction-owned Vulkan staging file.
#include <Windows.h>
#include <atlfile.h>
#include <cstddef>
#include <new>
#include "TranscriptSerializer.h"
#include "VulkanOutputCoordinator.h"

namespace WhisperDesktop { namespace VulkanTranscriptWriter
{
	inline HRESULT write( const TranscriptModel::Cue* cues, std::size_t length,
		CAtlFile& file, VulkanOutputCoordinator::OutputFormat format ) noexcept
	{
		if( length != 0 && cues == nullptr ) return E_POINTER;
		TranscriptSerializer::Format serializerFormat;
		switch( format )
		{
		case VulkanOutputCoordinator::OutputFormat::Text:
			serializerFormat = TranscriptSerializer::Format::Text; break;
		case VulkanOutputCoordinator::OutputFormat::TextTimestamps:
			serializerFormat = TranscriptSerializer::Format::TextTimestamps; break;
		case VulkanOutputCoordinator::OutputFormat::SubRip:
			serializerFormat = TranscriptSerializer::Format::SubRip; break;
		case VulkanOutputCoordinator::OutputFormat::WebVtt:
			serializerFormat = TranscriptSerializer::Format::WebVtt; break;
		default:
			return E_INVALIDARG;
		}

		HRESULT writeResult = S_OK;
		bool complete = false;
		try
		{
			complete = TranscriptSerializer::writeModel(
				cues, length, serializerFormat,
				[&]( std::string_view bytes ) -> bool
				{
					if( bytes.empty() ) return true;
					if( bytes.size() > MAXDWORD )
					{
						writeResult = HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
						return false;
					}
					writeResult = file.Write( bytes.data(), static_cast<DWORD>( bytes.size() ) );
					return SUCCEEDED( writeResult );
				} );
		}
		catch( const std::bad_alloc& ) { return E_OUTOFMEMORY; }
		catch( ... ) { return E_FAIL; }
		if( !complete )
			return FAILED( writeResult ) ? writeResult : E_INVALIDARG;
		return S_OK;
	}
} }
