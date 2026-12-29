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
#include "JobWorkspace.h"
#include "TranscribeCudaEngine.h"
#include "VadPlan.h"
#include "WavChunk.h"
#include "WindowsFileHash.h"
#include "WindowsShortPath.h"

namespace WhisperDesktop::TranscribeCudaChunkRunner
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
		std::wstring executablePath, workingDirectory, dllSearchPath;
		TranscribeCudaCli::Options baseOptions;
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
		if( !GetFileSizeEx( file, &size ) )
		{
			const DWORD error = GetLastError(); CloseHandle( file );
			return HRESULT_FROM_WIN32( error );
		}
		if( size.QuadPart < 0 || size.QuadPart > 64LL * 1024LL * 1024LL )
			{ CloseHandle( file ); return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE ); }
		try { content.resize( static_cast<std::size_t>( size.QuadPart ) ); }
		catch( ... ) { CloseHandle( file ); return E_OUTOFMEMORY; }
		std::size_t offset = 0;
		while( offset < content.size() )
		{
			DWORD read = 0;
			const DWORD requested = static_cast<DWORD>( (std::min)( content.size() - offset,
				static_cast<std::size_t>( (std::numeric_limits<DWORD>::max)() ) ) );
			if( !ReadFile( file, content.data() + offset, requested, &read, nullptr ) )
			{
				const HRESULT hr = HRESULT_FROM_WIN32( GetLastError() ); CloseHandle( file ); content.clear();
				return hr;
			}
			if( read == 0 ) { CloseHandle( file ); content.clear(); return HRESULT_FROM_WIN32( ERROR_HANDLE_EOF ); }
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

	inline HRESULT writeBatchList( const std::wstring& path, const std::string& entry )
	{
		if( entry.empty() || entry.find_first_of( "\\/:\r\n" ) != std::string::npos || entry.find( ".." ) != std::string::npos )
			return E_INVALIDARG;
		HANDLE file = CreateFileW( path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
			FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr );
		if( file == INVALID_HANDLE_VALUE ) return HRESULT_FROM_WIN32( GetLastError() );
		const std::string data = entry + "\r\n";
		DWORD written = 0;
		const BOOL ok = WriteFile( file, data.data(), static_cast<DWORD>( data.size() ), &written, nullptr );
		DWORD error = ERROR_SUCCESS;
		if( !ok ) error = GetLastError();
		else if( written != static_cast<DWORD>( data.size() ) ) error = ERROR_WRITE_FAULT;
		else if( !FlushFileBuffers( file ) ) error = GetLastError();
		CloseHandle( file );
		return error == ERROR_SUCCESS ? S_OK : HRESULT_FROM_WIN32( error );
	}

	inline void appendDiagnostic( std::string& tail, const std::string& value )
	{
		if( value.empty() ) return;
		if( !tail.empty() ) tail.push_back( '\n' );
		tail += value.size() > 2048 ? value.substr( value.size() - 2048 ) : value;
		if( tail.size() > 8192 )
		{
			const std::size_t remove = tail.size() - 8192;
			const std::size_t next = tail.find( '\n', remove );
			tail.erase( 0, next == std::string::npos ? remove : next + 1 );
		}
	}

	// GGUF CUDA has its own JSONL/checkpoint path. It never uses VulkanCli or the
	// classic whisper.cpp SRT parser, and its journal identity is device/runtime-specific.
	template<class StageCallback, class ProgressCallback>
	HRESULT run( const Request& settings, const CancellationToken& cancellation,
		Session& session, const TranscribeCudaEngine::Services& processServices,
		std::vector<TranscriptModel::Cue>& mergedCues, std::wstring& notes,
		std::wstring& skipReason, std::string& diagnosticTail, bool& stopped,
		StageCallback&& stage, ProgressCallback&& progress )
	{
		stopped = false; notes.clear(); skipReason.clear(); diagnosticTail.clear(); mergedCues.clear();
		try
		{
			if( settings.backendFingerprint.empty() )
			{
				skipReason = L"The GGUF CUDA chunk request has no authenticated engine/runtime/device fingerprint.";
				return E_INVALIDARG;
			}
			std::uint64_t totalFrames = 0, durationTicks = 0;
			HRESULT hr = WavChunk::inspect( settings.wavPath, totalFrames, durationTicks );
			if( FAILED( hr ) ) { skipReason = L"The prepared GGUF CUDA WAV could not be inspected for chunk processing."; return hr; }
			if( settings.maximumChunkTicks == 0 || settings.overlapTicks >= settings.maximumChunkTicks )
				{ skipReason = L"The configured GGUF CUDA chunk limits are invalid."; return E_INVALIDARG; }
			if( durationTicks <= settings.maximumChunkTicks )
				{ skipReason = L"The prepared audio does not require long-recording GGUF CUDA chunk processing."; return S_FALSE; }
			const auto plan = Chunking::makePlan( durationTicks, settings.maximumChunkTicks, settings.overlapTicks );
			if( plan.size() < 2 || !Chunking::validPlan( plan, durationTicks ) )
				{ skipReason = L"A safe GGUF CUDA long-recording chunk plan could not be created."; return S_FALSE; }

			auto fingerprint = []( const std::wstring& path, Journal::FileFingerprint& value ) -> HRESULT
			{
				HRESULT local = JobWorkspace::fingerprint( path, value );
				return FAILED( local ) ? local : WindowsFileHash::sha256File( path, value.sha256 );
			};
			Journal::Record request;
			request.jobId = settings.jobId;
			request.engine = EngineKind::TranscribeCppCuda;
			hr = fingerprint( settings.sourcePath, request.input );
			if( FAILED( hr ) ) { skipReason = L"The source recording could not be fingerprinted for GGUF CUDA resume."; return hr; }
			hr = fingerprint( settings.modelPath, request.model );
			if( FAILED( hr ) ) { skipReason = L"The GGUF model could not be fingerprinted for CUDA resume."; return hr; }
			hr = WindowsFileHash::toUtf8( settings.finalOutputPath, request.outputPath );
			if( FAILED( hr ) || request.outputPath.empty() )
				{ skipReason = L"The final output path is unavailable for GGUF CUDA resume."; return FAILED( hr ) ? hr : E_INVALIDARG; }
			request.language = settings.baseOptions.language;
			request.translate = settings.baseOptions.translate;
			std::string executableHash;
			hr = WindowsFileHash::sha256File( settings.executablePath, executableHash );
			if( FAILED( hr ) ) { skipReason = L"The transcribe-cli executable could not be fingerprinted for resume."; return hr; }
			const bool standardPolicy = settings.maximumChunkTicks == Chunking::defaultChunkTicks &&
				settings.overlapTicks == Chunking::defaultOverlapTicks;
			const std::string policy = standardPolicy ? "45m-5m-v1" : "custom-" +
				std::to_string( settings.maximumChunkTicks ) + "-" + std::to_string( settings.overlapTicks );
			request.profile = "format=gguf;chunk-policy=" + policy +
				";engine-sha256=" + executableHash + ";backend=transcribe-cuda;backend-fingerprint=" +
				settings.backendFingerprint + ";threads=" + std::to_string( settings.baseOptions.threads ) +
				";device=" + std::to_string( settings.baseOptions.device ) +
				";language=" + settings.baseOptions.language +
				";translate=" + ( settings.baseOptions.translate ? "1" : "0" ) +
				";vad=" + ( settings.vadEnabled ? "1" : "0" ) +
				";output-format=" + std::to_string( settings.outputFormat );
			if( settings.vadEnabled )
			{
				Journal::FileFingerprint vad;
				hr = fingerprint( settings.vadModelPath, vad );
				if( FAILED( hr ) ) { skipReason = L"The bundled Silero VAD model could not be fingerprinted for GGUF CUDA resume."; return hr; }
				request.profile += ";vad-model=" + vad.path + ";vad-sha256=" + vad.sha256;
			}
			for( const auto& item : settings.vadPlan )
			{
				request.profile += ";vad-range=" + std::to_string( item.source ) + "," +
					std::to_string( item.packed ) + "," + std::to_string( item.length );
				if( request.profile.size() > 2u * 1024u * 1024u )
					{ skipReason = L"The GGUF CUDA VAD timeline is too large to record for resume."; return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE ); }
			}
			for( const auto& chunk : plan ) request.chunks.push_back( { chunk, false, {}, {} } );

			const std::wstring workingDirectory = withTrailingSeparator( settings.workingDirectory );
			std::wstring workspacePath, journalPath;
			Journal::Record active;
			HANDLE lease = INVALID_HANDLE_VALUE;
			hr = JobWorkspace::prepare( std::move( request ), workspacePath, journalPath, active, lease );
			if( FAILED( hr ) ) { skipReason = L"A persistent GGUF CUDA resume workspace could not be prepared."; return hr; }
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
					{ skipReason = L"A GGUF CUDA chunk filename could not be created."; return E_FAIL; }
				const std::string stem( stemBuffer );
				const std::string chunkName = stem + ".wav";
				const std::wstring chunkWavePath = workingDirectory + std::wstring( chunkName.begin(), chunkName.end() );
				auto& checkpoint = active.chunks[index];
				std::vector<TranscriptModel::Cue> localCues;
				bool loadedSaved = false;
				if( checkpoint.complete )
				{
					const std::wstring savedPath = workspacePath + L"\\" + std::wstring( checkpoint.resultFile.begin(), checkpoint.resultFile.end() );
					std::string savedData;
					if( SUCCEEDED( readWholeFile( savedPath, savedData ) ) )
					{
						TranscribeCudaCli::Batch saved;
						std::string savedHash;
						loadedSaved = !checkpoint.resultSha256.empty() &&
							SUCCEEDED( WindowsFileHash::sha256File( savedPath, savedHash ) ) &&
							savedHash == checkpoint.resultSha256 &&
							saved.parseData( savedData, chunkName, true ) && !saved.partial;
						if( loadedSaved ) localCues = std::move( saved.cues );
					}
					if( !loadedSaved )
					{
						checkpoint.complete = false; checkpoint.resultFile.clear(); checkpoint.resultSha256.clear();
						hr = JournalStore::saveAtomic( journalPath, active );
						if( FAILED( hr ) ) { skipReason = L"A damaged GGUF CUDA checkpoint could not be reset."; return hr; }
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
				if( FAILED( hr ) ) { skipReason = L"The WAV slice for GGUF CUDA chunk " + std::to_wstring( index + 1 ) + L" could not be created."; return hr; }

				const std::wstring batchListPath = workingDirectory + std::wstring( stem.begin(), stem.end() ) + L".list";
				hr = writeBatchList( batchListPath, chunkName );
				if( FAILED( hr ) ) { skipReason = L"The batch list for GGUF CUDA chunk " + std::to_wstring( index + 1 ) + L" could not be written."; return hr; }
				std::wstring batchListArgument;
				if( !WindowsShortPath::toShortAnsiPath( batchListPath, batchListArgument ) )
					{ skipReason = L"A usable ASCII short path is unavailable for the GGUF CUDA batch list."; return HRESULT_FROM_WIN32( ERROR_INVALID_NAME ); }

				TranscribeCudaEngine::Request processRequest;
				processRequest.options = settings.baseOptions;
				processRequest.options.batchList = batchListArgument;
				processRequest.workingDirectory = workingDirectory;
				processRequest.dllSearchPath = settings.dllSearchPath;
				processRequest.expectedFile = chunkName;
				processRequest.allowEmptySegments = true;
				TranscribeCudaEngine::Services chunkProcessServices = processServices;
				chunkProcessServices.onProgress = []( double ) {};
				const TranscribeCudaEngine::Result process = TranscribeCudaEngine::run(
					processRequest, cancellation, chunkProcessServices );
				appendDiagnostic( diagnosticTail, process.diagnosticTail );
				appendDiagnostic( diagnosticTail, process.statusMessage );
				if( cancellation.requested() || process.cancelled ) { stopped = true; break; }
				if( process.partial || process.outputCode == S_FALSE )
				{
					skipReason = L"GGUF CUDA chunk " + std::to_wstring( index + 1 ) +
						L" returned a partial transcript; no partial chunk was checkpointed or published.";
					return S_FALSE;
				}
				if( process.processCode != S_OK || process.exitCode != 0 || FAILED( static_cast<HRESULT>( process.outputCode ) ) )
				{
					skipReason = L"GGUF CUDA chunk " + std::to_wstring( index + 1 ) + L" exited unsuccessfully or violated JSONL output validation.";
					return FAILED( static_cast<HRESULT>( process.processCode ) ) ? static_cast<HRESULT>( process.processCode ) :
						FAILED( static_cast<HRESULT>( process.outputCode ) ) ? static_cast<HRESULT>( process.outputCode ) : E_FAIL;
				}
				TranscribeCudaCli::Batch verified;
				if( !verified.parseData( process.jsonlOutput, chunkName, true ) || verified.partial )
					{ skipReason = L"GGUF CUDA chunk JSONL could not be revalidated before checkpointing."; return HRESULT_FROM_WIN32( ERROR_INVALID_DATA ); }

				const std::string checkpointName = stem + ".jsonl";
				std::string checkpointHash;
				hr = JobWorkspace::writeCheckpointAtomic( workspacePath, checkpointName, process.jsonlOutput, checkpointHash );
				if( FAILED( hr ) ) { skipReason = L"A completed GGUF CUDA chunk could not be saved to the resume workspace."; return hr; }
				checkpoint.complete = true;
				checkpoint.resultFile = checkpointName;
				checkpoint.resultSha256 = std::move( checkpointHash );
				hr = JournalStore::saveAtomic( journalPath, active );
				if( FAILED( hr ) ) { skipReason = L"The GGUF CUDA resume journal could not be updated after a completed chunk."; return hr; }
				results[index].successful = true;
				for( const auto& cue : verified.cues ) results[index].cues.push_back( { cue.begin, cue.end, cue.text } );
				++completed;
				stage( 1 );
				progress( 0.1 + 0.9 * static_cast<double>( index + 1 ) / plan.size() );
			}
			if( stopped )
			{
				notes = L"Stopped after " + std::to_wstring( completed ) + L" of " + std::to_wstring( plan.size() ) +
					L" GGUF CUDA chunks; completed chunks are saved for resume.";
				return S_OK;
			}
			const auto merged = Chunking::merge( plan, results, durationTicks );
			if( !merged.complete ) { skipReason = L"The completed GGUF CUDA chunks could not be merged into a valid transcript."; return HRESULT_FROM_WIN32( ERROR_INVALID_DATA ); }
			for( const auto& cue : merged.cues ) mergedCues.push_back( { cue.begin, cue.end, cue.text } );
			notes = L"GGUF CUDA chunks completed: " + std::to_wstring( completed ) +
				L"; resumed from saved chunks: " + std::to_wstring( reused ) + L".";
			return S_OK;
		}
		catch( const std::bad_alloc& ) { skipReason = L"GGUF CUDA chunk processing ran out of memory."; return E_OUTOFMEMORY; }
		catch( ... ) { skipReason = L"GGUF CUDA chunk processing failed unexpectedly."; return E_FAIL; }
	}
}
