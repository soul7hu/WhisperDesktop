# WhisperDesktop — current testing status

Last reconciled: 2026-12-22  
Repository: `soul7hu/WhisperDesktop`  
Candidate branch: `test/reliability-patches`  
Last fully verified commit before the current candidate: `4511264890399f9236543ca11c4524766a3399c6`  
Clean-build baseline: `080e7e1037a3e5d322adf462a57e1cfe57c4da1f` (`master`, v1.0.0)

This branch is a **test candidate**, not a stable release. `master` remains untouched.

## Latest CI evidence

- **Latest fully green source build:** [reliability workflow #349](https://github.com/soul7hu/WhisperDesktop/actions/runs/50949097261), commit `4511264890399f9236543ca11c4524766a3399c6` (patches 01–54). Patch 55 is the current source candidate and is pending validation.
- Windows run #349 cleanly replayed patches 01–54 from the pinned `master` baseline, passed exact source comparison, portable logic, both DTW suites, ATL/CComObject/process tests, ONNX/VAD setup, DirectCompute shader compile/regeneration, source packaging, WebView2/editor validation, main app/examples and managed interop builds, and built both Vulkan CLIs.
- Both optional Vulkan engine packages passed: classic whisper.cpp Vulkan CLI and isolated transcribe.cpp GGUF/Vulkan CLI including its `--help` smoke test.
- Linux passed the portable, management-layer, engine-manifest and Stage 3 suites under ASan/UBSan.
- The current artifacts for this commit are available and unexpired; IDs, sizes and digests are recorded in the Patch 52 checkpoint below.

## What CI executes

| Area | Coverage |
| --- | --- |
| Clean-source patch stack | Applies patches 01–54 in the last green run; the current workflow now includes Patch 55 and validates exact candidate source contents against `patches/expected-files.txt`. |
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

- **Latest fully green reliability run:** [#341](https://github.com/soul7hu/WhisperDesktop/actions/runs/50941874143), commit `bbe97c0dc63e8730d30a84815cb5cb2654e1a6a1`. Both Windows x64 and Linux ASan/UBSan jobs passed.
- The Windows workflow applied patches 01–52 from the pinned master baseline and verified exact candidate-source parity. It passed both DTW suites, ATL/CComObject and process-lifecycle tests, shader compile/regeneration, WebView2/editor checks, the main Windows application and managed wrappers, plus both Vulkan CLI builds.
- Patch 52 adds `CrispAsrProcessAdapter.h` and portable tests for success, model release/restore, pre-start cancellation, Stop, launch failure, non-zero exit, release/restore errors, bounded process diagnostics and runner exceptions.
- `WhisperDesktop-test-x64`: artifact ID `17498733529`, 39,502,094 bytes, SHA-256 `d8b76d868fbcabfe456ce268a538feebcda40637462d9b139f249aab3c11df38`.
- `WhisperDesktop-test-source`: artifact ID `17500165862`, 13,719,095 bytes, SHA-256 `4b71eaf76f863b0f7f4b7f802c99ffd4bf4918abbae26054aeb986d2fe83cd1c`.
- Patch 52 extracts the CrispASR child-process/model-lifetime boundary only. Media Foundation WAV preparation, registry/settings/command resolution and shared output publication remain in the dialog. It is not yet the complete final standalone adapter architecture.
- Runs #338 and #339 failed on integration/test-fixture issues and were corrected; #340 was cancelled by the newer commit; #341 validates the corrected candidate. Do not describe the earlier attempts as outstanding defects.
- Still open: classic and GGUF Vulkan execution must be split into distinct concrete modules; built-in Whisper DirectCompute/DTW/VAD/audio-verification extraction; complete manual engine selection and per-engine settings; real English/Persian/music tests and actual >45-minute RTX 3050 Ti Stop/close/reopen/Resume validation. CI does not prove audio quality or physical GPU behavior.


## Patch 54 — distinct one-shot Vulkan process adapters (validation pending)

- Classic whisper.cpp and transcribe.cpp now have separate WTL-free one-shot process/result implementations.
- The classic path owns its whisper.cpp command, progress parsing, last-12-line diagnostics, integrated-to-discrete device retry, SRT read and result validation.
- The GGUF path owns the transcribe.cpp batch-JSONL command, strict one-header/one-result parser, stage progress and complete-result requirement.
- The dialog still owns audio preparation, VAD, model restoration, audio verification, fallback and final output transaction. Both engines continue to share `VulkanChunkRunner` for long recordings and resume.
- Portable tests were added for each process contract. The next full reliability workflow must validate patch replay, exact source equality, Windows app/CLI builds, Linux ASan/UBSan and artifact uploads before this stage can be marked complete.


## Patch 55 — built-in VAD timestamp restoration (validation pending)

- Packed-to-original timestamp restoration from `TranscribeDlg::transcribeBuiltin` now resides in `BuiltinVadTimeline.h`.
- Segment/token/DTW/uncertain-interval mappings, source clamp, cut-boundary ownership, zero DTW start and missing-start sentinel are portable-tested.
- Added project/filter, manifest and ordered workflow entries. Patch 55 has not yet passed Windows/Linux CI; no real GPU/audio validation is claimed.


## Patch 55 validation attempt #350 — failed replay, correction prepared

- [Run #350](https://github.com/soul7hu/WhisperDesktop/actions/runs/50996061096), commit `0bc4c64c4424f73471e18ac881d224b385ed61f5`.
- Linux ASan/UBSan job passed all portable, management, engine-manifest and Stage 3 suites, including the new VAD timeline tests.
- Windows passed checkout and initial portable tests, replayed patches 01–54, then failed while checking Patch 55 because it redundantly inserted `BuiltinVadTimeline.h` into `patches/expected-files.txt`. That manifest is copied from the candidate branch before patch replay.
- Corrective change: remove only the manifest diff from Patch 55. Keep the new helper path in the branch's `patches/expected-files.txt`; do not change the application source or the new regression tests to address this failure.
- Corrected Patch 55 now awaits a full Windows/Linux workflow. No Windows application build or device/audio validation was reached in #350.
