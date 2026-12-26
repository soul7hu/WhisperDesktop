#pragma once
// Owns the built-in Whisper model context and its decode parameters.
// This is an engine-side lifetime boundary: the dialog supplies the model and
// callback configuration, while inference code consumes the session accessors.
#include "BuiltinWhisperParams.h"
#include "BuiltinWhisperHostServices.h"
#include "../../Whisper/API/iContext.h"
#include <atlbase.h>

namespace WhisperDesktop
{
	class BuiltinWhisperSession
	{
		CComPtr<Whisper::iModel> model_;
		CComPtr<Whisper::iContext> context_;
		Whisper::sFullParams fullParams_{};
		BuiltinWhisperParams::Configuration configuration_{};

	public:
		HRESULT initialize(
			Whisper::iModel* model,
			const BuiltinWhisperParams::Configuration& configuration )
		{
			if( model == nullptr )
				return E_POINTER;
			model_ = model;
			configuration_ = configuration;
			return reset();
		}

		HRESULT initialize(
			IBuiltinWhisperHostServices& host,
			const BuiltinWhisperParams::Configuration& configuration )
		{
			CComPtr<Whisper::iModel> model;
			const HRESULT hr = host.reloadModel( &model );
			if( FAILED( hr ) )
				return hr;
			return initialize( model, configuration );
		}

		// Recreate the context after a failed VAD-packed attempt, preserving the
		// exact same decoding options and callback routing as the original context.
		HRESULT reset()
		{
			context_.Release();
			if( !model_ )
				return E_POINTER;

			HRESULT hr = model_->createContext( &context_ );
			if( FAILED( hr ) )
				return hr;
			hr = context_->fullDefaultParams(
				Whisper::eSamplingStrategy::Greedy, &fullParams_ );
			if( FAILED( hr ) )
			{
				context_.Release();
				return hr;
			}
			BuiltinWhisperParams::apply( fullParams_, configuration_ );
			return S_OK;
		}

		CComPtr<Whisper::iContext>& context() noexcept
		{
			return context_;
		}

		Whisper::sFullParams& params() noexcept
		{
			return fullParams_;
		}
	};
}
