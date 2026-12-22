#pragma once

#include "../../Whisper/API/iContext.h"

namespace WhisperDesktop { namespace BuiltinWhisperParams
{
	struct Configuration
	{
		uint32_t language;
		bool translate;
		bool tokenTimestamps;
		Whisper::pfnNewSegment newSegmentCallback;
		void* newSegmentCallbackUserData;
		Whisper::pfnEncoderBegin encoderBeginCallback;
		void* encoderBeginCallbackUserData;
	};

	// Apply the dialog's current decode options after iContext::fullDefaultParams.
	// Keep the exact existing flag behavior so context recreation follows the same path.
	inline void apply( Whisper::sFullParams& params, const Configuration& configuration ) noexcept
	{
		params.language = configuration.language;
		params.setFlag( Whisper::eFullParamsFlags::Translate, configuration.translate );
		params.resetFlag( Whisper::eFullParamsFlags::PrintRealtime );
		if( configuration.tokenTimestamps )
			params.setFlag( Whisper::eFullParamsFlags::TokenTimestamps );

		params.new_segment_callback = configuration.newSegmentCallback;
		params.new_segment_callback_user_data = configuration.newSegmentCallbackUserData;
		params.encoder_begin_callback = configuration.encoderBeginCallback;
		params.encoder_begin_callback_user_data = configuration.encoderBeginCallbackUserData;
	}
} }
