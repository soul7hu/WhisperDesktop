#pragma once
#include <cstdint>

namespace WhisperDesktop { namespace BuiltinDirectComputeEvidence
{
	// Values match Whisper::eModelImplementation in Whisper/API/sModelSetup.h.
	constexpr std::uint32_t gpuImplementation = 1;
	constexpr std::uint32_t hybridImplementation = 2;

	// A successfully loaded GPU/Hybrid model has already initialized the engine's
	// D3D11 device, required compute shaders, lookup tables and constant buffer.
	constexpr bool confirmsInitializedDevice(
		bool modelLoaded, std::uint32_t implementation ) noexcept
	{
		return modelLoaded &&
			( implementation == gpuImplementation ||
			  implementation == hybridImplementation );
	}
} }
