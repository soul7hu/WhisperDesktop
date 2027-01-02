#pragma once

// Owns queue lifecycle and per-job setting overrides. The dialog remains the
// UI adapter: it renders QueueItem snapshots and applies a selected request to
// controls, while this controller keeps queue state out of the dialog.
#include "JobQueue.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace WhisperDesktop
{
	class TranscriptionQueueController final
	{
		struct SavedDwordSetting
		{
			std::wstring key;
			std::uint32_t value = 0xFFFFFFFFu;
		};

		SequentialJobQueue queue_;
		std::uint64_t activeItemId_ = 0;
		bool dispatching_ = false;
		bool queuedReplaceOutput_ = false;
		std::vector<SavedDwordSetting> savedSettings_;

	public:
		SequentialJobQueue& queue() noexcept { return queue_; }
		const SequentialJobQueue& queue() const noexcept { return queue_; }

		bool start() { return queue_.start(); }

		bool beginNext( QueueItem& item )
		{
			if( !queue_.beginNext( item ) ) return false;
			activeItemId_ = item.id;
			queuedReplaceOutput_ = item.request.replaceOutput;
			return true;
		}

		bool finishActive( QueueItemState terminal, const std::wstring& status = {} )
		{
			if( activeItemId_ == 0 || !queue_.finish( activeItemId_, terminal, status ) )
				return false;
			activeItemId_ = 0;
			dispatching_ = false;
			queuedReplaceOutput_ = false;
			return true;
		}

		std::size_t cancelPending() { return queue_.cancelPending(); }
		bool cancelPending( std::uint64_t id ) { return queue_.cancelPending( id ); }
		bool retry( std::uint64_t id ) { return queue_.retry( id ); }
		bool remove( std::uint64_t id ) { return queue_.remove( id ); }

		std::uint64_t activeItemId() const noexcept { return activeItemId_; }
		bool dispatching() const noexcept { return dispatching_; }
		void setDispatching( bool value ) noexcept { dispatching_ = value; }
		bool queuedReplaceOutput() const noexcept { return queuedReplaceOutput_; }
		bool hasSavedSettings() const noexcept { return !savedSettings_.empty(); }

		template<class ReadDword, class WriteDword>
		void overrideDword( const wchar_t* key, std::uint32_t value,
			ReadDword&& readDword, WriteDword&& writeDword )
		{
			if( key == nullptr || *key == L'\0' ) return;
			auto found = std::find_if( savedSettings_.begin(), savedSettings_.end(),
				[&]( const SavedDwordSetting& saved ) { return saved.key == key; } );
			if( found == savedSettings_.end() )
				savedSettings_.push_back( { key, static_cast<std::uint32_t>( readDword( key ) ) } );
			writeDword( key, value );
		}

		template<class WriteDword>
		void restoreSettings( WriteDword&& writeDword )
		{
			for( const auto& saved : savedSettings_ )
				writeDword( saved.key.c_str(), saved.value );
			savedSettings_.clear();
		}
	};
}
