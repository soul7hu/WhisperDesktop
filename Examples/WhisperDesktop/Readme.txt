This example shows how to consume the DLL from a C++ GUI application.

The GUI is implemented with ATL and WTL libraries.

Engine packaging
----------------

The standard Windows x64 package includes WhisperDesktop.exe, Whisper.dll, the
original MPL-2.0 LICENSE file, the pinned ONNX Runtime DLLs, the pinned Silero
VAD model, third-party notices, and the optional Vulkan command-line engines
when their pinned builds succeed. The companion main.zip also includes the
original LICENSE file.
The included engine binaries are listed in engines.manifest and checked by
SHA-256 before use. If an optional CLI build is unavailable, the application
keeps the built-in Whisper path and uses its configured fallback behavior.

Classic whisper.cpp Vulkan
--------------------------

The optional classic whisper.cpp executable is located in the "vulkan" folder
next to WhisperDesktop.exe. It supports classic GGML .bin models. The Vulkan
runtime is supplied by the GPU driver; no CUDA runtime is bundled.

GGUF transcribe.cpp Vulkan
--------------------------

The optional transcribe.cpp executable is located in "gguf-vulkan" next to
WhisperDesktop.exe. It is a separate engine from the built-in GGUF loader and
from classic whisper.cpp. It is included only when its pinned Windows build
succeeds.

Visual C++ runtime for optional engines
---------------------------------------

The optional whisper.cpp and transcribe.cpp command-line tools are built with
Microsoft Visual C++ and require the Microsoft Visual C++ 2015–2022
Redistributable (x64) if it is not already installed. This requirement applies
only to these optional command-line engines; the Built-in Whisper DirectCompute
path remains separate. The Vulkan loader itself is provided by the GPU driver.

Microsoft download:
https://aka.ms/vs/17/release/vc_redist.x64.exe

CrispASR (optional external engine)
-----------------------------------

CrispASR is not included in the standard WhisperDesktop.zip. To enable it,
download the official Windows x86-64 Vulkan distribution from:

https://github.com/CrispStrobe/CrispASR/releases

Extract it next to WhisperDesktop.exe so the executable is available at
"CrispASR\crispasr.exe" (the application also recognizes the lowercase
"crispasr" folder). The engine is separate from the Whisper and Vulkan CLI
engines. Models are downloaded separately and are not bundled. Model licenses
vary; in particular, Quds v4 is CC-BY-NC-4.0 and is restricted to
non-commercial use.

See docs/CRISPASR_UPDATING.md for maintainer instructions about the pinned
CrispASR distribution.
