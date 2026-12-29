#pragma once
// Maps existing persisted engine choices to the portable engine/backend contract.
// Pure mapping only: no readiness probe, fallback, settings mutation or execution.
#include "ManagementLayer.h"
#include "EngineBackend.h"

namespace WhisperDesktop { namespace EngineBackendSelection
{
	enum class MappingStatus : std::uint8_t
	{
		Mapped, EnginePolicyRequiresPlanning, BackendPolicyRequiresResolution,
		LegacyChoiceRequiresResolution, ExternalEngine, InvalidEngine, UnsupportedBackend
	};

	struct Mapping
	{
		MappingStatus status = MappingStatus::InvalidEngine;
		EngineBackend::EngineFamily engine = EngineBackend::EngineFamily::BuiltinWhisper;
		EngineBackend::ComputeBackend backend = EngineBackend::ComputeBackend::DirectCompute;
		constexpr bool mapped() const noexcept { return status == MappingStatus::Mapped; }
	};

	constexpr Mapping mapEngineKind( EngineKind kind ) noexcept
	{
		using EngineBackend::EngineFamily;
		using EngineBackend::ComputeBackend;
		switch( kind )
		{
		case EngineKind::BuiltinWhisper: return { MappingStatus::Mapped, EngineFamily::BuiltinWhisper, ComputeBackend::DirectCompute };
		case EngineKind::WhisperCppVulkan: return { MappingStatus::Mapped, EngineFamily::WhisperCpp, ComputeBackend::Vulkan };
		case EngineKind::WhisperCppCuda: return { MappingStatus::Mapped, EngineFamily::WhisperCpp, ComputeBackend::Cuda };
		case EngineKind::TranscribeCppVulkan: return { MappingStatus::Mapped, EngineFamily::TranscribeCpp, ComputeBackend::Vulkan };
			case EngineKind::TranscribeCppCuda: return { MappingStatus::Mapped, EngineFamily::TranscribeCpp, ComputeBackend::Cuda };
		case EngineKind::CrispAsr: return { MappingStatus::ExternalEngine, EngineFamily::BuiltinWhisper, ComputeBackend::DirectCompute };
		case EngineKind::Count:
		default: return { MappingStatus::InvalidEngine, EngineFamily::BuiltinWhisper, ComputeBackend::DirectCompute };
		}
	}

	// AutoVulkan is an engine-planning policy, not a compute backend. Legacy
	// choices must pass through the existing settings resolution first.
	constexpr Mapping mapEngineChoice( EngineChoice choice ) noexcept
	{
		using EngineBackend::EngineFamily;
		using EngineBackend::ComputeBackend;
		switch( choice )
		{
		case EngineChoice::BuiltinWhisper: return { MappingStatus::Mapped, EngineFamily::BuiltinWhisper, ComputeBackend::DirectCompute };
		case EngineChoice::WhisperCppVulkan: return { MappingStatus::Mapped, EngineFamily::WhisperCpp, ComputeBackend::Vulkan };
		case EngineChoice::WhisperCppCuda: return { MappingStatus::Mapped, EngineFamily::WhisperCpp, ComputeBackend::Cuda };
		case EngineChoice::TranscribeCppVulkan: return { MappingStatus::Mapped, EngineFamily::TranscribeCpp, ComputeBackend::Vulkan };
			case EngineChoice::TranscribeCppCuda: return { MappingStatus::Mapped, EngineFamily::TranscribeCpp, ComputeBackend::Cuda };
		case EngineChoice::AutoVulkan: return { MappingStatus::EnginePolicyRequiresPlanning, EngineFamily::BuiltinWhisper, ComputeBackend::DirectCompute };
		case EngineChoice::CrispAsr: return { MappingStatus::ExternalEngine, EngineFamily::BuiltinWhisper, ComputeBackend::DirectCompute };
		case EngineChoice::Legacy:
		default: return { MappingStatus::LegacyChoiceRequiresResolution, EngineFamily::BuiltinWhisper, ComputeBackend::DirectCompute };
		}
	}

	enum class BackendRequest : std::uint8_t { Automatic, DirectCompute, Cpu, Vulkan, Cuda };

	// Only explicit requests are mapped here. Automatic selection belongs to a
	// separate readiness-aware policy and this function never silently falls back.
	constexpr Mapping mapBackendRequest(
		EngineBackend::EngineFamily engine, BackendRequest requested,
		EngineBackend::TargetPlatform platform ) noexcept
	{
		using EngineBackend::ComputeBackend;
		ComputeBackend backend = ComputeBackend::DirectCompute;
		switch( requested )
		{
		case BackendRequest::Automatic: return { MappingStatus::BackendPolicyRequiresResolution, engine, backend };
		case BackendRequest::DirectCompute: backend = ComputeBackend::DirectCompute; break;
		case BackendRequest::Cpu: backend = ComputeBackend::Cpu; break;
		case BackendRequest::Vulkan: backend = ComputeBackend::Vulkan; break;
		case BackendRequest::Cuda: backend = ComputeBackend::Cuda; break;
		default: return { MappingStatus::UnsupportedBackend, engine, backend };
		}
		if( !EngineBackend::supports( engine, backend, platform ) )
			return { MappingStatus::UnsupportedBackend, engine, backend };
		return { MappingStatus::Mapped, engine, backend };
	}
} }
