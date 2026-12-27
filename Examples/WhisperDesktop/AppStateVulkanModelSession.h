#pragma once

// AppState-backed model-session adapter. This is an application/runtime adapter,
// not a dialog; the Vulkan job context consumes only IVulkanModelSessionFactory.

#include "AppState.h"
#include "VulkanJobContext.h"

namespace WhisperDesktop
{
	class AppStateVulkanModelSession final : public IVulkanModelSession
	{
		AppState& state_;

	public:
		explicit AppStateVulkanModelSession( AppState& state ) noexcept : state_( state ) { }

		HRESULT reloadModel( Whisper::iModel** model ) noexcept override
		{
			if( model == nullptr ) return E_POINTER;
			*model = nullptr;
			const HRESULT hr = state_.reloadModel();
			if( FAILED( hr ) ) return hr;
			return state_.model.CopyTo( model );
		}

		void releaseModel() noexcept override { state_.model = nullptr; }
		Whisper::iModel* currentModel() noexcept override { return state_.model; }
	};

	class AppStateVulkanModelSessionFactory final : public IVulkanModelSessionFactory
	{
		AppState& state_;

	public:
		explicit AppStateVulkanModelSessionFactory( AppState& state ) noexcept : state_( state ) { }

		std::unique_ptr<IVulkanModelSession> create() override
		{
			return std::unique_ptr<IVulkanModelSession>( new AppStateVulkanModelSession( state_ ) );
		}
	};
}
