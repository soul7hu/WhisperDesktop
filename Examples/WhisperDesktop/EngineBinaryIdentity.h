#pragma once
// Portable mapping from a first-class engine/backend pair to its executable identity.
// This describes package/build identity only; it does not probe readiness or launch a process.
#include "EngineBackend.h"

namespace WhisperDesktop { namespace EngineBinaryIdentity
{
	enum class Availability : std::uint8_t
	{
		Unsupported, InProcess, Bundled, External, Planned, SupportedNotBundled
	};

	struct Identity
	{
		Availability availability = Availability::Unsupported;
		EngineBackend::EngineFamily engine = EngineBackend::EngineFamily::BuiltinWhisper;
		EngineBackend::ComputeBackend backend = EngineBackend::ComputeBackend::DirectCompute;
		const wchar_t* executableRelativePath = nullptr;
		const char* manifestRelativePath = nullptr;

		constexpr bool hasExecutable() const noexcept
		{
			return executableRelativePath != nullptr && manifestRelativePath != nullptr;
		}
		constexpr bool packaged() const noexcept
		{
			return availability == Availability::Bundled && hasExecutable();
		}
		constexpr bool external() const noexcept
		{
			return availability == Availability::External && hasExecutable();
		}
	};

	constexpr bool knownEngine( EngineBackend::EngineFamily engine ) noexcept
	{
		return engine == EngineBackend::EngineFamily::BuiltinWhisper ||
			engine == EngineBackend::EngineFamily::WhisperCpp ||
			engine == EngineBackend::EngineFamily::TranscribeCpp;
	}

	constexpr bool knownBackend( EngineBackend::ComputeBackend backend ) noexcept
	{
		return backend == EngineBackend::ComputeBackend::DirectCompute ||
			backend == EngineBackend::ComputeBackend::Cpu ||
			backend == EngineBackend::ComputeBackend::Vulkan ||
			backend == EngineBackend::ComputeBackend::Cuda;
	}

	// Paths are package-relative and backend-specific. CUDA binaries remain
	// separate from Vulkan binaries even when they share the same engine family.
	constexpr Identity resolve(
		EngineBackend::EngineFamily engine,
		EngineBackend::ComputeBackend backend,
		EngineBackend::TargetPlatform platform ) noexcept
	{
		using namespace EngineBackend;
		if( !knownEngine( engine ) || !knownBackend( backend ) ||
			( platform != TargetPlatform::Windows && platform != TargetPlatform::Linux ) ||
			!supports( engine, backend, platform ) )
			return { Availability::Unsupported, engine, backend, nullptr, nullptr };

		if( engine == EngineFamily::BuiltinWhisper )
			return { Availability::InProcess, engine, backend, nullptr, nullptr };

		if( platform != TargetPlatform::Windows )
			return { Availability::SupportedNotBundled, engine, backend, nullptr, nullptr };

		if( engine == EngineFamily::WhisperCpp && backend == ComputeBackend::Vulkan )
			return { Availability::Bundled, engine, backend,
				L"vulkan\\whisper-cli.exe", "vulkan/whisper-cli.exe" };

		if( engine == EngineFamily::TranscribeCpp && backend == ComputeBackend::Vulkan )
			return { Availability::Bundled, engine, backend,
				L"gguf-vulkan\\transcribe-cli.exe", "gguf-vulkan/transcribe-cli.exe" };

		if( engine == EngineFamily::WhisperCpp && backend == ComputeBackend::Cuda )
			return { Availability::Bundled, engine, backend,
				L"cuda\\whisper-cli.exe", "cuda/whisper-cli.exe" };

		if( engine == EngineFamily::TranscribeCpp && backend == ComputeBackend::Cuda )
			return { Availability::Bundled, engine, backend,
				L"gguf-cuda\\transcribe-cli.exe", "gguf-cuda/transcribe-cli.exe" };

		return { Availability::SupportedNotBundled, engine, backend, nullptr, nullptr };
	}
} }

// Compile-time contract tests are picked up by the portable engine-manifest target.
static_assert(
	WhisperDesktop::EngineBinaryIdentity::resolve(
		WhisperDesktop::EngineBackend::EngineFamily::BuiltinWhisper,
		WhisperDesktop::EngineBackend::ComputeBackend::DirectCompute,
		WhisperDesktop::EngineBackend::TargetPlatform::Windows ).availability ==
			WhisperDesktop::EngineBinaryIdentity::Availability::InProcess,
	"Built-in DirectCompute must remain an in-process engine" );
static_assert(
	WhisperDesktop::EngineBinaryIdentity::resolve(
		WhisperDesktop::EngineBackend::EngineFamily::WhisperCpp,
		WhisperDesktop::EngineBackend::ComputeBackend::Vulkan,
		WhisperDesktop::EngineBackend::TargetPlatform::Windows ).packaged(),
	"classic whisper.cpp Vulkan must retain its bundled executable identity" );
static_assert(
	WhisperDesktop::EngineBinaryIdentity::resolve(
		WhisperDesktop::EngineBackend::EngineFamily::TranscribeCpp,
		WhisperDesktop::EngineBackend::ComputeBackend::Vulkan,
		WhisperDesktop::EngineBackend::TargetPlatform::Windows ).packaged(),
	"transcribe.cpp Vulkan must retain its separate bundled executable identity" );
static_assert(
	WhisperDesktop::EngineBinaryIdentity::resolve(
		WhisperDesktop::EngineBackend::EngineFamily::WhisperCpp,
		WhisperDesktop::EngineBackend::ComputeBackend::Cuda,
		WhisperDesktop::EngineBackend::TargetPlatform::Windows ).availability ==
				WhisperDesktop::EngineBinaryIdentity::Availability::External,
	"classic whisper.cpp CUDA has a distinct external executable identity" );
static_assert(
	WhisperDesktop::EngineBinaryIdentity::resolve(
		WhisperDesktop::EngineBackend::EngineFamily::TranscribeCpp,
		WhisperDesktop::EngineBackend::ComputeBackend::Cuda,
		WhisperDesktop::EngineBackend::TargetPlatform::Windows ).availability ==
				WhisperDesktop::EngineBinaryIdentity::Availability::External,
	"Windows transcribe.cpp CUDA has a distinct external executable identity" );
static_assert(
	WhisperDesktop::EngineBinaryIdentity::resolve(
		WhisperDesktop::EngineBackend::EngineFamily::WhisperCpp,
		WhisperDesktop::EngineBackend::ComputeBackend::Cpu,
		WhisperDesktop::EngineBackend::TargetPlatform::Windows ).availability ==
			WhisperDesktop::EngineBinaryIdentity::Availability::SupportedNotBundled,
	"CPU capability must not imply a bundled CPU executable" );
static_assert(
	WhisperDesktop::EngineBinaryIdentity::resolve(
		WhisperDesktop::EngineBackend::EngineFamily::TranscribeCpp,
		WhisperDesktop::EngineBackend::ComputeBackend::Cuda,
		WhisperDesktop::EngineBackend::TargetPlatform::Linux ).availability ==
			WhisperDesktop::EngineBinaryIdentity::Availability::SupportedNotBundled,
	"Linux transcribe.cpp CUDA source support must not imply a bundled Windows executable" );
