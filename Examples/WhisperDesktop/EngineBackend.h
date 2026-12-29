#pragma once
// Portable source-of-truth for which compute backends each first-class engine
// can support, separate from whether a particular binary/runtime/device is ready.
#include <cstdint>

namespace WhisperDesktop { namespace EngineBackend
{
	enum class EngineFamily : std::uint8_t
	{
		BuiltinWhisper, WhisperCpp, TranscribeCpp
	};

	enum class ComputeBackend : std::uint8_t
	{
		DirectCompute, Cpu, Vulkan, Cuda
	};

	enum class TargetPlatform : std::uint8_t
	{
		Windows, Linux
	};

	enum class Readiness : std::uint8_t
	{
		Ready, Unsupported, BinaryMissing, ModelIncompatible,
		RuntimeMissing, DriverMissing, DeviceMissing
	};

	struct Probe
	{
		bool binaryBuilt = false;
		bool runtimePresent = false;
		bool driverPresent = false;
		bool devicePresent = false;
		bool modelCompatible = false;
	};

	// This is the audited upstream/build capability matrix, not a runtime probe.
	// CrispASR is legacy external compatibility and deliberately is not an engine family.
	constexpr bool supports(
		EngineFamily engine, ComputeBackend backend, TargetPlatform platform ) noexcept
	{
		if( engine == EngineFamily::BuiltinWhisper )
			return platform == TargetPlatform::Windows &&
				backend == ComputeBackend::DirectCompute;

		if( backend == ComputeBackend::Cpu || backend == ComputeBackend::Vulkan )
			return true;

		if( backend == ComputeBackend::Cuda )
		{
			if( engine == EngineFamily::WhisperCpp )
				return true;
				// The pinned transcribe.cpp Windows build supports CUDA when built with
				// its CUDA option and the matching CUDA runtime; Toolkit is build-time only.
				return engine == EngineFamily::TranscribeCpp;
		}

		return false;
	}

	constexpr bool isGpuBackend( ComputeBackend backend ) noexcept
	{
		return backend == ComputeBackend::DirectCompute ||
			backend == ComputeBackend::Vulkan || backend == ComputeBackend::Cuda;
	}

	// Readiness is evaluated only after an engine/backend pair has been selected.
	// This function never chooses a different backend or silently falls back.
	constexpr Readiness evaluate(
		EngineFamily engine, ComputeBackend backend, TargetPlatform platform,
		const Probe& probe ) noexcept
	{
		if( !supports( engine, backend, platform ) )
			return Readiness::Unsupported;
		if( !probe.modelCompatible )
			return Readiness::ModelIncompatible;
		if( !probe.binaryBuilt )
			return Readiness::BinaryMissing;

		if( backend == ComputeBackend::Cpu )
			return Readiness::Ready;

		if( backend == ComputeBackend::Vulkan || backend == ComputeBackend::Cuda )
		{
			if( !probe.runtimePresent )
				return Readiness::RuntimeMissing;
		}
		if( !probe.driverPresent )
			return Readiness::DriverMissing;
		if( !probe.devicePresent )
			return Readiness::DeviceMissing;
		return Readiness::Ready;
	}
} }
