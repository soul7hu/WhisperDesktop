This example shows how to consume the DLL from a C++ GUI application.

The GUI is implemented with ATL and WTL libraries.

Bundled engines and models
--------------------------

The standard Windows x64 package has three first-class Whisper engine paths:

1. Built-in Whisper, using the existing in-process DirectCompute/GPU engine.
2. Classic whisper.cpp Vulkan, using the optional "vulkan/whisper-cli.exe"
   command-line engine for classic GGML .bin models.
3. transcribe.cpp Vulkan, using the optional "gguf-vulkan/transcribe-cli.exe"
   command-line engine for GGUF models.

The three choices are exposed in the same engine selector. Their settings and
readiness are handled independently; Auto Vulkan is a selection policy for the
two Vulkan engines, not a fourth engine. The optional CLI files are listed in
engines.manifest and checked by SHA-256 before use. If an optional CLI was not
built for a package, that engine is unavailable; the built-in Whisper path
remains available.

Whisper transcription weights are not bundled. The package contains no
Whisper .bin or .gguf model weights. Choose a local Whisper model now; Model
Manager downloads, when available, will require an explicit user action.
Transcription models are stored separately from the application and are never
downloaded silently. Custom GGUF and Persian-tuned model paths remain supported.

The pinned Silero VAD v6.2.1 support model is bundled as
`silero_vad.onnx` beside WhisperDesktop.exe. The application detects this
model automatically when no custom VAD model path is saved. The ONNX Runtime
DLLs and this model are shipped together so the base app includes the complete
VAD dependency. VAD remains optional to enable, and users may browse to another
compatible local ONNX model if they prefer.

The package includes the original MPL-2.0 LICENSE file, Whisper.dll, the
required ONNX Runtime runtime DLLs, third-party notices and the optional
Vulkan engine binaries when their pinned builds succeed. The companion
main.zip also includes the original LICENSE file.

Classic whisper.cpp Vulkan
--------------------------

The classic whisper.cpp executable is located in the "vulkan" folder next to
WhisperDesktop.exe. It supports classic GGML .bin models. The Vulkan runtime
is supplied by the GPU driver; no CUDA runtime is bundled.

GGUF transcribe.cpp Vulkan
--------------------------

The transcribe.cpp executable is located in "gguf-vulkan" next to
WhisperDesktop.exe. It is an independent GGUF/Vulkan engine, distinct from
the built-in Whisper model loader and the classic whisper.cpp engine.

Visual C++ runtime for optional engines
---------------------------------------

The two optional Vulkan command-line tools are built with Microsoft Visual C++
and require the Microsoft Visual C++ 2015–2022 Redistributable (x64) if it is
not already installed. This requirement applies only to these command-line
engines; the Built-in Whisper DirectCompute path remains separate. The Vulkan
loader itself is provided by the GPU driver.

Microsoft download:
https://aka.ms/vs/17/release/vc_redist.x64.exe

CrispASR legacy compatibility
-----------------------------

The legacy CrispASR integration and saved settings remain in source only for
historical compatibility. CrispASR is disabled in the standard UI and cannot
be selected or launched through the standard UI or headless CLI. No CrispASR executable or model is bundled. It may be
revisited only through the separate future Engine Manager. The supported
transcription engines are Built-in Whisper, classic whisper.cpp Vulkan (GGML),
and transcribe.cpp Vulkan (GGUF).
