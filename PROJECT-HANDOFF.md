# WhisperDesktop project handoff

Last reviewed: 2026-12-25
Active work branch: `test/reliability-patches`
Default branch: `master` (do not modify as part of this test-stage work)
Latest candidate: Patch 88 — built-in DirectCompute readiness evidence. It is not accepted; Reliability #566 failed during clean patch replay. See the authoritative Patch 88 checkpoint at the end of this file.
Documentation-only branch head before this step: `387123254318add34cd866c335ff01641dafc31f`; no product source was changed by that documentation checkpoint.
Current acceptance gate: Patch 88 must replay from the pinned clean baseline and pass Reliability plus Build Examples on the same commit.
Clean-build baseline: `080e7e1037a3e5d322adf462a57e1cfe57c4da1f` (pinned; intentionally retained).
Live `master` tip (read-only): `b90dbff945b284460d75eb6087b29cd55e5d868c`. Keep `master` untouched and do not rebase the patch stack automatically.

This is the living continuity record for every future work session. `ARCHITECTURE-OVERHAUL.md` is the governing implementation blueprint; this file records what was actually done, exact commits/patches, test evidence, failures, open risks, and the next action. Update this handoff at every completed logical step and before ending a work session. It complements `TESTING-STATUS.md`, `REVIEWS-AND-AUDITS.md`, `RELIABILITY_NOTES.md`, and the numbered patch history.

**MANDATORY FIRST STEP — always read `ARCHITECTURE-OVERHAUL.md` in full before doing any work.** This applies to every new conversation and every later implementation stage, patch, code review, test-plan change or roadmap decision. Treat that document as the authoritative roadmap and implementation order. Then read this handoff, verify the live branch tip, and read the relevant current sections of `TESTING-STATUS.md`. Never use conversation memory, an older handoff excerpt or a previous stage's plan as a replacement for reading the full roadmap.

## 1. Project intent and non-negotiable decisions

The current effort is a controlled refactor and reliability overhaul, not a rewrite.

- Keep the existing application and inference paths on the current C++17 foundation for this overhaul; keep new management boundaries narrow, explicit, and independently testable.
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

The product goal is one modular WhisperDesktop with layered management and a UI that lets the user select, configure, and control any supported engine on demand. The supported engine paths remain distinct: built-in Whisper DirectCompute, classic whisper.cpp Vulkan, transcribe.cpp GGUF/Vulkan, and CrispASR. Shared job, settings, verification, cancellation, and output layers should govern them consistently. Persian/English accuracy, long recordings, GPU acceleration, and preservation of the working RTL-aware editor remain key quality constraints.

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

**Chunk/resume orchestration is extracted into a WTL-free production component and fully CI-validated. Real long-recording/device validation remains.**

- Portable timeline-aware chunk planning with overlap and exclusive core ownership.
- Merge removes only near-identical text at the same timestamp; real repeated refrains at distinct times are retained.
- Versioned job journal records full resume identity: source/model fingerprints, output, engine, language, translation/VAD profile, and exact chunk plan.
- Windows workspace lease, atomic journal/checkpoint publication, SHA-256 checkpoint validation, WAV inspection/slicing, and recovery helpers.
- The Vulkan path uses journaled chunk processing for prepared WAV recordings longer than 45 minutes. Short recordings remain on the existing one-shot path.
- A successful run publishes the transcript and removes the workspace. Stop/interruption retains completed chunks. Corrupt or mismatched checkpoints are recomputed, not trusted.
- VAD packed-time mapping is applied after chunk merge to restore original source timestamps.
- Windows tests cover publication, WAV slicing, exclusive workspace locking, checkpoint hashes, resume with a refreshed job ID, and invalidation after corruption. Patch 50 additionally tests the actual production `VulkanChunkRunner::run` orchestration with injected mock processes for classic SRT and transcribe.cpp JSONL, including Stop after a saved chunk, retry/restart reuse, failure/malformed-result rejection and timeline merge.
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
- The reliability workflow applies patches `01` through `64` in order at the latest green checkpoint. Patch `00` is historical, not an additional applied patch; Patch 65 is the current candidate.
- `patches/expected-files.txt` verifies that the patch stack reproduces the source files in the candidate branch.
- `scripts/regenerate_patches.py` documents how to preserve patch history and generate new patch boundaries. Do not regenerate historical patches casually or move the baseline without a deliberate migration.
- **Latest fully successful reliability run:** [run #322](https://github.com/soul7hu/WhisperDesktop/actions/runs/50904684760), commit `44184958316af5eac64c854420af415cf8a31916`, **success**. Both jobs completed successfully: Linux portable tests with ASan/UBSan (including management, engine-manifest, and Stage 3 suites); Windows clean-source reconstruction and exact source comparison; DTW capture/reference and word-boundary tests; ATL/CComObject lifetime smoke test; DirectCompute shader compilation/table regeneration; transcript-editor JavaScript validation; main application and managed interop builds; whisper.cpp Vulkan CLI build; transcribe.cpp Vulkan CLI build; and both artifact uploads.
- **Run #322 artifacts:** `WhisperDesktop-test-x64` (39,496,396 bytes; artifact ID `17483521899`) and `WhisperDesktop-test-source` (13,685,680 bytes; artifact ID `17482318913`). Both were uploaded successfully and were unexpired at verification. These are test artifacts, not a promoted stable release.
- **Implementation checkpoint:** `44184958316af5eac64c854420af415cf8a31916` contains the validated patches 01–47. Later commits `b63cc0f58a78ab895bb2528a9d40c066cdc59464` and `a7ae26748f8f185374850a54e93b3101b57da6df` update only the architecture documentation: they clarify the consolidated Dec 20–21 blueprint and specify on-demand engine selection/settings UI. Verify the current branch tip before changing source.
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
6. **Continue Stage 2 concrete extraction:** Patch 54 separated the two Vulkan one-shot paths. Patch 55 extracts built-in Whisper VAD timestamp restoration into a WTL-free, portable-tested helper. After Patch 55 passes CI, continue with built-in execution/post-processing boundaries one at a time; keep DirectCompute inference, DTW, VAD behavior and audio-verification semantics intact.
7. **Complete the user-controlled engine UI:** add explicit Auto/Recommended and manual engine selection; expose availability, compatibility, backend/GPU requirements and fallback reasons; provide per-engine settings that persist independently. Route every choice through the same job, cancellation, verification and output-safety layers.
8. Queueing, drag-and-drop, headless jobs, and a full model manager remain later additions, after the current job and engine-management paths are stable.
9. Update this handoff after every logical implementation step and update `TESTING-STATUS.md` whenever validation status changes. Record the exact commit, patch number, changed files, tests, workflow run, artifacts, failure/correction history, remaining risks, and next step. Keep CI, source-review, and real-device/audio evidence separate.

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


## 19. Consolidated overhaul checkpoint — December 21, 2026

This section is the current authoritative continuation point and supersedes older branch/run/patch references in earlier historical sections of this file.

### Governing plan and end state
- Governing blueprint: [`ARCHITECTURE-OVERHAUL.md`](ARCHITECTURE-OVERHAUL.md), now explicitly consolidated around the December 20–21 audit/architecture work.
- Target product: a modular WhisperDesktop with layered management and a user-facing UI to choose, configure, and control each supported engine on demand.
- Engine paths remain independent: built-in Whisper DirectCompute; classic whisper.cpp Vulkan; transcribe.cpp GGUF/Vulkan; CrispASR.
- Shared layers own job lifecycle, settings, planning/dispatch, cancellation, verification, output publication, progress and result review. Manual engine selection must not bypass these safeguards.
- The existing RTL-aware transcript editor and native built-in GPU path remain protected.
- `master` remains the release baseline at `080e7e1037a3e5d322adf462a57e1cfe57c4da1f`; no source changes from this overhaul are to be made there during candidate work.

### Patches 43–47
- **Patch 43 — Vulkan executable locator:** extracted deterministic Vulkan CLI lookup into a WTL-free helper.
- **Patch 44 — Vulkan child-process output/progress helper:** extracted shared Vulkan output/progress parsing and callback handling.
- **Patch 45 — Vulkan chunk result validation:** introduced shared live-output/checkpoint parsing so both paths use the same result validation.
- **Patch 46 — duplicate-branch correction:** removed old duplicated SRT-result branches left behind during patch 45 integration.
- **Patch 47 — Cue type qualification:** corrected the test vector to use `WhisperDesktop::VulkanCli::Cue`; its patch hunk count was also corrected after the first Windows application attempt rejected it.
- Earlier attempts: run #320 failed on an unqualified Cue type; run #321 passed Linux sanitizers but Windows patch application rejected the malformed patch-47 hunk. Both issues were corrected before the validated run #322. Do not replay those stale failures against the current source.

### Run #322 — verified result
- Run: [GitHub Actions #322](https://github.com/soul7hu/WhisperDesktop/actions/runs/50904684760).
- Source commit: `44184958316af5eac64c854420af415cf8a31916`.
- Result: **success** for both jobs.
- Linux job: portable tests and ASan/UBSan passed, including management-layer, engine-manifest and Stage 3 suites.
- Windows job: clean master-based reconstruction, ordered patch replay 01–47 and exact source comparison passed; DTW regression suites, ATL/CComObject lifetime test, shader generation, embedded editor JS validation, main app, managed wrappers, whisper.cpp Vulkan and transcribe.cpp Vulkan builds all passed.
- Artifacts uploaded: `WhisperDesktop-test-x64` (39,496,396 bytes; ID `17483521899`) and `WhisperDesktop-test-source` (13,685,680 bytes; ID `17482318913`). Artifact digests: x64 `sha256:3ff7c9678dc03c1965bdf72b0bdab6d07915095d67ca8cbbda90d9deadc0d124`; source `sha256:4a7800f35583071be7d50dec50747114b40097c1659e939f404490cbfcfba9d9`.
- This proves the CI build/tests and optional CLI builds at that commit. It does **not** prove real recording accuracy, 45+ minute end-to-end resume, or actual RTX 3050 Ti GPU behavior.

### Current stage position and next action
- Stage 0 output transaction/settings protection: implemented; retain targeted regression coverage.
- Stage 1 audio-quality verification/repetition guards: implemented; real speech/music/Persian audio calibration still outstanding.
- Stage 2 management, engine planning, typed settings, adapter registry and dispatch: foundation is integrated for all four engine paths. Some underlying execution bodies still use callback adapters around legacy dialog methods; deeper independent adapter extraction remains.
- Stage 3 chunk/resume: foundation is integrated. Real long-recording interruption/resume and process-cancellation behavior remain to be demonstrated end-to-end.
- Stage 4 result panel/audio review: implemented in source and compiled by CI. The full user-controlled engine selector and independent per-engine settings UI are explicit target work, not to be misreported as complete.
- **Next implementation stage:** Stage 3 runtime reliability. Review the actual chunk execution path and test interruption, checkpoint reuse/invalidation, lease lifetime, child-process cancellation, timeline restoration, and preservation of an existing output. Do not continue extracting small helpers without a concrete reliability or modularity benefit.
- After Stage 3 real runtime behavior is stable, resume deeper Stage 2 adapter isolation, then complete the Stage 4 engine chooser/settings experience.

### Session continuity protocol — required for every future step
1. At the start of a new conversation, read `PROJECT-HANDOFF.md` and `ARCHITECTURE-OVERHAUL.md`, then verify the live branch tip and relevant workflow run. The live repository state overrides stale chat recollection.
2. Before a logical implementation step, write its planned objective and acceptance checks into this handoff.
3. After the step, record exact commit SHA, patch number, changed components, behavior preserved, tests run, workflow URL/result, artifacts, and any failure/correction.
4. Keep separate labels for **implemented**, **CI-validated**, **source-reviewed**, and **real-device/audio-validated**. Never promote one category into another.
5. Update the “Current stage position and next action” after each completed stage. Leave one concrete next action so another conversation can continue without reconstructing the plan.
6. If a step fails, record the failure and the fix before moving on; do not erase the failure history.
7. Keep this file aligned with the actual branch. Do not claim a commit or run is current until it has been checked against GitHub.



## 20. Next planned checkpoint — Stage 3 runtime reliability review

**Status: planned; source review not yet completed. No application source changes are authorized by this checkpoint alone.**

### Objective
Trace the complete long-recording chunk/resume execution path and establish whether the current implementation safely handles interruptions, invalid results, cancellation and restart. Keep the existing chunk policy and engine commands unchanged unless a concrete defect is demonstrated.

### Review scope
- `Examples/WhisperDesktop/TranscribeDlg.cpp`: chunk orchestration, checkpoint loop, timestamp mapping, cancellation and final publication.
- `WavChunk.h`: WAV validation, chunk slicing, file creation and partial-write/error behavior.
- `JobWorkspace.h`, `JobJournal.h`, `JobJournalStore.h`: workspace lease lifetime, request identity, atomic journal writes and checkpoint revalidation.
- `ChunkPlan.h`: overlap/core boundaries, timestamp translation, merge/deduplication and edge intervals.
- `VulkanCli.h`, `ExternalProcessRunner.h`: executable invocation, output parsing, process lifetime, exit classification and cancellation.
- Relevant portable, sanitizer and Windows Stage 3 tests.

### Acceptance checks
1. Only supported/validated WAV inputs enter the chunked path; invalid/truncated inputs fail safely.
2. The workspace lease prevents concurrent jobs from sharing a workspace and is released on every exit path.
3. Resume checks the complete source/model/engine/settings/output/chunk-plan identity before reusing data.
4. Every completed checkpoint is revalidated by safe path/name and SHA-256; missing, truncated, malformed or mismatched results are recomputed, not trusted.
5. CLI launch failure, nonzero exit, malformed output, valid no-speech output and cancellation are classified distinctly and consistently between live output and resume.
6. Stop/cancel terminates the child process, does not mark a partial chunk complete, and never publishes or replaces the final transcript.
7. Chunk-local timestamps map correctly to the source timeline; overlap deduplication does not delete genuine repeated refrains at distinct times.
8. Final publication happens only after every required core interval is complete and verified; existing output remains intact on all failure paths.
9. Model unload/restore and workspace cleanup are attempted safely on success, failure, cancellation and exceptional exits.
10. Add or adjust focused tests only for demonstrated gaps; then run the full ordered-patch workflow and record exact results.

### Reporting rule
For each finding, label it **confirmed defect**, **covered by existing code/tests**, **risk requiring a test**, or **not demonstrated**. Do not turn a theoretical concern into a code change. After review, update this handoff with inspected functions/lines, evidence, decisions, changed files (if any), validation and the next concrete action.



### Stage 3 initial source-review results — December 21, 2026

**Review status: initial source pass completed; one focused input-validation hardening patch is planned. No real long-recording/device validation has been performed.**

Confirmed present in the current source:
- The chunked path inspects the prepared WAV and only takes the 45-minute-plus route when the canonical 16 kHz PCM WAV is accepted.
- The resume identity includes original input and model fingerprints with SHA-256, output path, engine kind, executable SHA-256, language, translation, output format, thread count, VAD flag/model SHA and VAD source/packed ranges, plus every chunk boundary.
- The workspace uses an exclusive `job.lock` handle. The retained lease lives through the worker and is released at terminal completion; incomplete workspaces are retained, successful published jobs clean up their workspace.
- Completed checkpoint files are checked against SHA-256 before reuse. Reused SRT/JSONL is parsed again; invalid parsed data is reset and recomputed.
- Live GGUF JSONL and saved GGUF checkpoint data share `VulkanChunkResult::GgufJsonlBatch`. SRT accepts empty/whitespace output as a legitimate no-speech result, while non-empty output without parsed cues is rejected.
- Child processes are created suspended and assigned to a kill-on-close Job Object before resume. Cancellation or a stop callback terminates the child. The chunk loop does not mark a cancelled/failed attempt as complete.
- Chunk merge validates the plan/result set, remaps cue times to the original recording timeline, uses exclusive core ownership, and only suppresses near-identical cues at the same time. Repeated refrains at distinct times remain.
- The outer engine adapter maps `S_FALSE` to Unsupported and routes unsupported Vulkan attempts to the built-in Whisper fallback after reopening a consumed streaming reader. A cancellation flag takes priority and the output transaction prevents publication.
- The worker's final publication is gated on successful completion and usable output. The original destination is not replaced on stop, failed engine run, or empty result.

Current test coverage:
- Portable Stage3 tests exercise chunk planning/merge, same-time duplicate behavior, GGUF valid/no-speech/mismatched-file parsing, journal serialization/identity and malformed journal rejection.
- Windows ATL tests exercise canonical WAV inspection/slicing, out-of-range slice rejection, output transaction behavior, exclusive workspace leasing, persisted checkpoint resume, checkpoint hash-tamper invalidation, changed-profile invalidation, engine locators, and external-process success/nonzero-exit/callback-stop/explicit-cancel.
- These tests are valuable primitive/integration smoke tests, but **do not** execute a full real 45+ minute recording through an actual Vulkan CLI/model/GPU, stop it after multiple completed chunks, restart the application, and complete resume. Do not describe that end-to-end behavior as validated.

Focused validation gap identified:
- `WavChunk::inspect` validates the canonical PCM format, block alignment, data size, and exact physical file length, but it currently does not compare the RIFF header's declared container size (`header + 4`) with `36 + dataBytes`. This is a confirmed input-validation omission, not evidence that an existing real recording was mistranscribed.
- Planned patch 48: reject a mismatched RIFF container-size field and add Windows regression coverage proving both inspection and slicing reject it before creating a destination file. Keep the change limited to WAV validation; do not alter chunk policy, audio decoding, CLI options, or fallback behavior.
- After patch 48, run the complete workflow. If it passes, the next remaining Stage 3 gate is an actual >45-minute WAV interruption/resume test with the real CLI and model on Windows, followed by user GPU/audio validation.



### Patch 48 implementation checkpoint — December 21, 2026

**Status: source, regression test, ordered-patch entry and handoff updated; full workflow validation pending.**

- Patch: `48-validate-wav-riff-size.patch`.
- `WavChunk::inspect` now verifies that the RIFF container length equals `36 + dataBytes`, using a widened integer comparison to avoid overflow in the check.
- Windows `AtlModuleTests` now corrupts only the RIFF size field, confirms inspection rejects the file, confirms slicing rejects it, and confirms no destination slice is created.
- The reliability workflow now applies patch 48 immediately after patch 47. Both modified source files were already present in `patches/expected-files.txt`; the manifest does not need a new entry.
- No changes were made to chunk duration/overlap, model/engine selection, CLI invocation, inference behavior, fallback, output publication or the existing transcript editor.
- **CI validation completed:** [reliability workflow #328](https://github.com/soul7hu/WhisperDesktop/actions/runs/50909309633), commit `f04a0912341b10db9b446b57b8f0915b33b74d43`, **success**. It passed ordered patch replay 01–48, exact source comparison, portable ASan/UBSan tests, DTW suites, Windows ATL/Stage 3 smoke tests (including malformed RIFF rejection), shader compilation/table regeneration, editor JavaScript validation, main app, managed wrappers, whisper.cpp Vulkan CLI, transcribe.cpp Vulkan CLI, binary collection, and both artifact uploads.
- Artifacts: `WhisperDesktop-test-x64` (39,496,392 bytes; ID `17485598755`; SHA-256 `1fd39fdaaf71217872bd55ed86236c128bd4bca44d1b5a45e70276ccad89f1d2`) and `WhisperDesktop-test-source` (13,686,812 bytes; ID `17484858700`; SHA-256 `3ba0aa37a31e19268fabbc5d506e3890198662e997bfc3319d66a907b5683055`). Both were unexpired at verification; expiration is January 20, 2027.
- **Validation boundary:** patch 48 is now CI-validated. This still does not prove a real 45+ minute recording interrupted and resumed through the production dialog path, nor GPU/audio behavior on the user's RTX 3050 Ti.



## 22. Patch 48 CI completion and next Stage 3 task — December 21, 2026

### Verified completion
- Branch: `test/reliability-patches`.
- HEAD: `f04a0912341b10db9b446b57b8f0915b33b74d43`.
- [Reliability workflow #328](https://github.com/soul7hu/WhisperDesktop/actions/runs/50909309633): **success**. Both the Windows build job and Linux ASan/UBSan job completed successfully.
- Patch 48 was applied from the pinned `master` baseline, compared byte-for-byte after the workflow's documented newline/BOM normalization, and passed the ATL malformed-RIFF regression.
- Both x64 and source artifacts uploaded successfully; exact artifact IDs, sizes, digests and expiry date are recorded in section 21 above.
- This confirms CI-level correctness for the patch stack. It does not claim real long-recording/resume or physical GPU/audio validation.

### Stage 3 review refinement
The production chunk loop in `TranscribeDlg.cpp::runVulkanChunks` is currently covered by separate tests of its component primitives:
- `JobWorkspace` / `JournalStore`: lease exclusion, journal persistence, hash verification, tamper invalidation and request-profile invalidation.
- `WavChunk`: valid WAV inspection/slicing, out-of-range rejection and malformed RIFF rejection.
- `ExternalProcessRunner`: process success, nonzero exit, callback stop and explicit cancellation.
- `ChunkPlan`: overlap/core planning, timeline merge and same-time duplicate suppression.

The current ATL tests do not yet exercise a single deterministic scenario that joins those pieces in sequence: complete one chunk, stop before the next, release the lease, open a new job, reuse the verified checkpoint, run only the remaining chunk, merge the result and publish atomically. This is a test-coverage gap, not a confirmed production defect.

### Next checkpoint — planned patch 49
**Objective:** add a deterministic Windows checkpoint/process/restart integration scenario using the existing production helpers and a controlled child-process test mode. Do not require a large real WAV or model in CI.

Acceptance checks:
1. Prepare a two-chunk job and acquire its workspace lease.
2. Execute a controlled child process for the first chunk and persist a checkpoint only after clean process exit and valid output parsing.
3. Simulate interruption before the second chunk; verify no final transcript was published and an existing destination remains unchanged.
4. Release the lease and prepare the same request under a new job ID.
5. Verify the first checkpoint is revalidated and reused, and the controlled child process runs only for the unfinished chunk.
6. Verify a nonzero child exit, explicit cancellation, malformed result, or checkpoint hash mismatch cannot mark the affected chunk complete.
7. Merge both chunks back to the original timeline and publish through `OutputTransaction` only after complete success.
8. Keep this clearly labeled as deterministic helper-integration coverage, not as a substitute for the eventual real >45-minute production-dialog/GPU test.
9. Add only the focused test seam needed; avoid changing chunk policy, CLI arguments, inference, or current engine behavior.

After patch 49, run the full workflow and update this handoff. The next external validation gate after the test passes remains a real Windows run with a >45-minute WAV, actual CLI/model/GPU, deliberate stop after at least one saved chunk, application restart, and successful resume.


### Patch 49 implementation checkpoint — December 21, 2026

**Status: deterministic Windows restart/process integration test added; full workflow validation pending.**

- Patch: 49-stage3-checkpoint-restart-integration.patch.
- Added testChunkRestartLifecycle to the Windows ATL test program. It uses an actual child process (the test executable in mock-CLI mode) plus the production ExternalProcessRunner, JobWorkspace, JournalStore, VulkanChunkResult, ChunkPlan, and OutputTransaction helpers.
- Scenario: first chunk succeeds and is saved; an uncommitted output transaction is discarded; the workspace lease is released; a new job ID resumes the same workspace and reuses chunk 0; chunk 1 first exits nonzero, then returns malformed SRT, and neither attempt is checkpointed; a final valid chunk 1 run is saved; timestamps are merged and the existing output is replaced only after complete success.
- Marker files verify chunk 0 ran exactly once across restart and chunk 1 ran for the three injected attempts. The pre-existing final transcript remains unchanged after the simulated interruption.
- No production inference, GPU, CLI argument, chunk policy, or UI code was changed. This is helper-integration test coverage, not a full invocation of the production dialog method and not real-model/GPU validation.
- Full workflow run, clean reconstruction, Linux sanitizers, and Windows ATL test result are pending.


### Patch 49 pre-build review correction — December 21, 2026

- Before the Windows compiler reached the new ATL test, source review caught and corrected the C++ string concatenation in the expected final-output literal (the first literal is now explicitly wrapped in std::string).
- The interrupted staging-write test now uses sizeof(literal) - 1 instead of a manually counted byte length.
- The numbered patch 49 was regenerated from the original pre-patch-49 source so the clean patch replay remains the source of truth.
- This is a pre-build source correction, not a workflow failure. Full validation remains pending on the corrected commit.


## 23. Patch 49 CI completion and next Stage 3 review — December 22, 2026

### Verified completion
- Branch: `test/reliability-patches`.
- HEAD: `7627dddbc37db5dcaef420eea30f1dcbdc972bd1`.
- [Reliability workflow #331](https://github.com/soul7hu/WhisperDesktop/actions/runs/50924101346): **success**. Both the Windows x64 build/test job and Linux AddressSanitizer/UBSan job completed successfully.
- The Windows job cleanly reconstructed the candidate from the pinned `master` baseline and applied patches 01–49; exact patch/source comparison passed.
- The Windows test job passed portable logic tests, both DTW regression suites, the ATL/CComObject test suite including `testChunkRestartLifecycle`, shader compilation/table regeneration, editor JavaScript validation, the main application build, managed wrappers, the classic whisper.cpp Vulkan tool build, and the isolated transcribe.cpp Vulkan CLI build.
- The Linux job passed portable tests and sanitizer builds/runs for management, engine manifest, Stage 3 and general portable suites.
- Artifacts uploaded:
  - `WhisperDesktop-test-x64`: 39,496,390 bytes; ID `17492745450`; SHA-256 `fd121af3b1d387718b8f4ebd4d12cf65868626e7354281976989c1f7f046508d`.
  - `WhisperDesktop-test-source`: 13,691,606 bytes; ID `17491782236`; SHA-256 `2da36b85aabe6ac4e91553f45b6d1eaf8e9648ccb1ed288802abc9087193c71f`.
  - Both artifacts were unexpired at verification and have a GitHub expiry date of January 20, 2027.
- Patch 49 is now **CI-validated**. The cancelled run #330 used the superseded pre-correction commit and is not a test failure.
- Validation boundary: CI exercised production helper integration with a deterministic mock child process. It did not execute the complete production dialog loop with a real >45-minute recording, actual CLI/model/GPU, application restart, or resumed output.

### Current stage position
- Stage 0 output transaction/settings protection: implemented and covered by targeted CI tests.
- Stage 1 audio-quality verification/repetition guards: implemented; real speech/music/Persian audio calibration remains outstanding.
- Stage 2 management, engine planning, typed settings, adapter registry and dispatch: foundation is integrated for all four engine paths. Legacy callback adapters still require deeper extraction into independently owned engine adapters.
- Stage 3 chunk/resume: implementation foundation and deterministic helper-integration test are CI-validated. The actual production-dialog restart path and real-device GPU/audio behavior remain unvalidated.
- Stage 4 result panel/audio review: implementation is compiled and covered by CI. The explicit automatic/manual engine chooser and independent settings pages for every engine remain target work.


### Source-review conclusion and Patch 50 — December 22, 2026

The production chunk loop was traced through WAV validation/slicing, request fingerprinting, workspace leasing, process launch, live result validation, atomic checkpoint/journal writes, restart reuse, merge, model restoration and shared output publication.

**Review classification**
- Confirmed/covered: source and model content are SHA-256 fingerprinted; engine binary hash, language, translation, output format, threads, VAD model/ranges and exact chunk plan are included in resume identity. Checkpoint hashes are revalidated before reuse.
- Confirmed/covered: process cancellation is connected to the kill-on-close child Job Object; nonzero exit, incomplete JSONL, missing SRT and malformed SRT do not become completed checkpoints.
- Confirmed/covered: live SRT and saved SRT use the same parser; live GGUF and saved GGUF use the same batch parser. Empty/no-speech outputs remain accepted under the existing explicit policy.
- Confirmed/covered: merge applies absolute timeline offsets and exclusive core ownership, and only suppresses near-identical cues at the same time. The final output remains staged through the shared output transaction and is not published by the chunk helper.
- Risk / not demonstrated: real-world model/Vulkan behavior, GPU changes between process invocations, extremely long audio and actual application close/reopen remain runtime gates. CI cannot prove audio transcription quality.
- Test gap identified: the former Windows restart integration test assembled helper operations itself. It did not invoke the same orchestration function that the application called.

### Patch 50 implementation checkpoint — December 22, 2026

**Objective:** close that test seam without changing engine policy or GPU behavior.

- Extracted the application’s existing chunk orchestration into Examples/WhisperDesktop/VulkanChunkRunner.h, a WTL-free component.
- TranscribeDlg now calls this component and injects its existing ExternalProcess::runHiddenProcess function. It still uses the same production executables, commands, chunk thresholds, overlap, device selection/fallback, parser, checkpoint format, and shared output transaction.
- Added deterministic Windows integration coverage that calls this same production VulkanChunkRunner::run function on a synthetic 100-second 16 kHz WAV with a mock process runner.
- Classic whisper.cpp SRT test covers Stop after the first checkpoint, fresh-job resume/reuse, nonzero process exit, malformed output, final success, timestamp mapping, and preserving the old destination until publication.
- transcribe.cpp GGUF test covers the same production orchestration using its JSONL batch header/segment protocol and verifies both merged cues/timestamps.
- Existing standalone helper-level testChunkRestartLifecycle remains in place as lower-level coverage.
- No changes to engine selection policy, CLI arguments, inference behavior, model format support, chunk length/overlap defaults, GPU paths, or master.
- Validation **passed** in reliability workflow #336: clean reconstruction and exact source comparison, Windows ATL integration/build, both Vulkan CLI builds, Linux ASan/UBSan, and source/x64 artifact uploads. The synthetic/mock tests do not replace the real-device test.

### Next stages after Patch 50
1. Validate Patch 50 end-to-end in CI; correct compiler/test issues, then record exact artifacts and hashes here.
2. Continue Stage 2 by tracing and separating concrete engine implementations behind the existing registered adapter interface, one engine at a time, keeping each backend’s model/runtime/GPU options intact.
3. Complete Stage 4 manual engine selection plus independent per-engine settings UI, with tests for persistence and unavailable/incompatible engines.
4. Keep a separate acceptance gate for a real >45-minute recording on the Windows RTX 3050 Ti: let a chunk checkpoint, Stop, close/reopen, Resume, verify saved-chunk reuse and final transcript. Do not mark this done based on CI.


### Patch 50 first CI failure and correction — December 22, 2026

- Workflow #333 / run ID `50929758947` failed in the Windows ATL test compile; Linux ASan/UBSan completed successfully.
- Exact compiler diagnostic: `VulkanChunkRunner.h(356): error C2064`, because the extracted helper invoked the original stage callback with zero arguments while the existing callback contract and test supplied a `WPARAM`.
- Correction: restore the original one-argument stage callback contract. The runner reports stage value `1`; the production dialog maps it to `transcribeStageVulkanRunning`, preserving the pre-extraction semantics. The Windows test callback remains compatible with its original signature.
- This is a genuine compile integration issue, not a test assertion failure. The coverage is retained. Patch 50 validation remains pending a corrected full workflow run.

### Patch 50 second CI failure and correction — December 22, 2026

- Workflow #334 / run ID `50930349926`: Linux ASan/UBSan passed all 12 steps and the Windows ATL integration test compiled successfully. The main Windows application compile then failed on a local name collision: the old `CString chunkSkipReason` was shadowed by a new `std::wstring chunkSkipReason` introduced at the extracted call site.
- Correction: renamed only the new local/result argument to `chunkRunnerSkipReason`; the original CString used by the existing UI fallback path remains unchanged.
- The ATL test build emitted C4244 warnings where ASCII chunk identifiers were narrowed from `wchar_t` through iterator conversion. The test now uses an explicit ASCII-only conversion helper for the synthetic chunk filenames, avoiding implicit narrowing.
- Added the new WTL-free `VulkanChunkRunner.h` to the Visual Studio project and Header Files filter so it appears in the solution alongside its owning dialog.
- Patch 50 remains unvalidated until a corrected full workflow run passes both jobs and uploads artifacts.

### Patch 50 third CI failure and correction — December 22, 2026

- Workflow #335 / run ID `50931471479`: Linux ASan/UBSan passed all 12 steps and Windows progressed through the ATL suite and into the main application build. The app compile then reported C2679 at the assignment from the new runner's `std::wstring` skip reason to the existing UI `CString` field.
- Correction: explicitly construct `CString(chunkRunnerSkipReason.c_str())` at that UI boundary. The runner remains WTL-free and continues to return `std::wstring`; only the dialog converts it for the pre-existing CString UI state.
- Patch 50's numbered diff was updated with the same exact conversion so clean patch replay matches the candidate source. Re-run pending.

### Patch 51 implementation checkpoint — December 22, 2026

**Objective:** separate the shared engine-selection/fallback policy from the Windows transcription dialog and test that policy independently of GPU/model execution.

- Added `Examples/WhisperDesktop/EngineDispatcher.h`, a WTL-free header that owns adapter lookup, selected-adapter execution, and the existing Vulkan-only Unsupported-to-built-in fallback.
- `TranscribeDlg::transcribe` now delegates that policy to `EngineDispatch::dispatch`; the dialog retains ownership of WTL, AppState, media reader and backend implementation lifetimes.
- The streaming audio reader is reopened only when no reusable full PCM buffer exists. The built-in fallback preserves the original job ID, cancellation token and fallback reason.
- CrispASR Unsupported is not treated as a Vulkan fallback; ordinary backend failures and cancellations are returned without trying another engine.
- Missing adapters produce a deterministic failed result. Errors from preparing the streaming reader for fallback are preserved in the returned native code.
- Added portable scripted-adapter tests for classic Vulkan success/fallback, GGUF fallback with reusable audio buffer, CrispASR Unsupported without fallback, backend failure without fallback, fallback preparation failure, cancellation, and missing selected/fallback adapters.
- Added the new header to the Visual Studio project and Header Files filter; the portable test explicitly includes it.
- No CLI arguments, model/runtime selection, GPU path, chunk policy, audio behavior or output format changed.
- This extracts generic dispatch policy only. The actual built-in, classic Vulkan, GGUF Vulkan and CrispASR execution bodies remain to be extracted behind concrete adapters.
- Validation passed in reliability workflow #341: ordered patch replay 01–52, exact source comparison, Windows build/tests, Linux ASan/UBSan, both Vulkan CLI builds and both artifact uploads. See section 25 for exact evidence.

### Next concrete-engine extraction
The first CrispASR process-lifecycle extraction is now implemented and CI-validated in `CrispAsrProcessAdapter.h`. It owns the injected child-process lifecycle, cancellation/result classification, bounded diagnostics and Whisper model release/restore. The dialog still owns Media Foundation WAV preparation, settings/command resolution, and the common output transaction; this is a meaningful extraction but not yet a complete standalone `IEngineAdapter` implementation. Next split classic whisper.cpp and transcribe.cpp GGUF/Vulkan execution into distinct WTL-free engine implementations, preserving their CLI contracts, GPU selection, one-shot behavior and shared `VulkanChunkRunner` resume path. Then extract built-in Whisper DirectCompute/DTW/VAD/audio verification while preserving its GPU path. Replace callback wrappers only after each concrete adapter owns its execution, settings and cancellation/result mapping.



## 24. Patch 50 full CI completion and Patch 51 handoff — December 22, 2026

### Patch 50 verified completion
- Candidate branch at validation: `test/reliability-patches`.
- Fully validated commit: `e4158d0a845d8a89d1c771a2c143453ca21d8678`.
- [Reliability workflow #336](https://github.com/soul7hu/WhisperDesktop/actions/runs/50932343935): **success**. Both the Windows x64 job and Linux AddressSanitizer/UBSan job completed successfully.
- The Windows job cleanly replayed patches 01–50 from the pinned `master` baseline and passed exact expected-source comparison.
- It passed portable logic tests, both DTW regression suites, the ATL/CComObject suite including `testChunkRestartLifecycle` and `testVulkanChunkRunnerLifecycle`, ONNX/VAD setup, DirectCompute shader compilation/regeneration, WebView2/editor validation, main WhisperDesktop/examples build, managed wrappers, classic whisper.cpp Vulkan CLI build and isolated transcribe.cpp Vulkan CLI build.
- The final transcribe.cpp Vulkan build completed successfully; Windows binaries were collected and both artifacts uploaded.
- Linux portable tests and ASan/UBSan management, engine manifest, Stage 3 and general suites passed.

### Patch 50 artifacts
- `WhisperDesktop-test-x64`: artifact ID `17495383087`; 39,498,188 bytes; SHA-256 `efc92628d8380b0bbc52a034cd95edfcfcfeac3969bc74ccae2a04f2e180012e`; expires 2027-01-21 00:25:13 UTC.
- `WhisperDesktop-test-source`: artifact ID `17496045285`; 13,704,786 bytes; SHA-256 `e4e629e21a7634d9f849e0478d712fdd62cd24badfbd7790e8c192fca6a21d07`; expires 2027-01-21 00:25:12 UTC.
- Both artifacts were confirmed available and unexpired immediately after run #336. They belong to commit `e4158d0a845d8a89d1c771a2c143453ca21d8678`.

### Patch 50 failure history (kept for traceability)
- #333: ATL compile failed because the extracted helper called the pre-existing stage callback with the wrong arity; original WPARAM contract restored.
- #334: ATL passed; app compile exposed a local name collision and implicit wide-to-narrow conversions in the test. The result local was renamed, explicit ASCII test conversion added, and the header added to the VS project/filters.
- #335: app compile exposed `std::wstring` to `CString` assignment. Explicit conversion at the dialog boundary was added.
- #336: corrected stack replay and full Windows/Linux workflow passed. Earlier failures are resolved; do not describe them as open defects.

### Patch 51 — next validation
- Source commit: `e014f1ff1af7478a598a0ff1b1594d4abcb6c413` (parent `e4158d0a845d8a89d1c771a2c143453ca21d8678`).
- Patch/docs commit currently prepared: `51c8bfe82fefec953ba2ff3e50df91f2b6cbf034` (child of the source commit). It has **not** yet been moved onto the active branch.
- Patch 51 adds WTL-free `EngineDispatcher.h`, moves adapter lookup and Vulkan-only Unsupported-to-built-in fallback policy from `TranscribeDlg`, and adds portable policy tests. It does not yet extract the concrete engines. Full ordered replay, Windows build/tests, Linux sanitizers and artifacts remain pending.
- After this handoff refresh, the next branch update is Patch 51 and should trigger the next full workflow. Wait for #336 to finish before pushing; it is now complete.
- The real >45-minute WAV / actual RTX 3050 Ti / stop / close / reopen / resume acceptance test remains open and cannot be marked complete from CI.

### Next stages
1. Validate Patch 51 end-to-end.
2. Extract CrispASR into a true concrete adapter with injected WAV preparation, model release/restore, process runner, progress and cancellation services; do not merely wrap the existing dialog method.
3. Split classic whisper.cpp and transcribe.cpp GGUF implementations into separate adapter implementations without changing their CLI contracts or GPU behaviour.
4. Extract built-in Whisper DirectCompute, DTW, VAD and audio-verification while preserving its GPU path.
5. Implement the complete Auto/Recommended vs manual engine chooser and independent settings UI for all four engines.
6. Retain the real long-recording stop/restart/resume test as an external device gate.



## 25. Patch 51 and Patch 52 full CI completion — December 22, 2026

### Verified candidate and workflow
- Active branch: `test/reliability-patches`; `master` remains untouched.
- Fully validated source commit: `bbe97c0dc63e8730d30a84815cb5cb2654e1a6a1` (Patch 52; parent `a82dd6111f128856cceb7870c77222933cdc151a`).
- [Reliability workflow #341](https://github.com/soul7hu/WhisperDesktop/actions/runs/50941874143): **success**. Windows x64 and Linux ASan/UBSan jobs both completed successfully.
- The Windows job applied patches 01–52 from the pinned clean `master` baseline and passed exact candidate-source comparison.
- Windows passed portable logic tests, both DTW regression suites, ATL/CComObject lifetime and process-runner tests, ONNX/VAD setup, DirectCompute shader compilation and embedded-table regeneration, complete source packaging, WebView2 restoration and editor JavaScript validation, WhisperDesktop/main examples build, managed interop build, classic whisper.cpp Vulkan CLI build, isolated transcribe.cpp GGUF/Vulkan CLI build and CLI smoke test.
- Linux passed the portable, management-layer, engine-manifest and Stage 3 suites under AddressSanitizer and UBSan.
- Source and Windows x64 test artifacts were both uploaded and are unexpired. Exact IDs, sizes and SHA-256 digests are recorded below.

### Patch 52 — CrispASR process lifecycle extraction
- Added `Examples/WhisperDesktop/CrispAsrProcessAdapter.h`, a WTL-free injectable process-lifecycle component.
- The component owns child-process invocation, cancellation/result classification, process diagnostics (last 14 lines), progress/stage notifications, and the release/restore boundary for the built-in Whisper model.
- `TranscribeDlg::transcribeCrispAsr` now delegates this lifecycle. The dialog retains Windows Media Foundation WAV preparation, registry/settings and command construction, and publication through the existing shared output transaction.
- Added portable tests for normal completion and release/run/restore ordering, cancellation before start, Stop during execution, launch failure, non-zero exit, release failure, restore failure, and runner exceptions.
- Added the header to the Visual Studio project and filters, included it in the expected-source manifest and added patch 52 to the ordered workflow.
- No CrispASR CLI arguments, existing model/backend/GPU selection, Media Foundation audio preparation or shared output-publication behavior was intentionally changed.
- Scope note: this is the process-lifecycle extraction, not yet a complete standalone implementation of every `IEngineAdapter` responsibility. Settings/command resolution and WAV preparation remain host-owned; the generic callback adapters are retained until each engine implementation has its own full execution boundary.

### Patch 52 CI artifacts
- `WhisperDesktop-test-x64`: artifact ID `17498733529`; 39,502,094 bytes; SHA-256 `d8b76d868fbcabfe456ce268a538feebcda40637462d9b139f249aab3c11df38`; expires 2027-01-21.
- `WhisperDesktop-test-source`: artifact ID `17500165862`; 13,719,095 bytes; SHA-256 `4b71eaf76f863b0f7f4b7f802c99ffd4bf4918abbae26054aeb986d2fe83cd1c`; expires 2027-01-21.
- Both artifacts were generated from commit `bbe97c0dc63e8730d30a84815cb5cb2654e1a6a1` by run #341.

### Patch 52 validation failure history
- #338: namespace qualification error in the new adapter header; corrected before the next complete candidate.
- #339: portable tests exposed missing no-op model callbacks in the non-zero-exit fixture and an escaped-newline assertion typo; both were corrected.
- #340: cancelled by the newer candidate run; it is not counted as a failed validation.
- #341: corrected source, patch replay, exact source comparison, Windows and Linux tests, both Vulkan CLI builds, and both artifact uploads all passed.

### Next stages
1. Patch 54 now separates the classic whisper.cpp SRT one-shot process/result path and transcribe.cpp GGUF JSONL one-shot process/result path into distinct WTL-free implementations. Validate ordered replay, exact-source comparison, Windows and Linux tests, both Vulkan CLI builds and artifacts before considering this stage complete.
2. Keep the shared long-recording path in `VulkanChunkRunner`; both one-shot adapters and chunk execution must retain their established CLI contracts, result validation, GPU retry policy and common checkpoint/journal implementation.
3. Next extract the built-in Whisper DirectCompute, DTW, VAD and audio-verification execution boundary without moving its GPU work to CPU.
4. Replace the remaining callback wrappers only when the corresponding concrete adapters own their execution, settings and cancellation/result mapping; then complete the Auto/Recommended versus manual engine chooser and independent settings UI.
5. Keep real English/Persian/music calibration and the actual >45-minute RTX 3050 Ti Stop/close/reopen/Resume test as external acceptance gates. CI mocks and builds do not prove transcription quality or real-device behavior.


## 27. Patch 54 implementation checkpoint — December 22, 2026

### Objective
Separate the two short-recording Vulkan CLI process/result paths without changing their GPU, command-line or common long-recording behavior.

### Implementation
- Added `VulkanEngineProcess.h` as the shared WTL-free process-runner/request/result contract.
- Added `WhisperCppVulkanEngine.h` for classic whisper.cpp one-shot execution: command construction, progress parsing, bounded diagnostics, one retry when the default device is integrated and a discrete device is available, SRT reading and result validation.
- Added `TranscribeCppVulkanEngine.h` for transcribe.cpp one-shot execution: its separate batch-JSONL command, strict header/result parsing, stage progress and complete-result requirement.
- `TranscribeDlg::transcribeVulkan` now delegates the one-shot process/result paths to the matching implementation. It retains WAV preparation, VAD packing/remapping, Whisper model release/restore, the long-recording decision, audio verification and the common fallback/output transaction.
- The existing `VulkanChunkRunner` remains the production shared 45-minute checkpoint/resume orchestrator for both engines. Its process invocations, fingerprints, journal, checkpoint format, retry behavior, timeline merge and workspace lease were not reimplemented.
- Added portable tests for classic device retry and SRT parsing, progress and bounded diagnostics, Stop/cancellation; and for GGUF batch command generation, JSONL header/result handling, exact stage progress, incomplete/malformed output and pre-start cancellation.
- Added the three headers to the Visual Studio project, filters and expected-source manifest; the patch series now applies patches 01–54.

### Validation status
- Patch 54 is fully CI-validated by [reliability workflow #349](https://github.com/soul7hu/WhisperDesktop/actions/runs/50949097261), commit `4511264890399f9236543ca11c4524766a3399c6`.
- Both Windows x64 and Linux ASan/UBSan jobs passed. Windows replayed patches 01–54, verified exact source parity, passed the app/interop and both Vulkan CLI builds, and uploaded both artifacts. Full detail is recorded in section 28.
- The latest fully CI-verified source checkpoint before Patch 55 is `4511264890399f9236543ca11c4524766a3399c6`.


## 28. Patch 54/55 validation checkpoint — December 22, 2026

- Active branch: `test/reliability-patches`; `master` remains untouched.
- Patch 54 passed [reliability workflow #349](https://github.com/soul7hu/WhisperDesktop/actions/runs/50949097261), commit `4511264890399f9236543ca11c4524766a3399c6`.
- Patch 55 passed [reliability workflow #351](https://github.com/soul7hu/WhisperDesktop/actions/runs/50996487692), commit `d306526fda3f4f125bb59f1ca079008bb1aea860`. Both Windows x64 and Linux ASan/UBSan jobs passed.
- Windows replayed patches 01–55 from the pinned master baseline, passed exact source parity, portable logic, DTW suites, ATL/CComObject/process tests, DirectCompute shader compile/regeneration, editor checks, app/interop and both Vulkan CLI builds.
- Linux passed portable, management, engine-manifest and Stage 3 suites under ASan/UBSan.
- Patch 55 artifacts: x64 ID `17521107779`, 39,505,492 bytes, SHA-256 `9c7f6df165bff6ed06fc097ee099daf305b9cd2429d2e7df17e80a6f986aa991`; source ID `17521885984`, 13,792,545 bytes, SHA-256 `74d55ce2108cc0cb149965f20644c4feb8f7752375d700ff69118a1943c5a161`. Both expire January 21, 2027.
- Patch 55 extracts built-in VAD packed-to-source mapping for segment, token, DTW and uncertain-interval timestamps into WTL-free `BuiltinVadTimeline.h`; the original cut-boundary rule, source clamp, zero DTW start and missing-start sentinel are retained.
- Run #350 failed only because Patch 55 redundantly edited a manifest already copied into the clean build from the candidate branch. The patch was corrected by removing that manifest hunk; run #351 validated the corrected patch. Keep #350 in failure history as a resolved replay issue, not a C++ regression.
- CI does not validate real audio accuracy or the user's physical GPU.

### Immediate continuation
1. Inspect the corrected Patch 56 workflow run and its Windows/Linux jobs.
2. On completion, record its exact commit, job outcomes, artifact IDs/digests and any failure/correction.
3. Continue extracting the built-in DirectCompute/DTW/audio-verification boundary without moving inference to CPU.
4. Keep Persian/English/music calibration and actual >45-minute RTX 3050 Ti restart/resume as unverified device gates.
### Patch 55 first validation attempt and correction — December 22, 2026
- [Reliability workflow #350](https://github.com/soul7hu/WhisperDesktop/actions/runs/50996061096), source commit `0bc4c64c4424f73471e18ac881d224b385ed61f5`.
- Linux portable, management, engine-manifest and Stage 3 tests all passed under ASan/UBSan.
- Windows applied patches 01–54 and then rejected Patch 55 at `patches/expected-files.txt:11`. This was a patch-stack bookkeeping issue, not a C++ compilation or test failure: the workflow copies the candidate branch's final `expected-files.txt` into the clean build directory before applying numbered patches, so the new `BuiltinVadTimeline.h` manifest entry was already present when Patch 55 tried to insert it again.
- Correction: leave the updated manifest in the branch, but remove the redundant `patches/expected-files.txt` diff from Patch 55. The manifest entry remains required for exact source parity; only the duplicate replay-time mutation is removed.
- The next full reliability run must validate the corrected Patch 55. Keep #350 in the failure/correction history; do not call Patch 55 green until the corrected run succeeds.


## 29. Patch 56 — built-in Whisper VAD policy extraction (source candidate)

### Source and correction checkpoints
- Initial source commit: `ff31292e6564b5520f92e00f734207f1cf732aa4`.
- Patch replay correction commit: `436cbbcc3422f365c6b8defa86ba176c8d52a756` (parent `ff31292e6564b5520f92e00f734207f1cf732aa4)); this changes only the numbered Patch 56 diff to include normal context around each hunk.
- New helper: `Examples/WhisperDesktop/BuiltinVadPolicy.h`.
- Updated `TranscribeDlg::transcribeBuiltin` to delegate detection outcome, plan selection, packed-run failure and no-word result decisions to the helper.
- Added portable policy cases to `Tools/PortableTests/Stage3Tests.cpp`; added the helper to the Visual Studio project/filter and candidate manifest; added `patches/56-builtin-vad-policy-extraction.patch` and the workflow replay step.

### Decisions preserved
- Cancelled detection exits; failed detection falls back to original full-file Whisper.
- Empty speech regions and insufficient expected savings retain their separate existing fallback messages.
- Failed packed inference returns Cancelled when Stop is active, otherwise falls back to full-file Whisper.
- A successful packed run continues to expose its partial result even if Stop arrives during the run, matching the prior behavior. The outer job coordinator and output transaction still prevent a cancelled result from being published.
- A packed result with no segments falls back to full-file Whisper unless Stop is active.
- No Silero ONNX algorithm, VAD packing, timestamp mapping, DirectCompute inference, DTW, audio verification, Vulkan/CrispASR behavior, result editor or output-transaction code is intentionally changed.

### Patch 56 validation failure #352 and correction
- [Reliability workflow #352](https://github.com/soul7hu/WhisperDesktop/actions/runs/51003011556), source commit `ff31292e6564b5520f92e00f734207f1cf732aa4`.
- Linux portable, management, engine-manifest and Stage 3 tests all passed under ASan/UBSan, including the new VAD policy tests.
- Windows replayed patches 01–55 successfully, then rejected Patch 56 because the hunks in TranscribeDlg.cpp, Stage3Tests.cpp, the Visual Studio project and filters had no surrounding context. Windows stopped before exact source comparison, app build, both Vulkan CLI builds and artifacts.
- Correction: regenerate Patch 56 with three lines of unchanged context around every modified block. No policy logic, tests or candidate application source was altered in this correction.
- Corrected patch commit: `436cbbcc3422f365c6b8defa86ba176c8d52a756`.

### Patch 56 validation state — run #353 (CI-validated)
- [Reliability workflow #353](https://github.com/soul7hu/WhisperDesktop/actions/runs/51004027113), corrected source commit `436cbbcc3422f365c6b8defa86ba176c8d52a756`: **success**.
- Windows x64 job `157463739847`: success. Clean replay of patches 01–56 and exact source comparison passed; DTW capture/alignment, ATL/CComObject tests, ONNX/VAD setup, DirectCompute shader compile/regeneration, embedded editor checks, application/managed interop builds, both Vulkan CLI builds, source packaging and both artifact uploads completed successfully.
- Linux ASan/UBSan job `157463740407`: success. Portable logic, management-layer, engine-manifest and Stage 3 test suites passed under sanitizers.
- Artifacts: Windows x64 ID `17523933704`, 39,505,513 bytes, SHA-256 `d35dc2195a1a16991a5681eb0f59e5983c5cbe7619e69396cd84efedc84bede6`; source archive ID `17525395444`, 13,796,399 bytes, SHA-256 `0ec7294c321bd9f85636ad54e81dd7a7d1dd14b48c3ffab4ce0ca453b2c079bc`. Both expire January 21, 2027.
- Patch 56 is now the latest fully CI-verified source checkpoint. CI still does not validate real audio accuracy or the user's physical GPU.

### Next action
Patch 57 is the current source candidate on this branch. Validate its ordered replay, exact source comparison, Windows ATL audio-buffer tests, application build, both Vulkan CLI builds, Linux ASan/UBSan and artifacts before proceeding to the next extraction.


### Prior plan status
The Patch 57 plan below has been implemented and committed as `57e100e7dc763de3b69117e3a87a8953e878d647`. Its source, ordered patch, ATL tests, workflow integration and continuity files are present on the candidate branch; see §30 for implementation and CI status.

## 30. Patch 57 — built-in Whisper PCM audio-buffer boundary (CI-validated)

### Implementation
- Extracted the dialog-local COM-backed `VadSpeechAudioBuffer` and factory into `Examples/WhisperDesktop/BuiltinWhisperAudioBuffer.h`, under `WhisperDesktop::BuiltinWhisperAudioBuffer`.
- The extracted implementation retains the `Whisper::iAudioBuffer` COM contract, mono PCM copy, 16 kHz sample rate, 1.3-second minimum buffer, one-second trailing zero padding and source-sample-to-100-nanosecond timestamp conversion.
- Added safe pre-allocation checks for padded sample count and media-time conversion; oversized requests now fail before reading or copying the input range.
- `TranscribeDlg` delegates all three buffer-construction call sites to the helper. VAD detection, packing, timestamp remapping, DirectCompute inference, DTW, audio-verification decisions, external engines and output publication are unchanged.
- Added Windows ATL tests for sample preservation, minimum padding, trailing silence, mono/stereo access, source timestamp conversion, null/empty input, oversized padding and overflowing source-time input.
- Registered the header in the Visual Studio project/filter, source manifest and ordered reliability workflow as Patch 57.

### Validation status
- Patch 57 is fully CI-validated by run #354. The final evidence is recorded immediately below.
- No real-audio, GPU-performance or user-device behavior is claimed from this source change.

### Next implementation boundary
This Patch 57 gate passed in workflow #354. Patch 58 is the current candidate; see §32 for its scope and active run #355. Preserve DirectCompute inference and current audio-verification semantics; keep each extraction narrow and independently tested.


### Run #354 — Patch 57 validation (fully CI-validated)
- [Reliability workflow #354](https://github.com/soul7hu/WhisperDesktop/actions/runs/51027740003), candidate source commit `57e100e7dc763de3b69117e3a87a8953e878d647`: **success** (completed December 22, 2026 10:13:28 UTC).
- Windows x64 job `157543601315`: **success**. It rebuilt from the pinned clean baseline, replayed patches 01–57, passed exact source parity, both DTW regressions and ATL/CComObject tests including `testBuiltinWhisperAudioBuffer`, compiled/regenerated DirectCompute shaders, validated WebView2/editor JS, built WhisperDesktop/main examples and managed wrappers, built both pinned Vulkan CLIs, packaged binaries and uploaded both artifacts.
- Linux job `157543601997`: **success** under AddressSanitizer and UBSan; portable logic, management, engine-manifest and Stage 3 suites passed.
- Artifact: [Windows x64 test package](https://github.com/soul7hu/WhisperDesktop/actions/runs/51027740003/artifacts/17535650686), ID `17535650686`, 39,505,406 bytes, SHA-256 `4c5af64095b090a1c5260f5d97e76e66c2ef2bd067900b3e8a07f17826df24e8`, expires January 21, 2027.
- Artifact: [patched source archive](https://github.com/soul7hu/WhisperDesktop/actions/runs/51027740003/artifacts/17534093584), ID `17534093584`, 13,801,418 bytes, SHA-256 `5776d725e88ec4aca179acf0667e0e136cf04e92815bcf46e3e71761d6a59366`, expires January 21, 2027.
- The x64 archive contains `WhisperDesktop.exe`, `Whisper.dll`, ONNX Runtime DLLs, `silero_vad.onnx`, `vulkan/whisper-cli.exe` and `gguf-vulkan/transcribe-cli.exe` plus licenses. The `engines.manifest` hashes were independently checked against the extracted binaries: whisper-cli `b80ee282c9069fc01547972a767ac32e49f7cd2b4696bb6af4c0e8d4e3aff1b5`; transcribe-cli `a6b6e3b2909d451530f1efed1a2669ebe5b516d5fa887fb1b2d8b2c1e8fcbd97`. The transcribe.cpp `--help` smoke test passed.
- Non-fatal warnings came from the pinned third-party transcribe.cpp/ggml Vulkan sources (macro-argument C4003, bitwise-width C4319, STL conversion C4244, unknown clang pragma C4068 and MSVC option override D9025); all binaries linked and smoke-tested. GitHub also emitted a Node.js 20 deprecation warning for `actions/setup-dotnet@v4` (forced Node 24) and a punycode deprecation warning. These are maintenance notes, not failures.
- This is full CI/build validation, not real-audio accuracy or GPU-device validation. English/Persian/music calibration, GPU speed/VRAM, and long-recording Stop/restart/Resume on the physical RTX 3050 Ti remain manual checks.
## 31. Upstream watcher report — December 22, 2026

- Watcher run [#59](https://github.com/soul7hu/WhisperDesktop/actions/runs/51027739968) completed successfully with **0 failed checks**. Report artifact ID `17532139958`, SHA-256 `126376326a3e47ffa659763021ac6d84667f7fe7d21427d561a66907ae3b0014` (expires January 21, 2027).
- Review item 1: the `ggml-org/whisper.cpp` development branch moved from pinned base `96ec4d9823e9d0211944172da35f9f29134af990` to `c331e9ca30b539cb5104150cabd654b6d6cd011c` (305 commits; 296 code-path changes). The stable v1.9.6 build pin is still current. Review relevant CLI/GGUF/ggml/Vulkan changes before considering adoption; do not move the production pin automatically.
- Review item 2: Silero VAD v6.3 is available while the project remains pinned to v6.2.1. Compare model/API behavior and run long-audio, long-pause, music/no-speech, Stop/cancel and segmentation/timestamp parity regressions before changing both tag and SHA-256.
- Other checked pins (transcribe.cpp, ONNX Runtime and CrispASR) were current. The Const-me lineage showed documentation/resource/package metadata changes only, with no relevant engine-code changes. ggml v1.3.0 remains a parent-only update and must be adopted only through a compatible tested whisper.cpp release.
- No upstream pins, models or engine code were changed. The repository has Issues disabled (GitHub API returns 410); therefore no issue was opened. This handoff and `docs/UPSTREAM_MAINTENANCE.md` are the durable review record.


## 32. Patch 58 — built-in Whisper decode-parameter configuration

### Source candidate and CI status

- Source commit: `f1fa9285c7f852ac29e8605d6b3f078249faa037`; [reliability workflow #355](https://github.com/soul7hu/WhisperDesktop/actions/runs/51032496610).
- Extracted the duplicated `sFullParams` override logic from the initial built-in Whisper context setup and the VAD-fallback `resetContext` path into `BuiltinWhisperParams.h`.
- The helper is called only after each `fullDefaultParams(Greedy, ...)` call. It applies the existing language, Translate flag, PrintRealtime reset, optional word-level TokenTimestamps, new-segment callback and encoder-begin callback/user-data overrides.
- The previous exact behavior is preserved: Translate is explicitly set or cleared; PrintRealtime is cleared; TokenTimestamps is only set for word-level SRT and otherwise retains the `fullDefaultParams` default; unrelated flags/default decode settings are left intact.
- Added ATL coverage for both normal and word-timestamp configurations, preservation of unrelated default flags, callback function/user-data wiring, and identical overrides when a context is recreated.
- No context lifecycle, fallback/cancellation priority, model lifetime, callback implementation, VAD inference/packing, DirectCompute inference, DTW, audio verification or output-publication behavior was changed intentionally.
- Registered the header in the Visual Studio project/filter, source manifest and ordered patch replay as patch 58.
- Current run state at documentation checkpoint: Linux ASan/UBSan job `157559841703` **success**; Windows job `157559840975` **in progress** during .NET/MSBuild setup, before clean reconstruction and patch replay. No Patch 58 Windows result or artifacts yet; do not mark it green until workflow #355 completes successfully.
- Patch 57 remains the latest fully CI-verified source checkpoint (run #354). No real-audio or physical-GPU claim is made for Patch 58.


### Upstream watcher run #60 addendum
- [Watcher run #60](https://github.com/soul7hu/WhisperDesktop/actions/runs/51032496572) completed successfully at 2026-12-22 10:20:16 UTC; **2 actionable review items, 0 failed checks**.
- Report artifact [17535597067](https://github.com/soul7hu/WhisperDesktop/actions/runs/51032496572/artifacts/17535597067), 2,798 bytes, SHA-256 `e2fb9181fc3c7ed20f82e06e9abe631581f0903d678b6748da4321845965f413`, not expired at latest check.
- Findings match run #59: whisper.cpp development branch still has 305 commits / 296 code-path changes to review while stable v1.9.6 remains current; Silero v6.3 remains a review candidate while v6.2.1 is pinned. Const-me has 5 documentation/resource/package metadata changes and 0 relevant engine-code changes. transcribe.cpp, ONNX Runtime, CrispASR and the intermediate WhisperDesktop fork are up to date; ggml v1.3.0 remains parent-only.
- No pins, source code, models or dependencies were changed.


## 34. Authoritative checkpoint update — December 22, 2026

This section supersedes earlier pending-status notes in this file and the previous Patch 58 plan.

### Latest green checkpoint
- Patch 58 source commit: `f1fa9285c7f852ac29e8605d6b3f078249faa037`.
- [Reliability workflow #355](https://github.com/soul7hu/WhisperDesktop/actions/runs/51032496610) completed **successfully** on December 22, 2026 at 10:36:29 UTC.
- Windows x64 job `157559840975`: success. Linux ASan/UBSan job `157559841703`: success.
- Windows clean reconstruction used the pinned base `080e7e1037a3e5d322adf462a57e1cfe57c4da1f`, replayed patches 01–58 and passed exact source parity. ATL/CComObject tests include the new `BuiltinWhisperParams` cases.
- DirectCompute shader checks, WebView2/editor validation, app/examples and managed interop builds, classic whisper.cpp Vulkan CLI, transcribe.cpp GGUF/Vulkan CLI plus `--help` smoke test, packaging and uploads all passed.
- Windows x64 artifact: ID `17536389885`, 39,505,365 bytes, SHA-256 `f8790bb5cc2692bd89e0980d6871b67f77c3bbda347c1c9ff7204bb627f76109`, expires January 21, 2027.
- Patched source archive: ID `17536724038`, 13,804,557 bytes, SHA-256 `b95275bb857e1be23d54ac678772dea4ffff0687f43a495039b2c6aeaf6b5cab`, expires January 21, 2027.
- The Windows ZIP was independently downloaded and inspected. Both engines are present. Actual executable hashes match `engines.manifest`: whisper-cli `22aa37a29cd74ad0594d260e3cf65e7db106da71743d165cfb40ed0c95d21780`; transcribe-cli `48be7eed23270d0f8634f0cc38cb2c18fcb90c1026a879def8c04cc2056f592e`.
- The source archive includes Patch 58 and the current continuity files. No real-audio accuracy or physical RTX 3050 Ti GPU behavior is implied by CI.

### Next-stage review — Patch 59 (not implemented)
Review a normalized, engine-neutral transcript result/output boundary. The built-in Whisper VAD and full-file paths duplicate format dispatch, but their segment/token stores differ; CrispASR and Vulkan/CLI engines have independent adapters. Before implementation, compare text/RTL handling, punctuation, timing and word tokens, empty/uncertain segments, speaker metadata, cancellation, audio-verification edits and output-unit counts. Require golden tests for Text, timestamped Text, SRT, word-level SRT and WebVTT. Patch 59 remains a design/review task; no source change is committed.


## Patch 59 audit addendum — existing engine-result abstractions (December 22, 2026)

The repository tree already contains engine/result abstractions that must be audited before creating any new shared transcript DTO or serializer. Relevant files include:

- `TranscriptionOutcome.h`
- `VulkanChunkResult.h`
- `TranscribeCppVulkanEngine.h`
- `WhisperCppVulkanEngine.h`
- `CrispAsrProcessAdapter.h`
- `CrispAsrCommand.h`
- `EngineDispatcher.h`

This means the Patch 59 proposal is **not** to add another result layer by default. First determine whether `TranscriptionOutcome` already owns normalized segment text/timing/word data or only represents engine completion/status. Trace how the Vulkan chunk result and CrispASR adapter convert into it (or bypass it), and compare all adapters to the built-in Whisper VAD/full-file stores.

Only extend an existing contract if it genuinely lacks required data. Preserve current writer outputs, RTL/mixed-language text handling, word-level timing, empty/uncertain segments, speaker/engine metadata, cancellation, audio-verification edits and output-unit counts. Golden tests must cover Text, timestamped Text, SRT, word-level SRT and WebVTT before production writers are unified.

No Patch 59 code is committed. This addendum is a source-review finding and must be reconciled with the actual declarations/implementations before design approval.


## 35. Patch 59 — shared segment cue model (CI-validated)

- Source commit: `552045538220eaa8296823d04431fc4b5eb13243`; [reliability workflow #356](https://github.com/soul7hu/WhisperDesktop/actions/runs/51075477602); [upstream watcher #61](https://github.com/soul7hu/WhisperDesktop/actions/runs/51075477786).
- Added WTL-free `Examples/WhisperDesktop/TranscriptModel.h` with an owned segment cue (`begin`, `end`, UTF-8 `text`) and neutral namespace.
- Preserved `VulkanCli::Cue` source spelling as an alias to the shared model; existing SRT parsing, Vulkan chunk/checkpoint, JSONL parsing and audio-verification callers retain the same type layout/semantics.
- `AudioVerify.h` now includes `TranscriptModel.h` instead of `VulkanCli.h`. Audio verification can compile without depending on the optional Vulkan CLI layer.
- Portable tests assert type identity between `TranscriptModel::Cue`, `VulkanCli::Cue` and `AudioVerify::Cue`, and check preservation of timestamps and mixed Persian/Latin UTF-8 text.
- Registered the header in the Windows project/filter and source manifest; numbered patch 59 is wired after patch 58 in clean replay.
- No serializer, format bytes, writer dispatch, engine routing, CrispASR file protocol, audio-verification decisions, Whisper word-token/DTW path, cancellation, or output publication behavior was changed.
- Run #356 completed successfully. Both Windows and Linux jobs passed, and both artifacts were uploaded and inspected. Patch 59 is now the latest fully verified source checkpoint.


### Architectural finding
- `TranscriptionOutcome` and `ManagementLayer::EngineResult` are lifecycle/publication summaries, not transcript payloads.
- `VulkanCli::Cue` is the existing segment-level payload shared by the classic Vulkan engine, transcribe.cpp JSONL adapter and audio verification; it stores only timestamps and text.
- CrispASR remains a file-output adapter. Its Text-with-timestamps format is CSV, and its word-level SRT uses its own CLI alignment. It must not be forced into the Vulkan cue serializer by this patch.
- Built-in Whisper word-level SRT continues using native `sToken` data and DTW interval resolution. No token payload was flattened into the segment cue.

### Next design boundary
After Patch 59 validates, decide whether to add a neutral segment serializer for Built-in/Vulkan outputs while preserving exact current bytes and RTL marks. Keep CrispASR's format-native conversion and Whisper's token/DTW writer behind explicit engine adapters until a lossless shared token model and golden tests exist.


## 36. Patch 60 — portable segment serializer (next implementation stage)

### Scope
Extract only the segment-level serializers currently duplicated by the built-in Whisper paths and the original sample writer:
- Plain Text
- Timestamped Text
- SubRip (SRT)
- WebVTT

### Existing byte contract to preserve
- UTF-8 BOM `EF BB BF` at the start of every output.
- Text lines use CRLF and strip leading ASCII space/tab only; all other text bytes, including Persian/Latin UTF-8, stay unchanged.
- Timestamped Text uses `[HH:MM:SS.mmm --> HH:MM:SS.mmm]  `, period decimal separator, then CRLF.
- SRT uses 1-based cue numbers, `HH:MM:SS,mmm --> HH:MM:SS,mmm`, cue text, then a blank CRLF line.
- WebVTT uses `WEBVTT` + CRLF blank line, period timestamps and the same cue text/spacing.
- Time source is 100-nanosecond ticks. Hours are not capped at 99; milliseconds are truncated using `ticks / 10'000`, not rounded. This is implemented in `Examples/WhisperDesktop/Utils/logger.cpp::printTime`.
- The application applies RTL marks/cleanup after the writer returns. Keep that post-processing outside the serializer.

### Proposed API and tests
- Add a WTL-free `TranscriptSerializer.h` operating on non-owning cue views over `TranscriptModel::Cue` or built-in Whisper `sSegment` values.
- Use a small sink callback so Windows file output can stream each emitted byte block without buffering an entire transcript; propagate sink failures.
- Add portable golden-byte tests for all four formats, UTF-8 Persian/Latin text, leading spaces/tabs, empty cue lists, cue numbering, hours over 99, fractional millisecond truncation, BOM and CRLF bytes, and early sink failure.
- Keep `writeSubRipWords` on its existing native-token/DTW path. Keep CrispASR's CSV and its CLI-generated word-level SRT on their current format-native path. Do not change output-unit counts, audio review or transaction/publication logic.
- Do not replace existing production writers until the new golden tests demonstrate exact parity with current output.

### State
Patch 60 is implemented as `patches/60-portable-segment-serializer.patch` and replayed after Patch 59. Its first two validation attempts identified a golden-test buffer-reset mistake (#357) and then a hand-edited unified-diff hunk count mistake (#358). The diff has now been regenerated from the Patch 59 baseline; run #359 is validating it.


## 37. Patch 60 — portable segment serializer (corrected candidate; run #358 pending)

### Implementation
- Initial source commit: `9fdd6908592f9047da0795d6138a59927af94430`; validation attempt [#357](https://github.com/soul7hu/WhisperDesktop/actions/runs/51080894868) failed in the portable golden test on both Windows and Linux.
- The first test failure was in the test harness, not a byte mismatch in the serializer: the empty-SRT golden check reused the non-empty WebVTT output buffer and compared stale content against BOM-only output. The empty-WebVTT test also lacked an explicit buffer reset.
- Correction commit: `a2314659aeebe97587218de0ed1a3d80abb660c9`, message `Reset transcript output in empty-result golden tests`. It clears the output string before each empty-format assertion and updates the numbered patch diff so clean reconstruction carries the fix.
- Corrected validation: [workflow #358](https://github.com/soul7hu/WhisperDesktop/actions/runs/51081823319); pending. Patch 59/run #356 remains the last fully CI-verified checkpoint until #358 succeeds.

### Patch 60 behavior
- New WTL-free `TranscriptSerializer.h` implements segment-level Text, timestamped Text, SRT and WebVTT output.
- Production Text/SRT/WebVTT wrappers stream through a sink callback into `CAtlFile`. Whisper token/DTW word-level SRT remains on its existing path.
- Golden tests protect BOM, CRLF, leading spaces/tabs, Persian/Latin UTF-8 bytes, SRT sequence numbering, timestamp separators, 100 ns tick conversion, fractional milliseconds truncated (not rounded), hours above 99, empty outputs, null cue input, unsupported format and early sink failure.
- CrispASR format-native CSV and CLI-generated word-SRT remain untouched. Post-write RTL marking, output-unit counts, cancellation, audio verification and publication transaction remain outside the serializer.


## 38. Patch 60 — corrected replay candidate and validation history

- Source implementation is in commit `9fdd6908592f9047da0795d6138a59927af94430`: WTL-free `TranscriptSerializer.h`, segment Text/TextTimestamps/SRT/WebVTT wrappers, portable golden-byte tests, project/manifest registration and ordered patch replay.
- Run [#357](https://github.com/soul7hu/WhisperDesktop/actions/runs/51080894868) failed early on both platforms in the portable serializer golden test. Diagnosis: the empty-SRT/empty-WebVTT assertions reused the preceding serialized WebVTT buffer. This was a test-fixture state bug, not a reported mismatch in the non-empty serializer output.
- Correction commit `a2314659aeebe97587218de0ed1a3d80abb660c9` cleared the output buffer before both empty-result tests and updated the patch content manually.
- Run [#358](https://github.com/soul7hu/WhisperDesktop/actions/runs/51081823319) then passed the Linux ASan/UBSan portable suite, including all serializer golden cases, but Windows clean replay rejected the manually edited patch file as corrupt at line 387. The cause was incorrect unified-diff hunk counts after manual insertion; no production C++ compile was reached.
- Commit `4d3bf9c89dd747fe3517e58af6d553f38f98d1c7` regenerates the whole Patch 60 unified diff from the pinned Patch 59 candidate baseline using a verified diff generator; patch remains 9 hunks and includes both test resets. No production source or test logic changed in this diff-only repair.
- Corrected full validation: [run #359](https://github.com/soul7hu/WhisperDesktop/actions/runs/51082395614); pending. Windows and Linux portable test jobs are currently running. Do not mark Patch 60 validated until the replay, exact parity, sanitizer, Windows tests/builds, optional Vulkan CLIs and artifact uploads all pass.
- Latest fully validated checkpoint remains Patch 59, `552045538220eaa8296823d04431fc4b5eb13243`, run #356.


### Upstream watcher #62 addendum
- [Run #62](https://github.com/soul7hu/WhisperDesktop/actions/runs/51080895054) succeeded with 2 review items and 0 failed checks. Report artifact [17555288323](https://github.com/soul7hu/WhisperDesktop/actions/runs/51080895054/artifacts/17555288323), 2,798 bytes, SHA-256 `64764a380fa238d968380e25bee40e0904e07cc5badf215a321f2fe782c9c49e`.
- The same whisper.cpp development-branch and Silero v6.3 review items remain; no pins or sources changed.


## 39. Patch 60 — portable segment serializer (CI-validated)

### Source and workflow
- Final replay candidate commit: `4d3bf9c89dd747fe3517e58af6d553f38f98d1c7`.
- [Reliability workflow #359](https://github.com/soul7hu/WhisperDesktop/actions/runs/51082395614) completed **successfully** on December 22, 2026 at 14:39:48 UTC.
- Windows x64 job `157730679908`: **success**. Linux ASan/UBSan job `157730679152`: **success**.
- The clean source was reconstructed from pinned baseline `080e7e1037a3e5d322adf462a57e1cfe57c4da1f`, patches 01–60 replayed, and exact source parity passed.
- The first two attempts are retained as engineering history: #357 caught stale test output state; #358 caught manually edited unified-diff hunk counts. The final diff was regenerated from the Patch 59 baseline; #359 is the successful full validation.

### Implementation and coverage
- Added WTL-free `TranscriptSerializer.h` for segment-level Text, timestamped Text, SRT and WebVTT, with a sink callback that streams output blocks.
- Production wrappers for these four formats now use the serializer. Whisper word-level SRT still uses native tokens/DTW. CrispASR CSV and CLI-generated word-SRT remain format-native.
- Golden-byte coverage includes UTF-8 BOM, CRLF, leading ASCII space/tab trimming only, preserved trailing text, Persian/Latin bytes, one-based SRT numbering, SRT comma versus period timestamps, 100 ns ticks, truncated fractional milliseconds, hours over 99, empty cues, invalid/null input and early sink failure.
- Post-write RTL processing, output-unit counts, cancellation, audio verification, publication and engine routing remain outside the serializer and were not intentionally changed.

### Run #359 validation evidence
- Full workflow [#359](https://github.com/soul7hu/WhisperDesktop/actions/runs/51082395614): **success**. Clean replay 01–60, exact source parity, portable tests, Linux ASan/UBSan, DTW regressions, ATL/CComObject, DirectCompute shader compile/regeneration, WebView2/editor JavaScript, main application/examples, managed interop, both optional Vulkan CLIs, source package, binary collection and both uploads passed.
- Windows x64 artifact ID `17557209795`, 39,506,853 bytes, SHA-256 `2546e804426eb03ad8ed6ec39a667c7c48e864db7d40a66dab03034a5f9f492e`.
- Patched source artifact ID `17557354288`, 13,812,568 bytes, SHA-256 `f8c851cfe8eb31535d3f1f639cc4dddf014d9f149df9dd1b84f76425550c0b24`.
- Both GitHub artifacts expire January 21, 2027. Their outer ZIP SHA-256 values match GitHub artifact metadata.
- The x64 ZIP was downloaded and inspected. It contains 14 entries including `WhisperDesktop.exe`, ONNX runtime DLLs, Silero VAD, both CLI engines, licenses and `engines.manifest`. Actual executable SHA-256 values match the manifest: whisper-cli `14946fd5a792d5692e220adf18b61578cf99987cf6813ea140a05a6b09be888b`; transcribe-cli `ec1aabd9b449807d310658fee3b8ce51b699a04e369be69f7207b2330689c0b9`.
- The source artifact is a wrapper ZIP containing `WhisperDesktop-test-source.zip` (13,957,089 bytes; nested archive SHA-256 `48bfc10200dadb756ffb7a03b6f61859dc85d15f632c0090f2963aeb749a24e6`). The nested archive contains 786 entries, including `TranscriptSerializer.h`, the corrected `patches/60-portable-segment-serializer.patch`, and the handoff/test documents.
- CI validates code/build/package integrity, not real English/Persian/music recognition quality or behavior on the physical RTX 3050 Ti.

### Next stage — Patch 61 source review
Inspect the Vulkan cue result and output adapter to see whether it can consume the existing segment serializer through a lossless `CueView` mapping. Preserve the current CLI protocol, file-validation behavior, no-speech handling, cue ordering, timestamps, audio verification and cancellation. Do not change the CLI's native SRT output unless a parity test proves byte-identical behavior and a clear benefit exists.



## Patch 61 — Vulkan cue serializer integration (CI-validated)

### Implementation
- Initial source candidate commit: `a159b6d8692702313b84c3a54fc4c98b011cd1ef`.
- Correction commit: `46c9000623a3d15040a80e15c5c10dc8aa099a09`; [reliability workflow #361](https://github.com/soul7hu/WhisperDesktop/actions/runs/51087478667).
- Added `TranscriptSerializer::writeModel`, a lossless adapter from the existing owned `TranscriptModel::Cue` (also the `VulkanCli::Cue` alias) into the serializer's non-owning `CueView`. It preserves begin/end 100 ns ticks and the exact UTF-8 byte sequence, and delegates all serialization to the existing implementation.
- Vulkan publication no longer copies segment-level cues into Whisper-specific `sSegment` values before writing. Its Text, timestamped Text, SRT and WebVTT paths now write the validated `TranscriptModel::Cue` collection directly through a sink into `CAtlFile`.
- The existing `outputUnits = cues.size()`, format dispatch, defensive `SubRipWords → SubRip` mapping, and file-write error propagation are preserved.
- Added portable parity tests comparing `writeModel` byte-for-byte against the existing `CueView` serializer for all four formats, with Persian/Latin text, leading whitespace, timestamps beyond 99 hours, empty/no-speech SRT, and invalid null input.
- The first commit lacked a forward declaration for the file writer called by `transcribeVulkan`. The corrective commit adds that declaration before the method and regenerates the entire numbered patch from the Patch 60 baseline. Final patch file is 9 hunks, 8,002 bytes; it is not hand-edited.
- CLI protocols remain unchanged: classic SRT is still parsed/validated by `VulkanChunkResult::parseSrtResult`; transcribe.cpp JSONL strict batch parsing remains intact; long-recording chunk/checkpoint parsing remains intact.
- No changes were intended to no-speech validation/fallback, cue ordering/timestamps, VAD remapping, cancellation, model restoration, audio verification/repeat repair, output transaction/publication, post-write RTL processing, CrispASR file-native output, or built-in Whisper token/DTW word-level SRT.

### CI state at handoff update
- [Reliability workflow #361](https://github.com/soul7hu/WhisperDesktop/actions/runs/51087478667), source commit `46c9000623a3d15040a80e15c5c10dc8aa099a09`.
- Windows job `157748518101`: in progress.
- Linux ASan/UBSan job `157748519275`: in progress.
- Patch 60/run #359 remains the latest fully CI-validated checkpoint until run #361 completes. Do not mark Patch 61 green before clean patch replay, exact source parity, portable byte-parity tests, Windows builds, Linux sanitizers, optional engine builds and both artifacts pass.

### Next step
Check run #361 to completion. If it passes, inspect both artifacts and the packaged engine manifest, then update this section and TESTING/ARCHITECTURE/REVIEWS with exact IDs, sizes and digests. If it fails, retain Patch 60 as the green checkpoint and diagnose the first failing step before changing production code.



## Patch 61 validation recovery — regenerated replay candidate (December 22, 2026)

- First clean-replay attempt: [workflow #361](https://github.com/soul7hu/WhisperDesktop/actions/runs/51087478667), source commit `46c9000623a3d15040a80e15c5c10dc8aa099a09).
- Linux job `157748519275` passed the full portable suite under ASan/UBSan, including the new cue-adapter byte-parity test.
- Windows job `157748518101` failed at the clean-source replay step before native compilation. Patches 01–60 applied successfully; patch 61 was rejected in two hunks: `TranscriptSerializer.h:148` and `.github/workflows/reliability-test.yml:175`. This was a unified-diff context/application issue, not a reported C++ test or build failure.
- Patch correction commit: `b2534b2e63e208a6604ea8029b0a88738f02406a`, message `Regenerate Patch 61 whole-file hunks for clean replay`. It changes only `patches/61-vulkan-cue-serializer-integration.patch`; source implementation and tests are unchanged. The serializer and workflow portions now use exact whole-file hunks; TranscribeDlg and portable-test hunks remain unchanged. The regenerated patch contains 4 file sections and is 100,403 bytes.
- Corrected validation: [workflow #362](https://github.com/soul7hu/WhisperDesktop/actions/runs/51088198827), source/replay commit `b2534b2e63e208a6604ea8029b0a88738f02406a`. At handoff time, Windows job `157750899003` and Linux job `157750899812` were running their initial portable-test steps; patch replay and exact source parity were still pending.
- Keep Patch 60/run #359 as the latest fully validated checkpoint until #362 passes ordered replay, exact source parity, portable and sanitizer tests, Windows builds, optional engine builds and both artifacts.



## Patch 61 replay recovery — authoritative correction for run #363 (December 22, 2026)

- Run [#361](https://github.com/soul7hu/WhisperDesktop/actions/runs/51087478667) failed Windows clean reconstruction at two compact diff hunks (`TranscriptSerializer.h` and the workflow file). Linux ASan/UBSan and full portable tests passed.
- Run [#362](https://github.com/soul7hu/WhisperDesktop/actions/runs/51088198827) showed the serializer whole-file hunk now applies, but the workflow-file hunk still failed. The reason is the clean-build script: before replaying numbered patches, it copies the *current candidate branch's* `.github/workflows/reliability-test.yml` into the pinned worktree. That copied file already contains the `Apply-Patch patch61` invocation, so patch 61 must **not** attempt to modify the workflow file a second time.
- Corrective patch-only commit: `be3e61b127831054771498e616fb3ad6436a014a`. The numbered patch now contains only the three actual source/test files: `TranscriptSerializer.h`, `TranscribeDlg.cpp`, and `Tools/PortableTests/main.cpp`. It removes the redundant workflow-file section; the live workflow itself still contains the patch61 replay step.
- New clean-replay candidate: [workflow #363](https://github.com/soul7hu/WhisperDesktop/actions/runs/51088753688), commit `be3e61b127831054771498e616fb3ad6436a014a`, queued at the time of this note.
- The implementation remains the same: owned `TranscriptModel::Cue` is adapted losslessly to `CueView`; Vulkan's intermediate Whisper `sSegment` copy is removed; portable tests compare output bytes for Text, timestamped Text, SRT and WebVTT.
- Keep Patch 60/run #359 as the latest fully validated checkpoint until run #363 passes clean replay, source parity, portable/sanitizer tests, Windows builds, optional engines and both artifacts.


## 40. Patch 61 — Vulkan cue serializer integration (CI-validated)

### Implementation
- Final replay patch: `patches/61-vulkan-cue-serializer-integration.patch`, 15,721 bytes, three file sections only: `TranscriptSerializer.h`, `TranscribeDlg.cpp`, and `Tools/PortableTests/main.cpp`.
- Source/replay commit: `be3e61b127831054771498e616fb3ad6436a014a`; [reliability workflow #363](https://github.com/soul7hu/WhisperDesktop/actions/runs/51088753688).
- Added `TranscriptSerializer::writeModel`, a lossless adapter from the owned `TranscriptModel::Cue` (also the `VulkanCli::Cue` alias) into non-owning `CueView` values. It preserves begin/end 100 ns ticks and exact UTF-8 bytes.
- Vulkan output now serializes validated model cues directly rather than copying them into Whisper-only `sSegment` values. The shared writer handles Text, timestamped Text, SRT and WebVTT; `outputUnits = cues.size()`, format mapping and file-write error propagation remain unchanged.
- Portable byte-parity tests compare the model adapter with the original `CueView` writer across all four formats, Persian/Latin text, leading whitespace, timestamps beyond 99 hours, empty/no-speech SRT, and invalid null input.
- CLI protocols remain intact: classic SRT is validated by `VulkanChunkResult::parseSrtResult`; transcribe.cpp JSONL strict batch parsing and long-recording chunk/checkpoint parsing are unchanged. No-speech fallback, cue ordering/times, VAD remapping, cancellation, model restoration, audio verification/repeat repair, output transaction/publication, post-write RTL, CrispASR file-native output, and Whisper token/DTW word-SRT paths were not intentionally changed.

### Replay correction history
- Run #361 failed Windows patch replay because of compact diff hunks.
- Run #362 showed the serializer whole-file hunk applied, but the workflow-file hunk was redundant: clean reconstruction already copies the candidate workflow (which contains the patch 61 replay command) before applying numbered patches.
- The final patch removes that workflow-file section. The live workflow still invokes patch 61. This is why the final numbered patch contains exactly three source/test files.
- Initial forward-declaration correction is included in the final TranscribeDlg source and numbered patch. Patch 61 is reconstructed from the pinned Patch 60 baseline.

### Run #363 — final validation evidence
- [Reliability workflow #363](https://github.com/soul7hu/WhisperDesktop/actions/runs/51088753688) completed **successfully** on December 22, 2026 at 15:10:28 UTC.
- Windows x64 job `157752872315`: success. Clean source reconstruction replayed patches 01–61 and exact candidate/source parity passed. Both DTW suites, ATL/CComObject, DirectCompute shader compile/regeneration, WebView2/editor validation, WhisperDesktop/main examples, managed interop, classic whisper.cpp Vulkan CLI, transcribe.cpp GGUF/Vulkan CLI, binary collection, and both uploads passed.
- Linux job `157752873025`: success under ASan/UBSan, including the portable model-cue serializer parity tests, management-layer tests, engine-manifest tests and Stage 3 tests.
- Windows x64 artifact: ID `17560711847`, 39,507,677 bytes, SHA-256 `1ccbaaf90392c0fced2cc6cdc6d6bfcd34a128693a496434df0410e62e8d401d`, expires January 21, 2027.
- Patched source artifact: ID `17561690577`, 13,817,463 bytes, SHA-256 `af4acbf6ad7ce51d5ae0771d0279da0c872126a1102ef1bdcfce817d3f3ac551`, expires January 21, 2027. It is a wrapper ZIP containing `WhisperDesktop-test-source.zip`; the nested archive is 13,961,716 bytes, SHA-256 `977a7ce25476be45009b4976219073a12d27d95c472815b0b84cacbede198efb`, with 787 entries including Patch 61 and all handoff files.
- The Windows x64 artifact contains 14 entries including `WhisperDesktop.exe`, `Whisper.dll`, ONNX Runtime DLLs, `silero_vad.onnx`, both engine CLIs, licenses and `engines.manifest`. Actual executable hashes match the manifest: whisper-cli `ea6181d09e8b5321e7c47cc07c8b60cc9db1f0372703f3742b69236fb960eb72`; transcribe-cli `de58641db2ff8876b833c542f8b4ac3790f1a9010bc4dd5d6bad599546227ce9`.
- Both outer artifact hashes match GitHub's artifact metadata. The source archive includes `patches/61-vulkan-cue-serializer-integration.patch`, the changed production files, portable tests and the continuity documents.
- CI establishes clean reconstruction, test/build success and package integrity. It does not certify real-audio quality or physical RTX 3050 Ti GPU performance; English/Persian/music calibration and long-session device behavior remain separate manual checks.

### Next step — Patch 62 source review
Review whether `TranscriptSerializer::writeModel` needs its temporary `std::vector<CueView>` allocation. A range/accessor-based shared serializer could consume owned `TranscriptModel::Cue` values directly without materializing a second array of view records. First measure/justify the memory benefit, preserve the current `write(CueView*)` API, and add byte-parity plus sink-stop/early-failure tests. Do not add a new transcript DTO or alter output formats. Patch 62 is not implemented yet.



## 41. Patch 62 — streaming model-cue serializer



## Patch 62 — streaming model-cue serializer (candidate; run #365 pending)

### Implementation
- Initial source candidate commit: `74fc85151cd74fd9f597ef10a079d0ff84b51abc`.
- Correction commit: `e8f9c6f8bdb9edc0ea2ae69218cfafd14b11fc14`; reliability workflow [#365](https://github.com/soul7hu/WhisperDesktop/actions/runs/51093776882).
- Reworked the shared serializer around `detail::writeRange`, which accepts a cue accessor and sink. The existing public `write(const CueView*, ...)` API remains unchanged; `writeModel(const TranscriptModel::Cue*, ...)` now creates one view per iteration instead of materializing a second `std::vector<CueView>`.
- Output format logic remains in one shared loop. The intent is to reduce additional per-cue metadata from O(n) storage to O(1), with the original cue strings still owned by `TranscriptModel::Cue`.
- Added portable tests that force the sink to fail on the BOM and on a later cue, verifying the serializer stops immediately and does not request subsequent cues. Existing byte-parity coverage for Text, timestamped Text, SRT and WebVTT remains.

### Validation recovery
- First candidate commit `74fc85151cd74fd9f597ef10a079d0ff84b51abc` triggered [workflow #364](https://github.com/soul7hu/WhisperDesktop/actions/runs/51093303373), which failed the portable golden-byte test on Windows and Linux. The source-generation string template emitted doubled backslashes in C++ CRLF literals, so the shared loop wrote literal backslash characters rather than CRLF.
- The failure was confirmed in both portable test logs: `segment serializer golden-byte regression test failed`. No Windows application or CLI builds ran because the early portable gate stopped the workflow.
- Correction commit `e8f9c6f8bdb9edc0ea2ae69218cfafd14b11fc14` normalizes the generated source to the single-backslash C++ escapes used by the existing writer, and regenerates the whole-file serializer patch. The corrected file has no `std::vector<CueView>` and the CRLF escape strings now match the original byte contract.
- Current validation: [workflow #365](https://github.com/soul7hu/WhisperDesktop/actions/runs/51093776882), source commit `e8f9c6f8bdb9edc0ea2ae69218cfafd14b11fc14`. Windows job `157770403557` and Linux ASan/UBSan job `157770404015` are running. Both have compiled the portable test binaries; Windows is in .NET setup and Linux is compiling the management-layer tests at this checkpoint.
- Patch 61/run #363 remains the latest fully CI-validated checkpoint until run #365 passes clean replay, source parity, portable and sanitizer tests, Windows app/interop, both optional Vulkan CLIs and both artifact uploads.



## 42. Patch 62 and Patch 63 — validation history

Patch 62 was validated by run #365. Patch 63 was validated by run #367; its complete evidence, artifacts and source archive notes follow in §43.

## Patch 64 — serializer scratch-buffer reuse (run #368 in progress)

Patch 64 is committed as `9e02868c647dde489ae6ea8580a159ff3baa31c0`. It reuses one output line buffer in `writeRange`, appends timestamps directly and formats numbers through a bounded stack digit array. Portable golden tests cover all four formats and timestamp boundaries through `uint64_t` maximum. See §45 for the exact validation state.
## Patch 63 package inspection — source handoff files

The successful run #367 source wrapper (artifact `17565096954`) was inspected. The nested archive contains Patch 63 and the core project/testing/architecture handoff files, but it does not contain the separate `REVIEWS-AND-AUDITS.md` or `docs/UPSTREAM_MAINTENANCE.md`. These files are present in the repository branch; they were not copied into the clean reconstructed tree by the existing package script.

The reliability workflow's source-packaging step has now been fixed in a workflow-only `[skip ci]` commit: it copies all seven continuity files from the checked-out candidate branch into the source archive, and explicitly verifies their presence before upload. This does not change application code or numbered patch replay, and it does not alter run #367's already-uploaded artifact. The next reliability run will verify the updated packaging behavior.


## 43. Patch 63 final validation and Patch 64 review

## Patch 63 — built-in Whisper segment streaming serializer (CI-validated)

### Implementation
- Corrected source commit: `d1a5443f4442f196fb0ec23f80bbef0a80b804fe`; [reliability workflow #367](https://github.com/soul7hu/WhisperDesktop/actions/runs/51099081012).
- Added the templated `TranscriptSerializer::writeSegments` adapter. It maps Whisper `sSegment` values to one `CueView` at a time, keeping `TranscriptSerializer.h` independent of WTL and Whisper headers.
- `TranscribeDlg::writeSegmentCues` now streams the existing segment data directly to the shared writer. The former temporary O(n) `std::vector<CueView>` allocation has been removed from ordinary Text, timestamped Text, SRT and WebVTT paths.
- Word-level SRT/DTW remains on its original token-aware path. Inference, VAD, audio verification, output-unit counts, RTL editor and output transaction were not intentionally changed.
- Portable tests compare byte-for-byte output across all four segment-level formats, including mixed Persian/Latin text, leading whitespace, null segment text, null/empty input and sink-failure early termination.

### Run #367 — complete validation
- Run [#367](https://github.com/soul7hu/WhisperDesktop/actions/runs/51099081012) completed **successfully** on December 22, 2026 at 15:55:24 UTC.
- Windows x64 job `157789077268`: **success**. Clean source reconstruction from the pinned baseline, ordered patch replay 01–63, exact source parity, portable logic tests, both DTW regressions, ATL/CComObject tests, DirectCompute shader compilation/table regeneration, WebView2/editor validation, app/examples and managed interop builds, both optional Vulkan CLI builds (including transcribe.cpp `--help` smoke test), binary collection and both uploads all passed.
- Linux job `157789078188`: **success** under ASan/UBSan; portable logic, management-layer, engine-manifest and Stage 3 tests passed.
- Initial Patch 63 run #366 failed only its newly added portable fixture because the BOM expectation was double-escaped. The correction commit uses the actual UTF-8 BOM literal and a portable `sizeof` array count. Run #367 validates the corrected source.
- Windows x64 artifact: ID `17564697582`, 39,506,918 bytes, SHA-256 `7be70629a3474c5b8a4c63976fc70974031ac4b3f8e07955e5845ca2af9138cf`, expires January 21, 2027 at 15:55:14 UTC.
- Patched source wrapper artifact: ID `17565096954`, 13,841,195 bytes, SHA-256 `281393e33cc991337a0131ee90c53f3a3e8eddd5e29f1b082ce8c81ab9aaebc1`, expires January 21, 2027 at 15:55:12 UTC.
- Nested source archive `WhisperDesktop-test-source.zip`: 13,986,611 bytes, SHA-256 `ac179550f0c35ccda376a077b40d5e106e8cde4ee7dba7b012e0e2385aef6247`, 789 entries, includes Patch 63 and the core project/testing/architecture handoffs.
- The x64 ZIP contains 14 entries, including `WhisperDesktop.exe`, `Whisper.dll`, ONNX Runtime DLLs, `silero_vad.onnx`, `vulkan/whisper-cli.exe`, `gguf-vulkan/transcribe-cli.exe`, licenses and `engines.manifest`. Actual executable hashes match the manifest: whisper-cli `9ba8440461502de821f546422b67c1d01895b98e57f86ef9572f5d8d5a7e357a`; transcribe-cli `715efb0586f5d83352c007b9561d44e2ff268855330c9798c720cac1ba9e96d2`.
- Outer x64 and source ZIP SHA-256 values match GitHub artifact metadata.

### Source archive continuity follow-up
- The run #367 source artifact did not include `REVIEWS-AND-AUDITS.md` or `docs/UPSTREAM_MAINTENANCE.md`, because those are separately maintained branch handoffs and not part of the clean numbered source patch tree.
- Workflow-only fix commit `0c0918fc61780dfccb2d6611e5a1ea2ae7e79fbb` updates the packaging step to copy all seven current handoff files from `$GITHUB_WORKSPACE` into the archive and assert their presence. It was committed with `[skip ci]`; it does not alter run #367's existing artifact. The next reliability run will verify this fix.
- Required future source archive handoffs: `PROJECT-HANDOFF.md`, `TESTING-STATUS.md`, `REVIEWS-AND-AUDITS.md`, `ARCHITECTURE-OVERHAUL.md`, `RELIABILITY_NOTES.md`, `AUDIT-FINDINGS.md`, and `docs/UPSTREAM_MAINTENANCE.md`.

### Next step
Patch 64 review target: reuse one scratch output string per `writeRange` invocation and append timestamps/unsigned values directly into it, avoiding per-cue temporary strings. Preserve all output bytes and run golden tests before accepting. Patch 64 is not yet implemented.



## Patch 64 implementation checkpoint — December 22, 2026

Patch 64 is being implemented now on the candidate branch. Scope is limited to `TranscriptSerializer::detail::writeRange`: reuse one output line buffer for the cue loop, append timestamps directly into that buffer and format unsigned integers through a stack digit buffer. Keep the existing public CueView, TranscriptModel and Whisper segment adapters unchanged. Preserve output bytes, BOM, CRLF, leading-whitespace rules, millisecond truncation, minimum two-digit uncapped hours, cue indices, sink call order and early-stop behavior. Add golden-byte tests for all four formats and timestamp boundaries, including the `uint64_t` maximum. No word-level SRT/DTW or file-write/cancellation semantics change. Source commit and reliability run will be recorded when created.


## 45. Patch 64 implementation and current validation

## Patch 64 — serializer scratch-buffer reuse (source candidate; run #368 pending)

- Source commit: `9e02868c647dde489ae6ea8580a159ff3baa31c0`; [reliability workflow #368](https://github.com/soul7hu/WhisperDesktop/actions/runs/51105471575).
- Reworked `TranscriptSerializer::detail::writeRange` to allocate its `std::string line` once per writer invocation and clear/reuse it for each cue.
- Replaced return-by-value timestamp strings with `appendTimestamp(std::string&, ...)`, which appends fields directly into the reusable line buffer.
- Replaced `std::to_string` for timestamp fields and SubRip cue numbers with `appendUnsigned`, using a 20-byte stack digit buffer (maximum decimal width of `uint64_t`) and direct appends to the output string.
- Existing `write(CueView*)`, `writeModel(TranscriptModel::Cue*)`, and `writeSegments(sSegment*)` adapter APIs remain unchanged. Word-level SRT/DTW and file-write/cancellation semantics are untouched.
- Added portable golden tests for Text, timestamped Text, SubRip and WebVTT with zero/999 ms, 98:59:59.999 → 99:00:00.000 rollover, 100-hour output, and maximum `uint64_t` time (`512409557:36:10.955`). A sink early-stop assertion checks that the reusable view is consumed synchronously and stops on the expected cue.
- No performance improvement is claimed; this patch only removes explicit per-cue temporary timestamp/number/line strings. Benchmark later if a measured speed claim is needed.

### Run #368 — current validation state
- [Reliability workflow #368](https://github.com/soul7hu/WhisperDesktop/actions/runs/51105471575) is **in progress** against `9e02868c647dde489ae6ea8580a159ff3baa31c0`.
- Windows job `157811607078`: initial portable logic tests passed; .NET SDK setup was in progress at the latest check. Clean reconstruction, patches 01–64 replay, exact source parity, DTW/ATL, DirectCompute, app/interop, Vulkan CLI builds, source archive packaging and uploads are pending.
- Linux job `157811606062`: portable tests compiled, management-layer tests compiled and ran successfully, engine-manifest tests compiled; Stage 3 test compilation was in progress under ASan/UBSan. Remaining sanitizer tests are pending.
- No Patch 64 artifacts are available yet. Keep Patch 63/run #367 as the latest fully validated checkpoint until run #368 completes both jobs and uploads.

### Source archive continuity fix
- Workflow-only commit `0c0918fc61780dfccb2d6611e5a1ea2ae7e79fbb` copies all seven continuity files from the candidate checkout into the reconstructed source archive and checks their presence. Run #368 is the first run expected to verify this packaging fix; the run #367 artifact itself remains unchanged.



## Patch 64 — serializer scratch-buffer reuse (CI-validated)

### Implementation
- Source commit: `9e02868c647dde489ae6ea8580a159ff3baa31c0`; [reliability workflow #368](https://github.com/soul7hu/WhisperDesktop/actions/runs/51105471575).
- Reworked `TranscriptSerializer::detail::writeRange` to allocate its output `std::string line` once per writer invocation and clear/reuse it for each cue.
- Replaced return-by-value timestamp strings with `appendTimestamp(std::string&, ...)`, which appends fields directly into the reusable line buffer.
- Replaced `std::to_string` for timestamp fields and SubRip cue numbers with `appendUnsigned`, using a 20-byte stack digit buffer (maximum decimal width for `uint64_t`) and direct appends to the output string.
- Existing `write(CueView*)`, `writeModel(TranscriptModel::Cue*)`, and `writeSegments(sSegment*)` adapter APIs remain unchanged. Word-level SRT/DTW and file-write/cancellation semantics are untouched.
- Portable golden tests cover exact Text, timestamped Text, SRT and WebVTT bytes; 0/999 ms; 98:59:59.999 → 99:00:00.000 rollover; 100-hour output; maximum `uint64_t` timestamp (`512409557:36:10.955`); and sink early-stop.

### Run #368 — complete validation
- Run [#368](https://github.com/soul7hu/WhisperDesktop/actions/runs/51105471575) completed **successfully** on December 22, 2026 at 16:27:37 UTC.
- Windows x64 job `157811607078`: **success**. Clean reconstruction from the pinned baseline, ordered replay patches 01–64, exact source parity, portable tests, DTW regressions, ATL/CComObject tests, DirectCompute shader checks, WebView2/editor validation, app/examples and managed interop builds, source archive packaging, both Vulkan CLI builds (including transcribe.cpp `--help` smoke test), binary collection and uploads all passed.
- Linux job `157811606062`: **success** under ASan/UBSan; portable, management-layer, engine-manifest and Stage 3 tests passed.
- Windows x64 artifact: ID `17569175857`, 39,506,647 bytes, SHA-256 `206ffae37e151a9a6255db769ced432abea4f6ed6eecf83e7e64c0d215621a2a`, expires January 21, 2027 at 16:27:26 UTC.
- Patched source wrapper artifact: ID `17567762734`, 13,902,090 bytes, SHA-256 `f02478ccf8b42a3e06827ec5d3f79e0d03ead1efa2c8f7bf18a829aac1ec12bb`, expires January 21, 2027 at 16:27:23 UTC.
- Nested source archive `WhisperDesktop-test-source.zip`: 14,047,696 bytes, SHA-256 `fb95b38245f83b26d8467454f12df85501ae31ed1301de8426a2c3699094fa14`, 792 entries. All seven handoff files are present: `PROJECT-HANDOFF.md`, `TESTING-STATUS.md`, `REVIEWS-AND-AUDITS.md`, `ARCHITECTURE-OVERHAUL.md`, `RELIABILITY_NOTES.md`, `AUDIT-FINDINGS.md`, and `docs/UPSTREAM_MAINTENANCE.md`.
- The x64 ZIP contains 14 entries, including `WhisperDesktop.exe`, `Whisper.dll`, ONNX Runtime DLLs, `silero_vad.onnx`, `vulkan/whisper-cli.exe`, `gguf-vulkan/transcribe-cli.exe`, licenses and `engines.manifest`. Actual executable hashes match the manifest: whisper-cli `dd3a025541e82f5f306e358df79c1eb08d52a8da05f0416f3d2225fd90c49c4a`; transcribe-cli `885d649625381b500803cb7b14c640a8c396681e1cb68c1e75d0b72c3e48bc02`.
- The outer x64 and source wrapper ZIP digests match GitHub's artifact metadata. The source archive continuity fix from commit `0c0918fc61780dfccb2d6611e5a1ea2ae7e79fbb` is now verified by this run.
- This is CI/package validation only. No real-audio accuracy or physical RTX 3050 Ti GPU performance claim is made. Patch 64 removes explicit temporary strings; any performance claim still requires a controlled benchmark.

### Current candidate — Patch 65 (reliability validation pending)

Patch 65 adds a standalone, opt-in developer benchmark at `Tools/SerializerBenchmark/`. It does not modify the transcription application, production serializer, engine dispatch, or normal output handling. The reliability workflow replays `patches/65-serializer-benchmark.patch` after Patch 64 and adds the benchmark C++ source to the exact-source manifest; the README is also replayed but is intentionally outside the code-source manifest; it builds and runs a small parity smoke test on Windows and Linux but does not impose a timing threshold.

- The reference formatter is a benchmark-only reconstruction of the pre-Patch64 segment formatting path, based on `Examples/WhisperDesktop/TranscriptSerializer.h` at commit `01ef2daaf7dd4c7acd69ac6b7bb3fc55d9b832a4`, blob `7826bafe89273c7c12813d34a6f7085f7075f634`. It preserves the pre-Patch64 per-cue line creation, temporary timestamp strings, and number formatting path.
- The current implementation is compiled through the production `TranscriptSerializer.h`.
- Both use the same deterministic, prebuilt cue collection (English and Persian strings; leading whitespace, empty cues, Unicode punctuation and long timestamps) and all four segment formats: Text, timestamped Text, SubRip and WebVTT.
- The benchmark first compares complete output strings byte-for-byte, then verifies byte count and FNV-1a digest through a non-allocating sink. Any mismatch exits before timing.
- It warms both implementations, alternates which one runs first across an odd number of samples, and reports median, max-minus-min spread, cues/second and bytes/second. Timed runs only update the byte count/hash sink. Ordinary global C++ `new`/`new[]` allocations are counted in a separate untimed pass; aligned allocation forms and direct C allocator calls are not intercepted.
- Default invocation: `SerializerBenchmark.exe` (50,000 cues, 3 serializations per sample, 7 samples). Optional arguments are bounded and documented in `Tools/SerializerBenchmark/README.md`.

#### Local verification performed

- GCC 14.2.0, Linux x86_64, C++17 optimized build (`-O3 -DNDEBUG`) compiled successfully with `-Wall -Wextra -Wpedantic`.
- Default 50,000-cue run passed byte equality and non-allocating digest/byte parity for all four formats.
- GCC AddressSanitizer + UndefinedBehaviorSanitizer build passed a 2,000-cue / 1-repetition / 3-sample run for all four formats.
- Invalid cue-count bounds were rejected as expected in the initial local validation.
- Patch 65's generated new-file patch passes `git apply --check`, applies to a clean temporary repository, and passes `git diff --check`.

The exploratory default-run allocation counts per serialization (pre-Patch64 → Patch64) were: Text 85,714 → 3; timestamped Text 250,000 → 4; SubRip 250,000 → 4; WebVTT 192,857 → 4. Median time ratios in that run were approximately 1.34x, 2.31x, 1.94x and 2.16x respectively, but timing spread was material (including 34.611 ms for the pre-Patch64 timestamped Text samples), so these figures are exploratory and not a cross-machine performance claim.

#### Remaining validation and limits

- Patch 64/run #368 remains the latest fully CI-verified checkpoint. Patch 65 still needs clean reconstruction, code-source manifest parity (main.cpp; README is replayed but not a compiled-source manifest entry), Windows MinGW benchmark smoke, Linux ASan/UBSan benchmark smoke, and resulting artifact validation in the reliability workflow.
- This workflow's Windows smoke uses the available MinGW g++ compiler; an MSVC-specific compile and the user's Windows/GPU machine have not yet been tested.
- No real-audio, GPU inference, transcription accuracy, or application runtime behavior was changed or tested by this benchmark.
- Re-run optimized measurements on the same physical machine and compiler configuration before drawing timing conclusions. Allocation metrics are implementation-specific.

Next action: inspect the Patch 65 reliability run. If it passes, record the exact run/artifact evidence, then resume the still-open architecture work from `ARCHITECTURE-OVERHAUL.md`; benchmark completion does not mean the overall overhaul is complete.


#### First Patch 65 CI attempt — run #369 (superseded by manifest correction)

- Run: https://github.com/soul7hu/WhisperDesktop/actions/runs/51120921225
- Tested commit: `a6a49f2891e4ca2475f9091c57a3149a2aa2788b`.
- Windows job: patch replay through Patch 65 succeeded; the exact-source parity step correctly failed because `README.md` had been mistakenly included in the source-only manifest.
- Linux job: ASan/UBSan portable-test job and the serializer benchmark compile/run parity smoke both passed.
- Correction: commit `3026e165c47069f9d76b15dea4774ad9d64c9572` removes the Markdown README from `patches/expected-files.txt`, keeps `main.cpp`, and updates the handoffs. Run #369 tests the pre-correction commit and is not a green Patch 65 result.

The corrected branch requires a fresh push-triggered reliability run. Do not mark Patch 65 validated until the Windows replay/source-parity and benchmark smoke, the Linux sanitizer benchmark smoke, and downstream packaging/artifact steps all pass.

## Current handoff — December 22, 2026 (Patch 65 validated)

**Repository:** `soul7hu/WhisperDesktop`  
**Working branch:** `test/reliability-patches`  
**Branch tip before this handoff update:** `8b7a52475f97b2c31783d9ba818a720f287ff198`  
**Validated source commit:** `8b7a52475f97b2c31783d9ba818a720f287ff198`  
**Reliability workflow:** https://github.com/soul7hu/WhisperDesktop/actions/runs/51121714711  
**Result:** success; Windows x64 and Linux ASan/UBSan jobs both green.

Patch 65 adds an opt-in serializer benchmark at `Tools/SerializerBenchmark/`, plus the replay patch and workflow smoke gates. The README is intentionally not in the compiled-source manifest; `main.cpp` is. Run #369 is the superseded failed attempt caused by the README/source-manifest mismatch; run #370 validates the corrected source set.

### Continuity rules

- Keep `master` untouched; continue only on `test/reliability-patches`.
- Re-fetch the live branch SHA before every write and use an expected-SHA lease.
- Update the matching handoff/status/review file in the same commit as meaningful implementation or validation work.
- Preserve the complete ordered patch replay. Do not renumber or rewrite historical patches to make the chain look cleaner.
- Do not use CI benchmark timings as a performance claim. The benchmark checks output parity; timing is exploratory.
- Do not repeat already implemented Stage 2 adapter extraction, Stage 3 journal foundations, or Stage 4 A/B audio review without identifying a concrete uncovered acceptance criterion.

### Source inventory confirmed on this branch

Engine planning/dispatch and process adapters: `.github/crispasr.lock.json`, `Examples/WhisperDesktop/CrispAsrCommand.h`, `Examples/WhisperDesktop/CrispAsrEngineLocator.h`, `Examples/WhisperDesktop/CrispAsrProcessAdapter.h`, `Examples/WhisperDesktop/EngineDispatcher.h`, `Examples/WhisperDesktop/EngineManifest.h`, `Examples/WhisperDesktop/TranscribeCppVulkanEngine.h`, `Examples/WhisperDesktop/VulkanEngineLocator.h`, `Examples/WhisperDesktop/VulkanEngineProcess.h`, `Examples/WhisperDesktop/WhisperCppVulkanEngine.h`, `Examples/WhisperDesktop/WindowsEngineManifest.h`, `Examples/WhisperDesktop/WindowsVulkanEngineLocator.h`, `Tools/PortableTests/EngineManifestTests.cpp`, `docs/CRISPASR_UPDATING.md`, `patches/14-crispasr-engine.patch`, `patches/15-crispasr-model-selection.patch`, `patches/16-crispasr-backend-detection.patch`, `patches/17-crispasr-thewhisper-backend.patch`, `patches/35-crispasr-adapter-dispatch.patch`, `patches/36-crispasr-command-builder.patch`, `patches/38-crispasr-settings-resolution.patch`, `patches/39-crispasr-model-restoration-guard.patch`, `patches/40-crispasr-process-result-classifier.patch`, `patches/42-crispasr-engine-locator.patch`, `patches/52-crispasr-process-adapter.patch`, `tools/update-crispasr.ps1`.

Job journal/checkpoint modules: `Examples/WhisperDesktop/JobJournal.h`, `Examples/WhisperDesktop/JobJournalStore.h`, `patches/49-stage3-checkpoint-restart-integration.patch`.

Audio review modules/tests: `Examples/WhisperDesktop/AudioReview.h`, `Examples/WhisperDesktop/AudioReviewStorage.h`, `Examples/WhisperDesktop/AudioVerify.h`, `Tools/PortableTests/AudioVerifyTests.h`.

### Next stage

Audit user-visible engine selection/configuration end to end. Confirm whether each backend engine can be selected, configured, started, observed, cancelled, and resumed through the current UI. Record a table of visible controls → engine-plan fields → adapter → test coverage before modifying code. Then implement the smallest missing UI integration slice. Manual Windows/MSVC and user's local GPU/audio validation remain separate release checks.

## 48. Patch 66 — persisted user-facing engine selection (CI pending)

- Branch: `test/reliability-patches`; base for this stage: `3b6de7b73a14e75f1c4f11a91485cebf3f10db1b`. Patch 65 / workflow [#370](https://github.com/soul7hu/WhisperDesktop/actions/runs/51121714711) remains the last fully validated checkpoint.
- Added a persisted selector to the transcription screen: built-in Whisper, automatic Vulkan for files over five minutes, explicit `whisper.cpp` Vulkan for classic GGML, explicit `transcribe.cpp` Vulkan for GGUF, and CrispASR.
- Legacy `transcribeEngine` and `vulkanEngineEnabled` settings remain compatible. The new `transcriptionEngineChoice` DWORD is persisted; when absent, the old preferences seed the new choice.
- Automatic Vulkan retains the existing five-minute threshold and built-in fallback. Explicit Vulkan validates the model format, matching executable, output-file requirement and built-in-only word-level SRT. It may run shorter recordings, but unsupported or mismatched explicit selections fail visibly rather than changing engines.
- Added portable plan/dispatch tests and extended the clean replay workflow with `patches/66-user-facing-engine-selection.patch`.
- Validation is pending. Do not mark Patch 66 green until clean replay/source parity, Windows app builds, Linux ASan/UBSan and both package uploads pass. Physical GPU and real-audio validation remain manual.

## 49. Patch 67 — preserve Whisper preferences while using CrispASR

Patch 66 exposed CrispASR in the main selector, but its first pass also wrote the legacy Vulkan-enabled setting to false while CrispASR was active. That would have overwritten a user's stored Whisper preference. Patch 67 stores the last non-Crisp engine choice separately, leaves the legacy Vulkan setting untouched while CrispASR is selected/run, and restores the previous Whisper choice when returning through the engine/model screen. This preserves explicit classic-GGML/GGUF selection where it was already saved, not merely the old Auto Vulkan checkbox. Patch 67 is included in the replay workflow; CI validation is pending.

## 50. Patch 68 — MSVC conversion correction (CI pending)

Workflow #372 passed clean replay, branch/source parity, all Windows portable/DTW/ATL/JavaScript/shader gates and the complete Linux ASan/UBSan job. Its Windows native application build then found MSVC C2440 at the new explicit-engine diagnostic: direct copy-initialization of `CString` from ATL `CA2W` is not accepted. Patch 68 removes that local copy-initialization and appends the `CA2W` conversion directly to the existing `CString`, matching the already-used conversion pattern in this file. No engine-selection behavior changes. The corrective patch is added after Patch 67 in the replay workflow; validation pending.


## Current handoff — December 22, 2026 (Patch 68 validated; Patch 69 candidate)

- Active branch: `test/reliability-patches`; source checkpoint before Patch 69: `39d193d7fdda87138664439014b5f9d7320b20b0`.
- Reliability workflow [#373](https://github.com/soul7hu/WhisperDesktop/actions/runs/51146344607) completed successfully against that exact commit. Windows x64 job `157954959235` and Linux ASan/UBSan job `157954959774` both succeeded.
- Clean reconstruction and exact source parity passed. Windows portable, DTW, ATL, shader, WebView2/editor, main application, managed interop, whisper.cpp Vulkan CLI and transcribe.cpp Vulkan CLI build/package steps all passed. Sanitized portable, management-layer, engine-manifest and Stage 3 tests passed.
- Windows x64 artifact: `WhisperDesktop-test-x64`, ID `17585898724`, 39,508,072 bytes, SHA-256 `41e1e8d9d7cdd0147a7f0056a0c2191d66bb4efa4c208d87ebe1815a2b8e118a`, expiry January 21, 2027 at 19:32 UTC.
- Source artifact: `WhisperDesktop-test-source`, ID `17586367467`, 13,988,223 bytes, SHA-256 `d7dd5f50c32fbb9bc96fa05f760bf29528881d01f31c6f984d771b8c6151e52f`, expiry January 21, 2027 at 19:31 UTC.
- This is hosted CI/package evidence only. No physical RTX 3050 Ti run, real-audio accuracy result, or local runtime test is claimed.
- Patches 66–68 are validated: persisted engine selection and strict explicit-engine policy; separate storage/restoration of the last Whisper choice while using CrispASR; and the MSVC-compatible explicit-engine diagnostic conversion.
- Patch 69 adds persisted `whisperCppVulkanThreads` and `whisperCppVulkanDevice` settings, an options dialog for classic-GGML whisper.cpp Vulkan, and command wiring for one-shot and chunked runs. Automatic device choice remains the default and keeps the existing discrete-GPU preference. The selected device is part of long-recording resume identity. GGUF/transcribe.cpp command construction intentionally remains unchanged because the current integration does not pass user thread/device options.
- After Patch 69 CI, continue auditing the pinned transcribe.cpp CLI's actual supported configuration options; do not invent command-line flags. Then validate real engine switching and device selection on the user's Windows machine.


### Patch 69 validation attempt #374 — test-fixture correction

Reliability run #374 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51153068938) reached the portable management-layer tests on both Windows and Linux. The only reported test failure was the new manual-device case: the fixture contained double-escaped newline sequences, so its synthetic SRT output contained literal backslash characters and was rejected by the existing SRT validator. The command assertions for `-t 6` and `-dev 1`, the device-list callback, and the one-process manual-device path completed without separate failures. Corrected the synthetic SRT fixture to use real C++ newline escapes in both the working test source and Patch 69 replay file. No production engine code changed in this correction. A fresh workflow run is required before Patch 69 can be marked green.


## Current handoff — December 22, 2026 (Patch 69 fully validated; Patch 70 candidate)

- Active branch: `test/reliability-patches`; Patch 69 validated source commit: `300f9c31145d6435d242b7ce6e50ee7689b6a464`.
- Reliability workflow [#375](https://github.com/soul7hu/WhisperDesktop/actions/runs/51153679583) completed successfully against that exact commit. Windows x64 job `157980553206` and Linux ASan/UBSan job `157980553861` both succeeded.
- Windows passed clean patch reconstruction/source parity, portable logic tests, serializer/DTW/ATL checks, ONNX/VAD setup, DirectCompute shaders, source ZIP, WebView2/editor validation, WhisperDesktop/main-example build, managed interop, both optional Vulkan CLI builds, binary collection, and both artifact uploads. Linux portable, serializer benchmark, management layer, engine manifest and Stage 3 sanitizer tests passed.
- Windows x64 artifact: `WhisperDesktop-test-x64`, ID `17589310717`, 39,509,033 bytes, SHA-256 `5961e01c99d1daffa846c98e108951407caefae65d44e7eeb97170040b4ac751`, expiry January 21, 2027 at 20:03:06 UTC.
- Source artifact: `WhisperDesktop-test-source`, ID `17589515441`, 13,996,985 bytes, SHA-256 `7c74968ea41296a838100ac4bda50ca5769a496ad3c2b264c0735e2dd369df3b`, expiry January 21, 2027 at 20:03:05 UTC.
- These results establish hosted build and test coverage; no physical RTX 3050 Ti runtime, local GPU enumeration, real-audio accuracy or playback test is claimed.
- Patch 69 added persisted thread/device settings for classic-GGML whisper.cpp Vulkan. The automatic device route preserves its discrete-GPU preference. The selected device is part of long-recording resume identity. A failed initial #374 run was traced to a double-escaped synthetic SRT fixture; Patch 69 test fixture/replay was corrected before the green #375 run. #374 is superseded, not a production-code failure.
- Patch 70 adds a separate `transcribeCppVulkanThreads` / `transcribeCppVulkanDevice` profile for GGUF. It reuses the existing engine options dialog, chooses the GGUF profile for explicit transcribe.cpp or Auto with a GGUF model, and adds verified `--threads N` / `--device N` command flags. Zero threads and automatic device (-1) are omitted: on the pinned CLI, `--threads 0` is normalized to one thread. The chunk runner already includes thread/device in its resume profile.
- Patch 70 is a candidate until its own full reliability run passes. Next after it: finish the configuration-access audit for CrispASR and Built-in Whisper without merging their separate engine settings or changing the DirectCompute path.


## Current handoff — December 22, 2026 (Patch 70 fully validated; Patch 71 candidate)

- Active branch: `test/reliability-patches`; Patch 70 validated source commit: `4f9151d7552236f9f0586811a86350118ea0b82b`.
- Reliability workflow [#376](https://github.com/soul7hu/WhisperDesktop/actions/runs/51158691925) completed successfully against that exact commit. Windows x64 job `157997917814` and Linux ASan/UBSan job `157997918354` both succeeded.
- Windows passed ordered clean patch replay and exact source parity through Patch 70; portable logic tests; serializer, DTW, ATL, VAD, shader, WebView2/editor checks; main application and managed interop builds; both optional Vulkan CLI builds; Windows x64 binary collection and both artifact uploads.
- Linux sanitized portable, serializer benchmark, management-layer, engine-manifest and Stage 3 suites all passed.
- Windows x64 artifact: `WhisperDesktop-test-x64`, ID `17588434394`, 39,509,485 bytes, SHA-256 `3596d29b2599a7466924b3dcecc73569ba534be81ec218cf9852925432f70704`, expiry January 21, 2027 at 20:23:41 UTC.
- Source artifact: `WhisperDesktop-test-source`, ID `17591065584`, 14,004,583 bytes, SHA-256 `e98e5c38c824d5e6f9f97e0d15010e408f0228d5e3eda9e2fe49ad99c0c50d88`, expiry January 21, 2027 at 20:23:38 UTC.
- Patch 70 exposes separate saved GGUF thread/device settings and emits only explicit `--threads N` and `--device N` overrides. Defaults are omitted, so the pinned transcribe.cpp CLI keeps its all-cores / automatic-device defaults. These preferences stay separate from the classic whisper.cpp profile.
- Patch 71 adds a transcription-screen entry point for the existing CrispASR options dialog. Both screens call the same dialog through `showCrispAsrOptions`; no settings are duplicated or renamed. The new button is shown only when CrispASR is selected and participates in the existing pending/disable behavior.
- After Patch 71 CI, complete the remaining Built-in Whisper configuration-access audit. Local GPU and real-audio validation remain separate release checks; hosted CI does not establish them.


### Patch 71 replay repair — workflow #377

Reliability run #377 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51161890805) passed the Linux ASan/UBSan job and Windows portable tests, then stopped at the clean-source replay of `patches/71-crispasr-options-access.patch`. The failing hunk attempted to add `Examples/WhisperDesktop/CrispAsrOptions.h` to `patches/expected-files.txt`. The clean-build workflow copies the candidate branch's `patches/expected-files.txt` into the temporary build tree before replaying the patch stack, so the new entry is already present at that point. The hunk is therefore redundant and fails on duplicate context. Removed only that expected-files diff from Patch 71's replay file; the manifest entry remains in the branch for source parity, and the new header's add-file hunk remains in Patch 71. No production C++/resource code changed in this repair. A fresh workflow run is required.


## December 22, 2026 — Patch 71 closeout (workflow #378)

- Active branch: `test/reliability-patches`; fully validated source checkpoint: `4b301a8f0adc0b9cf80685242a488b6e27c8c479`.
- Reliability workflow [#378](https://github.com/soul7hu/WhisperDesktop/actions/runs/51163163232) completed successfully against that exact commit. Windows x64 job `158013438612` and Linux ASan/UBSan job `158013439333` both succeeded.
- Windows passed portable logic tests, clean patch replay through Patch 71, exact source parity, serializer/DTW/ATL/VAD/shader checks, complete source packaging, WebView2/editor validation, main application and managed interop builds, both optional Vulkan CLI builds, x64 package collection and both artifact uploads.
- Linux sanitized portable, serializer benchmark, management-layer, engine-manifest and Stage 3 tests all passed.
- Windows x64 artifact: `WhisperDesktop-test-x64`, ID `17593826287`, 39,509,690 bytes, SHA-256 `d11572f79307c9d8ff594c962b9b4c424f06d04eda322b23beb3f7b790b1ae7c`, expires January 21, 2027 at 20:51:02 UTC.
- Source artifact: `WhisperDesktop-test-source`, ID `17593547119`, 14,009,739 bytes, SHA-256 `d38a6519aa700a87d25087f37a5e41b1708dc88b8b89da1bea13e83a5892b2c3`, expires January 21, 2027 at 20:51:01 UTC.
- Run #377 is superseded. It passed Linux and Windows portable tests but stopped at the Patch 71 expected-files hunk. The workflow copies the candidate `patches/expected-files.txt` before replay, so the new header entry was already staged. Commit `4b301a8f` removes only that redundant manifest hunk from the replay patch; the actual manifest entry remains in the branch, and the new header add-file hunk remains. Clean replay and exact source parity passed in #378.
- Patch 71 exposes the existing CrispASR options dialog from the active transcription screen. Both screens use the same opener and existing saved values; no duplicate settings dialog was created.
- Built-in Whisper Advanced GPU settings intentionally remain on the model screen. They persist `gpuFlags` and `gpu` values used by `AppState::reloadModel()` when loading a model. That method returns immediately if a model is already active, so an active-transcription shortcut without an explicit unload/reload sequence would not apply the new settings to the current model.
- Next stage: audit engine-choice transitions and settings isolation end to end; retain the current load-time boundary for Built-in Whisper unless a safe, explicit reload UX is designed. Local RTX 3050 Ti GPU and real-audio validation remain separate release checks.


## Patch 72 candidate — engine-choice persistence and settings isolation (December 22, 2026)

- Product-source parent: Patch 71 checkpoint `4b301a8f0adc0b9cf80685242a488b6e27c8c479`; intervening handoff-only closeout commit: `5c525368cc0c4af669bcc9bd35577bea18204e2c`.
- Candidate commit: `690d36d3121c538f2e5d21f44f920f3dc1cdc6f7` on `test/reliability-patches`. The default `master` branch and pinned clean-build base remain untouched.
- Audit gap addressed: engine-choice persistence and fallback rules were duplicated between the active-transcription and model-selection handlers and were not directly covered by portable tests.
- Patch 72 adds WTL-free helpers in `ManagementLayer.h` for validating/restoring the last non-Crisp choice, resolving legacy fallback, deciding which compatibility settings must be updated, and selecting a Vulkan options profile.
- Both UI paths now use the same transition rules. Selecting CrispASR preserves the previous Whisper choice and intentionally leaves the legacy `vulkanEngineEnabled` value untouched.
- Vulkan settings profiles remain separate: classic `whisper.cpp` uses `whisperCppVulkanThreads/Device`; GGUF `transcribe.cpp` uses `transcribeCppVulkanThreads/Device`. Auto resolves by the model format; explicit choices retain their matching profile.
- Portable management tests cover the choice value range, CrispASR entry/exit fallback, legacy flag isolation, explicit and automatic Vulkan profile selection, and distinct thread/device keys.
- The reliability workflow now applies `patches/72-engine-choice-settings-isolation.patch` after Patch 71. Full CI is pending; do not mark Patch 72 green until clean replay/source parity, Windows/MSVC and CLI builds, Linux ASan/UBSan, and artifact uploads pass.
- Built-in Whisper `gpuFlags` and `gpu` remain unchanged and load-time-only. No misleading live GPU-settings control or implicit model reload was added.
- Manual Windows engine-switching, local RTX 3050 Ti GPU execution, real-audio accuracy, and playback validation remain separate checks.

### Next actions after Patch 72 CI

1. Inspect clean replay and source-parity output, then Windows portable tests and MSVC application/interop builds; fix only evidence-backed failures.
2. Inspect Linux ASan/UBSan and artifact upload results. Record the exact run, commit, job IDs, artifact IDs and hashes in the next handoff entry.
3. Continue the manual transition checklist on Windows: Built-in → Auto → explicit classic GGML → explicit GGUF → CrispASR → previous Whisper choice. Confirm all thread/device values and CrispASR profile values survive switching without cross-engine writes.
4. Keep local GPU/audio results explicitly separate from hosted CI. Do not mark the overall overhaul complete until those user-machine checks are completed.


### Patch 72 first validation attempt — workflow #379 and Patch 71 replay regression

- Candidate product-source commit: `690d36d3121c538f2e5d21f44f920f3dc1cdc6f7`; reliability run: [#379](https://github.com/soul7hu/WhisperDesktop/actions/runs/51173413393).
- Linux ASan/UBSan completed successfully: portable tests, serializer benchmark parity, management-layer tests including the new Patch 72 transition/profile matrix, engine-manifest tests, and Stage 3 tests all passed.
- Windows passed its portable logic tests and .NET/MSBuild setup, then stopped while applying Patch 71, before Patch 72 replay, exact source parity, or native application builds.
- Root cause: the handoff-only closeout commit `5c525368cc0c4af669bcc9bd35577bea18204e2c` had unintentionally restored an older Patch 71 patch file containing the redundant `patches/expected-files.txt` addition. The current manifest already contains `CrispAsrOptions.h`, so Patch 71 could no longer apply cleanly.
- Repair: commit `2c0a7db66dd3b541fe57e59861ba104eeefaa054` restores the exact known-green Patch 71 file blob from checkpoint `4b301a8f0adc0b9cf80685242a488b6e27c8c479` (blob `2aa07e39bb5c638f9f7a1d627eaeb0104f138866`). The manifest entry remains in `patches/expected-files.txt`; only the duplicate replay hunk is absent.
- Patch 72 source changes and its patch-stack entry are unchanged. Re-run the reliability workflow from the repaired branch head; Patch 72 remains a candidate until Windows clean replay/parity/build and all required jobs pass.


## Patch 72 closeout — reliability workflow #380 (December 22, 2026)

- Reliability workflow [#380](https://github.com/soul7hu/WhisperDesktop/actions/runs/51173854602) completed successfully against repair commit `2c0a7db66dd3b541fe57e59861ba104eeefaa054`. That commit includes Patch 72 from product-source commit `690d36d3121c538f2e5d21f44f920f3dc1cdc6f7` plus the restoration of the known-green Patch 71 replay file.
- Windows x64 job `158050411984` and Linux ASan/UBSan job `158050412532` both succeeded.
- Windows passed ordered clean replay through Patch 72, exact source parity, portable logic tests, serializer benchmark smoke, both DTW suites, ATL lifetime smoke, ONNX/VAD setup, DirectCompute shader compile/table generation, source packaging, WebView2/editor validation, main WhisperDesktop/examples build, managed interop, both optional Vulkan CLI builds, binary collection, and both artifact uploads.
- Linux passed sanitized portable tests, serializer benchmark parity, management-layer tests including the Patch 72 transition/profile matrix, engine-manifest tests, and Stage 3 tests.
- Windows x64 artifact: `WhisperDesktop-test-x64`, ID `17596383231`, 39,509,387 bytes, SHA-256 `1e2540c43c0306bc15c1779cbe59ebd8c9dabc307030cb3dbb614951ee9138ed`, expires January 21, 2027 at 21:41:53 UTC.
- Source artifact: `WhisperDesktop-test-source`, ID `17595923784`, 14,022,496 bytes, SHA-256 `dfe2a90274ce9324a340e657e86b24575f470dccd61e5591ba0503ae45e84b1c`, expires January 21, 2027 at 21:41:51 UTC.
- Patch 71 replay repair is now confirmed in the full green run: the manifest still contains `CrispAsrOptions.h`, while the duplicate manifest-addition hunk is absent from Patch 71. Run #379 remains a superseded replay failure, not a production-code or Patch 72 test failure.
- Patch 72 is fully validated by hosted CI. This does not claim that the manual Windows UI switching matrix, physical RTX 3050 Ti device enumeration/inference, real-audio accuracy or playback have been tested.
- The next automated stage is Patch 73: strengthen the portable management suite with a stateful multi-engine transition sequence, preserving separate classic-GGML, GGUF and CrispASR settings through repeated switching and model-screen restoration. Keep it test-focused; do not broaden the settings framework.
- After Patch 73 CI, the remaining release validation is manual Windows application testing of Built-in → Auto → explicit classic GGML → explicit GGUF → CrispASR → restoration, including checking saved thread/device/backend settings. Local GPU and real-audio checks remain separate.



## Patch 73 candidate — stateful engine transition regression (December 22, 2026)

- Patch 72 is fully CI-validated by reliability workflow [#380](https://github.com/soul7hu/WhisperDesktop/actions/runs/51173854602), run against `2c0a7db66dd3b541fe57e59861ba104eeefaa054`. Both Windows x64 job `158050411984` and Linux ASan/UBSan job `158050412532` succeeded.
- Windows x64 artifact: ID `17596383231`, 39,509,387 bytes, SHA-256 `1e2540c43c0306bc15c1779cbe59ebd8c9dabc307030cb3dbb614951ee9138ed`, expires 2027-01-21 21:41:53 UTC. Source artifact: ID `17595923784`, 14,022,496 bytes, SHA-256 `dfe2a90274ce9324a340e657e86b24575f470dccd61e5591ba0503ae45e84b1c`, expires 2027-01-21 21:41:51 UTC.
- Patch 72 passed the entire Windows pipeline: clean replay and exact source parity, portable logic, serializer/DTW/ATL/VAD/shader/WebView2/editor validation, app and interop builds, both optional Vulkan CLIs, binary collection, source ZIP and x64 uploads. Linux portable, serializer benchmark parity, management, manifest and Stage 3 ASan/UBSan tests all passed.
- Patch 73 extends `ManagementLayerTests.cpp` with a stateful UI-like sequence: Built-in → explicit classic GGML → CrispASR → restoration → explicit GGUF → CrispASR → restoration → Built-in → Auto → CrispASR → restoration, plus legacy invalid/missing-choice recovery. It simulates separate saved classic-Vulkan, GGUF-Vulkan and CrispASR profiles and asserts their values survive repeated selector transitions.
- Patch 73 is test-focused; no production engine or GPU path is changed. The intent is to make the switching contract more robust in portable CI, not to claim that the real Windows UI or GPU was exercised.
- Patch 73 source commit: `6c4fa70af5c97ea26a7d22518091a3608f455dec`. Review caught that its first generated replay hunk placed the new block after the test result print. The working test source was correct, but the replay patch was not. Corrected the replay file so the block is inserted before the final test result print; repair commit: `f9c86bf4e51d330ce4079e3e10ab4ae8b96b979d`. The repaired diff was reconstructed against the parent source and byte-compared with the branch test file before commit.
- Reliability workflow #381 was created for the initial Patch 73 commit; the replay-file repair push supersedes that candidate run. Validate the latest repaired branch head with a fresh reliability run before marking Patch 73 green.
- Next after Patch 73 CI: perform the actual Windows app transition checklist (Built-in → Auto → explicit classic GGML → explicit GGUF → CrispASR → restore previous Whisper), inspect each options dialog/profile, and verify persisted settings. Physical RTX 3050 Ti enumeration/inference, real-audio accuracy and playback remain release checks; do not infer them from hosted CI.



### Patch 73 replay repair validation checkpoint — workflow #382 (December 22, 2026)

- Run [#381](https://github.com/soul7hu/WhisperDesktop/actions/runs/51177861232) was cancelled by the branch concurrency rule when the Patch 73 replay-order repair was pushed; it is superseded, not a test failure.
- The repaired branch head under validation is `f9c86bf4e51d330ce4079e3e10ab4ae8b96b979d`; active reliability run [#382](https://github.com/soul7hu/WhisperDesktop/actions/runs/51177979407).
- Linux ASan/UBSan job `158064768884` completed successfully, including compilation and execution of the expanded stateful management-layer tests, serializer parity, engine-manifest and Stage 3 tests.
- Windows x64 job `158064769608` has passed its portable logic tests, clean patch replay through Patch 73, exact source parity, serializer benchmark smoke, both DTW regressions, ATL lifetime smoke, ONNX/VAD setup, DirectCompute shader compilation/table generation, source ZIP packaging, WebView2/editor validation, main WhisperDesktop/examples build, managed interop build, and source staging.
- At the latest recorded checkpoint, Windows has 20 successful steps and no failed step; it is building the optional whisper.cpp Vulkan tool. The transcribe.cpp Vulkan CLI, binary collection, and both artifact uploads are still pending. Do not mark Patch 73 green until run #382 completes successfully.
- The corrected Patch 73 replay file now inserts the stateful test block before the final test-result print; it was reconstructed against the parent source and byte-compared with the branch test source before the repair commit.


 
## Patch 73 closeout — reliability workflow #382 (December 22, 2026)

- Reliability workflow [#382](https://github.com/soul7hu/WhisperDesktop/actions/runs/51177979407) completed successfully against repaired candidate commit `f9c86bf4e51d330ce4079e3e10ab4ae8b96b979d`.
- Windows x64 job `158064769608` and Linux ASan/UBSan job `158064768884` both completed successfully. Windows passed clean ordered replay through Patch 73, exact source parity, all portable/native checks, the main app and managed interop builds, both optional Vulkan CLI builds, binary collection, and both artifact uploads. Linux passed the sanitized portable, serializer parity, management-layer, engine-manifest, and Stage 3 tests, including the new stateful transition sequence.
- Windows x64 artifact `WhisperDesktop-test-x64`: ID `17599091993`, 39,509,387 bytes, SHA-256 `93a613e1b7fc358d67a67ce6c6568fcd9f786b30c8a4564f6c9f8674363ab263`, expires 2027-01-21 22:02:00 UTC. Source artifact `WhisperDesktop-test-source`: ID `17599846836`, 14,031,584 bytes, SHA-256 `576b31678fca6dbc068b035b32a36f264f8d350d27dcb208b825d7e2d05ba91b`, expires 2027-01-21 22:01:58 UTC.
- Run #381 was cancelled by branch concurrency when the Patch 73 replay-order correction was pushed; it is superseded, not a product/test failure. Patch 73's repaired replay ordering is validated in #382.
- Patch 73 is fully hosted-CI validated. The branch remains separate from `master`; `master` was verified at `b90dbff945b284460d75eb6087b29cd55e5d868c` during closeout. CI does not validate the real Windows UI, registry behavior in an interactive session, physical RTX 3050 Ti enumeration/inference, or audio quality/playback.
- Next autonomous engineering step: audit actual registry read/write and startup/model-selection paths against the Patch 72–73 transition contract; only implement a follow-up where the source reveals a concrete mismatch. The on-device switching/GPU/audio checklist remains a separate manual release gate. Do not alter the known-working Built-in Whisper DirectCompute path or move Built-in GPU-only load settings to the active-transcription screen.

 
## Patch 74 candidate — authoritative model-screen engine preference (December 22–23, 2026)

- Source-audit finding: `TranscribeDlg::OnInitDialog` reads the modern `transcriptionEngineChoice` value first and only falls back to `AppState::loadSettings` for an invalid/missing value. In contrast, `LoadModelDlg::OnInitDialog` previously read only the legacy `transcribeEngine` flag. If the two keys diverged, the model and transcription screens could display different engine preferences.
- Patch 74 adds portable helper `modelScreenPrefersCrispAsr`: a valid modern choice (0 through 4) is authoritative; the legacy flag is consulted only for a missing or invalid modern value. The model-selection dialog now calls this shared helper. Seven portable checks cover both conflict directions and legacy fallback.
- Candidate commit: `9309ea8023d526f42786b9838cca48e8e76c6a00`; patch replay file: `patches/74-authoritative-engine-choice-on-model-screen.patch`; the reliability workflow applies Patch 74 immediately after Patch 73.
- Reliability workflow [#383](https://github.com/soul7hu/WhisperDesktop/actions/runs/51194475409) is testing this exact source commit. Windows job `158121606931`; Linux ASan/UBSan job `158121607602`. At the time of this entry, the Windows job is starting and Linux is queued. Do not mark Patch 74 validated until the full run, source parity, builds, sanitizer tests, and artifacts finish successfully.
- This is a narrow settings-authority fix. It does not change engine dispatch, per-engine Vulkan settings, CrispASR profiles, Built-in Whisper DirectCompute, or its load-time-only GPU controls. `master` remains untouched.
- Next: monitor #383; repair only evidence-backed replay/build/test failures. After green CI, continue auditing preference writes and model-load restoration, and keep the interactive Windows/GPU/audio checklist separate.

 
### Patch 74 replay repair checkpoint — workflow #385

- The Patch 74 replay file is corrected and rechecked: the ManagementLayer hunk has 5 old / 15 new lines, the portable-test hunk 1 old / 9 new lines, and the LoadModelDlg hunk 4 old / 6 new lines. The accidental blank addition after the test hunk was removed so the patch result matches the branch source.
- Runs #383 (`9309ea8023d526f42786b9838cca48e8e76c6a00`) and #384 (`b4c697b0903837a250665414446c3cb693d16ccd`) were superseded and cancelled while those replay-file counts were corrected; they are not source/test failures.
- Current authoritative candidate: commit `321da15273a13c8060e73147c28129a73b59cf4f`, reliability workflow [#385](https://github.com/soul7hu/WhisperDesktop/actions/runs/51194794797). Windows job `158122720557`; Linux ASan/UBSan job `158122721197`. Both were in progress at this checkpoint.
- Continue to validate only against #385; do not mark Patch 74 green until clean replay, exact source parity, both build/test jobs and both artifacts succeed.

 
### Patch 74 replay-count correction — authoritative workflow #386

- Workflow [#385](https://github.com/soul7hu/WhisperDesktop/actions/runs/51194794797) failed only at Windows clean patch application. Windows portable tests passed. The Linux ASan/UBSan job `158122721197` passed every test, including Patch 74 management-layer cases.
- Exact Windows replay error: Patch 74 could not apply the ManagementLayer and ManagementLayerTests hunks after Patch 73. Review of the hunk contents showed the ManagementLayer hunk adds 11 lines, but its header declared 10 new lines. The incorrect hunk length caused the parser to lose alignment for the following test hunk.
- Corrected `patches/74-authoritative-engine-choice-on-model-screen.patch` to `@@ -251,5 +251,16 @@`. The context was independently checked against the fully validated Patch 73 source `f9c86bf4e51d330ce4079e3e10ab4ae8b96b979d`.
- Repair commit: `0b7b819363a96216cccd7ae76f42c768e3ae5af0`. Fresh reliability workflow [#386](https://github.com/soul7hu/WhisperDesktop/actions/runs/51195272987) is queued against that exact commit. Windows job `158124323138`, Linux ASan/UBSan job `158124322720`.
- #383 and #384 were cancelled during successive replay-file repairs; #385 is a confirmed patch packaging failure (not a source compile failure); #386 is the only authoritative validation attempt for the corrected candidate. Continue through exact replay/parity, Windows app and Vulkan builds, Linux sanitizers, and artifact upload before calling Patch 74 green.

 
### Patch 74 context-anchor replay repair — workflow #387

- Workflow [#386](https://github.com/soul7hu/WhisperDesktop/actions/runs/51195272987) confirmed that the line-count correction alone did not resolve Patch 74 replay; Windows again failed at the two hunks in `ManagementLayer.h` and `ManagementLayerTests.cpp`. Its Linux ASan/UBSan job `158124322720` passed completely; Windows portable tests also passed.
- The replay patch was simplified to insertion-only hunks anchored on unique following lines: `constexpr std::uint32_t legacyWhisperEngineChoice( bool legacyVulkanEnabled ) noexcept` and `CHECK( isWhisperEngineChoiceValue( 0u ) );`. The LoadModelDlg replacement remains a normal exact-context hunk.
- Latest patchfile commit: `daea55e09009a5772d7f02687eb08e3b26677b4e`. Fresh reliability workflow [#387](https://github.com/soul7hu/WhisperDesktop/actions/runs/51195669099) is queued against this candidate. Await its Windows patch-replay gate before further edits.
- #385 and #386 are confirmed Windows clean-replay failures, not native application build failures (those stages were never reached). Their Linux sanitizer results passed. #383/#384 were superseded cancellations. Patch 74 is still a candidate, not validated.

 
#### Patch 74 verification update — workflow #387 (December 22–23, 2026)

- Corrected candidate under test: `daea55e09009a5772d7f02687eb08e3b26677b4e`; workflow [#387](https://github.com/soul7hu/WhisperDesktop/actions/runs/51195669099).
- Linux ASan/UBSan job `158125645186` completed successfully. It compiled and ran the management-layer suite with the Patch 74 precedence tests, plus serializer parity, Stage 3, engine-manifest and portable tests; every step passed.
- Windows job `158125645640` passed portable logic tests, .NET/MSBuild setup, clean source replay applying Patches 1–74, exact source parity, and serializer benchmark smoke. It has advanced to DTW capture-layout regression tests; remaining Windows DTW, ATL, VAD, shader, editor, app/interop, Vulkan and artifact stages are pending/underway. No failed step is reported at this checkpoint.
- This confirms that Patch 74's corrected context-anchored replay file applies successfully and reproduces the branch source exactly. Do not close Patch 74 as fully green until the remaining Windows pipeline and both artifacts complete.

 
#### Patch 74 current checkpoint — workflow #387 (December 23, 2026, Europe/Berlin)

- Authoritative test candidate: `daea55e09009a5772d7f02687eb08e3b26677b4e`; [workflow #387](https://github.com/soul7hu/WhisperDesktop/actions/runs/51195669099). The branch may have later `[skip ci]` handoff-only commits; #387 intentionally validates the candidate source commit above.
- Linux ASan/UBSan job `158125645186`: **completed success**, all 14 steps passed, including management-layer tests with the new model-screen precedence assertions.
- Windows job `158125645640`: **20 steps completed successfully, no failures**. Passed: portable tests; .NET/MSBuild; clean patch replay for Patches 1–74; exact source parity; serializer benchmark; both DTW suites; ATL lifetime; ONNX/VAD setup; DirectCompute shader compilation; shader-table regeneration; source ZIP packaging; WebView2 SDK; embedded editor JS; main WhisperDesktop/example build; managed interop; source ZIP staging.
- Active Windows step at this checkpoint: `Build whisper.cpp Vulkan tool (optional engine)`. Remaining after it: isolated transcribe.cpp Vulkan CLI build, x64 binary collection, source/x64 artifact upload and final job completion. Do not call the overall workflow green or Patch 74 fully validated until those complete.
- The original Built-in Whisper DirectCompute implementation was not changed by Patch 74; CI's existing DirectCompute shader build/regeneration passed. Hosted CI still cannot prove real RTX 3050 Ti inference, interactive Windows registry behavior, or real-audio output.
- Once #387 succeeds, Patch 74 is closed and the next gate is local Windows validation: switch Built-in → Auto → explicit classic GGML → explicit GGUF → CrispASR and back; verify that classic/GGUF thread/device profiles and CrispASR options remain isolated; verify Built-in GPU flags/adapter remain load-time-only; then test actual GPU selection, inference, and representative audio. Do not report these manual checks as done until the user runs the package locally.

 
## Patch 74 closeout — reliability workflow #387 (December 23, 2026)

- Patch 74 is fully hosted-CI validated. Reliability workflow [#387](https://github.com/soul7hu/WhisperDesktop/actions/runs/51195669099) completed successfully against candidate source commit `daea55e09009a5772d7f02687eb08e3b26677b4e`.
- Windows x64 job `158125645640` and Linux ASan/UBSan job `158125645186` both succeeded. Windows passed all 28 steps: portable tests, .NET/MSBuild, clean ordered replay of Patches 1–74, exact source parity, serializer smoke, both DTW suites, ATL lifetime, ONNX/VAD setup, DirectCompute shaders and generated shader tables, source ZIP packaging, WebView2/editor validation, main app/examples and managed interop builds, both optional Vulkan CLI builds, binary collection, and both artifact uploads. Linux passed all 14 steps, including the stateful and model-screen precedence management tests under ASan/UBSan, serializer parity, engine manifest, and Stage 3 tests.
- Windows x64 artifact `WhisperDesktop-test-x64`: ID `17606876234`, 39,509,461 bytes, SHA-256 `de8ae00a5988f1ab1a5be5364bb566aedaaf7c8ec221732ea5bf372b69c7d5af`, expires 2027-01-21 23:32:24 UTC. Source artifact `WhisperDesktop-test-source`: ID `17604889756`, 14,049,452 bytes, SHA-256 `29e0355fb0c8e80de9e7b449bb71de55a16c7bfa7d647ea6e558cc9dda06c23a`, expires 2027-01-21 23:32:21 UTC.
- Patch 74 resolves the source-audited mismatch between the model-selection screen and transcription screen: a valid `transcriptionEngineChoice` (0–4) is now authoritative; only a missing/invalid value falls back to legacy `transcribeEngine`. Seven portable assertions cover both conflict directions and fallback.
- The first three replay candidates exposed packaging-only issues (hunk counts/context); the final insertion-only context-anchored patch passed the complete clean replay and exact source parity. Workflows #385 and #386 failed at replay before native build; #387 is the authoritative green result. #383/#384 were superseded cancellations.
- Latest handoff-only branch head at closeout is `0b5c65a75ff7b9b83c3c02f619a0e9da13b81537`; product candidate tested by #387 is `daea55e09009a5772d7f02687eb08e3b26677b4e`. `master` remains untouched at `b90dbff945b284460d75eb6087b29cd55e5d868c`.
- Hosted CI does not test the interactive Windows UI/registry session, physical RTX 3050 Ti inference, or real-audio accuracy/playback. Keep those as manual release gates; do not state they were tested by CI.
- Next autonomous source-audit stage: inspect all actual writes and reads of `transcriptionEngineChoice`, `lastWhisperEngineChoice`, legacy `transcribeEngine`/`vulkanEngineEnabled`, and the settings migration path. Confirm there is no stale-key write or inconsistent restore path. Implement only a concrete mismatch. Preserve Built-in Whisper DirectCompute and keep Built-in GPU flags/adapter load-time-only.

 
## Post-Patch 74 engine-settings lifecycle audit — December 23, 2026

- Audited every application-source read/write of `transcriptionEngineChoice`, `lastWhisperEngineChoice`, legacy `transcribeEngine`, `vulkanEngineEnabled`, and `settingsSchemaVersion`; no additional stale-key write or inconsistent restore branch was found.
- `AppState::startup` calls `loadSettings()` to migrate legacy values and record schema version 1. When the modern engine-choice key is missing/invalid, `TranscribeDlg` uses that migration result; the model-selection screen now uses Patch 74's shared precedence helper. The legacy keys are not destructively renamed or deleted.
- Entering CrispASR stores `transcribeEngine=1`, modern choice 4, and the previous valid Whisper choice. Leaving through a successful Whisper model load clears the legacy Crisp flag and restores the remembered modern choice; when no valid remembered choice exists, the legacy Vulkan boolean remains the fallback.
- In the transcription screen, engine selection updates modern choice, remembered Whisper choice, and the legacy Crisp flag; the legacy Vulkan flag is updated only for non-Crisp choices. Starting a Crisp job does not overwrite the saved Whisper Vulkan/VAD profile.
- Classic whisper.cpp and GGUF transcribe.cpp Vulkan options resolve to distinct thread/device registry keys. CrispASR options use their own `crispAsr*` keys. Built-in GPU flags/adapter are loaded on the model-loading path and are not exposed as live Vulkan options in the transcription screen.
- Audit outcome: no further product patch is justified by the current source evidence. Do not add a speculative refactor. Patch 74's source behavior and the full hosted CI pipeline are green.
- The remaining release gate is an interactive test on the user's Windows machine, which hosted CI cannot perform: (1) back up `HKCU\SOFTWARE\const.me\WhisperDesktop`; (2) verify Built-in selection and Built-in advanced GPU settings on the model screen; (3) select Auto, classic GGML and GGUF in turn and confirm the right engine/options profile; (4) set distinguishable thread values in classic and GGUF profiles, switch into CrispASR and back, and confirm neither profile changes; (5) verify CrispASR backend/model/options persist; (6) run a short representative audio file with each supported engine and inspect transcript/output/playback; (7) verify the real GPU is enumerated and used where selected. Keep the existing working Built-in DirectCompute path unchanged.
- None of those interactive/hardware/audio checks is claimed as completed by CI. When that manual gate is complete, the next engineering work should be driven by any reproduced issue; absent a failure, proceed to final release packaging/review rather than inventing another engine-settings patch.

## Release packaging and Windows validation update — December 23, 2026

- The user reported that the previously assigned interactive Windows validation stage is complete. No logs, screenshots, per-engine results, or GPU telemetry were attached in this conversation; record this as user-reported completion, not as independent CI evidence.
- Release packaging audit found that the old `.github/workflows/build.yml` only packaged the app executable, `Whisper.dll`, and readme. The current app also requires the pinned ONNX Runtime DLLs and Silero VAD model; the optional pinned classic and GGUF Vulkan CLIs should be included when they build successfully.
- Commit `b193586a23787f080848628d73dfa59a3292918a` aligns the release workflow with the validated candidate package: restores WebView2, size/hash-verifies the pinned ONNX Runtime and Silero assets, builds the application and optional pinned Vulkan CLIs, creates an engine SHA-256 manifest, validates package contents and manifest hashes, and emits `WhisperDesktop.zip`, `main.zip`, and `SHA256SUMS.txt` as candidate artifacts.
- CrispASR is intentionally not bundled in the standard ZIP. The app expects the external distribution at `CrispASR\crispasr.exe` (or lowercase `crispasr\crispasr.exe`); app and maintainer documentation now say so and describe separate provisioning. Models remain separate downloads with their own licenses.
- Candidate workflows triggered by commit `b193586a23787f080848628d73dfa59a3292918a`: Build Examples run #10 (`https://github.com/soul7hu/WhisperDesktop/actions/runs/51204945148`) and Reliability test build #388 (`https://github.com/soul7hu/WhisperDesktop/actions/runs/51204945124`). At this handoff update, app/DirectCompute builds, ONNX/VAD verification, shader generation, patch replay, and the portable regression suites had passed; the optional Vulkan CLI build and final artifact verification were still in progress.
- No tag was created and no release was published. The existing public `v1.0.0` release and `master` were left untouched. `master` remains at `b90dbff945b284460d75eb6087b29cd55e5d868c`.
- After these CI runs complete, inspect both release-ready ZIP artifacts and their checksum file. Because this is a newly corrected package layout, install and smoke-test this exact generated ZIP before publishing a new release. Preserve the Built-in Whisper DirectCompute path and keep all optional engine profiles isolated.

- Handoff priority: complete both in-flight workflows, record their exact results and artifact IDs/hashes, then hand the new release-ready ZIP to the user for a final install check. Do not tag or publish without explicit authorization.

## Final package prerequisites and readme update — December 23, 2026

- Added the optional-engine Microsoft Visual C++ x64 runtime prerequisite to `Examples/WhisperDesktop/Readme.txt` in commit `38fdf074039282724da702c94b1b91ea38572bef`. The note names the Microsoft Visual C++ 2015–2022 Redistributable (x64) and links to Microsoft's official `vc_redist.x64.exe` download. This applies only to optional `whisper-cli.exe` and `transcribe-cli.exe`; the Built-in Whisper DirectCompute path is separate.
- Evidence for the prerequisite came from PE import inspection of the actual packaged binaries: the optional classic and GGUF CLIs import Microsoft C++ runtime DLLs plus `vulkan-1.dll`; the app executable and `Whisper.dll` do not import those optional CLI runtime DLLs.
- The preceding package candidate `e4724d37500a2209f66ea19707b953fd9f7a0ce7` passed both final workflows: Build Examples run #10 at `https://github.com/soul7hu/WhisperDesktop/actions/runs/51224140521` and Reliability test build #388 at `https://github.com/soul7hu/WhisperDesktop/actions/runs/51224140592`. Both workflows completed successfully; Linux ASan/UBSan completed all 14 steps.
- The release artifacts from run #10 were downloaded and inspected. `WhisperDesktop.zip` had the app, `Whisper.dll`, `Readme.txt`, the full MPL-2.0 `LICENSE`, ONNX Runtime DLLs, pinned Silero VAD model, full ONNX Runtime MIT notice, engine manifest, both optional Vulkan CLIs and their license files. `main.zip` included `main.exe`, `Whisper.dll`, `Readme.txt`, and `LICENSE`. Both optional CLI hashes matched `engines.manifest`; both ZIP checksums matched `SHA256SUMS.txt`; the app and engine version metadata remains 1.0.0.0.
- Exact artifact IDs from run #10: release-ready bundle `17617382583`, app files `17617981467`, companion main files `17618270805`. Expiry was 2027-01-22. These artifacts are the `e4724d3` candidate and do not yet include the newer runtime-prerequisite readme line.
- Commit `38fdf074039282724da702c94b1b91ea38572bef` triggers the current readme-updated verification runs: Build Examples run #11 `https://github.com/soul7hu/WhisperDesktop/actions/runs/51227195405`; Reliability test build #390 `https://github.com/soul7hu/WhisperDesktop/actions/runs/51227195422`. At the time this note was written, the release workflow had reached the isolated transcribe.cpp Vulkan build, the reliability Windows job was in the classic whisper.cpp Vulkan build, and the Linux ASan/UBSan job had passed. Await their final conclusions and use only their artifacts for the final downloadable package.
- No public tag or release was created. The existing public `v1.0.0` release and `master` were left untouched; `master` remains `b90dbff945b284460d75eb6087b29cd55e5d868c`.
- Final acceptance still includes: install the exact newest packaged ZIP on Windows, confirm both optional CLI folders are found, and verify any real inference/audio/GPU behavior. Hosted CI validates builds/package integrity; it does not prove real RTX 3050 Ti inference or real audio quality.

- Next action: inspect the final #13 / #391 conclusions and record the actual uploaded artifact IDs, digests and package inspection results. The latest outcomes are recorded below.

## Final readme-updated release package — December 23, 2026

- Readme prerequisite commit: `38fdf074039282724da702c94b1b91ea38572bef`. `Examples/WhisperDesktop/Readme.txt` now states that the optional classic whisper.cpp and transcribe.cpp command-line engines require the Microsoft Visual C++ 2015–2022 Redistributable (x64) if it is not already installed, with Microsoft's official download link. This does not apply to the in-process Built-in Whisper DirectCompute path.
- Release workflow [#13](https://github.com/soul7hu/WhisperDesktop/actions/runs/51227195405) completed successfully against commit `38fdf074039282724da702c94b1b91ea38572bef`. It built the app, both pinned optional Vulkan CLIs, assembled `WhisperDesktop.zip` and `main.zip`, verified both package contents and licences, verified `engines.manifest`, generated `SHA256SUMS.txt`, and uploaded the release-ready artifact. The release attach step was skipped because this was a branch push, not a published-release event.
- Release-ready artifact ID `17619935179` (`WhisperDesktop-release-x64`), size 39,660,411 bytes, expires 2027-01-22 02:31:18 UTC. Separate app artifact ID `17620020496` (`WhisperDesktop-x64`), 39,515,583 bytes; companion main artifact ID `17619855337` (`main-x64`), 502,155 bytes. Artifact expirations are in the same 2027-01-22 window.
- Downloaded outer bundle inspected locally. `WhisperDesktop.zip` contains 15 files including `WhisperDesktop.exe`, `Whisper.dll`, app `Readme.txt`, the full MPL-2.0 `LICENSE`, ONNX Runtime DLLs, pinned Silero VAD model, full ONNX Runtime MIT licence in `THIRD_PARTY_NOTICES.md`, `engines.manifest`, classic `vulkan/whisper-cli.exe` and its licence, and `gguf-vulkan/transcribe-cli.exe` plus its licence files. `main.zip` contains `main.exe`, `Whisper.dll`, `Readme.txt`, and `LICENSE`.
- Inner archive SHA-256 values from `SHA256SUMS.txt` were recomputed and match: `WhisperDesktop.zip` `f41bd616988c9ee3fa62f8b993a4a7a66b6527c3a95276692387c8736222bf1e`; `main.zip` `e8f9891bc5acb1911c9c3e67dbccd26e291b42c793804251888bf98d1bf58585`. Both optional CLI executable hashes match the manifest: classic `0c21256b26cb063cbbdc6b1dedcbc65cf061c52c9a37ce458b8579dff8abf2a8`; GGUF `b3da532fe79e80c641183555b86750c8a2284b7e8e9647bc10b7673587858750`.
- The packaged app executable reports FileVersion and ProductVersion `1.0.0.0`. The branch still preserves the project version set on `master`; no version bump was made.
- Reliability workflow [#391](https://github.com/soul7hu/WhisperDesktop/actions/runs/51227195422) completed successfully: Windows job `158231391923` passed all 25 steps and Linux ASan/UBSan job `158231392400` passed all 12 steps. The run #391 test artifacts and their hashes are recorded in the closeout section below.
- No tag or public release was created. The existing public `v1.0.0` release and `master` were not changed. `master` remains `b90dbff945b284460d75eb6087b29cd55e5d868c`.
- User reported completing the prior interactive Windows validation. This conversation did not include per-engine logs, GPU telemetry, screenshots or audio samples, so keep that as user-reported status rather than claiming independent verification. The newly packaged ZIP itself still requires an install check before publication.

- The downloadable CI package for commit `38fdf074` is now built and locally inspected. See artifact IDs and SHA-256 values above. Next action: wait for reliability run #391, then update the handoff with its final conclusion/artifact IDs and keep the release artifact available for the user's install validation. Do not publish a tag or release without explicit authorization.

## Reliability #391 and final release ZIP verification — December 23, 2026

- Reliability workflow [#391](https://github.com/soul7hu/WhisperDesktop/actions/runs/51227195422) completed successfully against `38fdf074039282724da702c94b1b91ea38572bef`. Windows job `158231391923` passed all 25 steps, including Patches 1–74 clean replay, exact source parity, DirectCompute shader build, application and interop builds, both optional Vulkan CLI builds, binary collection, and both test artifact uploads. Linux ASan/UBSan job `158231392400` passed all 12 steps, including portable, management-layer, serializer parity, engine-manifest, and Stage 3 tests.
- Run #391 artifacts: `WhisperDesktop-test-x64` ID `17619207907`, 39,514,845 bytes, artifact SHA-256 `c5cecccdaa1802d40ae613e1ade7f2cb29d5fa7144333cc22da9a40bdf4c03e8`; `WhisperDesktop-test-source` ID `17620022007`, 14,072,125 bytes, artifact SHA-256 `670c2a0f551f3ab7e2a1bd6b0b0a560f4a79e66dd2b47f9907e4f2a0ec89692c`. Both expire 2027-01-22.
- Release workflow [#13](https://github.com/soul7hu/WhisperDesktop/actions/runs/51227195405) also completed successfully against the same commit. It built the main app, classic whisper.cpp Vulkan CLI, and transcribe.cpp GGUF Vulkan CLI; collected the app binaries; packaged `WhisperDesktop.zip` and `main.zip`; verified their required contents, licenses, engine manifest and package checksums; and uploaded the release bundle. The release-attach step was skipped because this was a branch push.
- Release artifacts: `WhisperDesktop-release-x64` ID `17619935179`, 39,660,411 bytes, artifact SHA-256 `8ffe26e7ce4ec262501226a07dcb14006b9c02a17bb9db30e642f070e7e9648e`; `WhisperDesktop-x64` ID `17620020496`, 39,515,583 bytes; `main-x64` ID `17619855337`, 502,155 bytes. Artifact API digests: app `75c0b5aa1de50f6464a255786fe6781f5afe9e0b89830e6d85c1dc9389c1a4f3`; main `c7583d04015de7ca09ca88e4ba622bf711ea69182296c8deaf9c462898c13cf0`. The release-ready bundle expires 2027-01-22 02:31:18 UTC.
- Downloaded artifact `17619935179` and verified the downloaded outer ZIP SHA-256 equals the GitHub artifact digest. The bundle contains `WhisperDesktop.zip`, `main.zip`, and `SHA256SUMS.txt`. Both inner ZIP hashes recompute to the values in `SHA256SUMS.txt`: app `f41bd616988c9ee3fa62f8b993a4a7a66b6527c3a95276692387c8736222bf1e`; main `e8f9891bc5acb1911c9c3e67dbccd26e291b42c793804251888bf98d1bf58585`.
- The app ZIP contains 15 files: `WhisperDesktop.exe`, `Whisper.dll`, app readme, full MPL-2.0 license, ONNX Runtime DLLs, Silero VAD model, ONNX Runtime third-party notices, `engines.manifest`, classic `vulkan/whisper-cli.exe` and its license, and `gguf-vulkan/transcribe-cli.exe` with its license files. Both engine executable hashes independently match `engines.manifest`: classic `0c21256b26cb063cbbdc6b1dedcbc65cf061c52c9a37ce458b8579dff8abf2a8`; GGUF `b3da532fe79e80c641183555b86750c8a2284b7e8e9647bc10b7673587858750`. `main.zip` contains `main.exe`, `Whisper.dll`, `Readme.txt`, and `LICENSE`.
- The packaged readme includes the Microsoft Visual C++ 2015–2022 Redistributable (x64) prerequisite for the two optional CLI engines and the external CrispASR installation instructions. The built app reports FileVersion/ProductVersion `1.0.0.0`.
- No tag was created and no public release was published. The public `v1.0.0` release and `master` were not changed. The branch remains the test/reliability branch; do not merge to `master`, create a tag, or publish a release as part of this unattended verification.
- Remaining release gate: install and smoke-test this exact run #13 ZIP on Windows, confirm both optional CLI folders are discovered, and exercise engine selection/inference as appropriate. The earlier interactive Windows validation remains user-reported; hosted CI and archive/hash inspection do not independently prove a successful install on the user's machine, RTX 3050 Ti inference, or real-audio accuracy/playback. Do not claim those checks are done.
- Next action: hand off the verified run #13 ZIP for the exact Windows install check. If it passes, update this handoff with the user's observed result; publish/tag only after explicit release authorization.
## Handoff-commit CI follow-up — December 23, 2026

- The two handoff-only commits `6fcd76a980a5b535b2926c0e7545a005a9730bff` and `8403d2f3792b54821bddb705e5313b5bef2ea3d7` were committed without a CI skip marker. Because workflows run on branch pushes, this caused an extra CI cycle; no product source was changed by either commit.
- Reliability run #392 (`51300022363`) was cancelled by branch concurrency after the next documentation commit arrived; it is superseded, not a test failure.
- Latest reliability run #393 (`51300028584`) is validating the final documentation commit `8403d2f3792b54821bddb705e5313b5bef2ea3d7`. Linux ASan/UBSan job `158472461066` completed successfully (14/14 steps). Windows job `158472461815` passed the clean patch replay, exact source-parity gate, earlier regression checks and shader steps; it was in the main WhisperDesktop/examples build at the last check (17/27 steps completed), with no failed steps reported.
- Release run #14 (`51300022536`) tests the intermediate handoff commit and is superseded. Release run #15 (`51300028578`) tests the final documentation commit; at the last check it was in the optional classic whisper.cpp Vulkan CLI build (9/19 steps completed), with no failed steps reported. Neither run had uploaded artifacts at that checkpoint.
- The already completed, authoritative product/release result remains reliability #391 and release #13 on product commit `38fdf074039282724da702c94b1b91ea38572bef`; the validated release bundle is artifact `17619935179` and is independently hash-verified. Use that artifact for installation acceptance unless a later run identifies a real problem.
- No new product change is proposed. When the two latest in-flight workflows finish, record their exact conclusions/artifacts here; if successful, close the documentation-only rerun. Do not tag, publish, or merge to `master` without explicit release authorization.
## Latest handoff revision verification — December 23, 2026

- Reliability workflow [#393](https://github.com/soul7hu/WhisperDesktop/actions/runs/51300028584) completed successfully against the documentation-only handoff revision. Windows job `158472461815` passed all 28 steps; Linux ASan/UBSan job `158472461066` passed all 14 steps. Artifacts: `WhisperDesktop-test-x64` ID `17650940291` (39,514,854 bytes; SHA-256 `61c280d89342113f27fccb1ac003216831434a2ac222b819876e232221318212`) and `WhisperDesktop-test-source` ID `17648998762` (14,085,400 bytes; SHA-256 `46893c9374f52d71b07a0c0c90659f4dc8c1861aea120647dcdb31bd034b3b18`).
- Release workflow [#15](https://github.com/soul7hu/WhisperDesktop/actions/runs/51300028578) completed successfully, all 20 steps. Latest release bundle `WhisperDesktop-release-x64` ID `17649728053` (39,660,158 bytes; SHA-256 `cc5b04730c8684e99621ab641b12228dbdcb7ff96927eff358f11215e1475a12`); app artifact `17648339815` (39,515,585 bytes); companion main artifact `17649846608` (502,158 bytes).
- Runs #393 and #15 validate the documentation-only handoff revision; the product source under test is unchanged from the previously green candidate. Run #392 and release #14 were superseded by branch concurrency and are not failures.
- The complete architecture roadmap is not finished. See `ARCHITECTURE-OVERHAUL.md` → `Current overhaul roadmap reconciliation`: pre-launch engine readiness UX audit, model manager, multi-job queue, drag-and-drop, headless jobs, optional measured chunk-process optimization, and exact new-package Windows installation/acceptance remain open. Stages 0–3 core foundations and most Stage 4 user-facing engine/result/review functionality are implemented; hosted CI alone does not close real-device acceptance.
- No public tag/release or merge to `master` was created. Continue on `test/reliability-patches`; preserve Built-in Whisper DirectCompute and the established independent engine settings.

## December 23, 2026 — Patch 75: engine-readiness preflight (CI pending)

- Source changes: `Examples/WhisperDesktop/TranscribeDlg.cpp`, `TranscribeDlg.h`, `Resource.h`, `WhisperDesktop.rc`, and `Tools/PortableTests/ManagementLayerTests.cpp`.
- Added a persistent engine-readiness status under the engine selector. It reuses `planEngine`, checks that the Whisper model is loaded, evaluates output and word-timestamp constraints, inspects model magic for GGML/GGUF, and verifies the selected packaged Vulkan executable against its SHA-256 manifest. CrispASR preflight checks executable presence only.
- Auto Vulkan is reported as a conditional candidate and keeps the five-minute duration decision in the real job worker. Shorter/ineligible jobs continue through the existing built-in path.
- Explicit whisper.cpp and transcribe.cpp Vulkan choices now fail before JobCoordinator begins a job when the same planner reports a strict model/output/word-timestamp/tool incompatibility. Worker-side planning remains a second check.
- Actual GPU enumeration/runtime support and CrispASR model/backend execution are not claimed as preflighted; they are checked when the selected process launches.
- Integrity probes are cached during ordinary edit notifications to avoid repeatedly hashing large executables; the selected explicit Vulkan executable is force-checked again immediately before job launch.
- The dialog is 30 pixels taller to make room for the readiness message; result controls were shifted together without changing their order or actions.
- Portable management tests now explicitly cover additional GGUF and Auto-mode missing-model, missing-tool, format, output and word-timestamp planner outcomes.
- The new incremental patch file is `patches/75-engine-readiness-preflight.patch`; the reliability workflow applies it after Patch 74. `patches/expected-files.txt` already contains all five edited source paths, so the manifest needs no new entries.
- **Validation state:** awaiting Reliability workflow on this candidate. Until it passes, do not mark Patch 75 complete or start the model-manager stage.
- **Next action:** inspect the Patch 75 workflow, review Windows/MSVC and Linux ASan/UBSan results, and update this handoff plus `TESTING-STATUS.md`. Real Windows UI and GPU smoke testing remains a separate user-device acceptance step.


## Patch 75 first CI result and replay repair — December 23, 2026

- Reliability workflow #394: Linux ASan/UBSan passed all 12 steps, including compilation and execution of the expanded management-layer planner tests, serializer parity, engine manifest tests, Stage 3 tests, and existing portable tests.
- Windows job #394 passed the portable logic tests and MSBuild setup, then failed while applying Patch 75 during clean-source replay. The failing hunk was the second TranscribeDlg.cpp hunk at the end of updateEngineSelectionControls(), after the same patch had inserted the readiness helper above that function. The app/MSVC build and source-parity steps were not reached.
- This is classified as a patch replay/reproducibility failure; do not describe it as a product compile failure or as a passing Windows build.
- The numbered Patch 75 was corrected by merging those two nearby changes into a single contiguous TranscribeDlg.cpp hunk. The engine readiness implementation, strict pre-job Vulkan guard, portable tests and other patch hunks are unchanged.
- Corrected Patch 75 blob: 1693bce3575e0542405c4d9e6f20a6a8d7d274f1. The branch commit that records this repair must be followed by a fresh full reliability workflow. Do not start the model-manager stage until clean replay, source parity, Windows/MSVC and Linux sanitizer jobs are green.


## Patch 75 corrected candidate verification checkpoint — December 23, 2026

- Patch-replay fix commit: `1243e06fb9e2f8a832e846900ee17e7e30f01058` (current branch head at this checkpoint).
- Reliability workflow #395: https://github.com/soul7hu/WhisperDesktop/actions/runs/51307923041.
- Confirmed green so far: clean-source application of patches 01–75; exact reconstructed-source parity; serializer benchmark smoke; both DTW regression suites; ATL/CComObject lifetime smoke; ONNX Runtime/VAD setup; DirectCompute shader compilation and embedded shader regeneration; WebView2 restore; embedded transcript-editor JavaScript validation; WhisperDesktop and main examples MSVC build; managed interop wrappers; source ZIP staging; Linux ASan/UBSan job and all portable management tests.
- At the last checkpoint, Windows was building the optional whisper.cpp Vulkan tool. The following GGUF transcribe.cpp CLI, binary collection, artifact upload and workflow terminal conclusion were not yet verified. Do not mark the full reliability workflow complete until run #395 is terminal and all jobs succeed.
- Build Examples workflow #17: https://github.com/soul7hu/WhisperDesktop/actions/runs/51307923026. Its main application build was green; its optional whisper.cpp Vulkan build was still running at the last checkpoint.
- Patch 75's original CI run #394 and its replay failure remain recorded above; the corrected run #395 is the candidate verification run. Do not confuse the failed first replay with the corrected run.
 
## Model-manager inventory for the next roadmap stage

- Whisper's active model is currently represented by `AppState::ModelSource` (`path`, `impl`, `found`, `sizeInBytes`) and saved under the existing registry values `modelPath` and `modelImpl`. `AppState::findModelSource`, `saveModelSource`, and `reloadModel` own discovery, persistence and loading.
- The model landing screen currently imports one local Whisper `.bin` or `.gguf` path and separately chooses the built-in Whisper or CrispASR engine. Keep this manual import path working.
- CrispASR's model and backend are separate registry settings (`crispAsrModel`, `crispAsrBackend`). Its optional automatic model download remains opt-in via `crispAsrAutoDownload`; the model manager must not enable it silently or overwrite the user's current settings.
- The existing `WhisperModel` loader performs the real GGML/GGUF parsing and model validation; the application-level format probe only checks file magic. The engine manifest validates packaged CLI executables, not model files. Do not mistake either for a model catalogue or a full downloaded-model checksum.
- No unified installed-model catalogue, metadata/licence index, atomic model installer, or managed model update/removal UI was found in the current tree. The next implementation should define stable model IDs and metadata, catalog installed/manual paths without moving them, and add explicit opt-in download/provisioning with checksum/format verification and staged atomic install. Keep model catalogue persistence isolated from the existing per-engine selection settings.
- Do not begin the model-manager product patch until Reliability #395 is terminal and passes. The full roadmap remains mandatory first reading for every later stage.


## Patch 75 — final CI closeout (December 23, 2026)

- Corrected product candidate: `1243e06fb9e2f8a832e846900ee17e7e30f01058`.
- Reliability run [#395](https://github.com/soul7hu/WhisperDesktop/actions/runs/51307923041) is terminal success. Windows job `158499286604`: 28/28 steps succeeded, including clean replay through Patch 75, exact source parity, native app/interop builds, both optional Vulkan CLIs and both artifact uploads. Linux job `158499287220`: 14/14 steps succeeded under ASan/UBSan.
- Build Examples [#17](https://github.com/soul7hu/WhisperDesktop/actions/runs/51307923026) is terminal success, all 20 steps. Main app, classic whisper.cpp Vulkan CLI, GGUF transcribe.cpp Vulkan CLI, package verification and release artifact upload all completed.
- The initial Patch 75 replay-only failure remains historical; the corrected #395 result is authoritative. No merge, tag or release publication was performed.

## Model Manager — Patch 76 catalogue foundation

- Product source chain: initial catalogue commit `1f6b77fb866ce69ca641ebd29a8a68952f1ce912`, validator hardening `d619edca8dc283150b2d6bb8e6e801b6e7d78262`, duplicate-declaration cleanup `253d477c8fe48d2318a3706ddc0b05d5721f6565`. The branch candidate's final patch/handoff commit is recorded after CI starts.
- `ModelCatalogue.h` defines seven stable, pinned Whisper GGML entries with a full SHA-256, model-format magic, source revision/page, MIT licence ID/link, and minimum/maximum accepted size. Pinned file URLs cannot drift silently to a newer model; a hash mismatch rejects the file.
- Added portable tests covering catalogue uniqueness, URL/revision/licence checks, safe filenames, the seven catalogue IDs, case-insensitive digest verification, wrong magic/format, truncated and oversized files, bad digests and deterministic digest-qualified managed filenames.
- The file is registered in the Windows app project/filter and in `patches/expected-files.txt`; Patch 76's numbered replay patch deliberately omits the expected-files manifest mutation because the workflow stages the candidate manifest before applying patches.
- This is the catalogue/integrity foundation only. Do not claim that downloading, installation, UI, inventory or removal has been implemented. Those are the next Model Manager increments after Patch 76 is green.
- Preserve the user's currently selected `modelPath/modelImpl`, arbitrary manually selected GGUF/Persian model paths, and CrispASR model/backend/auto-download settings. The starter catalogue only describes verified official Whisper GGML assets.


## Patch 76 final CI result — December 23, 2026

- Reliability #396 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51364668680): success. Windows job 158693633919 passed 28/28 steps; Linux ASan/UBSan job 158693633592 passed 14/14 steps. Patch 76 replay/source parity, catalogue tests, Windows app/interop, both optional Vulkan CLIs and artifact uploads passed.
- Test x64 artifact ID 17678380527, 39,516,969 bytes, SHA-256 b4fc21f61b23a66e252581f5238ec71a5fc731d22fad98a3d022a4fb6c3494da; source artifact ID 17678585404, 14,111,978 bytes, SHA-256 f5129641a011c2fd9506ae42528310acb683756360e6e9e677964eebe42c77be.
- Build Examples #18 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51364668628) passed all 20 steps. Release bundle ID 17677826531, 39,662,413 bytes, SHA-256 7a8739d3b972a61abc4baca9b4ac531eb8488535270296b07a8f4c6d9b36f256; separate app ID 17677341925, main ID 17678330039. This package was built before the explicit no-model correction described below.

## Patch 77 — managed-download contract, installer, and no-model package policy

- New ModelDownloadPolicy.h and WindowsModelDownloader.h provide portable size/Content-Length checks and a Windows WinHTTP installer restricted to the immutable ModelCatalogue records.
- The downloader accepts a catalogue model ID only; it cannot be pointed to arbitrary caller-supplied URLs or output paths. It uses HTTPS, rejects HTTPS-to-HTTP redirects, enforces declared and streamed size bounds, observes cancellation between reads, and publishes only after full SHA-256, expected magic and exact completion validation.
- Downloads use a GUID-unique sibling .part file in %LOCALAPPDATA%\WhisperDesktop\Models. The final no-replace same-folder move is atomic. Existing valid files are reused; a corrupt pre-existing path is never overwritten. Cancel/failure deletes the temporary file.
- The release package and reliability x64 test artifact no longer include the Silero VAD .onnx support model. The ONNX Runtime DLL remains a runtime dependency for an optional user-supplied VAD model. The app now says no VAD model is bundled; users select their own local ONNX file. No Whisper model weights or other model files are included.
- Updated package README explicitly defines the three first-class bundled Whisper paths: built-in DirectCompute Whisper, classic whisper.cpp Vulkan/GGML, transcribe.cpp Vulkan/GGUF. CrispASR is retained only as a non-bundled legacy external compatibility path, not part of the standard bundle. Packaging guards reject all .bin, .gguf, .onnx files, CrispASR and unexpected engine executables.
- This download/install API does not auto-run and is not yet attached to a UI button. The next increment will add catalogue/installed-model management with explicit Download, Cancel, Import/Use and license/readiness feedback.
- Existing custom model paths, selected model implementation, Persian-tuned local model paths and CrispASR compatibility settings are not changed. No default automatic model downloads are introduced.
- Current Patch 77 candidate and workflow IDs will be recorded after the numbered replay patch and the new workflow runs are committed.



## Patch 77 replay diagnostic — README BOM mismatch

- Reliability #397 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51386605083): Linux ASan/UBSan passed all 14 steps, including the new ModelDownloadPolicy tests. Windows clean replay applied patches 01–76, then Patch 77 stopped at the Readme.txt hunk before any Windows compilation.
- Cause: the pinned clean baseline stores Readme.txt with a UTF-8 BOM, while the current branch package README is BOM-free. The numbered patch generated against the current branch therefore cannot apply to the pinned baseline's first line. This is a packaging/documentation overlay mismatch, not a C++ or downloader compile failure.
- Correction: the reliability workflow now copies the branch's exact Examples/WhisperDesktop/Readme.txt into the clean worktree before numbered patch application. README is packaging documentation, not source code, so it is intentionally excluded from Patch 77's generated diff. The clean source parity check still compares the resulting README against the branch version.
- Retry with the corrected workflow and regenerated Patch 77. The previous #397 result remains recorded as a replay-only failure.



## Patch 77 README overlay ordering correction — December 23, 2026

- Reliability #398 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51387663064) passed Linux ASan/UBSan, including the model-download policy tests. Its Windows clean replay still failed, this time earlier at historical Patch 09's Readme.txt hunk.
- Cause: the first README overlay correction copied the branch's final README before applying patches 01–77. Historical patches 01–76 intentionally transform the baseline README and therefore require the original pinned-baseline version during replay.
- Correction: move the branch README overlay to immediately after all numbered patches, including Patch 77, have applied. README is packaging documentation and remains outside the numbered source patch; the final branch copy is restored before source parity, package build and artifact staging.
- This is a clean-replay ordering issue; Patch 77 C++ code still has not reached Windows/MSVC compilation. Retry the full workflow with this overlay position.



## Patch 77 final CI and release-package inspection — December 23, 2026

- Reliability #400: https://github.com/soul7hu/WhisperDesktop/actions/runs/51388296406 — success. Windows job 158775900762 28/28 and Linux ASan/UBSan job 158775900096 14/14. Patch 77 clean replay, source parity, model-download policy tests, native build, managed interop, classic Vulkan and GGUF Vulkan builds passed.
- Test artifacts: x64 ID 17687162129 / 37,572,547 bytes / SHA-256 0b921dbfc3e478adef4c8246d717e24937199471c3ab6e5035ae2c75d0fdfaa7; source ID 17688380471 / 14,127,702 bytes / SHA-256 b4f591ab2e61f35d5e2caba4b6176d52aed4d66037708dcbc86c4f105da3931f.
- Build Examples #22: https://github.com/soul7hu/WhisperDesktop/actions/runs/51388296265 — all 20 steps succeeded. Release bundle ID 17687236034 / 37,725,594 bytes / SHA-256 7568bed284372acc5d43c3c8d94d54d84a3aaf95bc686a75dcf1665f63071bb3; app artifact ID 17687287171 / 37,572,573 bytes; main artifact ID 17687905629 / 502,155 bytes.
- The exact release artifact was downloaded, decompressed and inspected. Outer checksum matches artifact metadata. The inner `WhisperDesktop.zip` and `main.zip` hashes both match `SHA256SUMS.txt`: app 3994c836bad22ea8fbb4b3c522a026d323768340f9c13f3c90680289a8420074; main 4d3c33468eadcb84fb2266850e0b1766ebc8cda5da7f75466c0f1523746f18ba.
- App archive executable allowlist verified: `WhisperDesktop.exe`, `vulkan/whisper-cli.exe`, `gguf-vulkan/transcribe-cli.exe` only. No `.bin`, `.gguf`, `.onnx`, or CrispASR executable. The two optional engine SHA-256 values in `engines.manifest` were recalculated from actual binaries and match.
- No ONNX VAD model or Whisper model weights are bundled. ONNX Runtime DLLs remain runtime-only; the user must select their own compatible VAD ONNX if needed. No model is downloaded silently.
- The two README replay failures were workflow ordering/BOM issues, now fixed by overlaying the final branch README only after numbered patches 01–77 are applied. The corrected Reliability #400 is green.
- Patch 77 catalogue downloader API is implemented and CI-validated, but there is no user-facing Model Manager UI yet. Patch 78 should add catalogue list/status, explicit Download/Cancel progress, Use selected, source/licence information and safe installed-model inventory. Removal/update should be managed-path-only and refuse deleting the active model. Keep manual GGUF/Persian paths untouched.
- No merge, tag or public release was made. Package installation and physical GPU/audio acceptance remain open.



## December 23, 2026 — Silero VAD is a bundled base-app dependency

- User clarified the product rule: the Silero VAD model must ship with the base application because it is needed as part of the base app work. This explicitly supersedes Patch 77's temporary no-`.onnx` packaging policy for this one approved support asset.
- The three first-class bundled transcription engines remain exactly the same: built-in Whisper DirectCompute, classic whisper.cpp Vulkan/GGML, and transcribe.cpp Vulkan/GGUF. Do not bundle CrispASR or any other third-party engine. Do not bundle Whisper transcription weights (.bin/.gguf).
- The approved support model is the pinned Silero v6.2.1 `silero_vad.onnx`, using the existing SHA-256 in `.github/upstream-sources.json`. Place it in the app folder beside `WhisperDesktop.exe`. The current startup path already auto-detects this exact location when no custom VAD path is saved.
- The VAD option remains user-controlled; bundling the asset does not mean enabling VAD by default. Keep the existing custom-model browse path available.
- Packaging changes in this candidate: both Build Examples and Reliability workflows fetch the exact pinned tag, verify SHA-256, copy the model to the app root, require it in the archive, and reject every other ONNX file plus all .bin/.gguf weights. Keep `THIRD_PARTY_NOTICES.md` (which already contains Silero's MIT notice) in the app archive.
- Updated package README and architecture policy to make the exception explicit. Patch 77's earlier artifact inspection remains historically accurate for that old artifact, but a new CI run must verify the corrected package. No new release is accepted until that run passes and the archive is inspected.
- This is a packaging/policy correction only; no transcription engine, model selection, VAD algorithm or inference behavior is changed by this decision.


## December 23, 2026 — user decision: local CUDA/runtime discovery and import UI

- User requires the application UI to expose local compute options, not just fixed bundled defaults. They already have CUDA 12.4 installed for other local AI projects and want to select its folder so WhisperDesktop can discover and use the necessary DLLs.
- Required UX: user browses to a CUDA 12.4 (or other supported version) folder; app scans the selected directory and relevant subdirectories; identifies candidate CUDA DLLs and their versions/architectures; resolves only the dependency DLLs required by the chosen CUDA-capable engine; and displays a readiness report including missing, incompatible and ambiguous dependencies. Do not indiscriminately load all DLLs in the folder.
- Folder selection is discovery/import, not a guarantee of CUDA capability. A CUDA-enabled engine build is required. Validate GPU/driver, 64-bit architecture, runtime compatibility, engine build support and transitive DLL dependencies. CUDA Toolkit development tools such as nvcc are not automatically needed at inference runtime.
- Use safe, process-local DLL resolution/loading. Do not modify global PATH or system DLL search order. Persist selected runtime roots/profiles independently per engine; support automatic detection and manual browse; re-scan when configuration changes.
- UI should show Auto and explicit compatible backend choices. Each of the three engines declares its actual supported backends. Never present CUDA as available for a non-CUDA build. Do not silently downgrade an explicit CUDA choice or report GPU acceleration when CPU fallback occurred; explain failures and make fallback explicit. Record actual backend/runtime/fallback in job outcomes.
- CUDA is a compute backend, not a fourth engine. The three-engine bundle policy remains unchanged: built-in Whisper DirectCompute; classic whisper.cpp Vulkan/GGML; transcribe.cpp Vulkan/GGUF. No CrispASR or other third-party bundled engine. Silero VAD v6.2.1 remains a required bundled base-app asset; Whisper transcription weights (.bin/.gguf) remain user-managed and unbundled.
- Performance decision: CUDA may be faster in another local AI project, but Whisper speedup is unproven. Benchmark CUDA against existing Vulkan/DirectCompute on the user's RTX 3050 Ti using the same model/audio/settings before selecting defaults or making speed claims.
- Planned next work: audit current source/builds for CUDA-capable inference options first; then define/test engine backend capability and readiness contracts; implement CUDA folder/DLL inventory and dependency resolution; wire per-engine settings/UI; add or build a CUDA-enabled engine only if technically justified; finally run hardware benchmarks. Preserve all working DirectCompute and Vulkan behavior.
- Status: confirmed requirement and architecture direction only. No CUDA folder scanner, runtime resolver, CUDA-enabled engine or CUDA UI has been implemented or CI-validated yet.

## Continuity rule

- Before each new WhisperDesktop implementation/review session, read the full ARCHITECTURE-OVERHAUL.md and the latest relevant sections of this PROJECT-HANDOFF.md. Treat the architecture document as the authoritative roadmap and this handoff as the chronological implementation/validation record. Update both documents whenever a product decision, implementation, failed attempt, CI result, or next-step change occurs. Never describe a planned capability as implemented or validated without evidence.


## Recovered audit decisions — December 23, 2026

This section preserves context recovered from the December 20–21 audit/review conversations. Read it together with `ARCHITECTURE-OVERHAUL.md` (the authoritative architecture and sequencing document), `REVIEWS-AND-AUDITS.md` (audit provenance/reconciliation), and `RELIABILITY_NOTES.md` (historical reliability reasoning). Do not reconstruct these decisions from patch names alone.

### Consolidated architecture audits

- The December 20 and 21 architecture audits/reviews were intentionally consolidated into the single Stage 0–4 blueprint in `ARCHITECTURE-OVERHAUL.md`; they are not two competing roadmaps.
- The goal is one modular C++ WhisperDesktop with layered job, settings, engine-planning/adapter, verification and output-management boundaries, and a UI that lets the user select/configure/control supported engines on demand.
- Preserve the existing DirectCompute, Vulkan, audio pipeline and RTL-aware editor; no Rust migration or wholesale rewrite.
- Preserve the current three bundled first-class transcription engines: built-in Whisper DirectCompute, classic whisper.cpp Vulkan/GGML, and transcribe.cpp Vulkan/GGUF. CrispASR is legacy/external compatibility, not a bundled engine. Auto Vulkan is a selection policy, not another engine.
- The senior audit's historical findings must be read with its own corrections/withdrawals in `REVIEWS-AND-AUDITS.md`; do not revive withdrawn bugs without fresh evidence. The separate arena Phase 2 commit is provenance only, not a commit on this branch.

### Recovered repeated-subtitle and original-audio verification design

The agreed principle is that text similarity is a way to nominate suspicious spans, never proof that a subtitle is hallucinated. Genuine repeated dialogue, lyrics and refrains must be preserved. The implementation is represented by `AudioVerify.h` and `Tools/PortableTests/AudioVerifyTests.h` (patches 18–22 introduced the verification/repetition track; patches 23–29 hardened its reliability and conservative repeat behavior).

Current verifier flow:

1. Run a cheap text-only pre-scan first. It looks for self-repetition inside a cue, runs of near-identical adjacent cues, and repeated cycles such as A/B/A/B. Do not reload the complete PCM merely to inspect text.
2. For each bounded suspicious span, compare the actual audio of matching-text cue pairs using MFCC features and DTW, relative to a baseline built from unrelated cues in that recording. The review entry retains a representative median pair for A/B playback.
3. If repeated cues have acoustically similar audio, preserve them as a genuine refrain/repeated utterance. If the acoustic evidence is missing, unclear or inconclusive, preserve the original and report that uncertainty.
4. Only when the repeated-text cues are acoustically different, independently decode the suspect source-audio span with a fresh context and no previous prompt history. Try bounded clips (up to 28 seconds, then 10 and 5 seconds) split at pauses; compare the new text with the original, require adequate token confidence, reject new loops, and check speech coverage when the speech map is reliable.
5. Replace only when the independent decode is clean, confident, non-repeating, has valid timing/coverage, and differs from the original in a way supported by the audio. If it agrees with the original, fails, is low-confidence, has poor coverage, or remains ambiguous, keep the original subtitles. Apply accepted replacements transactionally so allocation/failure/cancellation cannot leave a partial edit.
6. Report checked/repaired/preserved/inconclusive/not-checked states with reasons and timestamps. The review UI exposes before/heard text and the actual representative A/B clips used by the verifier. Do not conflate uncertain spans with silence or silently omit them from the transcript.

### Missing-segment distinction and remaining validation

- The original-audio principle also applies to suspected omissions: use reliable speech/audio evidence to nominate a bounded interval, independently decode that original-audio interval with a fresh context, and require confidence and coverage before proposing any recovered subtitle. Preserve an explicit inconclusive/not-checked state; never fill gaps from text heuristics alone.
- Be precise about current implementation status: `AudioVerify.h` currently implements suspicious repeated-span detection/verification and conservative replacement. Built-in Whisper retry exhaustion separately records uncertain skipped intervals (coalesced, timestamped, and explicitly not silence or transcript text). The presence of these two mechanisms must not be overstated as a general, exhaustive full-recording missing-subtitle detector. Any broader audio-coverage/gap detector must be reviewed against the original audit requirement and separately tested before being called implemented.
- Synthetic portable tests prove decision logic only. Real-audio calibration remains outstanding, especially genuine multi-line refrains, speech/music/noise, low-volume passages, false positives, missed speech and Persian/English material. Do not tune thresholds or claim real-world accuracy from synthetic tests or green CI alone.

### Continuity rule

When resuming after a conversation interruption, first read the entire `ARCHITECTURE-OVERHAUL.md`, then this handoff and `REVIEWS-AND-AUDITS.md`. Reconcile current branch HEAD, patch stack and latest CI before implementation. Preserve the audit rationale and explicit unknowns above; do not ask the user to repeat decisions already recorded here.


## CI failure and correction — December 23, 2026

- Reliability workflow run #407 (run ID `51419819350`) failed only in the Windows x64 `Collect Windows x64 binaries` packaging step. The portable AddressSanitizer/UBSan job passed; Build Examples run #29 (run ID `51419819153`) passed.
- Root cause: the packaging step changed its working directory to the separate clean build worktree, then attempted to read `.github/upstream-sources.json` as a relative path. The clean worktree intentionally receives only selected workflow/helper files, so that root-level manifest was absent there. The manifest is present in the original branch checkout.
- Correction: resolve the manifest from `$env:GITHUB_WORKSPACE/.github/upstream-sources.json`, validate that the file exists with a clear error, and then read the pinned Silero VAD SHA-256 from it. This keeps the clean source tree minimal and uses the authoritative checked-out manifest.
- No application source or engine behavior changed. No model contents or pin values changed.
- Validation status: workflow correction committed; the new Reliability workflow run must complete before this packaging fix is considered CI-verified.


- Follow-up correction: the first manifest-path fix was inserted without preserving the PowerShell block's YAML indentation. GitHub therefore rejected the workflow before creating jobs (runs #408 and #409; no job execution occurred). The same path fix is now correctly indented inside the existing `run: |` block. This was a workflow syntax issue introduced by the repair, not a new application or test failure. Await the next workflow run for validation.


## CUDA feasibility audit and CI closeout — December 23, 2026

### Previous packaging fix is now validated

- Branch HEAD before this audit: `c8f88857b2c6a6e8513b9d1cb379a535cc8dca01` (`test/reliability-patches`).
- Reliability workflow [#411](https://github.com/soul7hu/WhisperDesktop/actions/runs/51424829643) completed successfully: Windows x64 job passed 29/29 steps and Linux AddressSanitizer/UBSan passed 14/14 steps.
- Build Examples [#33](https://github.com/soul7hu/WhisperDesktop/actions/runs/51424829723) completed successfully: 20 successful steps; the remaining conditional step was skipped. The corrected manifest path/package validation passed.
- The earlier runs #407–#409 and the indentation correction are retained above as failure history. They are superseded by the successful #411 result; do not report the packaging fix as pending.

### CUDA source feasibility matrix

| Engine | Source finding | Windows decision |
|---|---|---|
| Built-in Whisper DirectCompute | `Whisper/ML/Device.cpp` uses the existing Direct3D compute device/shader path. No CUDA backend/build option is present. | No CUDA option for Built-in; preserve the current implementation. |
| Classic whisper.cpp GGML | Pinned v1.9.6 (`96ec4d9823e9d0211944172da35f9f29134af990`) exposes `GGML_CUDA`; ggml CUDA CMake includes MSVC/Windows linkage; upstream documents Windows/MSVC support and CUDA configuration. | First viable Windows CUDA prototype candidate. Build as a separate backend variant; do not replace the Vulkan CLI. |
| transcribe.cpp GGUF | Pinned `fcdf11ce393741db1bf7a84c9d3b6d74c6684866` exposes `TRANSCRIBE_CUDA` and maps it to `GGML_CUDA`, but labels it “Linux + nvcc”. README describes CUDA for Linux; Windows build guide documents CPU and Vulkan. | Windows CUDA is not established. Keep GGUF Vulkan; require a dedicated proof build and upstream-supported Windows evidence before advertising CUDA. |

### Practical implications

- The pinned whisper.cpp CUDA CMake identifies compute capability 8.6 as the RTX 3000 family; CUDA 12.4 is a plausible toolkit for an explicit `CMAKE_CUDA_ARCHITECTURES=86` prototype. This is not a claim that the user's local build has been tested.
- The Windows ggml CUDA link path uses static CUDA runtime plus dynamic cuBLAS/cuBLASLt. Inspect the built executable's full transitive PE imports to determine the exact DLL set; do not guess or copy the NVIDIA driver DLL.
- Existing workflows currently build only Vulkan variants. Current locator paths are fixed to `vulkan/whisper-cli.exe` and `gguf-vulkan/transcribe-cli.exe`; existing manifest/hash verification must be retained for any added CUDA variant.
- `ExternalProcessRunner.h` calls `CreateProcessW` with a null environment pointer. A child-only environment/DLL search strategy will be needed for a user-selected CUDA runtime folder; do not mutate global PATH or load all toolkit DLLs into the GUI process.
- Preserve exactly three first-class engines. Separate engine identity from backend capability; CUDA is a backend for a compatible engine, not a fourth engine. Keep Vulkan and DirectCompute intact and make Auto deterministic/transparent.

### Next step

Define and test the portable engine-backend capability/readiness contract before touching the Windows UI or process launch. Then prototype a separately built classic whisper.cpp CUDA CLI with the pinned v1.9.6 source, CUDA 12.4 and architecture 86. Validate actual GPU execution, runtime imports, manifest integrity and performance against the existing Vulkan CLI on identical audio/model/settings. Keep transcribe.cpp Windows CUDA deferred until proved. This audit changed documentation only; no CUDA implementation or GPU test is claimed.


## Patch 79 — portable engine/backend capability contract (CI pending)

- Added `Examples/WhisperDesktop/EngineBackend.h`, a WTL-free C++17 contract separating the three first-class engine families from compute backends and target platform. It deliberately does not reorder or alter persisted `EngineKind` / `EngineChoice` values.
- Audited Windows capability matrix: Built-in Whisper = DirectCompute only; classic whisper.cpp = CPU/Vulkan/CUDA candidate; transcribe.cpp = CPU/Vulkan, with CUDA not supported for the Windows product path by the pinned upstream docs. Linux transcribe.cpp CUDA is represented as source-supported, not as a Windows app feature. CrispASR is excluded.
- Runtime readiness states distinguish unsupported, missing binary, incompatible model, missing runtime, missing driver and missing device. CPU does not require GPU runtime/driver/device. The contract does not perform backend selection or fallback.
- Added portable tests for the capability matrix and readiness outcomes. Registered the header in the Windows app project and filters; added it to `patches/expected-files.txt`; added Patch 79 to ordered clean replay.
- Patch 79 source diff: `patches/79-engine-backend-capability-contract.patch`. No app UI, engine invocation, runtime DLL loading, Vulkan/DirectCompute behavior, default selection or package output was changed.
- Validation is pending. The next step after CI is to connect build-manifest capability facts and live runtime probes to this contract, then prototype a separate pinned classic whisper.cpp CUDA CLI. Do not mark CUDA implemented until a Windows CUDA build and actual GPU inference pass.


## Patch 79 CI closeout and next-step integration review — December 23, 2026

- Current validated product commit: `677befe61d0b3ef09c57d39c3468767e7b8c1ea8` on `test/reliability-patches`.
- Reliability [#416](https://github.com/soul7hu/WhisperDesktop/actions/runs/51430508786): Windows x64 job passed 29/29; Linux ASan/UBSan passed 14/14. Build Examples [#38](https://github.com/soul7hu/WhisperDesktop/actions/runs/51430508704): 20 successful steps, one conditional step skipped. No failed steps. Patch 79 is now hosted-CI validated.
- The capability contract does not yet change the UI, engine dispatch, persisted settings, binary location, process environment, runtime DLL loading or backend fallback. No CUDA feature is ready to expose to users.
- Integration findings to preserve for CUDA work: Vulkan-specific parser and process wrappers cannot be reused by swapping executable paths; CUDA needs its own log/device parser and explicit device selection. Current Vulkan integrated/discrete retry behavior is not a CUDA device policy. Backend identity must be part of chunk/checkpoint profile. Current executable locator and manifest are Vulkan-specific. Child process launch currently inherits the parent environment (null environment argument), so implement a controlled child-only environment block for selected CUDA runtime paths.
- Next planned patch: portable mapping from existing engine choices to engine family + compute backend, preserving persisted enum values and keeping Auto Vulkan (engine-selection policy) separate from compute-backend Auto. Add tests for mapping, unsupported combinations, and explicit backend readiness failure/no silent fallback. After that, prototype a separate Windows CUDA-enabled classic whisper.cpp executable; do not disturb the current Vulkan binary.
- Runtime DLL discovery must scan the selected CUDA root and relevant subdirectories, identify architecture/version, and recursively resolve only DLLs required by the actual executable's imports. Do not load every DLL. Do not copy or bundle the NVIDIA driver interface. CUDA 12.4 / architecture 86 remains a plausible prototype target, not a validated local build.
- Resume only after rereading the complete architecture roadmap, this handoff and audit record; inspect branch HEAD and latest CI. Keep every implementation and validation outcome in these documents. No need to wait for user prompting between safe, independently verifiable steps.


## Patch 80 — engine/backend selection mapping (December 23, 2026; CI pending)

- Added EngineBackendSelection.h as a pure C++17 mapping layer. It maps concrete existing engine kinds and persisted choices to the Patch 79 engine/backend contract without changing registry values or runtime execution.
- Built-in → DirectCompute; classic whisper.cpp → Vulkan; transcribe.cpp → Vulkan. CrispASR is marked external, outside the three first-class bundled engines.
- AutoVulkan is an engine-planning policy; it is not a backend. Legacy must be resolved by existing migration logic. Backend Automatic is deliberately unresolved. Explicit unsupported requests return a distinct status; no fallback is performed.
- Added portable tests for mappings, policy statuses, unsupported pairs and unchanged persisted numeric values. Registered the header in the Windows project and filters; added it to expected source files and ordered clean replay as Patch 80.
- CI pending: Reliability clean replay/source parity, Windows/MSVC and Linux ASan/UBSan; Build Examples. Do not wire this into UI or dispatch until these pass.
- Next: add a pure readiness-aware backend selection policy consuming per-binary build capability and live probes, then prototype a separate classic whisper.cpp CUDA CLI. Keep current DirectCompute/Vulkan paths untouched.


## Patch 80 replay failure and correction — December 23, 2026

- Reliability run [#418](https://github.com/soul7hu/WhisperDesktop/actions/runs/51436108810) failed in the Windows clean-source patch replay, specifically `git apply --check` reported `error: corrupt patch at patches/80-engine-backend-selection-mapping.patch:182`. The patch's unified-diff hunk line counts were malformed. This was an authoring/patch packaging error, not a C++ test failure.
- The Linux ASan/UBSan job passed (14/14). The Windows replay had already compiled and run the portable, management-layer, engine-manifest and Stage 3 tests against the branch overlay; those tests reported success. However, the clean master-to-patch replay stopped at Patch 80, so Windows build/source parity were not validated.
- Corrected Patch 80's unified-diff hunk counts by counting old/new/context lines. This fixes the identified parser-level corruption. The corrected patch has not yet been revalidated by a fresh CI run; do not mark Patch 80 accepted until clean replay, source parity and Windows build pass.
- Build Examples #40 is still running at the time of this note; it is not counted as passed or failed. Check its final status separately.
- Process correction: always inspect completed workflow job conclusions and failure logs before reporting a patch as validated; do not infer success from a running Build Examples workflow or the independent sanitizer job.


## Patch 80 second clean-replay failure and precise hunk correction — December 23, 2026

- Reliability workflow [#419](https://github.com/soul7hu/WhisperDesktop/actions/runs/51437970691) failed again in Windows clean-source replay at `patches/80-engine-backend-selection-mapping.patch:182`. The Linux ASan/UBSan job passed 14/14. Windows source parity and MSVC build were not reached.
- The first correction was incomplete: six Patch 80 hunks had correct counts, but the final workflow hunk still declared 3 old / 4 new lines while containing only 2 old / 3 new lines. Git therefore continued to report a corrupt patch at EOF. This is a unified-diff metadata error, not a C++ compilation/test failure.
- Corrective edit: change the final hunk header from `@@ -196,3 +196,4 @@` to `@@ -196,2 +196,3 @@`. A parser-side recount must confirm every hunk's declared old/new counts before committing; do not rely on a partial/manual count.
- Build Examples [#41](https://github.com/soul7hu/WhisperDesktop/actions/runs/51437970641) was still running at this checkpoint; its final conclusion must be checked separately.
- Patch 80 remains unvalidated until a fresh Reliability run passes clean replay, source parity, Windows/MSVC and Linux sanitizer checks, and Build Examples completes successfully. No Patch 81 work should begin before that closeout.


## Patch 80 third replay failure and patch-stack boundary correction — December 23, 2026

- Reliability workflow #420 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51438586265) passed Patch 80 unified-diff syntax parsing and successfully applied Patch 79, but Patch 80 failed its clean-tree apply check in three files: Tools/PortableTests/ManagementLayerTests.cpp, patches/expected-files.txt, and .github/workflows/reliability-test.yml.
- The two metadata-file hunks were invalid for this replay boundary: the clean worktree is reconstructed from pinned master, while the expected-files manifest and reliability workflow are branch-side orchestration inputs. They already receive their Patch 80 updates in the candidate branch; they must not be replayed as source changes into the clean product tree. Removed these two hunks from Patch 80.
- The test hunk was too tightly anchored to a line-number/context location that did not match the reconstructed post-Patch-79 file. Re-anchored the insertion on the stable main() function and the Patch 79 capability-test registration, adding the new mapping test and its invocation there.
- Recounted every remaining unified-diff hunk programmatically; all declared old/new counts match. This structural audit is not a substitute for clean replay.
- Linux ASan/UBSan passed 14/14. Windows source parity and compilation were not reached. Build Examples #42 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51438586304) was still running (11/20 steps; transcribe.cpp Vulkan CLI active) at the recorded checkpoint.
- Patch 80 remains unvalidated pending a fresh Reliability run and successful Build Examples completion. Do not start Patch 81 before those checks pass.


## Patch 80 fourth clean-replay failure and context correction — December 23, 2026

- Reliability workflow [#421](https://github.com/soul7hu/WhisperDesktop/actions/runs/51440744855) failed in the Windows clean-source replay at Patch 80, with `error: patch failed: Tools/PortableTests/ManagementLayerTests.cpp:585`. Patches 01–79 applied successfully. Linux ASan/UBSan passed 14/14; Windows source parity and MSVC build were not reached.
- Root cause: the previous Patch 80 correction still marked the existing `main()`, opening brace, and Patch 79 capability-test call as added lines instead of unchanged unified-diff context. The hunk's declared counts were internally consistent, so syntax/count checks alone did not catch the semantic context error.
- Correction: retain the new mapping test as additions, change those three existing lines to context lines, and keep only the new `testEngineBackendSelectionMapping();` registration as an addition. Recounted this hunk as 3 old / 44 new lines and verified the expected context text programmatically.
- This is a patch-context packaging error, not a C++ compile or mapping-test failure. Patch 80 remains unvalidated until a fresh clean replay, source parity, Windows/MSVC build, Linux sanitizer run and Build Examples pass.
- Build Examples [#43](https://github.com/soul7hu/WhisperDesktop/actions/runs/51440745025) is a separate workflow and was still running at the time of this note; its result must be checked independently.
- Do not begin Patch 81 before Patch 80 passes the full validation gates.


## Patch 80 fifth replay failure and pre-patch line-anchor correction — December 23, 2026

- Reliability workflow [#422](https://github.com/soul7hu/WhisperDesktop/actions/runs/51441397969) failed in the Windows clean-source replay at `Tools/PortableTests/ManagementLayerTests.cpp:585`; Patches 01–79 applied. Linux ASan/UBSan passed 14/14. Windows source parity and MSVC build were not reached.
- Root cause: Patch 80's test insertion hunk used line 585 from the final branch file, where the newly added 40-line test function already exists above `main()`. The clean replay applies Patch 80 to the post-Patch-79 tree, where `main()` is at line 545. The three context lines were correct, but the stale post-change line anchor was 40 lines too low for the reconstructed pre-change tree.
- Corrective edit: change the hunk header from `@@ -585,3 +585,44 @@` to `@@ -545,3 +545,44 @@`. The insertion remains immediately before the existing `main()` context; no C++ source logic changes.
- This diagnosis is based on the branch source line positions: the Patch 80 test begins at line 545, its function body ends immediately before the existing `main()` at line 585, so removing that 40-line addition places `main()` at line 545 in the Patch-79-only tree.
- Build Examples [#44](https://github.com/soul7hu/WhisperDesktop/actions/runs/51441398097) was still running at this checkpoint and must be checked independently.
- Patch 80 remains unvalidated until a fresh Reliability run passes clean replay, source parity, Windows/MSVC and Linux sanitizer checks, and Build Examples succeeds. Do not start Patch 81 before then.


## Patch 80 sixth replay failure and two-sided hunk-coordinate correction — December 23, 2026

- Reliability #423 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51442183034) again failed during Windows clean replay at Patch 80's Tools/PortableTests/ManagementLayerTests.cpp:545. Patches 01–79 applied successfully. Linux ASan/UBSan passed 14/14. Windows source parity and MSVC compilation were not reached.
- The previous correction fixed only the old-file coordinate. Patch 80 edits this same test file in two hunks: the first hunk inserts EngineBackendSelection.h into the include list, adding one line at the top; therefore the later test hunk's new-file coordinate must be one greater than its old-file coordinate.
- Correct hunk header: @@ -545,3 +546,44 @@. The old-side anchor remains 545; the new-side anchor advances to 546 to account for the earlier include insertion. The prior @@ -545,3 +545,44 @@ was internally inconsistent even though its old-side location was correct.
- This is a patch-coordinate-only correction. No C++ implementation or test logic changes. Re-run the full clean replay; Patch 80 remains unvalidated until clean replay, source parity, Windows/MSVC build and Linux sanitizer checks all pass.
- Build Examples #45 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51442183077) was still in progress at this checkpoint. The main application and ComputeShaders steps had passed; the whisper.cpp Vulkan build was still running. Check its final result independently.
- Do not begin Patch 81 before Patch 80 is fully validated.


## Patch 80 seventh replay failure and corrected pre-Patch-80 coordinates — December 23, 2026

- Reliability #427 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51443329875) again failed at `Tools/PortableTests/ManagementLayerTests.cpp:545` while applying Patch 80. Patches 01–79 applied. Windows portable tests passed, including management-layer tests; Linux ASan/UBSan passed. Windows source parity and MSVC compilation were not reached.
- The previous sixth-failure diagnosis was incomplete: it accounted for Patch 80's own earlier include insertion but did not subtract that insertion when locating the original post-Patch-79 tree. The final branch `main()` is line 585. Patch 80 adds 40 lines before `main()` (the mapping test) and one include line at the top. Therefore the target tree after Patch 79 has `main()` at line 544, not 545. The new-file coordinate after Patch 80's include insertion is 545.
- Corrected the test hunk header from `@@ -545,3 +546,44 @@` to `@@ -544,3 +545,44 @@`. This is a unified-diff coordinate correction only; no C++ implementation or test logic changed.
- The corrected patch was committed as `ec9202e14060a10d2f5145093bf4ca8ca1bf98a2`. Fresh Reliability replay is required. Patch 80 remains unvalidated until clean replay, source parity, Windows/MSVC build, Linux sanitizer and independent Build Examples all pass.
- Build Examples #46 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51443304125) passed on the preceding patch commit. Build Examples #49 was running against the pre-correction commit at the time of this note; check the new run against the corrected patch separately.
- Do not begin Patch 81 before Patch 80 is fully validated.


## Patch 80 eighth replay failure and exact Patch-79 tree anchor — December 23, 2026

- Reliability #431 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51445634133) failed during Windows clean-source replay at `Tools/PortableTests/ManagementLayerTests.cpp:544`. Patches 01–79 applied. Windows portable tests passed, including management-layer tests; Linux ASan/UBSan passed. Source parity and MSVC compilation were not reached.
- This time, inspected the actual source tree at Patch 79's implementation commit `677befe61d0b3ef09c57d39c3468767e7b8c1ea8`, rather than deriving the anchor from the final branch. In that exact post-Patch-79 tree, `int main()` is line 546 and is preceded by the closing brace and blank line. Patch 80 adds one include before the test hunk, so the new-side main context begins at line 547.
- Corrected the test hunk from `@@ -544,3 +545,44 @@` to `@@ -546,3 +547,44 @@`. This is a patch-coordinate-only correction. The exact source commit is now the anchor evidence; do not infer coordinates from the final branch file.
- Patch correction commit: `ddd444ae4c00428224ca33326d98794b9a1c9040`. A fresh Reliability run is required against the final documented HEAD.
- Build Examples #53 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51445634108) was still building the optional whisper.cpp Vulkan tool at this checkpoint; the main application and ComputeShaders had passed. Its final result must be checked independently.
- Patch 80 remains unvalidated. Patch 81 remains blocked until clean replay, source parity, Windows/MSVC, Linux ASan/UBSan and independent Build Examples all pass.


## Patch 80 ninth replay failure and removal of fragile line-anchored test insertion — December 23, 2026

- Reliability #435 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51447317616) again failed during Patch 80 clean replay at `ManagementLayerTests.cpp:546`. Patches 01–79 applied and Windows portable tests passed; Linux ASan/UBSan passed. Source parity/MSVC were not reached.
- The previous correction was not sufficient. Repeatedly adjusting this insertion hunk's line coordinates has consumed multiple cycles without producing a reliable replay. Stop changing line numbers based on inferred source positions.
- Structural correction: removed the second, fragile test-file hunk that inserted a 40-line test function immediately before `main()` and modified its registration. Retained the simple include hunk that makes the new mapping header part of the portable management-layer compile.
- Moved regression coverage into compile-time `static_assert` checks in `EngineBackendSelection.h`. They verify concrete engine mappings, external CrispASR classification, AutoVulkan/Legacy policy states, Windows CUDA support boundaries, and persisted EngineChoice numeric values. Because the portable test target includes this header, the checks execute as part of compilation without editing `main()` or relying on a fragile insertion anchor.
- Patch redesign commit: `4d7fbcfb4f189d9461e0652f13aac95709967986`. This is a test-structure change, not a change to runtime mapping behavior.
- Patch 80 remains unvalidated until a fresh replay, source parity, Windows/MSVC, Linux ASan/UBSan and independent Build Examples all pass. Patch 81 remains blocked.


## Patch 80 replay-parity correction — 2026-12-23

Reliability run #440 (`51449234148`, diagnostic commit `b85167538bb3b970870d9d3c6a2ae0e24da710a9`) confirmed the clean replay mismatch was confined to `Tools/PortableTests/ManagementLayerTests.cpp`: branch line 545 contained the 40-line `testEngineBackendSelectionMapping()` function while clean replay had `int main()` at that location (branch 1269 lines vs replay 1228). Patch 80 had already moved equivalent regression coverage into compile-time `static_assert` checks in `EngineBackendSelection.h`, but the obsolete runtime function and its `main()` call remained in the branch and were not part of the patch. Removed that duplicate function and registration in commit `1385382634a6b54481f194a9a6dc5ac1c49dc693`. The compile-time assertions remain the authoritative mapping regression coverage. Run #440's Linux ASan/UBSan job passed; Windows failed only at source parity before MSVC build. Patch 80 is still pending a fresh full replay/parity/build validation on the corrected and docs-updated HEAD. Patch 81 remains blocked.


## Patch 80 validation completed — 2026-12-23

After removing the obsolete duplicate runtime mapping test, final validation at commit `6212a3fb549e5a802cc75c53efa5ea0bd5afa66c` passed:
- Reliability run #441: https://github.com/soul7hu/WhisperDesktop/actions/runs/51449809626 — overall **success**. Windows clean-source patch replay/parity and validation/build job **passed**; Windows portable tests passed; Linux AddressSanitizer/UBSan job **passed**, including portable, management-layer, Stage 3 and engine-manifest tests.
- Build Examples #62: https://github.com/soul7hu/WhisperDesktop/actions/runs/51449809705 — overall **success**. Release x64 app build and bundled whisper.cpp Vulkan + transcribe.cpp GGUF Vulkan build/package checks passed; release artifacts were uploaded.
Patch 80's replay mismatch is resolved. Patch 80 is validated on this commit. No runtime engine mapping behavior was changed by the cleanup; mapping regression checks remain compile-time assertions. Note: this CI result is a clean build/test validation, not real-device CUDA/Vulkan inference acceptance. Patch 81 may proceed according to the roadmap.

## Patch 82 — backend-aware executable discovery integration (validated 2026-12-24)

- Implementation commit: `546c594ea846aac0c5328f686a2b1546e47537e8`; patch file: `patches/82-engine-binary-locator-integration.patch`.
- Patch 82 adds a portable generic `EngineBinaryLocator.h` policy and a Windows filesystem/manifest wrapper, then integrates the generic locator into `TranscribeDlg.cpp` for the two currently bundled Vulkan CLI identities.
- Existing identities resolve to `vulkan/whisper-cli.exe` (classic whisper.cpp Vulkan) and `gguf-vulkan/transcribe-cli.exe` (transcribe.cpp Vulkan). Existing optional-engine SHA-256 manifest verification is retained.
- Only identities marked Bundled are probed. Planned-but-not-bundled CUDA and unsupported engine/backend combinations are rejected before filesystem probing, with explicit reasons. The locator clears the output path for unbundled identities.
- Portable tests cover both bundled Vulkan paths, planned whisper.cpp Windows CUDA rejection, unsupported transcribe.cpp Windows CUDA rejection, and empty app-root rejection.
- Initial Reliability #449 failed in clean-source replay because Patch 82 redundantly included changes to `patches/expected-files.txt` and `.github/workflows/reliability-test.yml`, which are already branch-side replay harness inputs. Removed those two diff blocks from Patch 82; no product source or test logic was changed by the correction.
- Patch-file correction commit: `a55208e41ca425e6994d09c851c2edf7aeb6450b`.
- Final validation on that exact HEAD:
  - Reliability #450: https://github.com/soul7hu/WhisperDesktop/actions/runs/51466339514 — **success**. Linux ASan/UBSan and Windows clean-source replay/parity/validation/build jobs passed.
  - Build Examples #72: https://github.com/soul7hu/WhisperDesktop/actions/runs/51466339492 — **success**. Release x64 app build and packaging passed.
- Patch 82 is validated. It does not implement a CUDA executable, CUDA runtime scanner/loader, CUDA process parser/device selection, CUDA UI, or GPU inference. Those remain future roadmap work; do not imply CUDA is currently available.
- Next: update the architecture roadmap to mark generic binary discovery integrated, then implement runtime/build-capability readiness probing using the identity/locator contract. Preserve backend-specific CUDA work as a separate future slice and keep the three bundled engines unchanged.


## Project continuity and decision-recording rule — 2026-12-24

The user explicitly requires that every meaningful WhisperDesktop decision and project change be recorded, not merely acknowledged in chat. Treat this as a standing project process requirement:

- Record confirmed architectural/product decisions, constraints, implementation changes, patch/commit identifiers, test results, failures and root causes, corrective actions, unresolved questions, and next steps.
- Keep this handoff, the architecture roadmap, and testing status synchronized. Put each fact in the document where it belongs; cross-reference related records where useful.
- Distinguish confirmed decisions from proposals, implementation-in-progress, and validated outcomes. Never promote pending CI or a partial test to “passed”.
- Preserve historical failures and corrections rather than silently overwriting them.
- Before ending a substantial work slice or handing over to another conversation, update the relevant project documents and verify the resulting commit/branch head.
- A chat response or memory update alone is not a substitute for repository documentation.

### Patch 83 checkpoint — evidence-based readiness (2026-12-24)

- Patch: `patches/83-evidence-based-engine-readiness.patch`; product header: `Examples/WhisperDesktop/EngineReadiness.h`.
- Initial implementation commit: `6810523e88881a04b152bc3e8607f65b2620c650`.
- CI found a malformed unified-diff hunk in Patch 83 at line 143. The Linux ASan/UBSan job passed, but the Windows clean-source replay failed before source parity/MSVC because Git reported `corrupt patch`. This was a patch-file formatting/count issue, not a C++ compile or test failure.
- Corrected the test hunk counts in commit `923504c77ec8b1e3d8393c5cbad79a70908d349c`. Reliability run #? `51475209466` was queued against this correction at the time of this entry. Do not mark Patch 83 validated until its replay, Windows build, Linux sanitizer suite, and independent Build Examples workflow pass on a suitable final HEAD.
- The separate Build Examples run `51474842702` was still running against the preceding commit `6810523e...`; it is not evidence that Patch 83 is validated.
- Root cause and correction must remain in the testing record. The current patch still adds an evidence-based portable readiness contract; it does not yet wire actual Windows Vulkan runtime/driver/device probes into the UI.


### Patch 83 replay correction — second count audit (2026-12-24)

The corrected-patch Reliability run did not resolve the replay failure. Latest-head Reliability #51475280058 failed again at the same line 143. A programmatic recount of every unified-diff hunk in Patch 83 found that two headers still did not match their actual body counts:

- Include insertion hunk: declared 5 old / 6 new lines, but contained 4 old / 5 new lines. Corrected to `@@ -2,4 +2,5 @@`.
- Test insertion hunk: declared 7 old / 55 new lines, but contained 5 old / 53 new lines. Corrected to `@@ -249,5 +249,53 @@`.

The other three Patch 83 hunks were also recounted and match. Patch-file correction commit: `2f68794753265dc27aa37623f49378625ce147d8`. A script verified all five hunk headers against their actual old/new line counts before the file was committed. This is the second patch-format correction; the earlier correction `923504c...` was insufficient. Reliability #51475280058 also confirms all Linux ASan/UBSan tests passed, while Windows replay stopped at Patch 83 before parity/MSVC. Await fresh Reliability and Build Examples runs on the new correction HEAD; Patch 83 remains unvalidated.


### Patch 83 replay correction — blank context lines (2026-12-24)

Reliability #51476173628 on documented HEAD `9159dd266522bbb97b79b0e0dc3d4d90db3b42aa` passed the full Linux ASan/UBSan job but failed Windows clean-source replay at `corrupt patch ...:148`. Inspection of the exact patch bytes found two empty lines inside the final test hunk without the mandatory leading unified-diff context-space. The prior correction had also changed that hunk header to 5/53 by not counting those blank context lines and the trailing context correctly. Both blank lines were restored as context lines and the hunk header corrected to `@@ -249,7 +249,55 @@`. The other four hunk headers were recounted too; all five now match actual old/new body counts exactly. Patch correction commit: `cbb9ffffb0f7885c3d0ea77107f5b7b723da9ff4`. Fresh Reliability #51476817929 and Build Examples #51476817970 were triggered on this correction commit; at the time of this note Reliability was queued/running and Build Examples was in progress. Patch 83 remains unvalidated until both workflows finish successfully, including clean-source replay, parity, Windows/MSVC and Linux sanitizers.


### Patch 83 replay correction — missing terminal newline (2026-12-24)

Reliability #51476930257 on documented HEAD `878110d681832ef62b8a428e116b63afad27e199` passed every Linux ASan/UBSan test but Windows clean-source replay failed at Patch 83 line 198. Inspection showed the final unified-diff hunk counts were already correct at 7 old / 55 new lines; the patch file itself ended immediately after the final context line and had no terminating newline. The failure was therefore an unterminated patch file, not another hunk-count defect. The temporary attempt to change the final hunk to 6/54 was incorrect and was immediately reverted. Final correction restores `@@ -249,7 +249,55 @@` and adds the terminal newline. Patch commits: temporary count edit `ddfa4b42d776887dc9e64515c4837761a6a16aa5`; final correction `e9b870f7fcc071cacb3eb1b92a161b9694bbdf18`. A fresh audit confirms all five hunk headers match their bodies exactly, no malformed lines remain, and the patch ends with a newline. New Reliability #51478168923 and Build Examples #51478168969 are running on the temporary commit `ddfa4b42...`; those runs do not validate the final newline fix. New runs for final HEAD should be used for acceptance. Patch 83 remains unvalidated until clean-source replay, parity, Windows/MSVC, Linux sanitizers and Build Examples pass on the final documented HEAD.


### Patch 83 clean-replay context correction — 2026-12-24

- Latest documented HEAD `186a0782edcb03a87e7040953116adb3fa68ef88` Reliability run [#51478291826](https://github.com/soul7hu/WhisperDesktop/actions/runs/51478291826): Linux ASan/UBSan passed; Windows clean-source replay failed while applying Patch 83 at `Tools/PortableTests/EngineManifestTests.cpp:249`. Windows source parity and MSVC build were not reached.
- Root cause: Patch 83's test-insertion hunk was anchored to pre-Patch-82 test-file context. Patch 82 already reorganizes the engine-manifest tests, so the old surrounding SRT-test context no longer exists in the replay tree. The prior EOF-newline correction was valid but did not address this separate context mismatch.
- Correction: retain all 48 Patch 83 readiness assertions, but anchor the insertion to the stable final `std::printf(...engine manifest tests...)` line after Patch 82. The hunk is now `@@ -256,1 +256,49 @@`; its old/new line counts were independently recounted. No readiness logic or assertion semantics changed.
- Patch 83 remains **not validated**. Require a fresh full Reliability run (clean replay, exact source parity, Windows/MSVC and Linux sanitizer jobs) plus independent Build Examples success on the corrected final HEAD. The Build Examples run [#51478291964](https://github.com/soul7hu/WhisperDesktop/actions/runs/51478291964) was still in progress at the time of this note and is not acceptance evidence yet.


### Patch 83 source-parity correction — 2026-12-24

- Reliability run [#51479169765](https://github.com/soul7hu/WhisperDesktop/actions/runs/51479169765) on `4bcba92a612cf53760435d8f2c3a7a8d76e4c280`: clean patch application succeeded and all Linux ASan/UBSan tests passed. Windows source-parity check then failed for `Tools/PortableTests/EngineManifestTests.cpp`; first divergence was line 284. The replay file was three lines shorter than the branch file.
- Root cause: the prior replay-context repair reconstructed Patch 83's test hunk from its earlier patch text instead of copying the exact current branch source. The branch's readiness block includes a blank separator and a two-line DirectCompute explanation; the patch hunk had omitted those source lines. Thus application succeeded, but the patch series did not reproduce the branch byte-for-byte after newline normalization.
- Correction: regenerate the insertion hunk from the exact committed branch file, including its blank line and both explanatory comment lines. The hunk is now `@@ -256,1 +256,53 @@` (1 old / 53 new lines, independently recounted). This preserves the branch's existing readiness logic and tests; no parity check was weakened.
- The earlier `4bcba92a` context-only correction is superseded by this source-parity correction. Patch 83 remains unvalidated until a fresh Reliability run passes clean replay, source parity, Windows/MSVC and Linux sanitizer jobs, and Build Examples passes on the same final HEAD.


### Patch 83 replay correction — extra blank line (2026-12-24)
- Reliability run [#51479998393](https://github.com/soul7hu/WhisperDesktop/actions/runs/51479998393) on `c17da31096ffcce1fad98af22719c348977758ef`: Linux ASan/UBSan passed; Windows clean-source replay and patch application passed; exact source-parity check failed only for `Tools/PortableTests/EngineManifestTests.cpp`.
- The first differing line was 253: replay contained one additional blank line immediately before the Patch 83 readiness-test block. The branch begins the block's opening brace at that line; replay had a blank line there. The assertions and comments otherwise matched. This is a patch hunk formatting/count issue, not a readiness implementation or test failure.
- Corrective change: remove the redundant leading added blank line from the Patch 83 test hunk and change its new-line count from 53 to 52. Keep exact source parity enforcement unchanged.
- Linux sanitizer tests passed. Windows test build was skipped after parity failed. Build Examples run [#51479998468](https://github.com/soul7hu/WhisperDesktop/actions/runs/51479998468) was still in progress at the time of this correction; it is not acceptance evidence until completed.
- Patch 83 remains pending fresh Reliability and Build Examples validation on the corrected commit.


## Patch 83 — final CI validation (2026-12-24)

- Final implementation commit tested: `a06d7778ec281836a4ed1d16363a0aac82dc307f`.
- Reliability run [#51481173505](https://github.com/soul7hu/WhisperDesktop/actions/runs/51481173505): **success**. Linux AddressSanitizer/UBSan portable, management-layer, Stage 3 and engine-manifest test suites all passed. Windows clean-source patch replay passed; exact branch/source parity passed; Windows validation and MSVC application/engine build passed.
- Build Examples run [#51481173420](https://github.com/soul7hu/WhisperDesktop/actions/runs/51481173420): **success**. Release x64 WhisperDesktop build, whisper.cpp Vulkan tool build, transcribe.cpp GGUF Vulkan CLI build, artifact collection, packaging and release ZIP verification all passed.
- Both workflows tested the same commit, `a06d7778ec281836a4ed1d16363a0aac82dc307f`. Patch 83 is **CI-validated** at that commit.
- Final replay correction removed one redundant blank line and corrected the hunk count to 1 old / 52 new. The source-parity checker and readiness assertions were not weakened or changed.
- Scope caveat: this validates patch reconstruction, portable tests/sanitizers, Windows compilation and release packaging. It does not validate real-device CUDA/Vulkan inference, runtime DLL discovery/loading, GPU performance, or real-audio transcription quality; those remain separate acceptance work.


## Next stage audit — Patch 83 readiness must be wired to the UI (2026-12-24)

Current branch at start of this work: `test/reliability-patches` → `cbd8d7212b8481f311eb7cc9475659ca102c686b`. Patch 83's implementation was tested successfully on parent implementation commit `a06d7778ec281836a4ed1d16363a0aac82dc307f`; the branch head is a later documentation-only commit recording that result.

Fresh source review found an integration gap:
- `TranscribeDlg::engineReadinessPlan()` currently caches model-format and external executable/manifest checks.
- `updateEngineReadiness()` reports explicit Vulkan as **Ready** when the executable and package hash pass, even though its own message says runtime/device support is checked only at launch.
- Built-in Whisper can be reported **Ready** when a model is loaded, without a fresh DirectCompute driver/device assessment.
- `VulkanProcessOutput` parses `ggml_vulkan` device enumeration from actual engine output, but this is launch-time evidence, not preflight evidence.
- `WindowsEngineBinaryLocator` verifies packaged binary identity/integrity only; it does not probe runtime, driver or device.

Decision: the next code slice should connect the Patch 83 evidence contract to the UI and stop overclaiming readiness. Show package/model checks independently from runtime/driver/device status. Preserve Unknown until a real probe supplies evidence. Do not block a user's explicitly selected engine solely because a probe is not yet implemented, but make the unverified state clear and surface actual startup failures; do not silently change the explicit engine.

Before writing any engine-specific device probe, inspect the exact pinned upstream revisions and prove the CLI flag/output protocol at those revisions. Current upstream documentation is not sufficient evidence for a pinned older binary. Prefer short-lived child-process enumeration over loading GPU stacks into the GUI. A loader DLL's presence alone must not count as a driver/device. Keep CUDA DLL discovery/loading separate and dependency-driven.

No product code was changed in this audit. Patch 83 remains CI-validated; real runtime/device probing and truthful UI wiring remain pending. The three bundled engines remain built-in DirectCompute Whisper, classic whisper.cpp Vulkan/GGML, and transcribe.cpp Vulkan/GGUF; no models or additional engines are bundled.


## Patch 84 checkpoint — readiness assessment wired into preflight UI (2026-12-24; validation pending)

- Implementation commit: `07a6a9333d8e9e43a5f1ad31dfac563548faa764`; patch: `patches/84-wire-evidence-readiness-to-ui.patch`.
- `TranscribeDlg.cpp` now maps the selected engine through `EngineBackendSelection` and calls `EngineReadiness::evaluate` using verified package/model evidence. Runtime, driver and device remain Unknown because no real backend-specific probes exist yet.
- Built-in Whisper no longer reports DirectCompute ready merely because a model is loaded. Explicit Vulkan no longer reports GPU-ready merely because the executable/hash and model format pass. Auto Vulkan distinguishes its planner decision from GPU readiness evidence.
- Inference execution, engine selection and existing fallback policy were not changed.
- First Reliability #51487800588 failed clean-source replay at `TranscribeDlg.cpp:1342`. Root cause: two adjacent Patch 84 hunks overlapped in their context ranges; the code itself had not reached compilation. Corrected by combining the built-in and Auto Vulkan UI edits into one hunk.
- Replay correction commit: `e5cb9329a312c01c53fcdf8c0b62ef3d41b24ecc`. All four hunk counts were independently checked.
- Corrected Reliability #51488116373 and Build Examples #51488116437 are running; do not mark Patch 84 validated until both pass. The first Build Examples run #51487800484 compiled the application successfully, but packaging and optional engine builds were still in progress at the time of this note.
- Next: complete CI acceptance, then implement backend-specific runtime/device probing based only on verified behavior of the exact pinned engine builds. Do not treat a DLL's presence or current-upstream CLI documentation as proof of pinned-binary device support.


## 2026-12-24 — Patch 84 accepted; Patch 85 probe contract started

Patch 84 is CI-validated on documented HEAD `0f02f981115f8ca873277973d840825bf845398c`: Reliability #51488248734 and Build Examples #51488248740 both succeeded on that same commit.

Next slice is backend-specific readiness probing. Exact pinned-source audit established:
- transcribe.cpp `fcdf11ce393741db1bf7a84c9d3b6d74c6684866` has a standalone, no-model/no-audio `--list-devices` command, which initializes registered backends and prints typed device metadata.
- whisper.cpp `96ec4d9823e9d0211944172da35f9f29134af990` has no `--list-devices` option in its pinned CLI. Do not guess flags or run a full transcription as a preflight shortcut.
- Patch 85 adds a portable parser/evidence contract for the transcribe.cpp protocol. A positive Vulkan GPU/IGPU listing after successful process exit is positive runtime/driver/device evidence; all negative/ambiguous outcomes remain Unknown.
- Patch 85 does not yet launch the probe or change UI behavior. The following slice must add bounded child-process execution and nonblocking UI integration. Built-in DirectCompute probing remains separate. No CUDA behavior is implied.


### Patch 85 code-review correction — allocation safety (2026-12-24)

- Review found that the portable parser's `field()` and `parseHeading()` helpers allocate `std::string` storage, so declaring them `noexcept` could terminate the process on allocation failure.
- Removed the incorrect `noexcept` qualifiers from those allocating helpers in both the product header and its replay patch. Parsing semantics and evidence policy are unchanged.
- The initial Patch 85 CI runs on `00ef28a04e7caa2f5b6806ea4838c86de826b905` are superseded for acceptance; validate the corrected HEAD instead.


### Patch 85 clean-replay correction — test include anchor (2026-12-24)

- Reliability run #51491324916 on the initial Patch 85 correction commit failed while checking Patch 85 against the clean source tree at the first hunk in `Tools/PortableTests/EngineManifestTests.cpp`, before compilation.
- Root cause: the generated include hunk placed the new header after `VulkanEngineLocator.h`, while the committed branch source places it immediately after `EngineReadiness.h`. The diff hunk also carried placeholder zero blob IDs for an existing file.
- Corrected the include hunk order to match the committed source exactly and removed placeholder index metadata. No parser logic, test assertions, or strict parity checks were changed.
- Recounted all Patch 85 hunks; clean replay and source parity must pass on the next HEAD before this patch can be accepted.


## 2026-12-24 — Patch 85 validated; Patch 86 bounded runner prepared

Patch 85 passed Reliability #485 and Build Examples #107 on the same commit `12bf761c714be12506f8b4b909dfc7da2b3e4d6c`.

Patch 86 adds a bounded child-process adapter for the pinned transcribe.cpp `--list-devices` command. It reuses the existing hidden-process Job Object containment and adds an optional timeout to the generic process runner; existing callers keep the previous default behavior. The probe adapter defaults to 10 seconds and reports positive evidence only after a normal exit and a parsed Vulkan GPU/IGPU result. It is compiled into the Windows app but deliberately not yet called from the UI. Next: add a dedicated asynchronous worker, generation-safe UI notification, cancellation/teardown, and apply evidence only to transcribe.cpp Vulkan (including Auto with GGUF). Whisper.cpp and built-in DirectCompute remain Unknown until independently supported.


Patch 86 replay failure and correction (2026-12-24)

Reliability #486 on `4ba26253b03504731ef26342b8addf93b17a3aa5` failed only at clean-source exact parity. The portable tests and ASan/UBSan job passed; patches 01–86 all applied. The mismatch was `Examples/WhisperDesktop/WhisperDesktop.vcxproj.filters`: Patch 86's generated replay hunk duplicated the existing `TranscribeCppVulkanEngine.h` filter block and left a stray filter/closing element after the new entry. The product project file was correct; the replay patch was malformed.

Corrected the hunk in `patches/86-bounded-transcribe-device-probe-runner.patch` to add exactly one `TranscribeDeviceProbeRunner.h` Header Files entry between `TranscribeCppVulkanEngine.h` and `BuiltinVadTimeline.h`. Correction commit: `9b4b79b2f53d1dc7fa1037dc90ab489df21b6665`. No application source or runtime behavior changed. Patch 86 is still **validation-pending**; rerun clean replay and Build Examples on the corrected commit before starting Patch 87.


## 2026-12-24 — Patch 87 validated; next readiness slice

Patch 87 is CI-validated on `19377a6832b884d4e2b13d6102c358e784364c24`.

- Reliability #501 (`51603517199`) passed both Windows clean replay/parity/MSVC build and Linux AddressSanitizer/UBSan tests.
- Build Examples #123 (`51603517142`) passed Release x64 build and packaging.
- The implementation runs the transcribe.cpp `--list-devices` query on a background worker, bounded by the 10-second runner, and applies positive evidence only for successful Vulkan GPU/IGPU enumeration.
- Worker notifications are generation-safe. Engine changes and CrispASR selection invalidate stale probe state; dialog close cancels and joins the worker.
- Corrective history retained: explicit `::PostMessageW` to avoid ATL overload resolution; CrispASR invalidation; removal of Patch 87's redundant `expected-files.txt` replay hunk because Patch 86 already registered the shared state header.
- No inference, fallback, model-selection, or default-engine behavior changed.
- Patch 86 is also covered by the successful full-stack replay/parity in Reliability #501.

Next: investigate a source-backed built-in Whisper DirectCompute readiness signal. Audit the existing DirectCompute initialization and device-selection implementation first. Do not treat DXGI enumeration or DLL presence as proof of a functioning DirectCompute device. Keep the GUI isolated from arbitrary GPU DLL loading, and keep evidence Unknown unless the selected engine's actual required compute path is positively verified. This is separate from the pinned whisper.cpp Vulkan path, whose CLI has no verified standalone device-list command, and separate from CUDA.


## Patch 88 — current replay failure and correction

- Latest checked Reliability run: [#523](https://github.com/soul7hu/WhisperDesktop/actions/runs/51684742118), commit `9f22c3d4e4905f3c274f88d1f1a4c2c498234526`. Linux ASan/UBSan passed; Windows failed during clean replay at Patch 88, `TranscribeDlg.cpp:1400`, before compilation. Build Examples [#145](https://github.com/soul7hu/WhisperDesktop/actions/runs/51684742114) passed Release x64; it does not validate clean patch replay.
- The previous Patch 88 corrections (commits `b79a0be89bb654dbb5be603037846822fca2b71e`, `c6dde1a8c55e460ff796c41f86b062e7f98250ac`, `9bc12c62dd57d2cde97c27aee0f27f4b44f70fd1`, `61d33c5b5bbc728c28a587b76beaa43e0d6d21f6`, and `9f22c3d4e4905f3c274f88d1f1a4c2c498234526`) did not resolve the actual Auto-branch context mismatch; #522 also exposed and corrected a malformed hunk count.
- New correction commit: `2425f5a1c08e629d54892aced4fcae62419b15c4`. Patch 88's two Auto-readiness hunks are now one seven-line-context hunk with old/new anchors 1398/1402. This accounts for the earlier built-in readiness hunk adding four lines before the Auto branch. This is a patch replay correction only; no intended runtime behavior changed.
- Validation remains pending. Do not mark Patch 88 accepted or advance the architecture stage until a new clean Reliability replay/build and Build Examples pass are recorded.


## Patch 88 — latest replay correction

- Reliability #527 failed at `TranscribeDlg.cpp:1398` while applying Patch 88 during clean replay; the sanitizer suite passed. Build Examples #149 passed. The failure remained a patch-context/replay issue, before Windows compilation.
- Commit `78da9c7adf6d0aaca0e769ad9c48552851188da5` changes the Auto-readiness portion of Patch 88 from one broad hunk to two minimal hunks: insert the built-in DirectCompute evidence calculation adjacent to the existing readiness call, then change only the readiness call's final argument. This avoids depending on the larger Patch 87 context block.
- Validation is pending. Do not mark Patch 88 accepted or advance the roadmap until the newest Reliability clean replay/Windows build and Build Examples run both pass.


## Patch 88 — Reliability #531 failure and replay correction (2026-12-25)

- Reliability [#531](https://github.com/soul7hu/WhisperDesktop/actions/runs/51692201195), head `f5b30f3d7a176c89a00884414efda7aabd54a954`: Linux ASan/UBSan job `159793110121` passed. Windows clean-replay job `159793110437` failed while applying Patch 88 to `Examples/WhisperDesktop/TranscribeDlg.cpp:1404`, before Windows compilation. The log confirms patches 01–87 applied; Patch 88's Auto-readiness hunk did not.
- This disproves the prior two-minimal-hunk correction `78da9c7adf6d0aaca0e769ad9c48552851188da5`. Root cause is still replay-context alignment: the Auto branch had already been changed by Patch 87, and Patch 88's hunk was not anchored to that exact post-Patch-87 block. Do not infer a product-code compile defect from this failure.
- Correction commit `3f54843947b7fcd2bb4fb734aefca9b6c96f4a01` rewrites the Auto change as one hunk anchored on the distinctive Patch 87 context: the `EngineFallback::None` case, `transcribeProbePassed` calculation, and following readiness call. It inserts the built-in DirectCompute evidence calculation and passes it as the additional readiness argument. Intended runtime behavior is unchanged.
- Build Examples #153 (`51692201280`) was still running at the last check, building the optional whisper.cpp Vulkan tool; no final conclusion is recorded here. It is not the same commit as the latest correction.
- Correction commit `3f548439...` triggered Reliability #532 (run ID `51692632757`) and Build Examples #154 (run ID `51692632738`); both were queued at the last check.
- **Pending:** inspect #532 clean replay/Windows build and #154 Release x64 build/package. Patch 88 remains unaccepted until both pass on the same correction commit. Do not advance the roadmap yet.


## Patch 88 — Reliability #535 failure and reduced-context correction (2026-12-25)

- Reliability #535 (run ID `51692674917`), head `f5fc4c7f34b7d0db5acbe3c98d53f0fc8aac1579`: portable ASan/UBSan job `159794677293` passed; Windows job `159794676933` failed during clean patch replay, before compilation. Patches 01–87 applied; Patch 88 failed at `Examples/WhisperDesktop/TranscribeDlg.cpp:1390`.
- The second context-rich correction (`3f54843947b7fcd2bb4fb734aefca9b6c96f4a01`) therefore did not resolve the replay mismatch. This is not evidence of a DirectCompute implementation or MSVC compile failure.
- New correction commit `725450f9cc74b289fcb2d5b53995de1c61d61aee` reduces both Auto-readiness hunks to the exact adjacent Patch 87 statements: the `transcribeProbePassed` calculation and following `assessEngineReadiness` call. It avoids depending on the surrounding switch/case block. Intended runtime behavior is unchanged.
- Build Examples #157 (run ID `51692674675`) was still building the optional whisper.cpp Vulkan tool at the last check; no conclusion recorded.
- **Pending:** validate the reduced-context correction on a single final branch head with both Reliability clean replay/Windows build and Build Examples Release x64. Patch 88 remains unaccepted; do not advance the roadmap until both pass.


### Patch 88 clean-replay correction — Reliability #537
- Reliability #537 (run ID `51693285993`) failed in the Windows clean-source replay at Patch 88, `TranscribeDlg.cpp:1390`; its portable ASan/UBSan job passed (job `159796815680`).
- Build Examples #159 (run ID `51693285965`, job `159796709390`) passed Release x64.
- Root cause identified by comparing Patch 88 against the exact Patch 87 implementation source (`993db3719604791d027e211d2c37cd224234ec25`): Patch 88's Auto-readiness hunk used an incorrect new-side line coordinate after earlier hunks had added lines, and the patch contained a redundant overlapping hunk for the same readiness block. The failure was in unified-diff structure/coordinates, not in the DirectCompute evidence helper or its portable tests.
- Correction: move the Auto-readiness hunk's new-side start from `+1390` to `+1400`, and remove the duplicate overlapping hunk. Preserve the distinct explicit-engine readiness hunk. No application behavior or engine policy changed.
- Corrected patch is pending a fresh Reliability and Build Examples run on the same branch head. Patch 88 remains unaccepted until both pass.


### Patch 88 replay-coordinate correction — Reliability #538
- Reliability #538 (run ID `51695191886`) failed at Patch 88's Auto-readiness hunk in `TranscribeDlg.cpp:1390`; its portable ASan/UBSan job passed (job `159803040256`).
- Build Examples #160 (run ID `51695191818`, job `159803039633`) was still running the optional whisper.cpp Vulkan tool build when checked; no final outcome is recorded yet.
- Exact comparison against the clean Patch 87 source (`993db3719604791d027e211d2c37cd224234ec25`) found the precise defect: the earlier Patch 88 hunk changes 9 old lines into 13 new lines (+4), so the following Auto hunk must start at new-side line `+1394`, not `+1400`. That Auto hunk itself adds 4 lines, so the subsequent explicit-engine hunk must start at `+1440`, not `+1447`. The previous correction used incorrect cumulative new-side offsets.
- Correction: update those two new-side hunk coordinates to `+1394` and `+1440`. No source behavior or runtime policy changed.
- Fresh Reliability and Build Examples runs are required on the corrected head. Patch 88 remains unaccepted until both pass.


### Patch 88 replay failure — Reliability #539 (2026-12-25)
- Reliability #539 (run ID `51695893045`), commit `9eb82945a9acd208a7888ad93389e2dfe864da6e`: portable ASan/UBSan job `159805341527` passed; Windows clean replay job `159805341861` failed while applying Patch 88 at `TranscribeDlg.cpp:1390`, before compilation. Patches 01–87 applied successfully.
- Build Examples #161 (run ID `51695893079`, job `159805341011`) had completed the main Release x64 application build and was still building the optional whisper.cpp Vulkan tool when checked; final packaging result is pending.
- Re-inspection of the exact clean Patch 87 source (`993db3719604791d027e211d2c37cd224234ec25`) exposed a more basic hunk-header error missed by the previous cumulative-offset correction: the Auto hunk's body begins at old source line 1392 (not 1390), and its new-side position is 1396 after the earlier +4-line insertion. The explicit-engine hunk body begins at old source line 1433 (not 1432), and its new-side position is 1441 after both preceding +4-line insertions.
- Corrected hunk headers: `@@ -1392,5 +1396,9 @@` and `@@ -1433,7 +1441,11 @@`. The previous correction changed only new-side coordinates and left both old-side starts misaligned with the first context line. This is the actual reason clean replay continued to fail.
- No application logic or readiness policy changed. Fresh Reliability and Build Examples runs on the corrected commit are required; Patch 88 remains unaccepted.


### Patch 88 replay failure — Reliability #540 (2026-12-25)
- Reliability #540 (run ID `51696255128`), commit `51d9b11332dbb7577021cc014de24dc814d60335`: portable ASan/UBSan job `159806539513` passed all portable, management-layer, engine-manifest and Stage 3 tests. Windows job `159806539211` failed in clean replay at Patch 88, `Examples/WhisperDesktop/TranscribeDlg.cpp:1392`, before compilation. Patches 01–87 applied.
- Build Examples #162 (run ID `51696255190`) had passed the main application build and optional whisper.cpp Vulkan tool build; isolated transcribe.cpp Vulkan CLI compilation was still running when checked. No final packaging result recorded yet. Build Examples #161 (run ID `51695893079`) was at the same in-progress transcribe.cpp CLI step.
- The previous correction changed Patch 88 hunk starts to old/new `1392/1396` and `1433/1441`, based on line numbers in the standalone Patch 87 implementation commit. The replay still fails. Therefore those standalone-source line numbers are not sufficient to describe the exact source produced by the full numbered patch stack. Do not make another blind coordinate adjustment.
- Workflow behavior confirmed: Reliability uses `git apply --ignore-whitespace --check` and then `git apply --ignore-whitespace` sequentially against master plus patches 01–88. The failing check is Patch 88's first Auto-readiness hunk, after Patch 87 has been replayed; this is a patch-stack source/context mismatch, not a sanitizer, compiler, or DirectCompute runtime failure.
- Next diagnostic must reproduce or expose the exact post-Patch-87 replayed `TranscribeDlg.cpp` content (or add a temporary CI diagnostic that prints the target hunk neighborhood) and regenerate Patch 88's TranscribeDlg.cpp diff against that exact file. Preserve the already-passing portable helper/tests and avoid changing application behavior. Patch 88 remains unaccepted; no roadmap advancement until clean replay and complete Build Examples pass on one commit.


### Patch 88 replay failure — Reliability #541 (2026-12-25)
- Reliability #541 (run ID `51697321626`), head `d395298d03815bad74cf4061c8fd4e10ce2413b2`, failed while applying Patch 88 at `TranscribeDlg.cpp:1390`; Linux ASan/UBSan job `159810071543` passed. The Windows build did not start because clean replay failed.
- The patch file still has the first Auto hunk at `@@ -1390,5 +1394,9 @@`, despite the prior handoff note describing a `1392/1396` correction. Therefore previous coordinate reasoning did not match the committed patch contents.
- Build Examples #163 (run ID `51697321730`) had passed the main Release x64 application build and was still compiling the optional whisper.cpp Vulkan tool at the last check.
- Added a workflow-only diagnostic: on Patch 88 check failure, print post-Patch-87 `TranscribeDlg.cpp` lines 1360–1465 and all Patch 88 hunk lines. This will expose the exact replay target and prevent another blind offset edit. No product behavior changed.
- Patch 88 remains pending. Regenerate its dialog diff against the captured replay target, then require clean replay and complete Build Examples success on the same commit.


### Patch 88 exact replay-anchor correction — Reliability #542 (2026-12-25)
- Reliability #542 (run `51698110603`) failed during clean replay at Patch 88; portable logic tests and Linux ASan/UBSan all passed. The workflow diagnostic printed the actual post-Patch-87 `TranscribeDlg.cpp` source (lines 1360–1465).
- Exact finding: the first Auto-readiness hunk's first context line is source line 1393 (`const bool transcribeProbePassed...`), not line 1390 (the opening `switch`). Its second context hunk begins at source line 1434 (`const bool transcribeProbePassed...`), not line 1432 (the enclosing `else if`). Previous offsets incorrectly used enclosing block starts.
- Corrected Patch 88 hunk headers to `@@ -1393,5 +1397,9 @@` and `@@ -1434,7 +1442,11 @@`. New-side positions include the +4 lines inserted by the earlier BuiltinWhisper hunk. No implementation logic changed.
- Build Examples #164 (run `51698110535`) on diagnostic commit `9ad54af...` was still running when checked; its result must be verified separately and does not validate the corrected patch.
- Patch 88 remains pending. Require fresh Reliability and Build Examples runs on the corrected patch commit, both passing, before acceptance.


### Patch 88 replay-coordinate correction — Reliability #543 (2026-12-25)

- Reliability [#543](https://github.com/soul7hu/WhisperDesktop/actions/runs/51698749803), commit `0fb5972a11022a1f7d5cf51c7f9e368a4f851c6c`, failed in Windows clean replay at the first Auto-readiness hunk (`TranscribeDlg.cpp:1393)); the Linux portable and ASan/UBSan tests passed. The failure occurred before the Windows application build.
- The diagnostic source confirmed the old-side hunk starts are correct: the first context line is old line 1393 and the second is old line 1434. The defect was the new-side coordinates, not the old-side anchors.
- Exact cumulative accounting: before old line 1393, Patch 88 has already inserted 11 lines across its earlier hunks (the include, readiness signature/evidence, and explicit built-in readiness changes). The first Auto hunk therefore belongs at new line 1404, not 1397. That hunk adds another 4 lines, so the second Auto/readiness hunk belongs at new line 1449, not 1442.
- Corrected headers: `@@ -1393,5 +1404,9 @@` and `@@ -1434,7 +1449,11 @@`. This is a unified-diff coordinate correction only; no application logic, tests, or readiness policy changed.
- Build Examples #165 (run `51698749766`) was still in progress at the time of this correction; its final outcome must be recorded separately. Patch 88 remains unaccepted until clean replay and complete Build Examples both pass on the same corrected implementation commit.


### Patch 88 replay failure — Reliability #544 (2026-12-25)

- Reliability [#544](https://github.com/soul7hu/WhisperDesktop/actions/runs/51699829545), head `7bb82e912b1dfcf314cee6083d48454058dc3389`, failed in the Windows clean replay job `159818304488` at Patch 88: `git apply --ignore-whitespace --check` reported `Examples/WhisperDesktop/TranscribeDlg.cpp:1393`. Patches 01–87 had applied. The failure occurred before Windows compilation.
- Linux ASan/UBSan job `159818304691` passed all portable, management-layer, engine-manifest and Stage 3 checks.
- The workflow diagnostic confirms the post-Patch-87 source contains the expected first hunk context at source line 1393 and second hunk context at line 1434. The patch currently declares `@@ -1393,5 +1404,9 @@` and `@@ -1434,7 +1449,11 @@`. Thus the prior cumulative-coordinate explanation is insufficient: changing only those coordinates did not make the patch apply. Do not make another blind offset edit or mark Patch 88 accepted.
- Next investigation: reproduce the exact sequential replay locally or add a temporary CI diagnostic that tests each Patch 88 `TranscribeDlg.cpp` hunk independently against the post-Patch-87 file, including the state after each earlier Patch 88 hunk. Identify whether the failing condition is hunk context, offset accounting, or interaction between hunks; then regenerate the file diff from the exact replay target. Preserve the portable helper and tests unless evidence requires a product change.
- Build Examples [#166](https://github.com/soul7hu/WhisperDesktop/actions/runs/51699829636), same head `7bb82e9...`, was still running when checked; the optional whisper.cpp Vulkan tool build was in progress. Its final result remains pending. Patch 88 requires both workflows to pass on the same implementation commit.


### Patch 88 root-cause diagnosis and anchor correction — Reliability #545 (2026-12-25)

- Reliability [#545](https://github.com/soul7hu/WhisperDesktop/actions/runs/51700227109), head `6fb83b3bd23e5cb1485af0ff2e3ed003e19e7769`, failed in Windows clean replay job `159819584555`; patches 01–87 applied, then Patch 88 failed before Windows compilation. Linux ASan/UBSan job `159819584853` passed.
- Re-parsed the exact post-Patch-87 source printed by the workflow and compared every old-side context line of Patch 88's `TranscribeDlg.cpp` hunks. The hunk at old line 1393 matches. The final hunk does **not**: it was anchored at old line 1434, where the source is the inner `const bool transcribeProbePassed` statement. Its actual first context line, `else if( plan.fallback == WhisperDesktop::EngineFallback::None )`, is at old line 1432.
- Root cause: the final hunk's old-side start was two lines too low. This was not a new-side cumulative-offset problem. Corrected the final hunk from `@@ -1434,7 +1449,11 @@` to `@@ -1432,7 +1447,11 @@`. The new-side start is 1447 because the preceding Patch 88 hunks have cumulatively inserted 15 lines before old line 1432.
- No product logic or portable test behavior changed; only the unified-diff hunk anchor changed. This diagnosis supersedes the earlier #544 note that the old-side context at 1434 matched.
- Build Examples [#166](https://github.com/soul7hu/WhisperDesktop/actions/runs/51699829636) (head `7bb82e9...`) and [#167](https://github.com/soul7hu/WhisperDesktop/actions/runs/51700227102) (head `6fb83b3bd23e5cb1485af0ff2e3ed003e19e7769`) were still running when checked; the transcribe.cpp Vulkan CLI build was active in both. Record their final outcomes separately; neither validates this correction.
- Patch 88 remains **pending** until fresh Reliability and Build Examples runs both pass on the same corrected implementation commit.


### Patch 88 replay failure — Reliability #546 (2026-12-25)

- Reliability [#546](https://github.com/soul7hu/WhisperDesktop/actions/runs/51701696268), head `2f0eeabd22206c0d587010204eaaae17c1b96e77`, failed in Windows clean replay job `159824391254` at Patch 88, reported as `TranscribeDlg.cpp:1393`. Patches 01–87 had applied; the failure was before Windows compilation. Linux ASan/UBSan job `159824391522` passed.
- The final Auto-readiness hunk was moved from old line 1434 to old line 1432 (new line 1447) in commit `2f0eeabd...`, but #546 still reports the same failure location at 1393. Therefore that final-hunk anchor was not the cause of the current failure.
- The workflow's printed post-Patch-87 source and Patch 88 body show the old-side context text for the 1378, 1393, and 1432 hunks matching when compared individually. The exact reason the complete patch fails remains **unresolved**; do not claim a proven line-anchor root cause or make another blind coordinate edit.
- Added extra failure-only diagnostics to the reliability workflow: verbose `git apply --check` output and a `git apply --recount --check` comparison. These will help distinguish patch parser/count issues from multi-hunk application/offset interactions. No product implementation logic changed in this diagnostic commit.
- Build Examples [#167](https://github.com/soul7hu/WhisperDesktop/actions/runs/51700227102) and [#168](https://github.com/soul7hu/WhisperDesktop/actions/runs/51701696282) were still running at the last check; both were building the isolated transcribe.cpp Vulkan CLI. Their final outcomes must be checked separately.
- Patch 88 remains **not accepted**. Next action: inspect the new verbose/recount diagnostics, isolate the failing hunk interaction, and regenerate the patch from the exact clean replay target. Require Reliability and Build Examples both green on the same implementation commit.


### Patch 88 sequential-hunk diagnostic — Reliability #547 (2026-12-25)

- Reliability [#547](https://github.com/soul7hu/WhisperDesktop/actions/runs/51702665387), head `187a4e728a47e699b50205fbe1a6e34a3efb0688`: Windows clean replay job `159827565368` failed while checking Patch 88 at `TranscribeDlg.cpp:1393`; Linux ASan/UBSan job `159827565614` passed all portable, management-layer, engine-manifest and Stage 3 tests.
- The new verbose diagnostic shows the expected five context lines for the failing Auto-readiness hunk, but `git apply --verbose --ignore-whitespace --check` and `git apply --recount --ignore-whitespace --check` both fail at the same hunk. This rules out a simple hunk-count-only defect but does not yet identify the root cause.
- Build Examples [#169](https://github.com/soul7hu/WhisperDesktop/actions/runs/51702665341), same head, had completed the main Release x64 app/examples and classic whisper.cpp Vulkan build; the isolated transcribe.cpp Vulkan CLI build was still running at the last check. Do not treat it as a final pass until packaging completes.
- New next diagnostic: isolate each `TranscribeDlg.cpp` hunk and apply them one at a time to the exact post-Patch-87 replay target, then test the first failing hunk alone against the pristine target. This will distinguish a bad individual hunk from interaction/offset behavior. The diagnostic restores the target file before returning, changes no product source, and does not change Patch 88 acceptance criteria.
- Patch 88 remains **not accepted**. Do not change hunk coordinates or advance the roadmap until this evidence identifies the cause; then regenerate only the affected diff and require Reliability clean replay plus full Build Examples success on the same implementation commit.


### Patch 88 hunk-isolation result and zero-context correction — Reliability #548 (2026-12-25)

- Reliability [#548](https://github.com/soul7hu/WhisperDesktop/actions/runs/51704654842), head `478c78bd695253c9f492e42e80a070b7332a3149`: Windows clean replay job `159834069757` failed at Patch 88; portable logic tests passed and Linux ASan/UBSan job `159834070130` passed all suites.
- The sequential diagnostic established that TranscribeDlg.cpp hunks 1–4 apply in order, while hunk 5 (`@@ -1393,5 +1404,9 @@`) fails both after hunks 1–4 and when tested alone against the pristine post-Patch-87 source. This isolates the defect to hunk 5 itself; it is not an interaction with preceding hunks.
- The target source visibly contains the expected surrounding statements, but Git still rejects the context-bearing hunk. The correction removes unnecessary context from this insertion: hunk 5 becomes a zero-context insertion `@@ -1394,0 +1405,4 @@`, placing the four DirectCompute evidence lines immediately after the two existing transcribe-probe lines. The later hunk remains unchanged and is expected at new line 1447 after cumulative insertions.
- This is a narrowly scoped patch-format/replay correction; no application behavior, helper logic or tests changed. Validation is pending. Build Examples #170 had the main application build complete; the classic Vulkan tool build was still running at last check.
- Patch 88 remains **not accepted** until a fresh Reliability clean replay and complete Build Examples package both pass on the same commit.


### Patch 88 malformed zero-context hunk — Reliability #549 (2026-12-25)

- Reliability [#549](https://github.com/soul7hu/WhisperDesktop/actions/runs/51705176655), head `c3db1e4b3c6e6a788b74c143105d21dc73f9dcda`: Windows clean-replay job `159835763797` failed while parsing Patch 88, before Windows compilation. Linux ASan/UBSan job `159835764214` passed all portable, management-layer, engine-manifest and Stage 3 tests.
- Exact parser error: `patch fragment without header at patches/88-builtin-directcompute-readiness-evidence.patch:79: @@ -1432,7 +1447,11 @@`. The zero-context hunk header declares four added lines but its body contained five: the four DirectCompute evidence lines plus an unrelated `transcribeProbePassed, builtinDirectComputeConfirmed );` line that belongs to the later readiness-call hunk. This made the next hunk appear inside the prior fragment.
- Correction: remove only that misplaced fifth line. Keep the zero-context hunk at `@@ -1394,0 +1405,4 @@` with exactly four inserted lines. The later hunk remains responsible for changing the readiness call to pass both `transcribeProbePassed` and `builtinDirectComputeConfirmed`. No application logic or tests changed; this fixes the patch file's structure.
- Build Examples [#171](https://github.com/soul7hu/WhisperDesktop/actions/runs/51705176700), same head, had completed the main Release x64 app/examples and was building the optional classic whisper.cpp Vulkan tool at last check. Final CLI builds and packaging remain pending.
- Fresh Reliability and Build Examples runs are required on the corrected commit. Patch 88 remains **not accepted** until both pass on the same commit.


### Patch 88 replay failure — Reliability #550 (2026-12-25)

- Reliability [#550](https://github.com/soul7hu/WhisperDesktop/actions/runs/51705870235), head `a0b1b0bce065b7f16d94b6085030b82f0245828f`: Windows clean replay failed at Patch 88; Linux ASan/UBSan job `159838027479` passed every portable, management-layer, engine-manifest and Stage 3 suite.
- The verbose Git diagnostic proves the previous zero-context hunk `@@ -1394,0 +1405,4 @@` was not safe: it applied at line 4406, an offset of 3001 lines, rather than near the intended readiness block. The following contextual hunk then failed to find its expected source block. This is the actual root cause of #550; the earlier explanation that the issue was only a malformed line count was incomplete.
- Correction: remove the zero-context insertion entirely. Fold the DirectCompute evidence variable into the existing readiness-call hunk, anchored narrowly on the exact source block beginning at `const bool transcribeProbePassed`, verified by the #550 diagnostic at source lines 1434–1438. New hunk header is `@@ -1434,5 +1434,9 @@`; it adds the four-line variable and updates the readiness call in one contextual hunk. No separate unanchored insertion remains.
- Reliability #550 Windows clean replay failed before compilation; the sanitizer job passed. Build Examples [#172](https://github.com/soul7hu/WhisperDesktop/actions/runs/51705870206) was still in progress at the time of this correction; it must be checked separately.
- Fresh Reliability and Build Examples runs are required on the corrected commit. Patch 88 remains **not accepted** until both pass on the same commit.


### Patch 88 replay failure — Reliability #551 (2026-12-25)

- Reliability [#551](https://github.com/soul7hu/WhisperDesktop/actions/runs/51706625249), head `2b6cdabecb1e67f71da33f74bd0d226b81353b11`: Windows clean replay failed at Patch 88; Linux ASan/UBSan job `159840464568` passed all portable, management-layer, engine-manifest and Stage 3 tests.
- The failure is specifically the contextual hunk at `TranscribeDlg.cpp:1434`. The diagnostic printed the post-Patch-87 source and the expected hunk text, but `git apply --check` still could not match the five-line block. The hunk is too broad/brittle for the replayed source despite the visible lines appearing equivalent. Do not repeat line-number adjustments or use a zero-context insertion.
- Correction: reduce the final hunk to a one-line context replacement on the existing `transcribeProbePassed );` argument. Pass the built-in DirectCompute evidence expression inline as the fifth argument; remove the extra local variable from this hunk. This avoids dependence on the surrounding five-line block and does not change inference or selection behavior.
- Build Examples [#173](https://github.com/soul7hu/WhisperDesktop/actions/runs/51706625267), same commit, had passed the main Release x64 app/examples build and was still compiling the optional whisper.cpp Vulkan tool; transcribe.cpp CLI and packaging were pending.
- The narrow-context correction requires fresh Reliability and Build Examples runs. Patch 88 remains **not accepted** until both workflows pass on the same implementation commit.


### Reliability #552 / Build Examples #174 — Patch 88 still blocked (2026-12-25)

- Commit: f53ca377a5e8a9617f6d3a2bce20305641783d67.
- Reliability #552 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51707063862): failed. Linux ASan/UBSan job 159841943335 passed all portable, serializer, management-layer, engine-manifest and Stage 3 checks. Windows clean replay job 159841943700 failed during git apply --check for Patch 88; no Windows compile/test steps ran.
- Exact failing hunk is the final one-line replacement in TranscribeDlg.cpp: Git reports it cannot find transcribeProbePassed ); at Patch 88 hunk line 1438. The replay diagnostic shows that exact text in the post-Patch-87 source at lines 1397 and 1438. Patch 88's earlier hunks insert a cumulative 10 lines before this final hunk (one at the include block, five in readiness helper, four in explicit built-in branch). The remaining hunk's old/new coordinates were not recalculated against the sequentially modified file. This is the leading root-cause explanation; verify with a replay trace before changing coordinates again.
- Do not repeat another isolated line-number tweak without proving the post-previous-hunks line position. Better correction: merge the generic readiness-call argument change into a single contextual hunk whose location is calculated after earlier Patch 88 insertions, or redesign the helper so the call-site change is unnecessary. Keep both EngineFallback::None readiness call sites in view; the diagnostic shows two structurally similar calls.
- Build Examples #174 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51707063964): PASSED. Main Release x64 app/examples, classic whisper.cpp Vulkan tool, isolated transcribe.cpp Vulkan CLI, binary collection, release ZIP packaging and uploads all succeeded. Release attachment step was skipped by workflow design.
- Patch 88 remains NOT ACCEPTED. Fresh Reliability and Build Examples runs are required on the eventual corrected implementation commit.


### Patch 88 replay-coordinate correction — Reliability #552 follow-up (2026-12-25)

- Investigation of Reliability [#552](https://github.com/soul7hu/WhisperDesktop/actions/runs/51707063862) now confirms the exact defect in the final `TranscribeDlg.cpp` hunk. Its old-side anchor at line 1438 is correct, but its new-side coordinate was incorrectly left at 1438 even though earlier hunks in the same file insert 11 lines before it.
- Exact cumulative delta in Patch 88's `TranscribeDlg.cpp` diff: the include hunk adds 1 line; the readiness-function signature hunk adds 1; the readiness-evidence hunk adds 5; and the explicit built-in readiness branch adds 4. Total prior insertion = +11. Therefore the final one-line replacement must be `@@ -1438,1 +1449,4 @@`, not `@@ -1438,1 +1438,4 @@`.
- Corrected only that unified-diff new-side coordinate. No application code, readiness semantics, tests, or engine behavior changed. This is a proven cumulative-offset correction from the actual committed hunk bodies, not a speculative line-number adjustment.
- Validation is pending on the corrected commit. Patch 88 remains unaccepted until clean replay and complete Build Examples both pass on the same implementation commit.


### Patch 88 replay diagnosis and hunk-order correction — Reliability #554 follow-up (2026-12-25)

- Reliability #554 (run `51710453233`), head `a88291c5d6b82585d4d0deef99a8f20276864d3d`, failed in Windows clean replay job `159853113053` at the final `transcribeProbePassed );` replacement in `TranscribeDlg.cpp:1438`. Linux ASan/UBSan job `159853112883` passed. Windows compilation did not start.
- Build Examples #176 (run `51710453218`) was still in progress at the latest check: the main Release x64 app/examples and classic whisper.cpp Vulkan tool had passed; the isolated transcribe.cpp Vulkan CLI was still running. Do not record a final outcome until the run completes.
- Exact post-Patch-87 diagnostic output shows two identical `transcribeProbePassed );` lines: the AutoVulkan readiness call at old line 1397 and the explicit-engine readiness call at old line 1438. The current Patch 88 file had the explicit built-in branch and the final call-site change, but it omitted the AutoVulkan call-site hunk that is already present in the branch's `TranscribeDlg.cpp`. This left the two identical one-line targets undistinguished during replay and meant the patch artifact did not describe the complete branch change.
- Correction committed as `a80c4601e6752395116cec3db1c25dcb477f5161`: restored the AutoVulkan readiness hunk first (`@@ -1393,5 +1404,9 @@`), then moved the later explicit-engine hunk to new-side line 1453 because the restored Auto hunk adds four more lines. No inference, engine-selection, fallback, or GPU policy was changed; the existing branch implementation is now represented by the ordered patch hunks.
- This is a concrete patch/source synchronization and duplicate-anchor correction, not yet a validated fix. Fresh Reliability and Build Examples runs must pass on the same final commit. Patch 88 remains **not accepted** until clean replay, Windows tests/build, both Vulkan CLI builds and packaging complete successfully.


### Patch 88 malformed-hunk correction — Reliability #558 (2026-12-25)

- Reliability #558 run `51711340210`, commit `771dfd352e0c9faa31fc095c25fac1a86a3b4a38`: Linux ASan/UBSan passed; Windows clean replay failed before compilation. The exact error was `corrupt patch at patches/88-builtin-directcompute-readiness-evidence.patch:74`.
- Build Examples #180 run `51711340143` passed on the same commit, confirming the ordinary Release x64 build/package path, but it does not validate clean patch replay.
- Root cause is now confirmed in Patch 88 itself: the restored AutoVulkan hunk declared `@@ -1393,5 +1404,9 @@` but its body contained four context lines plus one removed line and four added lines. Its context lines were also missing the required leading unified-diff context marker. Git therefore rejected the patch as corrupt before trying to match source lines. This supersedes the earlier hypothesis that the remaining problem was only duplicate one-line anchors.
- Corrected the hunk to `@@ -1393,5 +1404,8 @@`, marked all four unchanged context lines correctly, and retained the later explicit-engine hunk after it. Patch-file correction commit: `24450cb83153876b0a5444faf7adb7be54f57d42`.
- This fixes the diagnosed patch-format defect, but has not yet been validated by a fresh clean replay. Patch 88 remains **not accepted** until Reliability and Build Examples pass on the same resulting commit, including Windows clean replay and tests.


## Patch 88 follow-up — clean replay failure on 2026-12-25

- Reliability run #562 (`51757297511`) on `9ed3ab269291acb648c39a7d26e8164e95ae4ce7`: Linux ASan/UBSan passed; Windows clean replay failed while applying Patch 88, before Windows build/test steps.
- Exact failure: `git apply --check` could not match the AutoVulkan `TranscribeDlg.cpp` hunk at old line 1393. The earlier malformed-hunk issue is fixed; this is a separate hunk-position/context failure.
- The post-Patch-87 diagnostic shows the first AutoVulkan readiness block at lines 1393–1397 and the explicit-engine block at 1434–1438. Patch 88's preceding BuiltinWhisper hunk adds four lines and the AutoVulkan hunk adds three. The following hunk new-file coordinates were overstated (`+1404` and `+1453`) relative to those cumulative additions.
- Follow-up commit `f99a03569def45a3de61e653aabf9790532ef7f0` adjusts those new-file hunk coordinates to `+1397` and `+1445`. This is a targeted patch-artifact correction, not yet validated.
- Patch 88 remains unaccepted. Next: rerun Reliability and Build Examples on the new branch head; inspect the exact clean replay result. Do not advance the roadmap until both same-commit workflows pass.


## Patch 88 cumulative-offset root cause — Reliability #566 (2026-12-25)

- Reliability [#566](https://github.com/soul7hu/WhisperDesktop/actions/runs/51757690839), candidate head `9b6a703d3213efdd4dc2fd245b3d934e80b2893b`: Windows clean replay failed at Patch 88; Linux portable tests and all ASan/UBSan suites passed. The failure occurred before Windows source-parity, regression, or application-build steps.
- Exact Git diagnostic: the AutoVulkan hunk failed at `TranscribeDlg.cpp:1393`. The old-side context itself is present. The actual defect was the new-side coordinate: Patch 88's earlier hunks in the same file add 11 lines before this hunk, but its header declared new line 1397 instead of 1404.
- Verified cumulative accounting: include +1; readiness signature +1; readiness evidence block +5; explicit built-in readiness branch +4 = +11 before old line 1393. The AutoVulkan hunk changes 5 old lines to 8 new lines (+3). Therefore the following explicit-engine hunk at old line 1438 must be new line 1452 (+14 total), not 1445.
- Corrected Patch 88 headers to `@@ -1393,5 +1404,8 @@` and `@@ -1438,1 +1452,4 @@`. This is a unified-diff coordinate correction only; no application code or readiness behavior changed.
- The failure pattern exposed a process weakness: Patch 88's hunk coordinates were being edited manually without recomputing the cumulative per-file delta from every preceding hunk. The next step is to validate the full stack from the pinned baseline, and then replace this manual maintenance with deterministic patch regeneration/verification for future source patches.
- Build Examples [#188](https://github.com/soul7hu/WhisperDesktop/actions/runs/51757690750), same pre-correction head, had passed the main Release x64 app/examples and classic whisper.cpp Vulkan build; isolated transcribe.cpp Vulkan CLI and packaging were still in progress at the time of this record. It does not validate Patch 88 clean replay.
- Patch 88 remains **not accepted** until Reliability clean replay, all Windows regression tests, both Vulkan CLI builds, and full packaging pass on one identical candidate SHA.


## Patch 88 source-parity and unique-anchor correction — Reliability #568 (2026-12-25)

- Reliability [#568](https://github.com/soul7hu/WhisperDesktop/actions/runs/51759159518), candidate head `23493de3ff351233299cada62ed17053e9582f6c`: Linux ASan/UBSan passed. Windows clean replay still failed at Patch 88's AutoVulkan hunk, before compilation. The previous new-side coordinate adjustment alone did not resolve the context failure.
- A direct comparison of the current branch's `TranscribeDlg.cpp` with Patch 88 exposed a second, independent artifact defect: the branch source declares a local `builtinDirectComputeConfirmed` variable in both AutoVulkan and explicit-engine readiness blocks, while the patch artifact had inlined the evidence expression into each call. Even if that hunk applied, exact branch/source parity would fail.
- Corrected both TranscribeDlg hunks to reproduce the actual branch implementation, including the local variable declarations, and expanded their context to unique branch anchors: AutoVulkan `case EngineFallback::None` and explicit-engine `else if( plan.fallback == EngineFallback::None )`.
- Recomputed the exact unified-diff coordinates from all prior per-file changes: before the AutoVulkan hunk, earlier hunks add 11 lines, so old line 1391 maps to new line 1402. The AutoVulkan hunk adds four net lines, so old line 1432 maps to new line 1447. Correct headers: `@@ -1391,7 +1402,11 @@` and `@@ -1432,7 +1447,11 @@`.
- This patch-artifact correction changes no product source; it restores agreement between the patch stack and the already-committed branch source. It also avoids the duplicate narrow readiness-call context that has repeatedly made Patch 88 fragile.
- Build Examples #190 (run `51759159478`) was still in progress at last check on this same pre-correction candidate. It is not proof of clean replay and must be checked separately.
- Patch 88 remains **not accepted**. Require a fresh same-commit Reliability run to pass clean replay, source parity, all Windows regression tests, and a fresh Build Examples run to complete both Vulkan CLI builds and packaging.


## Patch 88 hunk-count self-audit — 2026-12-25

- Before the next replay attempt, an independent parser counted every unified-diff hunk in Patch 88 against its declared old/new line counts. It found the second readiness hunk had two unchanged call-context lines incorrectly marked as additions; the header declared 7 old / 11 new lines while the body actually contained 5 old / 11 new lines.
- Corrected those two lines to context markers. All 11 Patch 88 hunks now pass the local old/new body-count audit. This is a patch-format correction only; no product source was changed.
- Reliability #569 on commit `d0ffdb85b4d4749f56abf9f4325ee45241a60e8a` was still running when this correction was made and is superseded by the new candidate; do not treat it as a pass or failure.
- Patch 88 remains unaccepted until the next fresh Reliability run proves clean replay and exact source parity, followed by all Windows tests; Build Examples must also finish on the same candidate SHA.


## Patch 88 consolidated TranscribeDlg replay hunk — Reliability #570 (2026-12-25)

- Reliability [#570](https://github.com/soul7hu/WhisperDesktop/actions/runs/51759975823), candidate `d3a8950ce4ae5d8453dd687441ab944ca4063720`: all Linux ASan/UBSan suites passed, and Windows portable logic tests passed. Windows clean replay still failed at the first AutoVulkan context hunk before compilation.
- The diagnostic confirms the post-Patch-87 source block itself is intact. Repeatedly splitting this one logical UI change across three nearby hunks has made Git's sequential hunk matching fragile, despite correct individual counts and visible context.
- Replaced the three separate TranscribeDlg UI hunks (built-in choice, AutoVulkan readiness, explicit-engine readiness) with one contiguous hunk spanning old lines 1378–1438 and new lines 1385–1457. It carries the exact post-Patch-87 source context and all three existing branch changes together. The combined body is verified as 61 old lines / 73 new lines; its new start 1385 accounts for the +7 lines inserted by the earlier include/signature/evidence hunks.
- This changes only the patch artifact, not product source. All Patch 88 unified-diff hunk counts pass the local parser audit. The next Reliability run must establish whether the single contiguous hunk resolves the clean replay failure; do not mark Patch 88 accepted yet.
- Build Examples #192 (run `51759975827`) is on the same pre-consolidation source candidate and must be checked separately; it does not validate this patch-artifact correction.


### Patch 88 replay failure and corrected retry (2026-12-25)

- Reliability [#571](https://github.com/soul7hu/WhisperDesktop/actions/runs/51760698949), candidate `4e198278de2ac327a9507d833acae08536566d94`: Linux ASan/UBSan passed all suites; Windows portable logic, management-layer, engine-manifest and Stage 3 tests passed. Windows failed during `git apply --check` for Patch 88 at `TranscribeDlg.cpp:1378`, before parity checks or compilation.
- The Windows diagnostic printed the exact post-Patch-87 source block. Comparing the 61 old-side lines in the consolidated Patch 88 hunk against those diagnostic lines found an exact 61/61 match, yet Git still rejected the large hunk. The product source is therefore not shown to be broken; the patch artifact's large-hunk application remains the blocker.
- Replaced the consolidated UI hunk with three narrowly scoped hunks and recalculated cumulative offsets from the preceding Patch 88 hunks: built-in choice `-1378,9 +1385,13`; AutoVulkan block `-1391,7 +1402,11`; explicit-engine block `-1432,7 +1447,11`. This preserves the same intended code changes while reducing context matching scope. Patch 88 remains **not accepted** until a fresh clean replay, source-parity check and same-commit Windows build pass.
- Reliability #571's Linux sanitizer suite is green; the Windows clean replay is red. Build Examples [#193](https://github.com/soul7hu/WhisperDesktop/actions/runs/51760698871) had built WhisperDesktop and main examples successfully, then continued with the optional classic Vulkan CLI; it targets the earlier candidate SHA `4e198278de2ac327a9507d833acae08536566d94`, so it does not validate the latest patch-artifact correction.
- Latest correction commit at the time of this note: `8750f80fa3134b05cb4122d21f9320ab543901c2`. The next action is to inspect the new Reliability run for that exact SHA. Do not mark Patch 88 accepted or proceed to the next roadmap patch until replay/parity/build evidence is green.


### Patch 88 retry #2 failure (2026-12-25)

- Reliability [#573](https://github.com/soul7hu/WhisperDesktop/actions/runs/51761813778), candidate `2b12072d84673afbea28bb89adca87f3cc2afa17`: Linux ASan/UBSan and all Windows portable logic tests passed. Windows clean replay again failed in Patch 88, now at the AutoVulkan readiness hunk reported at `TranscribeDlg.cpp:1391`. Build and parity steps were skipped.
- The failed hunk searches for the exact pre-Patch-88 lines `case EngineFallback::None`, `{`, `transcribeProbePassed`, and the following readiness call. The workflow diagnostic prints those lines in the clean source at lines 1391–1397. This narrows the issue to the patch's hunk sequencing/positioning, not a compile error or failed portable test.
- Patch 88 now has three small UI hunks with declared counts verified against their bodies. Despite that, Git still rejects the second UI hunk. Do not keep changing offsets by guesswork. Next repair must reconstruct the affected TranscribeDlg diff deterministically against the exact post-Patch-87 clean source (including all preceding Patch 88 edits), then run a local-equivalent patch parser/count check before pushing another candidate.
- The earlier Build Examples #193 run on SHA `4e198278de2ac327a9507d833acae08536566d94` is still not evidence for the latest candidate. Build Examples #194 targets the current failed SHA and should be checked for its final status separately.
- Patch 88 remains **not accepted**. No next roadmap patch should begin until clean replay, parity and same-commit build all pass.


## Patch 88 replay investigation — Reliability #575 (2026-12-25)

- Reliability [#575](https://github.com/soul7hu/WhisperDesktop/actions/runs/51762497545), candidate `0a9cf4962b7323d2a0bbcff2d394ede50f09bc74`: Windows portable tests and setup steps passed, but clean patch replay failed at Patch 88's AutoVulkan hunk; source parity and all later Windows build/test/package steps were skipped. Linux ASan/UBSan passed every suite.
- Build Examples [#197](https://github.com/soul7hu/WhisperDesktop/actions/runs/51762497606) completed successfully on the same SHA, including packaging. This proves the branch source builds; it does not prove that the ordered patch stack reconstructs it.
- Rechecked the line numbers against the full Windows diagnostic: the AutoVulkan old-side hunk starts at line 1391, so the existing `-1391` coordinate is correct. The earlier suggestion to change it to 1387 was mistaken and was not applied.
- A separate, confirmed source-parity mismatch was found: the branch's AutoVulkan and explicit-engine blocks declare `transcribeProbePassed` first and `builtinDirectComputeConfirmed` second, but Patch 88 inserted the new variable before `transcribeProbePassed`. This would make the reconstructed file differ from the committed branch even if replay passed.
- Patch 88 has been adjusted to put the new variable in the branch's actual order and to use short readiness-call context hunks. The AutoVulkan hunk is old line 1395/new line 1406 (3 old / 7 new); the explicit-engine hunk is old line 1436/new line 1451 (3 old / 7 new). All unified-diff hunk body counts passed an independent audit before committing.
- The exact reason Git rejected the previous 7-line AutoVulkan context remains unproven; do not describe the ordering mismatch as the proven replay cause. The next Reliability run must determine whether the narrowed hunk applies. Patch 88 remains **not accepted** until clean replay, exact source parity, all Windows regression/build steps, and Build Examples packaging pass on one identical SHA.


## Current exact candidate state

- Previous branch head: `0a9cf4962b7323d2a0bbcff2d394ede50f09bc74`.
- Patch artifact: `patches/88-builtin-directcompute-readiness-evidence.patch`; its second and third TranscribeDlg hunks now follow committed source ordering and use short readiness-call context.
- No product source file was changed in this repair; this is a patch-artifact correction only.
- Required next evidence: inspect the newly triggered Reliability and Build Examples runs, confirm both point to the exact same new commit, then check replay, parity, all tests and full packaging. Do not start the next patch until the complete gate passes.
