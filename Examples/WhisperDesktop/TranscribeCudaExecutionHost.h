#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <atlbase.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "../../Whisper/API/iContext.h"
#include "CudaRuntimeResolver.h"
#include "CudaDeviceProbe.h"
#include "VulkanOutputCoordinator.h"
#include "TranscribeCudaEngine.h"
#include "TranscribeCudaChunkRunner.h"
#include "EngineAudioInputHost.h"
#include "EngineAudioPreparation.h"
#include "WindowsEngineBinaryLocator.h"
#include "WindowsShortPath.h"

namespace WhisperDesktop::TranscribeCudaExecutionHost
{
	enum class Outcome : std::uint8_t { Succeeded, Unsupported, Cancelled, Failed };
	using ExecutionResult = EngineOutputCoordinator::ExecutionResult;

	// The UI's device setting is a CUDA ordinal, like classic whisper.cpp -dev.
	// transcribe.cpp --device instead consumes the global GGML registry index,
	// which can include CPU/Vulkan devices before the CUDA entries. Resolve the
	// requested driver ordinal to the registry entry by stable UUID, never by
	// assuming the two integer indices are interchangeable.
	struct DeviceSelection
	{
		int registryIndex = -1;
		int cudaOrdinal = -1;
		std::string uuid, name, deviceId, pciBusId;
		int computeMajor = 0, computeMinor = 0;
	};

	inline bool selectCudaDevice(
		const std::vector<TranscribeCudaEngine::Device>& registryDevices,
		const std::vector<CudaRuntimeResolver::Device>& driverDevices,
		const std::vector<std::pair<int, int>>& supportedArchitectures,
		std::uint32_t requestedCudaOrdinal, DeviceSelection& selection )
	{
		selection = {};
		auto findRegistryDevice = [&]( const CudaRuntimeResolver::Device& driver )
		{
			const std::string uuid = CudaRuntimeResolver::normalizeDeviceUuid( driver.uuid );
			if( uuid.size() != 32 ) return registryDevices.end();
			return std::find_if( registryDevices.begin(), registryDevices.end(),
				[&]( const TranscribeCudaEngine::Device& candidate )
				{
					return candidate.index >= 0 &&
						CudaRuntimeResolver::normalizeDeviceUuid( candidate.uuid ) == uuid;
				} );
		};
		auto accept = [&]( const CudaRuntimeResolver::Device& driver )
		{
			if( driver.index < 0 || !CudaRuntimeResolver::supportsDevice( driver, supportedArchitectures ) )
				return false;
			const auto registry = findRegistryDevice( driver );
			if( registry == registryDevices.end() ) return false;
			selection.registryIndex = registry->index;
			selection.cudaOrdinal = driver.index;
			selection.uuid = CudaRuntimeResolver::normalizeDeviceUuid( driver.uuid );
			selection.name = registry->name;
			selection.deviceId = registry->deviceId;
			selection.pciBusId = driver.pciBusId;
			selection.computeMajor = driver.computeMajor;
			selection.computeMinor = driver.computeMinor;
			return true;
		};

		if( requestedCudaOrdinal == UINT32_MAX )
		{
			for( const auto& driver : driverDevices )
				if( accept( driver ) ) return true;
			return false;
		}
		if( requestedCudaOrdinal > 127u ||
			requestedCudaOrdinal > static_cast<std::uint32_t>( (std::numeric_limits<int>::max)() ) )
			return false;
		const auto driver = std::find_if( driverDevices.begin(), driverDevices.end(),
			[&]( const CudaRuntimeResolver::Device& candidate )
			{
				return candidate.index == static_cast<int>( requestedCudaOrdinal );
			} );
		return driver != driverDevices.end() && accept( *driver );
	}

	struct Request
	{
		std::wstring applicationDirectory;
		std::wstring modelPath, sourcePath, finalOutputPath, vadModelPath, cudaRuntimeRoot, cudaEngineRoot;
		std::int64_t durationTicks = 0;
		const float* originalPcm = nullptr;
		std::size_t originalSampleCount = 0;
		Whisper::iAudioReader* audioReader = nullptr;
		bool vadEnabled = false, verifyAudio = true, translate = false;
		std::uint32_t language = 0;
		EngineOutputCoordinator::OutputFormat format = EngineOutputCoordinator::OutputFormat::None;
		std::uint32_t threads = 0, device = 0xFFFFFFFFu; // CUDA ordinal; not GGML registry index
		std::uint64_t jobId = 0;
		std::uint64_t maximumChunkTicks = Chunking::defaultChunkTicks;
		std::uint64_t overlapTicks = Chunking::defaultOverlapTicks;
	};

	struct Session
	{
		TranscribeCudaChunkRunner::Session chunks;
		void releaseResources( bool transcriptPublished ) noexcept
		{
			chunks.releaseResources( transcriptPublished );
		}
	};

	struct Services
	{
		EngineAudioPreparation::Services audioPreparation;
		std::function<std::int32_t()> releaseWhisperModel, restoreWhisperModel;
		TranscribeCudaEngine::Services process;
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

	inline HRESULT writeTextFile( const std::wstring& path, const char* text ) noexcept
	{
		HANDLE file = CreateFileW( path.c_str(), GENERIC_WRITE, 0, nullptr,
			CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, nullptr );
		if( file == INVALID_HANDLE_VALUE ) return HRESULT_FROM_WIN32( GetLastError() );
		const DWORD length = static_cast<DWORD>( std::strlen( text ) );
		DWORD written = 0;
		const BOOL ok = WriteFile( file, text, length, &written, nullptr );
		const DWORD error = ok ? ERROR_SUCCESS : GetLastError();
		CloseHandle( file );
		return ok && written == length ? S_OK : HRESULT_FROM_WIN32( error == ERROR_SUCCESS ? ERROR_WRITE_FAULT : error );
	}

	inline HRESULT applicationDirectory( std::wstring& directory )
	{
		std::vector<wchar_t> path( 32768, L'\0' );
		const DWORD length = GetModuleFileNameW( nullptr, path.data(), static_cast<DWORD>( path.size() ) );
		if( length == 0 ) return HRESULT_FROM_WIN32( GetLastError() );
		if( length >= path.size() ) return HRESULT_FROM_WIN32( ERROR_INSUFFICIENT_BUFFER );
		const std::wstring full( path.data(), length );
		const auto separator = full.find_last_of( L"\\/" );
		if( separator == std::wstring::npos ) return E_UNEXPECTED;
		directory.assign( full.data(), separator );
		return S_OK;
	}

	inline HRESULT fail( Result& result, HRESULT hr, const std::wstring& message )
	{
		result.outcome = Outcome::Failed;
		result.code = FAILED( hr ) ? hr : E_FAIL;
		result.errorMessage = message;
		return result.code;
	}
	inline void appendNote( std::wstring& target, const std::wstring& value )
	{
		if( value.empty() ) return;
		if( !target.empty() ) target += L"\n";
		target += value;
	}
	inline HRESULT unsupported( Result& result, const std::wstring& reason )
	{
		result.outcome = Outcome::Unsupported; result.code = S_FALSE; result.skipReason = reason; return S_FALSE;
	}
	inline HRESULT cancelled( Result& result )
	{
		result.outcome = Outcome::Cancelled; result.code = S_OK; return S_OK;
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
		} cleanup{ stagedDirectories, pinnedFiles };
		try
		{
			if( cancellation.requested() ) return cancelled( result );
			if( request.modelPath.empty() || request.sourcePath.empty() || request.finalOutputPath.empty() )
				return fail( result, E_INVALIDARG, L"The GGUF CUDA job request is missing a model, input or output path." );
			if( request.vadEnabled && ( request.originalPcm == nullptr || request.originalSampleCount == 0 ) )
				return fail( result, E_INVALIDARG, L"VAD requires the job's decoded PCM audio buffer." );

			std::wstring appDirectory = request.applicationDirectory;
			if( appDirectory.empty() )
			{
				const HRESULT hr = applicationDirectory( appDirectory );
				if( FAILED( hr ) ) return fail( result, hr, L"The application directory could not be resolved." );
			}
			std::wstring executablePath, binaryReason;
			if( !WindowsEngineBinaryLocator::findInDirectories( appDirectory, request.cudaEngineRoot,
				EngineBackend::EngineFamily::TranscribeCpp, EngineBackend::ComputeBackend::Cuda,
				EngineBackend::TargetPlatform::Windows, executablePath, binaryReason ) )
				return unsupported( result, binaryReason.empty()
					? L"The pinned transcribe.cpp CUDA executable is not installed." : binaryReason );

				HRESULT hr = S_OK;
			CudaRuntimeResolver::Result runtime;
			if( !CudaRuntimeResolver::scan( executablePath, request.cudaRuntimeRoot,
				CudaRuntimeResolver::parentDirectory( executablePath ), runtime,
				CudaRuntimeResolver::transcribeCppBuildSpec(), cancellation.nativeFlag() ) )
				return unsupported( result, runtime.reason );
			std::wstring driverProbeReason;
			if( !CudaDeviceProbe::probe( runtime, appDirectory, cancellation.nativeFlag(), driverProbeReason ) )
				return cancellation.requested() ? cancelled( result ) : unsupported( result, driverProbeReason );
			std::wstring dllSearchPath;
			hr = CudaRuntimeResolver::stageSelectiveDependencies( runtime, dllSearchPath, stagedDirectories, pinnedFiles );
			if( FAILED( hr ) ) return unsupported( result, L"The GGUF CUDA runtime dependencies could not be staged as an exact hard-link allowlist." );
			std::wstring executableArgument;
			if( !WindowsShortPath::toShortAnsiPath( executablePath, executableArgument ) )
				return unsupported( result, L"A usable ASCII short path is unavailable for the GGUF CUDA executable." );
			std::vector<TranscribeCudaEngine::Device> cudaDevices;
				std::string deviceDiagnostics;
			hr = TranscribeCudaEngine::listCudaDevices( executableArgument, appDirectory,
					dllSearchPath, cancellation, services.process, cudaDevices, &deviceDiagnostics );
				if( !deviceDiagnostics.empty() )
					appendNote( result.notes, L"CUDA device registry diagnostics: " + std::wstring( deviceDiagnostics.begin(), deviceDiagnostics.end() ) );
			if( FAILED( hr ) )
				{
					return cancellation.requested() ? cancelled( result ) :
						unsupported( result, L"The transcribe.cpp CUDA device registry could not enumerate a unique CUDA GPU UUID." );
				}
			DeviceSelection selectedDevice;
			if( !selectCudaDevice( cudaDevices, runtime.devices,
				runtime.supportedComputeArchitectures, request.device, selectedDevice ) )
				return unsupported( result, request.device == 0xFFFFFFFFu
					? L"No transcribe.cpp CUDA registry entry matches a driver-verified GPU with the required compute architecture."
					: L"The selected CUDA ordinal does not map to a registered transcribe.cpp CUDA device." );
			std::string deviceIdentity = runtime.fingerprint + "\ntranscribe-device-index=" +
				std::to_string( selectedDevice.registryIndex ) + "\ncuda-ordinal=" +
				std::to_string( selectedDevice.cudaOrdinal ) + "\ntranscribe-device-kind=cuda\n" +
				selectedDevice.name + "\n" + selectedDevice.uuid + "\n" + selectedDevice.deviceId + "\n" +
				"driver-index=" + std::to_string( selectedDevice.cudaOrdinal ) + "\n" +
				"pci=" + selectedDevice.pciBusId + "\ncompute=" +
				std::to_string( selectedDevice.computeMajor ) + "." + std::to_string( selectedDevice.computeMinor ) + "\n";
			if( FAILED( WindowsFileHash::sha256Text( deviceIdentity, result.backendFingerprint ) ) )
				return fail( result, E_FAIL, L"The GGUF CUDA device/runtime fingerprint could not be computed." );

			EngineAudioPreparation::Request audioRequest;
			audioRequest.enabled = request.vadEnabled;
			audioRequest.modelPath = request.vadModelPath;
			audioRequest.samples = request.originalPcm;
			audioRequest.sampleCount = request.originalSampleCount;
			EngineAudioPreparation::Result preparedAudio;
				hr = EngineAudioPreparation::prepare( audioRequest, cancellation,
				services.audioPreparation, preparedAudio );
			if( FAILED( hr ) ) return fail( result, hr, L"GGUF CUDA audio preparation failed." );
				appendNote( result.notes, preparedAudio.notes );
			if( preparedAudio.cancelled || cancellation.requested() ) return cancelled( result );

			EngineAudioInput::Workspace audioWorkspace;
			hr = audioWorkspace.create();
			if( FAILED( hr ) ) return fail( result, hr, L"The temporary GGUF CUDA audio workspace could not be created." );
			const std::wstring wavPath = audioWorkspace.file( L"input.wav" );
			const std::wstring workingDirectory = audioWorkspace.path() + L"\\";
			const float* const wavSamples = preparedAudio.sampleData( request.originalPcm );
			const std::size_t wavCount = preparedAudio.sampleCount( request.originalSampleCount );
			if( request.originalPcm != nullptr )
				hr = EngineAudioInput::Host::writeWavFromPcm( wavPath, wavSamples, wavCount, cancellation );
			else
			{
				if( request.audioReader == nullptr ) return fail( result, E_POINTER, L"The media reader is unavailable for GGUF CUDA WAV preparation." );
				CComPtr<IMFSourceReader> sourceReader;
				hr = request.audioReader->getReader( &sourceReader );
				if( FAILED( hr ) || !sourceReader ) return fail( result, FAILED( hr ) ? hr : E_POINTER, L"The source reader is unavailable for GGUF CUDA WAV preparation." );
				hr = EngineAudioInput::Host::writeWavFromSourceReader( wavPath, sourceReader, cancellation, request.durationTicks );
			}
			if( FAILED( hr ) )
				return cancellation.requested() || hr == HRESULT_FROM_WIN32( ERROR_CANCELLED )
					? cancelled( result ) : fail( result, hr, L"The temporary WAV input for GGUF CUDA could not be written." );
			if( cancellation.requested() ) return cancelled( result );

			const std::wstring batchListPath = audioWorkspace.file( L"batch.txt" );
			hr = writeTextFile( batchListPath, "input.wav\n" );
			if( FAILED( hr ) ) return fail( result, hr, L"The GGUF CUDA batch input list could not be created." );
			std::wstring modelArgument, batchArgument, directoryArgument;
			if( !WindowsShortPath::toShortAnsiPath( request.modelPath, modelArgument ) ||
				!WindowsShortPath::toShortAnsiPath( batchListPath, batchArgument ) ||
				!WindowsShortPath::toShortAnsiPath( workingDirectory, directoryArgument ) )
				return unsupported( result, L"A usable ASCII short path is unavailable for the GGUF CUDA executable, model or batch input." );
			TranscribeCudaCli::Options options;
			options.executable = std::move( executableArgument );
			options.model = std::move( modelArgument );
			options.batchList = std::move( batchArgument );
			options.language = TranscribeCudaCli::languageCode( request.language );
			options.translate = request.translate;
			options.device = selectedDevice.registryIndex;
			options.threads = request.threads <= 256u ? static_cast<int>( request.threads ) : 0;
			if( !TranscribeCudaCli::valid( options ) ) return fail( result, E_INVALIDARG, L"The GGUF CUDA command options are invalid." );

			ExecutionResult execution;
			if( !services.releaseWhisperModel || !services.restoreWhisperModel )
				return fail( result, E_POINTER, L"The built-in Whisper model lifecycle services are unavailable." );
			try { if( services.onLoading ) services.onLoading(); }
			catch( ... ) { return fail( result, E_FAIL, L"The GGUF CUDA loading-stage callback failed." ); }
			struct RestoreOnce
			{
				const Services& services; ExecutionResult& execution; bool required = false;
				void run() noexcept
				{
					if( !required ) return; required = false;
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
			else if( cancellation.requested() ) execution.stopped = true;
			else
			{
					std::uint64_t wavFrames = 0, wavDurationTicks = 0;
					const HRESULT inspectWavHr = WavChunk::inspect( wavPath, wavFrames, wavDurationTicks );
					if( FAILED( inspectWavHr ) ) execution.processCode = inspectWavHr;
					else if( wavDurationTicks > request.maximumChunkTicks )
					{
						TranscribeCudaChunkRunner::Request chunkRequest;
						chunkRequest.wavPath = wavPath;
						chunkRequest.sourcePath = request.sourcePath;
						chunkRequest.modelPath = request.modelPath;
						chunkRequest.finalOutputPath = request.finalOutputPath;
						chunkRequest.vadModelPath = request.vadModelPath;
						chunkRequest.executablePath = executablePath;
						chunkRequest.workingDirectory = directoryArgument;
						chunkRequest.dllSearchPath = dllSearchPath;
						chunkRequest.baseOptions = options;
						chunkRequest.vadPlan = preparedAudio.timeline;
						chunkRequest.backendFingerprint = result.backendFingerprint;
						chunkRequest.vadEnabled = request.vadEnabled;
						chunkRequest.outputFormat = static_cast<int>( request.format );
						chunkRequest.jobId = request.jobId;
						chunkRequest.maximumChunkTicks = request.maximumChunkTicks;
						chunkRequest.overlapTicks = request.overlapTicks;
						std::wstring chunkNotes, chunkSkipReason;
						std::string chunkDiagnostics;
						bool chunkStopped = false;
						auto chunkProgress = services.process.onProgress;
						if( !chunkProgress ) chunkProgress = []( double ) {};
						const HRESULT chunkHr = TranscribeCudaChunkRunner::run(
							chunkRequest, cancellation, session.chunks, services.process,
							execution.cues, chunkNotes, chunkSkipReason, chunkDiagnostics, chunkStopped,
							[]( int ) {}, chunkProgress );
						execution.chunkedInput = true;
						execution.chunkCode = chunkHr;
						execution.chunkStopped = chunkStopped;
						execution.stopped = chunkStopped;
						execution.notes = std::move( chunkNotes );
						execution.skipReason = std::move( chunkSkipReason );
							EngineOutputCoordinator::appendDiagnostic( execution, std::move( chunkDiagnostics ) );
						if( chunkHr == S_OK && !chunkStopped )
						{
							execution.processCode = S_OK;
							execution.outputCode = S_OK;
							execution.exitCode = 0;
						}
					}
					else
					{
						TranscribeCudaEngine::Request processRequest;
						processRequest.options = std::move( options );
						processRequest.workingDirectory = directoryArgument;
						processRequest.dllSearchPath = dllSearchPath;
						processRequest.expectedFile = "input.wav";
						processRequest.allowEmptySegments = true; // empty output is handled by the shared fallback policy
							auto process = TranscribeCudaEngine::run( processRequest, cancellation, services.process );
						execution.processCode = process.processCode;
						execution.exitCode = process.exitCode;
						execution.outputCode = process.outputCode;
							EngineOutputCoordinator::appendDiagnostic( execution, std::move( process.diagnosticTail ) );
							execution.cues = std::move( process.cues );
						execution.stopped = process.cancelled;
						if( !process.statusMessage.empty() )
								appendNote( result.notes, L"transcribe-cli: " + std::wstring( process.statusMessage.begin(), process.statusMessage.end() ) );
						if( process.partial )
							execution.skipReason = L"transcribe.cpp returned a partial CUDA transcript: " +
								EngineOutputCoordinator::diagnosticText( process.statusMessage, EngineOutputCoordinator::Backend::Cuda );
					}
			}
			restore.run();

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
			result.notes = output.notes; result.skipReason = output.skipReason;
			result.outputUnits = output.outputUnits; result.mediaDuration = output.mediaDuration;
			result.usedCuda = output.usedCuda;
			switch( output.disposition )
			{
			case EngineOutputCoordinator::Disposition::Written:
				if( FAILED( outputHr ) ) return fail( result, outputHr, L"The GGUF CUDA transcript could not be written." );
				session.releaseResources( true );
				result.outcome = Outcome::Succeeded; result.code = outputHr; return outputHr;
			case EngineOutputCoordinator::Disposition::UseBuiltin:
				return unsupported( result, output.skipReason );
			case EngineOutputCoordinator::Disposition::Cancelled:
				return cancelled( result );
			case EngineOutputCoordinator::Disposition::Failed:
				return fail( result, outputHr, output.skipReason.empty() ? L"GGUF CUDA output processing failed." : output.skipReason );
			}
			return fail( result, E_UNEXPECTED, L"GGUF CUDA output processing returned an unknown disposition." );
		}
		catch( const std::bad_alloc& ) { return fail( result, E_OUTOFMEMORY, L"GGUF CUDA job orchestration ran out of memory." ); }
		catch( ... ) { return fail( result, E_FAIL, L"GGUF CUDA job orchestration failed unexpectedly." ); }
	}
}
