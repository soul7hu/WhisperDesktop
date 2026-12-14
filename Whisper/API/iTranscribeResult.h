#pragma once
#include "TranscribeStructs.h"

namespace Whisper
{
	__interface __declspec( novtable, uuid( "6cbf82e9-36bc-45a1-9e03-8ac7210a52e4" ) ) iTranscribeResult : public IUnknown
	{
		HRESULT __stdcall getSize( sTranscribeLength& rdi ) const;
		const sSegment* __stdcall getSegments() const;
		const sToken* __stdcall getTokens() const;
	};
}