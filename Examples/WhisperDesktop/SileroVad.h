#pragma once
#include <Windows.h>
#include <atomic>
#include <cstddef>
#include <string>
#include <vector>

namespace WhisperDesktop
{
	struct SpeechRegion
	{
		size_t startSample;
		size_t endSample;
	};

	// Silero VAD v6.2.1 ONNX, 16 kHz mono float PCM.
	// Inference runs on CPU; Whisper transcription remains on the existing GPU model.
	HRESULT detectSileroSpeech(
		const wchar_t* modelPath,
		const float* samples,
		size_t sampleCount,
		std::vector<SpeechRegion>& regions,
		std::wstring& error,
		const std::atomic<bool>* cancelRequested = nullptr ) noexcept;
}
