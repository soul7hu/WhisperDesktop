#pragma once
#include <string>
#include <utility>
#include "EngineBinaryIdentity.h"
namespace WhisperDesktop { namespace EngineBinaryLocator
{
	template<class Exists, class Verify>
	inline bool findInDirectoriesWithProbe(const std::wstring& applicationDirectory,
		const std::wstring& externalEngineDirectory,
		EngineBackend::EngineFamily engine, EngineBackend::ComputeBackend backend,
		EngineBackend::TargetPlatform platform, std::wstring& executablePath,
		std::wstring& verificationReason, Exists&& exists, Verify&& verify)
	{
		verificationReason.clear();
		const EngineBinaryIdentity::Identity identity = EngineBinaryIdentity::resolve(engine, backend, platform);
		const bool external = identity.external();
		if(!identity.packaged() && !external)
		{
			executablePath.clear();
			if(identity.availability == EngineBinaryIdentity::Availability::Planned)
				verificationReason = L"this engine/backend is planned but is not included in this package";
			else if(identity.availability == EngineBinaryIdentity::Availability::SupportedNotBundled)
				verificationReason = L"this engine/backend is supported by source but is not included in this package";
			else verificationReason = L"this engine/backend combination is unsupported";
			return false;
		}
		const std::wstring& root = external ? externalEngineDirectory : applicationDirectory;
		if(root.empty())
		{
			executablePath.clear();
			verificationReason = external
				? L"select the external CUDA engine folder containing the executable and its build manifest"
				: L"the application directory is unavailable";
			return false;
		}
		std::wstring candidate = root;
		if(candidate.back()!=L'\\' && candidate.back()!=L'/') candidate.push_back(L'\\');
		candidate += identity.executableRelativePath;
		executablePath = candidate;
		if(!exists(candidate))
		{
			verificationReason = L"the expected engine executable was not found in the selected folder";
			return false;
		}
		// External CUDA build identity and dependency closure are verified by
		// CudaRuntimeResolver::scan before readiness or execution is accepted.
		if(external) return true;
		return verify(root,candidate,std::string(identity.manifestRelativePath),verificationReason);
	}

	template<class Exists, class Verify>
	inline bool findInDirectoryWithProbe(const std::wstring& applicationDirectory,
		EngineBackend::EngineFamily engine, EngineBackend::ComputeBackend backend,
		EngineBackend::TargetPlatform platform, std::wstring& executablePath,
		std::wstring& verificationReason, Exists&& exists, Verify&& verify)
	{
		return findInDirectoriesWithProbe(applicationDirectory, std::wstring{}, engine, backend,
			platform, executablePath, verificationReason,
			std::forward<Exists>(exists), std::forward<Verify>(verify));
	}
} }
