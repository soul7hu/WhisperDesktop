#pragma once
#include "VulkanEngineProcess.h"
#include "GgufCli.h"

namespace WhisperDesktop { namespace TranscribeCppVulkanEngine
{
	// Owns transcribe.cpp's one-shot batch-JSONL command/result protocol.
	// It intentionally does not use the chunk runner's allow-empty checkpoint
	// policy: one-shot GGUF output must satisfy the existing strict batch contract.
	inline VulkanEngineProcess::Result run(
		const VulkanEngineProcess::Request& request,
		const CancellationToken& cancellation,
		const VulkanEngineProcess::Services& services )
	{
		using namespace VulkanEngineProcess;
		Result result;
		result.selectedDevice = request.options.device;
		if( cancellation.requested() )
		{
			result.cancelled = true;
			return result;
		}
		if( !services.runProcess )
		{
			result.processCode = -1;
			return result;
		}

		VulkanCli::Batch batch;
		try
		{
			const std::wstring command = VulkanCli::batchCommand( request.options );
			result.processCode = services.runProcess(
				command, request.workingDirectory, request.options.dllSearchPath,
					cancellation, result.exitCode,
				[&]( const std::string& line )
				{
					if( line.empty() || line.front() != '{' )
						return true;
					if( !batch.parse( line ) )
						return false;
					if( services.onRunning )
						services.onRunning();
					if( services.onProgress )
						services.onProgress( batch.received ? 0.99 : 0.15 );
					return true;
				} );
		}
		catch( ... )
		{
			result.processCode = -1;
		}

		if( cancellation.requested() )
		{
			result.cancelled = true;
			return result;
		}
		if( result.processCode == 0 && result.exitCode == 0 && batch.complete() )
		{
			result.outputCode = 0;
			result.cues = std::move( batch.cues );
		}
		return result;
	}
} }
