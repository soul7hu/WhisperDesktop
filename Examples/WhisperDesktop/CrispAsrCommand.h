#pragma once
// WTL-free CrispASR command construction shared by the Windows application and
// portable tests. Process lifetime, model release/restore, and file I/O remain
// owned by the application adapter.
#include <string>
#include "VulkanCli.h"

namespace WhisperDesktop { namespace CrispAsrCommand
{
	enum class OutputFormat
	{
		Text,
		TextTimestamps,
		SubRip,
		SubRipWords,
		WebVTT
	};

	struct Options
	{
		std::wstring executable;
		bool includeBackend = true;
		std::wstring backend = L"parakeet";
		std::wstring model = L"auto";
		std::wstring input = L"input.wav";
		std::wstring language = L"auto";
		std::wstring threads;
		bool autoDownload = false;
		std::wstring quantization;
		bool noGpu = false;
		std::wstring gpuBackend = L"auto";
		std::wstring device;
		bool useVad = false;
		std::wstring vadModel;
		bool splitPunct = true;
		bool warmup = false;
		std::wstring aligner;
		bool forceAligner = false;
		std::wstring chunkSeconds;
		std::wstring beamSize;
		std::wstring temperature;
		bool noFallback = false;
		bool flashAttention = false;
		bool strictPipeline = false;
		std::wstring hotwordsFile;
		OutputFormat outputFormat = OutputFormat::Text;
		std::wstring outputPrefix = L"out";
		bool verbose = false;
		std::wstring extraFlags;
	};

	// The application historically treats these two registry values as
	// case-insensitive ASCII keywords (CString::CompareNoCase semantics).
	inline bool equalsAsciiNoCase( const std::wstring& value, const wchar_t* expected ) noexcept
	{
		if( expected == nullptr )
			return false;
		size_t index = 0;
		for( ; index < value.size() && expected[ index ] != L'\0'; ++index )
		{
			wchar_t left = value[ index ];
			wchar_t right = expected[ index ];
			if( left >= L'A' && left <= L'Z' ) left += L'a' - L'A';
			if( right >= L'A' && right <= L'Z' ) right += L'a' - L'A';
			if( left != right )
				return false;
		}
		return index == value.size() && expected[ index ] == L'\0';
	}

	inline std::wstring buildCommandLine( const Options& options )
	{
		std::wstring command = VulkanCli::quoteArgument( options.executable );
		auto addFlag = [&]( const wchar_t* flag )
		{
			command += L" ";
			command += flag;
		};
		auto addPair = [&]( const wchar_t* flag, const std::wstring& value )
		{
			addFlag( flag );
			command += L" ";
			command += VulkanCli::quoteArgument( value );
		};

		if( options.includeBackend )
			addPair( L"--backend", options.backend );
		addPair( L"-m", options.model );
		addPair( L"-f", options.input );
		addPair( L"-l", options.language );
		if( !options.threads.empty() )
			addPair( L"-t", options.threads );
		if( options.autoDownload )
			addFlag( L"--auto-download" );
		if( !options.quantization.empty() && !equalsAsciiNoCase( options.quantization, L"default" ) )
			addPair( L"--model-quant", options.quantization );
		if( options.noGpu )
			addFlag( L"--no-gpu" );
		else if( !options.gpuBackend.empty() && !equalsAsciiNoCase( options.gpuBackend, L"auto" ) )
			addPair( L"--gpu-backend", options.gpuBackend );
		if( !options.device.empty() )
			addPair( L"--device", options.device );
		if( options.useVad )
		{
			addFlag( L"--vad" );
			if( !options.vadModel.empty() )
				addPair( L"--vad-model", options.vadModel );
		}
		if( options.splitPunct )
			addFlag( L"--split-on-punct" );
		addFlag( options.warmup ? L"--warmup" : L"--no-warmup" );
		if( !options.aligner.empty() )
			addPair( L"-am", options.aligner );
		if( options.forceAligner )
			addFlag( L"--force-aligner" );
		if( !options.chunkSeconds.empty() )
			addPair( L"--chunk-seconds", options.chunkSeconds );
		if( !options.beamSize.empty() )
			addPair( L"--beam-size", options.beamSize );
		if( !options.temperature.empty() )
			addPair( L"--temperature", options.temperature );
		if( options.noFallback )
			addFlag( L"--no-fallback" );
		if( options.flashAttention )
			addFlag( L"--flash-attn" );
		if( options.strictPipeline )
			addFlag( L"--strict-pipeline" );
		if( !options.hotwordsFile.empty() )
			addPair( L"--hotwords-file", options.hotwordsFile );

		switch( options.outputFormat )
		{
		case OutputFormat::SubRip:
			addFlag( L"-osrt" );
			break;
		case OutputFormat::WebVTT:
			addFlag( L"-ovtt" );
			break;
		case OutputFormat::SubRipWords:
			addFlag( L"-osrt" );
			addPair( L"-ml", L"1" );
			break;
		case OutputFormat::TextTimestamps:
			addFlag( L"-ocsv" );
			break;
		default:
			addFlag( L"-otxt" );
			break;
		}
		addPair( L"-of", options.outputPrefix );
		if( !options.verbose )
			addFlag( L"-np" );
		if( !options.extraFlags.empty() )
		{
			command += L" ";
			command += options.extraFlags;
		}
		return command;
	}

	inline const wchar_t* outputExtension( OutputFormat format ) noexcept
	{
		switch( format )
		{
		case OutputFormat::SubRip:
		case OutputFormat::SubRipWords: return L".srt";
		case OutputFormat::WebVTT: return L".vtt";
		case OutputFormat::TextTimestamps: return L".csv";
		default: return L".txt";
		}
	}
} }
