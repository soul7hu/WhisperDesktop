#pragma once
#include "../../Whisper/API/sModelSetup.h"

namespace WhisperDesktop { namespace BuiltinDirectComputeEvidence
{
	// A successfully loaded GPU/Hybrid model has already initialized the engine's
	// D3D11 device, required compute shaders, lookup tables and constant buffer.
	constexpr bool confirmsInitializedDevice(
		bool modelLoaded, Whisper::eModelImplementation implementation ) noexcept
	{
		return modelLoaded &&
			( implementation == Whisper::eModelImplementation::GPU ||
			  implementation == Whisper::eModelImplementation::Hybrid );
	}
} }
