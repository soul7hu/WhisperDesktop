This example shows how to consume the DLL from a C++ GUI application.

The GUI is implemented with ATL and WTL libraries.

Execution variants and models
-----------------------------

The product has three engine families and five first-class execution variants:

1. Built-in Whisper, using the existing in-process DirectCompute/GPU engine.
2. Classic whisper.cpp with Vulkan for classic GGML .bin models.
3. Classic whisper.cpp with CUDA for classic GGML .bin models.
4. transcribe.cpp with Vulkan for GGUF models.
5. transcribe.cpp with CUDA for GGUF models.

All five variants are exposed in the engine selectors. The two Vulkan
variants share a single explicit "Vulkan (auto by model)" entry and the two
CUDA variants share a single "CUDA (auto by model)" entry: classic GGML .bin
models use the whisper.cpp engines and GGUF models use the transcribe.cpp
engines. The headless CLI still accepts the explicit `whispercpp-vulkan`,
`transcribecpp-vulkan`, `whispercpp-cuda` and `transcribecpp-cuda` engine
names. Their settings and readiness are handled independently. Auto Vulkan
remains a separate selection policy for the two Vulkan engines (eligible
files over 5 minutes, otherwise built-in Whisper), not a sixth variant. The classic and GGUF Vulkan CLIs are
included in the standard package. CUDA CLIs are optional prebuilt artifacts and
are accepted only with a matching `cuda-backend.manifest` that pins the engine,
GGML build identity, executable/plugin/companion DLL hashes and minimum runtime.
If a CUDA executable is absent or incompatible, that CUDA choice is unavailable;
an explicit CUDA request never silently switches to Vulkan or CPU.

CUDA runtime DLLs are not bundled. At runtime the application resolves only the
authenticated DLL dependency closure from the user's selected local CUDA runtime
folder. A complete CUDA Toolkit is required to compile a CUDA backend, not to
run a compatible prebuilt executable. The selected executable's manifest sets
the minimum compatible runtime version.

Whisper transcription weights are not bundled and are never downloaded by the
application. The package contains no Whisper .bin or .gguf model weights. Choose
an existing local Whisper model. Model Manager only imports, verifies, selects
and removes local copies; it has no model-weight download path. Custom GGUF and
Persian-tuned model paths remain supported.

The pinned Silero VAD v6.2.1 support model is bundled as
`silero_vad.onnx` beside WhisperDesktop.exe. The application always resolves
this bundled model from its own directory; no manual VAD-folder selection is
required. The ONNX Runtime DLLs and this model are shipped together so the base
app includes the complete VAD dependency. VAD remains optional to enable.

The package includes the original MPL-2.0 LICENSE file, Whisper.dll, the
required ONNX Runtime runtime DLLs, third-party notices and the two Vulkan CLI
engines. Optional CUDA artifacts contain only their executable, authenticated
engine companion DLLs and matching CUDA backend plugin; CUDA runtime DLLs remain
external. The companion main.zip also includes the original LICENSE file.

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

Classic whisper.cpp CUDA
------------------------

The classic CUDA executable, when supplied, is located in `cuda` next to
WhisperDesktop.exe. It supports classic GGML `.bin` models. The app validates
its exact backend manifest and resolves only its declared CUDA runtime DLLs from
the selected local runtime folder. The llama.cpp CUDA plugin in an unrelated
folder is not assumed to be compatible. The build manifest must include compute
capability 8.6 for the RTX 3050 Ti; a device that does not match the declared
architecture is rejected before inference.

GGUF transcribe.cpp CUDA
------------------------

The GGUF CUDA executable, when supplied, is located in `gguf-cuda`. It is a
separate transcribe.cpp backend and uses its own batch-JSONL result contract.
Its manifest declares the minimum CUDA runtime used to build it; for example,
a CUDA 12.9 build cannot run against a CUDA 12.4 runtime folder. It must also
declare compute capability 8.6 for the RTX 3050 Ti.

Visual C++ runtime for optional engines
---------------------------------------

The external command-line tools are built with Microsoft Visual C++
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
execution variants are Built-in Whisper/DirectCompute, classic whisper.cpp
`.bin` on Vulkan and CUDA, and transcribe.cpp GGUF on Vulkan and CUDA.
