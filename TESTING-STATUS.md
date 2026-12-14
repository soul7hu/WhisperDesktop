# Reliability test branch: status and limits

Base: `soul7hu/WhisperDesktop` commit `080e7e1037a3e5d322adf462a57e1cfe57c4da1f` (`v1.0.0`).

This branch is a test candidate. It is not a verified stable release.


**A-09/A-07 implementation:** the upstream-compatible DTW path and word-boundary changes were committed at `c39fcba2ae67c00b4cc682eb47cdaae10692c88a`. The follow-up missing-boundary sentinel fix and zero-time regression coverage are in `bda54bf99e919079206d7c90b81fd04cdfdc322b`. Final Windows x64 CI run [49340600502](https://github.com/soul7hu/WhisperDesktop/actions/runs/49340600502) passed all pipeline stages. This branch remains a test candidate; do not promote it until the remaining runtime checks below are completed.

## Included changes

- Optional Silero VAD v6.2.1 ONNX preprocessing on file transcription; Whisper still uses the existing DirectCompute GPU model.
- Empty VAD results produce an empty output and an explicit "No speech detected" message; there is no implicit full-file fallback.
- File-transcription Stop requests are atomic and checked during VAD inference and between Whisper speech intervals.
- Silero speech intervals are capped and split at the longest available internal silence; the final VAD audio crop is padded so Whisper does not silently skip a final sub-second tail.
- ONNX Runtime is delay-loaded, so the Whisper-only path can start when its optional runtime DLL is absent.
- Live capture still uses the legacy energy/F/SFM detector, with digital-silence calibration samples ignored and the learned noise floor retained across PCM buffer resets (zero-level frames no longer reduce the calibrated energy floor).
- DTW dynamic programming now uses the complete origin-to-end cost-matrix path and the same strict-comparison tie handling as upstream whisper.cpp.
- DTW results now carry token start and end boundaries through the native API and both managed wrappers. The COM interface identifier is versioned for the updated structure.
- Word-level SubRip cues use the first token's DTW start and last token's DTW end, clamp to their segment, fall back to ordinary token times when DTW is unavailable, and skip zero-duration cues. The last token receives an explicit final-window boundary. An unavailable DTW start uses `UINT64_MAX` (`TimeSpan.Ticks == -1`), so a valid start at time zero is preserved.
- Added CPU regression tests for upstream-reference path cases, token frame ranges, ABI size, DTW/fallback interval handling, segment clamping, zero-duration rejection, missing-start fallback, and valid zero-time DTW starts.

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

- A clean Windows Server 2025 / MSVC x64 CI build completed successfully in GitHub Actions run [49340600502](https://github.com/soul7hu/WhisperDesktop/actions/runs/49340600502), including reconstruction and verification of all 61 patched source files, both DTW regression executables, DirectCompute shader compilation/regeneration, `WhisperDesktop.exe`, `main.exe`, both managed interop wrappers, and both artifact uploads. The build log contained 159 warnings, none in the changed DTW/timing files; there were no compiler errors.
- No end-to-end transcription run against real audio on a physical GPU has yet been performed for these DTW changes. The CPU golden-path and word-boundary tests validate the deterministic helper logic, not the model's real cross-attention output.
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

1. **Completed:** GitHub Actions run [49340600502](https://github.com/soul7hu/WhisperDesktop/actions/runs/49340600502) passed clean patch reconstruction, 61-file source verification, the three-case A-01 DTW capture test, the upstream-reference DTW/word-timing suite (including missing-start and valid-zero cases), DirectCompute shader compilation/regeneration, native x64 builds, managed-wrapper builds, and artifact uploads.
2. **Completed:** `WhisperDesktop.exe` and `main.exe` built successfully. The build reported 159 warnings, none in the changed DTW/timing files; no compiler errors occurred.
3. Test `.bin` and `.gguf` model selection and loading with valid and deliberately truncated files.
4. Test FLAC, WAV, MP3 and supported Media Foundation inputs; compare transcript output with the baseline.
5. Test live capture with silence (including initial digital-zero buffers), low-volume speech, background noise, device loss, and repeated start/stop. The live-capture VAD remains the legacy energy/F/SFM detector; Silero is currently used for file transcription only.
6. Test all quantized embedding shader variants on actual supported GPUs and compare logits/transcripts against the non-quantized path.
7. Measure GPU memory and latency on representative models; do not treat the estimates as measured results.

A successful compile is necessary but not sufficient for a reliable transcription application.


## Runtime crash diagnosis and follow-up

- The user reported `0xC0000005` at `WhisperDesktop.exe` offset `0xCA5B` while file VAD was enabled. Disassembly of the exact Windows x64 artifact maps this instruction to construction of `CComObject<VadSpeechAudioBuffer>`. The instruction dereferences the ATL module pointer before calling its module-lock method.
- The application startup previously called `CoInitializeEx` but never initialized a WTL `CAppModule`/ATL module. `CComObject` increments the ATL module lock count in its constructor, so the missing module initialization explains the null-pointer access.
- The follow-up initializes a `CAppModule` before application startup and keeps it alive until `AppState` and all dialogs have been destroyed. A focused Windows CI smoke test now exercises `CAppModule::Init` plus `CComObject::CreateInstance`/`AddRef`/`Release`.
- This fixes the code-level crash path identified from the reported fault offset; it still requires confirmation with VAD enabled on the user's Windows machine.


## Fail-open VAD and word-text preservation

- Silero VAD now defaults to off, including on first launch when the bundled ONNX model is present. The preference key was versioned so an earlier saved VAD-enabled state does not silently re-enable the experimental path after upgrade.
- VAD is advisory: detector errors, zero detected regions, unusable regions, failed/too-short chunk runs, or a zero-segment result fall back to the original full-file Whisper transcription path. After a chunked attempt has begun, the fallback creates a fresh Whisper context so no partial-run state is reused.
- The UI labels Silero VAD as experimental and warns that it may miss singing/music. Regular full-file transcription remains the default and recommended path for songs.
- Word-level SRT generation no longer discards recognized word text when both DTW and token timestamps are invalid; it uses the enclosing segment interval as a last-resort cue. Regression coverage was added for this fallback.
- These safeguards do not prove that VAD cannot omit part of a recording when it detects only some regions. The VAD path remains experimental until representative song and speech tests establish transcript parity with the regular path.


## Quantized decoder embedding performance rollback

- Restored the original FP16 handling for `decoder.token_embedding.weight`, which is used by both decoder embedding lookup and output-logit projection. The rest of the supported native-quant tensor paths remain enabled.
- Rationale: this very large matrix was moved from FP16 to native quantized shaders in the experimental branch without an RTX 3050 Ti performance comparison. The conservative path restores the known upstream behavior until real-device measurements justify the tradeoff.
- CI verifies compilation and patch reconstruction only. Transcription speed and accuracy still require an apples-to-apples run on the target GPU.
