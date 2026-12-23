#pragma once
#include <string>
#include "EngineBinaryIdentity.h"
namespace WhisperDesktop { namespace EngineBinaryLocator
{
	template<class Exists, class Verify>
	inline bool findInDirectoryWithProbe(const std::wstring& applicationDirectory,
		EngineBackend::EngineFamily engine, EngineBackend::ComputeBackend backend,
		EngineBackend::TargetPlatform platform, std::wstring& executablePath,
		std::wstring& verificationReason, Exists&& exists, Verify&& verify)
	{
		verificationReason.clear();
		if(applicationDirectory.empty()) return false;
		const EngineBinaryIdentity::Identity identity = EngineBinaryIdentity::resolve(engine, backend, platform);
		if(!identity.packaged())
		{
			executablePath.clear();
			if(identity.availability == EngineBinaryIdentity::Availability::Planned)
				verificationReason = L"this engine/backend is planned but is not included in this package";
			else if(identity.availability == EngineBinaryIdentity::Availability::SupportedNotBundled)
				verificationReason = L"this engine/backend is supported by source but is not included in this package";
			else verificationReason = L"this engine/backend combination is unsupported";
			return false;
		}
		std::wstring candidate = applicationDirectory;
		if(!candidate.empty() && candidate.back()!=L'\\' && candidate.back()!=L'/') candidate.push_back(L'\\');
		candidate += identity.executableRelativePath;
		executablePath = candidate;
		if(!exists(candidate)) return false;
		return verify(applicationDirectory,candidate,std::string(identity.manifestRelativePath),verificationReason);
	}
} }
