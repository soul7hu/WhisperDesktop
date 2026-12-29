#pragma once
// Evidence-based readiness assessment shared by the Windows UI and portable tests.
// Unknown evidence is never treated as present: a package check alone cannot claim
// that a GPU runtime, driver, or device is ready.
#include "EngineBinaryIdentity.h"

namespace WhisperDesktop { namespace EngineReadiness
{
	enum class Evidence : std::uint8_t { NotRequired, Unknown, Present, Missing };

	enum class Status : std::uint8_t
	{
		Ready, Unsupported, Planned, NotBundled, ModelIncompatible,
		BinaryUnknown, BinaryMissing, RuntimeUnknown, RuntimeMissing,
		DriverUnknown, DriverMissing, DeviceUnknown, DeviceMissing
	};

	struct EvidenceSet
	{
		bool modelCompatible = false;
		Evidence binary = Evidence::Unknown;
		Evidence runtime = Evidence::Unknown;
		Evidence driver = Evidence::Unknown;
		Evidence device = Evidence::Unknown;
	};

	struct Assessment
	{
		Status status = Status::Unsupported;
		EngineBinaryIdentity::Availability availability =
			EngineBinaryIdentity::Availability::Unsupported;
		constexpr bool ready() const noexcept { return status == Status::Ready; }
	};

	constexpr Status requireEvidence( Evidence evidence, Status unknown, Status missing ) noexcept
	{
		if( evidence == Evidence::Present || evidence == Evidence::NotRequired )
			return Status::Ready;
		return evidence == Evidence::Missing ? missing : unknown;
	}

	constexpr Assessment evaluate(
		EngineBackend::EngineFamily engine,
		EngineBackend::ComputeBackend backend,
		EngineBackend::TargetPlatform platform,
		const EvidenceSet& evidence ) noexcept
	{
		using namespace EngineBackend;
		using EngineBinaryIdentity::Availability;
		const auto identity = EngineBinaryIdentity::resolve( engine, backend, platform );
		if( identity.availability == Availability::Unsupported )
			return { Status::Unsupported, identity.availability };
		if( identity.availability == Availability::Planned )
			return { Status::Planned, identity.availability };
		if( identity.availability == Availability::SupportedNotBundled )
			return { Status::NotBundled, identity.availability };
		// InProcess is verified by the application build. External CUDA binaries are
		// eligible only after their executable/build manifest and runtime are checked.
		if( !evidence.modelCompatible )
			return { Status::ModelIncompatible, identity.availability };

		Status check = requireEvidence( evidence.binary, Status::BinaryUnknown, Status::BinaryMissing );
		if( check != Status::Ready )
			return { check, identity.availability };

		// CPU and in-process DirectCompute do not require a separately packaged
		// compute runtime. Driver/device evidence remains mandatory for DirectCompute.
		if( backend == ComputeBackend::Vulkan || backend == ComputeBackend::Cuda )
		{
			check = requireEvidence( evidence.runtime, Status::RuntimeUnknown, Status::RuntimeMissing );
			if( check != Status::Ready )
				return { check, identity.availability };
		}
		else if( backend == ComputeBackend::Cpu )
		{
			return { Status::Ready, identity.availability };
		}

		check = requireEvidence( evidence.driver, Status::DriverUnknown, Status::DriverMissing );
		if( check != Status::Ready )
			return { check, identity.availability };
		check = requireEvidence( evidence.device, Status::DeviceUnknown, Status::DeviceMissing );
		if( check != Status::Ready )
			return { check, identity.availability };
		return { Status::Ready, identity.availability };
	}

	constexpr const char* message( Status status ) noexcept
	{
		switch( status )
		{
		case Status::Ready: return "all required readiness evidence is present";
		case Status::Unsupported: return "engine/backend combination is unsupported";
		case Status::Planned: return "engine/backend is planned but not packaged";
		case Status::NotBundled: return "engine/backend is supported but not bundled";
		case Status::ModelIncompatible: return "model is incompatible with the selected engine";
		case Status::BinaryUnknown: return "engine binary has not been checked";
		case Status::BinaryMissing: return "engine binary is missing or not verified";
		case Status::RuntimeUnknown: return "compute runtime has not been checked";
		case Status::RuntimeMissing: return "required compute runtime is missing";
		case Status::DriverUnknown: return "device driver has not been checked";
		case Status::DriverMissing: return "required device driver is missing";
		case Status::DeviceUnknown: return "compatible compute device has not been checked";
		case Status::DeviceMissing: return "compatible compute device is unavailable";
		default: return "readiness is unknown";
		}
	}
} }
