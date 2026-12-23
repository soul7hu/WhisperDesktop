#pragma once
// Portable size/cancellation-response rules for explicit model downloads.
#include "ModelCatalogue.h"
#include <cstdint>

namespace WhisperDesktop::ModelDownloadPolicy
{
	enum class ContentCheck : std::uint8_t
	{
		Accepted, DeclaredTooSmall, DeclaredTooLarge,
		ReceivedTooLarge, BeyondDeclaredLength, FinalLengthMismatch
	};

	inline ContentCheck validateDeclaredLength(
		const ModelCatalogue::Record& record, bool known, std::uint64_t contentLength ) noexcept
	{
		if( !known ) return ContentCheck::Accepted;
		if( contentLength < record.minimumBytes ) return ContentCheck::DeclaredTooSmall;
		if( contentLength > record.maximumBytes ) return ContentCheck::DeclaredTooLarge;
		return ContentCheck::Accepted;
	}

	inline ContentCheck validateReceivedBytes(
		const ModelCatalogue::Record& record, std::uint64_t received,
		bool lengthKnown, std::uint64_t expectedLength ) noexcept
	{
		if( received > record.maximumBytes ) return ContentCheck::ReceivedTooLarge;
		if( lengthKnown && received > expectedLength ) return ContentCheck::BeyondDeclaredLength;
		return ContentCheck::Accepted;
	}

	inline ContentCheck validateCompletedBytes(
		const ModelCatalogue::Record& record, std::uint64_t received,
		bool lengthKnown, std::uint64_t expectedLength ) noexcept
	{
		const auto progress = validateReceivedBytes(record, received, lengthKnown, expectedLength);
		if( progress != ContentCheck::Accepted ) return progress;
		if( lengthKnown && received != expectedLength ) return ContentCheck::FinalLengthMismatch;
		if( received < record.minimumBytes ) return ContentCheck::DeclaredTooSmall;
		if( received > record.maximumBytes ) return ContentCheck::ReceivedTooLarge;
		return ContentCheck::Accepted;
	}
}
