#pragma once
// WTL-free CrispASR child-process lifecycle. Audio preparation, settings resolution,
// command construction and output publication remain owned by the dialog host.
#include "ManagementLayer.h"
#include "CrispAsrCommand.h"
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <vector>

namespace WhisperDesktop { namespace CrispAsrProcess
{
	enum class Stage : std::uint8_t
	{
		ReleasingModel,
		RunningProcess,
		RestoringModel
	};

	enum class Failure : std::uint8_t
	{
		None,
		Cancelled,
		ProcessRunnerUnavailable,
		ModelReleaseFailed,
		ModelRestoreFailed,
		ProcessLaunchFailed,
		ProcessExitedNonZero,
		ProcessRunnerException
	};

	struct Request
	{
		std::wstring commandLine;
		std::wstring workingDirectory;
		std::wstring outputPath;
		bool restoreWhisperModel = false;
	};

	using ProcessLineHandler = std::function<bool( const std::string& )>;
	using ProcessRunner = std::function<std::int32_t(
		const std::wstring& commandLine,
		const std::wstring& workingDirectory,
		const CancellationToken& cancellation,
		std::uint32_t& exitCode,
		const ProcessLineHandler& onLine )>;

	struct Services
	{
		std::function<std::int32_t()> releaseWhisperModel;
		std::function<std::int32_t()> restoreWhisperModel;
		ProcessRunner runProcess;
		std::function<void( Stage )> onStage;
		std::function<void( double )> onProgress;
	};

	struct Result
	{
		EngineKind engine = EngineKind::CrispAsr;
		EngineRunStatus status = EngineRunStatus::Failed;
		Failure failure = Failure::ProcessRunnerUnavailable;
		std::int32_t nativeCode = 0;
		std::uint32_t exitCode = 0;
		std::string diagnostic;
		std::wstring outputPath;
		std::vector<std::string> outputTail;
	};

	inline void notifyStage( const Services& services, Stage stage ) noexcept
	{
		if( !services.onStage )
			return;
		try { services.onStage( stage ); }
		catch( ... ) { }
	}

	inline void notifyProgress( const Services& services, double fraction ) noexcept
	{
		if( !services.onProgress )
			return;
		try { services.onProgress( fraction ); }
		catch( ... ) { }
	}

	// This component owns the child-process/model-lifetime boundary. The runner is
	// injected so the exact lifecycle can be tested without launching a real engine.
	// The Windows host supplies ExternalProcess::runHiddenProcess.
	inline Result run(
		const Request& request,
		const CancellationToken& cancellation,
		const Services& services )
	{
		Result result;
		if( cancellation.requested() )
		{
			result.status = EngineRunStatus::Cancelled;
			result.failure = Failure::Cancelled;
			return result;
		}
		if( !services.runProcess )
		{
			result.failure = Failure::ProcessRunnerUnavailable;
			result.nativeCode = -1;
			return result;
		}

		bool modelReleased = false;
		bool restoreAttempted = false;
		std::int32_t restoreCode = 0;
		auto restoreModel = [&]() -> std::int32_t
		{
			if( !modelReleased || restoreAttempted )
				return restoreCode;
			restoreAttempted = true;
			notifyStage( services, Stage::RestoringModel );
			try
			{
				restoreCode = services.restoreWhisperModel
					? services.restoreWhisperModel() : -1;
			}
			catch( ... )
			{
				restoreCode = -1;
			}
			return restoreCode;
		};
		auto restoreOnExit = makeScopeExit( [&] { (void)restoreModel(); } );

		if( request.restoreWhisperModel )
		{
			notifyStage( services, Stage::ReleasingModel );
			std::int32_t releaseCode = -1;
			try
			{
				if( services.releaseWhisperModel )
					releaseCode = services.releaseWhisperModel();
			}
			catch( ... )
			{
				releaseCode = -1;
			}
			if( releaseCode < 0 )
			{
				result.failure = Failure::ModelReleaseFailed;
				result.nativeCode = releaseCode;
				return result;
			}
			modelReleased = true;
		}

		if( cancellation.requested() )
		{
			result.status = EngineRunStatus::Cancelled;
			result.failure = Failure::Cancelled;
			result.nativeCode = 1;
			const std::int32_t reloadCode = restoreModel();
			restoreOnExit.dismiss();
			if( reloadCode < 0 )
			{
				result.status = EngineRunStatus::Failed;
				result.failure = Failure::ModelRestoreFailed;
				result.nativeCode = reloadCode;
			}
			return result;
		}

		notifyStage( services, Stage::RunningProcess );
		notifyProgress( services, 0.16 );
		std::deque<std::string> tail;
		std::uint32_t exitCode = 0;
		std::int32_t runnerCode = 0;
		bool runnerThrew = false;
		try
		{
			const ProcessLineHandler onLine = [&]( const std::string& line )
			{
				if( !line.empty() )
				{
					if( tail.size() == 14 )
						tail.pop_front();
					tail.push_back( line );
				}
				return true;
			};
			runnerCode = services.runProcess(
				request.commandLine, request.workingDirectory,
				cancellation, exitCode, onLine );
		}
		catch( ... )
		{
			runnerThrew = true;
			runnerCode = -1;
		}

		const std::int32_t reloadCode = restoreModel();
		restoreOnExit.dismiss();
		result.exitCode = exitCode;
		result.outputTail.assign( tail.begin(), tail.end() );
		if( reloadCode < 0 )
		{
			result.failure = Failure::ModelRestoreFailed;
			result.nativeCode = reloadCode;
			return result;
		}
		if( runnerThrew )
		{
			result.failure = Failure::ProcessRunnerException;
			result.nativeCode = runnerCode;
			result.diagnostic = "CrispASR process runner threw an exception";
			return result;
		}

		const bool stopped = runnerCode == 1 || cancellation.requested();
		const bool launchFailed = runnerCode < 0;
		const CrispAsrCommand::ProcessResult processResult = CrispAsrCommand::classifyProcessResult(
			stopped, launchFailed, exitCode, tail );
		switch( processResult.kind )
		{
		case CrispAsrCommand::ProcessResultKind::Stopped:
			result.status = EngineRunStatus::Cancelled;
			result.failure = Failure::Cancelled;
			result.nativeCode = runnerCode;
			return result;
		case CrispAsrCommand::ProcessResultKind::LaunchFailed:
			result.failure = Failure::ProcessLaunchFailed;
			result.nativeCode = runnerCode;
			return result;
		case CrispAsrCommand::ProcessResultKind::NonZeroExitCode:
			result.failure = Failure::ProcessExitedNonZero;
			result.nativeCode = static_cast<std::int32_t>( exitCode );
			result.diagnostic = processResult.diagnostic;
			return result;
		case CrispAsrCommand::ProcessResultKind::Completed:
			result.status = EngineRunStatus::Completed;
			result.failure = Failure::None;
			result.nativeCode = runnerCode;
			result.outputPath = request.outputPath;
			notifyProgress( services, 0.99 );
			return result;
		}
		result.failure = Failure::ProcessRunnerException;
		result.nativeCode = -1;
		return result;
	}
} }
