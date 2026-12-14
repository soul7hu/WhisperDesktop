#pragma once
#include "TranscribeStructs.h"
#include "../../ComLightLib/comLightCommon.h"

namespace Whisper
{
	struct iTranscribeResult : public ComLight::IUnknown
	{
		DEFINE_INTERFACE_ID( "{6cbf82e9-36bc-45a1-9e03-8ac7210a52e4}" );

		virtual HRESULT COMLIGHTCALL getSize( sTranscribeLength& rdi ) const = 0;
		virtual const sSegment* COMLIGHTCALL getSegments() const = 0;
		virtual const sToken* COMLIGHTCALL getTokens() const = 0;
	};
}