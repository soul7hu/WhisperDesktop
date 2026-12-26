#pragma once

#include <atlbase.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include "../../Whisper/API/iMediaFoundation.h"
#include <string>

namespace WhisperDesktop
{
	// Owns the COM audio objects used by one transcription job. The dialog may
	// borrow returned interfaces, but their lifetime is retained until this host
	// is destroyed with the job services.
	class TranscriptionAudioInputHost final
	{
		CComPtr<Whisper::iMediaFoundation> mediaFoundation_;
		CComPtr<IUnknown> audioReaderOwner_;
		CComPtr<IUnknown> fullBufferOwner_;
		CComPtr<IMFSourceReader> sourceReaderOwner_;

	public:
		void setMediaFoundation( Whisper::iMediaFoundation* value ) noexcept
		{
			mediaFoundation_ = value;
		}

		HRESULT openAudioFile(
			const std::wstring& path,
			bool stereo,
			CComPtr<Whisper::iAudioReader>& reader ) noexcept
		{
			reader.Release();
			audioReaderOwner_.Release();
			sourceReaderOwner_.Release();
			if( !mediaFoundation_ )
				return E_POINTER;
			try
			{
				const HRESULT hr = mediaFoundation_->openAudioFile( path.c_str(), stereo, &reader );
				if( FAILED( hr ) )
				{
					reader.Release();
					return hr;
				}
				if( !reader )
					return E_POINTER;
				audioReaderOwner_ = reader.p;
				return hr;
			}
			catch( ... )
			{
				reader.Release();
				audioReaderOwner_.Release();
				return E_FAIL;
			}
		}

		HRESULT loadAudioFile(
			const std::wstring& path,
			bool stereo,
			CComPtr<Whisper::iAudioBuffer>& buffer ) noexcept
		{
			buffer.Release();
			fullBufferOwner_.Release();
			if( !mediaFoundation_ )
				return E_POINTER;
			try
			{
				const HRESULT hr = mediaFoundation_->loadAudioFile( path.c_str(), stereo, &buffer );
				if( FAILED( hr ) )
				{
					buffer.Release();
					return hr;
				}
				if( !buffer )
					return E_POINTER;
				fullBufferOwner_ = buffer.p;
				return hr;
			}
			catch( ... )
			{
				buffer.Release();
				fullBufferOwner_.Release();
				return E_FAIL;
			}
		}

		void setAudioOwners( IUnknown* audioReader, IUnknown* fullBuffer ) noexcept
		{
			audioReaderOwner_ = audioReader;
			fullBufferOwner_ = fullBuffer;
		}

		void setSourceReaderOwner( IMFSourceReader* reader ) noexcept
		{
			sourceReaderOwner_ = reader;
		}
	};
}
