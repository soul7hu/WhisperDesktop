# WhisperDesktop project handoff

Last reviewed: 2026-12-21
Active work branch: `test/reliability-patches`
Default branch: `master` (do not modify as part of this test-stage work)
Current branch HEAD at review: `de1b1a313a53c1330e1f680be4d0b7bfe0e2f44e`
Clean-build baseline: `080e7e1037a3e5d322adf462a57e1cfe57c4da1f`

This file is the continuity record for future work sessions. Update it after substantial implementation stages, workflow fixes, and decisions. It complements (does not replace) `ARCHITECTURE-OVERHAUL.md`, `RELIABILITY_NOTES.md`, `TESTING-STATUS.md`, and the numbered patch history.

## 1. Project intent and non-negotiable decisions

The current effort is a controlled refactor and reliability overhaul, not a rewrite.

- Keep the existing application and inference paths in C++17 for this overhaul. Do not start a Rust migration without a new, concrete reason and a separate decision.
- Preserve the built-in Whisper DirectCompute/GPU path. Do not silently move work to CPU or replace the known working GPU implementation.
- Keep the built-in Whisper, whisper.cpp Vulkan, transcribe.cpp GGUF Vulkan, and CrispASR engines distinct. A fix or upgrade in one engine does not automatically apply to another.
- Introduce management boundaries around the existing engines before considering deeper rewrites.
- Keep the existing RTL-aware transcript editor; extend it rather than replacing it.
- A stopped or failed job must not replace an existing transcript. Resume must verify source/model identity and every reused checkpoint.
- Do not change `master` while implementing or validating this candidate. The workflow reconstructs the candidate from a pinned clean baseline plus ordered patches.
- Prefer small, reviewable commits and run the complete reliability workflow after source/patch-stack changes. Do not claim real-audio or GPU validation from CI compilation alone.

## 2. History and implementation progression

The work has proceeded in several connected tracks, not only the four architecture stages below:

1. Re-established the original English WhisperDesktop interface and preserved the FLAC-capable v1.0.0 baseline.
2. Audited the old built-in engine and identified reliability problems in decode fallback, VAD/audio handling, model loading, MEL shutdown, token timing, and output publication.
3. Added a reproducible clean-source build: a pinned `master` base, ordered numbered patches, an expected-source manifest, and CI verification that applying the patches recreates the source branch.
4. Preserved distinct inference routes: built-in Whisper, optional classic whisper.cpp Vulkan, optional transcribe.cpp GGUF Vulkan, and optional CrispASR.
5. Added/updated the reliability, DTW, word timing, Vulkan, GGUF, VAD, audio verification, management, chunk/resume, result-panel, and audio-review work described below.
6. Added upstream tracking and exact external build pins. Upstream updates are review-only; they must not silently overwrite the local built-in engine.

The user's longer-term goal is dependable personal transcription, particularly Persian/English and long recordings, with GPU acceleration retained and no regressions in the working paths.

## 3. Architecture-stage status

### Stage 0 — Output safety and settings protection

**Core implementation is in place.**

- Per-job output staging/transaction and a single owner for publication/cleanup.
- Explicit Completed / Stopped / Failed outcomes.
- Cancellation serialized against the publication boundary.
- Only completed jobs with usable output are published.
- Audit sidecar publication follows transcript publication.
- Existing engine preferences are preserved when another engine is selected.
- New CrispASR model downloads are opt-in for fresh settings.

Continue to test file collisions, cancellation immediately before commit, empty output, and preservation of an existing transcript.

### Stage 1 — Quality guards and reliability

**Core implementation is in place; real-audio coverage remains necessary.**

- Retry exhaustion no longer promotes a rejected best candidate as if it were valid.
- Repetition checks are conservative: periodic loops inside a decode window can trigger retry, while near-identical text across adjacent windows is preserved as potentially genuine repeated speech/lyrics.
- Digital-silence map and uncertain-interval recording are integrated.
- Audio verification is transactional and distinguishes checked/repaired/preserved/inconclusive/not-checked outcomes.
- Text-only suspect pre-scan happens before loading full PCM for audio verification.
- Audit report writes are staged atomically; an audit-write warning does not invalidate a successfully published transcript.
- Stop/close handling was hardened so worker completion is awaited before dialog teardown.

Do not turn every repeated phrase into a hallucination. Genuine refrains and repeated speech must remain possible.

### Stage 2 — Management layer and engine integration

**Foundation and dispatch integration are in place; a deeper extraction follow-up remains.**

- WTL-free job coordination with job IDs, Preparing/Running/Verifying/Committing states, cancellation, progress events, and a serialized commit boundary.
- Pure engine planning for built-in Whisper, whisper.cpp Vulkan, transcribe.cpp Vulkan, and CrispASR, including fallback reasons.
- Typed version-1 settings snapshot and non-destructive migration marker; old registry values remain preserved.
- Adapter interface/registry and portable tests.
- Selected engines dispatch through registered adapters. The callback adapter maps legacy HRESULT-style entry points to Completed / Cancelled / Unsupported / Failed. Vulkan Unsupported remains a controlled fallback to built-in Whisper.
- Packaged optional Vulkan executables have a SHA-256 manifest and runtime verification. Manual installs without a manifest remain supported for compatibility.

**Remaining refinement:** concrete extraction of the four legacy engine implementations into fully independent adapter classes. Do this incrementally; do not make a broad rewrite merely to satisfy the abstraction.

### Stage 3 — Long-recording chunking and crash-safe resume

**Chunk/resume foundation is integrated and the current CI build is green. Real long-recording validation remains.**

- Portable timeline-aware chunk planning with overlap and exclusive core ownership.
- Merge removes only near-identical text at the same timestamp; real repeated refrains at distinct times are retained.
- Versioned job journal records full resume identity: source/model fingerprints, output, engine, language, translation/VAD profile, and exact chunk plan.
- Windows workspace lease, atomic journal/checkpoint publication, SHA-256 checkpoint validation, WAV inspection/slicing, and recovery helpers.
- The Vulkan path uses journaled chunk processing for prepared WAV recordings longer than 45 minutes. Short recordings remain on the existing one-shot path.
- A successful run publishes the transcript and removes the workspace. Stop/interruption retains completed chunks. Corrupt or mismatched checkpoints are recomputed, not trusted.
- VAD packed-time mapping is applied after chunk merge to restore original source timestamps.
- Windows smoke tests cover publication, WAV slicing, exclusive workspace locking, checkpoint hashes, resume with a refreshed job ID, and invalidation after corruption.
- RAII/scope-exit restoration attempts Vulkan model restoration across exceptional exits.

**Known performance trade-off:** the current runner launches a separate CLI process for each chunk, so the CLI reloads its model for each chunk. Checkpointing avoids repeating completed chunks, but a resident CLI/model process may be a later optimization. Measure this before changing it.

### Stage 4 — Results, output choices, and audio review

**Implementation is in place and reconstructed/compiled by current CI. User-device behavior still needs validation.**

- Persistent in-window result panel for initial, running, failed, stopped/no-speech, and successful states.
- Successful results expose selected engine, duration, processing time/speed, verification/VAD notes, and final output path.
- Open-transcript action is enabled only after successful publication.
- Existing-output prompt offers Replace, numbered copy, or Cancel with the exact destination shown.
- Native audio-review surface presents preserved/repaired repeated spans and uncertain built-in Whisper intervals, with reasons and A/B preview clips generated from PCM already in memory.
- Preview files are temporary and cleaned on the next job or when the transcription window closes.
- The existing RTL-aware editor remains the editing surface.

Do not replace working RTL logic or the transcript editor during further review.

## 4. Current branch, patch-stack, and CI state

- Branch: `test/reliability-patches`.
- Clean-source build starts from `080e7e1037a3e5d322adf462a57e1cfe57c4da1f`.
- The reliability workflow applies patches `01` through `36` in order. Patch `00` is historical, not an additional applied patch.
- `patches/expected-files.txt` verifies that the patch stack reproduces the source files in the candidate branch.
- `scripts/regenerate_patches.py` documents how to preserve patch history and generate new patch boundaries. Do not regenerate historical patches casually or move the baseline without a deliberate migration.
- Last fully successful reliability run at this handoff: [run #299](https://github.com/soul7hu/WhisperDesktop/actions/runs/50781830324), commit `89da63ea48e9afc3b5f801ce1e9568fcf5499dad`, **success**. It passed the full ordered patch stack, exact source comparison, portable ASan/UBSan tests, DTW and ATL/Stage 3 Windows smoke tests, shaders, main app, managed wrappers, both optional Vulkan CLI builds, and artifact uploads.
- Current candidate commit: `de1b1a313a53c1330e1f680be4d0b7bfe0e2f44e`. Run #305 is validating it. At last review it had passed portable ASan/UBSan, clean patch replay/exact comparison, DTW suites, ATL/Stage 3 file/journal smoke tests, shader regeneration, editor checks, main app and managed wrappers; the whisper.cpp Vulkan tool build was active, with transcribe.cpp Vulkan and artifact upload pending.
- Artifacts from run #299: `WhisperDesktop-test-x64` (~39.5 MB) and `WhisperDesktop-test-source` (~13.6 MB). They are test artifacts, not a promoted stable release.
- The upstream-watch workflow is read-only and its successful runs do not mean upstream changes were merged.

### Version-only correction (December 21, 2026)

The master resource file and test candidate now both report 1.0.0. The clean-build result had been inheriting 1.11.0 from the full resource-file replacement inside patch 34. The correction was folded directly into the four added version-resource lines in patch 34, and the workflow now asserts that all four resource values are 1.0.0 and rejects the old 1.11.0 values.

The verified diff from the previously green run #293 to #296 contains only:
- `Examples/WhisperDesktop/WhisperDesktop.rc`: four version-resource values changed from 1.11.0 to 1.0.0.
- `patches/34-audio-review-surface.patch`: the same four added resource lines corrected so clean reconstruction retains 1.0.0.
- `.github/workflows/reliability-test.yml`: a 16-line version assertion.

No transcription engine, audio pipeline, VAD, UI behavior, model selection, chunking, or other application logic was changed for this version correction. Temporary patch 35 was removed; do not reintroduce it.

## 5. Immediate handoff from the previous chat

The previous chat ended while investigating a Windows compile failure described as unqualified `VulkanCli` and `VadPlan` types in the `runVulkanChunks` helper signature.

**Repository verification at current HEAD:** this exact failure is already absent from the checked-in source. The helper signature in `Examples/WhisperDesktop/TranscribeDlg.cpp` uses:
- `WhisperDesktop::VulkanCli::Options`
- `std::vector<WhisperDesktop::VadPlan::Chunk>`
- `std::vector<WhisperDesktop::VulkanCli::Cue>`

Run #296 compiled `WhisperDesktop.exe` and `main.exe` successfully, and its Windows job passed. Do not make a duplicate namespace-qualification patch on top of this green HEAD. If a later, newer commit reproduces the diagnostic, first inspect that exact commit's code and job log; do not assume the previous source state is still current.

## 6. Next work — safest order

1. **Resume from the green Stage 3/4 candidate, not from a stale failure log.** Confirm the checked-out branch and HEAD before every implementation change.
2. **Review the Stage 3 runtime path** in `TranscribeDlg.cpp`, `WavChunk.h`, `JobWorkspace.h`, `JobJournal.h`, `ChunkPlan.h`, and `VulkanCli.h`. Focus on interruption, lease lifetime, atomic checkpoint writes, invalid/missing chunk results, output publication, timeline mapping, and fallback behavior.
3. **Run targeted Windows tests** for >45-minute WAV chunking, interruption after several chunks, restart/resume, corrupt checkpoint, changed source/model/output/language/VAD profile, cancellation during a child process, and no replacement of an existing transcript.
4. **Measure performance on the user's actual GPU** before changing chunk duration, overlap, engine selection, or the per-chunk CLI process model. Record wall time, model-load overhead, peak VRAM/RAM, and subtitle parity.
5. **Validate actual recordings and models:** Persian tuned GGUF Q8_0 and a known supported classic `.bin`, English and Persian, silence, speech, songs/genuine refrains, Unicode/spaced paths, FLAC/WAV/MP3/Media Foundation inputs, word/segment SRT, and cancellation/restoration. Preserve DirectCompute acceleration for the built-in engine.
6. **Complete Stage 2 adapter extraction** only after Stage 3 behavior is stable; migrate one engine at a time behind the existing tested adapter interface.
7. **Revisit Stage 4 usability** only for concrete issues found in real use. Queueing, drag-and-drop, headless jobs, and a model manager are later additions, after the job system and current workflows are stable.
8. Update this document and `TESTING-STATUS.md` with what was actually tested, the exact commit/build, and any remaining failures. Keep source/CI evidence separate from user-device evidence.

## 7. Validation caveats — do not overclaim

A green CI run proves that the clean patch stack reconstructs, portable/regression tests pass, and the tested Windows/Linux build steps pass. It does not by itself prove transcription accuracy, stable performance, correct GPU behavior on every device, no long-run memory leaks, or exact Persian/music output quality.

The previous reliability notes list additional unresolved areas, including full model-loader hostile-input/fuzz testing, comprehensive UTF-8 token-boundary handling, broad cross-thread synchronization review, stress testing MEL shutdown, actual GPU measurements, and complete real-audio parity testing. Reconcile those notes against later commits/tests before marking any item complete.


## 8. Stage 3 reliability hardening

- WAV chunk slicing now handles allocation failure explicitly, returning `E_OUTOFMEMORY` rather than allowing an exception to escape a `noexcept` function and terminate the application.
- Completed-workspace cleanup now guards dynamic allocations and uses an RAII search handle so an allocation failure cannot terminate a completed transcription or leak the directory-search handle. Cleanup remains best-effort if the system cannot delete a file.
- Both fixes are folded directly into `patches/32-chunk-resume-foundation.patch`, where the two files are first introduced. This keeps the clean-source reconstruction deterministic and avoids a follow-up patch targeting an intermediate file state.
- Build #298 exposed the previous patch-layering mistake during clean reconstruction; portable tests passed, but the Windows clean-source stage rejected the extra patch. The follow-up approach removes patch 35 and applies these changes as part of patch 32.


## 9. Stage 2 adapter-dispatch consistency

- The direct CrispASR early return has been removed. CrispASR now reaches the same registered callback-adapter dispatch as built-in Whisper and both Vulkan engines; the underlying CrispASR implementation and its model/GPU settings remain unchanged.
- Added a portable assertion that the CrispASR callback adapter reports completion and invokes its underlying implementation exactly once.
- The complete Windows workflow is required to validate clean patch replay, application compilation and portable tests before continuing to deeper adapter extraction.


## 10. Stage 2 CrispASR command isolation

- Extracted CrispASR CLI argument construction into the WTL-free `CrispAsrCommand.h` helper. Its inputs are a plain C++17 options structure; it shares the tested Windows argument quoting routine from `VulkanCli.h`.
- The dialog remains responsible for reading registry settings, preparing short/ASCII-compatible model paths, writing the optional UTF-8 hotwords file, launching/terminating the child process, restoring the Whisper model, and copying output. This deliberately isolates only deterministic command serialization in this step.
- Portable management tests cover executable/model paths with spaces, backend selection, GPU/VAD/aligner options, word-level SRT, extra flags, and output-extension mapping. The complete CI build is required before proceeding to process-runner extraction.

- The first patch-36 validation attempt showed that a case-sensitive filename sort reordered unrelated manifest entries. The corrected patch now preserves the existing manifest order and inserts only `Examples/WhisperDesktop/CrispAsrCommand.h`. The helper also keeps the original case-insensitive handling of `default` quantization and `auto` GPU backend values.

- The manifest insertion is placed immediately after `ChunkPlan.h`, preserving the existing path order exactly; no other manifest paths are reordered.

- The clean-build workflow copies `patches/expected-files.txt` from the candidate branch before applying numbered patches. The manifest is build metadata and must not itself be modified by patch 36; the updated 109-file manifest is supplied directly by that copy step.

- The first Windows compile of patch 36 caught that `crispAsrLanguage` had been declared inside the old inline command builder. Its registry read is now explicitly retained before filling `CrispAsrCommand::Options`; the selected language and auto fallback remain unchanged.


## 11. Reviews and audit reconciliation

See [REVIEWS-AND-AUDITS.md](REVIEWS-AND-AUDITS.md) for the review/document map, numbered-patch history, and current status of F1–F6 and withdrawn findings. The original `AUDIT-FINDINGS.md` is preserved as a historical report at `4897149`, with a new current-candidate reconciliation appended to §10.

Important reconciliations:
- The separate arena branch Phase 2 commit `e09c1bf` is not a commit merged into this branch; equivalent architecture work was independently implemented in patches 30–36.
- F1–F4 are resolved in the current patch/build workflow; F5 is fixed in current MEL source; F6 is partially unresolved.
- The current close handler asks whether to stop and waits for the worker completion callback. The old forced-`ExitProcess` audit warning is stale.
- The current workflow runs portable and Windows regression suites and is source-read-only; the old “CI runs zero tests and pushes its own source fixes” warning is historical.

## 12. Next Stage 2 extraction

After run #305 is fully green, continue with the shared external-process runner:
- move the Win32 child-process/job-object/pipe/cancellation code out of the WTL/ATL dialog into a WTL-free helper;
- retain child job-object containment, hidden output capture, callback line parsing, exit-code reporting and cancellation semantics;
- add Windows smoke tests for successful output, nonzero exit, and cancellation;
- then extract the CrispASR/Vulkan adapter implementations incrementally. Do not alter engine command lines, backend/GPU selection, model restore behavior, or chunk/resume while moving this shared runner.


## 13. Stage 2 shared external-process runner

- Extracted the shared hidden Win32 child-process runner used by CrispASR and both Vulkan engines into WTL/ATL-free `ExternalProcessRunner.h`. The helper owns Win32 handles with a small RAII wrapper.
- Preserved suspended process creation, job-object kill-on-close containment, inherited stdout/stderr pipe capture, line callbacks, the 32 MiB pending-line ceiling, exit-code reporting and atomic cancellation behavior.
- Windows ATL/Stage 3 smoke tests now also launch the test executable as a child: they verify captured lines, a nonzero exit code, callback-requested stop, and cancellation of a long-running child.
- This step does not change engine command lines, backend/GPU selection, Whisper model unload/restore or chunk/resume behavior.


## 14. Stage 2 CrispASR settings resolution

- Moved CrispASR registry-value defaults and deterministic settings rules into WTL-free `CrispAsrCommand::resolveSettings`.
- Preserved all existing registry keys and defaults: model `auto`, backend `parakeet`, language `auto`, threads `4`, GPU backend `auto`, plus all existing string and boolean options.
- Preserved special `auto` rules: both automatic model/backend resolve to concrete backend `parakeet`; automatic backend with a custom model suppresses `--backend`; model `auto` without download opt-in still returns `E_INVALIDARG`.
- Extra flags retain CR/LF replacement and outer whitespace trimming. Windows-specific model/VAD/aligner short-path conversion, UTF-8 hotwords file I/O, process execution and model release/restore remain in the dialog.
- Portable tests cover empty defaults, case-insensitive auto handling, download opt-in, auto backend selection, custom-model backend omission, Persian hotwords and extra-flag normalization. Full Windows and sanitizer CI validation is required before the next execution-layer extraction.

- First patch-38 CI run (#308) caught a test-only compile error: `autoResolution` lacked its local `auto` declaration. The settings helper itself compiled; the declaration is corrected in both the test source and patch 38 before rerunning.

- The second patch-38 test run (#309) showed the old CR/LF cleanup deliberately creates two spaces when a CRLF pair is replaced one character at a time. The helper preserves this exact legacy behavior; the test now expects `--alpha  --beta` rather than normalizing it to one space.

- The initial patch-38 hunk left the old `modelArg` declaration as context after introducing the resolver-owned value. The patch has been regenerated against patch 37 so the inherited declaration is a true deletion, keeping only the resolver-initialized `modelArg` for the unchanged short-path conversion.


## 15. Stage 2 CrispASR model-restoration guard

- Patch 38 completed successfully in [reliability run #311](https://github.com/soul7hu/WhisperDesktop/actions/runs/50838087383), including both sanitizer and Windows jobs, both Vulkan CLI builds and the two artifact uploads.
- Patch 39 wraps CrispASR's Whisper-model release/reload sequence in the existing C++17 `ScopeExit` helper. The regular path still explicitly restores the model and reports a reload failure; the guard is dismissed after that attempt. If process/output handling unwinds unexpectedly after the model was released, the guard makes a best-effort restore attempt instead of leaving Whisper unloaded.
- The restoration lambda is idempotent and attempts reload at most once. No engine command line, model/backend choice, GPU option, temporary WAV handling or output path behavior is changed.
- A portable management regression test mirrors exceptional unwinding and the normal explicit-restore/dismiss path.
- Patch 39 has been added to the ordered clean-build series. Its full workflow run must pass before extracting further CrispASR execution responsibilities.


## 16. Stage 2 CrispASR process-result classification

- Extracted the deterministic interpretation of a finished CrispASR child process into the WTL-free `CrispAsrCommand::classifyProcessResult` helper.
- The helper classifies stopped/cancelled, launch failure, nonzero exit, and successful completion, and joins captured diagnostic lines only for the nonzero-exit case.
- The dialog still owns Win32 process invocation, cancellation atomics, HRESULT/error-message mapping, UTF-8-to-CString conversion, output copying, and Whisper-model restoration. This keeps the process/GPU implementation untouched while making the decision logic independently testable.
- Portable tests cover successful exit, stopped priority, launch failure, nonzero exit with diagnostics and nonzero exit without output. Patch 40 requires a full sanitizer/Windows/Vulkan run before continuing adapter extraction.


## 17. Stage 2 shared Windows short-path helper

- Moved Win32 `GetShortPathNameW` and printable-ASCII validation into WTL-free `WindowsShortPath.h`. Both Vulkan and CrispASR continue using the same conversion behavior through a small `CString` bridge in the dialog.
- The helper fails closed when it cannot produce a printable ASCII path; it never returns the original non-ASCII path as if it were CLI-safe.
- Windows tests verify conversion of the existing ASCII test directory and exercise a Unicode directory: the helper must either return a printable ASCII short path or reject it with an empty output when 8.3 names are unavailable. Printable-ASCII positive/negative cases are also covered.
- No engine command, model, GPU selection, output format or transcription path is changed. Patch 41 requires the full reliability workflow before proceeding.


## 18. Stage 2 CrispASR executable locator

- Moved CrispASR's executable lookup into WTL-free `CrispAsrEngineLocator.h`. The dialog still obtains its application directory and converts the resolved path to `CString`, but candidate path construction/search is independent of WTL.
- Preserved search order: `CrispASR\\crispasr.exe` first, then `crispasr\\crispasr.exe`. An empty application directory or missing executable fails cleanly and clears the output path.
- Tests use an injected existence probe to verify both candidate layouts, exact search order, preferred-path priority, missing-install behavior and empty-root behavior. A Windows filesystem smoke test verifies the real Win32 existence lookup against a temporary executable path.
- The two existing dialog call sites and the user-facing "CrispASR not installed" message remain unchanged. No engine/GPU or inference behavior is changed. Patch 42 requires full CI before further extraction.
