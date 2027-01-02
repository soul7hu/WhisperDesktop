#pragma once

// Dedicated WTL-free classic whisper.cpp CUDA job host. This path shares audio
// preparation, review/audit and transcript publication with Vulkan, but never
// constructs Vulkan commands, parses Vulkan device logs or accepts CPU fallback.
#include <Windows.h>
#include <atlbase.h>
#include <atlfile.h>
#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "../../Whisper/API/iContext.h"
#include "CudaCli.h"
#include "CudaEngineProcess.h"
#include "CudaChunkRunner.h"
#include "CudaRuntimeResolver.h"
#include "CudaDeviceProbe.h"
#include "VulkanOutputCoordinator.h"
#include "EngineAudioInputHost.h"
#include "EngineAudioPreparation.h"
#include "WindowsEngineBinaryLocator.h"
#include "WindowsShortPath.h"

namespace WhisperDesktop::CudaExecutionHost
{
	enum class Outcome : std::uint8_t { Succeeded, Unsupported, Cancelled, Failed };

	class Session final
	{
		CudaChunkRunner::Session chunks_;
	public:
		Session() = default;
		Session( const Session& ) = delete;
		Session& operator=( const Session& ) = delete;
		void releaseResources( bool transcriptPublished ) noexcept
		{
			chunks_.releaseResources( transcriptPublished );
		}
		CudaChunkRunner::Session& chunkSession() noexcept { return chunks_; }
	};

	struct Request
	{
		std::wstring applicationDirectory;
		std::wstring modelPath, sourcePath, finalOutputPath, vadModelPath;
		std::wstring cudaRuntimeRoot, cudaEngineRoot;
		std::int64_t durationTicks = 0;
		const float* originalPcm = nullptr;
		std::size_t originalSampleCount = 0;
		Whisper::iAudioReader* audioReader = nullptr;
		bool vadEnabled = false, verifyAudio = true, translate = false;
		std::uint32_t language = 0;
		EngineOutputCoordinator::OutputFormat format = EngineOutputCoordinator::OutputFormat::None;
		int outputFormatValue = 0;
		std::uint32_t threads = 0, device = 0xFFFFFFFFu;
		std::uint64_t jobId = 0;
	};

	using ExecutionResult = EngineOutputCoordinator::ExecutionResult;

	struct Services
	{
		EngineAudioPreparation::Services audioPreparation;
		std::function<std::int32_t()> releaseWhisperModel;
		std::function<std::int32_t()> restoreWhisperModel;
		CudaEngineProcess::Services process;
		EngineOutputCoordinator::Services output;
		std::function<void()> onLoading, onRestoring;
	};

	struct Result
	{
		Outcome outcome = Outcome::Failed;
		HRESULT code = E_FAIL;
		std::wstring skipReason, notes, errorMessage;
		std::size_t outputUnits = 0;
		std::int64_t mediaDuration = 0;
		bool usedCuda = false;
		std::string backendFingerprint;
	};

	inline void appendNote( std::wstring& target, const std::wstring& value )
	{
		if( value.empty() ) return;
		if( !target.empty() ) target += L"\n";
		target += value;
	}

	inline HRESULT fail( Result& result, HRESULT hr, const std::wstring& message )
	{
		result.outcome = Outcome::Failed;
		result.code = FAILED( hr ) ? hr : E_FAIL;
		result.errorMessage = message;
		return result.code;
	}

	inline HRESULT completeWrittenOutput( Session& session, Result& result, HRESULT outputHr )
	{
		if( FAILED( outputHr ) )
			return fail( result, outputHr, L"The CUDA transcript could not be written." );
		session.releaseResources( true );
		result.outcome = Outcome::Succeeded;
		result.code = outputHr;
		return outputHr;
	}

	inline HRESULT unsupported( Result& result, const std::wstring& reason )
	{
		result.outcome = Outcome::Unsupported;
		result.code = S_FALSE;
		result.skipReason = reason;
		return S_FALSE;
	}

	inline HRESULT cancelled( Result& result, bool usedCuda )
	{
		result.outcome = Outcome::Cancelled;
		result.code = S_OK;
		result.usedCuda = usedCuda;
		return S_OK;
	}

	inline HRESULT applicationDirectory( std::wstring& directory )
	{
		std::vector<wchar_t> path( 32768, L'\0' );
		const DWORD length = GetModuleFileNameW( nullptr, path.data(), static_cast<DWORD>( path.size() ) );
		if( length == 0 ) return HRESULT_FROM_WIN32( GetLastError() );
		if( length >= path.size() ) return HRESULT_FROM_WIN32( ERROR_INSUFFICIENT_BUFFER );
		const std::wstring fullPath( path.data(), length );
		const std::size_t separator = fullPath.find_last_of( L"\\/" );
		if( separator == std::wstring::npos ) return E_UNEXPECTED;
		directory.assign( fullPath.data(), separator );
		return S_OK;
	}

	inline HRESULT run( const Request& request, const CancellationToken& cancellation,
		Session& session, const Services& services, Result& result )
	{
		result = Result{};
		result.mediaDuration = request.durationTicks;
		std::vector<std::wstring> stagedDirectories;
		std::vector<HANDLE> pinnedFiles;
		struct StageCleanup
		{
			std::vector<std::wstring>& directories;
			std::vector<HANDLE>& files;
			~StageCleanup()
			{
				CudaRuntimeResolver::closePinnedFiles( files );
				CudaRuntimeResolver::cleanupSelectiveDependencies( directories );
			}
		} stageCleanup{ stagedDirectories, pinnedFiles };
		try
		{
			if( cancellation.requested() ) return cancelled( result, false );
			if( request.modelPath.empty() || request.sourcePath.empty() || request.finalOutputPath.empty() )
				return fail( result, E_INVALIDARG, L"The CUDA job request is missing a model, input or output path." );
			if( request.vadEnabled && ( request.originalPcm == nullptr || request.originalSampleCount == 0 ) )
				return fail( result, E_INVALIDARG, L"VAD requires the job's decoded PCM audio buffer." );
			if( request.originalPcm != nullptr && request.originalSampleCount == 0 )
				return fail( result, E_INVALIDARG, L"The decoded PCM audio buffer is empty." );

			std::wstring appDirectory = request.applicationDirectory;
			if( appDirectory.empty() )
			{
				const HRESULT hr = applicationDirectory( appDirectory );
				if( FAILED( hr ) ) return fail( result, hr, L"The application directory could not be resolved." );
			}
			std::wstring executablePath, binaryReason;
			if( !WindowsEngineBinaryLocator::findInDirectories(
				appDirectory, request.cudaEngineRoot, EngineBackend::EngineFamily::WhisperCpp,
				EngineBackend::ComputeBackend::Cuda, EngineBackend::TargetPlatform::Windows,
				executablePath, binaryReason ) )
				return unsupported( result, binaryReason.empty()
					? L"The pinned classic whisper.cpp CUDA executable is not installed." : binaryReason );

			CudaRuntimeResolver::Result runtime;
			if( !CudaRuntimeResolver::scan( executablePath, request.cudaRuntimeRoot,
				CudaRuntimeResolver::parentDirectory( executablePath ), runtime,
				CudaRuntimeResolver::classicWhisperBuildSpec(), cancellation.nativeFlag() ) )
				return unsupported( result, runtime.reason );
			std::wstring driverProbeReason;
			if( !CudaDeviceProbe::probe( runtime, appDirectory, cancellation.nativeFlag(), driverProbeReason ) )
				return cancellation.requested() ? cancelled( result, false ) : unsupported( result, driverProbeReason );
			if( request.device != 0xFFFFFFFFu && request.device > 127u )
				return fail( result, E_INVALIDARG, L"The selected CUDA device ordinal must be between 0 and 127, or automatic." );
				const auto selectedDevice = request.device == 0xFFFFFFFFu
					? std::find_if( runtime.devices.begin(), runtime.devices.end(),
						[&]( const CudaRuntimeResolver::Device& device )
						{ return CudaRuntimeResolver::supportsDevice( device, runtime.supportedComputeArchitectures ); } )
					: std::find_if( runtime.devices.begin(), runtime.devices.end(),
						[&]( const CudaRuntimeResolver::Device& device )
						{ return device.index == static_cast<int>( request.device ) &&
							CudaRuntimeResolver::supportsDevice( device, runtime.supportedComputeArchitectures ); } );
				if( selectedDevice == runtime.devices.end() )
					return unsupported( result, request.device == 0xFFFFFFFFu
						? L"No CUDA device matches the executable's declared compute architecture."
						: L"The selected CUDA device is missing or does not support the executable's declared compute architecture." );
				result.backendFingerprint = runtime.fingerprint + ";device=" + std::to_string( selectedDevice->index ) +
					";device-uuid=" + selectedDevice->uuid + ";compute=" +
					std::to_string( selectedDevice->computeMajor ) + "." + std::to_string( selectedDevice->computeMinor );

			EngineAudioPreparation::Request audioRequest;
			audioRequest.enabled = request.vadEnabled;
			audioRequest.modelPath = request.vadModelPath;
			audioRequest.samples = request.originalPcm;
			audioRequest.sampleCount = request.originalSampleCount;
			EngineAudioPreparation::Result preparedAudio;
			HRESULT hr = EngineAudioPreparation::prepare(
				audioRequest, cancellation, services.audioPreparation, preparedAudio );
			if( FAILED( hr ) ) return fail( result, hr, L"CUDA audio preparation failed." );
			result.notes = preparedAudio.notes;
			if( preparedAudio.cancelled || cancellation.requested() ) return cancelled( result, false );
			const float* const wavSamples = preparedAudio.sampleData( request.originalPcm );
			const std::size_t wavCount = preparedAudio.sampleCount( request.originalSampleCount );

			EngineAudioInput::Workspace audioWorkspace;
			hr = audioWorkspace.create();
			if( FAILED( hr ) ) return fail( result, hr, L"The temporary CUDA audio workspace could not be created." );
			const std::wstring wavPath = audioWorkspace.file( L"input.wav" );
			const std::wstring workingDirectory = audioWorkspace.path() + L"\\";
			if( request.originalPcm != nullptr )
				hr = EngineAudioInput::Host::writeWavFromPcm( wavPath, wavSamples, wavCount, cancellation );
			else
			{
				if( request.audioReader == nullptr )
					return fail( result, E_POINTER, L"The media reader is unavailable for CUDA WAV preparation." );
				CComPtr<IMFSourceReader> sourceReader;
				hr = request.audioReader->getReader( &sourceReader );
				if( FAILED( hr ) || !sourceReader )
					return fail( result, FAILED( hr ) ? hr : E_POINTER, L"The media source reader is unavailable for CUDA WAV preparation." );
				hr = EngineAudioInput::Host::writeWavFromSourceReader(
					wavPath, sourceReader, cancellation, request.durationTicks );
			}
			if( FAILED( hr ) )
			{
				if( cancellation.requested() || hr == HRESULT_FROM_WIN32( ERROR_CANCELLED ) )
					return cancelled( result, false );
				return fail( result, hr, L"The temporary WAV input for CUDA could not be written." );
			}
			if( cancellation.requested() ) return cancelled( result, false );

			std::wstring dllSearchPath;
		hr = CudaRuntimeResolver::stageSelectiveDependencies( runtime, dllSearchPath, stagedDirectories, pinnedFiles );
			if( FAILED( hr ) )
				return unsupported( result, L"The CUDA runtime dependencies could not be staged as an exact hard-link allowlist; no broad CUDA directory was added to PATH." );

			std::wstring modelArgument, inputArgument, outputArgument;
			if( !WindowsShortPath::toShortAnsiPath( request.modelPath, modelArgument ) ||
				!WindowsShortPath::toShortAnsiPath( wavPath, inputArgument ) ||
				!WindowsShortPath::toShortAnsiPath( workingDirectory, outputArgument ) )
				return unsupported( result, L"A usable ASCII short path is unavailable for the CUDA model or temporary files." );

			CudaCli::Options options;
			options.executable = executablePath;
			options.model = std::move( modelArgument );
			options.input = std::move( inputArgument );
			options.outputPrefix = std::move( outputArgument );
			if( !options.outputPrefix.empty() && options.outputPrefix.back() != L'\\' && options.outputPrefix.back() != L'/' )
				options.outputPrefix.push_back( L'\\' );
			options.outputPrefix += L"out";
			options.language = CudaCli::languageCode( request.language );
			options.translate = request.translate;
			options.threads = request.threads <= 256u ? static_cast<int>( request.threads ) : 0;
			// The persisted Auto sentinel means the CUDA backend's first enumerated
			// device, but we still pass -dev explicitly so the selected GPU is fixed.
				options.device = selectedDevice->index;
			if( !CudaCli::valid( options ) )
				return fail( result, E_INVALIDARG, L"The CUDA command options are invalid." );

			ExecutionResult execution;
			if( !services.releaseWhisperModel || !services.restoreWhisperModel )
				return fail( result, E_POINTER, L"The built-in Whisper model lifecycle services are unavailable." );
			try { if( services.onLoading ) services.onLoading(); }
			catch( ... ) { return fail( result, E_FAIL, L"The CUDA loading-stage callback failed." ); }
			struct RestoreOnce
			{
				const Services& services;
				ExecutionResult& execution;
				bool required = false;
				void run() noexcept
				{
					if( !required ) return;
					required = false;
					try { if( services.onRestoring ) services.onRestoring(); } catch( ... ) { }
					try { execution.restoreCode = services.restoreWhisperModel(); }
					catch( ... ) { execution.restoreCode = static_cast<std::int32_t>( E_FAIL ); }
				}
				~RestoreOnce() { run(); }
			} restore{ services, execution };
			restore.required = true;
			execution.modelReleaseCode = services.releaseWhisperModel();
			if( FAILED( static_cast<HRESULT>( execution.modelReleaseCode ) ) )
				execution.processCode = execution.modelReleaseCode;
			else if( cancellation.requested() )
				execution.stopped = true;
			else
			{
				std::uint64_t wavFrames = 0, wavDurationTicks = 0;
				const HRESULT inspectWavHr = WavChunk::inspect( wavPath, wavFrames, wavDurationTicks );
				if( FAILED( inspectWavHr ) ) execution.processCode = inspectWavHr;
				else if( wavDurationTicks > Chunking::defaultChunkTicks )
				{
					CudaChunkRunner::Request chunkRequest;
					chunkRequest.wavPath = wavPath;
					chunkRequest.sourcePath = request.sourcePath;
					chunkRequest.modelPath = request.modelPath;
					chunkRequest.finalOutputPath = request.finalOutputPath;
					chunkRequest.vadModelPath = request.vadModelPath;
					chunkRequest.executablePath = executablePath;
					chunkRequest.workingDirectory = workingDirectory;
					chunkRequest.dllSearchPath = dllSearchPath;
					chunkRequest.baseOptions = options;
					chunkRequest.vadPlan = preparedAudio.timeline;
				// The checkpoint identity must include the selected CUDA device UUID,
				// not merely the runtime folder/engine fingerprint shared by all devices.
				chunkRequest.backendFingerprint = result.backendFingerprint;
					chunkRequest.vadEnabled = request.vadEnabled;
					chunkRequest.outputFormat = request.outputFormatValue;
					chunkRequest.jobId = request.jobId;
					std::wstring chunkNotes, chunkSkipReason;
					bool chunkStopped = false;
					auto chunkProgress = services.process.onProgress;
					if( !chunkProgress ) chunkProgress = []( double ) {};
					const HRESULT chunkHr = CudaChunkRunner::run(
						chunkRequest, cancellation, session.chunkSession(), services.process,
						execution.cues, chunkNotes, chunkSkipReason, chunkStopped,
						[]( int ) {}, chunkProgress );
					execution.chunkedInput = true;
					execution.chunkCode = chunkHr;
					execution.chunkStopped = chunkStopped;
					execution.stopped = chunkStopped;
					execution.notes = std::move( chunkNotes );
					execution.skipReason = std::move( chunkSkipReason );
					if( chunkHr == S_OK && !chunkStopped )
					{
						execution.processCode = S_OK;
						execution.outputCode = S_OK;
						execution.exitCode = 0;
					}
				}
				else
				{
					CudaEngineProcess::Request processRequest;
					processRequest.options = std::move( options );
					processRequest.workingDirectory = workingDirectory;
					processRequest.dllSearchPath = dllSearchPath;
					processRequest.outputPath = audioWorkspace.file( L"out.srt" );
						auto process = CudaEngineProcess::run(
						processRequest, cancellation, services.process );
					execution.processCode = process.processCode;
					execution.exitCode = process.exitCode;
					execution.outputCode = process.outputCode;
						EngineOutputCoordinator::appendDiagnostics( execution, std::move( process.diagnosticTail ) );
						execution.cues = std::move( process.cues );
					execution.stopped = process.cancelled;
				}
			}
			restore.run();

			if( FAILED( static_cast<HRESULT>( execution.modelReleaseCode ) ) )
				return fail( result, static_cast<HRESULT>( execution.modelReleaseCode ), L"The built-in Whisper model could not be released for CUDA execution." );
			if( FAILED( static_cast<HRESULT>( execution.restoreCode ) ) )
				return fail( result, static_cast<HRESULT>( execution.restoreCode ), L"The built-in Whisper model could not be restored after CUDA execution." );

			EngineOutputCoordinator::Request outputRequest;
			outputRequest.format = request.format;
			outputRequest.verifyAudio = request.verifyAudio;
			outputRequest.sourceTicks = request.originalPcm != nullptr
				? static_cast<std::uint64_t>( request.originalSampleCount ) * 10'000'000ULL / 16000ULL
				: ( request.durationTicks > 0 ? static_cast<std::uint64_t>( request.durationTicks ) : 0 );
			outputRequest.mediaDuration = request.durationTicks;
			outputRequest.wavPath = wavPath;
			outputRequest.vadTimeline = &preparedAudio.timeline;
			outputRequest.originalPcm = request.originalPcm;
			outputRequest.originalSampleCount = request.originalSampleCount;
			outputRequest.detectedSpeech = &preparedAudio.detectedSpeech;
			outputRequest.preparationNotes = result.notes;
			EngineOutputCoordinator::Result output;
			const HRESULT outputHr = VulkanOutputCoordinator::run(
				execution, outputRequest, services.output, output, EngineOutputCoordinator::Backend::Cuda );
			result.notes = output.notes;
			result.skipReason = output.skipReason;
			result.outputUnits = output.outputUnits;
			result.mediaDuration = output.mediaDuration;
			result.usedCuda = output.usedCuda;
			switch( output.disposition )
			{
			case EngineOutputCoordinator::Disposition::Written:
					return completeWrittenOutput( session, result, outputHr );
			case EngineOutputCoordinator::Disposition::UseBuiltin:
				return unsupported( result, output.skipReason );
			case EngineOutputCoordinator::Disposition::Cancelled:
				return cancelled( result, true );
			case EngineOutputCoordinator::Disposition::Failed:
				return fail( result, outputHr, output.skipReason.empty()
					? L"CUDA output processing failed." : output.skipReason );
			}
			return fail( result, E_UNEXPECTED, L"CUDA output processing returned an unknown disposition." );
		}
		catch( const std::bad_alloc& )
		{
			return fail( result, E_OUTOFMEMORY, L"CUDA job orchestration ran out of memory." );
		}
		catch( ... )
		{
			return fail( result, E_FAIL, L"CUDA job orchestration failed unexpectedly." );
		}
	}
}
