#pragma once
#include "JobQueue.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace WhisperDesktop
{
	inline constexpr std::size_t maxQueueDropFiles = 100;

	inline bool isSupportedQueueDropMediaPath( const std::wstring& path )
	{
		const auto separator = path.find_last_of( L"\\/" );
		const auto dot = path.find_last_of( L'.' );
		if( dot == std::wstring::npos || ( separator != std::wstring::npos && dot < separator ) )
			return false;
		std::wstring extension = path.substr( dot );
		for( auto& ch : extension )
			if( ch >= L'A' && ch <= L'Z' ) ch = static_cast<wchar_t>( ch - L'A' + L'a' );
		return extension == L".wav" || extension == L".wave" || extension == L".mp3" ||
			extension == L".flac" || extension == L".wma" || extension == L".mp4" ||
			extension == L".mpeg4" || extension == L".mkv" || extension == L".m4a";
	}

	// Batch output names follow each input's stem. The selected output path contributes
	// only its directory; when requested, the input's own directory is used instead.
	inline std::wstring makeQueueDropOutputPath(
		const std::wstring& inputPath, const std::wstring& outputBasePath,
		bool useInputFolder, const std::wstring& outputExtension )
	{
		if( inputPath.empty() || outputExtension.empty() )
			return {};
		const auto inputSeparator = inputPath.find_last_of( L"\\/" );
		const std::size_t inputNameStart = inputSeparator == std::wstring::npos ? 0 : inputSeparator + 1;
		const auto inputDot = inputPath.find_last_of( L'.' );
		const std::size_t inputNameEnd =
			inputDot != std::wstring::npos && inputDot > inputNameStart ? inputDot : inputPath.size();
		if( inputNameEnd <= inputNameStart )
			return {};
		const std::wstring stem = inputPath.substr( inputNameStart, inputNameEnd - inputNameStart );

		const std::wstring& directorySource = useInputFolder ? inputPath : outputBasePath;
		const auto directorySeparator = directorySource.find_last_of( L"\\/" );
		const std::wstring directory = directorySeparator == std::wstring::npos
			? std::wstring() : directorySource.substr( 0, directorySeparator + 1 );
		std::wstring extension = outputExtension;
		if( extension.front() != L'.' )
			extension.insert( extension.begin(), L'.' );
		return directory + stem + extension;
	}
	struct QueueDropBatchResult
	{
		std::size_t added = 0;
		std::size_t skipped = 0;
		std::wstring firstError;
	};

	// Apply the shared output-name reservation policy for a dropped batch. Path
	// normalization and filesystem access stay injectable so the policy remains
	// deterministic and portable-testable.
	template<class NormalizeOutputKey, class OutputExists, class Enqueue>
	QueueDropBatchResult enqueueQueueDropBatch(
		const std::vector<std::wstring>& inputPaths, const QueueJobSpec& baseRequest,
		const std::wstring& outputBasePath, bool useInputFolder,
		const std::wstring& outputExtension, const std::set<std::wstring>& alreadyReserved,
		NormalizeOutputKey&& normalizeOutputKey, OutputExists&& outputExists, Enqueue&& enqueue )
	{
		QueueDropBatchResult result;
		if( baseRequest.engineChoice == EngineChoice::CrispAsr )
		{
			result.skipped = inputPaths.size();
			result.firstError = L"CrispASR is not supported by the sequential queue.";
			return result;
		}
		std::set<std::wstring> reserved = alreadyReserved;
		for( const auto& inputPath : inputPaths )
		{
			if( !isSupportedQueueDropMediaPath( inputPath ) )
			{
				++result.skipped;
				continue;
			}
			QueueJobSpec request = baseRequest;
			request.inputPath = inputPath;
			request.replaceOutput = false;
			if( request.outputFormat == 0 )
			{
				if( enqueue( request ) ) ++result.added;
				else
				{
					++result.skipped;
					if( result.firstError.empty() ) result.firstError = L"A dropped file could not be added to the queue.";
				}
				continue;
			}

			const std::wstring baseOutput = makeQueueDropOutputPath(
				inputPath, outputBasePath, useInputFolder, outputExtension );
			if( baseOutput.empty() )
			{
				++result.skipped;
				if( result.firstError.empty() ) result.firstError = L"Could not derive an output filename for a dropped file.";
				continue;
			}
			bool queued = false;
			bool normalizationFailed = false;
			for( unsigned suffix = 0; suffix <= 10000; ++suffix )
			{
				const std::wstring candidate = suffix == 0
					? baseOutput : withNumberedSuffix( baseOutput, suffix );
				std::wstring key;
				if( !normalizeOutputKey( candidate, key ) )
				{
					normalizationFailed = true;
					break;
				}
				if( outputExists( candidate ) || reserved.find( key ) != reserved.end() )
					continue;
				request.outputPath = candidate;
				request.outputPathKey = key;
				if( enqueue( request ) )
				{
					reserved.insert( key );
					queued = true;
					break;
				}
			}
			if( queued ) ++result.added;
			else
			{
				++result.skipped;
				if( result.firstError.empty() )
					result.firstError = normalizationFailed
						? L"Unable to normalize a dropped file's output path."
						: L"Could not reserve a unique output filename for one of the dropped files.";
			}
		}
		return result;
	}

}
