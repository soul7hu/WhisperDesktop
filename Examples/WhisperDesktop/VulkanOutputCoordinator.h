#pragma once

// Shared external-output entry point. Existing Vulkan callers retain their
// source-compatible overload, while both CUDA hosts use the explicit backend
// overload so all engines share one transcript/review/audit publication path.
#include "EngineOutputCoordinator.h"
#include "VulkanExecutionHost.h"

namespace WhisperDesktop { namespace VulkanOutputCoordinator
{
	using OutputFormat = EngineOutputCoordinator::OutputFormat;
	using Disposition = EngineOutputCoordinator::Disposition;
	using Request = EngineOutputCoordinator::Request;
	using Services = EngineOutputCoordinator::Services;
	using Result = EngineOutputCoordinator::Result;
	using ExecutionResult = EngineOutputCoordinator::ExecutionResult;
	using EngineOutputCoordinator::requiresBuiltinOutput;
	using EngineOutputCoordinator::appendNotes;
	using EngineOutputCoordinator::diagnosticText;

	inline HRESULT run( VulkanExecutionResult& execution, const Request& request,
		const Services& services, Result& result )
	{
		return EngineOutputCoordinator::run(
			execution, request, services, result, EngineOutputCoordinator::Backend::Vulkan );
	}

	inline HRESULT run( ExecutionResult& execution, const Request& request,
		const Services& services, Result& result, EngineOutputCoordinator::Backend backend )
	{
		return EngineOutputCoordinator::run( execution, request, services, result, backend );
	}
} }
