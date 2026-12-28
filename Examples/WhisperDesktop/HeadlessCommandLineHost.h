#pragma once

// Production command-line adapter. It resolves Windows preferences and invokes
// the same WTL-free job composition, engine hosts and output transaction as the GUI.
#include <Windows.h>
#include <new>
#include <string>

#include "AppState.h"
#include "AppStateVulkanModelSession.h"
#include "EngineJobRuntimeProbe.h"
#include "HeadlessJobConfiguration.h"
#include "HeadlessTranscriptionJobExecution.h"
#include "HeadlessWindowsPathValidation.h"
#include "HeadlessCancellationRegistration.h"

namespace WhisperDesktop
{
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

		static HRESULT fileSize( const std::wstring& path, std::uint64_t& size ) noexcept
		{
			WIN32_FILE_ATTRIBUTE_DATA data{};
			if( !GetFileAttributesExW( path.c_str(), GetFileExInfoStandard, &data ) )
				return HRESULT_FROM_WIN32( GetLastError() );
			if( ( data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0 )
				return HRESULT_FROM_WIN32( ERROR_DIRECTORY );
			size = ( static_cast<std::uint64_t>( data.nFileSizeHigh ) << 32 ) | data.nFileSizeLow;
			return S_OK;
		}

		static std::wstring defaultVadPath()
		{
			const std::wstring directory = EngineJobRuntimeProbe::currentApplicationDirectory();
			return directory.empty() ? std::wstring{} : directory + L"silero_vad.onnx";
		}

	public:
		static HRESULT applyValidatedModelPath( AppState& appState, const std::wstring& canonicalPath ) noexcept
		{
			std::uint64_t size = 0;
			const HRESULT hr = fileSize( canonicalPath, size );
			if( FAILED( hr ) ) return hr;
			appState.source.path = canonicalPath.c_str();
			appState.source.sizeInBytes = size;
			appState.source.found = true;
			return S_OK;
		}

		static int run( AppState& appState, const HeadlessJob::Request& request ) noexcept
		{
			try
			{
				HeadlessSavedPreferences saved;
				saved.engineChoice = appState.dwordLoad( L"transcriptionEngineChoice", UINT32_MAX );
				saved.rememberedWhisperEngineChoice = appState.dwordLoad( L"lastWhisperEngineChoice",
					static_cast<std::uint32_t>( EngineChoice::BuiltinWhisper ) );
				saved.legacyVulkanEnabled = appState.dwordLoad( L"vulkanEngineEnabled", 0u ) != 0;
				saved.language = appState.languageRead();
				const std::uint32_t english = Whisper::findLanguageKeyW( L"en" );
				if( saved.language == UINT32_MAX || !validSavedLanguage( saved.language ) ) saved.language = english;
				saved.translate = appState.boolLoad( L"translate" );
				saved.outputFormat = static_cast<EngineOutputFormat>( appState.dwordLoad( L"resultFormat", 0u ) );
				saved.vadEnabled = appState.dwordLoad( L"sileroVadEnabledV2", 0u ) != 0;
				saved.vadModelPath = asWide( appState.stringLoad( L"sileroVadModel" ) );
				if( saved.vadModelPath.empty() ) saved.vadModelPath = defaultVadPath();
				saved.verifyAudio = appState.dwordLoad( L"audioVerify", 1u ) != 0;
				saved.vulkanOptions.classicThreads = appState.dwordLoad( L"whisperCppVulkanThreads", 0u );
				saved.vulkanOptions.classicDevice = appState.dwordLoad( L"whisperCppVulkanDevice", 0xFFFFFFFFu );
				saved.vulkanOptions.ggufThreads = appState.dwordLoad( L"transcribeCppVulkanThreads", 0u );
				saved.vulkanOptions.ggufDevice = appState.dwordLoad( L"transcribeCppVulkanDevice", 0xFFFFFFFFu );

				const bool builtin = request.engineSpecified
					? request.engine == HeadlessJob::Engine::BuiltinWhisper
					: resolveWhisperEngineChoice( saved.engineChoice, saved.rememberedWhisperEngineChoice,
						saved.legacyVulkanEnabled ) == static_cast<std::uint32_t>( EngineChoice::BuiltinWhisper );
				// An explicit --model path is authoritative for every engine. If a saved
				// source exists, retain its GPU/Hybrid implementation preference; an
				// explicit path must also work on a fresh profile with no saved model.
				const HRESULT sourceHr = appState.findModelSource();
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
				const std::wstring effectiveModelPath = request.modelPathOverride.empty() ? savedModelPath : request.modelPathOverride;
				const bool useVad = request.vadMode == HeadlessJob::VadMode::ExplicitModel ||
					( request.vadMode == HeadlessJob::VadMode::SavedDefault && saved.vadEnabled );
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
				if( ( request.translateSpecified ? request.translate : saved.translate ) &&
					( request.languageSpecified ? languageKey : saved.language ) == english )
				{
					HeadlessEngineExecutionEvents::emitError( E_INVALIDARG, L"Translation to English is unavailable when the audio language is English." );
					return 2;
				}

				EngineExecutionConfiguration configuration;
				const auto configResult = buildHeadlessExecutionConfiguration(
					resolved, saved, languageKey, 1, paths.modelPath, configuration );
				if( !configResult )
				{
					HeadlessEngineExecutionEvents::emitError( E_INVALIDARG, L"Saved settings or language are incompatible with this request." );
					return 2;
				}
				configuration.inputPath = paths.inputPath;
				configuration.modelPath = paths.modelPath;
				configuration.outputPath = paths.outputPath;
				configuration.finalOutputPath = paths.outputPath;
				// The Vulkan model session restores through AppState::reloadModel().
				// Keep that source synchronized with the exact canonical path that
				// passed validation, not the stale registry path.
				HRESULT hr = applyValidatedModelPath( appState, paths.modelPath );
				if( FAILED( hr ) )
				{
					HeadlessEngineExecutionEvents::emitError( hr, L"The validated model path could not be applied." );
					return 3;
				}

				hr = appState.reloadModel();
				if( FAILED( hr ) )
				{
					HeadlessEngineExecutionEvents::emitError( hr, L"The saved Whisper model could not be loaded." );
					return 3;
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
				HeadlessTranscriptionJobExecution execution(
					coordinator, std::move( configuration ), handle.cancellation,
					modelSessionFactory, appState.mediaFoundation );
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
