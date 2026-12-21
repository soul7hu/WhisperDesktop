# WhisperDesktop — current testing status

Last reconciled: 2026-12-21  
Repository: `soul7hu/WhisperDesktop`  
Candidate branch: `test/reliability-patches`  
Candidate commit at reconciliation: `de1b1a313a53c1330e1f680be4d0b7bfe0e2f44e`  
Clean-build baseline: `080e7e1037a3e5d322adf462a57e1cfe57c4da1f` (`master`, v1.0.0)

This branch is a **test candidate**, not a stable release. `master` remains untouched.

## Latest CI evidence

- **Last fully green build:** [run #299](https://github.com/soul7hu/WhisperDesktop/actions/runs/50781830324), commit `89da63ea48e9afc3b5f801ce1e9568fcf5499dad`. It completed clean patch replay, exact source comparison, portable ASan/UBSan tests, DTW regression tests, ATL/CComObject and Stage 3 Windows filesystem/journal tests, DirectCompute shader compile/regeneration, main Windows application and managed wrapper builds, both Vulkan CLI builds, and artifact uploads.
- **Current candidate validation:** [run #305](https://github.com/soul7hu/WhisperDesktop/actions/runs/50791070373), commit `de1b1a313a53c1330e1f680be4d0b7bfe0e2f44e`, was still in progress at the time this file was updated. It had passed portable tests with ASan/UBSan, clean patch replay/exact source comparison, both DTW suites, ATL/CComObject and Stage 3 Windows file/journal smoke tests, shader compile/regeneration, source packaging, WebView2/editor validation, `WhisperDesktop.exe`/main examples, and managed wrappers. The optional whisper.cpp Vulkan build was the active step; transcribe.cpp Vulkan and artifact uploads had not yet been confirmed.
- Run #305 must not be called fully green until the workflow reports success and the artifacts are uploaded.

## What CI executes

| Area | Coverage |
| --- | --- |
| Clean-source patch stack | Applies patches 01–36 to the pinned master baseline and verifies exact candidate source contents against `patches/expected-files.txt`. |
| Portable logic | VAD planning, decode fallback, job coordination, engine planning/adapter mapping, settings migration, engine manifest and Stage 3 chunk/journal logic. |
| Sanitizers | Portable logic/management/engine-manifest/Stage 3 tests under AddressSanitizer and UBSan on Linux. |
| DTW | Capture-layout regression; upstream-reference DTW path, frame ranges and word-boundary tests. |
| Windows lifetime/filesystem | ATL module and CComObject lifetime; output transaction; WAV inspection/slicing; exclusive job workspace lease; atomic checkpoint SHA-256; resume with refreshed job ID; checkpoint corruption invalidation. |
| Windows build | ONNX Runtime/VAD SDK setup, DirectCompute shader compile and regeneration, WebView2/editor validation, WhisperDesktop/main examples, managed wrappers, whisper.cpp Vulkan and transcribe.cpp Vulkan. |
| Artifacts | Patched source archive and Windows x64 test binaries uploaded after successful builds. |

## Implemented safeguards represented in this candidate

- Transactional output: stopped/failed/empty jobs do not replace an existing transcript; publication is serialized against cancellation.
- Audit sidecar publication follows transcript publication; audit failure does not invalidate a successfully published transcript.
- Engine settings are preserved across selection; CrispASR model download remains opt-in for fresh settings.
- DTW start/end boundaries propagate through native/managed APIs; missing DTW start does not confuse a valid zero-time start; word text is preserved with a segment-time fallback when alignment is unavailable.
- File VAD defaults off and is advisory/fail-open; singing/music may be missed, so normal full-file Whisper remains the recommended path for songs.
- Repetition and audio-verification decisions are conservative; real refrains at distinct timestamps are retained.
- Stage 3 has timeline-aware chunk planning, exclusive core ownership, a versioned identity-bound job journal, atomic checkpoints, workspace lease, hash verification and resume.
- WAV slice allocation failure returns `E_OUTOFMEMORY`; completed-workspace cleanup uses RAII and catches allocation failures.
- Stage 4 includes an in-window result panel, explicit replace/numbered-copy/cancel choices and an audio-review surface; user-device interaction still needs validation.
- Stage 2 now routes CrispASR through the common adapter registry and extracts deterministic command construction into WTL-free `CrispAsrCommand.h`.

## Important limitations — not silently marked fixed

- No physical-GPU or real-audio accuracy/performance validation is proven by CI. In particular, do not infer RTX 3050 Ti performance, VRAM use, Persian/English quality, music/refrain parity, or backend fallback behavior from a green build.
- The Stage 3 CI tests validate file/journal primitives, not a real >45-minute recording, a real interruption/resume cycle or subtitle parity after a complete multi-chunk run.
- The current per-chunk Vulkan approach launches a separate CLI process per chunk and reloads the model for each chunk. This is a known performance trade-off, not yet optimized.
- Valid/truncated GGUF and legacy GGML model fuzzing, FLAC/WAV/MP3/Media Foundation edge cases, live capture device-loss stress, UTF-8 split-token testing, broad concurrency review and hostile metadata fuzzing remain.
- The video-memory warning is after model load and cannot prevent load-time OOM.
- K-quants Q2_K–Q6_K are not all native GPU shader paths; some expand to FP16. `reshapedMatMul` scratch reuse and hybrid CPU build coverage remain.
- The MEL thread fix joins the worker, but repeated start/stop, EOF and error stress tests remain.
- NoContext prompt semantics still need review for internal windows within one `runFullImpl` call.
- F6 BOM/CRLF normalization remains partially outstanding; avoid broad source-format churn until the remaining cases are mapped.
- CrispASR command construction is now portable-tested, but actual CrispASR process behavior and GPU/backend compatibility still need real-device checks.

## Required next validation

1. Test real English and Persian recordings on the target GPU with the expected built-in `.bin` and Persian-tuned GGUF models.
2. Test songs with genuine repeated refrains on the normal full-file path; separately measure optional VAD behavior without making it the default.
3. Test a real recording longer than 45 minutes, stop/resume after several completed chunks, corrupted checkpoints and changed job identity.
4. Test Unicode/spaced paths, output collision choices, cancellation during each external process, Whisper model restoration and empty/failed external-engine output.
5. Measure wall time, model-load overhead, peak RAM/VRAM, speed and output parity before considering process residency or different chunk sizing.

For the review provenance and withdrawn findings, see [REVIEWS-AND-AUDITS.md](REVIEWS-AND-AUDITS.md). The full historic senior report remains in [AUDIT-FINDINGS.md](AUDIT-FINDINGS.md).
