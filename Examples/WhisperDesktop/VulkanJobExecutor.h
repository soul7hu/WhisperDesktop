#pragma once

#include <Windows.h>
#include <atlfile.h>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "VulkanAudioInputHost.h"
#include "VulkanAudioPreparation.h"
#include "VulkanCli.h"
#include "VulkanExecutionHost.h"
#include "VulkanJobServices.h"
#include "VulkanOutputCoordinator.h"
#include "WindowsShortPath.h"
#include "WindowsEngineBinaryLocator.h"
#include "CudaRuntimeResolver.h"
#include "WindowsFileHash.h"

namespace WhisperDesktop { namespace VulkanJobExecutor
{
	enum class Outcome : std::uint8_t { Succeeded, Unsupported, Cancelled, Failed };

	struct Request
	{
		std::wstring applicationDirectory;
		std::wstring modelPath, sourcePath, finalOutputPath, vadModelPath;
		std::int64_t durationTicks = 0;
		const float* originalPcm = nullptr;
		std::size_t originalSampleCount = 0;
		Whisper::iAudioReader* audioReader = nullptr;
		bool vadEnabled = false, verifyAudio = true, translate = false;
		std::uint32_t language = 0;
		VulkanOutputCoordinator::OutputFormat format = VulkanOutputCoordinator::OutputFormat::None;
		int outputFormatValue = 0;
		std::uint32_t classicThreads = 0, classicDevice = 0xFFFFFFFFu;
		bool classicCuda = false;
		std::wstring cudaToolkitRoot;
		std::string cudaRuntimeFingerprint;
		std::uint32_t ggufThreads = 0, ggufDevice = 0xFFFFFFFFu;
		std::uint64_t jobId = 0;
	};

	struct Services
	{
		VulkanAudioPreparation::Services audioPreparation;
	};

	struct Result
	{
		Outcome outcome = Outcome::Failed;
		HRESULT code = E_FAIL;
		std::wstring skipReason, notes, errorMessage;
		std::size_t outputUnits = 0;
		std::int64_t mediaDuration = 0;
		bool usedVulkan = false;
	};

	inline void appendNote( std::wstring& target, const std::wstring& value )
	{
		if( value.empty() ) return;
		if( !target.empty() ) target += L"\n";
		target += value;
	}

	inline HRESULT fail( Result& result, HRESULT hr, const std::wstring& message = L"Vulkan execution failed." )
	{
		result.outcome = Outcome::Failed;
		result.code = FAILED( hr ) ? hr : E_FAIL;
		result.errorMessage = message;
		return result.code;
	}

	inline HRESULT unsupported( Result& result, const std::wstring& reason )
	{
		result.outcome = Outcome::Unsupported;
		result.code = S_FALSE;
		result.skipReason = reason;
		return S_FALSE;
	}

	inline HRESULT cancelled( Result& result, bool usedVulkan )
	{
		result.outcome = Outcome::Cancelled;
		result.code = S_OK;
		result.usedVulkan = usedVulkan;
		return S_OK;
	}

	// This gate deliberately runs before VulkanOutputCoordinator. Only a
	// successful process/chunk execution may reach output parsing and review.
	// The output coordinator repeats these checks defensively for direct callers.
	inline Outcome classifyExecution( const VulkanExecutionResult& execution,
		const CancellationToken& cancellation, Result& result )
	{
		const auto appendExecutionNotes = [&]()
		{
			appendNote( result.notes, execution.notes );
			for( const std::string& diagnostic : execution.diagnosticTail )
				appendNote( result.notes, VulkanOutputCoordinator::diagnosticText( diagnostic ) );
		};
		if( FAILED( execution.modelReleaseCode ) )
		{
			result.usedVulkan = false;
			appendExecutionNotes();
			fail( result, static_cast<HRESULT>( execution.modelReleaseCode ),
				L"The built-in Whisper model could not be released for Vulkan execution." );
			return Outcome::Failed;
		}
		if( FAILED( execution.restoreCode ) )
		{
			result.usedVulkan = true;
			appendExecutionNotes();
			fail( result, static_cast<HRESULT>( execution.restoreCode ),
				L"The built-in Whisper model could not be restored after Vulkan execution." );
			return Outcome::Failed;
		}
		if( execution.stopped || execution.chunkStopped || cancellation.requested() )
		{
			appendExecutionNotes();
			cancelled( result, true );
			return Outcome::Cancelled;
		}
		if( execution.chunkedInput && execution.chunkCode != S_OK )
		{
			appendExecutionNotes();
			if( execution.chunkCode == S_FALSE )
			{
				result.usedVulkan = false;
				unsupported( result, execution.skipReason.empty()
					? L"Vulkan chunk execution is unsupported for this input." : execution.skipReason );
				return Outcome::Unsupported;
			}
			if( FAILED( execution.chunkCode ) )
			{
				result.usedVulkan = true;
				fail( result, static_cast<HRESULT>( execution.chunkCode ),
					L"Vulkan chunk execution failed." );
				return Outcome::Failed;
			}
			result.usedVulkan = true;
			fail( result, E_FAIL, L"Vulkan chunk execution returned an invalid status." );
			return Outcome::Failed;
		}
		if( execution.processCode == S_FALSE )
		{
			result.usedVulkan = true;
			appendExecutionNotes();
			fail( result, E_ABORT, L"The Vulkan process callback terminated without a cancellation request." );
			return Outcome::Failed;
		}
		if( FAILED( execution.processCode ) )
		{
			result.usedVulkan = true;
			appendExecutionNotes();
			fail( result, static_cast<HRESULT>( execution.processCode ), L"The Vulkan process could not be launched or completed." );
			return Outcome::Failed;
		}
		if( execution.processCode != S_OK || execution.exitCode != 0 )
		{
			result.usedVulkan = true;
			appendExecutionNotes();
			std::wstring message = L"The Vulkan engine exited unsuccessfully (exit code ";
			message += std::to_wstring( execution.exitCode );
			message += L").";
			fail( result, E_FAIL, message );
			return Outcome::Failed;
		}
		// A zero process exit is not enough: the engine-specific output reader
		// must also have completed successfully. Do not turn file I/O or parser
		// failures into a built-in fallback. Empty-but-valid output remains an
		// output-quality decision owned by VulkanOutputCoordinator.
		if( FAILED( static_cast<HRESULT>( execution.outputCode ) ) )
		{
			result.usedVulkan = true;
			appendExecutionNotes();
			fail( result, static_cast<HRESULT>( execution.outputCode ),
				L"The Vulkan engine completed, but its output could not be read or validated." );
			return Outcome::Failed;
		}
		result.outcome = Outcome::Succeeded;
		result.code = S_OK;
		result.usedVulkan = true;
		return Outcome::Succeeded;
	}


	inline HRESULT acquireSourceReader( Whisper::iAudioReader* audioReader,
		CComPtr<IMFSourceReader>& sourceReader ) noexcept
	{
		sourceReader.Release();
		if( audioReader == nullptr )
			return E_POINTER;
		try
		{
			const HRESULT hr = audioReader->getReader( &sourceReader );
			if( FAILED( hr ) )
			{
				sourceReader.Release();
				return hr;
			}
			if( !sourceReader )
				return E_POINTER;
			return hr;
		}
		catch( ... )
		{
			sourceReader.Release();
			return E_FAIL;
		}
	}

	inline HRESULT applicationDirectory( std::wstring& directory )
	{
		std::vector<wchar_t> path( 32768, L'\0' );
		const DWORD length = GetModuleFileNameW( nullptr, path.data(), static_cast<DWORD>( path.size() ) );
		if( length == 0 )
		{
			DWORD error = GetLastError();
			if( error == ERROR_SUCCESS ) error = ERROR_GEN_FAILURE;
			return HRESULT_FROM_WIN32( error );
		}
		if( length >= path.size() )
			return HRESULT_FROM_WIN32( ERROR_INSUFFICIENT_BUFFER );
		const std::wstring fullPath( path.data(), length );
		const std::size_t separator = fullPath.find_last_of( L"\\/" );
		if( separator == std::wstring::npos ) return E_UNEXPECTED;
		directory.assign( fullPath.data(), separator );
		return S_OK;
	}

	// All backend orchestration is synchronous and WTL-independent. The job
	// services own the source reader, PCM buffer, review host, callbacks and
	// staging writer until TranscriptionJobRunner releases resources after commit.
	inline HRESULT run( const Request& request, VulkanExecutionHost& executionHost,
		VulkanJobServices& jobServices, const Services& services, Result& result )
	{
		result = Result{};
		result.mediaDuration = request.durationTicks;
		try
		{
			const CancellationToken& cancellation = jobServices.cancellationToken();
			if( cancellation.requested() ) return cancelled( result, false );

			std::uint32_t magic = 0;
			{
				CAtlFile modelFile;
				HRESULT hr = modelFile.Create(
					request.modelPath.c_str(), GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING );
				if( FAILED( hr ) ) return fail( result, hr, L"The Vulkan model file could not be opened." );
				DWORD bytesRead = 0;
				hr = modelFile.Read( &magic, sizeof( magic ), bytesRead );
				if( FAILED( hr ) ) return fail( result, hr, L"The Vulkan model header could not be read." );
				if( bytesRead != sizeof( magic ) )
					return fail( result, HRESULT_FROM_WIN32( ERROR_HANDLE_EOF ), L"The Vulkan model header is incomplete." );
			}

			const bool requiresBuiltinOutput = VulkanOutputCoordinator::requiresBuiltinOutput( request.format );
			const VulkanCli::Route route = VulkanCli::route( magic, requiresBuiltinOutput );
			if( route == VulkanCli::Route::Builtin )
				return unsupported( result, requiresBuiltinOutput
					? L"word alignment uses the built-in engine" : L"unknown model header" );
			const bool gguf = route == VulkanCli::Route::Gguf;
			if( request.classicCuda && gguf )
				return unsupported( result, L"CUDA is only supported by classic whisper.cpp GGML models." );

			std::wstring appDirectory = request.applicationDirectory;
			if( appDirectory.empty() )
			{
				const HRESULT hr = applicationDirectory( appDirectory );
				if( FAILED( hr ) ) return fail( result, hr, L"The application directory could not be resolved." );
			}
			std::wstring executablePath, verificationReason;
			const EngineBackend::EngineFamily family = gguf
				? EngineBackend::EngineFamily::TranscribeCpp : EngineBackend::EngineFamily::WhisperCpp;
			const EngineBackend::ComputeBackend backend = gguf
				? EngineBackend::ComputeBackend::Vulkan
				: request.classicCuda ? EngineBackend::ComputeBackend::Cuda : EngineBackend::ComputeBackend::Vulkan;
			if( !WindowsEngineBinaryLocator::findInDirectory(
				appDirectory, family, backend, EngineBackend::TargetPlatform::Windows,
				executablePath, verificationReason ) )
				return unsupported( result, verificationReason.empty()
					? ( gguf ? L"GGUF Vulkan engine is not installed." :
						request.classicCuda ? L"classic whisper.cpp CUDA engine is not installed." :
						L"classic Vulkan engine is not installed." )
					: verificationReason );

			CudaRuntimeResolver::Result cudaRuntime;
			if( request.classicCuda )
			{
				if( !CudaRuntimeResolver::scan( executablePath, request.cudaToolkitRoot,
					CudaRuntimeResolver::parentDirectory( executablePath ), true, cudaRuntime ) )
					return unsupported( result, cudaRuntime.reason );
				if( request.classicDevice != 0xFFFFFFFFu &&
					request.classicDevice >= cudaRuntime.devices.size() )
					return unsupported( result, L"The selected CUDA device index is not available on this computer." );
			}
			// This execution host is still the Vulkan CLI adapter. Keep CUDA fail-closed
			// until a dedicated CUDA command/result/chunk adapter replaces VulkanCli.
			if( request.classicCuda )
				return unsupported( result, L"The CUDA Toolkit and device checks passed, but the dedicated CUDA CLI execution adapter is not implemented yet. No Vulkan command or CPU fallback was attempted." );

			if( request.classicCuda )
			{
				request.cudaRuntimeFingerprint = "driver-api=" + std::to_string( cudaRuntime.driverVersion );
				for( const auto& file : cudaRuntime.resolvedFiles )
				{
					std::string hash;
					const HRESULT hashHr = WindowsFileHash::sha256File( file, hash );
					if( FAILED( hashHr ) )
						return unsupported( result, L"A resolved CUDA runtime DLL could not be fingerprinted for safe resume." );
					request.cudaRuntimeFingerprint += ";" + hash;
				}
				for( const auto& device : cudaRuntime.devices )
					request.cudaRuntimeFingerprint += ";device=" + std::to_string( device.index ) +
						":" + std::to_string( device.computeMajor ) + "." +
						std::to_string( device.computeMinor );
			}

			if( request.vadEnabled && ( request.originalPcm == nullptr || request.originalSampleCount == 0 ) )
				return fail( result, E_INVALIDARG, L"VAD requires a decoded PCM audio buffer." );
			if( request.originalPcm != nullptr && request.originalSampleCount == 0 )
				return fail( result, E_INVALIDARG, L"The decoded PCM audio buffer is empty." );

			VulkanAudioPreparation::Request audioRequest;
			audioRequest.enabled = request.vadEnabled;
			audioRequest.modelPath = request.vadModelPath;
			audioRequest.samples = request.originalPcm;
			audioRequest.sampleCount = request.originalSampleCount;
			if( request.vadEnabled && !services.audioPreparation.detectSpeech )
				return fail( result, E_POINTER, L"The Silero VAD detector service is unavailable." );
			const VulkanAudioPreparation::Services& audioServices = services.audioPreparation;
			VulkanAudioPreparation::Result preparedAudio;
			HRESULT hr = VulkanAudioPreparation::prepare(
				audioRequest, cancellation, audioServices, preparedAudio );
			if( FAILED( hr ) ) return fail( result, hr, L"Vulkan audio preparation failed." );
			result.notes = preparedAudio.notes;
			if( preparedAudio.cancelled || cancellation.requested() ) return cancelled( result, false );

			std::vector<VadPlan::Chunk> plan = std::move( preparedAudio.timeline );
			std::vector<SpeechRegion> detectedSpeech = std::move( preparedAudio.detectedSpeech );
			const float* const wavSamples = preparedAudio.sampleData( request.originalPcm );
			const std::size_t wavCount = preparedAudio.sampleCount( request.originalSampleCount );

			hr = executionHost.createAudioInputWorkspace();
			if( FAILED( hr ) ) return fail( result, hr, L"The temporary Vulkan workspace could not be created." );
			const std::wstring folderPath = executionHost.audioInputWorkspacePath() + L"\\";
			const std::wstring processWorkingDirectory = folderPath;
			const std::wstring wavPath = executionHost.audioInputWorkspaceFile( L"input.wav" );
			jobServices.reportStage( BuiltinWhisperHostStage::PreparingAudio );

			if( request.originalPcm != nullptr )
			{
				hr = VulkanAudioInput::Host::writeWavFromPcm( wavPath, wavSamples, wavCount, cancellation );
				if( SUCCEEDED( hr ) ) (void)jobServices.reportProgress( 0.1 );
			}
			else
			{
				CComPtr<IMFSourceReader> sourceReader;
				const HRESULT readerHr = acquireSourceReader( request.audioReader, sourceReader );
				if( FAILED( readerHr ) )
					return fail( result, readerHr, L"The media source reader is unavailable for Vulkan WAV preparation." );
				jobServices.setSourceReaderOwner( sourceReader );
				hr = VulkanAudioInput::Host::writeWavFromSourceReader(
					wavPath, sourceReader, cancellation, request.durationTicks,
					[&jobServices]( double fraction ) { (void)jobServices.reportProgress( 0.1 * fraction ); } );
			}
			if( FAILED( hr ) )
			{
				if( cancellation.requested() || hr == HRESULT_FROM_WIN32( ERROR_CANCELLED ) )
					return cancelled( result, true );
				return fail( result, hr, L"The temporary WAV input for Vulkan could not be written." );
			}
			if( cancellation.requested() ) return cancelled( result, true );

			VulkanCli::Options options;
			options.executable = executablePath;
			if( request.classicCuda ) options.dllSearchPath = cudaRuntime.searchPath;
			std::wstring modelArgument, inputArgument, outputArgument;
			if( gguf )
			{
				const std::wstring listPath = executionHost.audioInputWorkspaceFile( L"input.list" );
				CAtlFile list;
				hr = list.Create( listPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, CREATE_NEW );
				if( FAILED( hr ) ) return fail( result, hr, L"The GGUF input list could not be created." );
				hr = list.Write( "input.wav\n", 10 );
				if( FAILED( hr ) ) return fail( result, hr, L"The GGUF input list could not be written." );
				hr = list.Flush();
				if( FAILED( hr ) ) return fail( result, hr, L"The GGUF input list could not be flushed." );
				list.Close();

				if( !WindowsShortPath::toShortAnsiPath( request.modelPath, modelArgument ) )
				{
					const std::wstring aliasPath = executionHost.audioInputWorkspaceFile( L"model.gguf" );
					if( !::CreateHardLinkW( aliasPath.c_str(), request.modelPath.c_str(),
						static_cast<LPSECURITY_ATTRIBUTES>( nullptr ) ) )
					{
						DWORD error = GetLastError();
						if( error == ERROR_SUCCESS ) error = ERROR_GEN_FAILURE;
						if( error == ERROR_NOT_SAME_DEVICE || error == ERROR_INVALID_NAME ||
							error == ERROR_FILENAME_EXCED_RANGE || error == ERROR_NOT_SUPPORTED ||
							error == ERROR_TOO_MANY_LINKS )
							return unsupported( result, L"The GGUF model cannot be given an ASCII alias on the temporary volume." );
						return fail( result, HRESULT_FROM_WIN32( error ), L"The GGUF model alias could not be created." );
					}
					modelArgument = L"model.gguf";
				}
			}
			else if( !WindowsShortPath::toShortAnsiPath( request.modelPath, modelArgument ) ||
				!WindowsShortPath::toShortAnsiPath( wavPath, inputArgument ) ||
				!WindowsShortPath::toShortAnsiPath( folderPath, outputArgument ) )
				return unsupported( result, L"A usable ASCII short path is unavailable for the model or temporary files." );

			options.model = std::move( modelArgument );
			options.input = std::move( inputArgument );
			options.outputPrefix = std::move( outputArgument );
			if( !options.outputPrefix.empty() && options.outputPrefix.back() != L'\\' &&
				options.outputPrefix.back() != L'/' ) options.outputPrefix.push_back( L'\\' );
			options.outputPrefix += L"out";
			options.language = VulkanCli::languageCode( request.language );
			options.translate = request.translate;
			options.wordLevel = false;
			const std::uint32_t storedThreads = gguf ? request.ggufThreads : request.classicThreads;
			options.threads = storedThreads <= 256u ? static_cast<int>( storedThreads ) : 0;
			const std::uint32_t storedDevice = gguf ? request.ggufDevice : request.classicDevice;
			options.device = storedDevice == 0xFFFFFFFFu ? -1 :
				( storedDevice <= 127u ? static_cast<int>( storedDevice ) : -1 );

			VulkanExecutionRequest executionRequest;
			executionRequest.gguf = gguf;
			executionRequest.classicCuda = request.classicCuda;
			executionRequest.backendFingerprint = request.cudaRuntimeFingerprint;
			executionRequest.vadEnabled = request.vadEnabled;
			executionRequest.wavPath = wavPath;
			executionRequest.sourcePath = request.sourcePath;
			executionRequest.modelPath = request.modelPath;
			executionRequest.finalOutputPath = request.finalOutputPath;
			executionRequest.vadModelPath = request.vadModelPath;
			executionRequest.executablePath = executablePath;
			executionRequest.workingDirectory = processWorkingDirectory;
			executionRequest.outputPath = executionHost.audioInputWorkspaceFile( L"out.srt" );
			executionRequest.options = options;
			executionRequest.vadPlan = plan;
			executionRequest.outputFormat = request.outputFormatValue;
			executionRequest.jobId = request.jobId;

			VulkanExecutionServices executionServices = jobServices.executionServices();
			VulkanExecutionResult execution = executionHost.execute(
				executionRequest, cancellation, executionServices );
			const Outcome executionOutcome = classifyExecution( execution, cancellation, result );
			if( executionOutcome != Outcome::Succeeded )
				return result.code;
			if( cancellation.requested() )
				return cancelled( result, true );
			VulkanOutputCoordinator::Request outputRequest;
			outputRequest.format = request.format;
			outputRequest.verifyAudio = request.verifyAudio;
			outputRequest.sourceTicks = request.originalPcm != nullptr
				? static_cast<std::uint64_t>( request.originalSampleCount ) * 10'000'000ULL / 16000ULL
				: ( request.durationTicks > 0 ? static_cast<std::uint64_t>( request.durationTicks ) : 0 );
			outputRequest.mediaDuration = request.durationTicks;
			outputRequest.wavPath = wavPath;
			outputRequest.vadTimeline = &plan;
			outputRequest.originalPcm = request.originalPcm;
			outputRequest.originalSampleCount = request.originalSampleCount;
			outputRequest.detectedSpeech = &detectedSpeech;
			outputRequest.preparationNotes = result.notes;

			VulkanOutputCoordinator::Services outputServices = jobServices.outputServices();
			VulkanOutputCoordinator::Result outputResult;
			const HRESULT outputHr = VulkanOutputCoordinator::run(
				execution, outputRequest, outputServices, outputResult );
			result.notes = outputResult.notes;
			result.skipReason = outputResult.skipReason;
			result.outputUnits = outputResult.outputUnits;
			result.mediaDuration = outputResult.mediaDuration;
			result.usedVulkan = outputResult.usedVulkan;

			switch( outputResult.disposition )
			{
			case VulkanOutputCoordinator::Disposition::Written:
				if( FAILED( outputHr ) ) return fail( result, outputHr, L"The Vulkan transcript could not be written." );
				result.outcome = Outcome::Succeeded;
				result.code = S_OK;
				return S_OK;
			case VulkanOutputCoordinator::Disposition::UseBuiltin:
				result.outcome = Outcome::Unsupported;
				result.code = S_FALSE;
				return S_FALSE;
			case VulkanOutputCoordinator::Disposition::Cancelled:
				result.outcome = Outcome::Cancelled;
				result.code = S_OK;
				return S_OK;
			case VulkanOutputCoordinator::Disposition::Failed:
				result.outcome = Outcome::Failed;
				result.code = FAILED( outputHr ) ? outputHr : E_FAIL;
				result.errorMessage = outputResult.skipReason.empty()
					? L"Vulkan output processing failed." : outputResult.skipReason;
				return result.code;
			}
			return fail( result, E_UNEXPECTED, L"Vulkan output processing returned an unknown disposition." );
		}
		catch( const std::bad_alloc& )
		{
			return fail( result, E_OUTOFMEMORY, L"Vulkan job orchestration ran out of memory." );
		}
		catch( ... )
		{
			return fail( result, E_FAIL, L"Vulkan job orchestration failed unexpectedly." );
		}
	}
} }
