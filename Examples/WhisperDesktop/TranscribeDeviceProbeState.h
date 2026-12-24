#pragma once
#include <cstdint>

namespace WhisperDesktop { namespace TranscribeDeviceProbeState
{
	// Positive evidence requires normal completion, exit code zero, and a parsed GPU.
	constexpr bool confirmsVulkanDevice(
		bool completedNormally, int exitCode, bool parsedVulkanDevice ) noexcept
	{
		return completedNormally && exitCode == 0 && parsedVulkanDevice;
	}

	constexpr bool isCurrentGeneration(
		std::uint64_t expected, std::uint64_t received ) noexcept
	{
		return expected == received;
	}
} }
