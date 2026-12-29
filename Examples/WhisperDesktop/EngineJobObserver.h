#pragma once
// Neutral job-result notifications. Implementations may bridge these events to a UI,
// but the engine execution host itself never depends on WTL or dialog state.
#include "EngineExecutionCoordinator.h"
#include <cstddef>
#include <cstdint>
#include <string>

namespace WhisperDesktop
{
	struct EngineJobUiResult
	{
		EngineKind engine = EngineKind::BuiltinWhisper;
		std::int32_t status = 0;
		std::uint64_t mediaDuration = 0;
		std::size_t outputUnits = 0;
		bool shortAudio = false;
		bool readThreadError = false;
		bool usedVulkan = false;
		bool usedCuda = false;
		std::wstring note;
		std::wstring skipReason;
		std::wstring errorMessage;
	};

	class IEngineJobObserver
	{
	public:
		virtual void onPlanned( const EnginePlan& plan ) = 0;
		virtual void onEngineResult( const EngineJobUiResult& result ) = 0;

	protected:
		virtual ~IEngineJobObserver() = default;
	};
}
