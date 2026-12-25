#include "stdafx.h"
#include "SileroVad.h"
#include <onnxruntime_cxx_api.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include <utility>

namespace WhisperDesktop
{
	namespace
	{
		constexpr size_t sampleRate = 16000;
		constexpr size_t frameSamples = 512;
		constexpr size_t contextSamples = 64;
		constexpr size_t inputSamples = frameSamples + contextSamples;
		constexpr size_t stateElements = 2 * 128;
		constexpr float speechThreshold = 0.35f;
		constexpr float negativeThreshold = 0.20f;
		constexpr size_t minimumSpeechSamples = sampleRate * 120 / 1000;
		constexpr size_t minimumSilenceSamples = sampleRate * 100 / 1000;
		constexpr size_t minimumSilenceAtMaxSamples = sampleRate * 98 / 1000;
		constexpr size_t speechPaddingSamples = sampleRate * 30 / 1000;
		constexpr size_t maximumSpeechSamples = sampleRate * 25 - frameSamples - 2 * speechPaddingSamples;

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
			std::vector<wchar_t> wide( (size_t)count );
			MultiByteToWideChar( CP_UTF8, 0, message, -1, wide.data(), count );
			error.assign( wide.data() );
		}

		void appendSpeechRegion( std::vector<SpeechRegion>& regions, size_t start, size_t end, size_t sampleCount )
		{
			if( end <= start )
				return;
			start = start > speechPaddingSamples ? start - speechPaddingSamples : 0;
			end = std::min( sampleCount, end + speechPaddingSamples );
			if( end > start && end - start >= minimumSpeechSamples )
				regions.push_back( { start, end } );
		}
	}

	HRESULT detectSileroSpeech(
		const wchar_t* modelPath,
		const float* samples,
		size_t sampleCount,
		std::vector<SpeechRegion>& regions,
		std::wstring& error,
		const std::atomic<bool>* cancelRequested ) noexcept
	{
		regions.clear();
		error.clear();
		if( modelPath == nullptr || *modelPath == L'\0' )
		{
			error = L"No Silero VAD model path was provided.";
			return E_INVALIDARG;
		}
		if( samples == nullptr || sampleCount == 0 )
		{
			error = L"The decoded audio buffer is empty.";
			return E_INVALIDARG;
		}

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
			size_t tempEnd = 0;
			size_t prevEnd = 0;
			size_t nextStart = 0;
			std::vector<std::pair<size_t, size_t>> possibleEnds;

			for( size_t offset = 0; offset < sampleCount; offset += frameSamples )
			{
				if( cancelRequested != nullptr && cancelRequested->load( std::memory_order_relaxed ) )
				{
					error = L"Silero VAD was cancelled.";
					return HRESULT_FROM_WIN32( ERROR_CANCELLED );
				}

				std::copy( context.begin(), context.end(), input.begin() );
				const size_t count = std::min( frameSamples, sampleCount - offset );
				std::fill( input.begin() + contextSamples, input.end(), 0.0f );
				std::copy_n( samples + offset, count, input.begin() + contextSamples );

				std::array<Ort::Value, 3> inputs{
					Ort::Value::CreateTensor<float>( memory, input.data(), input.size(), inputShape.data(), inputShape.size() ),
					Ort::Value::CreateTensor<float>( memory, state.data(), state.size(), stateShape.data(), stateShape.size() ),
					Ort::Value::CreateTensor<int64_t>( memory, const_cast<int64_t*>( sampleRateTensor.data() ), sampleRateTensor.size(), sampleRateShape.data(), sampleRateShape.size() )
				};
				auto outputs = session.Run( Ort::RunOptions{ nullptr }, inputNames, inputs.data(), inputs.size(), outputNames, 2 );
				if( outputs.size() != 2 || !outputs[ 0 ].IsTensor() || !outputs[ 1 ].IsTensor() )
				{
					error = L"Silero VAD returned an unexpected number or type of tensors.";
					return HRESULT_FROM_WIN32( ERROR_BAD_FORMAT );
				}
				const size_t probabilityCount = outputs[ 0 ].GetTensorTypeAndShapeInfo().GetElementCount();
				const size_t returnedStateCount = outputs[ 1 ].GetTensorTypeAndShapeInfo().GetElementCount();
				if( probabilityCount < 1 || returnedStateCount != state.size() )
				{
					error = L"Silero VAD returned tensors with unexpected dimensions.";
					return HRESULT_FROM_WIN32( ERROR_BAD_FORMAT );
				}

				const float probability = outputs[ 0 ].GetTensorData<float>()[ 0 ];
				if( !std::isfinite( probability ) )
				{
					error = L"Silero VAD returned a non-finite speech probability.";
					return HRESULT_FROM_WIN32( ERROR_BAD_FORMAT );
				}
				const float* nextStateData = outputs[ 1 ].GetTensorData<float>();
				std::copy_n( nextStateData, state.size(), state.begin() );
				std::copy( input.end() - contextSamples, input.end(), context.begin() );

				const size_t currentSample = offset;
				if( probability >= speechThreshold && tempEnd != 0 )
				{
					const size_t silenceDuration = currentSample - tempEnd;
					if( silenceDuration > minimumSilenceAtMaxSamples )
						possibleEnds.emplace_back( tempEnd, silenceDuration );
					tempEnd = 0;
					if( nextStart < prevEnd )
						nextStart = currentSample;
				}

				if( probability >= speechThreshold && !triggered )
				{
					triggered = true;
					speechStart = currentSample;
					continue;
				}

				if( triggered && currentSample - speechStart > maximumSpeechSamples )
				{
					if( !possibleEnds.empty() )
					{
						const auto bestSilence = *std::max_element(
							possibleEnds.begin(), possibleEnds.end(),
							[]( const auto& left, const auto& right ) { return left.second < right.second; } );
						prevEnd = bestSilence.first;
						appendSpeechRegion( regions, speechStart, prevEnd, sampleCount );
						nextStart = prevEnd + bestSilence.second;

						if( nextStart < prevEnd + currentSample )
							speechStart = nextStart;
						else
							triggered = false;

						prevEnd = nextStart = tempEnd = 0;
						possibleEnds.clear();
					}
					else
					{
						// No internal pause was available; split at the maximum window.
						appendSpeechRegion( regions, speechStart, currentSample, sampleCount );
						triggered = false;
						prevEnd = nextStart = tempEnd = 0;
						possibleEnds.clear();
						continue;
					}
				}

				if( probability < negativeThreshold && triggered )
				{
					if( tempEnd == 0 )
						tempEnd = currentSample;

					const size_t silenceDuration = currentSample - tempEnd;
					if( silenceDuration < minimumSilenceSamples )
						continue;

					appendSpeechRegion( regions, speechStart, tempEnd, sampleCount );
					triggered = false;
					prevEnd = nextStart = tempEnd = 0;
					possibleEnds.clear();
					continue;
				}
			}

			if( triggered && sampleCount - speechStart > minimumSpeechSamples )
				appendSpeechRegion( regions, speechStart, sampleCount, sampleCount );

			// Match Silero's small-gap pad smoothing: split the padding across
			// neighboring detections instead of letting pads overlap.
			for( size_t i = 0; i + 1 < regions.size(); i++ )
			{
				const size_t gap = regions[ i + 1 ].startSample > regions[ i ].endSample ?
					regions[ i + 1 ].startSample - regions[ i ].endSample : 0;
				if( gap > 0 && gap < 2 * speechPaddingSamples )
				{
					const size_t half = gap / 2;
					regions[ i ].endSample += half;
					regions[ i + 1 ].startSample =
						regions[ i + 1 ].startSample > half ? regions[ i + 1 ].startSample - half : 0;
				}
			}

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
