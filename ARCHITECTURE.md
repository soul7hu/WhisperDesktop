# Architecture

WhisperDesktop is a native C++/WTL Windows application. Keep UI presentation, job coordination, engine execution, and output publication separate.

## Job and output flow

- `TranscribeDlg` gathers the user's transcription choices and submits work. It still contains legacy orchestration that is being reduced; do not add queue, engine-dispatch, output, or review responsibilities to it.
- `TranscriptionJobRunner`, `EngineJobHost`, and `EngineJobExecutionHost` coordinate preparation, execution, progress, and cancellation.
- Engine-specific execution hosts own backend invocation and GPU/runtime details.
- `OutputTransaction` stages output and publishes it only after successful completion. Capture append preserves existing content and UTF-8 BOM behaviour.
- NVIDIA Driver API probing runs only in a short-lived, kill-on-close child process. The desktop validates a bounded protocol and caches device identity against the verified runtime fingerprint.
- `TranscriptionReviewHost` owns review publication. Optional audio verification flags suspicious repeated subtitle spans against the original audio; it is not automatic transcript repair.

## Engine boundary

The three first-class engine families are Built-in Whisper, classic whisper.cpp Vulkan (GGML `.bin`), and transcribe.cpp Vulkan (GGUF). CUDA builds are optional variants of the two external engine families, not a fourth family. Whisper model weights are not bundled; the required Silero VAD ONNX asset is bundled.

Runtime resolution validates engine manifests, executable architecture, dependency closure, and file integrity before dispatch. Preserve UUID-based CUDA device identity when mapping driver ordinals to engine-specific device registries. CUDA driver crash containment and verified runtime caching are tracked in `TODO.md`.

## Product constraints

- Preserve the existing Vulkan/GPU execution paths and explicit backend choice; do not silently substitute CPU execution.
- Keep the interface in English and preserve Persian mixed-script/RTL correction.
- Keep Model Manager separate from the primary transcription workspace.
- Do not add new engine families or revive CrispASR.
- Prefer extending existing focused modules over creating duplicate host/coordinator layers.
