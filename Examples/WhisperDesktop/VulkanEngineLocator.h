#pragma once
#include <string>

namespace WhisperDesktop { namespace VulkanEngineLocator
{
	struct EngineLocation
	{
		const wchar_t* executableRelativePath;
		const char* manifestRelativePath;
	};

	inline EngineLocation locationFor( bool gguf ) noexcept
	{
		return gguf
			? EngineLocation{ L"gguf-vulkan\\transcribe-cli.exe", "gguf-vulkan/transcribe-cli.exe" }
			: EngineLocation{ L"vulkan\\whisper-cli.exe", "vulkan/whisper-cli.exe" };
	}

	inline std::wstring combineApplicationPath(
		const std::wstring& applicationDirectory, const wchar_t* relativePath )
	{
		std::wstring result = applicationDirectory;
		if( !result.empty() && result.back() != L'\\' && result.back() != L'/' )
			result += L'\\';
		result += relativePath;
		return result;
	}

	// Selects an engine path and applies its integrity check in a deterministic order.
	// Callbacks keep this policy portable; the Windows wrapper supplies file/hash operations.
	template<class Exists, class Verify>
	inline bool findInDirectoryWithProbe(
		const std::wstring& applicationDirectory, bool gguf,
		std::wstring& executablePath, std::wstring& verificationReason,
		Exists&& exists, Verify&& verify )
	{
		verificationReason.clear();
		if( applicationDirectory.empty() )
			return false;

		const EngineLocation location = locationFor( gguf );
		executablePath = combineApplicationPath( applicationDirectory, location.executableRelativePath );
		if( !exists( executablePath ) )
			return false;
		if( !verify( applicationDirectory, executablePath,
			std::string( location.manifestRelativePath ), verificationReason ) )
			return false;
		return true;
	}
} }
