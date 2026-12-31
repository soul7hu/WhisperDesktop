#pragma once

// Pure mapping from parsed CLI options and persisted GUI preferences to the
// immutable engine configuration shared by GUI and headless execution.
// Language-code resolution is supplied by the Windows host because it uses
// the native Whisper language catalogue.

#include "EngineExecutionContext.h"
#include "HeadlessJobRequest.h"

namespace WhisperDesktop
{
	struct HeadlessSavedPreferences
	{
		std::uint32_t engineChoice = UINT32_MAX;
		std::uint32_t rememberedWhisperEngineChoice = UINT32_MAX;
		bool legacyVulkanEnabled = false;
		std::uint32_t language = 0x6E65; // English, the GUI default.
		bool translate = false;
		EngineOutputFormat outputFormat = EngineOutputFormat::None;
		bool vadEnabled = false;
		std::wstring vadModelPath;
		bool verifyAudio = true;
		VulkanEngineOptions vulkanOptions;
	};

	enum class HeadlessConfigurationError : std::uint8_t
	{
		None, InvalidLanguage, UnsupportedEngine, InvalidSavedFormat, CrispAsrUnavailable
	};

	struct HeadlessConfigurationResult
	{
		HeadlessConfigurationError error = HeadlessConfigurationError::None;
		explicit operator bool() const noexcept { return error == HeadlessConfigurationError::None; }
	};

	inline HeadlessConfigurationResult buildHeadlessExecutionConfiguration(
		const HeadlessJob::Request& request,
		const HeadlessSavedPreferences& saved,
		std::uint32_t resolvedLanguageKey,
		std::uint64_t jobId,
		const std::wstring& savedModelPath,
		EngineExecutionConfiguration& output, bool crispAsrAvailable = false )
	{
		if( request.languageSpecified && resolvedLanguageKey == UINT32_MAX )
			return { HeadlessConfigurationError::InvalidLanguage };

		const bool crispRequested = request.engineSpecified &&
			request.engine == HeadlessJob::Engine::CrispAsr;
		if( crispRequested && !crispAsrAvailable )
			return { HeadlessConfigurationError::CrispAsrUnavailable };

		std::uint32_t selectedEngine = saved.engineChoice;
		if( request.engineSpecified )
		{
			switch( request.engine )
			{
			case HeadlessJob::Engine::BuiltinWhisper: selectedEngine = static_cast<std::uint32_t>( EngineChoice::BuiltinWhisper ); break;
			case HeadlessJob::Engine::AutoVulkan: selectedEngine = static_cast<std::uint32_t>( EngineChoice::AutoVulkan ); break;
			case HeadlessJob::Engine::WhisperCppVulkan: selectedEngine = static_cast<std::uint32_t>( EngineChoice::WhisperCppVulkan ); break;
			case HeadlessJob::Engine::TranscribeCppVulkan: selectedEngine = static_cast<std::uint32_t>( EngineChoice::TranscribeCppVulkan ); break;
			case HeadlessJob::Engine::WhisperCppCuda: selectedEngine = static_cast<std::uint32_t>( EngineChoice::WhisperCppCuda ); break;
				case HeadlessJob::Engine::TranscribeCppCuda: selectedEngine = static_cast<std::uint32_t>( EngineChoice::TranscribeCppCuda ); break;
			case HeadlessJob::Engine::CrispAsr: selectedEngine = static_cast<std::uint32_t>( EngineChoice::CrispAsr ); break;
			default: return { HeadlessConfigurationError::UnsupportedEngine };
			}
		}
		else
		{
			// A saved CrispASR choice is honored only while its executable is present;
			// otherwise it falls back to the remembered Whisper engine, like the GUI.
			selectedEngine = saved.engineChoice == static_cast<std::uint32_t>( EngineChoice::CrispAsr ) && crispAsrAvailable
				? static_cast<std::uint32_t>( EngineChoice::CrispAsr )
				: resolveWhisperEngineChoice(
					saved.engineChoice, saved.rememberedWhisperEngineChoice, saved.legacyVulkanEnabled );
		}
		if( !isWhisperEngineChoiceValue( selectedEngine ) &&
			selectedEngine != static_cast<std::uint32_t>( EngineChoice::CrispAsr ) )
			return { HeadlessConfigurationError::UnsupportedEngine };

		const bool crispSelected = selectedEngine == static_cast<std::uint32_t>( EngineChoice::CrispAsr );

		EngineOutputFormat selectedFormat = saved.outputFormat;
		if( request.formatSpecified )
			selectedFormat = static_cast<EngineOutputFormat>( static_cast<std::uint8_t>( request.outputFormat ) + 1u );
		if( request.outputMode == HeadlessJob::OutputMode::None )
			selectedFormat = EngineOutputFormat::None;
		if( static_cast<std::uint8_t>( selectedFormat ) > static_cast<std::uint8_t>( EngineOutputFormat::SubRipWords ) ||
			( request.outputMode == HeadlessJob::OutputMode::File && selectedFormat == EngineOutputFormat::None ) )
			return { HeadlessConfigurationError::InvalidSavedFormat };

		EngineExecutionConfiguration configuration;
		configuration.jobId = jobId;
		configuration.inputPath = request.inputPath;
		configuration.outputPath = request.outputMode == HeadlessJob::OutputMode::File ? request.outputPath : L"";
		configuration.finalOutputPath = configuration.outputPath;
		configuration.modelPath = request.modelPathOverride.empty() ? savedModelPath : request.modelPathOverride;
		configuration.language = request.languageSpecified ? resolvedLanguageKey : saved.language;
		// CrispASR has no translate mode (the GUI forces it off for the same reason).
		configuration.translate = !crispSelected && ( request.translateSpecified ? request.translate : saved.translate );
		configuration.engineChoice = static_cast<EngineChoice>( selectedEngine );
		configuration.outputFormat = selectedFormat;
		configuration.vulkanOptions = saved.vulkanOptions;
		configuration.useCrispAsr = crispSelected;
			configuration.useVulkan = configuration.engineChoice == EngineChoice::AutoVulkan ||
				configuration.engineChoice == EngineChoice::WhisperCppVulkan ||
				configuration.engineChoice == EngineChoice::TranscribeCppVulkan;
		// CrispASR uses its own stored VAD settings; the Whisper Silero VAD is not applied.
		configuration.useVad = !crispSelected && ( request.vadMode == HeadlessJob::VadMode::Disabled
			? false : request.vadMode == HeadlessJob::VadMode::ExplicitModel ? true : saved.vadEnabled );
		configuration.vadModelPath = crispSelected ? std::wstring{} : ( request.vadMode == HeadlessJob::VadMode::ExplicitModel
			? request.vadModelPath : saved.vadModelPath );
		configuration.verifyAudio = request.audioVerification == HeadlessJob::AudioVerification::Enabled
			? true : request.audioVerification == HeadlessJob::AudioVerification::Disabled ? false : saved.verifyAudio;
		configuration.replaceExistingOutput = request.replaceOutput;
		output = std::move( configuration );
		return {};
	}
}
