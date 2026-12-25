#pragma once
#include <cstddef>
#include <string>

namespace WhisperDesktop
{
	inline constexpr std::size_t maxQueueDropFiles = 100;

	inline bool isSupportedQueueDropMediaPath( const std::wstring& path ) noexcept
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
}
