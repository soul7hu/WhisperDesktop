# WhisperDesktop

WhisperDesktop is a native Windows desktop application for local audio transcription. It is written in C++ with WTL; the interface is English, with Persian mixed-script and right-to-left text correction preserved.

## Transcription engines

The product has three first-class engine families:

1. **Built-in Whisper** — the integrated Whisper engine.
2. **whisper.cpp Vulkan** — classic GGML `.bin` models.
3. **transcribe.cpp Vulkan** — GGUF models.

CUDA-enabled builds are optional variants of the two external engine families, not additional engine families. They require a compatible NVIDIA driver and a verified runtime. GPU selections must not silently fall back to CPU.

## Models and assets

- Whisper model weights are not bundled. Select and manage local model files with Model Manager.
- The required Silero VAD ONNX model is bundled.
- Engine binaries and CUDA runtime dependencies are separate from model weights and must pass the repository's integrity checks.

## Workflow and reliability

- Transcribe audio, review the result, and save it in the selected output format.
- Optional repeated-line verification compares suspicious subtitle spans with the original audio; it flags concerns rather than silently rewriting the transcript.
- Capture and transcription output use staged publication. Cancellation or failure must not leave a partial final file; append mode preserves existing text and UTF-8 BOM handling.
- Persian RTL correction is applied without disturbing embedded English text.

## Build

Use Visual Studio 2022 with the C++ desktop workload and a supported Windows SDK. Open `WhisperCpp.sln`, select **Release | x64**, and build the solution.

The external Vulkan and CUDA engine workflows use pinned upstream revisions and pinned build dependencies. Do not replace their outputs with unverified binaries or copy an entire CUDA Toolkit folder into the application.

## Validation

GitHub Actions builds the checked-out source and runs the Windows regression suite, portable tests, and sanitizer coverage. CI does not replace interactive Windows UI/DPI checks or real GPU acceptance on supported hardware.
