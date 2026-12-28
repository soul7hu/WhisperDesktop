#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "VulkanChunkRunner.h"
#include "VulkanAudioInputHost.h"
#include "VulkanEngineProcess.h"
#include "WhisperCppVulkanEngine.h"
#include "TranscribeCppVulkanEngine.h"
#include "WavChunk.h"

namespace WhisperDesktop
{
	struct VulkanExecutionRequest
	{
		bool gguf = false;
		bool classicCuda = false;
		std::string backendFingerprint;
		bool vadEnabled = false;
		std::wstring wavPath, sourcePath, modelPath, finalOutputPath, vadModelPath;
		std::wstring executablePath, workingDirectory, outputPath;
		VulkanCli::Options options;
		std::vector<VadPlan::Chunk> vadPlan;
		int outputFormat = 0;
		std::uint64_t jobId = 0;
		std::uint64_t maximumChunkTicks = Chunking::defaultChunkTicks;
		std::uint64_t overlapTicks = Chunking::defaultOverlapTicks;
	};

	struct VulkanExecutionServices
	{
		std::function<std::int32_t()> releaseWhisperModel;
		std::function<std::int32_t()> restoreWhisperModel;
		VulkanEngineProcess::ProcessRunner runProcess;
		VulkanEngineProcess::OutputReader readOutput;
		std::function<void()> onLoading, onRunning, onRestoring;
		std::function<void( double )> onProgress;
	};

	struct VulkanExecutionResult
	{
		std::int32_t modelReleaseCode = 0;
		std::int32_t processCode = 0;
		std::int32_t outputCode = -1;
		std::int32_t chunkCode = 0;
		std::int32_t restoreCode = 0;
		std::uint32_t exitCode = 0;
		bool chunkedInput = false, chunkStopped = false, stopped = false;
		std::deque<std::string> diagnosticTail;
		std::vector<VulkanCli::Cue> cues;
		std::wstring notes, skipReason;
	};

	// Job-scoped WTL-free owner for Vulkan process/chunk execution and the
	// resumable workspace that must survive until the job runner releases it.
	class VulkanExecutionHost final
	{
		HANDLE workspaceLease_ = INVALID_HANDLE_VALUE;
		std::wstring workspaceDirectory_;
		VulkanAudioInput::Workspace audioInputWorkspace_;

		struct RestoreOnce
		{
			std::function<std::int32_t()> callback;
			bool required = false;
			void run() noexcept
			{
				if( !required ) return;
				required = false;
				try { if( callback ) (void)callback(); }
				catch( ... ) { }
			}
			~RestoreOnce() { run(); }
		};

	public:
		VulkanExecutionHost() = default;
		VulkanExecutionHost( const VulkanExecutionHost& ) = delete;
		VulkanExecutionHost& operator=( const VulkanExecutionHost& ) = delete;
		~VulkanExecutionHost() { releaseResources( false ); }

		bool hasWorkspaceLease() const noexcept { return workspaceLease_ != INVALID_HANDLE_VALUE; }
		const std::wstring& workspaceDirectory() const noexcept { return workspaceDirectory_; }
		HRESULT createAudioInputWorkspace() noexcept { return audioInputWorkspace_.create(); }
		const std::wstring& audioInputWorkspacePath() const noexcept { return audioInputWorkspace_.path(); }
		std::wstring audioInputWorkspaceFile( const wchar_t* name ) const { return audioInputWorkspace_.file( name ); }

		// Stop/failure releases the exclusive lease but retains checkpoints.
		// Cleanup is allowed only after the output transaction publishes.
		void releaseResources( bool transcriptPublished ) noexcept
		{
			if( workspaceLease_ != INVALID_HANDLE_VALUE )
			{
				JobWorkspace::releaseLease( workspaceLease_ );
				workspaceLease_ = INVALID_HANDLE_VALUE;
			}
			if( transcriptPublished && !workspaceDirectory_.empty() )
				JobWorkspace::cleanupCompletedWorkspace( workspaceDirectory_ );
			workspaceDirectory_.clear();
			audioInputWorkspace_.cleanup();
		}

		VulkanExecutionResult execute( const VulkanExecutionRequest& request,
			const CancellationToken& cancellation, const VulkanExecutionServices& services ) noexcept
		{
			VulkanExecutionResult result;
			if( cancellation.requested() ) { result.stopped = true; return result; }
			if( !services.releaseWhisperModel || !services.restoreWhisperModel )
			{
				result.modelReleaseCode = static_cast<std::int32_t>( E_NOTIMPL );
				return result;
			}
			try { if( services.onLoading ) services.onLoading(); }
			catch( ... ) { result.modelReleaseCode = static_cast<std::int32_t>( E_FAIL ); return result; }

			RestoreOnce restore;
			restore.callback = [&]() -> std::int32_t
			{
				try { if( services.onRestoring ) services.onRestoring(); } catch( ... ) { }
				try { result.restoreCode = services.restoreWhisperModel(); }
				catch( ... ) { result.restoreCode = static_cast<std::int32_t>( E_FAIL ); }
				return result.restoreCode;
			};
			restore.required = true;

			try
			{
				result.modelReleaseCode = services.releaseWhisperModel();
				if( result.modelReleaseCode < 0 )
					result.processCode = result.modelReleaseCode;
				else
				{
					std::uint64_t preparedFrames = 0, preparedDurationTicks = 0;
					result.chunkedInput =
						SUCCEEDED( WavChunk::inspect( request.wavPath, preparedFrames, preparedDurationTicks ) ) &&
						preparedDurationTicks > request.maximumChunkTicks;

					if( result.chunkedInput )
					{
						VulkanChunkRunner::Request chunkRequest;
						chunkRequest.gguf = request.gguf;
						chunkRequest.classicCuda = request.classicCuda;
						chunkRequest.backendFingerprint = request.backendFingerprint;
						chunkRequest.wavPath = request.wavPath;
						chunkRequest.sourcePath = request.sourcePath;
						chunkRequest.modelPath = request.modelPath;
						chunkRequest.finalOutputPath = request.finalOutputPath;
						chunkRequest.vadModelPath = request.vadModelPath;
						chunkRequest.executablePath = request.executablePath;
						chunkRequest.workingDirectory = request.workingDirectory;
						chunkRequest.baseOptions = request.options;
						chunkRequest.vadPlan = request.vadPlan;
						chunkRequest.vadEnabled = request.vadEnabled;
						chunkRequest.outputFormat = request.outputFormat;
						chunkRequest.jobId = request.jobId;
						chunkRequest.maximumChunkTicks = request.maximumChunkTicks;
						chunkRequest.overlapTicks = request.overlapTicks;

						auto runChunkProcess = [&]( const std::wstring& command, const std::wstring& directory,
							const VulkanCli::Options& chunkOptions, bool, const std::atomic<bool>&, DWORD& childExitCode,
							const VulkanEngineProcess::LineHandler& onLine ) -> HRESULT
						{
							if( !services.runProcess ) return E_POINTER;
							std::uint32_t childCode = 0;
							// Use the original job token: the chunk runner's atomic reference
							// is the same flag, but it is intentionally exposed as const.
							const std::int32_t code = services.runProcess(
								command, directory, chunkOptions.dllSearchPath, cancellation, childCode, onLine );
							childExitCode = static_cast<DWORD>( childCode );
							return static_cast<HRESULT>( code );
						};
						const std::atomic<bool>* cancelFlag = cancellation.nativeFlag();
						if( cancelFlag == nullptr )
							result.chunkCode = static_cast<std::int32_t>( E_POINTER );
						else
							result.chunkCode = static_cast<std::int32_t>( VulkanChunkRunner::run(
								chunkRequest, *cancelFlag, workspaceLease_, workspaceDirectory_,
								result.cues, result.notes, result.skipReason, result.chunkStopped,
								runChunkProcess,
								[&]( WPARAM ) { if( services.onRunning ) services.onRunning(); },
								[&]( double value ) { if( services.onProgress ) services.onProgress( value ); } ) );
						result.stopped = result.chunkStopped;
						if( result.chunkCode == S_OK && !result.chunkStopped )
						{
							result.processCode = S_OK;
							result.outputCode = S_OK;
							result.exitCode = 0;
						}
					}
					else
					{
						VulkanEngineProcess::Services processServices;
						processServices.runProcess = services.runProcess;
						processServices.readOutput = services.readOutput;
						processServices.onRunning = services.onRunning;
						processServices.onProgress = services.onProgress;
						VulkanEngineProcess::Request processRequest;
						processRequest.options = request.options;
						processRequest.workingDirectory = request.workingDirectory;
						processRequest.outputPath = request.outputPath;
						VulkanEngineProcess::Result processResult;
						if( request.gguf )
							processResult = TranscribeCppVulkanEngine::run( processRequest, cancellation, processServices );
						else
							processResult = ClassicVulkanEngine::run( std::move( processRequest ), cancellation, processServices );
						result.processCode = processResult.processCode;
						result.exitCode = processResult.exitCode;
						result.outputCode = processResult.outputCode;
						result.diagnosticTail = std::move( processResult.diagnosticTail );
						result.cues = std::move( processResult.cues );
						result.stopped = processResult.cancelled;
					}
				}
			}
			catch( ... )
			{
				if( result.chunkedInput ) result.chunkCode = static_cast<std::int32_t>( E_FAIL );
				else result.processCode = static_cast<std::int32_t>( E_FAIL );
			}

			restore.run();
			return result;
		}
	};
}
