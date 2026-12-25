#pragma once
#include <cstdint>
#include <string>

namespace WhisperDesktop
{
	enum class AudioReviewKind : std::uint8_t
	{
		RepeatedSpan,
		UncertainInterval,
		VerificationNotice
	};

	struct AudioReviewItem
	{
		AudioReviewKind kind = AudioReviewKind::RepeatedSpan;
		std::uint64_t beginTicks = 0;
		std::uint64_t endTicks = 0;
		std::uint64_t audioABeginTicks = 0;
		std::uint64_t audioAEndTicks = 0;
		std::uint64_t audioBBeginTicks = 0;
		std::uint64_t audioBEndTicks = 0;
		std::wstring label;
		std::wstring decision;
		std::wstring reason;
		std::wstring before;
		std::wstring after;
		std::wstring audioAPath;
		std::wstring audioBPath;
	};
}
