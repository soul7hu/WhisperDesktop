#pragma once

#include "AppState.h"
#include "LoadModelDlg.h"

namespace WhisperDesktop::ModelSelectionWorkflow
{
	struct Result
	{
		HRESULT screen = S_OK;
		std::uint32_t engineChoice = 0xFFFFFFFFu;
		bool modelSelected = false;
	};

	// Reuses the existing model-loading dialog as a secondary picker from the
	// transcription workspace. S_OK means the picker was cancelled.
	inline HRESULT run( AppState& appState, HWND parent, Result& result )
	{
		result = {};
		LoadModelDlg dialog{ appState };
		result.screen = dialog.show( parent );
		if( FAILED( result.screen ) )
			return result.screen;
		if( result.screen == S_OK )
			return S_OK;
		appState.automaticallyLoadModel = false;
		result.engineChoice = appState.dwordLoad( regValEngineChoice, 0xFFFFFFFFu );
		result.modelSelected = true;
		return S_OK;
	}
}
