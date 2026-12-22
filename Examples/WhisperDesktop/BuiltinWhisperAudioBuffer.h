#pragma once

#include <windows.h>
#include <atlcom.h>
#include <algorithm>
#include <cstdint>
#include <limits>
#include <new>
#include <stdexcept>
#include <vector>
#include "../../Whisper/API/whisperWindows.h"

namespace WhisperDesktop { namespace BuiltinWhisperAudioBuffer
{
	inline constexpr uint32_t sampleRate = 16000;
	inline constexpr size_t minimumSampleCount = sampleRate * 13 / 10;
	inline constexpr uint64_t ticksPerSecond = 10'000'000ULL;

	inline HRESULT paddedSampleCount(
		const float* samples, size_t count, size_t& paddedCount ) noexcept
	{
		if( samples == nullptr || count == 0 || count > UINT32_MAX )
			return E_INVALIDARG;
		if( count > std::numeric_limits<size_t>::max() - sampleRate )
			return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );

		const size_t withTrailingPadding = count + sampleRate;
		paddedCount = std::max( minimumSampleCount, withTrailingPadding );
		if( paddedCount > UINT32_MAX )
			return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
		return S_OK;
	}

	inline HRESULT sampleIndexToTicks( size_t sampleIndex, int64_t& ticks ) noexcept
	{
		const uint64_t index = static_cast<uint64_t>( sampleIndex );
		const uint64_t wholeSeconds = index / sampleRate;
		const uint64_t remainder = index % sampleRate;
		const uint64_t maxTicks = static_cast<uint64_t>( std::numeric_limits<int64_t>::max() );
		if( wholeSeconds > maxTicks / ticksPerSecond )
			return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );

		const uint64_t baseTicks = wholeSeconds * ticksPerSecond;
		const uint64_t fractionalTicks = remainder * ticksPerSecond / sampleRate;
		if( fractionalTicks > maxTicks - baseTicks )
			return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );

		ticks = static_cast<int64_t>( baseTicks + fractionalTicks );
		return S_OK;
	}

	class AudioBuffer :
		public CComObjectRootEx<CComMultiThreadModel>,
		public Whisper::iAudioBuffer
	{
		std::vector<float> pcm;
		int64_t mediaTime = 0;

	public:
		BEGIN_COM_MAP( AudioBuffer )
			COM_INTERFACE_ENTRY( Whisper::iAudioBuffer )
		END_COM_MAP()

		HRESULT initialize( const float* samples, size_t count, int64_t startTicks )
		{
			size_t paddedCount = 0;
			HRESULT hr = paddedSampleCount( samples, count, paddedCount );
			if( FAILED( hr ) )
				return hr;

			try
			{
				pcm.assign( samples, samples + count );
				pcm.resize( paddedCount, 0.0f );
			}
			catch( const std::bad_alloc& )
			{
				return E_OUTOFMEMORY;
			}
			catch( const std::length_error& )
			{
				return HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE );
			}
			mediaTime = startTicks;
			return S_OK;
		}

		uint32_t __stdcall countSamples() const noexcept override final
		{
			return static_cast<uint32_t>( pcm.size() );
		}
		const float* __stdcall getPcmMono() const noexcept override final
		{
			return pcm.empty() ? nullptr : pcm.data();
		}
		const float* __stdcall getPcmStereo() const noexcept override final
		{
			return nullptr;
		}
		HRESULT __stdcall getTime( int64_t& result ) const noexcept override final
		{
			result = mediaTime;
			return S_OK;
		}
	};

	inline HRESULT create(
		const float* samples, size_t count, size_t startSample,
		CComPtr<Whisper::iAudioBuffer>& result )
	{
		result.Release();
		size_t paddedCount = 0;
		HRESULT hr = paddedSampleCount( samples, count, paddedCount );
		if( FAILED( hr ) )
			return hr;

		int64_t startTicks = 0;
		hr = sampleIndexToTicks( startSample, startTicks );
		if( FAILED( hr ) )
			return hr;

		CComObject<AudioBuffer>* object = nullptr;
		hr = CComObject<AudioBuffer>::CreateInstance( &object );
		if( FAILED( hr ) )
			return hr;

		object->AddRef();
		hr = object->initialize( samples, count, startTicks );
		if( SUCCEEDED( hr ) )
			hr = object->QueryInterface(
				__uuidof( Whisper::iAudioBuffer ), reinterpret_cast<void**>( &result ) );
		object->Release();
		return hr;
	}
} }
