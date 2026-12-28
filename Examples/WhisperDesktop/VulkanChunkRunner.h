#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <new>
#include <limits>
#include <string>
#include <utility>
#include <vector>
#include "ChunkPlan.h"
#include "JobWorkspace.h"
#include "VadPlan.h"
#include "VulkanCli.h"
#include "VulkanProcessOutput.h"
#include "WavChunk.h"

namespace WhisperDesktop { namespace VulkanChunkRunner
{
	struct Request
	{
		bool gguf = false;
		bool classicCuda = false;
		std::string backendFingerprint;
		std::wstring wavPath;
		std::wstring sourcePath;
		std::wstring modelPath;
		std::wstring finalOutputPath;
		std::wstring vadModelPath;
		std::wstring executablePath;
		std::wstring workingDirectory;
		VulkanCli::Options baseOptions;
		std::vector<VadPlan::Chunk> vadPlan;
		bool vadEnabled = false;
		int outputFormat = 0;
		std::uint64_t jobId = 0;
		std::uint64_t maximumChunkTicks = Chunking::defaultChunkTicks;
		std::uint64_t overlapTicks = Chunking::defaultOverlapTicks;
	};

	inline EngineKind engineKindFor( const Request& settings ) noexcept
	{
		return settings.gguf ? EngineKind::TranscribeCppVulkan :
			settings.classicCuda ? EngineKind::WhisperCppCuda : EngineKind::WhisperCppVulkan;
	}

	inline HRESULT readWholeFile( const std::wstring& path, std::string& text )
	{
		text.clear();
		HANDLE file = CreateFileW( path.c_str(), GENERIC_READ, FILE_SHARE_READ,
			nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr );
		if( file == INVALID_HANDLE_VALUE )
			return HRESULT_FROM_WIN32( GetLastError() );
		struct CloseFile
		{
			HANDLE value;
			~CloseFile() { if( value != INVALID_HANDLE_VALUE ) CloseHandle( value ); }
		} close{ file };

		LARGE_INTEGER size{};
		if( !GetFileSizeEx( file, &size ) )
			return HRESULT_FROM_WIN32( GetLastError() );
		if( size.QuadPart < 0 || size.QuadPart > 512LL * 1024LL * 1024LL )
			return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
		try { text.resize( static_cast<std::size_t>( size.QuadPart ) ); }
		catch( const std::bad_alloc& ) { return E_OUTOFMEMORY; }

		std::size_t offset = 0;
		while( offset < text.size() )
		{
			const DWORD requested = static_cast<DWORD>( std::min<std::size_t>(
				text.size() - offset, ( std::numeric_limits<DWORD>::max )() ) );
			DWORD read = 0;
			if( !ReadFile( file, text.data() + offset, requested, &read, nullptr ) )
				return HRESULT_FROM_WIN32( GetLastError() );
			if( read == 0 )
				return HRESULT_FROM_WIN32( ERROR_HANDLE_EOF );
			offset += read;
		}
		return S_OK;
	}

	inline HRESULT writeNewFile( const std::wstring& path, const std::string& content )
	{
		HANDLE file = CreateFileW( path.c_str(), GENERIC_WRITE, 0, nullptr,
			CREATE_NEW, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr );
		if( file == INVALID_HANDLE_VALUE )
			return HRESULT_FROM_WIN32( GetLastError() );
		struct CloseFile
		{
			HANDLE value;
			~CloseFile() { if( value != INVALID_HANDLE_VALUE ) CloseHandle( value ); }
		} close{ file };

		std::size_t offset = 0;
		while( offset < content.size() )
		{
			const DWORD requested = static_cast<DWORD>( std::min<std::size_t>(
				content.size() - offset, ( std::numeric_limits<DWORD>::max )() ) );
			DWORD written = 0;
			if( !WriteFile( file, content.data() + offset, requested, &written, nullptr ) )
				return HRESULT_FROM_WIN32( GetLastError() );
			if( written == 0 )
				return HRESULT_FROM_WIN32( ERROR_WRITE_FAULT );
			offset += written;
		}
		if( !FlushFileBuffers( file ) )
			return HRESULT_FROM_WIN32( GetLastError() );
		return S_OK;
	}

	inline std::wstring withTrailingSeparator( std::wstring path )
	{
		if( !path.empty() && path.back() != L'\\' && path.back() != L'/' )
			path.push_back( L'\\' );
		return path;
	}

	// This is the production orchestration used by TranscribeDlg. Process launch is
	// injected so Windows tests can drive the exact checkpoint/restart loop without
	// depending on a model download or a physical Vulkan device.
	template<class ProcessRunner, class StageCallback, class ProgressCallback>
	HRESULT run( const Request& settings,
		const std::atomic<bool>& cancel,
		HANDLE& retainedLease,
		std::wstring& retainedWorkspace,
		std::vector<VulkanCli::Cue>& mergedCues,
		std::wstring& notes,
		std::wstring& skipReason,
		bool& stopped,
		ProcessRunner&& runProcess,
		StageCallback&& stage,
		ProgressCallback&& progress )
	{
		stopped = false;
		notes.clear();
		skipReason.clear();
		if( settings.classicCuda )
		{
			skipReason = L"CUDA chunk execution is not enabled until its dedicated CLI and checkpoint adapter are implemented.";
			return E_NOTIMPL;
		}
		try
		{
			std::uint64_t totalFrames = 0, durationTicks = 0;
			HRESULT hr = WavChunk::inspect( settings.wavPath, totalFrames, durationTicks );
			if( FAILED( hr ) )
			{
				skipReason = L"The prepared audio could not be inspected for chunk processing.";
				return hr;
			}
			if( settings.maximumChunkTicks == 0 ||
				settings.overlapTicks >= settings.maximumChunkTicks )
			{
				skipReason = L"The configured Vulkan chunk limits are invalid.";
				return E_INVALIDARG;
			}
			if( durationTicks <= settings.maximumChunkTicks )
			{
				skipReason = L"The prepared audio does not require long-recording chunk processing.";
				return S_FALSE;
			}

			const auto plan = Chunking::makePlan(
				durationTicks, settings.maximumChunkTicks, settings.overlapTicks );
			if( plan.size() < 2 || !Chunking::validPlan( plan, durationTicks ) )
			{
				skipReason = L"A safe long-recording chunk plan could not be created.";
				return S_FALSE;
			}

			auto fingerprint = []( const std::wstring& path, Journal::FileFingerprint& result ) -> HRESULT
			{
				HRESULT local = JobWorkspace::fingerprint( path, result );
				if( FAILED( local ) )
					return local;
				return WindowsFileHash::sha256File( path, result.sha256 );
			};

			Journal::Record request;
			request.jobId = settings.jobId;
			request.engine = engineKindFor( settings );
			hr = fingerprint( settings.sourcePath, request.input );
			if( FAILED( hr ) )
			{
				skipReason = L"The source recording could not be fingerprinted for safe resume.";
				return hr;
			}
			hr = fingerprint( settings.modelPath, request.model );
			if( FAILED( hr ) )
			{
				skipReason = L"The recognition model could not be fingerprinted for safe resume.";
				return hr;
			}
			hr = WindowsFileHash::toUtf8( settings.finalOutputPath, request.outputPath );
			if( FAILED( hr ) || request.outputPath.empty() )
			{
				skipReason = L"The final transcript path is unavailable for safe resume.";
				return FAILED( hr ) ? hr : E_INVALIDARG;
			}
			request.language = settings.baseOptions.language;
			request.translate = settings.baseOptions.translate;

			std::string engineHash;
			hr = WindowsFileHash::sha256File( settings.executablePath, engineHash );
			if( FAILED( hr ) )
			{
				skipReason = L"The Vulkan executable could not be fingerprinted for safe resume.";
				return hr;
			}

			const bool standardPolicy =
				settings.maximumChunkTicks == Chunking::defaultChunkTicks &&
				settings.overlapTicks == Chunking::defaultOverlapTicks;
			const std::string policy = standardPolicy ? "45m-5m-v1" :
				"custom-" + std::to_string( settings.maximumChunkTicks ) + "-" +
				std::to_string( settings.overlapTicks );
			request.profile = "chunk-policy=" + policy + ";wav=16k-pcm16-v1;format=" +
				std::to_string( settings.outputFormat ) + ";engine-sha256=" + engineHash +
				";backend=" + ( settings.classicCuda ? "cuda" : settings.gguf ? "gguf-vulkan" : "classic-vulkan" ) +
				";backend-fingerprint=" + settings.backendFingerprint +
				";threads=" + std::to_string( settings.baseOptions.threads ) +
				";device=" + std::to_string( settings.baseOptions.device ) +
				";vad=" + ( settings.vadEnabled ? "1" : "0" );

			if( settings.vadEnabled )
			{
				Journal::FileFingerprint vadFingerprint;
				hr = fingerprint( settings.vadModelPath, vadFingerprint );
				if( FAILED( hr ) )
				{
					skipReason = L"The Silero VAD model could not be fingerprinted for safe resume.";
					return hr;
				}
				request.profile += ";vad-model=" + vadFingerprint.path +
					";vad-sha256=" + vadFingerprint.sha256;
			}
			for( const auto& item : settings.vadPlan )
			{
				request.profile += ";vad-range=" + std::to_string( item.source ) + "," +
					std::to_string( item.packed ) + "," + std::to_string( item.length );
				if( request.profile.size() > 2u * 1024u * 1024u )
				{
					skipReason = L"The VAD timeline is too large to record safely for resume.";
					return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
				}
			}
			for( const auto& chunk : plan )
				request.chunks.push_back( { chunk, false, {}, {} } );

			const std::wstring workingDirectory = withTrailingSeparator( settings.workingDirectory );
			std::wstring workspacePath, journalPath;
			Journal::Record active;
			HANDLE lease = INVALID_HANDLE_VALUE;
			hr = JobWorkspace::prepare( std::move( request ), workspacePath, journalPath, active, lease );
			if( FAILED( hr ) )
			{
				skipReason = L"A persistent resume workspace could not be prepared.";
				return hr;
			}
			if( retainedLease != INVALID_HANDLE_VALUE )
				JobWorkspace::releaseLease( retainedLease );
			retainedLease = lease;
			retainedWorkspace = workspacePath;

			std::vector<Chunking::ChunkResult> results( plan.size() );
			std::size_t reused = 0, completed = 0;
			int selectedDevice = settings.baseOptions.device;

			for( std::size_t index = 0; index < plan.size(); ++index )
			{
				if( cancel.load( std::memory_order_acquire ) )
				{
					stopped = true;
					break;
				}

				char stemBuffer[ 32 ]{};
				if( std::snprintf( stemBuffer, sizeof( stemBuffer ), "chunk-%04zu", index ) <= 0 )
				{
					skipReason = L"A temporary chunk filename could not be created.";
					return E_FAIL;
				}
				const std::string stem( stemBuffer );
				const std::string waveName = stem + ".wav";
				const std::wstring waveNameWide( waveName.begin(), waveName.end() );
				const std::wstring chunkWavePath = workingDirectory + waveNameWide;

				auto& checkpoint = active.chunks[ index ];
				std::vector<VulkanCli::Cue> localCues;
				bool loadedSaved = false;
				if( checkpoint.complete )
				{
					const std::wstring savedPath = workspacePath + L"\\" +
						std::wstring( checkpoint.resultFile.begin(), checkpoint.resultFile.end() );
					std::string savedData;
					if( SUCCEEDED( readWholeFile( savedPath, savedData ) ) )
					{
						if( settings.gguf )
						{
							VulkanChunkResult::GgufJsonlBatch savedBatch;
							if( savedBatch.parseData( savedData, waveName ) )
							{
								localCues = savedBatch.takeCues();
								loadedSaved = true;
							}
						}
						else
							loadedSaved = VulkanChunkResult::parseSrtResult( savedData, localCues );
					}
					if( !loadedSaved )
					{
						checkpoint.complete = false;
						checkpoint.resultFile.clear();
						checkpoint.resultSha256.clear();
						hr = JournalStore::saveAtomic( journalPath, active );
						if( FAILED( hr ) )
						{
							skipReason = L"A damaged checkpoint could not be reset.";
							return hr;
						}
					}
				}

				if( loadedSaved )
				{
					results[ index ].successful = true;
					for( const auto& cue : localCues )
						results[ index ].cues.push_back( { cue.begin, cue.end, cue.text } );
					++reused;
					++completed;
					progress( 0.1 + 0.9 * static_cast<double>( index + 1 ) / plan.size() );
					continue;
				}

				const auto& range = plan[ index ];
				hr = WavChunk::writeSlice( settings.wavPath, chunkWavePath,
					range.inputBeginTicks / WavChunk::ticksPerSampleFrame,
					range.inputEndTicks / WavChunk::ticksPerSampleFrame );
				if( FAILED( hr ) )
				{
					skipReason = L"The WAV slice for chunk " + std::to_wstring( index + 1 ) +
						L" could not be created (0x" + std::to_wstring( static_cast<unsigned>( hr ) ) + L").";
					return hr;
				}

				VulkanCli::Options options = settings.baseOptions;
				options.input = waveNameWide;
				options.outputPrefix = std::wstring( stem.begin(), stem.end() );
				options.device = selectedDevice;
				if( settings.gguf )
				{
					options.batchList = options.outputPrefix + L".list";
					const std::string line = waveName + "\n";
					hr = writeNewFile( workingDirectory + options.batchList, line );
					if( FAILED( hr ) )
					{
						skipReason = L"The GGUF chunk input list could not be created or written.";
						return hr;
					}
				}

				DWORD exitCode = 0;
				HRESULT runHr = S_OK;
				VulkanProcessOutput::ProcessOutput processOutput;
				for( int attempt = 0; attempt < 2; ++attempt )
				{
					processOutput.resetAttempt();
					exitCode = 0;
					const std::wstring command = settings.gguf
						? VulkanCli::batchCommand( options ) : VulkanCli::buildCommandLine( options );
					runHr = runProcess( command, workingDirectory, options, settings.gguf,
						cancel, exitCode,
						[&]( const std::string& line )
						{
							return processOutput.consumeLine(
								line, settings.gguf, waveName, index, plan.size(), attempt, selectedDevice,
								[&] { stage( 1 ); },
								[&]( double value ) { progress( value ); } );
						} );
					if( runHr == S_FALSE && processOutput.betterDevice >= 0 &&
						!cancel.load( std::memory_order_relaxed ) )
					{
						selectedDevice = processOutput.betterDevice;
						options.device = selectedDevice;
						continue;
					}
					break;
				}

				if( cancel.load( std::memory_order_acquire ) )
				{
					stopped = true;
					break;
				}
				if( FAILED( runHr ) || runHr == S_FALSE || exitCode != 0 )
				{
					skipReason = L"Vulkan chunk " + std::to_wstring( index + 1 ) +
						L" failed (process result 0x" +
						std::to_wstring( static_cast<unsigned>( runHr ) ) +
						L", exit code " + std::to_wstring( static_cast<unsigned>( exitCode ) ) + L").";
					if( !processOutput.tail.empty() )
					{
						const std::string& line = processOutput.tail.back();
						const int required = line.empty() ? 0 :
							MultiByteToWideChar( CP_UTF8, 0, line.data(), static_cast<int>( line.size() ), nullptr, 0 );
						if( required > 0 )
						{
							std::wstring wide( static_cast<std::size_t>( required ), L'\0' );
							MultiByteToWideChar( CP_UTF8, 0, line.data(), static_cast<int>( line.size() ),
								wide.data(), required );
							skipReason += L" ";
							skipReason += wide;
						}
					}
					return FAILED( runHr ) ? runHr : ( runHr == S_FALSE ? E_ABORT : E_FAIL );
				}

				if( settings.gguf )
				{
					if( !processOutput.batch.complete( true ) )
					{
						skipReason = L"Vulkan chunk " + std::to_wstring( index + 1 ) +
							L" returned incomplete GGUF batch data.";
						return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
					}
					localCues = processOutput.batch.takeCues();
				}
				else
				{
					const std::wstring resultPath = workingDirectory + options.outputPrefix + L".srt";
					const HRESULT resultHr = readWholeFile( resultPath, processOutput.resultData );
					if( FAILED( resultHr ) )
					{
						skipReason = L"The SRT result for Vulkan chunk " +
							std::to_wstring( index + 1 ) + L" is missing.";
						return resultHr;
					}
					if( !VulkanChunkResult::parseSrtResult( processOutput.resultData, localCues ) )
					{
						skipReason = L"The SRT result for Vulkan chunk " +
							std::to_wstring( index + 1 ) + L" was invalid.";
						return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
					}
				}

				const std::string checkpointName = stem + ( settings.gguf ? ".jsonl" : ".srt" );
				std::string checkpointHash;
				hr = JobWorkspace::writeCheckpointAtomic(
					workspacePath, checkpointName, processOutput.resultData, checkpointHash );
				if( FAILED( hr ) )
				{
					skipReason = L"A completed Vulkan chunk could not be saved to the resume workspace.";
					return hr;
				}
				checkpoint.complete = true;
				checkpoint.resultFile = checkpointName;
				checkpoint.resultSha256 = std::move( checkpointHash );
				hr = JournalStore::saveAtomic( journalPath, active );
				if( FAILED( hr ) )
				{
					skipReason = L"The resume journal could not be updated after a completed chunk.";
					return hr;
				}

				results[ index ].successful = true;
				for( const auto& cue : localCues )
					results[ index ].cues.push_back( { cue.begin, cue.end, cue.text } );
				++completed;
				progress( 0.1 + 0.9 * static_cast<double>( index + 1 ) / plan.size() );
			}

			if( stopped )
			{
				notes = L"Stopped after " + std::to_wstring( completed ) + L" of " +
					std::to_wstring( plan.size() ) + L" chunks; " +
					std::to_wstring( completed ) + L" completed chunk(s) are saved for resume.";
				return S_OK;
			}

			const auto merged = Chunking::merge( plan, results, durationTicks );
			if( !merged.complete )
			{
				skipReason = L"The saved Vulkan chunks could not be merged safely.";
				return HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
			}
			mergedCues.clear();
			mergedCues.reserve( merged.cues.size() );
			for( const auto& cue : merged.cues )
				mergedCues.push_back( { cue.begin, cue.end, cue.text } );

			notes = L"Long recording processed in " + std::to_wstring( plan.size() ) +
				L" chunks (" + std::to_wstring( reused ) +
				L" reused from the resume journal).";
			progress( 0.99 );
			return S_OK;
		}
		catch( const std::bad_alloc& )
		{
			skipReason = L"Not enough memory to process and save long-recording chunks.";
			return E_OUTOFMEMORY;
		}
		catch( ... )
		{
			skipReason = L"An unexpected error interrupted long-recording chunk processing.";
			return E_FAIL;
		}
	}
} }
