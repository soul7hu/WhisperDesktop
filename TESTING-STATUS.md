# WhisperDesktop — current testing status

Last reconciled: 2026-12-22  
Repository: `soul7hu/WhisperDesktop`  
Candidate branch: `test/reliability-patches`  
Candidate commit at reconciliation: `de1b1a313a53c1330e1f680be4d0b7bfe0e2f44e`  
Clean-build baseline: `080e7e1037a3e5d322adf462a57e1cfe57c4da1f` (`master`, v1.0.0)

This branch is a **test candidate**, not a stable release. `master` remains untouched.

## Latest CI evidence

- **Last fully green build:** [run #299](https://github.com/soul7hu/WhisperDesktop/actions/runs/50781830324), commit `89da63ea48e9afc3b5f801ce1e9568fcf5499dad`. It completed clean patch replay, exact source comparison, portable ASan/UBSan tests, DTW regression tests, ATL/CComObject and Stage 3 Windows filesystem/journal tests, DirectCompute shader compile/regeneration, main Windows application and managed wrapper builds, both Vulkan CLI builds, and artifact uploads.
- **Run #305:** canceled when a documentation update pushed a new candidate commit. Before cancellation, it passed portable ASan/UBSan, clean patch replay/exact source comparison, both DTW suites, ATL/CComObject and Stage 3 file/journal tests, shader checks, WebView2/editor validation, main app and managed wrappers; the whisper.cpp Vulkan step was active. It did not complete optional Vulkan builds or artifact uploads.
- **Run #306:** documentation-reconciliation commit validation. It passed the same portable tests, clean reconstruction/exact source comparison, DTW and ATL/Stage 3 tests, shader checks, editor checks, main application and managed wrappers; the whisper.cpp Vulkan build was active at the last check. The process-runner patch commit below supersedes it and triggers a new full run.
- Do not call either run #305 or #306 fully green; neither completed both optional Vulkan builds and artifact uploads.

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
- Stage 2 routes CrispASR through the common adapter registry, extracts deterministic command construction into WTL-free `CrispAsrCommand.h`, and now extracts the shared Win32 child-process runner into WTL/ATL-free `ExternalProcessRunner.h` with Windows child-process tests. Run #307 must validate this latest process-runner change.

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


- **Current source-change validation:** patch 37 contains the shared process-runner extraction and Windows tests for captured output, nonzero exit, callback stop and cancellation. Its new workflow run is the required validation; results are not yet available at documentation time.


## Stage 2 settings resolution (patch 38)

Registry settings/defaults and the special automatic-model/backend rules are now handled by the WTL-free `CrispAsrCommand::resolveSettings` helper. Portable tests cover default values, auto/download combinations, backend omission for a custom model, Persian hotwords and extra-flag cleanup. The next full reliability run must validate this patch before further extraction.


- **Patch 38 first attempt:** run #308 stopped at portable management-test compilation because a newly introduced local `autoResolution` variable was missing its `auto` declaration. The helper header and other portable test target compiled. The test and patch hunk are corrected in the follow-up commit; the new workflow run is the validation gate.

- Run #309 compiled the management tests but one assertion expected one space between the extra-flag lines. The pre-refactor code replaces CR and LF independently, so its exact output has two spaces; that legacy behavior is retained and the test expectation is corrected.

- Run #310 failed at the main MSVC compile with C2374/C2086: duplicate `modelArg`. Patch 38 has been regenerated against the patch-37 baseline to remove the inherited declaration while preserving its `toShortAnsiPath` call; the next run verifies the corrected patch application and full build.


## Current patch 39 candidate

Patch 39 adds the `ScopeExit`-based CrispASR model restoration guard plus portable coverage for exception unwinding and explicit restore/dismiss. Run #311 validated patch 38 only; patch 39 requires its own full reliability workflow run. Do not mark it complete until that run succeeds and artifacts are uploaded.


## Stage 2 process-result classification (patch 40)

CrispASR's post-process result mapping has moved into `CrispAsrCommand::classifyProcessResult`, a portable helper that distinguishes stop/cancel, launch failure, nonzero exit and success, and joins diagnostic lines for a nonzero exit. The dialog retains Win32 process execution, HRESULT mapping, error display, output file handling and model restoration. Portable tests cover all result classes. The full reliability workflow must validate patch 40 before further extraction.


## Stage 2 shared Windows short-path utility (patch 41)

The old `toShortAnsiPath` body is now in WTL-free `WindowsShortPath.h`; the dialog keeps a small `CString` bridge so both Vulkan and CrispASR call sites remain unchanged. Windows ATL tests cover ASCII paths and a Unicode directory, accepting only a printable ASCII short path or a clean failure if 8.3 names are unavailable. Patch 41 needs the full Windows/sanitizer/Vulkan workflow.


## Stage 2 CrispASR executable locator (patch 42)

The two-layout CrispASR install lookup now lives in WTL-free `CrispAsrEngineLocator.h`. It preserves the original search order and keeps the dialog's user-facing missing-install error. ATL Windows tests cover both candidate paths through an injected probe, preferred-path priority, missing installation, empty application directory and a real Win32 file existence check. Patch 42 requires the full workflow, including both Vulkan builds and artifact uploads.


## Current validation checkpoint — December 22, 2026

- **Latest fully green reliability run:** [#336](https://github.com/soul7hu/WhisperDesktop/actions/runs/50932343935), commit `e4158d0a845d8a89d1c771a2c143453ca21d8678`. It reconstructed patches 01–50 from the pinned master baseline and passed exact-source comparison.
- Both Windows x64 and Linux ASan/UBSan jobs passed. Windows passed ATL/CComObject tests including the new production `VulkanChunkRunner` lifecycle test, main app and managed wrappers, both classic whisper.cpp and transcribe.cpp Vulkan CLI builds, shader checks, WebView2/editor JS validation, and uploaded both source and x64 artifacts.
- `WhisperDesktop-test-x64`: ID `17495383087`, 39,498,188 bytes, SHA-256 `efc92628d8380b0bbc52a034cd95edfcfcfeac3969bc74ccae2a04f2e180012e`, expires 2027-01-21.
- `WhisperDesktop-test-source`: ID `17496045285`, 13,704,786 bytes, SHA-256 `e4e629e21a7634d9f849e0478d712fdd62cd24badfbd7790e8c192fca6a21d07`, expires 2027-01-21.
- Patch 50 extracts the exact production chunk orchestration used by the app into `VulkanChunkRunner.h`; Windows integration tests invoke it for classic SRT and GGUF JSONL with deterministic mock processes. This tests orchestration and checkpoint semantics, not audio transcription quality or physical GPU/runtime.
- Earlier failed runs #333–#335 were corrected (callback signature, local-name/test conversion, then explicit std::wstring-to-CString boundary conversion); #336 passes on the corrected final source.
- Patch 51 is prepared as the next unvalidated candidate: WTL-free `EngineDispatcher.h` with portable tests for adapter selection and Vulkan-only fallback. Do not mark it green until its own ordered patch replay and full workflow succeeds.
- External gates remain: real English/Persian/music calibration and actual >45-minute RTX 3050 Ti stop/close/reopen/resume test.
