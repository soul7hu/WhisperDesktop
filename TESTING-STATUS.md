# Reliability test branch: status and limits

Base: `soul7hu/WhisperDesktop` commit `080e7e1037a3e5d322adf462a57e1cfe57c4da1f` (`v1.0.0`).

This branch is a test candidate. It is not a verified stable release.

## Included changes

- Optional Silero VAD v6.2.1 ONNX preprocessing on file transcription; Whisper still uses the existing DirectCompute GPU model.
- Empty VAD results produce an empty output and an explicit "No speech detected" message; there is no implicit full-file fallback.
- File-transcription Stop requests are atomic and checked during VAD inference and between Whisper speech intervals.
- Silero speech intervals are capped and split at the longest available internal silence; the final VAD audio crop is padded so Whisper does not silently skip a final sub-second tail.
- ONNX Runtime is delay-loaded, so the Whisper-only path can start when its optional runtime DLL is absent.
- Live capture still uses the legacy energy/F/SFM detector, with digital-silence calibration samples ignored and the learned noise floor retained across PCM buffer resets (zero-level frames no longer reduce the calibrated energy floor).
- DTW dynamic programming now uses the complete origin-to-end cost-matrix path and the same strict-comparison tie handling as upstream whisper.cpp.
- DTW results now carry token start and end boundaries through the native API and both managed wrappers. The COM interface identifier is versioned for the updated structure.
- Word-level SubRip cues use the first token's DTW start and last token's DTW end, clamp to their segment, fall back to ordinary token times when DTW is unavailable, and skip zero-duration cues. The last token receives an explicit final-window boundary.
- Added CPU regression tests for upstream-reference path cases, token frame ranges, ABI size, DTW/fallback interval handling, segment clamping, and zero-duration rejection.

- The reviewed baseline patches `patches/01..04`, followed by the A-01 overlay in
  `patches/05` and the DTW/timing overlay in `patches/06`. CI applies the complete
  ordered patch set to a clean `master` and verifies the normalized source contents
  against this branch. `patches/expected-files.txt` is generated alongside them.
- Tokenizer longest-match fallback correction.
- VAD zero-energy / zero-magnitude protection against `log(0)`, NaN and infinity.
- MEL streamer shutdown now signals the worker and joins it before object destruction, including the idle/waiting case.
- Model file picker exposes both `.bin` and `.gguf` files.
- Legacy GGML tensor-name lengths are checked before allocating from file-provided lengths.
- Existing English UI and FLAC file picker support from the v1.0.0 baseline are retained.

## Important limitations not silently marked as fixed

- No native Windows/MSVC build or DirectX shader compilation has been performed in this development environment. The GitHub Actions workflow on this branch is intended to perform that build.
- No real GPU correctness, VRAM, speed, or transcription-accuracy measurements have been performed. The memory figures in the review are source-based estimates.
- The video-memory warning in patch 08 runs after model loading. It cannot prevent an out-of-memory failure during loading.
- Cross-attention scratch reuse in patch 02 does not cover the `reshapedMatMul` path.
- Native GPU shaders for K-quants Q2_K through Q6_K are not included; those tensors still expand to FP16.
- Hybrid CPU mode remains conditional on `BUILD_HYBRID_VERSION=1` and is not enabled by the normal build.
- The MEL thread fix joins the worker, but still requires stress testing under repeated start/stop, EOF, and error conditions.
- The model loader checks added here improve bounds handling, but are not a complete hostile-file audit. GGUF metadata, tensor offsets, aggregate dimensions, and all string lengths still need systematic fuzzing and validation.
- UTF-8 byte sequences split across tokenizer tokens have not been comprehensively fixed or tested.
- File-transcription Stop state now uses atomics. Other cross-thread state outside the dialog still needs a complete atomic/synchronization audit; volatile alone is not synchronization.
- Forced `ExitProcess(1)` on closing during transcription remains. Correct graceful cancellation needs a cancellation contract in the engine API and lifetime-safe UI handling; removing the forced exit without that design could create a use-after-free.
- Hallucination/repetition controls and temperature fallback thresholds have not been redesigned or validated.
- The NoContext flag in the file-VAD path resets previous-run model/prompt state once at the beginning of each runFullImpl call; the engine still carries prompt tokens between internal windows within that same call.

## Required validation before relying on it

1. Confirm the current `Reliability test build` GitHub Actions run completes successfully on Windows x64, including both DTW regression executables and the WhisperNet/WhisperPS managed-wrapper builds.
2. Confirm both `WhisperDesktop.exe` and `main.exe` build, and inspect compiler warnings.
3. Test `.bin` and `.gguf` model selection and loading with valid and deliberately truncated files.
4. Test FLAC, WAV, MP3 and supported Media Foundation inputs; compare transcript output with the baseline.
5. Test live capture with silence (including initial digital-zero buffers), low-volume speech, background noise, device loss, and repeated start/stop. The live-capture VAD remains the legacy energy/F/SFM detector; Silero is currently used for file transcription only.
6. Test all quantized embedding shader variants on actual supported GPUs and compare logits/transcripts against the non-quantized path.
7. Measure GPU memory and latency on representative models; do not treat the estimates as measured results.

A successful compile is necessary but not sufficient for a reliable transcription application.
