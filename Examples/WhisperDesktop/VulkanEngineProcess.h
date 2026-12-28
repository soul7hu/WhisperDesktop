#pragma once
// Shared, WTL-free contract for the one-shot Vulkan engine process adapters.
// Long-recording chunk/resume orchestration remains in VulkanChunkRunner.
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <vector>
#include "ManagementLayer.h"
#include "VulkanCli.h"

namespace WhisperDesktop { namespace VulkanEngineProcess
{
	using LineHandler = std::function<bool( const std::string& )>;
	using ProcessRunner = std::function<std::int32_t(
		const std::wstring& commandLine,
		const std::wstring& workingDirectory,
		const std::wstring& dllSearchPath,
		const CancellationToken& cancellation,
		std::uint32_t& exitCode,
		const LineHandler& onLine )>;
	using OutputReader = std::function<std::int32_t(
		const std::wstring& path, std::string& contents )>;

	struct Request
	{
		VulkanCli::Options options;
		std::wstring workingDirectory;
		std::wstring outputPath;
	};

	struct Services
	{
		ProcessRunner runProcess;
		OutputReader readOutput;
		std::function<void()> onRunning;
		std::function<void( double )> onProgress;
	};

	// processCode preserves the Windows runner contract: 0 = normal process
	// completion, 1 = callback/Stop termination, negative = launch/runner error.
	// outputCode is zero only after the engine-specific result has been validated.
	struct Result
	{
		std::int32_t processCode = 0;
		std::uint32_t exitCode = 0;
		std::int32_t outputCode = -1;
		int selectedDevice = -1;
		bool cancelled = false;
		std::deque<std::string> diagnosticTail;
		std::vector<VulkanCli::Cue> cues;
	};
} }
