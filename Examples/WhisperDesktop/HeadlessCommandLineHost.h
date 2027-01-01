#pragma once

// Production command-line adapter. It resolves Windows preferences and invokes
// the same WTL-free job composition, engine hosts and output transaction as the GUI.
#include <Windows.h>
#include <objbase.h>
#include <new>
#include <string>

#include "AppState.h"
#include "AppStateVulkanModelSession.h"
#include "EngineJobRuntimeProbe.h"
#include "HeadlessJobConfiguration.h"
#include "HeadlessTranscriptionJobExecution.h"
#include "HeadlessWindowsPathValidation.h"
#include "HeadlessModelPathPolicy.h"
#include "HeadlessCancellationRegistration.h"
#include <algorithm>
#include <memory>
#include <vector>
#include "CrispAsrCommand.h"
#include "CrispAsrEngineLocator.h"
#include "CrispAsrProcessAdapter.h"
#include "EngineAudioInputHost.h"
#include "EngineJobExecutionHost.h"
#include "ExternalProcessRunner.h"
#include "VulkanJobServices.h"
#include "WindowsShortPath.h"

namespace WhisperDesktop
{
	// Headless equivalent of the GUI's LegacyCrispAsrAdapter (TranscribeDlg.cpp):
	// drives crispasr.exe through the shared CrispAsrProcess lifecycle using the
	// same stored CrispASR settings, without any dialog. A CLI --model override
	// (configuration.modelPath) replaces the stored CrispASR model when given.
	class HeadlessCrispAsrAdapter final : public ILegacyEngineJobServices
	{
		AppState& appState_;
		CComPtr<Whisper::iAudioReader>& reader_;
		CAtlFile& outputFile_;
		EngineOutputFormat format_;
		VulkanJobServices& jobServices_;
		std::uint64_t jobId_ = 0;
		std::wstring modelOverride_;
		std::size_t outputUnits_ = 0;

		struct TempFolder
		{
			std::wstring path;
			bool create()
			{
				wchar_t temp[ MAX_PATH + 1 ];
				const DWORD len = GetTempPathW(
					static_cast<DWORD>( sizeof( temp ) / sizeof( temp[ 0 ] ) ), temp );
				if( len == 0 || len > MAX_PATH )
					return false;
				// Unpredictable per-invocation name (pid + tick is guessable and a
				// pre-created folder fails this job closed) - use a random GUID.
				GUID guid{};
				if( FAILED( CoCreateGuid( &guid ) ) ) return false;
				wchar_t guidText[ 40 ] = {};
				if( StringFromGUID2( guid, guidText, (int)_countof( guidText ) ) <= 0 ) return false;
				path = temp;
				path += L"WhisperDesktop-crispasr-";
				path += guidText;
				path += L"\\";
				if( CreateDirectoryW( path.c_str(), nullptr ) )
					return true;
				path.clear();
				return false;
			}
			~TempFolder()
			{
				if( !path.empty() )
					EngineAudioInput::removeDirectoryTree( path );
			}
		};

		static bool fileExists( const std::wstring& path )
		{
			return GetFileAttributesW( path.c_str() ) != INVALID_FILE_ATTRIBUTES;
		}

		static HRESULT writeUtf8File( const std::wstring& path, const std::wstring& text )
		{
			const int length = static_cast<int>( text.size() );
			const int bytesNeeded = length
				? WideCharToMultiByte( CP_UTF8, 0, text.c_str(), length, nullptr, 0, nullptr, nullptr ) : 0;
			if( length && bytesNeeded <= 0 )
				return HRESULT_FROM_WIN32( GetLastError() );
			std::vector<char> bytes( static_cast<std::size_t>( bytesNeeded ) );
			if( bytesNeeded && WideCharToMultiByte( CP_UTF8, 0, text.c_str(), length,
					bytes.data(), bytesNeeded, nullptr, nullptr ) != bytesNeeded )
				return HRESULT_FROM_WIN32( GetLastError() );
			CAtlFile file;
			const HRESULT hr = file.Create( path.c_str(), GENERIC_WRITE, 0, CREATE_ALWAYS );
			if( FAILED( hr ) )
				return hr;
			return bytes.empty() ? S_OK : file.Write( bytes.data(), static_cast<DWORD>( bytes.size() ) );
		}

		static HRESULT copyOutput( const std::wstring& path, CAtlFile& destination )
		{
			CAtlFile source;
			HRESULT hr = source.Create( path.c_str(), GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING );
			if( FAILED( hr ) )
				return hr;
			ULONGLONG remaining = 0;
			hr = source.GetSize( remaining );
			if( FAILED( hr ) )
				return hr;
			if( !remaining )
				return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
			std::vector<std::uint8_t> buffer( 1u << 20 );
			while( remaining )
			{
				const DWORD requested = static_cast<DWORD>(
					( std::min )( remaining, static_cast<ULONGLONG>( buffer.size() ) ) );
				DWORD read = 0;
				hr = source.Read( buffer.data(), requested, read );
				if( FAILED( hr ) )
					return hr;
				if( !read )
					return HRESULT_FROM_WIN32( ERROR_HANDLE_EOF );
				hr = destination.Write( buffer.data(), read );
				if( FAILED( hr ) )
					return hr;
				remaining -= read;
			}
			return S_OK;
		}

		static void emitFailure( std::int32_t code, const wchar_t* message )
		{
			HeadlessEngineExecutionEvents::emitError( code, message );
		}

		static std::int32_t failWith( HRESULT hr, const wchar_t* message )
		{
			emitFailure( static_cast<std::int32_t>( hr ), message );
			return static_cast<std::int32_t>( hr );
		}

	public:
		HeadlessCrispAsrAdapter( AppState& appState, CComPtr<Whisper::iAudioReader>& reader,
			CAtlFile& outputFile, EngineOutputFormat format, VulkanJobServices& jobServices,
			std::uint64_t jobId, std::wstring modelOverride ) noexcept
			: appState_( appState ), reader_( reader ), outputFile_( outputFile ), format_( format ),
				jobServices_( jobServices ), jobId_( jobId ), modelOverride_( std::move( modelOverride ) )
		{
		}

		std::size_t outputUnits() const noexcept override { return outputUnits_; }

		std::int32_t runCrispAsr( const EngineInvocation& invocation ) override
		{
			if( invocation.jobId != jobId_ || invocation.plan.selected != EngineKind::CrispAsr )
				return E_UNEXPECTED;

			std::wstring exe;
			if( !CrispAsrEngineLocator::findInDirectory(
					EngineJobRuntimeProbe::currentApplicationDirectory(), exe ) )
				return failWith( HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ),
					L"CrispASR executable not found. Keep the CrispASR folder next to WhisperDesktop.exe." );
			if( reader_ == nullptr )
				return E_POINTER;

			std::int64_t duration = 0;
			HRESULT hr = reader_->getDuration( duration );
			if( FAILED( hr ) )
				return static_cast<std::int32_t>( hr );

			TempFolder folder;
			if( !folder.create() )
				return failWith( HRESULT_FROM_WIN32( GetLastError() ),
					L"Could not create a temporary folder for CrispASR." );
			const std::wstring wavPath = folder.path + L"input.wav";
			CComPtr<IMFSourceReader> sourceReader;
			hr = reader_->getReader( &sourceReader );
			if( FAILED( hr ) )
				return static_cast<std::int32_t>( hr );
			hr = EngineAudioInput::Host::writeWavFromSourceReader( wavPath, sourceReader,
				jobServices_.cancellationToken(), duration, []( double ) {} );
			if( jobServices_.cancellationRequested() || hr == HRESULT_FROM_WIN32( ERROR_CANCELLED ) )
				return S_OK;
			if( FAILED( hr ) )
				return failWith( hr, L"Could not prepare the audio file for CrispASR." );

			auto loadTextSetting = [this]( const wchar_t* key )
			{
				const CString value = appState_.stringLoad( key );
				return std::wstring( (LPCWSTR)value, static_cast<std::size_t>( value.GetLength() ) );
			};
			CrispAsrCommand::StoredSettings storedSettings;
			storedSettings.model = loadTextSetting( L"crispAsrModel" );
			if( !modelOverride_.empty() )
				storedSettings.model = modelOverride_;
			storedSettings.backend = loadTextSetting( L"crispAsrBackend" );
			storedSettings.language = loadTextSetting( L"crispAsrLanguage" );
			storedSettings.threads = loadTextSetting( L"crispAsrThreads" );
			storedSettings.quantization = loadTextSetting( L"crispAsrQuant" );
			storedSettings.gpuBackend = loadTextSetting( L"crispAsrGpu" );
			storedSettings.device = loadTextSetting( L"crispAsrDevice" );
			storedSettings.aligner = loadTextSetting( L"crispAsrAligner" );
			storedSettings.chunkSeconds = loadTextSetting( L"crispAsrChunkSeconds" );
			storedSettings.beamSize = loadTextSetting( L"crispAsrBeamSize" );
			storedSettings.temperature = loadTextSetting( L"crispAsrTemperature" );
			storedSettings.vadModel = loadTextSetting( L"crispAsrVadModel" );
			storedSettings.hotwords = loadTextSetting( L"crispAsrHotwords" );
			storedSettings.extraFlags = loadTextSetting( L"crispAsrExtraFlags" );
			storedSettings.autoDownload = appState_.dwordLoad( L"crispAsrAutoDownload", 0u ) != 0;
			storedSettings.useVad = appState_.dwordLoad( L"crispAsrVad", 0u ) != 0;
			storedSettings.splitPunct = appState_.dwordLoad( L"crispAsrSplitPunct", 1u ) != 0;
			storedSettings.warmup = appState_.dwordLoad( L"crispAsrWarmup", 0u ) != 0;
			storedSettings.forceAligner = appState_.dwordLoad( L"crispAsrForceAligner", 0u ) != 0;
			storedSettings.noFallback = appState_.dwordLoad( L"crispAsrNoFallback", 0u ) != 0;
			storedSettings.flashAttention = appState_.dwordLoad( L"crispAsrFlashAttention", 0u ) != 0;
			storedSettings.strictPipeline = appState_.dwordLoad( L"crispAsrStrictPipeline", 0u ) != 0;
			storedSettings.verbose = appState_.dwordLoad( L"crispAsrVerbose", 0u ) != 0;
			storedSettings.noGpu = appState_.dwordLoad( L"crispAsrNoGpu", 0u ) != 0;

			const CrispAsrCommand::ResolvedSettings resolvedSettings =
				CrispAsrCommand::resolveSettings( storedSettings );
			if( resolvedSettings.error == CrispAsrCommand::SettingsError::AutomaticModelDownloadDisabled )
				return failWith( E_INVALIDARG, L"Model is set to auto, but model downloads are disabled." );

			std::wstring modelArg = resolvedSettings.options.model;
			std::wstring vadArg;
			std::wstring alignerArg;
			if( fileExists( resolvedSettings.options.model ) &&
				!WindowsShortPath::toShortAnsiPath( resolvedSettings.options.model, modelArg ) )
				return failWith( HRESULT_FROM_WIN32( ERROR_INVALID_NAME ),
					L"Model path needs an ASCII short path for CrispASR." );
			if( !resolvedSettings.vadModelPath.empty() )
			{
				if( fileExists( resolvedSettings.vadModelPath ) )
				{
					if( !WindowsShortPath::toShortAnsiPath( resolvedSettings.vadModelPath, vadArg ) )
						return failWith( HRESULT_FROM_WIN32( ERROR_INVALID_NAME ),
							L"VAD model path needs an ASCII short path." );
				}
				else
					vadArg = resolvedSettings.vadModelPath;
			}
			if( !resolvedSettings.alignerPath.empty() )
			{
				if( fileExists( resolvedSettings.alignerPath ) )
				{
					if( !WindowsShortPath::toShortAnsiPath( resolvedSettings.alignerPath, alignerArg ) )
						return failWith( HRESULT_FROM_WIN32( ERROR_INVALID_NAME ),
							L"Aligner path needs an ASCII short path." );
				}
				else
					alignerArg = resolvedSettings.alignerPath;
			}

			CrispAsrCommand::Options commandOptions = resolvedSettings.options;
			commandOptions.executable = exe;
			commandOptions.model = modelArg;
			commandOptions.vadModel = vadArg;
			commandOptions.aligner = alignerArg;
			if( !resolvedSettings.hotwordsText.empty() )
			{
				hr = writeUtf8File( folder.path + L"hotwords.txt", resolvedSettings.hotwordsText );
				if( FAILED( hr ) )
					return failWith( hr, L"Could not write UTF-8 hotwords file." );
				commandOptions.hotwordsFile = L"hotwords.txt";
			}
			switch( format_ )
			{
			case EngineOutputFormat::SubRip:
				commandOptions.outputFormat = CrispAsrCommand::OutputFormat::SubRip; break;
			case EngineOutputFormat::WebVtt:
				commandOptions.outputFormat = CrispAsrCommand::OutputFormat::WebVTT; break;
			case EngineOutputFormat::SubRipWords:
				commandOptions.outputFormat = CrispAsrCommand::OutputFormat::SubRipWords; break;
			case EngineOutputFormat::TextTimestamps:
				commandOptions.outputFormat = CrispAsrCommand::OutputFormat::TextTimestamps; break;
			default:
				commandOptions.outputFormat = CrispAsrCommand::OutputFormat::Text; break;
			}
			const std::wstring command = CrispAsrCommand::buildCommandLine( commandOptions );

			CrispAsrProcess::Request processRequest;
			processRequest.commandLine = command;
			processRequest.workingDirectory = folder.path;
			processRequest.outputPath = folder.path + L"out" +
				CrispAsrCommand::outputExtension( commandOptions.outputFormat );
			processRequest.restoreWhisperModel = appState_.model != nullptr;

			CrispAsrProcess::Services processServices;
			processServices.releaseWhisperModel = [this]() -> std::int32_t
			{
				appState_.model = nullptr;
				return static_cast<std::int32_t>( S_OK );
			};
			processServices.restoreWhisperModel = [this]() -> std::int32_t
			{
				const HRESULT restoreHr = appState_.reloadModel();
				if( FAILED( restoreHr ) )
					emitFailure( static_cast<std::int32_t>( restoreHr ),
						L"The saved Whisper model could not be restored." );
				return static_cast<std::int32_t>( restoreHr );
			};
			processServices.runProcess = []( const std::wstring& processCommand,
				const std::wstring& workingDirectory, const CancellationToken& cancellation,
				std::uint32_t& exitCode, const CrispAsrProcess::ProcessLineHandler& onLine ) -> std::int32_t
			{
				const std::atomic<bool>* cancelFlag = cancellation.nativeFlag();
				if( cancelFlag == nullptr )
					return E_POINTER;
				DWORD nativeExitCode = 0;
				const HRESULT runHr = ExternalProcess::runHiddenProcess(
					processCommand, workingDirectory.c_str(), *cancelFlag, nativeExitCode, onLine );
				exitCode = static_cast<std::uint32_t>( nativeExitCode );
				return static_cast<std::int32_t>( runHr );
			};

			const CrispAsrProcess::Result processResult = CrispAsrProcess::run(
				processRequest, jobServices_.cancellationToken(), processServices );

			switch( processResult.failure )
			{
			case CrispAsrProcess::Failure::Cancelled:
				return S_OK;
			case CrispAsrProcess::Failure::ModelReleaseFailed:
				emitFailure( processResult.nativeCode,
					L"Could not release the built-in Whisper model for CrispASR." );
				return processResult.nativeCode;
			case CrispAsrProcess::Failure::ModelRestoreFailed:
				return processResult.nativeCode;
			case CrispAsrProcess::Failure::ProcessLaunchFailed:
				emitFailure( processResult.nativeCode,
					L"CrispASR could not be started or stopped cleanly." );
				return processResult.nativeCode;
			case CrispAsrProcess::Failure::ProcessExitedNonZero:
				if( processResult.diagnostic.empty() )
					emitFailure( static_cast<std::int32_t>( HRESULT_FROM_WIN32( ERROR_GEN_FAILURE ) ),
						L"CrispASR returned a non-zero exit code." );
				else
					emitFailure( static_cast<std::int32_t>( HRESULT_FROM_WIN32( ERROR_GEN_FAILURE ) ),
						CA2W( processResult.diagnostic.c_str(), CP_UTF8 ) );
				return static_cast<std::int32_t>( HRESULT_FROM_WIN32( ERROR_GEN_FAILURE ) );
			case CrispAsrProcess::Failure::ProcessRunnerUnavailable:
				emitFailure( E_UNEXPECTED, L"CrispASR process runner is unavailable." );
				return E_UNEXPECTED;
			case CrispAsrProcess::Failure::ProcessRunnerException:
				emitFailure( E_FAIL, L"CrispASR process execution failed unexpectedly." );
				return E_FAIL;
			case CrispAsrProcess::Failure::None:
				break;
			}
			if( processResult.status != EngineRunStatus::Completed )
				return E_FAIL;

			if( format_ != EngineOutputFormat::None )
			{
				hr = copyOutput( processResult.outputPath, outputFile_ );
				if( FAILED( hr ) )
					return failWith( hr,
						L"CrispASR completed but did not create the requested output file." );
				ULONGLONG outputBytes = 0;
				if( SUCCEEDED( outputFile_.GetSize( outputBytes ) ) )
					outputUnits_ = outputBytes > 0 ? 1u : 0u;
			}
			return S_OK;
		}
	};

	class HeadlessCommandLineHost final
	{
		static bool validSavedLanguage( std::uint32_t key ) noexcept
		{
			Whisper::sLanguageList languages{};
			if( FAILED( Whisper::getSupportedLanguages( languages ) ) ) return false;
			for( std::size_t i = 0; i < languages.length; ++i )
				if( languages.pointer[i].key == key ) return true;
			return false;
		}

		static std::wstring asWide( const CString& value )
		{
			return std::wstring( (LPCWSTR)value, static_cast<std::size_t>( value.GetLength() ) );
		}

		static std::wstring defaultVadPath()
		{
			return EngineJobRuntimeProbe::bundledSileroVadPath();
		}

	public:
		static int run( AppState& appState, const HeadlessJob::Request& request ) noexcept
		{
			try
			{
				HeadlessSavedPreferences saved;
				saved.engineChoice = appState.dwordLoad( L"transcriptionEngineChoice", UINT32_MAX );
				saved.rememberedWhisperEngineChoice = appState.dwordLoad( L"lastWhisperEngineChoice", UINT32_MAX );
				saved.legacyVulkanEnabled = appState.dwordLoad( L"vulkanEngineEnabled", 0u ) != 0;
				saved.language = appState.languageRead();
				const std::uint32_t english = Whisper::findLanguageKeyW( L"en" );
				if( saved.language == UINT32_MAX || !validSavedLanguage( saved.language ) ) saved.language = english;
				saved.translate = appState.boolLoad( L"translate" );
				saved.outputFormat = static_cast<EngineOutputFormat>( appState.dwordLoad( L"resultFormat", 0u ) );
				saved.vadEnabled = appState.dwordLoad( L"sileroVadEnabledV2", 0u ) != 0;
				// Silero is a required bundled runtime asset. Ignore stale/custom
				// registry paths and always resolve it beside the application.
				saved.vadModelPath = defaultVadPath();
				saved.verifyAudio = appState.dwordLoad( L"audioVerify", 1u ) != 0;
				saved.vulkanOptions.classicThreads = appState.dwordLoad( L"whisperCppVulkanThreads", 0u );
				saved.vulkanOptions.classicDevice = appState.dwordLoad( L"whisperCppVulkanDevice", 0xFFFFFFFFu );
				saved.vulkanOptions.ggufThreads = appState.dwordLoad( L"transcribeCppVulkanThreads", 0u );
				saved.vulkanOptions.ggufDevice = appState.dwordLoad( L"transcribeCppVulkanDevice", 0xFFFFFFFFu );
				saved.vulkanOptions.classicCudaThreads = appState.dwordLoad( L"whisperCppCudaThreads", 0u );
				saved.vulkanOptions.classicCudaDevice = appState.dwordLoad( L"whisperCppCudaDevice", 0xFFFFFFFFu );
				saved.vulkanOptions.ggufCudaThreads = appState.dwordLoad( L"transcribeCppCudaThreads", 0u );
				saved.vulkanOptions.ggufCudaDevice = appState.dwordLoad( L"transcribeCppCudaDevice", 0xFFFFFFFFu );

				// CrispASR is presence-gated exactly like the GUI dropdowns: an explicit
				// --engine crispasr (or a saved CrispASR choice) runs only when
				// crispasr.exe sits next to WhisperDesktop.exe; a saved choice falls
				// back to the remembered Whisper engine when it is absent (builder).
				std::wstring crispExecutable;
				const bool crispAsrAvailable = CrispAsrEngineLocator::findInDirectory(
					EngineJobRuntimeProbe::currentApplicationDirectory(), crispExecutable );
				const bool crispRequested = request.engineSpecified &&
					request.engine == HeadlessJob::Engine::CrispAsr;
				if( crispRequested && !crispAsrAvailable )
				{
					HeadlessEngineExecutionEvents::emitError( HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ),
						L"CrispASR is not installed. Its folder must be next to WhisperDesktop.exe." );
					return 2;
				}
				const bool crispSelected = crispAsrAvailable && ( crispRequested ||
					( !request.engineSpecified &&
						saved.engineChoice == static_cast<std::uint32_t>( EngineChoice::CrispAsr ) ) );

				// An explicit --model path is authoritative for every engine. If a saved
				// source exists, retain its GPU/Hybrid implementation preference; an
				// explicit path must also work on a fresh profile with no saved model.
				const HRESULT sourceHr = crispSelected ? S_OK : appState.findModelSource();
				if( FAILED( sourceHr ) )
				{
					if( request.modelPathOverride.empty() )
					{
						HeadlessEngineExecutionEvents::emitError( sourceHr,
							L"No saved Whisper model is available. Load a model in the GUI or pass --model." );
						return 3;
					}
					appState.source.impl = Whisper::eModelImplementation::GPU;
				}

				const std::wstring savedModelPath = asWide( appState.source.path );
				// For CrispASR there is no saved Whisper model: only an explicit --model
				// override is validated (reinterpreted as the CrispASR model by the adapter).
				const std::wstring effectiveModelPath = crispSelected ? request.modelPathOverride :
					( request.modelPathOverride.empty() ? savedModelPath : request.modelPathOverride );
				const bool useVad = !crispSelected && ( request.vadMode == HeadlessJob::VadMode::ExplicitModel ||
					( request.vadMode == HeadlessJob::VadMode::SavedDefault && saved.vadEnabled ) );
				const std::wstring vadPath = !useVad ? L"" :
					( request.vadMode == HeadlessJob::VadMode::ExplicitModel ? request.vadModelPath : saved.vadModelPath );

				const auto paths = HeadlessWindowsPathValidation::validate(
					request.inputPath, request.outputPath, effectiveModelPath, vadPath,
					request.outputMode == HeadlessJob::OutputMode::File, request.replaceOutput );
				if( FAILED( paths.status ) )
				{
					HeadlessEngineExecutionEvents::emitError( paths.status, L"Input, output, model or VAD path validation failed." );
					return paths.status == HRESULT_FROM_WIN32( ERROR_FILE_EXISTS ) ? 4 : 3;
				}

				HeadlessJob::Request resolved = request;
				resolved.inputPath = paths.inputPath;
				resolved.outputPath = paths.outputPath;
				if( !resolved.modelPathOverride.empty() ) resolved.modelPathOverride = paths.modelPath;
				if( resolved.vadMode == HeadlessJob::VadMode::ExplicitModel ) resolved.vadModelPath = paths.vadModelPath;
				else if( resolved.vadMode == HeadlessJob::VadMode::SavedDefault && saved.vadEnabled )
					saved.vadModelPath = paths.vadModelPath;

				const std::uint32_t languageKey = request.languageSpecified
					? Whisper::findLanguageKeyW( request.languageCode.c_str() ) : UINT32_MAX;
				if( !crispSelected && ( request.translateSpecified ? request.translate : saved.translate ) &&
					( request.languageSpecified ? languageKey : saved.language ) == english )
				{
					HeadlessEngineExecutionEvents::emitError( E_INVALIDARG, L"Translation to English is unavailable when the audio language is English." );
					return 2;
				}

				EngineExecutionConfiguration configuration;
				const auto configResult = buildHeadlessExecutionConfiguration(
					resolved, saved, languageKey, 1, paths.modelPath, configuration, crispAsrAvailable );
				if( !configResult )
				{
					if( configResult.error == HeadlessConfigurationError::CrispAsrUnavailable )
						HeadlessEngineExecutionEvents::emitError( HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ),
							L"CrispASR is not installed. Its folder must be next to WhisperDesktop.exe." );
					else if( configResult.error == HeadlessConfigurationError::InvalidLanguage )
						HeadlessEngineExecutionEvents::emitError( E_INVALIDARG,
							L"Invalid language code '" + request.languageCode + L"'." );
					else
						HeadlessEngineExecutionEvents::emitError( E_INVALIDARG, L"Saved settings or engine are incompatible with this request." );
					return 2;
				}
				configuration.inputPath = paths.inputPath;
				configuration.modelPath = paths.modelPath;
				configuration.outputPath = paths.outputPath;
				configuration.finalOutputPath = paths.outputPath;
		// Preserve the historical settings key; its value is a CUDA runtime DLL
		// folder, not a requirement for a full Toolkit installation.
		configuration.cudaRuntimeRoot = asWide( appState.stringLoad( L"cudaToolkitRoot" ) );
		configuration.classicCudaEngineRoot = asWide( appState.stringLoad( L"whisperCppCudaEngineRoot" ) );
		configuration.ggufCudaEngineRoot = asWide( appState.stringLoad( L"transcribeCppCudaEngineRoot" ) );
				// The Vulkan model session restores through AppState::reloadModel().
				// Keep that source synchronized with the exact canonical path that
				// passed validation, not the stale registry path. CrispASR needs no
				// Whisper model: the adapter releases/restores one only if a model
				// happened to be loaded already.
				HRESULT hr = S_OK;
				if( !crispSelected )
				{
					hr = HeadlessModelPathPolicy::applyValidatedPath( appState.source, paths.modelPath );
					if( FAILED( hr ) )
					{
						HeadlessEngineExecutionEvents::emitError( hr, L"The validated model path could not be applied." );
						return 3;
					}

					// Explicit external engines execute the model file directly and
					// must not be blocked by the built-in loader. Auto tries the
					// built-in load (so its fallback works when the loader accepts
					// the file) and otherwise continues external-only; the planner
					// then rejects any job that would need the missing built-in
					// model with a clear reason instead of reloading mid-job.
					const bool explicitExternal =
						configuration.engineChoice == EngineChoice::WhisperCppVulkan ||
						configuration.engineChoice == EngineChoice::TranscribeCppVulkan ||
						configuration.engineChoice == EngineChoice::WhisperCppCuda ||
						configuration.engineChoice == EngineChoice::TranscribeCppCuda;
					if( explicitExternal )
					{
						configuration.hasLoadedBuiltinModel = false;
					}
					else
					{
						hr = appState.reloadModel();
						configuration.hasLoadedBuiltinModel = SUCCEEDED( hr ) && appState.model != nullptr;
						if( FAILED( hr ) && configuration.engineChoice == EngineChoice::AutoVulkan )
							hr = S_OK;
					}
					if( FAILED( hr ) )
					{
						HeadlessEngineExecutionEvents::emitError( hr, L"The saved Whisper model could not be loaded." );
						return 3;
					}
				}

				JobCoordinator coordinator;
				const JobHandle handle = coordinator.beginJob();
				if( !handle ) { HeadlessEngineExecutionEvents::emitError( E_UNEXPECTED, L"Another job is active." ); return 5; }
				configuration.jobId = handle.id;
				if( !coordinator.transition( handle.id, JobState::Running ) )
				{
					coordinator.finishJob( handle.id, JobState::Failed );
					HeadlessEngineExecutionEvents::emitError( E_UNEXPECTED, L"Could not start the job coordinator." );
					return 5;
				}

				AppStateVulkanModelSessionFactory modelSessionFactory( appState );
				TranscriptionJobComposition::LegacyServicesFactory legacyServicesFactory;
				if( configuration.useCrispAsr )
				{
					const EngineOutputFormat crispFormat = configuration.outputFormat;
					const std::uint64_t crispJobId = configuration.jobId;
					const std::wstring crispModel = configuration.modelPath;
					legacyServicesFactory = [ &appState, crispFormat, crispJobId, crispModel ](
						VulkanJobServices& jobServices, EngineJobExecutionHost::Prepared& prepared,
						CAtlFile& outputFile ) -> std::unique_ptr<ILegacyEngineJobServices>
					{
						return std::unique_ptr<ILegacyEngineJobServices>( new HeadlessCrispAsrAdapter(
							appState, prepared.reader, outputFile, crispFormat, jobServices, crispJobId, crispModel ) );
					};
				}
				HeadlessTranscriptionJobExecution execution(
					coordinator, std::move( configuration ), handle.cancellation,
					modelSessionFactory, appState.mediaFoundation, std::move( legacyServicesFactory ) );
				HeadlessCancellationRegistration cancellationRegistration;
				hr = cancellationRegistration.install( execution );
				if( FAILED( hr ) )
				{
					coordinator.finishJob( handle.id, JobState::Failed );
					HeadlessEngineExecutionEvents::emitError( hr, L"Could not install Ctrl+C cancellation handler." );
					return 3;
				}
				HeadlessEngineExecutionEvents::writeLine( "{\"type\":\"started\",\"jobId\":" + std::to_string( handle.id ) + "}" );
				const RunnerResult result = execution.run();
				cancellationRegistration.reset();
				if( result.status == RunnerStatus::Completed ) return 0;
				if( result.status == RunnerStatus::Stopped ) return 130;
				return 1;
			}
			catch( const std::bad_alloc& )
			{
				HeadlessEngineExecutionEvents::emitError( E_OUTOFMEMORY, L"Not enough memory to start the transcription job." );
				return 3;
			}
			catch( ... )
			{
				HeadlessEngineExecutionEvents::emitError( E_FAIL, L"An unexpected error occurred while starting the transcription job." );
				return 3;
			}
		}
	};
}
