#pragma once
// Portable accelerator preference and evidence-based Auto selection.
// Eligibility is a hard gate: learned performance never overrides missing
// binaries, runtimes, drivers, devices, model compatibility or memory limits.
#include "EngineBackend.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace WhisperDesktop { namespace AdaptiveAccelerator
{
	enum class Preference : std::uint8_t { Auto, Cuda, Vulkan };
	enum class SelectionStatus : std::uint8_t
	{
		SelectedGpu, SelectedDirectComputeFallback, NoCompatibleCandidate,
		RequestedBackendUnavailable
	};

	struct Candidate
	{
		EngineBackend::EngineFamily engine = EngineBackend::EngineFamily::BuiltinWhisper;
		EngineBackend::ComputeBackend backend = EngineBackend::ComputeBackend::DirectCompute;
		bool modelCompatible = false;
		bool engineAvailable = false;
		bool runtimePresent = false;
		bool driverPresent = false;
		bool devicePresent = false;
		bool memorySufficient = true;
		bool quarantined = false;
		std::uint32_t sampleCount = 0;
		std::uint32_t successfulRuns = 0;
		double meanRealTimeFactor = 0.0;
		double meanInitializationSeconds = 0.0;
		double memoryHeadroom = 0.5; // 0..1; neutral until measured
	};

	struct Selection
	{
		SelectionStatus status = SelectionStatus::NoCompatibleCandidate;
		std::size_t candidateIndex = static_cast<std::size_t>( -1 );
		double score = 0.0;
		const char* reason = "no compatible accelerator candidate";
		explicit operator bool() const noexcept
		{ return status == SelectionStatus::SelectedGpu ||
			status == SelectionStatus::SelectedDirectComputeFallback; }
	};

	inline bool eligible( const Candidate& candidate ) noexcept
	{
		if( candidate.quarantined || !candidate.modelCompatible ||
			!candidate.engineAvailable || !candidate.memorySufficient )
			return false;
		if( candidate.backend == EngineBackend::ComputeBackend::DirectCompute )
			return candidate.engine == EngineBackend::EngineFamily::BuiltinWhisper &&
				candidate.driverPresent && candidate.devicePresent;
		if( candidate.backend != EngineBackend::ComputeBackend::Cuda &&
			candidate.backend != EngineBackend::ComputeBackend::Vulkan )
			return false;
		return candidate.runtimePresent && candidate.driverPresent && candidate.devicePresent;
	}

	inline double score( const Candidate& candidate ) noexcept
	{
		const double samples = static_cast<double>( candidate.sampleCount );
		const double successes = static_cast<double>(
			std::min( candidate.successfulRuns, candidate.sampleCount ) );
		// A neutral prior prevents unseen candidates from appearing perfectly reliable.
		const double reliability = ( successes + 1.0 ) / ( samples + 2.0 );
		const double performance = candidate.sampleCount == 0 ||
			candidate.meanRealTimeFactor <= 0.0 ? 0.5 :
			1.0 / ( 1.0 + candidate.meanRealTimeFactor );
		const double initialization = candidate.meanInitializationSeconds <= 0.0 ? 0.5 :
			1.0 / ( 1.0 + candidate.meanInitializationSeconds );
		const double memory = std::max( 0.0, std::min( 1.0, candidate.memoryHeadroom ) );
		const double confidence = samples / ( samples + 4.0 );
		return reliability * 0.30 + performance * 0.35 +
			memory * 0.20 + initialization * 0.10 + confidence * 0.05;
	}

	inline Selection select( Preference preference, const Candidate* candidates,
		std::size_t count ) noexcept
	{
		if( candidates == nullptr || count == 0 )
			return {};
		std::size_t best = static_cast<std::size_t>( -1 );
		double bestScore = -1.0;
		bool requestedBackendSeen = false;
		for( std::size_t i = 0; i < count; ++i )
		{
			const Candidate& candidate = candidates[i];
			if( preference == Preference::Cuda &&
				candidate.backend == EngineBackend::ComputeBackend::Cuda )
				requestedBackendSeen = true;
			if( preference == Preference::Vulkan &&
				candidate.backend == EngineBackend::ComputeBackend::Vulkan )
				requestedBackendSeen = true;
			if( !eligible( candidate ) ||
				candidate.backend == EngineBackend::ComputeBackend::DirectCompute )
				continue;
			if( preference == Preference::Cuda &&
				candidate.backend != EngineBackend::ComputeBackend::Cuda )
				continue;
			if( preference == Preference::Vulkan &&
				candidate.backend != EngineBackend::ComputeBackend::Vulkan )
				continue;
			const double value = score( candidate );
			if( value > bestScore )
				{ best = i; bestScore = value; }
		}
		if( best != static_cast<std::size_t>( -1 ) )
			return { SelectionStatus::SelectedGpu, best, bestScore,
				"selected the highest-scoring compatible GPU candidate" };
		if( preference != Preference::Auto )
			return { SelectionStatus::RequestedBackendUnavailable,
				static_cast<std::size_t>( -1 ), 0.0,
				requestedBackendSeen ? "requested accelerator is not ready or compatible" :
				"requested accelerator engine is not installed" };

		// DirectCompute is deliberately a last resort and only through the
		// Built-in Whisper engine; it is never treated as a backend for CLI engines.
		for( std::size_t i = 0; i < count; ++i )
			if( candidates[i].backend == EngineBackend::ComputeBackend::DirectCompute &&
				eligible( candidates[i] ) )
				return { SelectionStatus::SelectedDirectComputeFallback, i, 0.0,
					"GPU candidates unavailable; using compatible Built-in Whisper DirectCompute" };
		return {};
	}
} }
