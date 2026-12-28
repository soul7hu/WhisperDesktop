#pragma once
#include "VulkanEngineProcess.h"
#include "VulkanProcessOutput.h"
#include "VulkanChunkResult.h"

namespace WhisperDesktop { namespace ClassicVulkanEngine
{
	// Owns the classic whisper.cpp one-shot command, progress/device parsing,
	// single retry to prefer a discrete GPU, and SRT result validation.
	// Audio preparation, model lifetime, verification and output publication stay
	// with the host; long recordings continue through VulkanChunkRunner.
	inline VulkanEngineProcess::Result run(
		VulkanEngineProcess::Request request,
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

		bool reportedRunning = false;
		VulkanProcessOutput::ProcessOutput processOutput;
		for( int attempt = 0; attempt < 2; ++attempt )
		{
			processOutput.resetAttempt();
			result.exitCode = 0;
			try
			{
				const std::wstring command = VulkanCli::buildCommandLine( request.options );
				result.processCode = services.runProcess(
					command, request.workingDirectory, request.options.dllSearchPath,
					cancellation, result.exitCode,
					[&]( const std::string& line )
					{
						return processOutput.consumeLine(
							line, false, "input.wav", 0, 1, attempt, request.options.device,
							[&]
							{
								if( !reportedRunning && services.onRunning )
								{
									reportedRunning = true;
									services.onRunning();
								}
							},
							[&]( double fraction )
							{
								if( services.onProgress )
									services.onProgress( fraction );
							} );
					} );
			}
			catch( ... )
			{
				result.processCode = -1;
			}

			result.diagnosticTail = processOutput.tail;
			if( result.processCode == 1 && processOutput.betterDevice >= 0 &&
				!cancellation.requested() )
			{
				request.options.device = processOutput.betterDevice;
				result.selectedDevice = request.options.device;
				continue;
			}
			break;
		}

		if( cancellation.requested() )
		{
			result.cancelled = true;
			return result;
		}
		if( result.processCode != 0 || result.exitCode != 0 )
			return result;
		if( !services.readOutput )
			return result;

		std::string srt;
		try
		{
			result.outputCode = services.readOutput( request.outputPath, srt );
		}
		catch( ... )
		{
			result.outputCode = -1;
		}
		if( result.outputCode >= 0 &&
			!VulkanChunkResult::parseSrtResult( srt, result.cues ) )
		{
			result.outputCode = -1;
			result.cues.clear();
		}
		return result;
	}
} }
