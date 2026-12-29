#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include "EngineBinaryLocator.h"
#include "WindowsEngineManifest.h"
namespace WhisperDesktop { namespace WindowsEngineBinaryLocator
{
	inline bool findInDirectories(const std::wstring& applicationDirectory,
		const std::wstring& externalEngineDirectory,
		EngineBackend::EngineFamily engine, EngineBackend::ComputeBackend backend,
		EngineBackend::TargetPlatform platform, std::wstring& executablePath,
		std::wstring& verificationReason)
	{
		return EngineBinaryLocator::findInDirectoriesWithProbe(applicationDirectory,externalEngineDirectory,
			engine,backend,platform,executablePath,verificationReason,
			[](const std::wstring& path){const DWORD a=GetFileAttributesW(path.c_str());
				return a!=INVALID_FILE_ATTRIBUTES && (a&FILE_ATTRIBUTE_DIRECTORY)==0;},
			[](const std::wstring& directory,const std::wstring& executable,
				const std::string& relativePath,std::wstring& reason){
				return WindowsEngineManifest::verifyOptionalEngine(directory,executable,relativePath,reason);});
	}

	inline bool findInDirectory(const std::wstring& applicationDirectory,
		EngineBackend::EngineFamily engine, EngineBackend::ComputeBackend backend,
		EngineBackend::TargetPlatform platform, std::wstring& executablePath,
		std::wstring& verificationReason)
	{
		return findInDirectories(applicationDirectory,std::wstring{},engine,backend,platform,
			executablePath,verificationReason);
	}
} }
