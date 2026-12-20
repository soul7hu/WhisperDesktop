This example shows how to consume the DLL from a C++ GUI application.

The GUI is implemented with ATL and WTL libraries.
Optional Vulkan engine for long recordings

If the "vulkan" folder with whisper-cli.exe is next to WhisperDesktop.exe, the Transcribe screen offers
"Use the Vulkan engine for long files". Recordings over 5 minutes are then transcribed by whisper.cpp
running on the GPU through Vulkan: no CUDA files, the Vulkan runtime comes with the graphics driver.
The built-in engine is unloaded from the video memory while it runs and loaded again afterwards.
The tool reads classic ggml .bin models only, not GGUF. If it fails, or the model is GGUF, the built-in
engine does the job. The tool writes its result at the end, so Stop
saves nothing in this mode. The word-level output format gives one word per subtitle.

CrispASR engine (optional bundled engine)

The Transcribe screen now offers both the original WhisperDesktop engine and CrispASR.
Choose CrispASR from the Engine selector; its options dialog exposes backend, model,
quantization, GPU/device, automatic downloads, VAD, subtitle splitting, alignment,
chunking, decoding controls, hotwords and additional CLI flags. The extra flags field
accepts other CrispASR command-line options not represented as individual controls.

The Load Model screen also has a "Use CrispASR only" button. This starts the CrispASR
workflow without loading a Whisper model. If a Whisper model is already loaded, both
engines remain available.

The Windows test package contains the official CrispASR Windows x86-64 Vulkan
distribution pinned in `.github/crispasr.lock.json`. Its SHA-256 digest is checked
before packaging. Models are downloaded separately on first use and are not bundled.
Model licenses vary independently of the engine license. In particular, Quds v4 is
CC-BY-NC-4.0 and is restricted to non-commercial use.

See `docs/CRISPASR_UPDATING.md` for the one-command release update procedure.
