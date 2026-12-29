#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "ChunkPlan.h"
#include "CudaEngineProcess.h"
#include "JobWorkspace.h"
#include "VadPlan.h"
#include "WavChunk.h"
#include "WindowsFileHash.h"

namespace WhisperDesktop::CudaChunkRunner
{
	struct Session
	{
		HANDLE lease = INVALID_HANDLE_VALUE;
		std::wstring directory;
		Session() = default;
		Session( const Session& ) = delete;
		Session& operator=( const Session& ) = delete;
		~Session() { releaseResources( false ); }
		void releaseResources( bool transcriptPublished ) noexcept
		{
			JobWorkspace::releaseLease( lease );
			if( transcriptPublished && !directory.empty() )
				JobWorkspace::cleanupCompletedWorkspace( directory );
			directory.clear();
		}
	};

	struct Request
	{
		std::wstring wavPath, sourcePath, modelPath, finalOutputPath, vadModelPath;
		std::wstring executablePath, workingDirectory;
		std::wstring dllSearchPath;
		CudaCli::Options baseOptions;
		std::vector<VadPlan::Chunk> vadPlan;
		std::string backendFingerprint;
		bool vadEnabled = false;
		int outputFormat = 0;
		std::uint64_t jobId = 0;
		std::uint64_t maximumChunkTicks = Chunking::defaultChunkTicks;
		std::uint64_t overlapTicks = Chunking::defaultOverlapTicks;
	};

	inline HRESULT readWholeFile( const std::wstring& path, std::string& content )
	{
		content.clear();
		HANDLE file = CreateFileW( path.c_str(), GENERIC_READ, FILE_SHARE_READ,
			nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr );
		if( file == INVALID_HANDLE_VALUE ) return HRESULT_FROM_WIN32( GetLastError() );
		LARGE_INTEGER size{};
		if( !GetFileSizeEx( file, &size ) || size.QuadPart < 0 || size.QuadPart > 64LL * 1024LL * 1024LL )
		{
			const DWORD error = GetLastError(); CloseHandle( file );
			return HRESULT_FROM_WIN32( error == ERROR_SUCCESS ? ERROR_FILE_TOO_LARGE : error );
		}
		try { content.resize( static_cast<std::size_t>( size.QuadPart ) ); }
		catch( ... ) { CloseHandle( file ); return E_OUTOFMEMORY; }
		std::size_t offset = 0;
		while( offset < content.size() )
		{
			DWORD read = 0;
			const DWORD requested = static_cast<DWORD>( (std::min)( content.size() - offset,
				static_cast<std::size_t>( (std::numeric_limits<DWORD>::max)() ) ) );
			if( !ReadFile( file, content.data() + offset, requested, &read, nullptr ) || read == 0 )
			{
				const HRESULT hr = HRESULT_FROM_WIN32( GetLastError() ); CloseHandle( file ); content.clear();
				return FAILED( hr ) ? hr : HRESULT_FROM_WIN32( ERROR_HANDLE_EOF );
			}
			offset += read;
		}
		CloseHandle( file );
		return S_OK;
	}

	inline std::wstring withTrailingSeparator( std::wstring value )
	{
		if( !value.empty() && value.back() != L'\\' && value.back() != L'/' ) value.push_back( L'\\' );
		return value;
	}

	// This is the classic-CUDA-only chunk/checkpoint path. It never uses VulkanCli,
	// Vulkan device log parsing, GGUF batch parsing or automatic device substitution.
	template<class StageCallback, class ProgressCallback>
	HRESULT run( const Request& settings, const CancellationToken& cancellation,
		Session& session, const CudaEngineProcess::Services& processServices,
		std::vector<TranscriptModel::Cue>& mergedCues, std::wstring& notes,
		std::wstring& skipReason, bool& stopped, StageCallback&& stage,
		ProgressCallback&& progress )
	{
		stopped = false; notes.clear(); skipReason.clear(); mergedCues.clear();
		try
		{
			if( settings.backendFingerprint.empty() )
			{
				skipReason = L"The CUDA chunk request has no authenticated engine/runtime/device fingerprint.";
				return E_INVALIDARG;
			}
			std::uint64_t totalFrames = 0, durationTicks = 0;
			HRESULT hr = WavChunk::inspect( settings.wavPath, totalFrames, durationTicks );
			if( FAILED( hr ) ) { skipReason = L"The prepared CUDA WAV could not be inspected for chunk processing."; return hr; }
			if( settings.maximumChunkTicks == 0 || settings.overlapTicks >= settings.maximumChunkTicks )
				{ skipReason = L"The configured CUDA chunk limits are invalid."; return E_INVALIDARG; }
			if( durationTicks <= settings.maximumChunkTicks )
				{ skipReason = L"The prepared audio does not require long-recording chunk processing."; return S_FALSE; }
			const auto plan = Chunking::makePlan( durationTicks, settings.maximumChunkTicks, settings.overlapTicks );
			if( plan.size() < 2 || !Chunking::validPlan( plan, durationTicks ) )
				{ skipReason = L"A safe CUDA long-recording chunk plan could not be created."; return S_FALSE; }

			auto fingerprint = []( const std::wstring& path, Journal::FileFingerprint& value ) -> HRESULT
			{
				HRESULT local = JobWorkspace::fingerprint( path, value );
				return FAILED( local ) ? local : WindowsFileHash::sha256File( path, value.sha256 );
			};
			Journal::Record request;
			request.jobId = settings.jobId;
			request.engine = EngineKind::WhisperCppCuda;
			hr = fingerprint( settings.sourcePath, request.input );
			if( FAILED( hr ) ) { skipReason = L"The source recording could not be fingerprinted for CUDA resume."; return hr; }
			hr = fingerprint( settings.modelPath, request.model );
			if( FAILED( hr ) ) { skipReason = L"The GGML model could not be fingerprinted for CUDA resume."; return hr; }
			hr = WindowsFileHash::toUtf8( settings.finalOutputPath, request.outputPath );
			if( FAILED( hr ) || request.outputPath.empty() )
				{ skipReason = L"The final output path is unavailable for CUDA resume."; return FAILED( hr ) ? hr : E_INVALIDARG; }
			request.language = settings.baseOptions.language;
			request.translate = settings.baseOptions.translate;
			std::string executableHash;
			hr = WindowsFileHash::sha256File( settings.executablePath, executableHash );
			if( FAILED( hr ) ) { skipReason = L"The CUDA executable could not be fingerprinted for resume."; return hr; }
			const bool standardPolicy = settings.maximumChunkTicks == Chunking::defaultChunkTicks &&
				settings.overlapTicks == Chunking::defaultOverlapTicks;
			const std::string policy = standardPolicy ? "45m-5m-v1" : "custom-" +
				std::to_string( settings.maximumChunkTicks ) + "-" + std::to_string( settings.overlapTicks );
			request.profile = "format=ggml-bin;chunk-policy=" + policy +
				";engine-sha256=" + executableHash + ";backend=cuda;backend-fingerprint=" +
				settings.backendFingerprint + ";threads=" + std::to_string( settings.baseOptions.threads ) +
				";device=" + std::to_string( settings.baseOptions.device ) +
				";vad=" + ( settings.vadEnabled ? "1" : "0" ) +
				";output-format=" + std::to_string( settings.outputFormat );
			if( settings.vadEnabled )
			{
				Journal::FileFingerprint vad;
				hr = fingerprint( settings.vadModelPath, vad );
				if( FAILED( hr ) ) { skipReason = L"The bundled Silero VAD model could not be fingerprinted for CUDA resume."; return hr; }
				request.profile += ";vad-model=" + vad.path + ";vad-sha256=" + vad.sha256;
			}
			for( const auto& item : settings.vadPlan )
			{
				request.profile += ";vad-range=" + std::to_string( item.source ) + "," +
					std::to_string( item.packed ) + "," + std::to_string( item.length );
				if( request.profile.size() > 2u * 1024u * 1024u )
					{ skipReason = L"The CUDA VAD timeline is too large to record for resume."; return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE ); }
			}
			for( const auto& chunk : plan ) request.chunks.push_back( { chunk, false, {}, {} } );

			const std::wstring workingDirectory = withTrailingSeparator( settings.workingDirectory );
			std::wstring workspacePath, journalPath;
			Journal::Record active;
			HANDLE lease = INVALID_HANDLE_VALUE;
			hr = JobWorkspace::prepare( std::move( request ), workspacePath, journalPath, active, lease );
			if( FAILED( hr ) ) { skipReason = L"A persistent CUDA resume workspace could not be prepared."; return hr; }
			if( session.lease != INVALID_HANDLE_VALUE ) JobWorkspace::releaseLease( session.lease );
			session.lease = lease;
			session.directory = workspacePath;

			std::vector<Chunking::ChunkResult> results( plan.size() );
			std::size_t reused = 0, completed = 0;
			for( std::size_t index = 0; index < plan.size(); ++index )
			{
				if( cancellation.requested() ) { stopped = true; break; }
				char stemBuffer[32]{};
				if( std::snprintf( stemBuffer, sizeof( stemBuffer ), "chunk-%04zu", index ) <= 0 )
					{ skipReason = L"A CUDA chunk filename could not be created."; return E_FAIL; }
				const std::string stem( stemBuffer );
				const std::wstring chunkWavePath = workingDirectory + std::wstring( stem.begin(), stem.end() ) + L".wav";
				auto& checkpoint = active.chunks[index];
				std::vector<TranscriptModel::Cue> localCues;
				bool loadedSaved = false;
				if( checkpoint.complete )
				{
					const std::wstring savedPath = workspacePath + L"\\" + std::wstring( checkpoint.resultFile.begin(), checkpoint.resultFile.end() );
					std::string savedData;
					std::string savedHash;
					if( !checkpoint.resultSha256.empty() &&
						SUCCEEDED( WindowsFileHash::sha256File( savedPath, savedHash ) ) &&
						savedHash == checkpoint.resultSha256 &&
						SUCCEEDED( readWholeFile( savedPath, savedData ) ) )
						loadedSaved = CudaCli::parseSrt( savedData, localCues );
					if( !loadedSaved )
					{
						checkpoint.complete = false; checkpoint.resultFile.clear(); checkpoint.resultSha256.clear();
						hr = JournalStore::saveAtomic( journalPath, active );
						if( FAILED( hr ) ) { skipReason = L"A damaged CUDA checkpoint could not be reset."; return hr; }
					}
				}
				if( loadedSaved )
				{
					results[index].successful = true;
					for( const auto& cue : localCues ) results[index].cues.push_back( { cue.begin, cue.end, cue.text } );
					++reused; ++completed;
					progress( 0.1 + 0.9 * static_cast<double>( index + 1 ) / plan.size() );
					continue;
				}

				const auto& range = plan[index];
				hr = WavChunk::writeSlice( settings.wavPath, chunkWavePath,
					range.inputBeginTicks / WavChunk::ticksPerSampleFrame,
					range.inputEndTicks / WavChunk::ticksPerSampleFrame );
				if( FAILED( hr ) ) { skipReason = L"The WAV slice for CUDA chunk " + std::to_wstring( index + 1 ) + L" could not be created."; return hr; }

				CudaEngineProcess::Request processRequest;
				processRequest.options = settings.baseOptions;
				processRequest.options.input = std::wstring( stem.begin(), stem.end() ) + L".wav";
				processRequest.options.outputPrefix = std::wstring( stem.begin(), stem.end() );
				processRequest.workingDirectory = workingDirectory;
				processRequest.dllSearchPath = settings.dllSearchPath;
				processRequest.outputPath = workingDirectory + processRequest.options.outputPrefix + L".srt";
				const CudaEngineProcess::Result process = CudaEngineProcess::run(
					processRequest, cancellation, processServices );
				if( cancellation.requested() || process.cancelled ) { stopped = true; break; }
				if( process.processCode == S_FALSE )
					{ skipReason = L"CUDA chunk process callback stopped without a cancellation request."; return E_ABORT; }
				if( FAILED( static_cast<HRESULT>( process.processCode ) ) || process.processCode != S_OK || process.exitCode != 0 )
					{ skipReason = L"CUDA chunk " + std::to_wstring( index + 1 ) + L" exited unsuccessfully (exit code " + std::to_wstring( process.exitCode ) + L")."; return FAILED( static_cast<HRESULT>( process.processCode ) ) ? static_cast<HRESULT>( process.processCode ) : E_FAIL; }
				if( FAILED( static_cast<HRESULT>( process.outputCode ) ) )
					{ skipReason = L"CUDA chunk " + std::to_wstring( index + 1 ) + L" returned invalid or unreadable SRT output."; return static_cast<HRESULT>( process.outputCode ); }

				const std::string checkpointName = stem + ".srt";
				std::string checkpointHash;
				hr = JobWorkspace::writeCheckpointAtomic( workspacePath, checkpointName, process.outputText, checkpointHash );
				if( FAILED( hr ) ) { skipReason = L"A completed CUDA chunk could not be saved to the resume workspace."; return hr; }
				checkpoint.complete = true;
				checkpoint.resultFile = checkpointName;
				checkpoint.resultSha256 = std::move( checkpointHash );
				hr = JournalStore::saveAtomic( journalPath, active );
				if( FAILED( hr ) ) { skipReason = L"The CUDA resume journal could not be updated after a completed chunk."; return hr; }
				results[index].successful = true;
				for( const auto& cue : process.cues ) results[index].cues.push_back( { cue.begin, cue.end, cue.text } );
				++completed;
				stage( 1 );
				progress( 0.1 + 0.9 * static_cast<double>( index + 1 ) / plan.size() );
			}
			if( stopped )
			{
				notes = L"Stopped after " + std::to_wstring( completed ) + L" of " + std::to_wstring( plan.size() ) +
					L" CUDA chunks; " + std::to_wstring( completed ) + L" completed chunk(s) are saved for resume.";
				return S_OK;
			}
			const auto merged = Chunking::merge( plan, results, durationTicks );
			if( !merged.complete ) { skipReason = L"The completed CUDA chunks could not be merged into a valid transcript."; return HRESULT_FROM_WIN32( ERROR_INVALID_DATA ); }
			for( const auto& cue : merged.cues ) mergedCues.push_back( { cue.begin, cue.end, cue.text } );
			notes = L"CUDA chunks completed: " + std::to_wstring( completed ) + L"; resumed from saved chunks: " + std::to_wstring( reused ) + L".";
			return S_OK;
		}
		catch( const std::bad_alloc& ) { skipReason = L"CUDA chunk processing ran out of memory."; return E_OUTOFMEMORY; }
		catch( ... ) { skipReason = L"CUDA chunk processing failed unexpectedly."; return E_FAIL; }
	}
}
