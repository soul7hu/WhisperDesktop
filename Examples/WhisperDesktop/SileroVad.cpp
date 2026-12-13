#include "stdafx.h"
#include "SileroVad.h"
#include <onnxruntime_cxx_api.h>
#include <array>
#include <cmath>
#include <vector>

namespace WhisperDesktop
{
	namespace
	{
		constexpr size_t sampleRate = 16000;
		constexpr size_t frameSamples = 512;
		constexpr size_t contextSamples = 64;
		constexpr size_t inputSamples = frameSamples + contextSamples;
		constexpr size_t stateElements = 2 * 128;
		constexpr float speechThreshold = 0.50f;
		constexpr float negativeThreshold = 0.35f;
		constexpr size_t minimumSpeechSamples = sampleRate * 250 / 1000;
		constexpr size_t minimumSilenceSamples = sampleRate * 100 / 1000;
		constexpr size_t speechPaddingSamples = sampleRate * 30 / 1000;

		void setErrorText( std::wstring& error, const char* message )
		{
			if( message == nullptr )
			{
				error = L"Unknown ONNX Runtime error.";
				return;
			}
			const int count = MultiByteToWideChar( CP_UTF8, 0, message, -1, nullptr, 0 );
			if( count <= 1 )
			{
				error = L"Silero VAD could not load or run its ONNX model.";
				return;
			}
			std::vector<wchar_t> wide( count );
			MultiByteToWideChar( CP_UTF8, 0, message, -1, wide.data(), count );
			error.assign( wide.data() );
		}
	}

	HRESULT detectSileroSpeech(
		const wchar_t* modelPath,
		const float* samples,
		size_t sampleCount,
		std::vector<SpeechRegion>& regions,
		std::wstring& error ) noexcept
	{
		regions.clear();
		error.clear();
		if( modelPath == nullptr || *modelPath == L'\0' || samples == nullptr || sampleCount == 0 )
			return E_INVALIDARG;

		try
		{
			Ort::Env env( ORT_LOGGING_LEVEL_WARNING, "WhisperDesktop-SileroVAD" );
			Ort::SessionOptions options;
			options.SetIntraOpNumThreads( 1 );
			options.SetInterOpNumThreads( 1 );
			options.SetGraphOptimizationLevel( GraphOptimizationLevel::ORT_ENABLE_ALL );
			Ort::Session session( env, modelPath, options );
			const Ort::MemoryInfo memory = Ort::MemoryInfo::CreateCpu( OrtArenaAllocator, OrtMemTypeDefault );

			std::array<float, inputSamples> input{};
			std::array<float, stateElements> state{};
			std::array<float, contextSamples> context{};
			const std::array<int64_t, 2> inputShape{ 1, (int64_t)inputSamples };
			const std::array<int64_t, 3> stateShape{ 2, 1, 128 };
			const std::array<int64_t, 1> sampleRateShape{ 1 };
			const std::array<int64_t, 1> sampleRateTensor{ (int64_t)sampleRate };
			const char* inputNames[] = { "input", "state", "sr" };
			const char* outputNames[] = { "output", "stateN" };

			bool triggered = false;
			size_t speechStart = 0;
			size_t lastSpeechEnd = 0;
			size_t silenceStart = 0;
			bool silencePending = false;

			for( size_t offset = 0; offset < sampleCount; offset += frameSamples )
			{
				std::copy( context.begin(), context.end(), input.begin() );
				const size_t count = std::min( frameSamples, sampleCount - offset );
				std::fill( input.begin() + contextSamples, input.end(), 0.0f );
				std::copy_n( samples + offset, count, input.begin() + contextSamples );

				std::array<Ort::Value, 3> inputs{
					Ort::Value::CreateTensor<float>( memory, input.data(), input.size(), inputShape.data(), inputShape.size() ),
					Ort::Value::CreateTensor<float>( memory, state.data(), state.size(), stateShape.data(), stateShape.size() ),
					Ort::Value::CreateTensor<int64_t>( memory, const_cast<int64_t*>( sampleRateTensor.data() ), sampleRateTensor.size(), sampleRateShape.data(), sampleRateShape.size() )
				};

				auto outputs = session.Run(
					Ort::RunOptions{ nullptr }, inputNames, inputs.data(), inputs.size(), outputNames, 2 );
				if( outputs.size() != 2 || !outputs[ 0 ].IsTensor() || !outputs[ 1 ].IsTensor() )
					return HRESULT_FROM_WIN32( ERROR_BAD_FORMAT );
				const size_t probabilityCount = outputs[ 0 ].GetTensorTypeAndShapeInfo().GetElementCount();
				const size_t returnedStateCount = outputs[ 1 ].GetTensorTypeAndShapeInfo().GetElementCount();
				if( probabilityCount < 1 || returnedStateCount != state.size() )
					return HRESULT_FROM_WIN32( ERROR_BAD_FORMAT );

				const float probability = outputs[ 0 ].GetTensorData<float>()[ 0 ];
				if( !std::isfinite( probability ) )
					return HRESULT_FROM_WIN32( ERROR_BAD_FORMAT );
				const float* nextState = outputs[ 1 ].GetTensorData<float>();
				std::copy_n( nextState, state.size(), state.begin() );
				std::copy( input.end() - contextSamples, input.end(), context.begin() );

				const size_t frameEnd = offset + count;
				if( !triggered )
				{
					if( probability >= speechThreshold )
					{
						triggered = true;
						speechStart = offset > speechPaddingSamples ? offset - speechPaddingSamples : 0;
						lastSpeechEnd = frameEnd;
						silencePending = false;
					}
					continue;
				}

				if( probability >= negativeThreshold )
				{
					lastSpeechEnd = frameEnd;
					silencePending = false;
					continue;
				}

				if( !silencePending )
				{
					silencePending = true;
					silenceStart = offset;
				}
				if( frameEnd - silenceStart >= minimumSilenceSamples )
				{
					const size_t end = std::min( sampleCount, lastSpeechEnd + speechPaddingSamples );
					if( end > speechStart && end - speechStart >= minimumSpeechSamples )
						regions.push_back( { speechStart, end } );
					triggered = false;
					silencePending = false;
				}
			}

			if( triggered )
			{
				const size_t end = std::min( sampleCount, lastSpeechEnd + speechPaddingSamples );
				if( end > speechStart && end - speechStart >= minimumSpeechSamples )
					regions.push_back( { speechStart, end } );
			}

			// Join detections separated by brief gaps so Whisper does not split words unnecessarily.
			std::vector<SpeechRegion> merged;
			for( const auto& region : regions )
			{
				if( !merged.empty() && region.startSample <= merged.back().endSample + sampleRate * 150 / 1000 )
					merged.back().endSample = std::max( merged.back().endSample, region.endSample );
				else
					merged.push_back( region );
			}
			regions.swap( merged );
			return S_OK;
		}
		catch( const Ort::Exception& ex )
		{
			setErrorText( error, ex.what() );
			return HRESULT_FROM_WIN32( ERROR_BAD_FORMAT );
		}
		catch( const std::exception& ex )
		{
			setErrorText( error, ex.what() );
			return E_FAIL;
		}
		catch( ... )
		{
			error = L"Silero VAD failed with an unexpected error.";
			return E_FAIL;
		}
	}
}
