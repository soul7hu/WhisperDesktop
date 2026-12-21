#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include "VulkanEngineLocator.h"
#include "WindowsEngineManifest.h"

namespace WhisperDesktop { namespace WindowsVulkanEngineLocator
{
	inline bool findInDirectory(
		const std::wstring& applicationDirectory, bool gguf,
		std::wstring& executablePath, std::wstring& verificationReason )
	{
		return VulkanEngineLocator::findInDirectoryWithProbe(
			applicationDirectory, gguf, executablePath, verificationReason,
			[]( const std::wstring& path )
			{
				return GetFileAttributesW( path.c_str() ) != INVALID_FILE_ATTRIBUTES;
			},
			[]( const std::wstring& directory, const std::wstring& executable,
				const std::string& relativePath, std::wstring& reason )
			{
				return WindowsEngineManifest::verifyOptionalEngine(
					directory, executable, relativePath, reason );
			} );
	}
} }
