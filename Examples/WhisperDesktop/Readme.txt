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
