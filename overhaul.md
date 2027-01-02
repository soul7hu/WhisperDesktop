## Verified baseline and approved forward architecture — 2027-01-01

- **Branch baseline verified:** `arena/fd66756b-whisperdesktop` at `06ff3507c23792e77fb6f19b67342b3ee20a93e8` before this documentation update.
- **Exact-HEAD CI:** Reliability #1130, run `53134044899`, completed successfully on that exact SHA. Windows x64 job `164536777211` and portable ASan/UBSan job `164536777458` both completed successfully. The Windows job verified exact-SHA checkout and cumulative patch replay, ran portable/ATL/DTW/editor checks, built WhisperDesktop and main examples, built the optional whisper.cpp Vulkan tool and isolated transcribe.cpp Vulkan CLI, and uploaded CI test binaries/source. Sanitizer job compiled and ran the management-layer, Stage 3, cross-engine, engine-manifest, ggml dequant and portable suites. This does not constitute interactive Windows UI, high-DPI, CUDA engine, or RTX inference acceptance.
- **User-approved implementation direction (not yet implemented):**
  1. One accelerator preference in the main workspace: **Auto / CUDA / Vulkan**. Engine/model format determines eligible engine families; do not retain separate duplicated per-engine accelerator dropdowns.
  2. Auto has no five-minute audio-duration threshold. It evaluates compatible, actually available candidates using cached observed performance/reliability and lightweight current readiness evidence. It must not infer that a CUDA runtime folder means a CUDA engine binary exists.
  3. Auto ranks only eligible candidates; no hard-coded CUDA-over-Vulkan bias. Track per engine/model/quantization/GPU/driver/binary identity, including successful completion, failure class, initialization/model-load time, transcription time/RTF, and memory data when reliably measurable. Use rolling evidence/confidence; one anomalous run must not permanently poison a candidate. Update learning after normal jobs, not with a blocking benchmark before short jobs.
  4. CUDA candidates are eligible only when their external engine executable, manifest, model compatibility, and CUDA dependency closure are all verified. Vulkan uses the bundled engine identity/readiness checks. Built-in Whisper DirectCompute is the final fallback only by switching to the Built-in Whisper engine and only when that model is compatible. Do not silently switch to DirectCompute inside whisper.cpp/transcribe.cpp; do not fall back on user cancellation, output/commit failures, corrupted input, or arbitrary transcription failures. Preserve manual CUDA/Vulkan intent and explain unavailable/manual-selection errors rather than silently changing modes.
  5. Add a WTL-free startup-preparation coordinator and bounded worker scheduling for independent CPU/I/O/model metadata/VAD/runtime discovery tasks. Show the main window promptly and publish readiness progressively. Keep GPU model/context initialization serialized by default on the 4-GB RTX class to avoid competing allocations; do not warm unused engines. Reserve CPU capacity for the UI, lower background preparation priority during active inference, and avoid unbounded workers or forced GPU power settings.
  6. Keep the existing modular engine execution/dispatch layer. Add portable tests for eligibility, scoring, stale profile invalidation, no-duration-threshold behavior, cancellation/fallback boundaries, bounded scheduling, and startup task lifetime before wiring UI.
  7. Consolidate LoadModelDlg and TranscribeDlg into one main workspace after the current work-area clipping is fixed. Keep Model Manager secondary, preserve settings keys/model handles/loading cancellation/output safety, and validate 100/125/150% DPI plus small work areas.
- **Current source facts:** EngineBackend/EngineBinaryIdentity already distinguish Built-in DirectCompute, bundled Vulkan executables, and external CUDA executable identities. CUDA support is a capability, not proof of an installed executable/runtime. Existing EngineDispatcher fallback is narrower (Vulkan Unsupported only) and must be extended only with explicit safe initialization/unsupported classifications and model compatibility checks. Existing runtime probing still contains AutoVulkan-specific behavior and duration facts; it is not yet the new adaptive selector.
- **Implementation sequencing:** keep the completed reliability baseline intact; add portable policy and tests first, then asynchronous startup/preparation and adaptive learning, then UI consolidation and Windows validation. Do not merge/rebase or publish an intermediate user download. One final package only after the combined release acceptance.
- **Work environment note:** the local source-workspace tunnel was unavailable during this checkpoint, so no source files were edited here. The next code-edit session must reconnect to the approved live workspace, re-check branch HEAD and Patch 164 replay rules, and then implement against the exact current branch. This is a tooling blocker, not a code/test failure.

## Current verification and next UI milestone — 2027-01-01

- **Branch/code candidate:** `arena/fd66756b-whisperdesktop`; code/replay HEAD `332b884c2bd410d7cb5a9e5f485299e0e97083e5` (source whitespace fix `a195eb3d490ef06935d28f80d4c04d6c2d794e69`, Patch 164 replay whitespace fix `332b884c2bd410d7cb5a9e5f485299e0e97083e5`).
- Reliability #1125 (`53133086518`) failed at the clean replay whitespace check: `Examples/main/params.cpp:13` had a trailing tab after `#endif`; the generated Patch 164 also carried the added tab. Fixed both the source line and the corresponding added patch line. Do not weaken the whitespace/integrity check. Exact latest-HEAD reruns: Reliability #1127 (`53133913108`) and Build Examples #771 (`53133913094`) are in progress; inspect job-level results before marking green. #1126/#770 on the source-only commit are superseded by the exact-HEAD runs. No Windows UI acceptance or local Windows build has been performed.
- **User-requested next milestone (not yet implemented):** replace the two-step `LoadModelDlg` → `TranscribeDlg` startup flow with one main workspace. Bring the current model-page controls into its model area: engine choice, model selection/path, Whisper implementation, model-specific Advanced settings, and model management access. Show selected-model settings beside the selection and retain all current transcription controls/settings. Keep Model Manager as a secondary management action, not a mandatory startup page. Preserve the internal modular engine architecture; simplify navigation, not backend separation. Avoid duplicated engine-choice state and preserve existing settings persistence, model-load validation, async loading/cancellation, GPU readiness and output behavior.
- **Immediate UI prerequisite:** the current `TranscribeDlg` template is 470×586 dialog units and has anchored resize logic, but its vertical shrink is clamped by the queue-list minimum. First ensure it fits within the monitor work area (taskbar excluded) at supported DPI/scaling, with a safe scroll/reflow strategy rather than allowing controls to overlap or disappear. Then implement the consolidated main workspace and verify at 100%, 125%, 150%, and smaller work-area sizes.

## CI follow-up — patch replay manifest correction (2027-01-01)

- Reliability #1122 (`53132465727`) failed at the clean-build patch reproduction check, not compilation. Exact log: `Examples/main/params.cpp` was changed in the branch but absent from `patches/expected-files.txt`; its contents were also absent from `patches/164-audit-fixes.patch`. Portable ASan/UBSan job passed.
- Corrected replay source: appended a full-file replacement diff for `Examples/main/params.cpp` to `patches/164-audit-fixes.patch`; added the path to `patches/expected-files.txt`. Commits: `b83b3b6ec3f440c248138474053608e05976a1a2` and `88e62e9fc0837bff3cf8af10163ea6721652ce93`. Removed placeholder index metadata in `45b389130668ee3c5fa5b3f2d4bfa0da3dc30ca3`.
- Current source/replay HEAD: `45b389130668ee3c5fa5b3f2d4bfa0da3dc30ca3`.
- Verification reruns: Reliability #1124 (`53133057394`) and Build Examples #768 (`53133056961`) are in progress. Reliability #1123 (`53133053573`) is also in progress on preceding patch commit `b83b3b6e`. Do not call patch replay fixed until the exact latest HEAD run #1124 passes its reproduction step.
- Root cause was a replay-maintenance omission in the audit fix commit sequence, not a C++ compiler issue. Do not weaken the integrity check.

## Latest addendum — 2027-01-01 (audit stability fixes + picker foreground regression)

- **Authoritative branch/HEAD:** `arena/fd66756b-whisperdesktop` at `1bd9ebd5d10570846aab6f2d03e61f2b9cec94a4`. No merge/rebase; cumulative ancestry and Patch 164 replay remain intact.
- **Confirmed user-reported issue:** the desktop app sometimes loses foreground/z-order after a shell file picker closes and must be restored from the taskbar. This promotes the earlier F7 concern from unverified to a user-reported reproduction. Commit `d5e4a699694f33f5a1836dbcbf368ae7aa61629f` keeps the worker-owned STA dialog window in the application's owned-window z-order group and restores the application foreground only if it owned the foreground before the user-initiated picker. This avoids stealing focus from another app.
- **Applied audit fixes (source commits):**
  - `d5e4a699694f33f5a1836dbcbf368ae7aa61629f`: picker z-order/foreground restoration; common-dialog extended-error reporting; `OFN_NOCHANGEDIR` for open/save pickers.
  - `39d2820c4e3b2d54ca736460f3c7673be7536e2b` and `0ef76fa040c616543dbb03bbbcc53a27552d60af`: guard Capture navigation and execution when no built-in model is loaded.
  - `04cc0b6f2d2d1587bf7302f723ef56e997276e38`: preserve an unavailable saved GPU adapter rather than silently clearing it.
  - `4713ef5a49dfb1e8c7f22eecfdf5b59cef18575b`: check command-line option values before reading and catch malformed numeric values in `Examples/main/params.cpp`.
  - `a72e1e95c170ffff0b4eb58f3b5dd856c36fe290`: invalidate the readiness-plan cache when a CUDA probe result is stale, so the current selection is probed again.
  - `2b2b5bc06a78f3c912264b0c236c16c0a2703728`: skip inaccessible unrelated CUDA runtime subfolders while preserving a warning; required dependency closure validation still fails if a needed DLL is unavailable.
  - `1bd9ebd5d10570846aab6f2d03e61f2b9cec94a4`: trim and unquote initial file-picker paths.
- **Validation:** source commits automatically triggered Reliability run `53132465727` (#1122) and Build Examples run `53132465647` (#766) on exact latest code HEAD; both were queued at this documentation checkpoint. Earlier runs #1114 / #758 passed on older candidate `7ed89ef` and do not validate these new changes. No local Windows build or interactive UI test was run in this session. No CUDA engine build or real GPU inference was run.
- **Deferred deliberately:** worker cancellation / UI-thread join redesign for F4, moving managed-model hashing off the UI thread for F5, and model-load cancellation for F10 need a complete cancellation/lifetime/handle design and targeted Windows tests. F8 driver DLL unload suspicion remains unproven. F9 high-DPI clipping needs interactive Windows screenshots/tests. F1 CrispASR model/backend UI is not treated as a first-class engine change because CrispASR remains outside the three-engine product scope and its backend inventory/contract must be established before changing its model picker.
- **Next:** inspect all jobs/logs for runs #1122 and #766; fix any compile/test/patch-replay failures. Then have the user test repeated open/save/folder picker operations and confirm the main app stays in front. Keep the no-merge hold until CI and Windows/CUDA acceptance are complete.

## Latest addendum — 2027-01-01 (external audit triage + CUDA staging/STA hardening)

- **Authoritative code candidate:** `arena/fd66756b-whisperdesktop` at `7ed89ef9834a0453a84fc0f63c4bef1f64409e61`; target remains `test/reliability-patches`, merge base `5e3848383ba8358d6092174b79eea3f025a05b15` (90 commits ahead, 0 behind at this checkpoint). No merge or rebase performed.
- **Two supplied audits — disposition:** neither report is a trustworthy code-level diagnosis as written. Both describe WPF/C# classes, `.Wait()/.Result`, `SenseVoiceEngine`, ONNX CUDA providers, and P/Invoke paths that are not the current native WTL/C++ implementation. Do not port their sample code. The current model picker already uses a worker for model loading, selection mapping has portable tests, the model screen validates engine/model-format compatibility, and the branch has existing cancellation, drag/drop, wide-path and output-transaction mechanisms. DPI/layout improvements are already in the branch. Claims of a confirmed model-reload leak, GGUF OOM, FLAC failure, scheduler race, or missing cancellation remain unproven and were not changed.
- **Actual picker/CUDA path:** commit `99c64a1f1a998ec7069b3e8ce09b9615d2b23fe3` fixed the real shared failure path: shell dialogs ran on a dedicated STA worker but used a window owned by the MTA UI thread while that UI thread blocked in `join()`. The fix gives the dialog a worker-owned hidden window and pumps UI messages while the dialog runs. The same commit wraps `nvcuda.dll` loading and NVIDIA Driver API calls in SEH guards. This is the verified source-level correction; the supplied audits' ONNX provider diagnosis is not applicable.
- **New stability changes:** `179cf25b0c17b62b7680ddefc1ee446894a3d408` handles concurrent creation of `%TEMP%\\.whisperdesktop-runtime-stage` by accepting `ERROR_ALREADY_EXISTS` only after revalidating the path as a normal non-reparse directory, and stops per-job cleanup from deleting the shared root (which raced other jobs creating child directories). `4523f33953f97db7f4a2eca6b614704cf377ba63` makes STA picker setup fail closed: event/thread/COM initialization failure no longer runs shell UI on the MTA caller. `ccdcad31305a83dd94d719644fb13911d8ca4de1` and `784d71e4597b03d69389e8c652241420523ed533` add an eight-worker, repeated overlapping stage/cleanup regression. `7ed89ef9834a0453a84fc0f63c4bef1f64409e61` adds `Tools/AtlModuleTests/AtlModuleTests.cpp` to Patch 164's replay manifest so the regression is covered by the cumulative patch verifier.
- **Validation state at this checkpoint:** Reliability run `53129457629` (#1114) and Build Examples run `53129457628` (#758) are running on the exact code candidate `7ed89ef`; do not mark them passed until every job is complete. The CUDA engine build/GPU inference workflow has not been run for this arena branch. Actual RTX 3050 Ti CUDA inference and interactive Windows picker acceptance remain pending.
- **Merge status:** keep the existing no-merge hold until exact-SHA CI is green and the user completes the Windows UI + CUDA runtime acceptance. Preserve cumulative ancestry and the patch replay system.

## Latest addendum — 2026-12-31 (second external audit: editor/queue/GGUF/resize fixes)

- **What landed (`fa733a6` + `90df934`; no new replay block — all files first-touched by the Patch 163/164 manifests, except `ggufFile.cpp`/`modelFactory.cpp` which were byte-identical to the v1.0.0 tag until this round and are therefore **folded into the Patch 164 manifest**; `expected-files.txt` 238 → **240**, Patch 164 manifest 9 → **11** paths): the second audit's confirmed findings. Editor: translateNow/AI-paste/glossary/terminology/replace-all/timing previews resolve cues by stable id with `from` guards (H1, M5); Ctrl+Z is native outside cue fields (H2); dedicated `gtRunning` flag (M3); strict numbered-reply parsing — decimals aren't delimiters, fences stripped, in-order enforced, trailing chatter flagged (M4); SRT regeneration keeps cue settings (M6); mixed short/long timestamps parse (M7); in-cue blank lines are never written back (M8, superseding F05's expectation); toolbox drawer fits its grid (H6); conjunctions get spaces and Arabic-only text keeps ة/ى (L1); emoticon spacing protected (L2); glossary flushes on QUERY_CLOSE (L3); footer labels match buttons, timing-warning legend, explicit unsaved marker, wrapped-row estimate. Host: NavigationStarting + accelerator guards stop F5/Ctrl+R/drop from discarding edits (H3), main window disabled during the modal editor (H4). Native: GGUF alignment range-checked before narrowing, count caps 2^20/2^24, negative dims rejected, `loadModel` turns hostile-file exceptions into HRESULTs (M1/M2/L4-parser). Queue: `retry()` re-checks output collisions (M9). Transcribe: queue group box tracks its list, shrink pairings/clamps prevent control collisions (H5), dialog mnemonics (L6). CI: release attach split into the only `contents: write` job, softprops SHA-pinned (L5). Not done, by decision: full GGUF expected-shape table (L4 remainder — risky without Windows GGUF testing), mnemonics on non-Transcribe dialogs, and the process suggestions (retire patch-replay system, auto-CI, split `TranscribeDlg.cpp`) — reported to the user, not executed.
- **Evidence:** harness 160/160; portable tests green locally (g++); `fa733a6` failed first attempt (WebView2 compile error + missing manifest folds — diagnosed via check-run annotations since log downloads EOF from the sandbox), fixed in `90df934`: Reliability `53033655729` ✅, Build `53033659327` ✅. **No-merge hold remains; H3 (editor reload/drop) and H5 (resize) need the user's Windows visual pass.**

## Latest addendum — 2026-12-31 (external audit validated; capture disconnect naming)

- **What landed:** validation of a 12-item external audit against this branch. 11 items are invalid as stated or not applicable (the audit describes a C#/WPF codebase with files/APIs that do not exist here; the corresponding mechanisms in this WTL/C++ app are already correct — uint64 GGUF strings with caps, n_vocab-driven special tokens, per-tensor GPU buffers, bias-corrected Q4/Q5 dequant in HLSL, model-derived mel count, forced-float MF decoding, LPWStr-only interop in WhisperNet, threaded model loading with progress, comma/period delimiters with UTF-8 BOM). Item 12 (mic disconnect) was partially real: failures already propagated cleanly with state reset, but the message was generic — `CaptureDlg` now reports AUDCLNT_E_DEVICE_INVALIDATED as "Audio device disconnected" (`0de2b5f`). Full per-item evidence in `TESTING-STATUS.md`. **No-merge hold remains.**

## Latest addendum — 2026-12-31 (CLI CrispASR enablement, presence-gated)

- **What landed:** the headless CLI accepts `--engine crispasr`, gated on `crispasr.exe` sitting next to the app exactly like the GUI selectors. The old blanket CLI rejection (early-build scaffolding from before the Engine Manager existed) is replaced by: parse to a new `Engine::CrispAsr`; builder fail-closed `CrispAsrUnavailable` when absent (saved CrispASR choices fall back to the remembered Whisper engine instead, mirroring the GUI); translate and Whisper VAD forced off for CrispASR jobs; no Whisper model required or loaded; execution via a new headless legacy adapter mirroring the GUI's `transcribeCrispAsr` (same stored settings, short paths, shared process lifecycle). `--model` overrides the CrispASR model. CrispASR is still not bundled in any package — presence is user-supplied, as in the GUI.
- **Evidence:** portable tests pass locally under g++ (new parse/builder cases); exact-SHA CI on `606ed26`: Reliability `53025380187` **success**, Build `53025383352` **success**, first attempt. **No-merge hold remains** (Windows acceptance of the CLI CrispASR path still pending, alongside the accumulated GUI batch).

## Latest addendum — 2026-12-31 (Go-to-line, per-row queue buttons, CrispASR presence-gating, DPI fit/resize)

- **What landed (no new replay block; files first-touched by Patches 163/164-era commits; `expected-files.txt` still 238):** (1) **Go-to-line** in the editor — preview rows and findings rows jump to their cue on click or Enter/Space, landing cue flashes (reduced-motion safe), index-less changes resolve by `from` text. (2) **Per-row queue buttons** — owner-drawn queue rows with state-appropriate Cancel / Retry / Remove (new `JobQueue::retry/remove`, row hit-testing in the drag-drop subclass, handler re-verifies geometry). (3) **CrispASR presence-gating** — Whisper stays the only bundled/default engine; a "CrispASR (external executable)" selector item appears on the Transcribe and Load-model screens only when `crispasr.exe` is found next to the app, saved CrispASR choices fall back to Whisper when it is absent, the three "disabled until Engine Manager" gates became presence re-checks (queued jobs fail closed), the direct path finally wires `useCrispAsr` from the selection, and the Load-model screen skips Whisper model loading for CrispASR. (4) **DPI awareness** — shared fit-to-monitor-work-area for every dialog plus `WM_DPICHANGED` following (suggested rect + refit) installed centrally from `ApplyWindows11Chrome`; the Transcribe dialog is now resizable with an anchored layout (queue list grows, bottom buttons anchor, minimum size floored); screen-centered `CenterWindow()` dropped where work-area centering subsumes it. Deferred as before: F13 modeless/worker editor, F12 remainder (main-dialog tabs), `TranscribeDlg.cpp` split.
- **Evidence:** harness 127/127; exact-SHA CI on `a9f3b8a`: Reliability `53005215852` **success**, Build `53005219455` **success**. Intermediate failures taught traps now in `PROJECT-HANDOFF.md`: undeclared Win10 APIs at this header version (dynamic resolution), CI surface assertions encoding the old CrispASR ban (updated in the same push as the feature), `MapWindowPoints` POINT* casting, and sandbox log/artifact downloads EOFing (jobs-API + local generator reproduction instead). **No-merge hold extended to this batch** (user testing 163+164+165 + UI/UX round + this batch on Windows 11 at 150% scaling).

## Latest addendum — 2026-12-31 (UI/UX Suggestions round: cue cards, cue audio, copy-update, side panel)

- **What landed (no new replay block; five files first-touched by Patches 163/164 — cumulative generator carries final content; `expected-files.txt` still 238):** cue cards now show timing range, duration and CPS with amber warn state, and `analyzeTimings` adds fixable `fast` findings (>25 cps) plus informational `long` findings; in-editor **cue audio playback** (host QIs `ICoreWebView2_3`, maps the media folder to `https://whispermedia.local`, posts `AUDIO`; page ▶ per cue + audio bar, auto-stop at cue end; absent media → no buttons); **copy-update** saves (Ctrl+S after the first copy save rewrites the same file atomically instead of numbering a new copy each time; host accepts only an existing path inside the refined-copy folder); plainer **Save a copy** / **Overwrite original** labels (danger styling); Reset moved from header to Toolbox Quick-fix (unchanged confirm + undoable); Toolbox as a right-hand side panel with content shift; cue buttons faint until hover/focus; queue rows show running % and stored failure status. Deferred (need Windows iteration or larger refactors): main-dialog tabs/resize (F12 remainder), F13 modeless/worker editor, `TranscribeDlg.cpp` split, editor-script modules, per-row queue buttons, CrispASR dead-code removal. Retiring the patch replay remains rejected — it is the branch's reproducibility mechanism.
- **Evidence:** harness 119/119 (+10 UX cases); `node --check`; CI bidi tests verbatim; replay sim 4/4. Exact-SHA CI on `68c3df8`: Reliability `52949498592` **success**, Build `52949501689` **success**. Four failed attempts taught two traps (now in `PROJECT-HANDOFF.md`): the virtual-host method lives on `ICoreWebView2_3`, and scripted edits need a diff + balance check before committing. **No-merge hold extended to this round** (user testing 163+164+165; Windows visual/playback check of this round still pending).

## Latest addendum — 2026-12-31 (Audit round 2: discard/undo/save safety + choices)

- **What landed (audit round 2; replay folded into Patch 164's manifest — see below):** with the full audit re-sent, the findings Patch 164 missed or mis-mapped are now closed: Cancel/Close/X confirm before discarding unsaved edits (dirty flag vs last save, host page-query on WM_CLOSE) (F08); Reset confirms and stays undoable (F09); pasted AI replies resolve by cue ID and are rejected if targets changed (F10); Ctrl+Z works inside cues, header Undo/Redo added, focus preserved across undo (F18); typing joins the undo history and stale previews skip moved text instead of overwriting typing (F19); structural saves tolerate pre-existing zero-length/out-of-order cues while rejecting new violations by name (F20); light-mode title readable (F22); Translate-now consent + “(online)” label + line-by-line (F23); capture overwrite choice Replace/Numbered/Cancel (F25); Stop asks file-vs-queue (F26); glossary flush-on-close + atomic write (F31); editor clamped to work area (F12 partial). Still Windows-bound: F13 freeze refactor, main-dialog resize.
- **Replay lesson (important):** the cumulative generator brings each file to final content at its first touching patch, so a follow-up patch listing only already-final files generates an empty patch and fails. Round 2 therefore has no own replay block — `TechnicalRefinement.h` joined `patches/164-audit-fixes.patch` (9 paths; `expected-files.txt` still 238). Diagnosis used `##[error]` stage markers read back through the annotations API (job logs are unreachable from the sandbox).
- **Evidence:** harness 109/109; CI on `40a89ee`: Reliability `52942999080` **success**, Build `52943002325` **success** (after compile-fix `bb0f6c1` and the replay fold). **No-merge hold extended to audit round 2.**

## Latest addendum — 2026-12-31 (31-point audit validated + fixed, Patch 164)

- **What landed (Patch 164, `patches/164-audit-fixes.patch`, replay block after Patch 163; `expected-files.txt` unchanged at 238):** every finding of the user's 31-point audit was validated against the code (Node reproductions for editor logic, direct reads for native/CI) and the confirmed ones fixed. Editor: `escapeRegExp` fixed (F01, Critical); repeat squeeze no longer touches digits/Roman numerals/URLs (F02); auto-split partition fixed (F03); one-digit-hour timestamps parse (F04); blank-line paragraphs survive parse/save (F05); structural VTT saves preserve header/meta, cue ids, settings and NOTE/STYLE/REGION blocks (F06); timestamped TXT prefixes become real cue timings and regenerate per split (F07); previews show full wrapped result text (F09); match count debounced (F13 partial); Persian normalizer word-boundary half-spaces + no silent letter deletion (F15); punctuation cleanup stops gluing `.env`/`.NET` (F16); decimals are not split points (F17); cue timing as tooltip, cards stay label-free (F21); AI numbered results stop at a blank line once complete (F24); glossary is one-pass with digit-aware boundaries (F27). Native: editor minimum size (F12); queued failures no longer stall the queue behind a modal (F14); capture output created only after the context exists (F25); per-job engine settings restored when the queue drains (F26); vocabulary/MEL header size caps (F28); System32-only DLL loads (F30). CI: Silero VAD now downloads from upstream with pin verification instead of an artifact pin expiring 2027-01-28 (F11, live-verified); workflow permissions reduced to `contents: read` with job-scoped write for release attach (F29); the 93-check editor harness is committed and runs in CI (F31). Refuted: F20/F22/F23 (existing guards already correct). Open: F08/F10 wording (re-send requested), F13 modeless refactor (needs Windows session). **No-merge hold extended to Patch 164.**
- **Evidence:** replay simulation 8/8 SHA match; `node --check`; workflow bidi tests verbatim; harness 93/93. Exact-SHA CI on `7bebdf7`: Reliability `52878688319` **success**; Build Examples `52878691258` **success** (incl. live upstream download). Details: `TESTING-STATUS.md` and `PROJECT-HANDOFF.md` (2026-12-31 Patch 164 sections).

## Latest addendum — 2026-12-30 (Editor preview flow + transcription→post-edit, Patch 163)

- **What landed (Patch 163, `patches/163-editor-preview-flow.patch`, replay block after Patch 162; `expected-files.txt` unchanged at 238 — all seven paths were already listed):** the accepted UX batch on top of the Toolbox. (1) **Preview safety everywhere:** every bulk Toolbox operation (Persian normalizer, replace-all, glossary, punctuation clean, clean repeats, AI pasted result, Google Translate, timing fixes, auto-split, terminology) now opens a preview listing each affected segment with a checkbox — untick to leave that segment unchanged; Apply/Cancel/select-all/none; single-cue mini-buttons (+Empty/Merge/Split-at-caret) stay direct because they are already one explicit click on one visible cue. (2) **Terminology in the Toolbox:** the separate `RefinementReviewDlg` window is deleted; suggestions (current → replacement, occurrences, match type, audio-check status) travel into a Toolbox section, ticked by default, and Apply still goes through the per-segment preview (token-aware replacement). (3) **Silence-aware auto-split:** the host derives quiet-moment timestamps from the energy map (`AudioVerify::analyseEnergy`, percentiles recomputed, runs ≥150 ms below floor+0.18·range, ≥300 ms apart, reliable-range ≥15 dB required) off the already-decoded mono PCM (≤90 min) and sends them to the page (`SILENCE_POINTS`); the split picks the quiet point nearest the proportional cut inside a guarded middle window (≥1000 ms each side), else falls back to the proportional split. No `decodeAudioData` in the page (no file access from `NavigateToString`, codec gaps, RAM). (4) **Explicit saves, host-written:** "Save refined copy" (primary; never overwrites — numbered variants via `OutputPath.h` naming, audit-sidecar slot respected) and "Replace original" (secondary, confirm dialog) replace the single Save; the page sends `copy`/`replace` mode lines with `SAVE`/`SAVE_STRUCTURE`, the host validates timings as before, writes atomically (temp sibling + `MoveFileEx`), replies `STATUS` for the footer line, and the editor **stays open** after saving (Cancel becomes Close). `FLAGS` disables a button whose destination is empty. (5) **Back-to-back flow:** new "Open transcript editor when transcription finishes" checkbox on the Transcribe dialog (persisted via `autoOpenEditor`, default **on** via dwordLoad default 1) opens post-edit directly after a direct transcription publishes output — never for queue jobs, never when the dialog was asked to close-when-done. The after-transcription flow passes the just-used media as an audio *hint*: no prompts, no file picker; audio failures degrade to "Not checked" instead of aborting. (6) **Declutter + theme:** cue cards no longer show the timing text (badge number only; timings remain in previews/findings where they aid judgment), cue mini-buttons appear on hover/focus only, the page follows the system light/dark scheme (`prefers-color-scheme` overrides; `color-scheme: light dark`), and the last Calibri dialog templates (Capture, Advanced GPU) swept to Segoe UI Variable Text. The `IDD_REFINE_REVIEW` template and its Resource.h ids are removed; `IDR_TRANSCRIPT_EDITOR` unchanged. Naming unification (Refine/Glossary/Normalize) remains deferred by user decision.
- **Constraints kept:** `normalizePersianText` still single-line (workflow bidi extraction); RTL bidi marks on wrapped lines untouched; strict `sameSubtitleTiming` for plain saves, `validRegeneratedTiming` only for deliberate structure ops; preview applies are descending-index and wrapped in the existing undo snapshots.
- **Evidence:** local replay simulation of Patch 163 (generator + `git apply --ignore-whitespace` + SHA-256 compare, 7/7 match); `node --check` on the extracted script; both workflow bidi tests extracted verbatim and run; 77-case Node harness (67 carried over + 10 new silent-split cases: quiet-point cut, out-of-window fallback, short-span guard, untimed text). Exact-SHA CI on `a9ae762`: Reliability `52870490567` **success** (Patch 163 replay, exact reproduction, JS syntax + bidi gates); Build Examples `52870493919` **success**. First attempt `3bccb04` failed both workflows at compile (`CStringA` copy-initialization from `CW2A` — Build `52869820188`, Reliability `52869817252`); fixed in `a9ae762` with explicit `WideCharToMultiByte`/`MultiByteToWideChar` helpers. Details: `TESTING-STATUS.md` and `PROJECT-HANDOFF.md` (2026-12-30 Patch 163 sections).
- **Unchanged:** remaining work is local acceptance — Patch 163 visual check in WebView2 (preview panel, light theme, terminology section, both save paths, auto-open flow, silence-aware splits on a real recording), Win11 refresh eyeball, RTX 3050 Ti CUDA inference (both variants, fail-closed), Persian GGUF recording, interactive Windows acceptance. Rust and Tauri remain rejected; the app stays native WTL.

## Latest addendum — 2026-12-30 (Transcript editor Toolbox landed, Patch 162)

**Branch/source:** `arena/fd66756b-whisperdesktop` (from `5e38483` on `test/reliability-patches`). Validated source HEAD: `8dbcd6f`; this addendum is a documentation-only `[skip ci]` commit on top of it and is not itself CI evidence. This section supersedes the Win11 addendum below for *current* status; that section's `9c6fbd6` evidence is preserved unchanged.

- **What landed (Patch 162, `patches/162-transcript-editor-toolbox.patch`, replay block after Patch 161; `expected-files.txt` now 238 entries):** the polish layer of the user's merged smart-tools HTML ported into the native WebView2 transcript editor as a **Toolbox** panel — Quick fix (timing review/repair, auto-split of long cues into two sharing the time span), Offline polish (persistent token-aware glossary, punctuation cleanup), AI polish (merged-app prompt presets via clipboard round-trip, term-finder→glossary, direct Google Translate), Find repeats beside Find & replace, per-cue selection scoping, +Empty line/Merge/Split-at-caret, undo snapshots. Explicitly dropped from the merged app: import, Create-timing-from-media, Smart sync/video (Whisper timings stand). The Persian normalizer absorbed the merged app's RTL jobs (stuck suffixes `configش`→`config`, half-space fixes) and must remain single-line for the workflow bidi extraction tests. Host: glossary persistence bridge + `SAVE_STRUCTURE` validated by `validRegeneratedTiming`.
- **Evidence:** local node --check, verbatim workflow bidi tests, 67-case Node harness. Exact-SHA CI on `8dbcd6f`: Reliability `52860899845` success (Patch 162 replay, exact reproduction, JS+bidi gates); Build Examples `52860903573` success. First attempt `ad5aa8d` failed only at the bidi extraction (Reliability `52859137673`; Build `52859141261` success). Details: `TESTING-STATUS.md` and `PROJECT-HANDOFF.md` (2026-12-30 Toolbox sections).
- **Unchanged:** remaining work is local acceptance only — Toolbox visual check in WebView2 (clipboard/translate reachability), Win11 refresh eyeball, RTX 3050 Ti CUDA inference (both variants, fail-closed), Persian GGUF recording, interactive Windows acceptance. Rust and Tauri remain rejected; the app stays native WTL.

## Latest addendum — 2026-12-30 (Windows 11 Tier 1+2 native UI refresh landed)

**Branch/source:** `arena/fd66756b-whisperdesktop` (from `5e38483` on `test/reliability-patches`). Validated source HEAD: `9c6fbd6`; this addendum is a documentation-only `[skip ci]` commit on top of it and is not itself CI evidence. This section supersedes the NG addendum below for *current* status; that section's `551b845` evidence is preserved unchanged. The "Win11 Tier 1+2 parked" note in the NG addendum is superseded by this section (the user approved both tiers: "do both").

- **What landed (Patch 161, `patches/161-win11-window-chrome.patch`, replay block after Patch 160; `expected-files.txt` now 237 entries):** a modern native Windows 11 look with no framework/layout redesign (no Tier 3) and no custom-drawn fake theme. Tier 1: manifest `supportedOS` (Win8/8.1/10/11); header-only `Examples/WhisperDesktop/Win11Chrome.h` applies DWM rounded corners (attr 33) and Mica backdrop (attr 38) plus a system-following immersive dark title (attr 20, fallback 19), all feature-detected via dynamic loads (no new link dependencies); seven dialog templates use Segoe UI Variable Text. Tier 2: standard Common Controls are darkened via uxtheme `AllowDarkModeForWindow` (ordinal 135) only when the system is dark (`AppsUseLightTheme`); a grep audit found no owner-drawn controls in the wired dialogs. `ApplyWindows11Chrome(m_hWnd)` opens `OnInitDialog` in ten dialog classes.
- **CI fixes recorded for future editors:** the ordinal lookup must be `MAKEINTRESOURCEA(135)` — `GetProcAddress` takes `LPCSTR`, and `MAKEINTRESOURCEW` breaks MSVC (`a2cbd2c`, which also put manifest `<compatibility>` before `<asmv3:application>`). The verify step's source-extension list must include `.manifest`, or step 11 rejects the manifest entry as unexpected even though replay is exact (`9c6fbd6`).
- **Evidence:** faithful local replay 237/237. Exact-SHA CI on `9c6fbd6`: Reliability `52847921067` success (incl. Patch 161 replay + exact-reproduction step); Build Examples `52847926021` success. Intermediate failures preserved: `4e3bcfe` (Reliability `52844607378`, Build `52844611297`), `a2cbd2c` (Reliability `52845243955`; Build `52845247246` success). Details: `TESTING-STATUS.md` and `PROJECT-HANDOFF.md` (2026-12-30 Win11 sections).
- **Unchanged:** remaining work is local acceptance only — visual eyeball of the Win11 refresh on Windows 11, RTX 3050 Ti CUDA inference (both variants, fail-closed), Persian GGUF recording, interactive Windows acceptance. Rust and Tauri remain rejected; the app stays native WTL.

## Latest addendum — 2026-12-30 (WhisperDesktopNG adoption recorded; dequant tests)

**Branch/source:** `arena/fd66756b-whisperdesktop` (from `5e38483` on `test/reliability-patches`). Validated source HEAD: `551b845`; this addendum is a documentation-only `[skip ci]` commit on top of it and is not itself CI evidence. This section supersedes the reconciliation below for *current* status; that section's `2ca24b4` evidence is preserved unchanged.

- **Taken from the other repo (`LINSUISHENG034/WhisperDesktopNG`):** the CPU-reference dequant validation approach, re-implemented independently as exact known-answer vectors in `Tools/PortableTests/GgmlDequantTests.cpp` (`551b845`): all ten quant types to fp32, q4_0/q4_K exact fp16, the 4096-element chunk-boundary checksum, plain-float pass-throughs, metadata, and the GPU repack layout contract. Wired into the Windows portable gate, the Linux ASan/UBSan job, and the `build.yml` loop; manifest patch 160 (234 manifest files). Exact-SHA CI on `551b845`: Reliability `52839401812` success; Build Examples `52839406136` success. Details: `TESTING-STATUS.md` (2026-12-30 dequant section).
- **Evaluated and deliberately not taken from NG:** the GPU/WARP quantization test projects (Windows/MSVC-only, vendored-ggml + real-model dependent, tolerance-based — weaker than the exact vectors; shader dequant is mature upstream code and routing is policy-tested, to be retired by the on-device quantized-model run), the standalone `dequantizeQ4_0/Q5_1/Q8_0.hlsl` shaders (subset of our fused inline dequant + `addRowsQ*` for five types), the vendored whisper.cpp ggml tree (three-engine-family architecture), the `Spike/` prototype, NG docs and test audio. NG HEAD (`657cdba`, 2025-06-29) also lacks app sources (only the `.vcxproj` under `Examples/WhisperDesktop/`). No literal code merge was performed.
- **Unchanged:** patch-replay/92D/Model Manager closures below stand; remaining work is local acceptance only (RTX 3050 Ti CUDA inference, Persian GGUF recording, interactive Windows acceptance). Rust and Tauri remain rejected; the Win11 Tier 1+2 native refresh remains parked pending the user's word.

## Latest handoff reconciliation — 2026-12-30 (patch replay restored; 92D GitHub-side closure)

**Branch/source:** `arena/fd66756b-whisperdesktop` (from `5e38483` on `test/reliability-patches`). Validated source HEAD: `2ca24b4`; this reconciliation is a documentation-only `[skip ci]` commit on top of it and is not itself CI evidence. This section supersedes the Model Manager section below for *current* status; that section's evidence on source `983532d` is preserved unchanged.

**Milestone:** the Reliability exact patch-reproduction gate is green again, and the 92D integration matrix is closed on hosted CI (portable lifecycle harness + Windows ATL application-to-engine/output composition). What remains of the overhaul is local/physical acceptance only.

### Patch-replay restoration (three defects, in order)

- `7afede4` — step 11 used a three-dot diff across unrelated root histories (no merge base, git exit 128); now a two-dot tree comparison.
- `b24c178` — blob-based `missingFromPatches` failed on `WhisperNet/API/eLanguage.cs` (line-ending-only delta; a no-op under `--ignore-whitespace` apply); now informational only, with the normalized content comparison authoritative for all 232 manifest files.
- `97ea18a` — `d1d1164` deleted *both* copies of the Patch 159 replay block, so `IntegrationContractTests.{cpp,h}` never entered the replayed tree; one block restored with a guard comment. Exact-worktree exclusion replay proved this was the only delta and that patches `00-*` and `92b2b2a-*` are redundant.

### 92D closure evidence

- Portable five-engine lifecycle harness (`IntegrationContractTests`, patch 159): green in CI since `97ea18a`; `4a62323` added the previously defined-but-undriven `Unsupported` outcome — explicit choices fail closed for all five engines, and AutoVulkan Vulkan declines fall back to Built-in and publish through the shared commit boundary.
- Windows ATL composition (`2ca24b4`): new `testTranscriptionJobHostEngineComposition` in `Tools/AtlModuleTests/AtlModuleTests.cpp` drives `TranscriptionJobHost` (real `OutputTransaction` on disk) through production `TranscriptionJobExecutionServices` → `EngineJobExecutionHost` → `EngineJobHost` with an injected engine-service double — Built-in publish+audit, engine-failure preservation, cancellation-before-commit, explicit classic/GGUF Vulkan publish, preparation-failure isolation. The file's last replay touch is manifest patch 158, so no patch-file change was needed.
- Exact-SHA runs on `2ca24b4`: Build Examples `52829919586` success (ATL step included); Reliability `52829914566` success — ASan/UBSan job and all 33 Windows steps including patch replay, exact reproduction, ATL smoke test, app and isolated CLI builds.

### Closed versus still pending

| Gate | Status |
|---|---|
| Patch-set replay + exact reproduction (Reliability step 11) | Closed (`97ea18a`); re-validated on `2ca24b4`. |
| 92D portable integration matrix | Closed on hosted CI (`97ea18a` → `4a62323`). |
| 92D Windows ATL application-to-engine/output composition | Closed (`2ca24b4`). |
| Model Manager lifecycle (hosted) | Closed on `983532d` (section below); re-validated by every green gate since. |
| 92C headless core acceptance | Closed on the device 2026-12-28 (#608), except Persian GGUF (needs a Persian recording) and a real CUDA headless run. |
| Physical RTX 3050 Ti CUDA inference (GGML `.bin` + GGUF, no silent fallback) | **Pending — workstation.** |
| Interactive Windows acceptance (Model Manager flows, drag/drop order, portable startup, long-recording resume, Persian real audio) | **Pending — workstation.** |

**Next action:** no further GitHub-side implementation is outstanding from the original overhaul gates (92C/92D/Model Manager/packaging); remaining Stage-4 polish verification belongs to interactive acceptance. When the workstation is available: run both already-built external CUDA engine packages on the RTX 3050 Ti with local models, supply a Persian recording for the GGUF test, and perform interactive acceptance. Keep CUDA fail-closed; do not download assets to the user's PC without explicit approval. All four handoff docs are reconciled to this state (see also `AUDIT-FINDINGS.md` §11 and the 2026-12-30 sections of `PROJECT-HANDOFF.md` / `TESTING-STATUS.md`).

---

## Latest handoff reconciliation — 2026-12-30 (Model Manager hosted validation complete)

**Live upstream branch checked:** `test/reliability-patches` at `5e3848383ba8358d6092174b79eea3f025a05b15` (GitHub remote-tracking query).

**Working/testing branch:** `arena/fd66756b-whisperdesktop`, branched from that exact commit. The base is the current implementation and previous documentation HEAD; it is not an earlier audit-only revision.

**Milestone:** Model Manager implementation, UI integration, Windows ATL regression coverage and hosted validation are complete on source `983532d9a9038d14375aa85c586f26a91f149e7c`. Local RTX 3050 Ti CUDA inference acceptance remains pending and is separate from this milestone.

**Code change in this reconciliation:** none. Existing implementation is preserved; this update records the completed CI evidence and branch handoff. It must not imply that the documentation commit itself was rebuilt or tested.

### Confirmed hosted results

| Exact run / source | Individual jobs | Final result |
|---|---|---|
| Build Examples #696, run `52652305782`, source `983532d9a9038d14375aa85c586f26a91f149e7c` | `162940278952` | Completed successfully. Main app, portable tests, CUDA PE/manifest tests, patch-generator tests, ATL tests, both Vulkan engines, binary collection and release ZIP verification/upload all passed. 28 successful steps, zero failed steps. Release attachment was skipped because this was not a release event. |
| Reliability #1050, run `52652305772`, same source | `162940279248`, `162940279678` | Both completed successfully. ASan/UBSan job passed all 15 successful steps with zero failures. Windows job passed all 34 successful steps with zero failures, including exact-SHA checkout, patch guard, portable tests, patch reproduction/parity, benchmarks, DTW, ATL, shaders, main app, managed wrappers, both Vulkan CLI builds, source/binary uploads and final parity. |

For #696, ATL is job `162940278952` step 18; main app is step 14; classic Vulkan is step 19; transcribe.cpp GGUF Vulkan is step 20; ZIP verification is step 24. For #1050, ATL is Windows job `162940279678` step 15; main app is step 24; Vulkan builds are steps 27–28; uploads are steps 30–31. The complete final job-step API results were inspected for all four jobs, not inferred from run-level conclusions.

### Hosted artifact metadata (no downloads)

Artifact digests below are GitHub's reported artifact digests, not a locally recomputed digest of the compressed artifact contents. No artifact was retrieved to the user's PC or downloaded here.

- Build Examples #696: `WhisperDesktop-release-x64` ID `18199078887`, 39,870,778 bytes, digest `sha256:4f924b37066e2251474649b917ceff4b253283d9930af373362449aba4e74d4c`; `WhisperDesktop-x64` ID `18198714693`, 39,724,688 bytes, digest `sha256:180d9079277ce00798bebc00a0a0aa8f2a9709ffeffe75d535701a855e43aa58`; `main-x64` ID `18198934224`, 502,158 bytes, digest `sha256:3b5529ee81078ab9fc1e72f801d5657355247e68e8cb16e16eafcbc2436a4db3`.
- Reliability #1050: `WhisperDesktop-test-x64` ID `18199768485`, 39,724,667 bytes, digest `sha256:387407aa5c74ebd0aae6b2b55ad4339101a3b8c7dc058d3a5d71f24c15b06c59`; `WhisperDesktop-test-source` ID `18198964835`, 15,172,308 bytes, digest `sha256:222b652595cdf12b22912302fe52e34d94610261512db01449de352c237e6762`; `patch88-preparation-evidence-1050` ID `18198554279`, 1,500,215 bytes, digest `sha256:837a2040aa33b3339964458eb5625cd5e23db41620a1091a677d72afdcd52f3b`.
- Reliability #1049 run `52651716696`, source `436690b4e7347d0c5577facf187c237032cc28e9`, also completed successfully: ASan/UBSan job `162938328778` and Windows job `162938329599` each had zero failed steps. Its `WhisperDesktop-test-x64` ID is `18199847738`, 39,724,606 bytes, digest `sha256:178e9c08fda4853ec67cc576f26a4f1d88f9759e90b77ede849578293038b588`; `WhisperDesktop-test-source` ID `18200207076`, 15,172,032 bytes, digest `sha256:6a771e999ed3ddad274b6368ac59479d5eb94b66d26e5a9b88a0ad43095b63f3`; `patch88-preparation-evidence-1049` ID `18199274240`, 1,500,158 bytes, digest `sha256:d4070b4d5dc226118254ad8a425f739a7f4d2115f56c2a33a94acdadd9462243`. This earlier source remains a separate evidence baseline.

### Reconciliation progress and limits

- Read the roadmap and current implementation/tests; checked the live upstream and working branch, their ancestry, and the latest Windows/ASan results.
- Verified the completed final job steps and artifact metadata above. Log-content endpoints returned an `EOF` error during this continuation. Therefore successful test/build steps are confirmed by the GitHub job API, but fresh log-text extraction was not possible. No new assertion count is claimed. Earlier ATL log diagnostics and root causes remain recorded below.
- No new CI failure was found in the latest source's Build Examples #696 or Reliability #1050. No new source fix, build or test rerun was required for this documentation-only reconciliation.
- Previous failures and their corrections (rename-buffer sizing/root-directory use/NUL termination, and the double-escaped GGML cancellation fixture) remain preserved in the historical sections below.

### Preserved implementation and next steps

Version-aware inventory, staged local-file updates, immutable revisions and rollback, verified-load handles, digest/reparse/active-model removal protection, import-copy and duplicate handling, manual Browse, engine compatibility and successful-load-only settings persistence are retained from the inherited implementation. No engine policy, model catalogue semantics, CUDA workflow or artifact was changed.

Commit `d820d10ed3fa19764cac69d2ed7e4c075167151e` recorded the hosted-evidence reconciliation and was followed by pushed documentation commit `d54c9284073bf8962d8979aa7d286c396fb74ecd`. Both are documentation-only `[skip ci]` on the fixed session branch. Do not push to `test/reliability-patches` directly and do not force-push. Do not repeat CI solely for this docs update. The checkout does not contain older upstream commit objects, so ancestry of implementation SHA `983532d` was not independently re-proven; the inherited base and all implementation files were checked at their current contents instead. Any subsequent source change must run Build Examples and Reliability on its exact new revision and refresh this handoff after each completed step. Keep local RTX 3050 Ti CUDA inference with real user models as the separate pending acceptance gate; no downloads are authorized by this handoff.

---

## 92D integration checkpoint — 2026-12-30

**Current branch/source:** `arena/fd66756b-whisperdesktop`; the five-engine integration lifecycle harness is implemented in `Tools/PortableTests/IntegrationContractTests.{h,cpp}` and exercises the real `EngineJobHost`, planner, coordinator and `TranscriptionJobRunner` with injected engine outcomes. It covers all five engine variants, output publication/audit, release ordering, cancellation, malformed/empty output, nonzero exits, publication collision and commit/cancel races. It does not execute inference, Windows filesystem operations or a GPU.

**Implemented boundary:** callback observations are copied before the borrowed execution context is released. `TranscribeCppCuda` dispatch is covered by the existing `runGgufCuda` service method. Terminal state is taken from the coordinator snapshot, with runner status used only when the coordinator no longer retains the completed job record.

**Validation status:** local optimized and ASan/UBSan builds passed for the harness at source `f0599d7e90080f62a16b2bff96e2c92353646c41`. Hosted runs on that SHA did not validate the harness: Build Examples `52684463796` failed its portable regression gate, Reliability `52684467477` failed patch-set reproduction, while the separate Reliability sanitizer job passed. Those failures are not evidence of a green integrated acceptance gate.

**Remaining work:** retain or adjust the harness in workflow gates, resolve the hosted portable/patch-manifest issues, rerun exact-revision Build Examples and Reliability, and add or connect Windows ATL application-to-engine/output coverage where appropriate. Physical RTX 3050 Ti inference, real model/audio acceptance and interactive Windows acceptance remain pending. No model weights or CUDA artifacts were downloaded.

**Historical validation:** Build Examples `52652305782` and Reliability `52652305772` passed on earlier source `983532d9a9038d14375aa85c586f26a91f149e7c`; that evidence does not validate this new harness.

**Closure addendum — later on 2026-12-30:** the hosted failures cited above are resolved on this branch. Patch-replay defects were fixed (`7afede4`, `b24c178`, `97ea18a`; see the top reconciliation), the harness is retained in the workflow gates and green on exact source `2ca24b4` (Build Examples `52829919586`; Reliability `52829914566`, both jobs). `4a62323` completed the harness outcomes (`Unsupported` fail-closed for explicit choices; AutoVulkan→Built-in fallback publication). Windows ATL application-to-engine/output composition coverage was added in `2ca24b4` (`testTranscriptionJobHostEngineComposition`). Remaining 92D work is physical/interactive acceptance only.


## Model Manager lifecycle implementation checkpoint — 2026-12-30

**Primary roadmap:** this file remains the source of truth.  
**Authoritative branch:** \`test/reliability-patches\`  
**Code HEAD at this checkpoint:** \`983532d9a9038d14375aa85c586f26a91f149e7c\`  
**Milestone state:** Model Manager lifecycle implementation is integrated. Exact-HEAD Windows ATL tests, portable tests, and sanitizer tests have passed. The latest Build Examples and Reliability workflows are still completing optional Vulkan CLI/package stages; see the exact run/job status below. The user's local RTX 3050 Ti CUDA inference test remains a separate pending acceptance gate and does not block the GitHub-side Model Manager milestone.

### Delivered implementation

1. **Version-aware inventory.** Managed catalogue files use \`<model-id>-<full-sha256>.<bin|gguf>\`. Earlier 12-character filenames remain recognized for compatibility. A WTL-free \`WindowsModelStore::enumerateManagedRevisions\` routine now performs managed-directory validation and revision discovery; the Model Manager UI consumes that routine rather than owning the catalogue-revision scan. Inventory retains model ID, format, filename digest identity and path. Full-digest revisions expose all 64 SHA-256 characters; legacy entries are rehashed and checked against the complete digest before use.
2. **Safe update lifecycle.** The UI's Update action selects a local candidate matching the pinned catalogue record. The store opens the source as a regular file, checks extension, model magic/format and catalogue size bounds, copies to a unique create-new temporary file, checks the full SHA-256, flushes it, then publishes with no-overwrite rename. Cancellation, verification failure or publication failure removes the staged file. Existing hash-named revisions are never overwritten or deleted by update; the prior working version remains available for rollback. An already-installed exact revision is recognized without duplication.
3. **Verify-to-load integrity.** \`WindowsModelStore::openVerifiedModelForLoad\` opens and pins the managed directory and exact regular model file, rejects reparse points, verifies the expected full SHA-256 from the open file handle, and returns both handles. \`LoadModelDlg\` uses this shared helper and retains the handles until \`Whisper::loadModel\` returns, preventing write/delete/replacement of the verified path during the verification-to-use window. Failure and allocation-exception paths release both handles.
4. **Removal and filesystem hardening.** Removal is constrained to the validated managed directory, opens the exact non-reparse regular file, verifies the expected digest (full digest or legacy prefix), rechecks the active path and deletes by handle. The active model cannot be removed; an open engine/model file handle also blocks deletion. Directory handles omit delete sharing so the validated directory cannot be renamed/replaced while operations are in flight.
5. **Compatibility and integration.** Import still copies rather than moves the user's source, uses temporary-file cleanup and create-new publication, recognizes duplicate imports and preserves original files. Manual Browse remains available. Selection is returned to the model chooser only after successful verification; engine-specific \`.bin\`/\`.gguf\` validation remains in place. Model path and engine settings are persisted only after a successful model load. The three-engine product policy is unchanged: Built-in Whisper, classic whisper.cpp Vulkan and transcribe.cpp/GGUF Vulkan. No model weights or unrelated engines were added.

### Key implementation commits

- \`df5dce548d17a3876e766a414f54286e46d66537\` — publish verified model files by protected handle.
- \`45d695cac31203ed9ec80cb6d4604e16b2c595ba\` — verify managed file identity before removal.
- \`5d757381b5ba4d08d05b20978fedaa0f315b056f\` — preserve manual model-path loading behavior.
- \`345b80c5f3ad208428d67ea26d5bf84f3d1dddfe\` — size variable rename buffer from the filename offset.
- \`3824bbd3e5d07111e6bb3c1775b79ac66b22b91f\` — anchor absolute rename to the pinned directory handle.
- \`4668a237e317a3dc1bcf56be67e00c9ed72b692c\` — terminate the absolute rename path buffer.
- \`fe68d518ad8d1c942d86a1a3ad0b0b7e9cc1e496\` — exercise the shared verified-load protection helper in ATL.
- \`0db3f7afc20f6bbd72640370471b30e19a7d966c\` — release protected handles on allocation failure.
- \`28b352c29865b35809c137d99e3359df2518c7f9\` — extract and test version-aware managed revision inventory.
- \`436690b4e7347d0c5577facf187c237032cc28e9\` — verify and load legacy managed revisions using the recovered full digest.
- \`983532d9a9038d14375aa85c586f26a91f149e7c\` — clarify full-digest versus legacy-prefix identification in the UI.

### Changed source and test files

- \`Examples/WhisperDesktop/ModelCatalogue.h\`
- \`Examples/WhisperDesktop/ModelManagerDlg.cpp\`, \`ModelManagerDlg.h\`
- \`Examples/WhisperDesktop/WindowsModelStore.h\`, \`WindowsModelImporter.h\`
- \`Examples/WhisperDesktop/LoadModelDlg.cpp\`, \`LoadModelDlg.h\`
- \`Examples/WhisperDesktop/Resource.h\`, \`WhisperDesktop.rc\`
- \`Tools/AtlModuleTests/AtlModuleTests.cpp\`
- \`Tools/PortableTests/ManagementLayerTests.cpp\`

### Validation evidence and current status

- **Build Examples #695** — run \`52651716729\`, source \`436690b4e7347d0c5577facf187c237032cc28e9\`, Windows job \`162938328793\`: completed successfully. Main application, portable tests, CUDA runtime PE/manifest checks, patch-generator checks, ATL tests, classic whisper.cpp Vulkan build, transcribe.cpp GGUF Vulkan build, binary collection and release ZIP verification/upload all passed. Hosted artifacts (metadata only; none downloaded): \`WhisperDesktop-release-x64\` ID \`18199657701\` (39,870,915 bytes), \`WhisperDesktop-x64\` ID \`18200042019\` (39,724,632 bytes), \`main-x64\` ID \`18200506187\` (502,157 bytes).
- **Reliability #1049** — run \`52651716696\`, source \`436690b4e7347d0c5577facf187c237032cc28e9\`: ASan/UBSan job \`162938328778\` completed successfully. Windows job \`162938329599\` passed exact-SHA checkout, patch reproduction, portable tests, ATL Model Manager tests, VAD/shader preparation, main application build and managed interop build; optional Vulkan CLI/package stages were still running at the last inspection.
- **Build Examples #696** — run \`52652305782\`, source \`983532d9a9038d14375aa85c586f26a91f149e7c\`, Windows job \`162940278952\`: exact-SHA checkout, local-only Model Manager contract, main application build, portable tests, CUDA runtime PE/manifest tests, patch-generator tests and ATL Model Manager tests all passed. Classic whisper.cpp Vulkan build passed; transcribe.cpp GGUF Vulkan CLI build was still in progress at the last inspection.
- **Reliability #1050** — run \`52652305772\`, source \`983532d9a9038d14375aa85c586f26a91f149e7c\`: ASan/UBSan job \`162940279248\` completed successfully. Windows job \`162940279678\` passed exact-SHA checkout, patch guard, portable tests, patch reproduction, serializer benchmark, DTW regressions, ATL Model Manager tests, VAD/shader preparation and main application build; optional Vulkan CLI stages were still in progress at the last inspection.
- Earlier exact-revision ATL runs also passed on Build Examples #690/#691 and Reliability #1044/#1045/#1046/#1048. No Model Manager-specific ATL assertion remains failing.

### Failures and root causes retained for the record

- The first publication ATL runs exposed \`0x80070057\` from an incorrectly sized variable-tail \`FILE_RENAME_INFO\` buffer and unsupported non-null \`RootDirectory\` use in the Win32 rename call. The final implementation uses \`offsetof(FILE_RENAME_INFO, FileName) + pathBytes + sizeof(wchar_t)\`, \`RootDirectory = NULL\`, and an absolute destination obtained from the pinned managed-directory handle.
- A later \`ERROR_INVALID_NAME\` publication failure was caused by the absolute UTF-16 destination buffer lacking backing space for a terminating NUL; the buffer now includes it while \`FileNameLength\` still excludes the terminator.
- Reliability #1040 / Build Examples #686 failed only the newly added update-cancellation assertion. The test fixture had double-escaped its C++ hexadecimal magic bytes, so it wrote literal backslash characters rather than GGML magic. Commit \`3025e7bbc3902bb61cfbf9b0c9e8ddeca18a2094\` corrected the fixture to the same valid little-endian GGML bytes used by the existing passing fixture. Subsequent ATL runs passed. These were test-fixture failures, not a regression in the update cancellation path.

### CUDA evidence preserved; local acceptance still pending

External CUDA run #12 remains untouched: run \`52620524727\`, source \`932ffc81fbfcb6f9e60572a656b8cbac0b0ed383\`. transcribe.cpp CUDA job \`162850470355\` uploaded artifact ID \`18190250392\` (247,614,929 bytes, SHA-256 \`92ca3165257d62d2ff352c3ec57973b2e4d41cd4580fe55a292409a64f746f16\`). classic whisper.cpp CUDA job \`162850470778\` uploaded artifact ID \`18189033563\` (87,338,839 bytes, SHA-256 \`9c75ce6c2fcac51bb43606f107c91fba5324b8aa8fe1c9be1790baa78f9bd51f\`). No CUDA artifacts, model weights or other assets were downloaded to the user's machine. Hosted package validation does not prove physical RTX 3050 Ti inference; that local CUDA acceptance test remains pending until the user is ready.

### Next checkpoint

Finish inspecting Build Examples #696 and Reliability #1050 optional Vulkan CLI/package steps at the exact HEAD above. Record their final run/job conclusions and any artifact metadata without downloading artifacts. Then keep this section authoritative and leave the local RTX 3050 Ti inference gate open.

---

## Model Manager publication diagnosis — 2026-12-30

**Code checkpoint:** `345b80c5f3ad208428d67ea26d5bf84f3d1dddfe`
**Branch:** `test/reliability-patches`

The diagnostic ATL run #1033 (`52642531599`, Windows job `162907615852`) printed the same HRESULT for both the import publication and catalogue update publication: `0x80070057` (`ERROR_INVALID_PARAMETER`). The failing operations share `WindowsModelStore::renameOpenFileNoReplace`; earlier tests established that staging, copying and hashing complete before publication is attempted.

The helper originally allocated `sizeof(FILE_RENAME_INFO) + FileNameLength`. Because `FILE_RENAME_INFO::FileName` is a variable-length tail and the structure has alignment padding after its fixed fields, the correct buffer size is `offsetof(FILE_RENAME_INFO, FileName) + FileNameLength`. The helper now uses that exact offset-based size. The managed directory handle also includes `FILE_TRAVERSE` alongside list/add-file rights. This is the current fix hypothesis; it is **not confirmed until the next ATL run passes**.

- Build Examples #679 (`52642531598`, source `dcaca452`) and Reliability #1033 (`52642531599`, source `dcaca452`) failed at the ATL test with 18 assertions; diagnostics isolated the shared publication HRESULT. Reliability #1033's ASan/UBSan job passed.
- Build Examples #681 (`52643303023`, source `345b80c5`) and Reliability #1035 (`52643302894`, source `345b80c5`) are the validation runs for the offset-based buffer-size correction and were in progress at this checkpoint.

Next: inspect the ATL job and logs for #681/#1035. If publication succeeds, verify update success/failure/cancellation, rollback retention, import duplicate recognition, expected-digest removal and load-handle replacement protection all pass. Then run/inspect remaining package and engine steps, update this handoff with final outcomes, and keep local RTX 3050 Ti CUDA inference pending. No CUDA/model artifacts were downloaded to the user's PC.

---

## Model Manager validation checkpoint — 2026-12-30

**Authoritative branch:** `test/reliability-patches`
**Current code checkpoint:** `dcaca452d6c911157cf94391a5e5f1596843f7b2`
**Current milestone state:** integrated implementation is pushed; Windows ATL runtime validation is still failing and remains open. Do not mark this milestone complete yet.

### Additional implementation refinements since the previous checkpoint

- `45d695cac31203ed9ec80cb6d4604e16b2c595ba` — managed removal now hashes the exact opened file handle against the expected catalogue/import digest (full SHA-256, or the legacy stored 12-hex prefix) before deletion; a mismatched replacement is refused. Added the wrong-digest removal regression.
- `5d757381b5ba4d08d05b20978fedaa0f315b056f` — preserved the original manual model-browse path behavior. Strict no-reparse, digest-checked file and directory handle retention applies to Model Manager selections; manually browsed paths continue through the established CAtlFile path-resolution flow.
- `9f2ad9b0a835f44574ec2a4368358cee21bf0305` — granted `FILE_ADD_FILE` access to the protected managed-directory handle for handle-based atomic publication.
- `dcaca452d6c911157cf94391a5e5f1596843f7b2` — added temporary ATL diagnostic output for the importer and first catalogue-install HRESULTs so the remaining publication failure can be identified from hosted logs.

### Hosted validation evidence and failures

- Build Examples #674 (`52641048137`, source `314e9743`) completed the Windows application build, portable C++ regression tests, CUDA runtime PE/manifest tests and patch-generator regression tests, then failed the ATL module test. The ATL test reported 17 assertions across importer and catalogue update publication.
- Reliability #1027 (`52641048142`, source `314e9743`) also failed at the ATL module test.
- Build Examples #675 (`52641402805`, source `161e8a11`) and #676 (`52641629972`, source `45d695ca`) reached the ATL module tests and failed the same handle-publication assertions. Build Examples #676's main app and portable test stages passed.
- Reliability #1029 (`52641402753`), #1030 (`52641629960`) and #1031 (`52641778685`) failed at the Windows ATL test. Their corresponding sanitizer jobs passed.
- Build Examples #678 (`52641876346`, source `9f2ad9b0`) passed the Windows app build, portable C++ tests, CUDA runtime PE/manifest tests and patch-generator regression tests, but the ATL module test still reported 18 assertions. Reliability #1032 (`52641876337`) passed its ASan/UBSan job and failed its Windows ATL job with the same 18 assertions.
- The failures are localized to `WindowsModelImporter::importFileToDirectory` and `WindowsModelStore::installCatalogueRevisionFromFileToDirectory` publication. The attempted `FILE_ADD_FILE` access correction did not resolve them. The precise HRESULT was not yet emitted by the earlier test runs.
- Current diagnostic runs: Build Examples #679 (`52642531598`) and Reliability #1033 (`52642531599`), source `dcaca452`. The ATL test now prints the import and first-install HRESULTs on failure. These runs were in progress at this checkpoint.

### Next action

Read the HRESULT diagnostics from #679/#1033, correct the handle-based rename/publication implementation (do not weaken create-new/no-overwrite semantics or revert to an unprotected path race), then rerun Build Examples and Reliability on the new cumulative head. Inspect the Windows ATL job and logs, and keep the local RTX 3050 Ti CUDA inference acceptance explicitly pending. No model or CUDA artifacts have been downloaded to the user's PC; the existing CUDA artifacts and run #12 evidence remain untouched.

---

## Model Manager lifecycle implementation — 2026-12-29 (hosted validation in progress)

**Authoritative branch:** `test/reliability-patches`
**Code checkpoint:** `314e9743aaa797c4a6a091315c26f7eb21dffa0a` (cumulative, non-force-pushed ancestry)
**Scope:** Model Manager version inventory, local update transaction, load-boundary integrity, active-safe removal and regression coverage. This work does not download models or CUDA artifacts and does not add an engine.

### Implemented and pushed

- `877e0df29c980ef89f6e6104063cb22a4b23d31f` — full-SHA catalogue filenames for new revisions; legacy 12-hex filename recognition; staged catalogue-revision installation; size/format/full-SHA validation; cancellation cleanup; previous-version preservation; managed-directory checks; handle-based deletion primitives.
- `4aff0de464e6dbbc288ba96b3d667e2c9b3ffbcf` — WTL Model Manager integration, older-revision inventory and use/removal path; local-file Update action; LoadModelDlg digest handoff; ATL regression additions.
- `e99a42a7e522df2047d020a064ae9119ee3d5095` — load selection validation ordering and UI/update message corrections.
- `c6def520c91ec89b6309b06c0513733acf0f66dc` — portable catalogue filename compatibility tests and restoration of the workflow-enforced local-only UI explanation.
- `df5dce548d17a3876e766a414f54286e46d66537` — atomic publication by renaming the verified open staging-file handle; import publication uses the same no-replace handle-based path; the model file and managed directory remain locked across the verify-to-load boundary.
- `314e9743aaa797c4a6a091315c26f7eb21dffa0a` — managed-directory share-mode correction and verification ordering so staged child creation works while directory rename/reparse replacement remains blocked.

Changed files across this slice:
`Examples/WhisperDesktop/ModelCatalogue.h`,
`Examples/WhisperDesktop/WindowsModelStore.h`,
`Examples/WhisperDesktop/WindowsModelImporter.h`,
`Examples/WhisperDesktop/ModelManagerDlg.h`,
`Examples/WhisperDesktop/ModelManagerDlg.cpp`,
`Examples/WhisperDesktop/LoadModelDlg.h`,
`Examples/WhisperDesktop/LoadModelDlg.cpp`,
`Examples/WhisperDesktop/WhisperDesktop.rc`,
`Examples/WhisperDesktop/Resource.h`,
`Tools/AtlModuleTests/AtlModuleTests.cpp`,
`Tools/PortableTests/ManagementLayerTests.cpp`.

### Lifecycle and compatibility rules

- New catalogue-managed files use the full 64-hex SHA-256 in their leaf name. Existing 12-hex managed names remain recognized and are verified against their stored digest prefix; current catalogue use still verifies the exact pinned full digest.
- Older managed revisions are surfaced by model ID and file format. Their actual full SHA-256 is computed when verified/selected.
- Update is explicitly **local-file only**: the user selects a candidate file; the app stages a copy, validates size, extension/magic and the full pinned catalogue SHA-256, then publishes a distinct new file without replacement. No model download is started by this action.
- Failed or cancelled staging removes only the temporary file. The previous working revision is never overwritten or removed. After a successful update, older revisions remain available for Verify and Use as rollback.
- Import remains copy-based: original source is preserved; temporary cleanup, create-new semantics and duplicate recognition remain.
- Verification and removal hold validated managed-directory handles. Publication renames the already-verified open file handle without a path-based close/rename gap. Removal applies disposition to the exact opened file handle and refuses the active model.
- Model Manager returns the full verified digest to LoadModelDlg. LoadModelDlg re-hashes the opened file and holds the file plus managed-directory handles through `Whisper::loadModel`, blocking replacement between verification and use.
- Settings persistence and engine selection policy are unchanged. The product remains Built-in Whisper, classic whisper.cpp Vulkan and transcribe.cpp/GGUF Vulkan; no weights or unrelated engines are bundled.

### Hosted validation status at this checkpoint

- Build Examples #669 (`52639924716`, SHA `877e0df`): Windows application build step passed; portable management test failed because it still asserted the old 12-hex generated filename. Fixed by updating the compatibility test to assert full-SHA naming and legacy recognition.
- Build Examples #670 (`52640637497`, SHA `4aff0de`) and #671 (`52640761340`, SHA `e99a42a`): local-only Model Manager contract failed because the explanatory label was removed during UI layout integration. Restored the required local-only explanation and adjusted button placement.
- Reliability #1022 (`52639924719`), #1023 (`52640637467`) and #1024 (`52640761239`) include the same early portable filename expectation failure; the expectation was corrected in `c6def520`.
- Build Examples #672 (`52640862317`, SHA `c6def520`), Reliability #1025 (`52640862316`, SHA `c6def520`), Build Examples #673 (`52640966998`, SHA `df5dce54`), Reliability #1026 (`52640967007`, SHA `df5dce54`), Build Examples #674 (`52641048137`, SHA `314e9743`) and Reliability #1027 (`52641048142`, SHA `314e9743`) were still running at this documentation checkpoint. Reliability #1025's ASan/UBSan job `162902023709` had passed; its Windows x64 job `162902024148` was still running.
- The Windows ATL tests for staged update success/failure/cancellation, prior-version retention, full/legacy revision recognition, active-path removal and replacement blocking are added but remain **pending hosted execution** until the Windows jobs complete.

### Acceptance still pending

- Hosted Windows builds and ATL tests must complete successfully on the latest cumulative branch head; inspect individual job steps/logs and rerun after any failure.
- Local RTX 3050 Ti CUDA inference remains a separate, pending workstation acceptance test. Hosted CUDA package/dependency validation is not evidence of real GPU inference.
- Existing CUDA artifacts from run #12 remain hosted and unchanged. No CUDA or model artifact has been downloaded to the user's PC.

---

## CUDA latest-source rebuild result — 2026-12-29 (run #12 complete)

- External Windows CUDA run #12: `52620524727`, exact source SHA `932ffc81fbfcb6f9e60572a656b8cbac0b0ed383`.
- **transcribe.cpp v0.6.0** job `162850470355`: completed successfully. Build/authentication, CUDA runtime staging, runtime/NativeRoot regressions, package/dependency-closure validation and upload all passed. Artifact: `WhisperDesktop-transcribe-cuda-x64`, ID `18190250392`, 247,614,929 bytes, SHA-256 `92ca3165257d62d2ff352c3ec57973b2e4d41cd4580fe55a292409a64f746f16`, expires 2027-01-28.
- **classic whisper.cpp v1.9.6 / GGML .bin** job `162850470778`: completed successfully. Exact pinned source checkout, MSVC 14.38, CUDA Toolkit 12.4.1, CUDA-only configuration, build/authentication, manifest and executable/plugin hash checks, runtime dependency-closure/allowlist checks, GPU-less `whisper-cli.exe --help` smoke test, artifact checksum validation and upload all passed. Artifact: `WhisperDesktop-classic-whisper-cuda-x64`, ID `18189033563`, 87,338,839 bytes, SHA-256 `9c75ce6c2fcac51bb43606f107c91fba5324b8aa8fe1c9be1790baa78f9bd51f`, expires 2027-01-28.
- Classic compiler emitted CUDA warning #221-D (floating-point value does not fit required floating-point type) from pinned whisper.cpp `ggml-cuda/common.cuh`; compilation and all validation steps still completed successfully. This is recorded as a non-fatal upstream compiler warning, not a build failure.
- Both artifacts remain hosted on GitHub Actions; **no artifact was downloaded locally**. Hosted build/package validation does not prove real CUDA inference on the user's RTX 3050 Ti (SM 8.6).
- Current branch at start of documentation reconciliation: `test/reliability-patches`, HEAD `4d796d9dae41ef25cbd5bbcf57ff58ed9132e175`. Documentation-only follow-up commits use `[skip ci]`.
- **Next acceptance gate:** validate the two packaged engines on the user's actual RTX 3050 Ti using compatible GGML `.bin` and GGUF test models; verify CUDA device detection, real inference, output correctness, cancellation/error behavior, and explicit no-fallback behavior. Do not infer hardware inference success from hosted CI.

---

## CUDA latest-source rebuild checkpoint — 2026-12-29 (run #12)

- External Windows CUDA run #12: `52620524727`, exact source SHA `932ffc81fbfcb6f9e60572a656b8cbac0b0ed383`.
- **transcribe.cpp v0.6.0 job `162850470355` passed** all stages: exact-SHA checkout, pinned source, MSVC 14.38, CUDA 12.4 runtime staging, runtime/NativeRoot regressions, source/compiler/runtime verification, CLI build/authentication, CUDA package/dependency-closure validation, and artifact upload.
- Latest-source artifact `WhisperDesktop-transcribe-cuda-x64`: ID `18190250392`, 247,614,929 bytes, SHA-256 `92ca3165257d62d2ff352c3ec57973b2e4d41cd4580fe55a292409a64f746f16`, expires 2027-01-28. Upload log confirms successful finalization.
- **classic whisper.cpp v1.9.6 job `162850470778` is still in progress** at CLI build/authentication step 10. CUDA 12.4.1 setup, pinned source/compiler verification, regressions and CUDA-only configuration passed. Package/dependency validation, GPU-less CLI help and artifact upload are still pending. Do not call run #12 complete.
- Run #12's transcribe artifact is hosted only; no artifact was downloaded to the user's PC. Hosted compilation/package checks are not real RTX 3050 Ti inference.
- Next: recheck classic job `162850470778`; after completion inspect its package-validation and upload logs/artifact digest. Then reconcile run #12 and current branch HEAD across the handoff files.

# Latest hosted CUDA and CI reconciliation — 2026-12-29

**CI source HEAD validated by Reliability #1021:** `2aad3a99357765c113ef3c0a1685f896cb50665f`. The four documentation reconciliation commits below this CI run subsequently advanced the branch; the live branch ref is authoritative for the current handoff HEAD.

## Confirmed results

- **External CUDA run #11** (`52620471423`, source SHA `8d621d5402c5dc590230ec421bc29bd71c496006`):
  - transcribe.cpp v0.6.0 job `162833400966` completed successfully. It built/authenticated `transcribe-cli.exe`, validated the CUDA package and dependency closure, and uploaded artifact `WhisperDesktop-transcribe-cuda-x64` (ID `18185639395`, 247,614,929 bytes, SHA-256 `375c5e32d5ed1017dffb11f90b10c18e0a4a278ec7d76adb043eab256b68d6da`; expires 2027-01-28).
  - classic whisper.cpp v1.9.6 job `162833401508` completed successfully. CUDA 12.4.1 setup, pinned source/compiler verification, regression checks, CUDA-only configuration, CLI build/authentication, package/dependency validation, GPU-less CLI help smoke check and artifact upload all passed.
  - `WhisperDesktop-classic-whisper-cuda-x64`: artifact ID `18188328938`, 87,338,853 bytes, SHA-256 `aea7a6d58b362fdc67c2ef94a32fd429d564674108c7d86d1cac7bd2493f9ba4` (expires 2027-01-28).
- **External CUDA run #12** (`52620524727`, source SHA `932ffc81fbfcb6f9e60572a656b8cbac0b0ed383`) remains **pending** behind the first run's concurrency group; no jobs or artifacts are available yet. Keep this queued latest-source rebuild in the ledger; do not treat it as a failure or success.
- **Build Examples #666** (`52620524765`, source SHA `932ffc81fbfcb6f9e60572a656b8cbac0b0ed383`) completed successfully. Main app/examples, portable C++ tests, CUDA runtime PE/manifest PowerShell tests, patch-generator tests, ATL tests, classic Vulkan CLI, transcribe.cpp GGUF Vulkan CLI, binary collection, package verification and release ZIP uploads all passed. Push-triggered release attachment was skipped; no formal GitHub Release was published.
  - `WhisperDesktop-release-x64`: artifact ID `18187398650`, 39,859,385 bytes, SHA-256 `75f56901baad187b86501af81956305ad6b1b1cd62a7c20dcb9ad114a2f3f5c1`.
  - `WhisperDesktop-x64`: artifact ID `18187154227`, 39,712,778 bytes, SHA-256 `5cf1a02ab1b22c10baedec72ef8a18c45c90932b69ade0c58adfe229385a986b`.
  - `main-x64`: artifact ID `18187177015`, 502,159 bytes, SHA-256 `645cd10fad3852ed9b51865af5eebe8372c924b31cefdaccdfd5b6b13e6124f2`.
- **Reliability #1017** (`52620525146`, source SHA `932ffc81fbfcb6f9e60572a656b8cbac0b0ed383`) completed successfully: Windows x64 job `162833580586` and ASan/UBSan job `162833580189` both passed. Windows source replay/parity, app, managed wrappers, both Vulkan CLIs and uploads succeeded.
  - `WhisperDesktop-test-x64`: artifact ID `18187668148`, 39,712,762 bytes, SHA-256 `cb077fed9b3e9dfd3272ce2f49d52944a47370f40137fb0edd827152a6aab004`.
  - `WhisperDesktop-test-source`: artifact ID `18187566936`, 15,135,493 bytes, SHA-256 `d593162e2120bbb6433d99c42d576298ee134c57bb1eb1e0de74edc949be9609`.
  - Patch 88 evidence artifact `18187486472` is separate from CUDA output; SHA-256 `f5c146387473ce31d972f6925dfcd772b6f97cb999fd9ce54e3cfecc869d98f6`.
- **Reliability #1016, #1018, #1019 and #1020** all completed successfully with both Windows x64 and ASan/UBSan jobs passing.
- **Reliability #1021** (`52620625046`) ran at the verified current branch HEAD `2aad3a99357765c113ef3c0a1685f896cb50665f`; both Windows x64 job `162833925772` and ASan/UBSan job `162833926304` completed successfully.

## Validation boundary and next action

Hosted compile, manifest/dependency-closure validation, CLI smoke checks and artifact upload do **not** prove actual CUDA inference on the user's RTX 3050 Ti. Real classic GGML `.bin` and transcribe.cpp GGUF inference on that GPU remains pending until workstation access is available. Do not download hosted artifacts to the user's PC without explicit approval.

Next: monitor CUDA run #12 (`52620524727`, source SHA `932ffc81fbfcb6f9e60572a656b8cbac0b0ed383)). At the latest check, both engine jobs had passed setup, toolchain/runtime verification, regressions and CUDA-only configuration, and both were compiling their CLI (step 10); package validation and uploads remained pending. Preserve run #11's completed baseline artifacts at `8d621d54` separately from run #12's latest-source validation.

# WhisperDesktop overhaul — authoritative project index

## Live project state — Model Manager lifecycle closed for hosted acceptance

**Repository:** `soul7hu/WhisperDesktop`

**Testing branch:** `arena/fd66756b-whisperdesktop`; no direct push to `test/reliability-patches`.

**Validated implementation source:** `2ca24b4` (patch-replay restoration + 92D closure; exact-SHA Build Examples `52829919586` and Reliability `52829914566` both fully green). The Model Manager evidence baseline `983532d9a9038d14375aa85c586f26a91f149e7c` recorded below remains valid and was re-validated by every gate since.

**Inherited base:** `5e3848383ba8358d6092174b79eea3f025a05b15` on `test/reliability-patches`. Its exact remote value was rechecked during this reconciliation. The testing branch starts from this complete implementation, not from an earlier audit-only state.

**Current documentation base:** the `[skip ci]` reconciliation commit carrying the 2026-12-30 top section (source HEAD `2ca24b4`). That reconciliation closes the **92D GitHub-side increment** and restores the patch-replay gate; it does not close the entire product overhaul. Interactive and physical-GPU acceptance remain separate pending work. Documentation commits do not replace the tested source SHA.

### First handoff: mandatory working rules

The latest top sections are the operational source of truth. The detailed first handoff immediately below remains a **must-follow rule**, not a discarded draft. It preserves the user's requirements, architecture constraints, failure history and evidence. Read the latest sections before the earlier checkpoints: use their final outcomes to resolve stale in-progress statements rather than repeating work.

- Always read and maintain `overhaul.md` as the primary roadmap. Keep `ARCHITECTURE-OVERHAUL.md`, `PROJECT-HANDOFF.md` and `TESTING-STATUS.md` aligned with actual evidence.
- Continue useful GitHub-side implementation and validation without waiting for local GPU access. Inspect the live code and tests before changing anything; do not regress completed work.
- Keep this fixed testing branch. Commit and push coherent changes normally; never force-push or discard ancestry. Do not push directly to the upstream branch.
- Record the exact source revision, changed files, run/job IDs, test results, failures and root causes after each completed step. Use `[skip ci]` for documentation-only commits; run workflows for source changes.
- Never download model weights, CUDA packages/artifacts, toolchains, SDKs, runtimes or other assets for the user without explicit approval. Hosted artifact metadata may be inspected. Preserve existing hosted CUDA artifacts and their successful evidence.
- Preserve native C++/WTL, English UI and Persian RTL correction. The first-class bundled engines remain Built-in Whisper, classic whisper.cpp Vulkan (GGML `.bin`), and transcribe.cpp Vulkan (GGUF). Do not bundle Whisper weights; Silero VAD `.onnx` is the existing exception. External CUDA backends remain distinct; no silent CPU/Vulkan fallback.
- Preserve manual Browse, catalogue compatibility, engine selection, active-session protection, successful-load-only settings persistence, cancellation, output protections, import-copy semantics, duplicate recognition, managed-directory protection and hash/format/size validation. Do not introduce CrispASR or an unrelated engine/manager.

### Current Model Manager outcome

- Version-aware inventory discovers older full-SHA revisions and compatible legacy 12-character filenames by model ID and format. Full-digest load identity is recovered and verified from the actual file.
- Update is **local-file only**. It stages a copy, validates regular-file identity, extension, GGML/GGUF magic, size and full SHA-256, flushes and publishes by protected handle without overwriting an existing revision.
- Update failure or cancellation removes its temporary staging file and preserves the previous working revision. Older revisions remain available for Verify/Use rollback. There is no automatic replacement or destructive deletion of the working model.
- The shared verified-load helper pins the managed directory and exact non-reparse model file, checks the expected digest from the handle, and keeps both handles open through `Whisper::loadModel`. This closes the verification-to-use replacement window in the managed load path.
- Removal rejects the active model, wrong digests, reparse points and unmanaged paths; protected handles prevent replacement while verification/deletion is in flight.
- Import remains copy-based, with temporary cleanup, create-new publication, duplicate recognition and original-file preservation. Manual Browse remains available.
- ATL regression coverage exercises older revisions, changed hashes, update success/failure/cancellation and retention, duplicate import, active-model protection, wrong-digest removal, reparse rejection and protected-load replacement locking. Windows builds and the ATL suite passed on the exact validated source.

**Exact evidence:** Build Examples #696, run `52652305782`, job `162940278952`; Reliability #1050, run `52652305772`, jobs `162940279248` and `162940279678`. All final jobs completed successfully. Build, tests, Vulkan CLI builds and release/package verification passed on source `983532d9a9038d14375aa85c586f26a91f149e7c`. The complete job-step evidence and hosted artifact metadata are recorded at the top of this file and in `TESTING-STATUS.md`. No fresh artifact contents were downloaded.

### Closed versus pending

| Roadmap gate | Status and evidence |
|---|---|
| Local-only manager and removal of legacy download capability | Closed by the inherited implementation; no remote model-weight action is added by lifecycle work. |
| Version-aware inventory and compatible legacy revisions | Closed; integrated inventory helper and ATL coverage, hosted suite passed. |
| Safe local update, verification failure, cancellation and previous-version retention | Closed; staged create-new publication and ATL coverage, hosted suite passed. |
| Verified-load handle retention and active/reparse/path replacement protections | Closed for the managed lifecycle; shared loader integration and ATL coverage passed. |
| Import-copy, duplicate recognition, engine compatibility and settings persistence compatibility | Preserved by the implementation and regression suite. No new engine or model-catalogue policy was introduced. |
| Exact-source Windows build, ATL, portable/sanitizer and Vulkan/package CI | Closed on source `983532d9a9038d14375aa85c586f26a91f149e7c`; see #696/#1050 above. Re-validated on `2ca24b4` (runs `52829919586` / `52829914566`). |
| Patch-set replay and exact reproduction gate | Closed (`97ea18a`); re-validated on `2ca24b4`. Three defects fixed — see top reconciliation. |
| 92D portable integration matrix + Windows ATL engine/output composition | Closed on hosted CI (`4a62323`, `2ca24b4`); run IDs above. |
| Interactive Windows manager acceptance and broader product gates | Pending user/local testing; hosted CI does not claim these. Do not recreate earlier completed implementation items. |
| Real RTX 3050 Ti CUDA inference | Pending separately: compatible classic GGML `.bin` and transcribe.cpp GGUF, selected CUDA backend, correct output, cancellation/error behavior and explicit no-fallback. Hosted builds are not hardware inference evidence. |

### Remaining work and exact next action

**This Model Manager GitHub-side milestone is finished.** The current task is documentation closure only: reconcile the roadmap and architecture note, preserve the historical evidence, check the diff, commit with `[skip ci]`, and push normally to the fixed testing branch. No new CI run is required solely for this documentation update.

For a later implementation increment, read the latest source and tests first, make a concrete change, validate its exact revision on Build Examples and Reliability, inspect failures/root causes, and update all four handoffs at each completed step. Do not wait for local testing to make useful GitHub-side progress. For local acceptance, the next user-dependent step is to test both already-built CUDA engine packages on the RTX 3050 Ti with suitable local models; that remains explicitly pending and requires no download from this documentation task.

**Update (2026-12-30):** the GitHub-side implementation increments from the original gates are complete (see the top reconciliation: patch replay restored, 92D portable + ATL composition closed on `2ca24b4`). The local acceptance steps above are now the only remaining work.

Historical sections below are evidence for earlier revisions. Their “in progress” statements, proposed next steps and obsolete implementation descriptions are superseded by the current section and the top evidence record, not instructions to revert or repeat completed work.

---

## Historical handoff checkpoint — source HEAD ffb6e8aa (superseded by the live state above)

**Repository:** `soul7hu/WhisperDesktop`  
**Branch:** `test/reliability-patches`  
**Code HEAD being validated:** `ffb6e8aa0ecd1eafa11f1c31dcd94259cade8b8c`  
**Last code correction:** `ca29bc7ce40892001536587e12495b481018a664` removed the newly added `whisper.medium.en` remote-download catalogue record to preserve the roadmap's local-only model-management rule. `ffb6e8aa` then corrected Reliability Patch 156 replay logic so it skips patch generation only when every manifest path already exists (or is absent) on both sides and its SHA-256 matches exactly.

### Current implementation state

- Managed-model verification now opens and rejects directories/reparse points, hashes the already-open handle, and preserves the handle position. Downloader verification and local import use the same validated handle for header/format/SHA-256 checks; imported temporary files are hashed before the handle is closed. Managed Models directory creation rejects directory reparse points. ATL tests cover regular files, directory rejection, file/directory symbolic links where supported, duplicate import, cancellation cleanup, original-file preservation and verified downloader input.
- The model catalogue remains at seven records. Do not add a remote model-weight catalogue entry or initiate a Whisper-weight download. The existing Model Manager download UI/worker path is still present in the code and conflicts with the current local-only roadmap; it is an outstanding item to disable/remove and test. No Whisper weights were downloaded by these changes.
- The distinct transcribe.cpp/GGUF CUDA service route is covered by portable job-host/coordinator assertions. The Windows adapter now has optional injected runners, defaulting to the real classic and GGUF CUDA hosts in production. ATL success-path fakes verify separate engine roots, model/input/output paths, runtime root, CUDA thread/device settings, VAD/audio-verification/language/output-format settings, job identity and result-to-observer mapping for both CUDA variants. This verifies adapter contracts, not actual inference.
- The Reliability workflow has been repaired to parse and to replay patches 150–156 from a clean source tree. Historical manifests whose files are absent in both trees are reported/skipped; post-replay checks compare existence parity and SHA-256. Patch 156 now skips generation only when its files already match the exact replay tree, and otherwise retains generation/apply/hash checks.

### Exact CI state at this handoff refresh

| Workflow | Run | Event SHA | State at last inspection |
|---|---:|---|---|
| Build Examples | #658 / `52587406129` | `f8542cdba83337a406096d2150a17386fb36e592` | App, portable C++ regressions, CUDA PowerShell tests, patch-generator tests and ATL tests passed; classic Vulkan build was in progress. |
| Build Examples | #659 / `52587943753` | `ca29bc7ce40892001536587e12495b481018a664` | Pinned Silero VAD download/hash passed; main app build was in progress. |
| Build Examples | #660 / `52588132622` | `ffb6e8aa0ecd1eafa11f1c31dcd94259cade8b8c` | Exact checkout and Reliability-YAML validator passed; Windows SDK setup was in progress. |
| Reliability | #1007 / `52587406154` | `f8542cdba83337a406096d2150a17386fb36e592` | Portable ASan/UBSan job passed; Windows replay job failed because Patch 156 generated an empty duplicate patch. The `ffb6e8aa` workflow correction addresses this exact case. |
| Reliability | #1008 / `52587943654` | `ca29bc7ce40892001536587e12495b481018a664` | Portable ASan/UBSan job passed; Windows validation was still running. |
| Reliability | #1009 / `52588132742` | `ffb6e8aa0ecd1eafa11f1c31dcd94259cade8b8c` | Both Windows replay/build and Linux sanitizer jobs were running; no conclusion yet. |

Build Examples downloads the pinned Silero VAD model only on its ephemeral hosted Windows runner, validates its SHA-256, and requires it in the packaged app ZIP. This does not download anything to the user's metered PC. The package check on the latest source SHA is still pending. Do not claim a release-ready package until the actual ZIP confirms the VAD file and all other required contents.

### Remaining original-overhaul gates

1. **92C headless startup:** complete the branch from `wWinMain` before dialogs, initialize only the required runtime services, load an already-local model, and emit machine-readable progress/result/error with deterministic exit codes. No hidden `TranscribeDlg`, MessageBox or alternate transcription path.
2. **92D full integration:** injected-host happy paths now exist for both CUDA adapters, but still need complete progress, cancellation, process failure, empty-output, output-publication, review/audit and cancellation-order coverage across the shared job/output transaction. Keep `EngineExecutionCoordinator`, `EngineJobHost`, `TranscriptionJobHost`, `VulkanJobExecutor`, `VulkanOutputCoordinator`, `VulkanJobServices` and `OutputTransaction`; do not create a duplicate result host.
3. **Model Manager local-only lifecycle:** preserve installed inventory, import/verify/use/remove and source/licence presentation; remove or disable the legacy model-download UI/worker; test update/replace without touching arbitrary manual paths or an active model.
4. **Packaging/release:** verify the exact latest ZIP contains pinned `silero_vad.onnx`, app/runtime files and the three approved bundled engine families; no Whisper weights, CUDA runtime payload, CrispASR or unrelated engines. Confirm product version `1.0.0.0`, installer and portable behavior.
5. **Manual Windows acceptance:** Explorer multi-file drag/drop and queue ordering, duplicate/unsupported files, installer/portable startup, long-recording chunk/resume/restart, Persian real-audio and repeated/missing-segment verification.
6. **Physical GPU acceptance:** real classic GGML `.bin` CUDA and transcribe.cpp GGUF CUDA transcription on the RTX 3050 Ti, with explicit proof of selected CUDA backend and no silent CPU/Vulkan fallback. Device enumeration and `--help` do not count as inference.

The approved product remains C++/WTL, English UI, Persian RTL correction, version `1.0.0.0`, three bundled engine families and five execution variants. Future Engine Manager and CrispASR remain deferred; Rust migration is out of scope. Never download Whisper weights, CUDA/toolkit/runtime assets, packages or models to the user's metered PC without explicit approval.



## Completed CUDA artifact milestone — 2026-12-29 (artifact details retained; branch status is above)

- Artifact milestone source checkpoint: `935ba13c04b6ea42187f1414d88abe0baee69d5e` (historical build-lane state). The live source branch has since advanced to `ffb6e8aa0ecd1eafa11f1c31dcd94259cade8b8c`; use the Live project state above and the cumulative ancestry in `PROJECT-HANDOFF.md` for current status. No reset, rebase or force-push was used.
- CUDA workflow run #10 `52562499431`, event commit `c15fbd23a0dfc130263273396db59909107ed50f`, completed **SUCCESS**. Transcribe job `162642873434` and classic job `162642873866` both passed every step. The typed `string[]` fix in `WriteCudaBackendManifest.ps1` resolves the earlier PowerShell single-item-array bug that treated a full DLL path as the scalar character `C`. Both jobs compiled and linked the exact pinned CLI, generated/authenticated their manifests, passed x64/import/package checks and uploaded separate artifacts. Earlier run #6/#9 compile/link successes and manifest failures remain documented in the historical ledger.
- **Classic artifact:** `WhisperDesktop-classic-whisper-cuda-x64`, ID `18164817821`, 87,338,792 bytes, ZIP SHA-256 `c9ca0ae25bd0182cfd89d6206e6bc93be6f1421010a749d99348265fac2428e7`. Ten files, nine `SHA256SUMS.txt` entries, all valid. Six PE files are x64. `whisper-cli.exe` SHA-256 `a490ba6482ce9c506f8abd60d97753190caf332472e0c11894a05d1fefe8a001`; `ggml-cuda.dll` SHA-256 `29f1895c0d9eff8c17a3d3d95788cc3b87a8e6e76c9d5fe562ff9552adaf02e7`. Manifest v4 pins whisper.cpp `96ec4d9823e9d0211944172da35f9f29134af990`, GGML tree `95cd75075ba54801c6e80258f78719fa594fd18c`, dynamic CUDA-only mode, SM 8.6 and runtime minimum 12.4. CMake configuration is Release, `GGML_CUDA=ON`, `GGML_VULKAN=OFF`, `GGML_BACKEND_DL=ON`, `CMAKE_CUDA_ARCHITECTURES=86`, `GGML_CUDA_COMPRESSION_MODE=none`; `ggml-cuda.dll` imports `cudart64_12.dll`, `cublas64_12.dll`, `cublasLt64_12.dll` and driver `nvcuda.dll`. GitHub artifact retention expires `2027-01-28`.
- Classic file set: `whisper-cli.exe`, `whisper.dll`, `ggml.dll`, `ggml-base.dll`, `ggml-cpu.dll`, `ggml-cuda.dll`, `cuda-backend.manifest`, `build-evidence.json`, `SHA256SUMS.txt`, and `LICENSE`. The ZIP contains no model files or runtime DLLs.
- **Transcribe artifact:** `WhisperDesktop-transcribe-cuda-x64`, ID `18165035290`, 247,614,928 bytes, ZIP SHA-256 `92b2129f2eb8213733ffcc539aee0bfcdbc47a257acb9124ed663125b422d21b`. Fifteen files, fourteen `SHA256SUMS.txt` entries, all valid. Six PE files are x64. `transcribe-cli.exe` SHA-256 `c02afbb50c140cf772ab5033ac2baa3a2ada860b3afbb88a486b8c16e973790f`; `ggml-cuda.dll` SHA-256 `e2ec487def48f15f1993c8a562efdf588455f7f66a118538859949b5e0ef866b`. Manifest v5 pins transcribe.cpp `fcdf11ce393741db1bf7a84c9d3b6d74c6684866`, GGML tree `ecd3d8ca0a60305f2be05597782071fdac5850eb`, GGML upstream commit `2ca32666e16586ff4e8008b8c92f2e534b8e4f51` with six pinned patches, official native bundle v0.6.0 (260,549,781 bytes; SHA-256 `6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246`), dynamic CUDA mode, architectures `75;80;86;89;90` and selected runtime minimum 12.4. The unchanged native bundle records build toolkit 12.9.0 and upstream runtime minimum 12.1; those are separate provenance fields. The selected application runtime floor remains 12.4 and the existing local 12.4 runtime successfully initialized this native backend. GitHub artifact retention expires `2027-01-28`.
- Transcribe file set: `transcribe-cli.exe`, `transcribe.dll`, `ggml.dll`, `ggml-base.dll`, `ggml-cpu.dll`, `ggml-cuda.dll`, `contract.json`, `build-info.json`, `build-evidence.json`, `cuda-backend.manifest`, `SHA256SUMS.txt`, `LICENSE`, `LICENSE-ggml`, `LICENSE-miniz`, and `LICENSE-silero_vad`. (The manifest checksum file hashes every other file; the archive has fifteen files total.)
- Hosted build environment: Windows 2022 image `20261213.394.1`; MSVC `19.38.33145.0`, toolset `14.38`; CMake `3.31.6`; Ninja `1.13.2`. The classic job used full CUDA Toolkit `12.4.1` and NVCC `12.4.131`; the transcribe job used CUDA 12.4.1 runtime-only packages for validation and compiled the CLI with MSVC while reusing the exact official native DLL bundle. No native bundle rebuild occurred.
- Both packages contain only the required CLI, engine companion DLLs, CUDA plugin, manifest, build evidence/provenance, checksum file and licenses. Neither contains model weights, Silero VAD, CUDA runtime DLLs, development toolchains or unrelated engines. Silero VAD remains an app-level asset and its packaging requirement is unchanged. The classic package is explicitly Vulkan-off. The transcribe archive's upstream `contract.backends` describes source capabilities; the selected staged set is CPU+CUDA, and the absence of `ggml-vulkan.dll` is intentional. Both manifests declare the exact three-DLL CUDA runtime closure; the CUDA driver DLL is supplied by Windows. The user's PC already has CUDA 12.4 runtime DLLs and VC++ x64 runtime `14.52.37029.00` in System32.
- Hosted `--help` smoke tests passed. Classic smoke intentionally ran without `ggml-cuda.dll`; transcribe smoke used CPU companion DLLs while the CUDA plugin remained in the final package. GitHub runners have no physical NVIDIA GPU, so neither smoke test is GPU execution or transcription inference. The existing local transcribe native test initialized CUDA (result `0`) and enumerated the RTX 3050 Ti SM 8.6; that is device initialization only.
- Integration review confirms the app resolves CUDA executables from separate external engine folders and loads the CUDA runtime from its independent runtime-folder setting. Classic remains the GGML `.bin` path; transcribe remains the GGUF path. Explicit CUDA planning is fail-closed, and command construction selects CUDA directly. The app remains C++/WTL, product version `1.0.0.0`, with the existing bundled engine families and model architecture unchanged. Build Examples #645 (run `52562499474`) passed the app, portable/ATL tests, both Vulkan engine builds, release ZIP verification and artifact upload; CUDA artifacts remain external and are correctly excluded from the app release ZIP. The #645 validation ZIP still omits the private Silero VAD asset under the existing CI policy and is not a release-ready application package.
- **CUDA acceptance remains open:** run real classic `.bin` and transcribe.cpp GGUF CUDA inference on the RTX 3050 Ti using the two Actions artifacts and existing CUDA 12.4 runtime. Device initialization and CLI help are not substitutes for transcription. This is one of several remaining overhaul gates, not the sole next milestone.

## Previous CUDA lane checkpoint — 2026-12-29 16:54 CET (superseded by the latest continuation above)

- Branch HEAD is `0653328e7219f2b636e3bd092894eceebf21507e` locally and remotely. Current working changes include all four handoff documents plus a transcribe export-parser fix; preserve the untracked `.scratch` archive, extracted NativeRoot and Patch 158 files.
- CUDA run #6 `52554867950`: transcribe job `162609699725` failed at `build-transcribe-cuda-cli.ps1:68` after setup, exact source/bundle validation, runtime checks and DLL loading passed. It found 100 names but missed `transcribe_version` and `transcribe_version_commit`. The exact pinned DLL has 171 named exports in its PE export directory. Classic job `162609700777` passed setup, runtime tests, source verification and CUDA-only CMake configuration; its CLI build step was still running at the last check. No CUDA artifact is confirmed.
- Working-tree fix: `Tools/CudaRuntimeVersion.psm1` reads PE32+ export directories directly with bounded RVA-to-file mapping and ordinal validation. The transcribe builder requires exactly 171 named exports and the three required API symbols. The native runtime test checks the same exact export count. Local checks passed against the preserved official DLL: 171 exports, exact CUDA runtime closure, native v0.6.0 / commit `fcdf11c`, CUDA init result 0, and RTX 3050 Ti SM 8.6 enumerated. This is device initialization, not inference. Runtime-version, NativeRoot contract, PowerShell parse and `git diff --check` tests passed.
- Build Examples #641 `52554867944` completed successfully on this HEAD. Job `162606514710` passed app/main builds, portable and ATL tests, runtime/manifest tests, patch-generator tests, classic Vulkan and transcribe GGUF Vulkan builds, package verification and uploads. Artifacts: app `18160457165` (37,773,528 bytes; SHA-256 `726cc781ea577568b050b9f2e598ef4885e17854a9dc49beb2cbbbaa3f241052`); main `18158988462` (502,157 bytes; SHA-256 `7c136172860e432415f1f035503e11c86f480faf249c449b1b7bd21446c5e4e9`); release-validation ZIP `18160372397` (37,928,097 bytes; SHA-256 `70eec684faa1697c419a95992506ef8575cdbf23c51b0e8c5dc68f0349a709f6`). The validation ZIP still omits private Silero VAD under the existing policy.
- Next: finish the classic job result; commit and fast-forward push the PE parser fix and reconciled handoffs; rerun the CUDA workflow; inspect both CUDA artifacts and their manifests, imports, hashes and staging contracts. Physical inference on the RTX 3050 Ti remains pending.

## Remote Windows CUDA build lane — historical implementation and CI ledger (latest branch status above)

Repository: `soul7hu/WhisperDesktop`  
Branch: `test/reliability-patches`  
Current authoritative HEAD: `0653328e7219f2b636e3bd092894eceebf21507e` on both local and `origin/test/reliability-patches`. This lane is cumulative from source base `7be9ee2c6f50253c4b47a0c3a5ce89f3bf48f21b` and was published using ordinary fast-forward commits only: `cd50e3b07a6df678938ccb14c9a9fd25438cf0a3` (hosted CUDA workflow), `f2ec08881ab2204b392cdc9f77264465cdfcd3b8` (MSVC installer correction), `2fcf9fac682496397dec31411364d5b4a87db67c` (toolkit-root runtime inventory correction), `e4f003d875e3ee3c7a028447ed3968119efa0994` (robust CMake cache parsing and MSVC file-version check), `3442669512ae107eccf91fbc2cd9581d3c6bec01` (remove `cl /Bv` invocation), and `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89` (CMake CUDA compiler metadata and initial export parsing), and `0653328e7219f2b636e3bd092894eceebf21507e` (PE export-table parser). Tracked working tree is clean at 0653328e7219f2b636e3bd092894eceebf21507e; untracked .scratch assets remain preserved and unchanged. No reset, rebase, force-push or history rewrite occurred.

**User-approved build location:** GitHub Actions hosted Windows runners are the preferred Windows C++/CUDA build machines. Do not install Visual Studio, MSVC Build Tools, CMake, Ninja or CUDA Toolkit on the user's metered PC. The workflow may retrieve its pinned source revisions, CUDA components and the official native bundle on ephemeral GitHub runners; none of those downloads are to be copied to the user's PC without separate approval. The existing local CUDA 12.4 files, native bundle, models and scratch assets remain untouched.

### Pinned source and bundle contracts

- Classic engine: `ggml-org/whisper.cpp`, commit `96ec4d9823e9d0211944172da35f9f29134af990` (source declares v1.9.6), GGML tree `95cd75075ba54801c6e80258f78719fa594fd18c`. It must remain the classic Whisper/GGML `.bin` engine, built with CUDA only; Vulkan is explicitly disabled in this external artifact.
- Official `v1.9.6` GitHub release has no binary assets, so there is no exact-version official prebuilt CUDA CLI to substitute. The workflow builds the executable from the pinned source; no arbitrary prebuilt CLI is accepted.
- GGUF engine: `handy-computer/transcribe.cpp`, commit `fcdf11ce393741db1bf7a84c9d3b6d74c6684866`, GGML tree `ecd3d8ca0a60305f2be05597782071fdac5850eb`.
- Official transcribe.cpp v0.6.0 Windows CUDA native bundle: `transcribe-native-0.6.0-windows-x86_64-cuda.tar.gz`, 260,549,781 bytes, SHA-256 `6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246`. The workflow extracts only `transcribe.dll`, `ggml.dll`, `ggml-base.dll`, `ggml-cpu.dll`, `ggml-cuda.dll`, `contract.json` and license files. It deliberately does not extract `ggml-vulkan.dll`; upstream `contract.backends=cuda,vulkan,cpu` remains distinct from the selected `staged_backends=cpu,cuda` subset.

### Hosted build implementation

- `.github/workflows/cuda-engine-build.yml` defines separate `windows-2022` jobs and pins the checkout, MSVC environment, CUDA installer and artifact-upload actions to immutable commit SHAs.
- Classic job installs the CUDA-12.4-supported MSVC 14.38 side-by-side component on the ephemeral VS 2022 runner, then pins that compiler plus CMake 3.31.6, Ninja 1.13.2 and CUDA Toolkit 12.4.1. It configures `GGML_CUDA=ON`, `GGML_VULKAN=OFF`, `GGML_BACKEND_DL=ON`, shared DLLs, SM 8.6 and CUDA shared runtime; CUDA compression is set to `none` because the pinned GGML option's default `size` requires CUDA 12.8+. CMake FetchContent is fully disconnected, and CCCL uses the CUDA toolkit's bundled copy. No unsupported-compiler override is used. `scripts/build-whisper-cuda-cli.ps1` verifies the exact source/tree, CMake cache, runtime files, x64 PE outputs and manifest.
- transcribe job uses the hosted MSVC x64 toolchain and only the CUDA 12.4 runtime DLL packages needed for manifest closure. It links the pinned CLI sources against the exact existing v0.6.0 `transcribe.dll` import surface; it does not rebuild or replace the official CUDA native DLLs. `-SkipCudaDeviceProbe` skips only physical device initialization on a GPU-less hosted runner; source identity, DLL ABI/version, PE imports, CLI link, `--help`, runtime closure and manifest validation remain required.
- Artifacts are separate: `WhisperDesktop-classic-whisper-cuda-x64` and `WhisperDesktop-transcribe-cuda-x64`. They contain only the executable, authenticated engine/plugin/companion DLLs, `cuda-backend.manifest`, build evidence, checksums and applicable licenses. CUDA runtime DLLs, model weights, Silero VAD, Vulkan plugins and development toolchains are excluded. CUDA artifacts remain external to the normal WhisperDesktop release ZIP.

### Local verification and current CI state

- Local PowerShell parsing passed for both builders, the manifest writer, runtime module and test scripts. `Tools/TestCudaRuntimeVersion.ps1` passed against the existing CUDA 12.4 runtime in both direct-root and toolkit-root/`bin` layouts (the latter used temporary hard links, not copies). `Tools/TestTranscribeCudaRuntime.ps1` passed against the preserved official bundle/runtime: the native DLL reported v0.6.0 / commit `fcdf11c`, initialized CUDA, loaded `ggml-cuda.dll` and enumerated the RTX 3050 Ti (SM 8.6, 4095 MiB). This is initialization/device-enumeration evidence, not inference.
- The workflow's selective archive extraction was tested locally against the already-existing archive; only the approved CPU+CUDA files and licenses were extracted, and `ggml-vulkan.dll` remained absent. `git diff --check` and `git diff --cached --check` passed.
- The local YAML parser/actionlint executable is not installed; embedded PowerShell blocks were parsed locally and GitHub accepted the workflow YAML. First hosted CUDA run `52547945321` (run #1, commit `cd50e3b07a6df678938ccb14c9a9fd25438cf0a3`) checked out both pinned source trees, then both jobs failed at MSVC installation step 4: classic job `162582454295`, transcribe job `162582454822`, Visual Studio Installer exit code 87. The invalid invocation used `vs_installer.exe` with unsupported `--wait` and an unquoted path argument. The corrected `setup.exe modify` invocation with a quoted path and process-level `-Wait` is now verified: both jobs in the second run installed and initialized MSVC 14.38 successfully.
- Second hosted CUDA run `52548428973` (run #2, commit `f2ec08881ab2204b392cdc9f77264465cdfcd3b8`) successfully installed MSVC 14.38 and CUDA 12.4.1/toolkit-runtime components in both jobs, then both failed the runtime regression before compilation at `Tools/TestCudaRuntimeVersion.ps1:186`: the test expected CUDA DLLs directly under `RuntimeRoot`, but the hosted toolkit places them under `CUDA_PATH\bin`. The production builders already supported both layouts; the regression now uses `Get-CudaRuntimeDllInventory` and requires exactly one copy of each core runtime DLL. Local direct-root and toolkit-root/`bin` tests pass. Fix commit `2fcf9fac682496397dec31411364d5b4a87db67c` is pushed.
- Third hosted CUDA run `52550785037` on `2fcf9fac682496397dec31411364d5b4a87db67c` got past both earlier blockers. Classic job `162592252410` installed MSVC 19.38 and CUDA 12.4.1, verified the pinned whisper.cpp/GGML commits, compiled/identified NVCC 12.4.131, passed CUDA runtime regressions, and successfully configured CMake with `GGML_CUDA=ON`, `GGML_VULKAN=OFF`, dynamic backend and SM 8.6. It then failed only in the workflow's CMake-cache assertion (`GGML_CUDA=ON`), before engine compilation; this was a brittle regex/cache text check, not a CUDA configure/compiler failure. Transcribe job `162592252949` verified and selectively staged the exact 260,549,781-byte official v0.6.0 archive (SHA-256 `6478edc9...f855246`), passed runtime and NativeRoot contract tests, and verified the exact source/GGML trees and MSVC 19.38. It then failed because `cl /Bv` emits an expected missing-source diagnostic on stderr and PowerShell 7 treats that native stderr as a terminating error under `$ErrorActionPreference='Stop'`; CLI compilation did not begin. Commit `e4f003d875e3ee3c7a028447ed3968119efa0994` replaces the CMake regex with parsed cache entries and reads `cl.exe` file version directly.
- Fourth CUDA run `52552704479` on `e4f003d875e3ee3c7a028447ed3968119efa0994` has checked out both exact sources; at last inspection, both jobs `162598948776` (classic) and `162598948946` (transcribe) were still running the hosted MSVC 14.38 installation step. Fifth run `52553013133` on `3442669512ae107eccf91fbc2cd9581d3c6bec01` is pending behind the workflow concurrency group. This fifth commit additionally removes `cl /Bv` from `build-transcribe-cuda-cli.ps1` and classic artifact evidence; the builder and all 12 embedded workflow PowerShell blocks parse locally. No CUDA CLI, CUDA manifest or CUDA artifact has yet been produced.
- Run #4 progress update: classic job `162598948776` has now completed hosted MSVC 14.38 installation and x64 toolchain initialization and is installing CUDA Toolkit 12.4.1. Transcribe job `162598948946` has also completed MSVC installation and x64 toolchain initialization and is installing only the CUDA 12.4 runtime packages. Both remain active; no build/compile result is available yet.
- Fourth CUDA run outcome (`52552704479`, commit `e4f003d875e3ee3c7a028447ed3968119efa0994`): classic job `162598948776` passed hosted MSVC/CUDA setup, source verification, runtime tests and the corrected CUDA-only CMake-cache assertions/configuration, then failed at `build-whisper-cuda-cli.ps1:97` because it expected the CUDA compiler version in `CMakeCache.txt`. CMake actually stores `CMAKE_CUDA_COMPILER_VERSION` in generated compiler metadata (and exposes the selected `CMAKE_CUDA_COMPILER` path); CLI compilation did not begin. Transcribe job `162598948946` passed hosted MSVC/runtime setup, exact source/GGML checks, exact archive SHA/size, selective CPU+CUDA extraction, NativeRoot contract and DLL loading/version checks; hosted GPU probing was correctly skipped. It then failed in `Get-ExportNames` after finding 100 `transcribe_*` names but not recognizing the three required API exports; the parser captured the full name-field tail rather than only the symbol token. No transcribe CLI compilation began.
- Fix commit `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89` now makes the classic builder query the selected `CMAKE_CUDA_COMPILER --version` and fall back to `CMakeFiles/**/CMakeCUDACompiler.cmake` metadata when version variables are not cache entries. The transcribe export parser now captures only the first non-whitespace symbol token and reports missing required exports. Local validation passed: `TestCudaRuntimeVersion.ps1` against the existing CUDA 12.4 DLLs (including synthetic CMake-metadata and dumpbin-forwarder fixtures), `TestCudaNativeBundleContract.ps1`, and `TestTranscribeCudaRuntime.ps1` (official v0.6.0 DLLs loaded; CUDA initialization result 0; CPU + RTX 3050 Ti SM 8.6 enumerated; not inference). Both builders and the test script parse; all 12 workflow PowerShell blocks parse; `git diff --check` passes.
- Fifth CUDA run `52553013133` on `3442669512ae107eccf91fbc2cd9581d3c6bec01` is now active on jobs `162604437968` (transcribe) and `162604438633` (classic), both in hosted MSVC installation at last inspection. It includes the earlier `cl /Bv` removal but not the new CMake metadata/export-parser fixes. Sixth run `52554867950` on current HEAD `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89` is pending behind workflow concurrency. Build Examples run #641 `52554867944` has started SDK setup on that same current HEAD.
- Run #5 progress update: both jobs have now completed hosted MSVC 14.38 installation and x64 toolchain initialization. Classic job `162604438633` is installing CUDA Toolkit 12.4.1; transcribe job `162604437968` is installing only the CUDA 12.4 runtime libraries. Both remain active; no compilation result is available yet.
- Fifth CUDA run outcome (`52553013133`, commit `3442669512ae107eccf91fbc2cd9581d3c6bec01`): classic job `162604438633` passed MSVC/CUDA setup, source verification, runtime tests, CUDA-only CMake-cache assertions and CMake configuration, then failed at the same old `build-whisper-cuda-cli.ps1:97` CUDA compiler version lookup. This confirms the CMake configuration/cache fix works, but this run predates the compiler-metadata fallback; no CLI compile began. Transcribe job `162604437968` passed MSVC/runtime setup, exact source/GGML and archive checks, selective extraction, NativeRoot contract, DLL loading/version and GPU-less probe handling; the previous `cl /Bv` failure is gone. It then failed the old `Get-ExportNames` parser with 100 `transcribe_*` names but missing required API names; no CLI compile began. This run predates the symbol-token parser correction.
- Sixth CUDA run `52554867950` on current HEAD `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89` is now active. Jobs `162609699725` (transcribe) and `162609700777` (classic) have checked out the exact WhisperDesktop event SHA and are checking out their respective pinned upstream sources. This is the first run containing both the CUDA compiler metadata fallback and the corrected export parser. Build Examples #641 `52554867944` on the same HEAD is at the classic whisper.cpp Vulkan build; the other examples runs remain recorded above.
- Build Examples runs #636 `52547945238` (job `162582454611`) and #637 `52548428941` (job `162584094301`) both completed SUCCESS on their respective workflow commits. Run #637 artifacts: `WhisperDesktop-x64` ID `18158075486` (37,773,527 bytes; SHA-256 `602dcf0bcaa558904aa6078652e728ae3b524b03bc6fa1b71e7a5aedc5c27098`), `main-x64` ID `18157502729` (502,156 bytes; SHA-256 `152eb438a47e057f576d478e50445b41ef267da5560dce7f8fec71af4200fa53`), and `WhisperDesktop-release-x64` ID `18156333659` (37,928,802 bytes; SHA-256 `564b0e89308822fa29413966f9da9a1ae40a46ed748aea839bf72905b3e21f5f`). The release-validation ZIP contains the app, `engines.manifest` and the two Vulkan CLIs; it excludes CUDA engines/runtime, models and CrispASR, and intentionally omits private Silero VAD, so it is not release-ready. Both runs reported two non-fatal MSVC C4456 shadow warnings in `CudaRuntimeResolver.h` lines 995-996. Build Examples run #638 `52550785128` is still building the transcribe.cpp GGUF Vulkan engine. Run #639 `52552704512` on `e4f003d8...` is at portable C++ regressions after app build; run #640 `52553013107` on `34426695...` is at CompressShaders after SDK setup.
- Hosted runners have no guaranteed NVIDIA GPU. A successful build, PE/import validation, `--help` smoke and manifest do not prove GPU execution. Final acceptance still requires installing each downloaded external artifact in its own engine folder on the user's PC and running real classic `.bin` CUDA inference and transcribe.cpp GGUF CUDA inference on the RTX 3050 Ti. Explicit CUDA must remain fail-closed, with no silent CPU/Vulkan fallback.


This file is the required starting point for every WhisperDesktop overhaul session. Read it, then reconcile the live branch with the detailed architecture history, operational handoff and testing ledger before changing code.

## Current authoritative decision — 2026-12-28

The approved product has **three engine families and five execution variants**. This supersedes older wording in the historical record that limited the product to three variants:

1. Built-in Whisper — DirectCompute.
2. Classic whisper.cpp — Vulkan with GGML `.bin`.
3. Classic whisper.cpp — CUDA with GGML `.bin`.
4. transcribe.cpp — Vulkan with GGUF.
5. transcribe.cpp — CUDA with GGUF.

Auto Vulkan is a selection policy, not a sixth engine variant. Vulkan remains fully supported. Explicit CUDA must fail closed if its CUDA backend/runtime/device is unavailable; it must never silently use Vulkan or CPU. Both CUDA model formats are mandatory product targets.

CUDA runtime execution does **not** require the full CUDA Toolkit when a compatible prebuilt executable and its exact runtime DLL dependency closure already exist. Compiling a CUDA backend does require development components. Use the user's existing local runtime folder only; do not download Whisper weights, CUDA DLLs, Toolkit components or replacement installations. Never assume the llama.cpp `ggml-cuda.dll` is ABI-compatible with the pinned whisper.cpp or transcribe.cpp build.

The app must always resolve its bundled `silero_vad.onnx` from the application directory. No manual VAD-folder selection is required. CI still downloads the VAD asset; do not trigger workflows until that separate no-download constraint is resolved. The user's local VAD file has not been authorized for public-repository upload.

## Canonical records

- `ARCHITECTURE-OVERHAUL.md` — decisions, design constraints and chronological implementation history.
- `PROJECT-HANDOFF.md` — concise live branch state, next milestone and pause/resume procedure.
- `TESTING-STATUS.md` — exact workflow IDs/SHA, job outcomes, failure diagnoses, package inspection and validation limits.

A paired pass means Reliability and Build Examples both complete successfully on the same exact commit SHA. A sanitizer-only success, a running/queued job, a cancelled run, or success on a different SHA is not a paired pass.

## Current live branch and local continuation — 2026-12-29

Repository: `soul7hu/WhisperDesktop`
Branch: `test/reliability-patches`
GitHub branch and local branch are both at `7be9ee2c6f50253c4b47a0c3a5ce89f3bf48f21b`. The local pre-sync HEAD `42b3b753b46700acbc5240f8eeae5de8bb3b066d` is an exact ancestor; GitHub was 21 commits ahead and zero behind. The local branch was advanced by a normal `--ff-only` update after a filtered fetch of commit/tree metadata and the 25 changed paths. No reset, rebase, force-push or history rewrite occurred. Local Patch 155 changes were preserved in `stash@{0}` and reapplied; `.scratch` files and existing native assets remain in place.

**Metered-connection rule:** no downloads, package restores, model/runtime/source/SDK/package/CI-artifact transfers or workflows. Fetch only targeted diffs/patches; preserve the existing archive, extracted DLLs, model/audio files and all historical scratch worktrees. No workflow was triggered in this continuation.

**Remote implementation now present:** commits `29098a58` through `de0bd4d3` add external CUDA engine identities/locator routing, separate engine-folder settings, job/readiness routing, options UI, and focused discovery tests. The exact NativeRoot validator and external-only package policy are also in the 21-commit ancestry. Local uncommitted hardening now covers GUI/headless settings, explicit-engine-only readiness scans, reparse-point rejection, safe recursive runtime inventory, both engine builder contracts, atomic manifest publication, and ownership-safe rollback. A dedicated existing-bundle CUDA initialization test is also added.

**CI evidence for the 21-commit remote continuation:** Build Examples runs `52480974694`, `52481038061`, and `52481173345` failed during app compilation while the external identity/locator mappings were being corrected. Runs `52481238847` (commit `e1211b18`) and `52481266492` (commit `e688cada`) compiled the app but failed portable regression tests on stale expectations. Runs `52481371804` (commit `78899b3b`) and `52481456941` (commit `de0bd4d3`) passed the full Build Examples job, including app build, portable tests, PowerShell checks, ATL, Vulkan smoke tests and packaging. These validate the external discovery slice through `de0bd4d3`, but not the later manifest-builder commit `7be9ee2` or any current local edits. The seven runs were triggered by intermediate commits that omitted `[skip ci]`; no workflow was triggered by this continuation, and no CI artifact was downloaded. Build Examples restores WebView2/NuGet/ONNX SDK dependencies on hosted runners; Reliability retains a Silero VAD download path. Do not trigger either workflow.

**Existing native bundle — verified locally and retained:** `.scratch\transcribe-native-0.6.0-windows-x86_64-cuda.tar.gz`, 260,549,781 bytes, SHA-256 `6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246`. The selected extraction is `.scratch\transcribe-cuda-native\transcribe-native-windows-x86_64-cuda`; its exact DLL sizes are `transcribe.dll` 2,636,288; `ggml.dll` 61,952; `ggml-base.dll` 712,192; `ggml-cpu.dll` 862,208; `ggml-cuda.dll` 261,259,264 bytes. All five SHA-256 values match the pinned hashes recorded below in the detailed handoff. The full archive also contains `ggml-vulkan.dll` (43,355,648 bytes); it is deliberately not in the selected CPU+CUDA extraction. `contract.json` describes upstream capabilities `cuda,vulkan,cpu`; build-info's `staged_backends` describes the selected `cpu,cuda` subset. The offline builder now validates the existing extraction and never re-extracts over it.

**Local CUDA runtime/device evidence:** With the existing CUDA 12.4 directory, `transcribe.dll` reports v0.6.0 / commit `fcdf11c`; `transcribe_init_backends_default()` succeeds and `transcribe_device_count()` reports CPU plus the RTX 3050 Ti (SM 8.6, 4095 MiB). The resolved runtime closure is `cudart64_12.dll`, `cublas64_12.dll`, and `cublasLt64_12.dll`; versions are cudart 12.4.0 and cuBLAS/cuBLASLt 12.4.5. This proves native initialization/device enumeration only, **not inference**.

**Patch 153 — published:** commit `b7af590463cbeb5cda5ef4e0321dbf25a4df6e67`. Adds manifest v5 with pinned official transcribe.cpp v0.6.0 provenance; keeps v4 compatibility but rejects v5-only fields on v4; pins exact dynamic `ggml-cuda.dll` mode and CUDA architectures `75;80;86;89;90`; aligns validators; adds runtime closure/allowlist parity; hardens the offline CLI builder and removes the download-based CLI workflow. Exact-base replay passed with seven-path byte parity. Patch SHA-256 `fc7fdbd7b39b81efcb6f062d3ae4c7732e670a067b125e689bfca9fc317f0007`.

**Patch 154 — published:** commit `42b3b753b46700acbc5240f8eeae5de8bb3b066d`. Classic `CudaExecutionHost` releases a completed chunk workspace only after successful transcript publication; failed output retains the resumable checkpoint/lease. ATL coverage checks success cleanup, failed-output retention and resume. Exact post-Patch-153 replay passed three-path byte parity. Patch SHA-256 `8a4e16d5a48c488b36bea6cbf8ce410b322a2e9bf59bc87526e5c3cec053dd02`.

**Offline discovery result:** searched mounted drives C:, D:, E: and F:, including Documents/Ai, Documents/ChatGpt, Downloads, Desktop, OneDrive, AppData, Program Files, ProgramData caches, D:\Library, D:\Programs, tools/SDK roots and scratch worktrees. No exact transcribe.cpp v0.6.0 source checkout/archive, no exact whisper.cpp v1.9.6 checkout/archive, no matching CUDA CLI/import library and no corresponding upstream commit objects were found. No installed MSVC/ATL, Clang, GCC/MinGW, CMake, Ninja, NVCC or VS Build Tools were found; no WSL distro, Docker or Podman is available. The additional Handy installation contains a different transcribe DLL and Vulkan plugin only; it is not the pinned v0.6.0 CUDA bundle. The local WhisperDesktop package is Vulkan-only. This search is complete across the accessible workspace; do not download missing sources/tools.

**Current local checks passed:** PowerShell parsing for `CudaRuntimeVersion.psm1`, both engine builders, manifest writer and both test scripts; `Tools/TestCudaRuntimeVersion.ps1` without RuntimeRoot and against the existing CUDA 12.4 folder; `Tools/TestCudaNativeBundleContract.ps1` including all four negative fixtures; recursive runtime inventory tests for nested Toolkit `bin`, duplicate basenames, reparse-point directories and depth limits; actual no-overwrite `File.Move` fixture; static settings/readiness/job/host wiring checks; read-only x64 PE/import closure; `Tools/TestTranscribeCudaRuntime.ps1` against the existing native bundle/runtime; and `git diff --check`. The native v0.6.0 DLL loaded, initialized the CUDA backend, loaded `ggml-cuda.dll`, and enumerated the RTX 3050 Ti. **Not run:** transcribe CLI build, generated manifest against a new CLI, app/C++ compilation, ATL, CI, `--help`, GGUF inference or classic `.bin` CUDA inference. Device initialization is not inference.

**Remaining CUDA work:** run the native C++/ATL suite and build the actual executables/manifests. The local environment still has no exact pinned transcribe.cpp v0.6.0 source checkout or MSVC/CMake toolchain, and no exact pinned whisper.cpp v1.9.6 source or matching CLI; therefore neither CLI nor real inference can be produced here. Do not download missing sources/tools. Reuse the existing Persian GGUF model and MP4 without modification once the exact local prerequisites become available. The current external discovery source integration and native transcribe CUDA initialization are verified at their respective levels, but neither CUDA engine is accepted until authenticated CLI execution and inference pass.

**Workspace cleanup (2026-12-29):** removed 88 obsolete Patch 137–156 scratch snapshots/reports/diffs, two superseded untracked patch helper scripts, and `scripts/__pycache__`. Preserved the tracked `.scratch/port_fix.py` and `.scratch/strip_ws.py` project helpers, final Patch 158 and its SHA-256 sidecar, approved transcribe CUDA archive and extracted NativeRoot, plus the two F3 test sources. No model weights or user model directories were deleted; no model files were found in the preserved NativeRoot. Re-ran the runtime/native-bundle tests and actual CUDA backend initialization successfully after cleanup. Current branch/worktree ancestry remains equal at `7be9ee2`; local 16-path implementation remains staged and uncommitted.

**Core 92C real-world acceptance:** The #608 package on source SHA `3100d2ce07d6e5d47479f45cc80cc55f342c8c76` remains the accepted Built-in/classic Vulkan checkpoint; it does not prove CUDA inference.

## Historical live branch snapshot — Patch 149 (superseded)

Repository: `soul7hu/WhisperDesktop`
Branch: `test/reliability-patches`
**Current published implementation:** Local `test/reliability-patches` and `origin/test/reliability-patches` both point to Patch 149 commit `2e0cb6203c47536760cd2596b58a613408130801`, published by ordinary fast-forward from Patch 148 `a1206f7a6961fa1a2679134095190a9156aaa2df`, Patch 147 `4aca8d14be52b35b744e24502e77b399dcabeadf`, Patch 146 `5e788bfca3d3e1a4093d9563db14de6708044329`, Patch 145 `36c8656a6664e1f8458f330c712e5b14debd7d8b`, Patch 144 `cd9d938244c3fb2bc73fddece9338714b2a86a18`, and Patches 143–139. No force-push or snapshot replacement occurred. Four handoff documents have pending local edits; existing `.scratch` artifacts are preserved.

**Latest CI:** Build Examples #624 (run `52441878047`, SHA `a1206f7`) passed no-Silero gate, app MSVC, portable tests, PowerShell and patch-generator tests, then failed ATL on stale tests: `VulkanChunkRunner::Request::classicCuda`, old `requestsVulkan`, old `EngineJobExecutionServicesAdapter` constructor calls and seven old `validateBuildManifest` signatures. Patch 149 updates the tests to current Vulkan-only chunk mapping, `requestsExternalEngine`, CUDA session constructor parameters, and the current manifest API/fields. Build Examples #625 (run `52442856767`, SHA `2e0cb62`) is running; no-Silero gate and subsequent steps pending. Patch 145 makes Reliability automatic push/PR triggers inert. Reliability #994/#995 were earlier accidental runs; both failed before VAD download (step 17 skipped), and no VAD was downloaded. No Reliability run was created for Patch 145–149 pushes.

**Core 92C real-world acceptance:** The #608 package on source SHA `3100d2ce07d6e5d47479f45cc80cc55f342c8c76` demonstrated Built-in and classic Vulkan inference, bundled Silero VAD, JSONL, output safety, actual CTRL+BREAK/exit 130 for both execution paths, and discrete NVIDIA GPU use. The exact human-downloaded #547 package predates the Media Foundation path fix and failed before inference with 0x80070035; it is not counted as a pass.

**CUDA status:** Patch 137 integrates dedicated classic `.bin` and transcribe.cpp GGUF CUDA execution hosts, shared output/review handling, chunk/resume identity and headless/queue dispatch. Runtime manifest v4 authenticates executable, plugin and engine companion DLL identities, exact source/GGML build identity, minimum CUDA runtime and compute architecture 8.6; the resolver inspects large PE files by memory mapping and stages only explicitly declared runtime dependencies. Both CUDA hosts remain fail-closed until matching prebuilt executables are available and genuine inference is verified. The user's local 12.4 runtime can run only binaries built for a compatible runtime level; the pinned transcribe.cpp Windows CUDA workflow currently uses 12.9. No matching CUDA Whisper/transcribe CLI is present in the supplied llama.cpp folder.

**Patch 137 continuation validation — 2026-12-29:** Local generator and Patch 88 guard regressions pass; PowerShell parser checks and CUDA runtime version tests pass. The PowerShell PE scanner successfully inspected the user's existing 12.4 `cudart`, `cublas` and `cublasLt` DLLs, and read the 798,257,152-byte llama.cpp `ggml-cuda.dll` as an x64 PE without loading it or treating it as a Whisper-compatible plugin. Patch 137 was regenerated from the exact base and replayed with byte parity across all 76 manifest paths in both the current Windows checkout and a CI-style LF checkout matching the Reliability workflow's `core.autocrlf=false` configuration. The review found and corrected malformed PE import-table terminator acceptance, incomplete PowerShell import-directory/import-name bounds and safe-name policy, SubRipWords fallback masking external execution failures, CUDA UUID parsing for the upstream `GPU-` prefix, and shared diagnostic string/deque adaptation; GGUF CUDA ordinal-to-registry mapping remains UUID-based and device/preparation diagnostics are preserved. Synthetic PowerShell and ATL PE fixtures verify DLL names cannot terminate outside their section; the PowerShell suite also rejects control/semicolon names and oversized static/delay directories. Portable regression assertions enforce that neither CUDA variant falls back to built-in execution. No C++ compiler/build tools are available in this workspace, so native compilation/ATL execution remains pending. No CI was triggered; Reliability still downloads Silero VAD, and the local VAD asset remains private.

**Historical official-artifact audit — 2026-12-29:** The pinned whisper.cpp v1.9.6 release has no assets; the b5907 CUDA 12.4 nightly is built from a different commit/tree and remains rejected under the exact build-identity policy. The official transcribe.cpp v0.6.0 asset is a native DLL bundle rather than a CLI. The current workflow reuses that exact bundle unchanged and builds the CLI from pinned source; the bundle records build toolkit 12.9.0 and upstream runtime minimum 12.1, while the app manifest selects runtime floor 12.4. Local native initialization on CUDA 12.4 passed. This supersedes the earlier provisional conclusion that a 12.9 build-toolkit label alone made the bundle incompatible with 12.4.

**Patch 140 — 2026-12-29:** The first proposed parser change was withdrawn after direct inspection of pinned transcribe.cpp v0.6.0 `examples/cli/asr.cpp`: `run_asr_batch` emits `batch_header` with `load_ms` before per-file rows. The existing parser protocol was correct. Patch 140 was narrowed to two portable-test fixes: CUDA headless configuration must keep `useVulkan=false`, and the separated stderr fixture uses `echo stderr-line>&2`. Commit `38ff1ac5d951c84c404f75958cc6c2c310c047ca` is published; two-file clean replay passed byte-for-byte, the PowerShell replay block parsed, and local patch-generator, Patch 88 guard and CUDA PE/runtime tests passed. Build Examples #616 later passed app compilation but failed on stale readiness assertions, not on Patch 140's changes.

**Patches 141–143 — 2026-12-29:** Patch 141 (`011b35923cadf05df5d16bd55681eed7a3170e39`) changes the Windows CUDA readiness tests to expect both classic and GGUF CUDA as `Bundled` but `RuntimeUnknown`/not ready until runtime evidence is present. Patch 141 clean replay: 2 paths, zero mismatches; PowerShell replay block parsed. Patch 142 (`2fac18f50c26f607b23693aeec53d2b373fb8672`) adds `EngineManifestTests.cpp` to the Reliability workflow's no-VAD `paths-ignore` list. Patch 143 (`9643ab3601d8c72455bc13fbc0282b02c5c01d14`) adds Patch 142/143 manifest paths to the same exclusions, preventing filter-only manifest commits from triggering the VAD workflow. Patch 142 replay: 1 path, zero mismatches; Patch 143 replay: 1 path, zero mismatches. Latest push triggered Build Examples #619 and upstream watch #223 only; no Reliability run was created for SHA `9643ab3`.

**Patch 144 — 2026-12-29:** Commit `cd9d938244c3fb2bc73fddece9338714b2a86a18` adds the missing `VulkanOutputReview.h` compatibility-namespace include to `Tools/AtlModuleTests/AtlModuleTests.cpp`. Build Examples #617 and #618 both proved the app build, portable tests, CUDA PE/runtime PowerShell tests and patch-generator tests pass, but ATL failed because `VulkanOutputReview` and its `Cue`/`Request` types were undeclared. The missing header is the direct root cause. Patch 144 clean replay: 2 paths, zero mismatches; PowerShell replay block parsed; local patch-generator, Patch 88 guard and CUDA PE/runtime tests passed. Build Examples #620 is running on exact Patch 144 SHA; no Reliability run was created for this push.

**Patch 145 — 2026-12-29:** Commit `36c8656a6664e1f8458f330c712e5b14debd7d8b` adds `paths-ignore: '**'` to both automatic push and pull-request triggers of `.github/workflows/reliability-test.yml`. This workflow downloads Silero VAD later in its job, so it must remain automatic-trigger-inert under the current no-VAD policy; Build Examples is the automatic no-VAD validation path. The workflow definition and manual trigger remain available, but no manual dispatch is permitted by the current task. Patch 145 clean replay: 1 path, zero mismatches; PowerShell replay block parsed; patch-generator and Patch 88 guard tests passed. Build Examples #621 and upstream watch #225 are the only workflows created by the Patch 145 push; no Reliability run was created for exact SHA `36c8656`.

**Patches 146–147 — 2026-12-29:** Patch 146 (`5e788bfca3d3e1a4093d9563db14de6708044329`) adds `runCuda(const EngineInvocation&)` to the headless ATL `EngineServices` test double. Patch 144 had exposed the missing `VulkanOutputReview.h`; subsequent ATL compilation then identified the missing pure-virtual CUDA callback. Patch 146 clean replay: 2 paths, zero mismatches; PowerShell replay block parsed; local patch-generator, Patch 88 guard and CUDA PE/runtime tests passed. Patch 147 (`4aca8d14be52b35b744e24502e77b399dcabeadf`) adds `.py`, `.ps1` and `.psm1` to the Reliability source-audit extension list, matching the 219 paths in `patches/expected-files.txt`. The Reliability #994/#995 logs showed those seven script paths were classified as both unexpected manifest entries and not changed by the applied patch set solely because their extensions were filtered out. Local coverage check: 219 manifest paths, zero unsupported extensions. Patch 147 clean replay: 1 path, zero mismatches; PowerShell block parsed; patch-generator and Patch 88 guard tests passed. Build Examples #622/#623 are the natural no-VAD validation runs; no Reliability run was created.

**Patch 148 — 2026-12-29:** Commit `a1206f7a6961fa1a2679134095190a9156aaa2df` fixes the remaining ATL test compile errors after Patch 146. The second local `EngineServices` mock in `testTranscriptionJobExecutionServices` also needed `runCuda()`, and `TranscriptionJobExecutionServicesFactory::create` now requires both `CudaExecutionHost::Session` and `TranscribeCudaExecutionHost::Session` before `VulkanJobServices`. The test now creates and passes both default sessions. Patch 148 clean replay: 2 paths, zero mismatches; PowerShell replay block parsed; local patch-generator, Patch 88 guard and CUDA PE/runtime tests passed. Patch SHA-256 `0db1488845d194cb27e61466c4dde6664eeb55adf91fd95eac4549ff2ee79ff7`. Build Examples #624 is the natural validation run.

**Patch 149 — 2026-12-29:** Commit `2e0cb6203c47536760cd2596b58a613408130801` aligns stale ATL tests with the current CUDA-aware APIs exposed by Patch 137. `VulkanChunkRunner::Request` is Vulkan-only, so the invalid `classicCuda` test field was removed and the test renamed. `EngineJobRuntimeProbe::requestsExternalEngine` replaces the removed `requestsVulkan`; tests now account for four engine/backend probes and explicitly cover both CUDA choices. `EngineJobExecutionServicesAdapter` tests now pass both CUDA sessions. The CUDA manifest tests now pass the full runtime-allowlist/dynamic-dependency/runtime-closure outputs, include the required manifest fields, and use the exact pinned `BuildSpec` for each engine. Patch 149 clean replay: 2 paths, zero mismatches; PowerShell replay block parsed; local patch-generator, Patch 88 guard and CUDA PE/runtime tests passed. Patch SHA-256 `540bf1387472a22562eebcca8379a0acb555a5a2419c1a9868eab8f190834404`. Build Examples #625 is the natural ATL validation run.

**Expanded local artifact/toolchain search — 2026-12-29:** Read-only filename search across user AppData Local/Roaming, Program Files, Program Files (x86), and common tools/dev roots found only existing package binaries under `AppData\Local\Temp\WhisperDesktop-92C-*`: `whisper-cli.exe` in Vulkan package folders and `transcribe-cli.exe` in `gguf-vulkan` package folders. No `ggml-cuda.dll`, CUDA Whisper executable, `nvcc.exe`, `cl.exe`, `clang-cl.exe`, `cmake.exe` or `msbuild.exe` was found in those additional roots. These existing Vulkan package executables are not CUDA candidates; no binary was executed or modified.

**Independent CI toolchain check — 2026-12-29:** The Build Examples workflow uses `windows-2022`. The official GitHub `actions/runner-images` Windows 2022 software inventory (image `20261207.389.1`) lists MSVC/CMake/LLVM and standard tools but does not include NVIDIA CUDA Toolkit or NVCC. No CUDA Toolkit setup action was used because that would download prohibited toolkit components. Therefore the hosted Windows build runner is not an available preinstalled CUDA build environment.

**Historical transcribe.cpp CUDA wheel/bundle audit — 2026-12-29:** At exact v0.6.0 commit `fcdf11ce393741db1bf7a84c9d3b6d74c6684866`, the official workflow builds a Python wheel/native DLL bundle with CUDA Toolkit 12.9.0, not `transcribe-cli.exe`. The current Windows workflow reuses that exact bundle unchanged and builds the pinned CLI from source. The native bundle declares upstream runtime minimum 12.1; the application selects 12.4 and the local native initialization test passes on 12.4. This does not yet prove CLI inference.

**Upstream watch #220:** The natural push-triggered upstream check completed successfully on Patch 140 SHA with zero source-check failures. It found two review candidates: whisper.cpp mainline is 305 commits beyond the pinned v1.9.6 commit (296 code-path changes), and Silero VAD v6.3 is newer than the pinned v6.2.1. Neither was adopted. The pinned transcribe.cpp commit remains current. Preserve the exact pinned engine sources and do not download or publish a VAD model while reviewing the candidate release.

## Historical source checkpoint — December 26, 2026 (superseded)

Repository: `soul7hu/WhisperDesktop`
Branch: `test/reliability-patches`
Live branch HEAD: `17147ba535794e2e786f98e08440a1ca1a584f66` (parent `599c2d12a7996a2a96de2fc741bae149b3c3a643`).

The branch retains full ancestry from the coordinator work at `b3dbc971c9bd500359c86b4575b178c1a66e50df`, through the workflow cancellation fix at `b17a3a70dbc19666a458c772cff7d0cfdfc05006`, and the subsequent Vulkan execution-host, VAD and packaging changes. No patch-only snapshot or cherry-pick replaced that history.

### Confirmed implementation

- The WTL-free planning/dispatch coordinator is integrated and reuses the existing planner, registry, dispatcher, JobCoordinator, TranscriptionJobRunner and OutputTransaction.
- JobCoordinator is the sole cancellation/commit state authority; EngineExecutionContext delegates by job ID.
- Patch 94 adds `VulkanExecutionHost.h`: job-scoped Vulkan one-shot/chunk execution, model release/restore, resume-workspace lease ownership and cleanup move behind a WTL-free request/services/result boundary.
- Patch 95 adds `VulkanAudioPreparation.h`: Silero VAD decision policy, packed PCM ownership and source-timeline plan move out of `TranscribeDlg`, with fake-detector regression tests.
- Build Examples now requires the classic whisper.cpp Vulkan and transcribe.cpp/GGUF Vulkan CLIs on every build, including master. Packaging verifies the exact three approved executables, both CLI hashes in the actual ZIP, the engine manifest and the pinned Silero VAD hash.
- Root `overhaul.md` exists and this handoff set is being reconciled with the live branch.

### Validation checkpoint

Earlier exact-SHA pairs passed:
- `b3dbc971...`: Reliability #51962417543 and Build Examples #51962417558.
- `b17a3a70...`: Reliability #51963472651 and Build Examples #51963472636.

Later validation history:
- `dbd703d...`: Reliability #51967046161 and Build Examples #51967046125 failed during Windows compilation of the first Vulkan host integration. The adapter attempted to construct a CancellationToken from a const atomic reference and did not match the process callback contract. The original job-scoped token is now forwarded.
- `abc56c3...`: Reliability #51967508957 failed in ATL host tests; Build Examples #51967509040 was still running at this checkpoint. The tests had malformed SRT line-ending fixtures and a 1 ms WAV with a 0.5 ms chunk threshold.
- `f3bea89...`: Reliability #51968116212 and Build Examples #51968116174 were in progress.
- `003c328...`: Reliability #51968505543 and Build Examples #51968505563 were in progress. This commit corrects the test WAV to 100 seconds and uses realistic 60-second/10-second chunk/overlap values, while retaining the SRT parser and chunk/resume assertions.
- `733e909...`: Reliability #51968735683 and Build Examples #51968735644 were in progress. This validates the mandatory-engine packaging policy.
- Upstream update watch #51968116229 completed successfully. It canonicalized Patch 88 and added bot commit `02321517...` after `733e909`.

Do not mark Patch 94/95, SubRipWords or the new packaging gate accepted until a later exact-SHA paired run completes and its individual jobs are inspected.

## Non-negotiable product constraints

- Three engine families and five execution variants: Built-in Whisper/DirectCompute; classic whisper.cpp `.bin` on Vulkan and CUDA; transcribe.cpp GGUF on Vulkan and CUDA.
- Bundle the required Silero VAD ONNX model.
- Do not bundle Whisper model weights, CrispASR or other third-party transcription engines.
- Preserve modular/on-demand engine management and GPU execution paths; never silently fall back to CPU.
- Local CUDA support must verify the exact executable/plugin/companion build identity, DLL architecture and version, driver/device capability, and complete static/dynamic dependency closure. Expose only authenticated required runtime DLLs; never add the entire user folder to the loader path. A folder alone is not proof of CUDA capability.
- Keep product version 1.0.0 on master.
- Preserve the English UI and Persian RTL corrections.
- Rust migration remains out of scope.

## Current blockers and next substantial milestone

92C engineering preparation is implemented and CI-validated; real-world acceptance is not complete.

- Confirmed: headless command-line entry bypasses the GUI dialog path; the host synchronizes the validated model path into AppState before reload; cancellation registration maps a stopped job to exit 130; OutputTransaction preserves no-overwrite semantics and cleans uncommitted transcript/audit staging; CLI and saved-settings tests cover the supported engines.
- Confirmed: the user-facing transcription and model-loading selectors expose all five execution variants plus Auto Vulkan policy. The headless CLI accepts `builtin`, `auto-vulkan`, `whispercpp-vulkan`, `whispercpp-cuda`, `transcribecpp-vulkan` and `transcribecpp-cuda`; it rejects CrispASR. Model Manager/catalogue/advanced screens have no CrispASR entry. The legacy CrispASR enum/adapter remains dormant for compatibility and is not a first-class engine or bundled executable.
- Confirmed: current exact-SHA pair #937/#557 passed. Previous #934/#554 and #935/#555 pairs also passed. Non-fatal MSVC C4003 warnings were observed in upstream ggml-vulkan.cpp macro invocations; they did not fail either Vulkan CLI build or package verification.
- Confirmed locally with synthetic fixtures only: normal JSONL event capture, SRT publication, explicit replacement, no-overwrite transcript preservation, audit-sidecar preservation, hard-link rejection and input preservation, no leftover staging files, CTRL+BREAK delivery, exit 130, cancellation cleanup, and rejection of a deliberately leaked transcript/audit staging set. These are harness/fixture checks, not real application inference.
- The #547 artifact remains historical; the later #608 package is the accepted 92C real-world checkpoint. Do not require #547 as a current acceptance prerequisite.
- The user confirms all Whisper models are already available locally. Never download or replace model weights. Existing audio/model paths must be checked before proposing any test; do not infer that a model is absent from an old standard-path search.

Next executable sequence:
1. User downloads Build Examples #547's WhisperDesktop-release-x64 artifact to C:\Users\HU\Documents\ChatGpt\WhisperDesktop-release-x64.zip.
2. Confirm a real compatible model path (medium GGML for Built-in and classic Vulkan; the Persian GGUF and Persian recording are separate prerequisites).
3. Run real Built-in Whisper and classic whisper.cpp Vulkan smoke tests with the JFK audio, checking JSONL, non-empty transcript, no-overwrite, explicit replace, hard-link safety and no temporary artifacts.
4. Run actual-app CTRL+BREAK during the longer Columbia recording; require exit 130 and complete transcript/audit staging cleanup.
5. Verify real RTX 3050 Ti Vulkan backend use; do not infer physical GPU use from CI compilation.
6. Only then close 92C. Keep 92D, Model Manager and CUDA selective DLL dependency work open.

## December 26, 2026 — Patch 95 regression correction

The VAD implementation preserves the pre-existing leading newline in its user-facing note. Reliability #51968116212 (`f3bea89...`), #51968505543 (`003c328...`) and #51968735683 (`733e909...`) all reached the ATL VAD test and failed only because the assertion expected the note at offset zero. The correct offset is one. The production note is unchanged; the test now asserts the existing leading newline rather than changing behavior. Exact validation of the correction is pending on the descendant commit.


## Live reconciliation — December 26, 2026 (supersedes earlier snapshot)

Reconciled branch HEAD before Patch 96: `228dcff482158f28c2089672a9e3a76f1760d856`. Its first-parent history retains `b3dbc971...`, `b17a3a70...`, the coordinator/lifecycle commits, the SubRip real-tab correction `db569e8...`, Vulkan execution-host `dbd703d...`, VAD preparation `f3bea89...`, fixture correction `003c328...`, mandatory-engine packaging gate `733e909...` and Patch 88 canonicalization `0232151...`. No reset, snapshot replacement or ancestry-breaking cherry-pick occurred.

### Accepted and pending milestones

- **SubRipWords is formally closed.** The real leading-tab regression `db569e8...` is an ancestor of the successful exact-SHA b3 pair (Reliability #51962417543 + Build Examples #51962417558) and b17 descendant pair (#51963472651 + #51963472636).
- Patch 94/95 are integrated but await a successful exact-SHA descendant pair. The initial Patch 94 attempt failed Windows compilation because its adapter built a token from a const atomic; `abc56c3...` fixed it by forwarding the original job token. Subsequent ATL failures exposed malformed SRT/WAV fixtures, corrected in `003c328...`.
- The VAD note test failed on #51968116212, #51968505543, #51968735683 and #51969005458 because it expected index 0 while the preserved user-facing note begins with a newline. Commit `228dcff...` changes the assertion to index 1 without changing production text.
- On `228dcff...`, Reliability #51969143729 and Build Examples #51969143669 were still running at last inspection. Sanitizer passed and Windows checks through the ATL lifetime test passed; CLI compilation/package steps were still active. Do not count this pair as passed until both complete.
- Patch 96 is implemented in the next commit: `VulkanAudioInputHost.h` moves temporary workspace ownership, PCM WAV writing, Media Foundation source-reader streaming and WAV sample loading out of `TranscribeDlg`. Windows ATL tests cover PCM round-trip, Media Foundation conversion, progress/sample count, pre-start cancellation and RAII cleanup. Its exact-SHA validation is pending.

### Cumulative-build safeguards

Reliability and Build Examples have no concurrency cancellation group. Both check out `${{ github.sha }}` with full history. Reliability replays the cumulative patch stack from its pinned clean base and checks exact source parity; Build Examples builds the complete checked-out commit. The Upstream Watch workflow is read-only and has no concurrency group or branch-writing step. Earlier Reliability runs cancelled under the old policy remain unvalidated individually, but their commits remain in ancestry and later cumulative descendants validate inherited source changes.

The next substantial milestone is extracting audio verification, review/report persistence and transcript-result publication behind host-owned services. Keep JobCoordinator cancellation/commit arbitration and OutputTransaction publication authoritative. 92C headless startup remains blocked until execution is genuinely WTL-independent.


## Latest cumulative reconciliation — December 26, 2026

### Exact-SHA validation completed on 228dcff

Reliability #51969143729 and Build Examples #51969143669 both completed **successfully** on exact SHA `228dcff482158f28c2089672a9e3a76f1760d856`.
- Reliability: Windows x64 job #160679770107 passed all 30 steps; portable ASan/UBSan job #160679770485 passed all 14 steps.
- Build Examples: Release x64 job #160679770013 passed (20 successful steps; no failed steps) and uploaded artifacts.
- This pair closes the VAD-note assertion correction, validates the Patch 94/95 integration at that SHA, and validates the mandatory engine/package workflow at that SHA.

### Release artifact inspected

Downloaded artifact `WhisperDesktop-release-x64.zip` from Build Examples run #51969143669, artifact ID `17920342960`. It contains `WhisperDesktop.zip`, `main.zip` and `SHA256SUMS.txt`.

The actual nested `WhisperDesktop.zip` inventory has 15 entries, including:
- Built-in engine application: `WhisperDesktop.exe` and `Whisper.dll`.
- Classic whisper.cpp Vulkan: `vulkan/whisper-cli.exe`, SHA-256 `1c6397ccc1a05cc40533c3882d113a03298d4f0d5e7253588003e1d0548c76d6`.
- transcribe.cpp/GGUF Vulkan: `gguf-vulkan/transcribe-cli.exe`, SHA-256 `592bff40d46bf3e90eaafc9b12e4766a6fb34884a05d2d90936e774ac01c51ec`.
- Required `silero_vad.onnx`, SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`, matching `.github/upstream-sources.json` pinned v6.2.1 hash.
- `engines.manifest` contains WHEM version 1 and exactly the two approved external CLI paths with hashes matching the actual executable bytes.

No `.bin`, `.gguf`, CrispASR executable or unapproved ONNX model is present. The outer `SHA256SUMS.txt` matches the actual ZIP bytes: `WhisperDesktop.zip` = `7195877cb9038823302b3fa3407e9916c01c79289dae5c12ed89499975d1d952`; `main.zip` = `9e7d1a258fb3c76c3c71fad26921ccdeca7edf0c1e15821e305599f279a433ac`. This is package-content validation, not a physical GPU/audio test.

### Patch 96 failure and correction

Patch 96 first commit `6079937...` failed:
- Build Examples #51970527184: C2039 errors in `TranscribeDlg.cpp` because `VulkanAudioInputHost.h` included `iMediaFoundation.cl.h`, changing the interface form seen by ATL `CComPtr` call sites.
- Reliability #51970527202: portable ASan/UBSan passed; ATL test compile failed with C2011 duplicate Whisper interface declarations and cascading C2039/C2504 errors.

The correction removes all Whisper interface declarations from the WTL-free host. The dialog adapter now obtains `IMFSourceReader` through the already-established `Whisper::iAudioReader::getReader` interface and passes only the standard Media Foundation reader to the host. This preserves the WTL-free boundary and avoids mixing the ComLight and ATL interface declarations. Explicit DWORD casts were added for Media Foundation stream/index enum values that emitted C4245 warnings. The WAV algorithm and PCM/reader selection policy are unchanged.

The branch advanced to `e82c550f02e05b765399329dc07f3adbf14ede4f` after `6079937...`; that GitHub Actions bot commit changes only `patches/88-builtin-directcompute-readiness-evidence.patch` and preserves source ancestry. The corrective Patch 96 descendant pair is still pending. Do not mark Patch 96 accepted until both workflows pass on its exact cumulative HEAD.


## Patch 96 WAV round-trip assertion correction — December 26, 2026

The corrected COM-interface integration built successfully in both the application and ATL test executable. Reliability #51971514566 passed its portable ASan/UBSan job and compiled/ran the ATL test, but the new PCM round-trip test failed one assertion: it expected decoding `-1.0f` to produce exactly `-1.0f`. The established `VulkanCli::floatToPcm16` quantizer multiplies by 32767, so the valid result is `-32767 / 32768` (approximately `-0.999969`). The implementation is unchanged; the assertion now checks the correct quantization range, retaining the conversion behavior. The remaining test assertions passed.

Build Examples #51971514631 on the same SHA was still running at the classic whisper.cpp Vulkan build step. A GitHub Actions bot commit `381bf07...` changed only the Patch 88 canonicalization patch and preserves the source ancestry. The next corrective commit is based on this latest HEAD; the new exact-SHA pair must pass before Patch 96 is accepted.


## Live repository reconciliation — December 26, 2026, 17:08 CET

### Confirmed branch state and ancestry

Live branch \`test/reliability-patches\` is at \`8189e234dbef31a7299d08777bf887a8be2f5915\`, parent \`381bf07...\`. Its ancestry includes \`5bd50e4...\`, \`e82c550...\`, \`6079937...\`, accepted package/engine work \`228dcff...\`, the management coordinator work at \`b3dbc971...\`, and cancellation-policy commit \`b17a3a70...\`. No branch reset, snapshot replacement, or cherry-pick-only rebuild was observed. The local Chat-on-Steroids current directory is not a Git checkout; repository truth is read from the live GitHub branch.

### Vulkan execution-host failure history

- Initial job-scoped Vulkan host extraction: \`dbd703da250bba79cab07f7bdcf63b09d75b8713\`.
- Reliability #51967046161: portable ASan/UBSan job \`160673110080\` passed. Windows x64 job \`160673110468\` failed in the step named “Run ATL module and CComObject lifetime smoke test”; the log shows compile errors in \`VulkanExecutionHost.h\`, not a runtime ATL assertion. The callback lambda attempted to construct \`CancellationToken\` from the chunk runner's \`const std::atomic<bool>&\`, but the token constructor correctly requires a mutable atomic reference. The same lambda's generic \`auto&& onLine\` did not match the process service's \`VulkanEngineProcess::LineHandler\` callable contract, producing C2064.
- Build Examples #51967046125: Release x64 job \`160673110826\` failed in “Build WhisperDesktop and main examples” with the same C2440 const-atomic conversion and C2064 process callback mismatch. Engine CLI builds and packaging were skipped after the application build failed.
- Confirmed correction: \`abc56c3db9e3c4b77011d3bd076d56ee88b4dcb5\` changes the chunk callback to accept the exact \`VulkanEngineProcess::LineHandler const&\` and forwards the original job \`CancellationToken\` instead of reconstructing it from the const atomic. This preserves const-correct cancellation semantics; no \`const_cast\` and no weakened cancellation behavior.
- Next Patch 96 issue: \`6079937...\` included the cross-platform ComLight \`iMediaFoundation.cl.h\` from the Windows host header, conflicting with the Windows interface declarations used by ATL. \`5bd50e4...\` removed Whisper interface declarations from the WTL-free host contract and keeps the adapter conversion in \`TranscribeDlg\`.
- Next test correction: Reliability #51971514566 failed the WAV round-trip assertion because it expected exact -1.0 after PCM16 conversion; the established quantizer maps -1.0 to -32767/32768. Commit \`8189e234...\` corrects the test tolerance without changing conversion behavior.

### Current exact-SHA validation status at this checkpoint

- Reliability #51972000381 is running on exact event SHA \`8189e234...\`. Its portable ASan/UBSan job \`160688812319\` passed; Windows job \`160688812731\` was still building the isolated transcribe.cpp Vulkan CLI at last inspection.
- Build Examples #51972000441 is running on \`8189e234...\`; Release x64 job \`160688812071\` had built the app and classic whisper.cpp Vulkan engine and was building transcribe.cpp GGUF Vulkan. No failed steps at last inspection.
- Do not mark Patch 96 accepted until both workflows finish successfully on the same exact cumulative SHA and individual job logs are inspected. #51971514566 is a failure, not a pass; #51971514631 was still running at last inspection.
- Older successful baseline: Reliability #51969143729 and Build Examples #51969143669 passed exact SHA \`228dcff...\`. This closes SubRipWords (including the real leading-tab regression \`db569e8...\`), Patch 94/95, and the strict package gate. Artifact \`17920342960\` was inspected and contains \`WhisperDesktop.exe\`, \`Whisper.dll\`, classic Vulkan CLI, GGUF Vulkan CLI, \`silero_vad.onnx\`, and \`engines.manifest\`; it excludes Whisper model weights and CrispASR. Manifest executable hashes and ZIP checksums matched. No real GPU/audio hardware smoke test was performed.
- Coordinator work at \`b3dbc971...\` passed Reliability #51962417543 and Build Examples #51962417558; cancellation-policy commit \`b17a3a7...\` passed Reliability #51963472651 and Build Examples #51963472636. Both commits remain ancestors of live HEAD.

### Cumulative-build safeguards — correction required and now applied

Both workflows use \`actions/checkout@v7\` with \`ref: \${{ github.sha }}\` and \`fetch-depth: 0\`; Build Examples builds the checked-out complete commit. Neither workflow has a concurrency cancellation group, so later pushes do not supersede useful active/pending runs. Build Examples also has an explicit checkout SHA assertion.

A separate Reliability integrity defect was found: when Patch 88's committed artifact differed from the generated patch, the old repair handler stashed and rebased the main \`GITHUB_WORKSPACE\` checkout onto the latest branch. That made \`github.sha\`/run metadata differ from the actual source tree later used for replay and parity. This workflow commit keeps the event checkout pinned, verifies it against \`GITHUB_SHA\`, repairs Patch 88 in a detached isolated worktree based on the latest branch tip, retries push races, then applies the patch generated from the original event SHA to the clean replay base. It verifies the primary checkout still equals the event SHA before replay continues. The sanitizer job also asserts its checkout SHA. The branch repair commit, if needed, remains an ordinary descendant commit; it does not rewrite or omit earlier history.

The corrected workflow is being introduced as a descendant of \`8189e234...\`; its exact-SHA paired validation is required. The in-progress #519720 Reliability run uses the previous workflow implementation and must be inspected for whether it entered the old rebase repair path before counting it as exact-source evidence.

### Remaining implementation work

Patch 96 currently splits Vulkan responsibilities across:
- \`VulkanAudioPreparation\`: WTL-free VAD planning and packed-audio ownership.
- \`VulkanAudioInputHost\`: WTL-free (no WTL/Whisper interface) temporary directory, PCM/Media Foundation WAV writing and WAV sample loading.
- \`VulkanExecutionHost\`: process/chunk execution, model release/restore callbacks and resumable chunk workspace lease.
- \`VulkanEngineProcess\` / \`VulkanProcessOutput\`: child process execution/output parsing.
- \`TranscribeDlg::transcribeVulkan\`: still owns the overall Vulkan orchestration, temporary audio workspace lifetime, GGUF list/model alias, CLI option selection, mapping/review of output cues, built-in audio verification, review publication and transcript serialization.

The next safe ownership slice is to move the temporary audio workspace into the job-scoped \`VulkanExecutionHost\` (whose lifetime already spans the full \`TranscriptionJobRunner\` job), with ATL tests proving cleanup on success, cancellation and failure. Then extract WTL-free Vulkan output review/remapping behind explicit verification/review service callbacks. Do not claim the execution host is complete until dialog-owned orchestration and review are removed. 92C headless startup remains blocked.

### Product constraints and pending hardware validation

Preserve exactly the built-in Whisper, classic whisper.cpp Vulkan and transcribe.cpp/GGUF Vulkan bundled engines; no Whisper \`.bin\`/\`.gguf\` weights, no CrispASR or other third-party transcription engine; bundle Silero VAD ONNX. Keep future modular on-demand engine management, selective CUDA dependency discovery/loading, product version 1.0.0 on master, English UI, Persian RTL fixes, no Rust migration. CUDA discovery and real RTX 3050 Ti GPU/audio smoke tests remain pending.


## Latest live checkpoint — December 26, 2026, 17:17 CET

HEAD `8189e234dbef31a7299d08777bf887a8be2f5915` (parent `381bf07...`) retains the full coordinator, cancellation-policy, SubRipWords and Vulkan Patch 94/95/96 ancestry. No reset or snapshot replacement.

**Patch 96 exact-SHA pair passed:** Reliability #51972000381 (ASan/UBSan job #160688812319; Windows x64 job #160688812731) and Build Examples #51972000441 (Release x64 job #160688812071). Reliability replayed Patches 94, 95 and 96 cumulatively and passed ATL/Stage 3 tests. Build Examples built the app and both Vulkan CLIs and packaged the approved files.

Artifact #17921124592 was downloaded and inspected. Its 15-entry nested `WhisperDesktop.zip` contains the built-in app, classic Vulkan CLI, GGUF Vulkan CLI, Silero VAD ONNX and WHEM v1 manifest. Manifest hashes match the actual CLI bytes; Silero hash matches the pinned model; embedded ZIP checksums match. No Whisper weights, CrispASR executable or unapproved ONNX model appears. This is not GPU/audio hardware validation.

Both workflows check out exact `${{ github.sha }}` with full history; neither has a concurrency cancellation group. Reliability repairs Patch 88 in an isolated worktree while keeping the event checkout pinned, then replays the event-SHA patch stack and verifies source parity. Build Examples builds the complete triggering commit.

SubRipWords is already formally accepted (real leading-tab regression included). Patch 94/95/96 are now accepted at this SHA. Next milestone: extract Vulkan suspect detection, audio verification, review/report persistence and transcript publication behind a WTL-free coordinator and explicit services. 92C remains blocked until the execution host is genuinely WTL-independent. CUDA selective dependency discovery, Explorer drag/drop manual test and real GPU/audio smoke tests remain pending.


## GitHub-direct reconciliation and Vulkan failure-classification checkpoint — December 26, 2026

### Live branch and workflow evidence

The authoritative live branch is `test/reliability-patches` at `45c83564fc397bbe983283e1c1cec84f72023681`, parent `7c2e5676e9058d849cdbab4b3137508032a086c1`. A GitHub compare confirms that the only change in `45c83564` relative to `7c2e5676` is the canonical Patch 88 artifact (`patches/88-builtin-directcompute-readiness-evidence.patch`, 723 additions); it does not change application source. The four handoff files were behind this live checkpoint and are being reconciled by this entry.

The current GitHub source contains `VulkanOutputCoordinator.h` and `VulkanOutputReview.h`. It does **not** contain `VulkanJobExecutor.h`; do not treat the uncommitted local draft as branch source or revive the rejected duplicate transcript-result coordinator. The dialog still calls the existing output coordinator and retains UI-owned callbacks for built-in verification, review and staged transcript writing. 92C remains blocked until the execution host is genuinely WTL-independent.

Latest relevant Actions evidence before this source fix:
- Reliability #51984424038 on `7c2e5676`: failed Windows ATL compile in `Tools/AtlModuleTests/AtlModuleTests.cpp` at lines 1713 and 1716 (C2664: `TempDirectory::file(const wchar_t*)` received a `std::wstring`). Portable ASan/UBSan job #160728109184 passed; Windows job #160728108868 failed. This is a test-source compile failure; ATL runtime tests did not execute.
- Build Examples #51984424006 on the same SHA: passed.
- Reliability #51983816585 failed source parity in `EngineManifestTests.cpp`; Build Examples #51983816541 passed.
- Reliability #51983201120 failed Patch 97 generation because `VulkanAudioVerificationHost.h` was absent from both compared trees; Build Examples #51983201156 passed.
- Reliability #51982195458 failed because generated Patch 91 was corrupt at line 63 and could not apply to the clean post-Patch-90 worktree; Build Examples #51982195428 passed.
These are historical outcomes and are not validation of the current commit.

### Corrected Vulkan process failure classification

In the existing `VulkanOutputCoordinator::run`, process launch/runner status and child exit code were not checked before repeat detection and the output-read fallback path. As a result, a process failure could be represented as `UseBuiltin`, masking an operational failure as an ordinary engine fallback. The coordinator now classifies:
- `processCode == S_FALSE` without cancellation as callback/runner abort and returns `E_ABORT`;
- a failed process HRESULT as that failure HRESULT;
- any other non-success process status or nonzero child exit as `E_FAIL`;
- only after successful process completion does it evaluate repeat/missing-output and review policy.

ATL integration coverage now exercises launch failure, callback abort without cancellation, and nonzero child exit. Each case asserts a failed disposition and confirms the transcript writer is not called. This change does not alter the existing policy for successfully executed Vulkan processes whose output is missing/invalid, nor cancellation handling.

### Still-open execution-host correctness work

The separate `VulkanChunkRunner` audit remains important: it currently returns `S_FALSE` for several operational failures (fingerprint, workspace, WAV-slice, process, GGUF protocol, SRT parse, checkpoint/journal, allocation and unexpected exceptions). Those must be separated into true unsupported-plan outcomes versus failing HRESULTs before chunk failures can be safely interpreted as fallback. The existing output coordinator's chunk `S_FALSE` path must remain limited to explicitly approved unsupported cases. Next implementation slice: correct chunk-runner HRESULT classification with focused ATL tests, then integrate a WTL-free job-scoped executor around the existing output coordinator rather than duplicating it.

Validation for the new process-classification change is pending the exact-SHA Reliability and Build Examples runs. Do not mark this patch accepted until both workflows complete successfully on the same commit SHA and the Windows ATL job passes. No local branch or checkout was created; all repository work is being performed against GitHub's live branch.


## Follow-up correction — ATL test path construction — December 26, 2026

The new Reliability run for process-failure classification exposed an existing Windows ATL compile error inherited from the preceding source: two `TempDirectory::file(const wchar_t*)` calls passed concatenated `std::wstring` values instead of C-string pointers. The test now builds named `std::wstring` values first and passes their `.c_str()` pointers. This is a test-only compile correction; no production path or output behavior changes. The first process-classification commit remains unaccepted until a new exact-SHA Reliability + Build Examples pair passes. The earlier failed run #51984424038 and its successful portable job remain recorded.


## Vulkan chunk-runner error classification — December 26, 2026

The long-recording runner previously returned `S_FALSE` for both legitimate non-chunkable input and operational failures. This conflated unsupported capability with fingerprint, workspace, WAV-slice, child-process, malformed-output, checkpoint/journal, allocation and unexpected failures, allowing `EngineExecutionCoordinator` to treat them as eligible built-in fallback. The runner now reserves `S_FALSE` for audio that does not require chunking or a plan that is genuinely not safely chunkable. Operational failures return their underlying HRESULT where available; callback abort without cancellation returns `E_ABORT`; nonzero process exit returns `E_FAIL`; malformed/incomplete result data returns `ERROR_INVALID_DATA`; allocation failure returns `E_OUTOFMEMORY`. Cancellation remains a successful stopped result and retains resumable checkpoints.

ATL lifecycle coverage now expects failing HRESULTs for nonzero child exit and malformed SRT, and adds launch-failure and callback-abort cases. Existing successful chunk/resume, cancellation and GGUF batch coverage remains. The change is pending exact-SHA Windows ATL, portable ASan/UBSan and Build Examples validation; do not mark it accepted before both workflows pass on the same SHA.


## ATL path correction follow-through — December 26, 2026

A review of the follow-up commit found that the first ATL test fix had corrected the final-output path expression but had missed the second `TempDirectory::file` call for the intermediate output path. Both calls in `testVulkanOutputCoordinatorIntegration` now pass named `std::wstring::c_str()` values. The earlier #51991155958 run failed on the original two expressions; the exact-SHA validation of the corrected pair is pending. This follow-through is included before accepting either process-classification or chunk-runner changes.


## Final ATL test-path correction — December 26, 2026

The Windows compile of the intermediate commit exposed that the automated path replacement had also touched the similarly named `request.outputPath` in `testVulkanExecutionHost`, where `jobId` is not in scope. That unrelated test line is restored to its original fixed filename (`execution-host-output.srt`). The two dynamic paths in `testVulkanOutputCoordinatorIntegration` now both use local `std::wstring` values and `.c_str()`. The previous #51991295351 and #51991421110 Windows ATL compile attempts are failures from intermediate commits, not validation of this corrected source. The exact current-head run must be inspected for a clean ATL compile and runtime pass.


## Patch 99 replay-stack repair — December 26, 2026

Reliability #51991503021 on commit `88690cbb74904e8e499ffee36e0ab4e616799d44` reached the source-parity step and failed because the branch's `VulkanChunkRunner.h` included the new HRESULT classification, but the workflow replay stopped after Patch 98. The clean post-Patch-98 worktree therefore retained the old combined `WavChunk::inspect` condition at line 137 while the event checkout had the separated HRESULT/configuration checks. This is a confirmed cumulative patch-stack omission, not a C++ compiler or runtime verdict.

A Patch 99 manifest now names `Examples/WhisperDesktop/VulkanChunkRunner.h`, and the Reliability workflow generates the exact Patch 99 diff from the post-Patch-98 clean worktree against the pinned event SHA, applies it, and only then performs source parity. `patches/expected-files.txt` already contains this path. The earlier coordinator and ATL test changes are generated by Patch 98's existing manifest, which already covers `VulkanOutputCoordinator.h` and `AtlModuleTests.cpp`.

Intermediate run outcomes remain failures and are not counted as validation: #51991155958 failed ATL compilation on the first path edit; #51991295351 failed ATL compilation after an incomplete/mis-targeted test-path correction; #51991421110 and #51991503021 failed source parity because Patch 99 was absent. The current event checkout has both dynamic paths in `testVulkanOutputCoordinatorIntegration` using named `std::wstring` values and `.c_str()`, while `testVulkanExecutionHost` retains its original fixed filename. Exact-head Reliability and Build Examples validation is pending after Patch 99 replay is added.


## Cancellation-aware Vulkan audio I/O and output durability — December 26, 2026

The next source-backed correctness slice adds the existing job `CancellationToken` to PCM-to-WAV writing and WAV reload. Both paths check cancellation before work, between bounded 65,536-sample chunks and after the final progress callback. The WAV reader clears partial PCM on cancellation. Media Foundation source-reader conversion also checks the token inside its per-sample chunk loop, not only between source-reader calls. The output-review service now supports a token-aware WAV loader while retaining the legacy callback for existing non-job callers; the token is forwarded through `VulkanOutputCoordinator`, and cancellation during reload exits before built-in verification, review publication or audit persistence. Existing PCM reuse remains unchanged and avoids a WAV reload.

`OutputTransaction::publishTranscript` now propagates the flush failure before attempting the atomic move. Its flush boundary is injectable through a narrow templated method so ATL coverage can force a flush failure deterministically and assert the previous destination remains untouched. New ATL cases exercise cancellation during PCM WAV write, WAV reload, Media Foundation source-reader conversion and output-review reload, plus transaction flush failure. The previous behavior for missing/unreadable non-cancelled audit audio remains an audit note and the existing repeat fallback decision.

This is a focused lifecycle hardening milestone, not completion of the WTL-independent Vulkan execution-host extraction. The next implementation slice remains the job-scoped executor/service context that moves orchestration and service ownership out of `TranscribeDlg`. Validation is pending exact-SHA Windows ATL, portable ASan/UBSan and Release x64 Build Examples runs with Patch 100 replay and source parity.


## Patch 101 test-fixture correction — December 26, 2026

Review of Patch 100's new Media Foundation mid-stream cancellation test found that it reused the source reader after the preceding successful full conversion had consumed that reader to end-of-stream. The cancellation callback therefore would not run on the reused reader. Patch 101 creates a fresh `IMFSourceReader` from the same deterministic test WAV before requesting cancellation on the first progress callback. The production implementation is unchanged; the assertion still requires cancellation during conversion and remains strict. Patch 100's exact-SHA validation is retained as a separate historical run; Patch 101's cumulative Reliability and Build Examples validation is pending.


## Patch 102 ATL Close contract correction — December 26, 2026

The first Patch 100 validation pair exposed a compile-time API mismatch: ATL `CAtlFile::Close()` returns `void`, not `HRESULT`. The output transaction now propagates the actual `Flush()` HRESULT before closing and attempting the atomic move; it no longer assigns or tests a nonexistent close result. The deterministic injected-flush test remains unchanged and still asserts that a failed flush cannot replace the existing destination.

Exact failures preserved: Build Examples #51993335600 failed compiling `OutputTransaction.h(50,20)` with MSVC C2440 (void cannot convert to HRESULT). Reliability #51993335571 passed its portable ASan/UBSan job, then failed the ATL module compile at the same line before ATL runtime tests. These are resolved source/API compile failures, not test assertion failures. Patch 101 separately corrected the source-reader cancellation test fixture to use a fresh IMF source reader after the preceding full-read test consumed its first reader. GitHub Actions bot commit `ace4bdc9bb13fe2cd313661ddceda57a3a89d7cb` canonicalized only the Patch 88 artifact while the fix was being prepared; it was preserved as the parent of this follow-up, with no history rewrite or force-push. Validation on the resulting Patch 102 cumulative SHA is pending.


## Patch 103 cumulative replay correction — December 26, 2026

Reliability #51993794306 passed its portable ASan/UBSan job (15 steps) but failed the Windows clean-source preparation stage before compilation. Its log shows the Patch 101 generator refused an empty candidate. This is a replay-manifest overlap, not a C++ or test failure: the mid-stream source-reader fixture change is in `Tools/AtlModuleTests/AtlModuleTests.cpp`, which is already replayed by the canonical Patch 88 manifest. The Patch 100 generation report confirms the six Patch 100 marker paths already covered by Patch 88 are unchanged relative to the post-Patch-99 tree; only `OutputTransaction.h` requires a later patch. Therefore the separate Patch 101 step and marker were redundant and have been removed. The Patch 102 `CAtlFile::Close()` correction is also in `OutputTransaction.h`, so it is folded into the generated Patch 100 diff rather than generating a second patch against a file already changed by Patch 100. Patch 100's marker now names only `OutputTransaction.h`; the WAV I/O, review, dialog wiring and ATL test changes remain carried by canonical Patch 88. No tests were weakened or removed. Exact-SHA validation after this replay-stack correction is pending.


## Cancellation-aware review loader guard correction — December 26, 2026

Reliability #51994257760 passed its portable ASan/UBSan job and all earlier Windows preparation/DTW steps, then the ATL runtime suite failed three assertions in the new cancellation-during-WAV-reload case. Root cause: `VulkanOutputReview::run` still guarded WAV reload solely on the legacy `loadWavSamples` callback being present. Production and the new test now supply `loadWavSamplesWithCancellation` instead, so the guard skipped the new callback, left the result uncancelled and proceeded to the skipped-audio review path. The guard now accepts either the token-aware callback or the legacy callback; dispatch still prefers the token-aware path. The existing assertions remain unchanged and now exercise the intended mid-load cancellation. This header is already part of canonical Patch 88 coverage, so no extra patch replay step is added. Exact-SHA validation of the correction is pending.


## Current GitHub checkpoint — December 26, 2026

Live branch HEAD: `17147ba535794e2e786f98e08440a1ca1a584f66` (parent `599c2d12a7996a2a96de2fc741bae149b3c3a643`). All work in this checkpoint was performed directly against GitHub; no local branch or exported snapshot was used.

The job-scoped Vulkan execution path now includes `VulkanJobExecutor.h` and `VulkanJobServices.h`, reusing the existing `VulkanOutputCoordinator`, `VulkanOutputReview`, `VulkanExecutionHost`, `VulkanAudioPreparation`, `EngineExecutionCoordinator`, `JobCoordinator`, `TranscriptionJobRunner` and `OutputTransaction`. Do not create a duplicate transcript-result coordinator.

Per-job cancellation ownership is now explicit:
- `JobCoordinator::beginJob()` allocates a shared cancellation flag for each accepted job and returns a token retaining that exact state.
- `EngineExecutionContext` and `VulkanJobServices` receive/store `CancellationToken` by value; the dialog-owned `TranscribeArgs::cancelRequested` flag and external-flag `beginJob` argument have been removed.
- A token from a completed job cannot accidentally observe or mutate a later job's cancellation state. Copy/move semantics preserve the shared owner; allocation failure returns an empty job handle.
- No `const_cast`, raw cancellation-flag accessor or weakened cancellation behavior was introduced.

Relevant implementation ancestry includes `90df654bd104148a7cc58a73a00951e82dcaa11f` (built-in output through job-owned writer), `d57ef9c11f005b35625323da599280be6d23a6fd` (remove dialog-owned built-in host interfaces), `4dfefd94c00beeb3d044c7e8e78e357b557cc6ba` (unify job-scoped transcript writers), `4aa5f5b5304c0ac9d32dddb486a692e85ec2e20d` (per-job cancellation state), `7ddb1e1a972da19d36b6bc9ce8b8944cd3934f4a` (inject token into job services), `564a41194ca4f82c791e670c3c76f2166df2a7d9` (remove dialog-owned cancellation flag), `ae80447a571133959ca0186eded09ac8425b77d5` (token-isolation tests), `0d971a6574c7992e8737cdabd9dbda2121d0cb8a` (token ownership/copy-move hardening), `599c2d12a7996a2a96de2fc741bae149b3c3a643` (allocation-failure handling), and `17147ba535794e2e786f98e08440a1ca1a584f66` (ATL test namespace correction).

### Exact-SHA validation

- Reliability #52007578256: **success** on `17147ba535794e2e786f98e08440a1ca1a584f66`. Both jobs passed: portable ASan/UBSan and Windows x64 preparation/ATL smoke test. The Windows job passed clean-source cumulative patch replay, exact source parity, the ATL/CComObject test, application build, both Vulkan CLI builds and source/binary uploads.
- Build Examples #52007578215: **success** on the same exact SHA. Release x64 app, classic whisper.cpp Vulkan, transcribe.cpp/GGUF Vulkan, package verification and artifact uploads all passed.
- These are the current paired pass. Earlier failed runs remain historical failures and are not relabeled as passes.

### Release package evidence

Build Examples artifacts:
- `WhisperDesktop-release-x64`: artifact 17936151224, 39,732,498 bytes.
- `WhisperDesktop-x64`: artifact 17935548028, 39,587,691 bytes.
- `main-x64`: artifact 17934874969, 502,158 bytes.

The downloaded `WhisperDesktop-release-x64` artifact was inspected. Its `WhisperDesktop.zip` contains the built-in app/DLL, `vulkan/whisper-cli.exe`, `gguf-vulkan/transcribe-cli.exe`, ONNX Runtime, `silero_vad.onnx`, licences/notices and `engines.manifest`. No `.bin`/ `.gguf` model weights, CrispASR or Parakeet files are present. Both engine-manifest hashes match the actual packaged executables:
- `vulkan/whisper-cli.exe`: `0532c65431adeae8313efd1578996f21e4a68250e89f9bf80078090b4a134421`.
- `gguf-vulkan/transcribe-cli.exe`: `d8611b5e037f4d939f86b1224def2a34592af3fc1c1a3f5c69280fcb5001a02e`.
- Silero VAD v6.2.1: `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`, matching `.github/upstream-sources.json`.

Embedded `SHA256SUMS.txt` matches both nested ZIPs:
- `WhisperDesktop.zip`: `cf1481e75ae9b80771f78491f94dc436b169007d9fa9c845e9115358f533e6e7`.
- `main.zip`: `121785538d8b743356a86d23592eb1f538536a1449f355188f8455683ca68649`.

The Release workflow verifies resource version `1.0.0.0` and rejects `1.11.0.0`; that check passed. Package/CI evidence does not establish physical GPU inference or real-audio transcription quality.

### Failed-run diagnosis and corrections

The recent failures were investigated from job logs. They fall into resolved source/test/replay categories:

- ATL include/link integration: #51997382781 exposed an `iContext` class/struct redefinition, cascading COM interface errors and a missing `iModel.h` include path. #51999704753/#51999998607 exposed the missing `detectSileroSpeech` link implementation in the ATL test target. The test target/include and implementation wiring were corrected; the current ATL executable builds and runs successfully.
- Executor/test API drift: #51999704753 also exposed assigning the void-returning ATL `CAtlFile::Close()` to an HRESULT and an undeclared VAD sample-rate name. Later fixes use the actual `Flush()` HRESULT and the correct audio-rate symbol.
- Dialog callback extraction drift: #52000317310, #52001054099, #52004105829, #52004389208, #52005383592 and #52005424575 exposed intermediate static/member declaration mismatches, stale callback signatures, wrong `transcribeVulkan` argument counts, and old transcript-writer call sites after moving writers behind job services. Follow-up commits corrected declarations, callback routing and job-owned writer integration.
- Execution-gate fixture: #52002219469 and #52002323537 each reached the ATL runtime suite and failed one assertion because the synthetic successful `VulkanExecutionResult` retained its default invalid `outputCode`. The success fixture now explicitly sets `outputCode = S_OK`; the failure-path assertions remain intact.
- Patch replay manifest: #52002792794 and #52002934060 failed exact source parity because `VulkanTranscriptWriter.h` was changed in the branch but absent from `patches/expected-files.txt`. The manifest was corrected; current #52007578256 passed replay and exact source parity.
- Writer-service test drift: #52003328862 failed ATL compilation because the test still called the removed `setTranscriptWriter` method. The test now uses the job-owned transcript-file service and exercises actual serialization.
- Per-job cancellation API migration: #52006610292, #52006688007 and #52006777592 had old tests/call sites still passing external atomic flags to `beginJob` or `EngineExecutionContext`. They were migrated to job-returned tokens; portable sanitizer and ATL tests pass on the current SHA.
- Patch 106 source parity: #52006900146 failed because the changed `BuiltinWhisperHostServices.h` contract text was not represented in the patch marker. The marker was updated; current exact-SHA replay/parity passed.
- Namespace qualification: #52007222558 and #52007432407 failed ATL compilation because the test used `CancellationToken` without `WhisperDesktop::`. Fixed in `17147ba`; current ATL test passes.

These failed runs are preserved as failures. Their corrected descendants are validated by the paired pass above.

### Remaining work and hard block

This checkpoint does **not** complete the overhaul. The next substantial slice is to remove remaining orchestration/service ownership from `TranscribeDlg`: its `transcribe()` path still owns engine callback wiring and reads dialog/app state, while `transcribeVulkan()` still assembles the request from `appState`/`transcribeArgs`. Move the request/result boundary and concrete model/session, event-sink, audio-reader, review and staging-writer adapters into a job-scoped host with explicit ownership. Preserve the existing management coordinator, output coordinator, output transaction and all cancellation/fallback invariants. No duplicate result coordinator.

92C headless startup remains **blocked** until the execution host and every service it invokes can run without constructing `TranscribeDlg`, accessing WTL controls/dialog-owned state, or invoking dialog-capturing callbacks. CUDA folder discovery/dependency-closure loading, Explorer drag/drop manual test, and physical GPU/real-audio validation remain pending.


## Reconciled GitHub validation checkpoint — December 26, 2026 (22:42 CET)

- Live branch HEAD at this checkpoint: `cac2ad9628022aabd2c469d56e13979d546d38b3`. The immediately preceding implementation checkpoint is `17147ba535794e2e786f98e08440a1ca1a584f66`; `cac2ad9` changes only these four handoff documents.
- Exact-HEAD Reliability run #52009637150: completed **success**. Windows preparation/build/ATL job #160808737032 passed; portable ASan/UBSan job #160808737280 passed.
- Exact-HEAD Build Examples run #52009637206: completed **success**. Release x64 job #160808737521 passed.
- Reliability artifacts: source #17936687445, test x64 #17936349168, Patch 88 preparation evidence #17936077949. Release artifacts: #17937260004 (39,732,640 bytes), #17937165123 (39,587,687 bytes), #17936891147 (502,158 bytes). The exact-HEAD Release job passed its packaging/verification steps; the previously downloaded and independently inspected package evidence is from the code-identical implementation parent `17147ba` (the `cac2ad9` delta is documentation-only). Do not imply that the new artifact #17937260004 itself has been downloaded and inspected unless that separate inspection is completed.

### Failures found and disposition before this paired pass

The historical failures were real and were not test flakiness. Their causes and corrections are:

- #52006610292, #52006688007, #52006777592: portable tests still passed an external `std::atomic<bool>&` to the new no-argument `JobCoordinator::beginJob()` and passed atomics to `EngineExecutionContext`. The implementation had moved to per-job `CancellationToken` ownership but tests had not. The test call sites were migrated and stale-token isolation assertions added; the portable sanitizer job passed on the corrected descendant.
- #52006688039 and #52006610273: Release build failed on stale transcript writer helper calls (`writeTextFile`, `writeSubRip`, `writeSubRipWords`, `writeWebVTT`) after writer ownership moved into job services. Those call sites/declarations were corrected in the subsequent writer-service integration; later Release builds passed.
- #52006900146: Patch 106 clean-source replay failed exact source parity because `BuiltinWhisperHostServices.h` had a changed WTL-independence contract comment absent from the patch marker. The Patch 106 marker was updated; subsequent exact replay/source-parity validation passed.
- #52007222558 and #52007432407: ATL test compilation failed with MSVC C3861 because two test fixtures used unqualified `CancellationToken`. Commit `17147ba535794e2e786f98e08440a1ca1a584f66` qualifies both as `WhisperDesktop::CancellationToken`; the later ATL smoke test passed.
- Earlier callback/static-member and constructor signature failures, ATL include/link failures, invalid success-fixture output status, stale writer test API, and missing replay-manifest entries remain documented in the historical tables above. The exact-HEAD Reliability job passed the cumulative replay, source parity, portable sanitizer and ATL stages; the exact-HEAD Release job passed.

No new workflow was started to investigate these failures: the existing exact-HEAD paired runs were inspected and both were already complete and green. Historical failed runs remain failed in GitHub and in this record; they are not erased or relabelled.

### Current engineering boundary

The per-job cancellation-state migration is validated. The overhaul itself is still **in progress**. Remaining substantive work is the WTL-independent execution-host extraction: move engine request construction, callback wiring and result mapping out of `TranscribeDlg::transcribe()`/`transcribeVulkan()`, and move the remaining model/session, event, audio-reader, review and staging-writer adapters into the job-scoped host. Reuse the existing `VulkanOutputCoordinator`, `VulkanOutputReview`, `VulkanJobExecutor`, `VulkanJobServices`, `TranscriptionJobRunner` and `OutputTransaction`; do not add a duplicate result coordinator.

92C remains blocked until the complete invoked service graph is demonstrably independent of `TranscribeDlg`, WTL controls, dialog-owned state and dialog-capturing callbacks. CI success is not physical GPU inference or real-audio validation. CUDA recursive discovery/selective dependency loading and manual Explorer/GPU/audio checks remain pending.

## Live checkpoint — 2026-12-26 — Patch 88 safety and EngineJobHost

### Repository truth
- Repository: soul7hu/WhisperDesktop; branch: test/reliability-patches.
- Source checkpoint before this documentation-only commit: 3e741c50458652fe44d5e87f77692c7c0ef10be5.
- This checkpoint supersedes the older 22:42 status where TranscribeDlg::transcribe still owned request/callback construction.
- Relevant source commits:
  - 5cd02be8e4c972cdfd3991056945cd2cae88a340 — immutable engine execution configuration.
  - e055b1995f6ba14b66158ca4e0c466edf72a4305 — final output path and engine request preservation.
  - ea8b6b0645aafde4f9a6cea4c79d61235b546346 — Patch 88 branch-repair ancestry/hash guard.
  - 92898bb98bfbb7b574870f0992704a531ce512c9 — EngineJobHost vertical slice (contains the temporary stale-tail mistake described below).
  - 3e741c50458652fe44d5e87f77692c7c0ef10be5 — removes the stale result-mapping tail from TranscribeDlg::transcribe.
- Previous documentation-only duplicate checkpoint cleanup: 28c16d2f185ee00a615af1277ae47168e5017cdc.
- This addendum is documentation-only; check the branch tip after publishing it.

### Patch 88 branch-repair safety
- Added scripts/patch88_repair_guard.py and scripts/test_patch88_repair_guard.py.
- .github/workflows/reliability-test.yml runs the guard self-tests after verifying the exact event SHA.
- Before branch repair, the helper requires the event SHA to be an ancestor of the fetched repair-worktree branch tip, compares exact Patch 01–87 filename sets, and compares SHA-256 for every numbered base patch.
- Exit 0 means safe; exit 2 means unsafe and causes branch repair to be skipped with JSON/text evidence; exit 1 is an operational error.
- A safe skip does not alter event-SHA replay: the event-generated Patch 88 continues through normal replay/validation and no branch write is attempted.
- Synthetic tests cover safe descendant, base-patch hash mismatch, extra patch file, and unrelated/non-ancestor history.
- Guard test passed in Reliability runs #52015909973 and #52016835255; the latter also passed patch replay/source parity.

### EngineJobHost vertical slice
- Added WTL-free Examples/WhisperDesktop/EngineJobHost.h.
- IEngineJobServices exposes synchronous callbacks for built-in Whisper, Vulkan (classic and GGUF), legacy CrispASR compatibility, built-in fallback preparation, and planned-engine notification.
- EngineJobHost::run builds the request through buildEngineRequest, wires existing EngineExecutionCallbacks, calls EngineExecutionCoordinator::execute, and returns EngineJobResult with execution result, native code, cancellation state, and neutral diagnostic.
- TranscribeDlg declares private nested TranscribeDlg::EngineJobServicesAdapter; its definition delegates to existing transcribeBuiltin, transcribeVulkan, and transcribeCrispAsr methods. It preserves fallback audio reopen/owner refresh and planned-engine/fallback-stage notification.
- TranscribeDlg::transcribe now constructs the adapter and calls EngineJobHost::run. It no longer constructs EngineRequest, assembles EngineExecutionCallbacks, calls EngineExecutionCoordinator::execute directly, or owns coordinator result mapping.
- The adapter checks invocation job IDs and selected engine kinds. All service references are borrowed only for the synchronous run() call.
- Added testEngineJobHost() to Tools/PortableTests/ManagementLayerTests.cpp; registered the new header in the Visual Studio project/filter, patches/expected-files.txt, and Patch 106 manifest.
- CrispASR remains a legacy compatibility callback only; it is not bundled and this change does not alter the approved three-engine bundle policy.

### Temporary failure and correction
- Intermediate commit 92898bb98bfbb7b574870f0992704a531ce512c9 left part of the old result-mapping block after the new EngineJobHost::run return. The automated replacement stopped at the first matching return inside the old rejection branch rather than the final return.
- Release run #52016713516 and Reliability run #52016713517 failed at the Windows application compile with cascading C2059, C2143, and C2447 syntax errors in TranscribeDlg.cpp lines 3538–3558.
- Root cause was the stale old block after the new function return, not the EngineJobHost interface or portable tests.
- Commit 3e741c50458652fe44d5e87f77692c7c0ef10be5 removed the entire stale tail; a source sanity check confirmed no engineResult, enginePlan, or EngineExecutionCallbacks remain in TranscribeDlg::transcribe.
- The portable sanitizer job on the intermediate commit passed; the failure was in WTL application compilation.
- Do not treat the two intermediate-run failures as unresolved on the current branch. The corrected commit has fresh validation runs below.

### Verification and live runs at checkpoint time
| Run | Commit | Workflow | Observed state |
|---|---|---|---|
| #52014899985 | 5cd02be8 | Reliability | Success |
| #52014899988 | 5cd02be8 | Build Examples Release | Success |
| #52014978583 | e055b199 | Reliability | Success |
| #52014978547 | e055b199 | Build Examples Release | Success |
| #52015909973 | ea8b6b0 | Reliability | Success; all jobs green, portable ASan/UBSan 15/15 |
| #52015909959 | ea8b6b0 | Build Examples Release | Success; all 22 steps green |
| #52016713516 | 92898bb | Build Examples Release | Failed; stale dialog mapping errors described above |
| #52016713517 | 92898bb | Reliability | Failed; same stale dialog mapping errors |
| #52016835250 | 3e741c5 | Build Examples Release | Success; all 22 steps green, including main app, Classic Vulkan, transcribe.cpp GGUF Vulkan and release ZIP verification |
| #52016835255 | 3e741c5 | Reliability | Success; both jobs green, portable ASan/UBSan 15/15, Windows app/ATL/optional-engine checks green |

- EngineJobHost portable fake-service tests passed under ASan/UBSan.
- Corrected source commit 3e741c50458652fe44d5e87f77692c7c0ef10be5 passed the complete exact-head Reliability run #52016835255 and complete Release/package run #52016835250.
- Guard-commit runs #52015909973 and #52015909959 also completed successfully. The only recent failures are the pinned intermediate 92898bb runs, already corrected in 3e741c50.
- Re-fetch the live branch tip before the next source commit; current documentation-only descendants do not change the verified source checkpoint.

### Current ownership boundary and next action
- EngineJobHost currently extracts engine request construction, callback wiring, coordinator dispatch, and neutral result mapping.
- TranscribeDlg::EngineJobServicesAdapter still borrows the dialog and existing reader/output/Vulkan/job-service objects. Existing backend methods remain unchanged.
- poolCallback still owns the model-session adapter, VulkanExecutionHost, VulkanJobServices, OutputTransaction, output file, review host interactions, and synchronous RunnerServices.
- EngineExecutionContext and VulkanJobServices still use the existing dialog-backed event sink. This slice does not close 92C.
- Read-only exact-source audit completed through GitHub compare; source at 3e741c50458652fe44d5e87f77692c7c0ef10be5 was identical to the branch at audit time. Current branch has only documentation-only descendants after that source checkpoint.
- Recommended next slice: add WTL-free TranscriptionJobHost.h to own OutputTransaction, the no-output CAtlFile, final-path snapshot, RunnerServices callback composition, and the synchronous TranscriptionJobRunner::run call. Keep a narrow TranscribeDlg::TranscriptionJobServicesAdapter for execute/outputUnits/staging-path/UI callbacks. Host entry takes JobCoordinator, job ID, CancellationToken, hasOutput, replaceExisting, finalPath and a borrowed service adapter; return RunnerResult.
- Preserve callback order and releaseResources exactly once, including jobId==0 and exceptions before Runner::run. Snapshot finalPath and notify the adapter before invoking Runner when hasOutput is true; this fixes the current early-cancel path where beginOutput never runs and releaseResources can otherwise restore an empty finalPath. Do not set final-path state for no-output jobs.
- Existing portable TranscriptionJobRunner tests already cover execute failure, cancellation during execute, publish failure, zero output units, no-output completion, audit warning, and exactly-once release. Add ATL host tests for pre-cancel/final-path preservation, beginOutput failure, execute failure cleanup, cancel before commit, real transcript publication, publish failure, audit warning, staging/audit cleanup and callback order.
- Keep AppStateVulkanModelSession, VulkanExecutionHost, VulkanJobServices, review host and EngineJobServicesAdapter outside this host for this slice. This extracts transaction/runner ownership only; 92C remains blocked until dialog-backed event sinks and callbacks are removed.
- Do not duplicate VulkanOutputCoordinator or create VulkanTranscriptResultHost.

- Keep the existing engine bundle, model-weight, CUDA, product-version, and GPU constraints unchanged.

### TranscriptionJobHost verification correction — 2026-12-26
- Patch 107 introduced Examples/WhisperDesktop/TranscriptionJobHost.h, its narrow dialog adapter, and ATL host lifecycle tests.
- First exact-head Reliability run #52019388096 (run number 816) replayed the patch set and source parity successfully; portable ASan/UBSan passed. The ATL executable compiled, then one assertion failed at Tools/AtlModuleTests/AtlModuleTests.cpp:502: position( "units" ) < position( "commit" ).
- This was a test expectation error, not a runner defect. TranscriptionJobRunner::run intentionally calls coordinator.beginCommit, emits the committing event and invokes onCommitBoundary before it calls outputUnits(). This preserves the serialized commit boundary and cancellation semantics. Do not reorder production runner callbacks to satisfy the incorrect test.
- Correct the test to assert position( "commit" ) < position( "units" ), retaining the remaining ordering checks (units before release, and commit before release).
- Windows Release build run #52019388105 for commit 101cc477cde9b6857dde8f2a0a1a4f483bb2ce59 was still in progress at last inspection; main app and classic Vulkan build steps had passed, GGUF Vulkan was running. Re-fetch before acting on that run.
- Patch 107's committed manifest lists six source paths and the workflow generates the actual diff from the exact post-Patch-106 worktree; the short committed .patch file is intentionally a path manifest, not generated hunk content.
- Corrected in commit 9656542958c7ba768ee5e95ad740737f8ec78fc7 (Tools/AtlModuleTests/AtlModuleTests.cpp and this handoff note). Fresh exact-head Reliability run #52020536369 (run number 817) and Release/package run #52020536299 (run number 437) were started; both were still in progress at the last inspection. Do not call Patch 107 verified until both complete successfully and the ATL executable has run.


## Patch 107 live validation and Release artifact — 2026-12-26
- Live branch tip at this note: 734c2b83a0521047177e8050a2315af664e24902. Its sole delta from implementation/test commit 9656542958c7ba768ee5e95ad740737f8ec78fc7 is this documentation file; GitHub compare confirms no source-file changes.
- Corrected callback-order test is in 9656542. The expected runner order is commit boundary before outputUnits(), followed by resource release. Do not change production runner ordering.
- Reliability run #52020536369 (run 817), event SHA 9656542958c7ba768ee5e95ad740737f8ec78fc7: portable ASan/UBSan job passed; patch replay/source parity, portable logic, DTW regressions, ATL/CComObject smoke test, shader compile/regeneration, embedded editor JS validation, main app and managed wrapper builds, and whisper.cpp Vulkan CLI build all passed. At the time of this note, the Windows job was still building the isolated transcribe.cpp Vulkan CLI (step 27, configured continue-on-error); final run status remains pending. Re-fetch before claiming Reliability green.
- Build Examples run #52020536299 (run 437), event SHA 9656542958c7ba768ee5e95ad740737f8ec78fc7: completed success. Main app, classic whisper.cpp Vulkan CLI, transcribe.cpp GGUF Vulkan CLI, binary collection, package verification and artifact upload all passed.
- Downloaded artifact ID 17940443989, name WhisperDesktop-release-x64-437.zip, 39,733,450 bytes. Independently inspected its nested WhisperDesktop.zip (15 entries) and main.zip (4 entries). The app archive contains exactly the three approved executables: WhisperDesktop.exe, vulkan/whisper-cli.exe, gguf-vulkan/transcribe-cli.exe. It contains only silero_vad.onnx as an ONNX model and no Whisper .bin/.gguf weights or CrispASR executable. The two CLI SHA-256 values match engines.manifest: classic 9863806be1e99803b5e6d790533836b37860b3defbf72a3f37676790bd21741d; GGUF cd0904ea2c7d4cff6b74ef2d875f835bc3a54ea29624c4916d8defa123263cc3. Silero hash 1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3 matches the pinned v6.2.1 source. Outer SHA256SUMS.txt matches both nested ZIP hashes. Downloaded outer artifact SHA-256: a05dd005f6b4f4e1b61b44aebb63f39d2d3c0373bd7c024db6546e8fd84b87ef.
- Next source slice after Patch 107 validation: move IMFSourceReader acquisition out of TranscribeDlg::transcribeVulkan and into the WTL-free VulkanJobExecutor boundary. Current dialog code obtains it from Whisper::iAudioReader::getReader and puts the raw IMFSourceReader* into VulkanJobExecutor::Request; VulkanJobExecutor already stores that reader in VulkanJobServices and uses VulkanAudioInput::Host::writeWavFromSourceReader. Preserve the existing fullBuffer/PCM path (do not request an IMFSourceReader when PCM is available). After that, extract mediaFoundation openAudioFile/loadAudioFile and COM audio-owner lifetime from TranscribeDlg::transcribe into a separate job-scoped audio-input host. Keep VulkanExecutionHost's existing audio-input workspace ownership; do not duplicate WAV/temp-file hosts.


## Live reliability reconciliation — 2026-12-27 00:59 CET

### Repository and exact-head validation
- Repository: `soul7hu/WhisperDesktop`; branch: `test/reliability-patches`.
- Latest source-code checkpoint: `15e92bb05f6b9461ca74befeef7fc1efe911357d`. The live branch tip is a documentation-only descendant of this source checkpoint; consult the branch commit history for its exact current SHA.
- Latest source changes include Patch 108 (Vulkan source-reader acquisition boundary), Patch 109 (job-scoped Media Foundation/COM audio-input ownership), and the follow-up review-snapshot ownership cleanup in `TranscribeDlg`.
- Exact-head Reliability run [#52026288293](https://github.com/soul7hu/WhisperDesktop/actions/runs/52026288293): success. Windows job #160861940739 and portable ASan/UBSan job #160861941109 both completed successfully.
- Exact-head Build Examples run [#52026288307](https://github.com/soul7hu/WhisperDesktop/actions/runs/52026288307): success. Release x64 job #160861940964 completed successfully, including main app, Classic Vulkan, transcribe.cpp GGUF Vulkan, package verification and upload.
- The paired runs are on the same exact SHA `15e92bb05f6b9461ca74befeef7fc1efe911357d`. No new workflow was started during this investigation.

### New failed-run matrix and confirmed corrections
These five Reliability failures occurred after the older 3e741c50 checkpoint. The failed run records remain failures in GitHub; each correction is present in the current branch and is covered by later successful exact-head runs.

| Failed run | Event source | Failing surface / confirmed root cause | Correction and validation |
|---|---|---|---|
| [#52022953432](https://github.com/soul7hu/WhisperDesktop/actions/runs/52022953432) | `5cfc85028685baf079b1b10f5107463597b26337` | Windows clean-source replay. Patch 108's changed paths were already present in the cumulative replay (Patch 106's manifest overlaps those files), so the second Patch 108 generation was empty and the generator correctly refused it. | Workflow commit `2aea518d81ce2eb5c6431f00aa42c17345aeee3f` now parses the exact Patch 108 path manifest and compares existence plus SHA-256 between replay and event trees. It skips only when all paths match; otherwise it generates/checks/applies Patch 108. Later Reliability #52023775356 and exact-head #52026288293 passed replay. |
| [#52023446487](https://github.com/soul7hu/WhisperDesktop/actions/runs/52023446487) | `2aea518d81ce2eb5c6431f00aa42c17345aeee3f` | ATL compile, `AtlModuleTests.cpp:62`, C2662: a const fake audio-reader fixture called non-const `CComPtr::CopyTo`. | Commit `9ec74ad23433341380a0de28990c7455a258c62d` made the fixture's COM pointer mutable, preserving the const test interface while allowing the required AddRef/copy operation. Later ATL smoke tests passed. |
| [#52024983788](https://github.com/soul7hu/WhisperDesktop/actions/runs/52024983788) | `56305e9c1ce6af014179beb332742e72320543eb` | ATL compile after introducing `TranscriptionAudioInputHost`: Media Foundation reader/writer declarations were included without their prerequisite interface declarations; `mfreadwrite.h` then reported missing `IMFMediaSource`, `IMFAttributes`, `IMFSourceReader`, `IMFMediaSink` and `IMFSinkWriter`. The test fake also had a stale `const override` signature. | `5f08c0ed` added `mfapi.h`; `59614efc` corrected the fake override signature and source-reader release; `c577981a` added `mfidl.h` before `mfreadwrite.h`, completing the required declaration order. |
| [#52025266458](https://github.com/soul7hu/WhisperDesktop/actions/runs/52025266458) | `5f08c0ed8ee56840358ab8dca91409abacf1584d` | Same ATL Media Foundation declaration-order failure remained: adding `mfapi.h` alone did not declare the interfaces consumed by `mfreadwrite.h`. | Completed by `c577981adfa5b4755ed350850bef006f5c60bfb1` with `mfidl.h` placed before `mfreadwrite.h`. |
| [#52025441453](https://github.com/soul7hu/WhisperDesktop/actions/runs/52025441453) | `59614efc9c043b67f7c49dd4dcca7786a589916d` | Same missing `mfidl.h` prerequisite remained in `TranscriptionAudioInputHost.h`; the earlier fixture-signature correction was present, but the ATL target still could not compile Media Foundation declarations. | Completed by `c577981adfa5b4755ed350850bef006f5c60bfb1`. Reliability #52025698116 and Build Examples #52025698066 passed on that corrected commit; the newer exact-head pair also passed. |

All five failed Reliability runs had successful portable sanitizer jobs; the Windows job was the failing surface. Their failures were deterministic workflow replay or ATL compile defects, not evidence of sanitizer flakiness. Corresponding Build Examples runs #52022953313, #52023446493, #52024983844, #52025266423 and #52025441488 succeeded; this did not substitute for the failed ATL/replay checks.

### Current implementation boundary after Patch 109
- Patch 108 moves `IMFSourceReader` acquisition into the WTL-free `VulkanJobExecutor`; the existing decoded-PCM path remains preferred and does not request a source reader.
- Patch 109 adds `TranscriptionAudioInputHost`, owned by `VulkanJobServices`, to retain the Media Foundation service, audio reader, full-buffer and source-reader COM lifetimes for the job. The ATL suite includes audio-input-host and Vulkan source-reader lifecycle coverage.
- The latest follow-up removes the dialog-owned mutable `TranscriptionReviewHost`; the dialog retains only the shared job review snapshot and uses that snapshot for review UI.
- `TranscribeDlg::poolCallback` still constructs `AppStateVulkanModelSession` and `VulkanJobServices`, injects `appState.mediaFoundation`, and creates the dialog-capturing `TranscriptionJobServicesAdapter`. The adapter still calls back into dialog-owned transcription and UI state. Therefore the complete WTL-independent execution host / 92C boundary is **not complete**.
- Next safe slice: move job-scoped model-session creation and the remaining non-UI service composition behind a host/factory with an explicit lifetime contract. Keep WTL message/UI callbacks in a narrow adapter. Do not move dialog controls into the host, do not broaden this into a rewrite, and preserve the existing `VulkanOutputCoordinator`, `TranscriptionJobHost`, `VulkanJobServices` and `TranscriptionAudioInputHost` ownership model.

### Reconciliation rules
- Historical failed runs remain failed and must not be relabelled.
- The five failures above are resolved in source/workflow and verified by corrected descendant runs; there are no unexplained failures in this inspected recent sequence.
- The latest paired CI pass is CI evidence, not physical GPU inference or real-audio validation. CUDA recursive discovery/selective DLL loading, Explorer drag/drop manual validation, and physical GPU/real-audio smoke tests remain pending.
- Preserve the approved three-engine bundle policy, Silero-only model bundle exception, product version 1.0.0, GPU execution paths, and no-Rust constraint.


## Patch 110 — live implementation review and workflow blocker — 2026-12-27

### Repository checkpoint
- Live branch: `test/reliability-patches`; implementation commit: `84eceb1094f99300d0089a0942922ba600860d83` (parent `4ef98b4a8270a0fa0fa9a73997ffbedd2b45487b`).
- Patch 110 adds `VulkanJobContext.h`, `IVulkanModelSessionFactory`, an AppState-backed model-session factory, and an ATL `testVulkanJobContext` test. `poolCallback` now creates the factory/context and borrows `executionHost()` and `jobServices()`; it no longer directly constructs `AppStateVulkanModelSession` or `VulkanJobServices`.
- `VulkanJobContext` member order is `modelSession_`, `executionHost_`, `jobServices_`; reverse destruction therefore releases job services first, then the execution host, then the model session. This preserves the required service-before-session lifetime. `VulkanExecutionHost::~VulkanExecutionHost` calls `releaseResources(false)`, so exception unwinding retains cleanup behavior.
- `IVulkanModelSession` destructor was made public so a `unique_ptr<IVulkanModelSession>` can safely destroy the concrete session. This is necessary for the new owning factory contract.

### Confirmed blocker — Reliability workflow Patch 110 replay step is incomplete
- In `.github/workflows/reliability-test.yml`, immediately after the Patch 109 apply step, the newly added Patch 110 block stops at an incomplete PowerShell condition beginning `if ($_ -match '^diff --git a/(.+) b/(.+)`. The manifest-path parsing, generated-patch creation, apply check and apply operations are absent before the next package-documentation step.
- This makes the Reliability workflow's clean-source replay invalid for Patch 110. Treat this as a confirmed workflow defect; do not start a new Reliability/Build Examples pair until it is repaired and reviewed.
- No new workflow run is recorded for commit `84eceb1` at this review point. The Patch 110 source implementation and ATL test are therefore **not yet validated** by CI.

### Patch 110 review status
- Positive: the context owns the model session, job services and Vulkan execution host; service-before-model destruction is explicit; execution-host destructor cleanup is confirmed; the dialog uses borrowed accessors; a factory-null path is rejected; ATL coverage checks factory invocation, cancellation token visibility, review snapshot availability and session destruction.
- Still to verify/fix: complete the Patch 110 replay step; ensure the patch manifest and generated diff include every source/project/test path; inspect the full workflow replay/parity path; verify exception cleanup and exact job-context lifetime through the output host; inspect the current ATL test formatting and project inclusion.
- The factory implementation remains a narrow AppState adapter in `TranscribeDlg.cpp`, while the owner itself is WTL-free. The dialog still owns the event sink and UI callbacks through `EngineExecutionContext` and `TranscriptionJobServicesAdapter`. Therefore this is a composition/ownership milestone, **not** 92C completion or fully headless execution.

### Pre-edit scope recorded
The intended slice, invariants, test plan and explicit non-goals were established before source edits: move only per-job model-session/service/execution-host composition behind a job-scoped owner; preserve `TranscriptionJobHost`, `OutputTransaction`, `VulkanOutputCoordinator`, `VulkanJobExecutor`, audio/COM ownership, review snapshot and all existing engine behavior. Keep the dialog adapter as the UI boundary. Do not duplicate a result coordinator or weaken tests.

### Next action
1. Repair the incomplete Patch 110 PowerShell replay step using the existing Patch 107–109 generation/check/apply pattern and the exact Patch 110 manifest.
2. Reconcile `patches/expected-files.txt`, project/filter entries and patch-stack order; run static YAML/PowerShell checks before CI.
3. Review the Patch 110 source/test diff for lifetime and exception safety; fix any issues before launching builds.
4. Only then run the Reliability workflow, inspect both Windows and sanitizer jobs/logs, and run Build Examples on the same exact source SHA. Record every failure before the next attempt.

### Roadmap remains open
No prior overhaul requirement is removed by Patch 110: the full WTL-independent execution graph and 92C gate; remaining result/review/verification callback extraction; exactly three bundled engines and Silero-only model exception; no bundled Whisper weights/Crisp; version 1.0.0; GPU paths/no accidental CPU fallback; CUDA recursive DLL/version/architecture/dependency discovery and selective loading; English UI/Persian RTL; release ZIP/manifest/hash checks; Explorer multi-file drag/drop; physical GPU and real-audio English/Persian tests; and all historical patch, CI and failure evidence remain tracked in the canonical roadmap and testing ledger.


## Patch 110 closeout update — workflow repair and live validation — 2026-12-27

### Corrected workflow history
- Source implementation commit: `84eceb1094f99300d0089a0942922ba600860d83` (Patch 110).
- The first workflow repair commits `d22dc0f343b37329dbac6db1a15d55a68785fd21` and `0d52c6337b369d39817e72b6bdaa93485d57f4a9` restored the intended Patch 110 generation/apply commands and normalized Windows path separators, but did not remove the entire accidental duplicate insertion.
- Reliability run [#52029390705](https://github.com/soul7hu/WhisperDesktop/actions/runs/52029390705) failed before job creation because the workflow YAML still contained the stray duplicated Patch 110 fragment and duplicated downstream workflow content. The parser exposed invalid lines after the portable test job; this was a workflow syntax failure, not a C++ or test failure.
- Commit `bf23676239b583cc5dbc8778170800286945b351` removed the stray ~760-line duplicate fragment. The workflow is restored to the known-good prior content plus one Patch 110 step (1486 lines; previously 2243 lines).
- Static validation on exact commit `bf23676239b583cc5dbc8778170800286945b351`: YAML parser `yaml@2.9.1` succeeded and reported the expected `build` and `portable-asan` jobs; the new Patch 110 PowerShell replay block parsed without syntax errors.

### Exact-SHA validation in progress
- Reliability run [#52029632122](https://github.com/soul7hu/WhisperDesktop/actions/runs/52029632122), exact SHA `bf23676239b583cc5dbc8778170800286945b351`: clean-source Patch 110 generation/application and source-parity checks passed; ATL/CComObject smoke test passed; main WhisperDesktop build and managed interop wrapper build passed; portable ASan/UBSan job completed successfully. Windows job was still building the optional classic whisper.cpp Vulkan CLI at this handoff update.
- Build Examples run [#52029632148](https://github.com/soul7hu/WhisperDesktop/actions/runs/52029632148), same exact SHA: Release app build and mandatory classic whisper.cpp Vulkan build passed; transcribe.cpp/GGUF Vulkan build was still in progress at this handoff update.
- These runs are not yet a completed paired pass. Do not label Patch 110 CI-accepted until both workflows finish successfully on the same SHA and all mandatory steps are green. The earlier failed #52029390705 remains a historical failure.

### Patch 110 source review
- `VulkanJobContext.h` is a WTL-free owner for the job model-session adapter, `VulkanExecutionHost` and `VulkanJobServices`. Member declaration order is model session, execution host, services; reverse destruction releases services before the model session, and the execution host destructor calls idempotent `releaseResources(false)` for exception cleanup.
- `poolCallback` now calls an `IVulkanModelSessionFactory`, constructs one `VulkanJobContext`, and borrows its execution-host/job-service accessors. The dialog no longer directly constructs `AppStateVulkanModelSession` or `VulkanJobServices`.
- ATL `testVulkanJobContext` covers factory creation, cancellation token visibility, review snapshot availability, model-session use/destruction and rejection of a null factory result. Existing service/audio/COM/writer tests remain unchanged.
- The owner is WTL-free, but the AppState factory is still a narrow application adapter in `TranscribeDlg.cpp`; `EngineExecutionContext` and the job-service adapters still route callbacks into dialog-owned UI state. This is not 92C completion.

### Completed source milestone — Patch 112 Vulkan request/execution host (validated on exact SHA 6b16f60d6b846847c3a00b1a4ac286a3dc18e4f0)
Patch 111's WTL-free `BuiltinWhisperExecutionHost` is implemented and has passed the exact-SHA Reliability/Build Examples pair recorded below. Patch 112 extracts only the remaining Vulkan request mapping, output-format translation and Silero detector service wiring from `TranscribeDlg::transcribeVulkan` into WTL-free `VulkanJobExecutionHost.h`. The host builds the existing `VulkanJobExecutor::Request` from the immutable configuration, duration and borrowed job-scoped audio reader/PCM snapshot, creates the existing detector callback, and calls `VulkanJobExecutor::run`. The nested dialog adapter retains the active-context/format guards and maps the neutral result into UI state. Do not duplicate `VulkanJobExecutor` or `VulkanOutputCoordinator`, or alter their execution, VAD, verification, fallback, cancellation or output semantics. ATL tests cover all output-format mappings, request snapshots and detector callback forwarding.

### Master roadmap ledger — do not drop these items
The canonical full plan remains in `ARCHITECTURE-OVERHAUL.md`; this ledger is the current status index, not a replacement for its historical work log.

**Implemented foundations (retain and regression-test):**
- Stage 0 output transaction/staging, Completed/Stopped/Failed classification, cancellation-versus-commit serialization, safe replacement and audit-sidecar publication; saved preferences and CrispASR opt-in download policy.
- Stage 1 text pre-scan, near-repeat safeguards, retry-exhaustion/uncertain-interval reporting, audio verification and review statuses. Recheck the strict digital-silence map's coverage in both streamed and full-file paths before declaring that sub-requirement closed.
- Stage 2 JobCoordinator/cancellation tokens, job-ID progress events, EnginePlanner/dispatcher, typed versioned settings/migration and five first-class execution variants across three engine families; legacy CrispASR is compatibility-only.
- Stage 3 chunk/resume/journal/checkpoint/hash foundations and runtime engine-manifest integrity checks. Real long-recording/restart behavior with installed engines remains a manual acceptance test.
- Stage 4 engine selection/readiness UI, independent per-engine/backend settings, result/review A/B and uncertain-span surfaces, RTL-aware editor, output conflict choices and five-variant package gate (CUDA artifacts are optional until matching prebuilt builds are available).
- Patches 90A/90B sequential multi-job queue and Patch 91 multi-file Explorer intake are implemented; manual Explorer multi-file/drop/duplicate/unsupported-file smoke validation remains pending.
- Patches 92A/92B and 92B2 prerequisites are implemented incrementally: immutable CLI request/parser, shared runner/OutputTransaction host, callback router, built-in session/VAD/full-file/audio-verification/review boundaries, serializer/writer, coordinator, Vulkan execution/audio input hosts, Patch 110 job-context composition, Patch 111 built-in Whisper execution host, Patch 112 Vulkan request/execution host, Patch 121 WTL event-adapter separation and headless notification sink (CI-validated).

**Still open — implementation or explicit acceptance required:**
1. Complete the remaining WTL-independent execution graph: Patches 111–120 extracted built-in orchestration, Vulkan request/execution mapping, runtime probing, engine-service mapping, transaction observer, engine-job preparation, optional Crisp compatibility boundary, concrete transcription-job preparation/dispatch, and WTL-free job composition; Patch 121 removed the dialog's direct `IEngineExecutionEvents` implementation and added dedicated WTL/headless event sinks. Patch 122 candidate moves resource release/borrowed transcript-file cleanup into the job context and hardens audit-sidecar no-overwrite behavior (exact-SHA CI pending). Still open: complete the headless configuration/startup path from `wWinMain` without `TranscribeDlg`. Preserve `EngineExecutionCoordinator`, `EngineJobHost`, `TranscriptionJobHost`, `VulkanJobExecutor`, `VulkanOutputCoordinator`, `VulkanJobServices` and `OutputTransaction`; do not create a duplicate result host.
2. **92C headless startup and 92D integration validation:** branch from `wWinMain` before dialogs; initialize only required runtime services; load the saved/explicit model without silent download; run one immutable request through the same shared runner; emit machine-readable progress/result/error and deterministic exit codes; no hidden dialog, MessageBox, silent engine substitution or second transcription path. Add injected/fake-adapter tests for progress, cancellation, failure, empty output and publication.
3. **Model Manager UI/lifecycle:** keep installed inventory, local-file import/verification, licence/source presentation and safe local removal/update. Whisper weights are already present locally and must never be downloaded by this project; do not implement or trigger model-download flows.
4. **CUDA/local GPU integration:** dedicated `.bin` and GGUF CUDA hosts, shared output/review path, chunk identity and runtime manifest v4 are implemented in Patch 137. Remaining acceptance is a compatible prebuilt CLI for each engine, built from the pinned source/GGML tree with CUDA 12.4-compatible runtime and compute capability 8.6; run real `.bin` and GGUF inference on the RTX 3050 Ti. The user's runtime-only folder is valid for execution, not compilation. Do not require a complete Toolkit to run a compatible prebuilt binary, download components, or expose the whole runtime folder. Preserve Vulkan and never silently fall back to CPU/Vulkan.
5. **Product/release acceptance:** three engine families and five execution variants (Built-in Whisper/DirectCompute; classic whisper.cpp `.bin` on Vulkan/CUDA; transcribe.cpp GGUF on Vulkan/CUDA). Bundle Silero VAD ONNX only; no bundled or downloaded Whisper weights, CUDA runtime DLLs, CrispASR, Parakeet or other third-party transcription engines; product version 1.0.0 on master; English UI and Persian RTL fixes; verify release ZIP contents, v4 backend manifests, engine/companion hashes and checksums, then install/smoke-test the exact newest package on Windows. CUDA artifacts may be omitted when no compatible prebuilt binary exists.
6. **Hardware/audio/manual acceptance:** physical RTX 3050 Ti Vulkan and CUDA runs for both `.bin` and GGUF with explicit proof of selected GPU backend/no CPU fallback; real English and Persian audio transcription and repeat/missing-segment verification; Explorer multi-file drag/drop queue behavior; long-recording/chunk-resume restart. CI is not evidence for these.
7. **Performance follow-up, evidence-gated:** measure Vulkan per-chunk process/model startup overhead and built-in long-audio/chunking needs; optimize only with output-parity and cancellation/resume tests. Do not trade correctness for speed.
8. **Future modular engine manager:** preserve the three engine families/five approved variants now; the later on-demand core/engine update manager is a separate product stage, not permission to bundle extra engines or weights in this overhaul.
9. Keep Rust migration out of scope. Preserve all historical failed-run records, patch manifests, source-parity evidence and exact-SHA workflow policy.


## Patch 111 — built-in Whisper execution host extraction — 2026-12-27

### Implementation and immediate review correction
- Initial Patch 111 implementation: `7507456d06602cf46065efa42649c0fb22c61fd7`.
- Immediate review correction/source checkpoint: `76820b6586f731c10d89bd91cd22df7430b0be1f`. The correction explicitly includes `BuiltinWhisperParams.h` in the new host, removes the now-obsolete static callback declarations from `TranscribeDlg.h`, and preserves CRLF line endings in the project filter and expected-source manifest.
- Added `BuiltinWhisperExecutionHost.h`, a WTL-free owner for the built-in Whisper orchestration previously in `TranscribeDlg::transcribeBuiltin`. It reuses the existing `BuiltinWhisperSession`, `BuiltinVadExecutor`, `BuiltinWhisperFullFileExecutor`, `BuiltinWhisperAudioVerifier`, `TranscriptSerializer` and job-scoped `VulkanJobServices`; it does not create a duplicate output/result host.
- The host returns a neutral result (HRESULT, media duration, output units, note, short-audio classification and whether the dialog should retrieve thread error information). The nested `EngineJobServicesAdapter` now performs only the narrow UI mapping to `transcribeArgs`/dialog error state.
- New-segment and encoder-begin callbacks now live on the WTL-free host and still forward through `IEngineExecutionEvents`, preserving Running/Stopping/Idle/Committing/Invalid behavior. Uncertain-interval notes, audit-write warnings, UTF-8 summary conversion and skipped-percent notes now use `std::wstring` helpers rather than `CString`.
- ATL coverage checks model-load failure propagation, job-stage identity, new-segment forwarding, all encoder-begin state gates, uncertain-interval note formatting, audit-write warning formatting, skipped-percent formatting and UTF-8 conversion. This is a focused orchestration/contract test, not a real inference or hardware test.
- Added Patch 111's exact path manifest, expected-file entry, project/filter registration and clean-source replay step. The candidate workflow YAML and Patch 111 PowerShell block were parsed successfully before pushing the change.

### CI evidence and acceptance gate
- Initial Patch 111 SHA `7507456d06602cf46065efa42649c0fb22c61fd7` triggered Reliability [#52032139481](https://github.com/soul7hu/WhisperDesktop/actions/runs/52032139481) and Build Examples [#52032139415](https://github.com/soul7hu/WhisperDesktop/actions/runs/52032139415); both were in progress at the time of this correction. Preserve these run records; do not relabel or cancel them.
- The correction source checkpoint is `76820b6586f731c10d89bd91cd22df7430b0be1f`. The documentation-only descendant at the live branch tip will trigger a fresh exact-SHA pair; fetch those new run IDs and wait for both before calling Patch 111 validated.
- Prior Patch 110 evidence remains: Release #52029632148 passed; Reliability #52029632122 had passed clean-source replay/parity, ATL, app, classic Vulkan and portable sanitizer checks, while its optional transcribe.cpp Vulkan CLI step was still running at last inspection. It is not a paired pass until that Reliability run completes.
- Patch 111 is **CI-validated**. No real model inference, English/Persian audio, physical GPU, package-install or manual Explorer acceptance is implied by these source changes.

### Remaining architecture boundary and next step
- Patch 111's built-in execution and Patch 112's Vulkan request/execution mapping are validated WTL-free hosts. The existing `VulkanJobServices` job-scoped bundle remains authoritative; no parallel service framework was introduced.
- Patch 113 extracts the remaining model-format and packaged Vulkan-engine runtime probe. `TranscribeDlg` still owns the UI/event adapter, audio reader/full-buffer opening and duration query, and dialog-capturing engine/service callbacks; 92C headless startup is not complete.
- After Patch 113, continue with the full invoked service graph boundary: replace dialog-capturing callbacks/event sinks and move audio verification, review/report persistence and transcript-result publication behind host-owned contracts. Preserve `JobCoordinator`, `OutputTransaction`, cancellation/commit ordering, COM and callback lifetimes.
- Patch 96's Media Foundation reader/WAV preparation and temporary-file ownership extraction is already implemented in `VulkanAudioInputHost.h`; it is not an outstanding task.
- All earlier Stage 0–4, queue/Explorer, model manager, CUDA selective-loading, release policy, hardware/audio/manual acceptance, future modular manager and no-Rust items remain in the master roadmap ledger above; none is dropped or reclassified as complete.


## Patch 111 — first CI diagnosis and whitespace correction — 2026-12-27

### Confirmed failures on the initial implementation
- Reliability run [#52032139481](https://github.com/soul7hu/WhisperDesktop/actions/runs/52032139481) failed in clean-source preparation at the final `git diff --check`. Patch 111 replay itself applied, but its generated diff exposed blank lines containing tabs; the final source diff also contained an orphan `static ` line and a tab-only blank line. The runner reported 20 whitespace-error lines in the generated Patch 111 and then rejected the source patch set.
- Build Examples run [#52032139415](https://github.com/soul7hu/WhisperDesktop/actions/runs/52032139415) failed at `TranscribeDlg.cpp(136,1)` with MSVC C2159. Root cause: removing the `static void appendAuditWriteWarning(...)` helper beginning at the `void` token left its preceding `static ` storage-class token behind. The next `static WhisperDesktop::ModelFormat inspectWhisperModelFormat` then had two storage classes.
- Portable ASan/UBSan in #52032139481 passed. The failures were deterministic source-cleanup defects, not sanitizer failures.

### Correction
- Initial source: `7507456d06602cf46065efa42649c0fb22c61fd7`; include/declaration correction: `76820b6586f731c10d89bd91cd22df7430b0be1f`; current whitespace/compiler correction: `af9f617d1931df39ff2d3f567faa1b599b8ad5be`.
- Removed the orphan `static` token and tab-only blank line from `TranscribeDlg.cpp`; stripped whitespace-only indentation from the new host header so generated Patch 111 and the final replay worktree pass `git diff --check`.
- The prior correction already added the explicit `BuiltinWhisperParams.h` dependency, removed stale callback declarations from `TranscribeDlg.h`, and normalized the new project/expected-files entries' line endings.
- The Patch 111 workflow block was separately parsed as YAML and its embedded PowerShell block parsed successfully before the initial push. No workflow weakening or test disabling was used.

### Validation state
- Initial SHA #7507456 failed as documented above. The docs-only descendant run pair #52032389577 (Reliability) and #52032389701 (Build Examples) was queued before this whitespace correction and may reproduce those known failures; retain those records as historical validation of the pre-correction tree.
- Corrected source checkpoint: `af9f617d1931df39ff2d3f567faa1b599b8ad5be`. The live branch tip will be a documentation-only descendant. Its fresh Reliability and Build Examples runs are the acceptance gate; do not start another source slice until both finish and every failure is explained.
- Patch 111 remains **not validated** until the corrected exact-source pair passes. The portable sanitizer pass from the initial run does not override the Windows/replay failures.


## Patch 111 — ATL fixture correction — 2026-12-27

- Corrected-source CI pair on source checkpoint `af9f617d1931df39ff2d3f567faa1b599b8ad5be`: Reliability [#52032552832](https://github.com/soul7hu/WhisperDesktop/actions/runs/52032552832) passed clean-source patch replay/parity, Patch 88 guard, portable ASan/UBSan, DTW capture-layout and DTW reference/word-boundary tests, then failed compiling the new ATL test at `AtlModuleTests.cpp:2220` with C2661.
- Root cause: the test constructed `VulkanJobServices` with seven arguments, assuming an optional Media Foundation pointer. The actual constructor accepts six arguments; Media Foundation is injected separately through `setMediaFoundation`. The new host and production application had already compiled successfully in the paired Release run's main application step.
- Fixed the test fixture to use the real six-argument constructor in source commit `15523355b351c0a1ea60a290514b80526d1da225`. No production behavior, assertions, or workflow gates were changed.
- Build Examples [#52032552804](https://github.com/soul7hu/WhisperDesktop/actions/runs/52032552804) had passed the main WhisperDesktop/application build and was still building the classic Vulkan engine at the last inspection. Preserve its eventual result separately from the Reliability failure.
- The earlier pre-whitespace pair #52032389577/#52032389701 completed with the expected historical failures (Patch 111 trailing whitespace and C2159 orphan `static`); the corrected replay run no longer has those defects.
- The new source checkpoint is `15523355b351c0a1ea60a290514b80526d1da225`; its documentation-only branch descendant triggers the next exact-SHA pair. Patch 111 remains **not validated** until both corrected Reliability and Build Examples runs pass, including the ATL test and optional-engine/package steps.


## Patch 111 — ATL test-only Silero link seam — 2026-12-27

- Corrected-source Reliability run [#52032934629](https://github.com/soul7hu/WhisperDesktop/actions/runs/52032934629) passed clean-source replay/parity, Patch 88 guard, portable ASan/UBSan, both DTW regression suites, and compiled the ATL test translation unit. The ATL executable then failed at link with LNK2019 for `WhisperDesktop::detectSileroSpeech`, referenced by the inline `BuiltinVadExecutor::run` in the new host header.
- Root cause: `AtlModuleTests.vcxproj` intentionally compiles only `AtlModuleTests.cpp` and does not link production `SileroVad.cpp`/ONNX Runtime. The production app links the real implementation; the ATL fixture's test path fails model initialization before VAD is entered, so the VAD symbol is needed only to satisfy the linker.
- Added a test-translation-unit-only `detectSileroSpeech` link seam returning `E_NOTIMPL`, plus an assertion that the seam call count remains zero during the early model-load failure test. This does not replace, stub, or alter the production Silero implementation and does not weaken any assertion; if the host unexpectedly reaches VAD, the test now detects that.
- All prior Reliability checks remained green before this ATL link step: patch replay and source parity, serializer smoke, DTW capture layout, DTW reference/word-boundary tests, and portable sanitizer suites.
- Build Examples [#52032934640](https://github.com/soul7hu/WhisperDesktop/actions/runs/52032934640) had passed the main application build and was still building the classic Vulkan engine at last inspection. Its final result is recorded separately.
- New source checkpoint: `21644fd27cd8fcc3176ca86950e347af10527837`. The next exact-SHA Reliability/Build Examples pair is the acceptance gate. Patch 111 remains **not validated** until the ATL executable links and runs successfully and both workflows complete.


## Patch 111 — exact-SHA paired CI acceptance — 2026-12-27

- Patch 111 is **CI-validated**. Reliability [#52033457976](https://github.com/soul7hu/WhisperDesktop/actions/runs/52033457976) and Build Examples [#52033457971](https://github.com/soul7hu/WhisperDesktop/actions/runs/52033457971) both completed successfully on the same exact branch HEAD `2a4ba796d010c64a1980962720ad775bf2c31fba`.
- Reliability Windows x64 job `160885168523` passed exact event-SHA checkout, Patch 88 safety guard, cumulative clean-source replay/parity through Patch 111, serializer smoke, both DTW regression suites, ATL/CComObject tests including `BuiltinWhisperExecutionHost` and the test-only Silero link seam, ONNX/Silero verification, shader generation, source ZIP, WebView2/editor validation, app/interop build and both optional Vulkan CLI build steps. Portable ASan/UBSan job `160885168392` passed all sanitized suites.
- Build Examples Release x64 job `160885168333` passed the app, classic whisper.cpp Vulkan, transcribe.cpp/GGUF Vulkan, binary collection and release ZIP package/verification/upload steps. The conditional attach-to-release step was skipped as expected; no required step failed.
- This validates Patch 111's source integration and the cumulative replay/build/package gates. It does not establish real-device GPU inference, real-audio quality, CUDA support or manual Explorer acceptance.


## Patch 112 — WTL-free Vulkan request/execution host — validated on exact SHA 6b16f60d6b846847c3a00b1a4ac286a3dc18e4f0

- Added `VulkanJobExecutionHost.h` as a narrow WTL-free adapter around the existing `VulkanJobExecutor`. It owns the `EngineExecutionConfiguration` to request mapping, output-format mapping and `detectSileroSpeech` service callback wiring, then delegates execution to `VulkanJobExecutor::run` unchanged.
- Removed `TranscribeDlg::transcribeVulkan` and its declaration. `EngineJobServicesAdapter::runVulkan` retains the active-context and format guards, builds the request from the immutable job configuration plus borrowed reader/PCM references, invokes the new host, and performs only the existing neutral-result-to-UI mapping.
- `VulkanJobExecutor`, `VulkanOutputCoordinator`, `VulkanJobServices`, `VulkanExecutionHost` and `OutputTransaction` remain the authoritative execution, review/output, model lifecycle and publication components. No duplicate result host or new engine/backend was introduced.
- ATL tests cover all six output-format mappings, model/input/VAD/final-output/job settings, duration, reader/PCM identity, per-engine Vulkan thread/device settings, and detector callback presence/forwarding/cancellation pointer. The test-only Silero seam is still isolated to the ATL translation unit; production Silero/ONNX code is unchanged.
- Added Patch 112 path manifest and cumulative Reliability replay step after Patch 111. Reliability and Build Examples exact-SHA validation passed on the Patch 112 checkpoint; package evidence is recorded in the Patch 112 closeout. No real model, physical GPU or audio acceptance is implied.


## Patch 112 follow-up — metadata line-ending normalization and exact-SHA acceptance

- Post-commit review found that the new entries in `WhisperDesktop.vcxproj.filters` and `patches/expected-files.txt` initially used LF inside files whose established convention is CRLF. Commit `6b16f60d6b846847c3a00b1a4ac286a3dc18e4f0` normalizes both files to CRLF; this is formatting-only and does not change application behavior.
- The parent implementation commit `3918426762b397ba888353a9a9bdeb0eaf565926` passed Reliability [#52088697630](https://github.com/soul7hu/WhisperDesktop/actions/runs/52088697630) and Build Examples [#52088697650](https://github.com/soul7hu/WhisperDesktop/actions/runs/52088697650).
- The corrected live branch tip `6b16f60d6b846847c3a00b1a4ac286a3dc18e4f0` passed Reliability [#52088939230](https://github.com/soul7hu/WhisperDesktop/actions/runs/52088939230) and Build Examples [#52088939245](https://github.com/soul7hu/WhisperDesktop/actions/runs/52088939245). The Reliability Windows job completed all 33 steps and its portable ASan/UBSan job passed; Build Examples completed all 22 steps, including both approved Vulkan CLI builds and release packaging.
- Release artifact `WhisperDesktop-release-x64` (artifact ID `17968313416`, 39,735,552 bytes) was downloaded and inspected. It contains `WhisperDesktop.zip`, `main.zip` and `SHA256SUMS.txt`; the checksum file matches the actual nested ZIP bytes. `WhisperDesktop.zip` contains 15 entries, including the built-in app, classic Vulkan CLI, GGUF Vulkan CLI, required Silero VAD and `engines.manifest`. Both CLI hashes match the manifest; Silero SHA-256 is `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. No `.bin`/`.gguf` model weights or CrispASR binary is present.
- The outer release artifact SHA-256 is `5913d8a9bc7b8306ac9aaa7f34c1ce87697834518a9bf034a1b6e3a0910efc55`; nested `WhisperDesktop.zip` SHA-256 is `006da61a8c0cef551132c999e79bdae001c1676a13e14e0531d5f2d95f93f96f`; nested `main.zip` SHA-256 is `1ad3e41352affafa1044b7355ed2028f5efb587a2dc03a54b08c9ccb5c1b770c`.
- Patch 112 is validated. CI proves compilation, tests, engine CLI builds and package contents; it does not prove physical GPU inference or real-audio quality.


## Patch 112 — exact-SHA validation closeout — 2026-12-27

- Patch 112 is **validated**. Implementation source commit: `3918426762b397ba888353a9a9bdeb0eaf565926`; metadata line-ending correction: `6b16f60d6b846847c3a00b1a4ac286a3dc18e4f0`.
- Parent exact-SHA pair passed: Reliability [#52088697630](https://github.com/soul7hu/WhisperDesktop/actions/runs/52088697630) and Build Examples [#52088697650](https://github.com/soul7hu/WhisperDesktop/actions/runs/52088697650), both on `3918426762b397ba888353a9a9bdeb0eaf565926`.
- Latest corrected exact-SHA pair passed: Reliability [#52088939230](https://github.com/soul7hu/WhisperDesktop/actions/runs/52088939230) and Build Examples [#52088939245](https://github.com/soul7hu/WhisperDesktop/actions/runs/52088939245), both on `6b16f60d6b846847c3a00b1a4ac286a3dc18e4f0`. Reliability Windows job `161062849910` passed all 33 steps, including cumulative Patch 112 replay/parity, serializer smoke, both DTW suites, ATL/CComObject tests, app/interop build and both optional Vulkan CLI builds. Portable job `161062850348` passed all sanitizer tests. Build Examples job `161062849953` passed all 22 steps, including app, classic Vulkan, GGUF Vulkan, binary collection and release ZIP verification/upload.
- Reliability artifacts: `WhisperDesktop-test-source` ID `17968388356` (14,529,012 bytes), `WhisperDesktop-test-x64` ID `17968178589` (39,590,342 bytes), and Patch 88 preparation evidence ID `17967857905`.
- Build Examples release artifact: `WhisperDesktop-release-x64` ID `17968313416` (39,735,552 bytes). The outer artifact SHA-256 is `5913d8a9bc7b8306ac9aaa7f34c1ce87697834518a9bf034a1b6e3a0910efc55`. Its nested `WhisperDesktop.zip` SHA-256 is `006da61a8c0cef551132c999e79bdae001c1676a13e14e0531d5f2d95f93f96f`; `main.zip` SHA-256 is `1ad3e41352affafa1044b7355ed2028f5efb587a2dc03a54b08c9ccb5c1b770c`. Both values match `SHA256SUMS.txt`.
- The nested application ZIP contains 15 entries. `vulkan/whisper-cli.exe` SHA-256 `9add4f7b30fdd39ec08e72a1e795d57829a68470b1c2f6c739c074a9cdf090da` and `gguf-vulkan/transcribe-cli.exe` SHA-256 `86b8728a14acebe2c50775a4fb1e986053ed2510fc4aa964a1bcd311ee5483eb` match `engines.manifest`. `silero_vad.onnx` SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3` matches the pinned v6.2.1 source. No Whisper `.bin`/`.gguf` weights or CrispASR binary is present.
- This validates the Patch 112 code, cumulative replay, Windows/portable tests, three-engine build and package contents. It does not establish physical GPU inference, real-audio quality or CUDA runtime discovery.

## Patch 113 — WTL-free engine runtime probe — validated on exact SHA 2f140dedb1c3c80313be3a48e2724270f71bb0d0

- Added `EngineJobRuntimeProbe.h` as a WTL-free owner of the per-job runtime facts previously assembled inside `TranscribeDlg::transcribe`: model header format, classic whisper.cpp Vulkan availability, transcribe.cpp/GGUF Vulkan availability, selected-engine verification reason, and duration-known/ticks facts.
- The Windows services use the existing `WindowsEngineBinaryLocator` and `WindowsEngineManifest` verification path. The probe does not invent a second locator or bypass manifest hash verification. The existing UI `findVulkanEngine` path remains for readiness/preflight UI; the shared model-format inspector delegates to the WTL-free implementation.
- `TranscribeDlg::transcribe` retains the Media Foundation duration query and progress update, then passes the immutable configuration, duration facts and WTL-free services to the probe. `EngineJobHost` receives the same `EngineExecutionRuntimeFacts`; selected model-format-specific reason text is mapped to the existing UI field. No planning, fallback, cancellation or engine policy changes are intended.
- ATL tests cover GGML/GGUF/unknown/truncated/missing model headers, both engine-family probe calls, format-specific verification-reason selection, non-Vulkan short-circuiting, explicit `useVulkan`, and known/unknown/negative duration behavior. CI validation is pending.


## Current next action — Patch 114 adapter/observer separation

Patch 113 runtime probing is validated. The next bounded slice is Patch 114: split `EngineJobServicesAdapter` execution services from the narrow WTL UI observer/result publisher. Preserve all job, cancellation, fallback, COM-lifetime and result-mapping semantics; the broader overhaul remains open.


## Patch 113 — exact-SHA validation closeout — 2026-12-27

- Patch 113 source commit and validated branch HEAD: `2f140dedb1c3c80313be3a48e2724270f71bb0d0` (`refactor: isolate WTL-free engine runtime probe`). The branch tip query resolves to this exact commit; no later source or documentation commit was present when this closeout was prepared.
- Reliability [#52091822626](https://github.com/soul7hu/WhisperDesktop/actions/runs/52091822626) and Build Examples [#52091822609](https://github.com/soul7hu/WhisperDesktop/actions/runs/52091822609) both completed successfully on the exact same SHA.
- Reliability Windows job `161072139838` passed all 33 steps: exact event-SHA checkout, Patch 88 repair safety guard, cumulative patch replay/source parity through Patch 113, serializer smoke, both DTW suites, ATL/CComObject lifetime tests (including runtime-probe tests), ONNX/Silero verification, shader generation, WebView2/editor validation, app and interop builds, both optional Vulkan CLI builds, and source/binary artifact uploads.
- Reliability portable sanitizer job `161072140249` passed all 15 steps, including ASan/UBSan portable tests, serializer parity smoke, management-layer tests, engine manifest tests and Stage 3 tests.
- Build Examples job `161072139678` passed all 22 steps, including the main application build, classic whisper.cpp Vulkan CLI, transcribe.cpp GGUF Vulkan CLI, binary collection, release ZIP packaging and ZIP verification. The optional release-attachment step was skipped by workflow design; the release-ready ZIP artifacts were uploaded successfully.
- Release artifact `WhisperDesktop-release-x64` ID `17970040646` (39,737,938 bytes) was downloaded and inspected. Outer artifact SHA-256: `8c1222ce725e1fb6fce46f88a0826beee99a3788393e341aabed322c8ce6548d`. Its `SHA256SUMS.txt` matches the nested `WhisperDesktop.zip` SHA-256 `1f4ad56d83ad61925a8c1032df5ed60a0b357da4f247389ffa48b6b56abd38b2` and `main.zip` SHA-256 `1f706702889b26d58646d737945dd00edf63a7cf407b466b81f49437a4ee04d7`.
- The application ZIP contains 15 entries. `engines.manifest` hashes match the actual packaged classic Vulkan CLI (`361059664e0efac75c543a969695f22a1b274e5f1d77faece4913d6236e334f9`) and GGUF Vulkan CLI (`c04ebb98c200c316c8f2a2f5c2fda34c5052bad2a76dade8cac8f11aad290718`). Required Silero VAD is present with SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. No `.bin`/`.gguf` model weights and no CrispASR files are packaged.
- Patch 113 is **validated** for compilation, cumulative replay, portable sanitizers, ATL tests, both approved Vulkan CLI builds and release-package contents. This does not establish physical GPU inference, real-audio quality, CUDA runtime discovery, or manual Windows acceptance.

## Patch 114 — engine execution services and UI observer separation — validated on exact SHA 9cc1b60987fcb4312109ba689b3b07587708f36f

The next source boundary is the dialog-capturing `TranscribeDlg::EngineJobServicesAdapter` in `TranscribeDlg.cpp`. It currently mixes five distinct concerns: dispatch identity checks; built-in/Vulkan/Crisp execution; reader reopening for built-in fallback; direct writes to `transcribeArgs`/thread-error state; and UI plan-stage notification. `TranscriptionJobServicesAdapter` separately owns runner/output UI callbacks and still calls `dialog_.transcribe()`, so removing the engine adapter's dialog reference alone will not make the job headless.

Patch 114 splits engine execution services from a narrow UI observer/result publisher. Keep the existing WTL-free `EngineJobHost` and `IEngineJobServices` orchestration contract authoritative; do not duplicate the coordinator or output hosts. Move only presentation/result publication and planned-stage notification behind the UI observer, preserve immutable configuration/job-ID validation, preserve the current format guard, and keep borrowed COM reader/PCM/output and `VulkanJobContext` lifetimes synchronous and explicit. Preserve the built-in result flags, media duration/output units, short-audio/read-thread errors, Vulkan skip reason/notes/used flag/error mapping, Crisp compatibility behavior (without bundling CrispASR), and fallback reader-release/reopen semantics. Add ATL fake-observer tests for event ordering and result publication plus dispatch mismatch/fallback coverage before building. The exact interface and ownership split must be finalized from the current source, not guessed from older snapshots.

Remaining roadmap is unchanged: further dialog-free service composition and transcription/output/review ownership, 92C headless startup, 92D integration validation, Model Manager, CUDA folder discovery/selective DLL dependency loading, final package/release checks, and manual RTX 3050 Ti GPU/audio/Persian-English acceptance. Do not mark the overall overhaul complete.


## Patch 114 — implementation checkpoint — 2026-12-27

- Source commit: `05226f0cc3c21f19f5e34e8b58ecfc3565f5479b` (`refactor: separate engine job observer from execution services`). This is the current branch HEAD; Patch 114 exact-SHA validation is pending.
- Added WTL-free `EngineJobObserver.h` with `EngineJobUiResult` and `IEngineJobObserver`. `EngineJobHost::run` now receives a borrowed observer and routes the existing plan notification through it; `IEngineJobServices` no longer owns UI-plan notification.
- Split the dialog-capturing engine adapter. `EngineJobServicesAdapter` no longer stores `TranscribeDlg&`, writes `transcribeArgs`, calls `getThreadError`, or posts UI stages. It runs the built-in/Vulkan paths, converts their results to the neutral result structure, and delegates publication to `EngineJobObserverAdapter`.
- The dialog observer preserves planned-engine/fallback text and stage notification, built-in media duration/output units/VAD note/short-audio/read-thread error, and Vulkan skip reason/notes/used flag/output units/media duration/error text.
- Preserved invocation job-ID and selected-engine guards, immutable output-format validation, built-in result flags, and the synchronous fallback reader release/reopen. The observer, configuration, reader/full PCM, Vulkan host, job services and callback all remain borrowed for the synchronous host call only.
- Legacy CrispASR execution is preserved through an explicit callback supplied by the dialog adapter; this does not add CrispASR to the bundled engine set or package.
- Added ATL fake observer/services coverage proving the planned notification precedes engine-result publication and that neutral result fields arrive intact. Added Patch 114 manifest and cumulative Reliability replay after Patch 113. Both exact-SHA workflows passed; full evidence is in the Patch 114 closeout.
- Remaining WTL boundaries are explicit: the Crisp compatibility callback still calls the dialog, and `TranscriptionJobServicesAdapter::execute` still calls `dialog_.transcribe()`. These are later 92C/service-composition work, not claimed complete by Patch 114.


## Patch 114 — first CI failure and fixture correction — 2026-12-27

- Initial Patch 114 source SHA `05226f0cc3c21f19f5e34e8b58ecfc3565f5479b` triggered Reliability #52095411981. Both Windows portable-logic and portable ASan/UBSan jobs failed while compiling `Tools/PortableTests/ManagementLayerTests.cpp`.
- Root cause was a test-fixture API migration omission, not a production behavior failure: `IEngineJobServices::onPlanned` had moved to `IEngineJobObserver`, and `EngineJobHost::run` now requires both service and observer arguments. The portable `FakeEngineJobServices` still marked `onPlanned` as a service override and eleven test calls still used the old five-argument signature.
- Corrected in `9cc1b60987fcb4312109ba689b3b07587708f36f`: the portable fake now implements both interfaces and supplies itself as the observer in all eleven calls. The Patch 114 manifest now includes this portable test file, so cumulative replay includes the correction.
- Reliability #52095411981 is a confirmed failed run and remains part of the audit trail; do not erase or describe it as a pass. Build Examples #52095412065 was running on the earlier SHA `05226f0...` at the time of this note and cannot validate the corrected source. A fresh exact-SHA pair on `9cc1b...` is required.


## Patch 114 — exact-SHA validation closeout — 2026-12-27

- Patch 114 source implementation commit: `05226f0cc3c21f19f5e34e8b58ecfc3565f5479b`. Portable fixture correction and exact validated source checkpoint: `9cc1b60987fcb4312109ba689b3b07587708f36f`. Current branch tip before this documentation closeout: `ad8c1e429dc6001d153eb6ccd171c7c0fa2eed9a`.
- Exact-SHA Reliability [#52095667364](https://github.com/soul7hu/WhisperDesktop/actions/runs/52095667364) and Build Examples [#52095667357](https://github.com/soul7hu/WhisperDesktop/actions/runs/52095667357) both passed on `9cc1b60987fcb4312109ba689b3b07587708f36f`.
- Reliability Windows job `161084548037` passed all 33 steps: exact event-SHA checkout, Patch 88 safety guard, portable logic tests, clean cumulative replay and source parity through Patch 114, serializer smoke, both DTW suites, ATL/CComObject tests (including the new observer contract), Silero/ONNX validation, shader generation, WebView2/editor validation, app and interop builds, classic Vulkan CLI, GGUF Vulkan CLI, and artifact uploads.
- Reliability portable sanitizer job `161084547735` passed all 15 steps, including ASan/UBSan portable tests, serializer parity smoke, management-layer tests, engine manifest tests and Stage 3 tests.
- Build Examples job `161084547639` passed all 22 steps, including the main application, classic whisper.cpp Vulkan, transcribe.cpp GGUF Vulkan, binary collection, release ZIP packaging, ZIP verification and artifact upload. The release-attachment step was skipped by workflow design; release-ready ZIP artifacts were uploaded.
- Release artifact `WhisperDesktop-release-x64` ID `17970934103` (39,738,299 bytes) was downloaded and inspected. Outer artifact SHA-256: `ec983524e6c62302ff7684df54239f933effd6a275d9e68c9f2553cc68b3eb25`. `SHA256SUMS.txt` matches `WhisperDesktop.zip` SHA-256 `bea1cc487039d12b9a73b4ee7312e86e25199597956333930ced3ccfe4e3e92a` and `main.zip` SHA-256 `c2880171c8833c2be2d9cc800a615b482320c2965fc2ac30375f50882b5dc4f8`.
- The application ZIP contains 15 entries. `engines.manifest` matches packaged classic Vulkan CLI SHA-256 `0a88e648f1f3cb304c7b922872b022db88a59e50e7bb7a096f0ccaabdf092276` and GGUF Vulkan CLI SHA-256 `6e2a22e367baa2932779af8f7317e50177a87652f6ef50cbd8c1fbc2e939dfe5`. Silero VAD is present with SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. No `.bin`/`.gguf` model weights and no CrispASR files are packaged.
- The initial Reliability run [#52095411981](https://github.com/soul7hu/WhisperDesktop/actions/runs/52095411981) failed because the portable `FakeEngineJobServices` fixture still used the old service-interface shape. The fix is recorded above and in the preceding failure section; the failed run remains in the audit history. The fresh exact-SHA pair on `9cc1b60987fcb4312109ba689b3b07587708f36f` is the acceptance gate and passed.
- Patch 114 is **validated** for Windows/portable tests, source replay/parity, application build, both approved Vulkan CLI builds and package contents. This does not establish physical GPU inference, real-audio quality, CUDA runtime discovery, or manual Windows acceptance.

## Patch 115 — transcription output observer separation — validated

The transaction/output UI event sink has been separated behind `ITranscriptionJobObserver`; `ITranscriptionJobServices` now focuses on execution and output-unit reporting. `TranscriptionJobServicesAdapter::execute()` still calls `dialog_.transcribe()`; this is the next boundary for Patch 116. Keep `TranscriptionJobHost`, `TranscriptionJobRunner` and `OutputTransaction` authoritative; preserve final-path snapshot before cancellation, staging path/audit path updates, begin/publish failures, audit warning semantics, commit boundary ordering, releaseResourcesOnce behavior, diagnostic routing, and the worker/UI wait boundary. Add fake observer tests for ordering and resource release. A following slice must move the body of `TranscribeDlg::transcribe` behind a WTL-free engine-job execution host; do not claim 92C headless startup is complete until `TranscriptionJobServicesAdapter` no longer calls the dialog. Preserve the current `VulkanJobContext` lifetime and reviewSnapshot ownership when doing so.


## Patch 115 — transcription output observer separation — implemented; CI pending — 2026-12-27

- Source commit: `ec4141d6f1410c484654d3c9e74c69ce08c40ee` (`refactor: separate transcription transaction observer from services`). Exact-SHA Reliability and Build Examples validation has not yet completed; this patch is implemented, not yet accepted.
- Added WTL-free `TranscriptionJobObserver.h` / `ITranscriptionJobObserver`. `ITranscriptionJobServices` is now limited to execution and output-unit reporting; final-path snapshot, staging path, begin/publish failures, audit warning, commit boundary, resource release and job-event notifications flow through the separate observer.
- `TranscriptionJobHost` still owns `OutputTransaction` and `TranscriptionJobRunner` lifecycle; it borrows both service and observer only for synchronous `run()`. The original ordering is retained: final path is snapshotted before runner cancellation checks; staging/audit path is published after transaction begin; commit and release callbacks remain in their original positions; `releaseResourcesOnce` still guarantees one release notification.
- Split the WTL adapter into `TranscriptionJobServicesAdapter` (still owns execute/outputUnits and the legacy `dialog_.transcribe()` call) and `TranscriptionJobObserverAdapter` (owns all output-path, audit, commit, release and event-to-UI updates). The same COM/model host and audit path dependencies are borrowed by the observer for the worker lifetime.
- ATL `FakeTranscriptionJobServices` now implements both neutral interfaces. All nine `TranscriptionJobHost` test constructions pass the fake separately as service and observer; the existing transaction tests continue to assert callback order, cancellation behavior, output preservation and exactly-once resource release.
- Added Patch 115 path manifest, project/filter/expected-files entries and cumulative Reliability replay after Patch 114. The audit-warning newline was checked to remain an actual newline escape (not a literal backslash-n regression).
- Remaining 92C boundary is explicit: `TranscriptionJobServicesAdapter::execute` still calls `dialog_.transcribe()`, and `outputUnits()` still reads dialog result state. Patch 116 should move the transcription engine-job body into a WTL-free execution host, with a narrow legacy Crisp callback and the already separated engine observer. Do not mark 92C headless startup complete yet.


## Patch 115 — first CI failure and ATL test correction — 2026-12-27

- Initial Patch 115 Reliability run `#52097900702` failed in the Windows `Run ATL module and CComObject lifetime smoke test` step. Portable ASan/UBSan job `161091758625` passed all 15 steps; the Build Examples run `#52097900694` was still running on the earlier source SHA `ec4141d6f1410c484654d3c9e74c69ce08c40ee1` and is not acceptance for the corrected source.
- Root cause was an overly broad test-edit range, not the new observer contract or production source. The automated replacement intended to append the observer argument to nine `TranscriptionJobHost` tests extended to the end of `AtlModuleTests.cpp`, because the expected next-function marker was not found. It also duplicated the `services` argument in 18 unrelated Vulkan output-review/audio/execution test calls, causing C2660 compile errors.
- Corrected in `ac66566facddc0a39376c4112edabd11cbf17edd`: only the nine `TranscriptionJobHost` constructions retain `services, services`; all 18 unrelated calls have their original single `services` argument restored. The source change is limited to `Tools/AtlModuleTests/AtlModuleTests.cpp`.
- Preserve the failed run in the audit history. A fresh exact-SHA Reliability + Build Examples pair on `ac66566...` is required before Patch 115 can be marked validated.


## Patch 115 — exact-SHA validation and release package closeout — 2026-12-27

- Corrected source checkpoint: `ac66566facddc0a39376c4112edabd11cbf17edd`. Branch tip before this documentation closeout: `187e63f9ca00148b5419e9713973e625add19eda` (docs-only descendants follow). Patch 115 is **validated** on the corrected exact source SHA.
- Exact-SHA Reliability [#52098289802](https://github.com/soul7hu/WhisperDesktop/actions/runs/52098289802) and Build Examples [#52098289852](https://github.com/soul7hu/WhisperDesktop/actions/runs/52098289852) both completed successfully on `ac66566facddc0a39376c4112edabd11cbf17edd`.
- Reliability Windows job `161093019954`: 33/33 steps successful, including exact source checkout, Patch 88 safety guard, cumulative patch replay and source parity through Patch 115, portable logic tests, serializer smoke, both DTW suites, ATL/CComObject smoke (including all transcription host observer tests), ONNX/Silero validation, shader generation, WebView2/editor validation, app and managed interop builds, classic Vulkan CLI, GGUF Vulkan CLI and source ZIP staging/upload.
- Reliability portable sanitizer job `161093020336`: 15/15 steps successful, including ASan/UBSan management-layer, engine-manifest and Stage 3 tests.
- Build Examples job `161093019901`: 22/22 steps successful, including main application, classic whisper.cpp Vulkan, transcribe.cpp GGUF Vulkan, binary collection, release ZIP packaging, ZIP verification and artifact upload. Release-attachment step was skipped by workflow design; release-ready ZIPs were uploaded.
- Downloaded release artifact `WhisperDesktop-release-x64` ID `17971868813` (39,738,182 bytes). Outer artifact SHA-256: `70be5e6ee835beae04304dac9ff6676fdd841f884a360a0f45354779c11e8dd2`. Outer ZIP contains `WhisperDesktop.zip`, `main.zip`, and `SHA256SUMS.txt`; both nested ZIP checksums match the supplied sums file: `WhisperDesktop.zip` = `ea52013589e0b8556ba39479b468bd8bc789aa6242445a69aa7d165c04b86cc0`; `main.zip` = `38a91b8a3e17b3fee8dfa09e6928468c40b7b072b12c4995afb10b96cbee5258`.
- Application ZIP has 15 entries. `engines.manifest` matches packaged classic Vulkan CLI SHA-256 `59490b6e83b79c75ddb1534dba37efea7bdc084349ba3b5aee289abb70c8e528` and GGUF Vulkan CLI SHA-256 `d6615f94952e52d7e093d23a6009252042498472d53972b4cab57a6304957650`. Bundled Silero VAD ONNX SHA-256 is `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. No `.bin`/`.gguf` model weights and no CrispASR files are packaged.
- The first Reliability attempt #52097900702 failed only because a too-wide ATL test edit duplicated the observer argument on 18 unrelated calls. The correction at `ac66566...` restored those 18 calls and retained the two-interface arguments on exactly nine `TranscriptionJobHost` tests. The corrected exact-SHA pair above is the acceptance gate. The earlier failed run and its root cause remain recorded.
- Validation scope is code/build/replay/package only. It does not establish physical GPU inference, real-audio quality, CUDA runtime discovery, or manual Windows acceptance.

## Patch 116 — next bounded implementation slice

Move the engine-job body currently reached through `TranscriptionJobServicesAdapter::execute() -> dialog_.transcribe()` into a WTL-free `EngineJobExecutionHost`. Keep `TranscriptionJobServicesAdapter` as a narrow UI adapter only for any remaining unavoidable legacy/Crisp callback; do not restore transaction/path/audit/commit responsibilities to it. Reuse the already extracted `BuiltinWhisperExecutionHost`, `VulkanJobExecutionHost`, immutable `EngineExecutionConfiguration`, `EngineJobServicesAdapter` service dependencies and the separate `EngineJobObserver`. First audit every field written by `TranscribeDlg::transcribe`, map each to immutable request input, neutral result, observer event, or explicit legacy callback, then implement the smallest safe slice. Preserve COM/MF and audio-reader lifetimes, Vulkan job context/review snapshot ownership, cancellation/commit ordering, fallback notes, output units and error propagation. Add ATL tests for request mapping/result mapping and fake-service behavior. 92C headless startup remains pending until no worker execution path calls back into `TranscribeDlg::transcribe`; 92D remains pending until integrated startup/dispatch/output/cancellation validation passes.


## Patch 116 — WTL-free engine-job execution host — implemented; exact-SHA CI pending — 2026-12-27

- Source commit: `bc8f62ea0b9744723905cca9b6c6b36c8e3e2c42`. This is implementation evidence only; do not mark Patch 116 validated until the exact-SHA Reliability and Build Examples runs both pass.
- Added `EngineJobExecutionHost.h`, a WTL-free preparation/dispatch boundary. It owns the per-job audio preparation sequence (open reader, optional full PCM load for VAD/word timestamps, cancellation gates, transcript-writer binding, duration/progress facts and runtime probe) and delegates engine selection/execution to the existing `EngineJobHost::run`. It does not duplicate `EngineExecutionCoordinator`, `BuiltinWhisperExecutionHost`, `VulkanJobExecutionHost`, `VulkanJobExecutor`, or output publication logic.
- Replaced the `TranscribeDlg::transcribe()` implementation with the narrow WTL `TranscriptionJobServicesAdapter::execute()` bridge. It resets/maps dialog state, wires job-scoped audio callbacks, and preserves the legacy Crisp callback; actual preparation and engine dispatch are now through the WTL-free host. Removed the old method definition and declaration. Confirmed source has no `HRESULT TranscribeDlg::transcribe(` definition and no `dialog_.transcribe(` call.
- Lifetimes: `EngineJobExecutionHost::Prepared` owns the COM audio reader/full-buffer for the synchronous adapter execution; `VulkanJobContext` continues to outlive the transaction and engine adapters; the existing shared `reviewSnapshot` is unchanged. The output transaction still owns staging/publication and the Patch 115 observer still owns transaction UI notifications.
- Added ATL coverage for buffer-selection policy (VAD, word timestamps, Crisp bypass), cancellation immediately after opening audio (no load/writer/progress side effects), preparation HRESULT propagation, and no engine dispatch for a prepared-cancelled job. Registered the new header in project/filter/expected-files and added Patch 116 to cumulative Reliability replay.
- Exact-SHA workflows currently running: Reliability #52125600596 and Build Examples #52125600578, both triggered by this source commit. At the last inspection, the portable ASan/UBSan job had advanced past its management-layer test compile; Windows was replaying the cumulative patch set; Build Examples was compiling shaders. No failure had been reported at that checkpoint.
- Remaining boundary: `TranscriptionJobServicesAdapter` still captures `TranscribeDlg&` for UI result state, error reporting, the legacy Crisp callback, and `outputUnits()`. This is intentionally not called headless. Patch 117 should split the UI result bridge from engine execution services, then move the Crisp compatibility callback behind a separate injected legacy service; preserve output units, detailed errors, planned-engine notes, and engine result mapping.


## Patch 116 — exact-SHA validation and package closeout — 2026-12-27

- **Validated source SHA:** `edb49965f51d793d23182846d0c8b1b8f2572ced`; live branch tip at the time of this Patch 116 closeout: the same SHA (superseded by the later live reconciliation appended below). Patch 116 is validated. The earlier implementation checkpoint `bc8f62ea0b9744723905cca9b6c6b36c8e3e2c42` is superseded for acceptance by the one-line correction at this SHA.
- **Exact-SHA paired CI:** Reliability [#52126012441](https://github.com/soul7hu/WhisperDesktop/actions/runs/52126012441) and Build Examples [#52126012482](https://github.com/soul7hu/WhisperDesktop/actions/runs/52126012482) both completed successfully on `edb49965f51d793d23182846d0c8b1b8f2572ced`.
- Reliability Windows job `161181608518` passed exact event-SHA checkout, Patch 88 guard, cumulative patch replay/source parity, serializer smoke, both DTW suites, ATL/CComObject lifetime tests, ONNX Runtime and pinned Silero checks, shader compilation/regeneration, source packaging, WebView2/editor validation, WhisperDesktop/main build, managed interop, classic whisper.cpp Vulkan CLI, transcribe.cpp GGUF Vulkan CLI, and source/binary artifact uploads. The job completed successfully after cleanup.
- Reliability portable ASan/UBSan job `161181608828` passed all 15 steps, including sanitized portable/management-layer tests, serializer parity smoke, engine-manifest tests and Stage 3 tests.
- Build Examples job `161181608577` passed all 22 steps, including main application, classic whisper.cpp Vulkan, transcribe.cpp GGUF Vulkan, binary collection, release ZIP creation, ZIP/checksum verification and artifact upload. The optional GitHub release attachment step was skipped by design.
- Build Examples release artifact `WhisperDesktop-release-x64`, artifact ID `17983143266`, size 39,740,911 bytes, outer SHA-256 `b847ac09e9af04a3220f897986145efd75dd53d74c4784711e3c1c9b3d7b6bc6`. It contains `WhisperDesktop.zip`, `main.zip`, and `SHA256SUMS.txt`. The nested checksums match: `WhisperDesktop.zip` = `2b65e28a2257f1ec26f1d8e08075db775eb45fdf9b83394406b402344b282994`; `main.zip` = `0c7e17a383a3c5f9986aae3924d9f91e171f17b3326556610021ea11f7f95ace`.
- The release application ZIP has 15 entries. `engines.manifest` matches classic Vulkan CLI SHA-256 `33b2720b700beef6109094d582e945be2f8bdf55709fe4e2c6f5ea1a2e0c0954` and GGUF Vulkan CLI SHA-256 `762f8e95fd0f01c352e594a115cc157c141e04ccc6db09f7fcbaa365e8f91326`. Bundled Silero VAD ONNX SHA-256 is `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. Inspection found no `.bin`/`.gguf` model weights and no CrispASR files. The app package contains the app, Whisper DLL, both approved Vulkan CLI engines, ONNX Runtime and Silero VAD.
- Reliability artifact `WhisperDesktop-test-x64`, ID `17983331463`, size 39,595,154 bytes, outer SHA-256 `fc4a06025224960f497fb934697112d00fe89b213949bdef52dbc69717016472`, was separately inspected. Its own manifest matches its own packaged CLI hashes (`6b58434694ad1c69d5954d453703e539b5ddda578393f54bd16f330c7166f9fa` classic; `51e61217f663376390c8a120bc7ca0c436b544d7ac9700cf0a2c80f55faaecbf` GGUF); it contains the same pinned Silero model and no weights/CrispASR. Its executable hashes differ from the Build Examples release artifact because these are separately built artifacts; each artifact's manifest was verified against its own contents. Use the Build Examples release ZIP as release-ready package evidence.
- Other exact-run artifacts: Reliability source `17983351367` (14,561,278 bytes; SHA-256 `85e5f31b8962bfea6777cfbe3ce6de690f7a19656b7d78983a7eb68c0bfcc59c`); Patch 88 preparation evidence `17983285260` (609,409 bytes; SHA-256 `598bc8936647d6cd0d67e715a39cf5d1ef98bd2bf3c6a4ea28298905ba33f7f8`); Build Examples `main-x64` `17983660279` (502,157 bytes; SHA-256 `aad58270e48c25c3c32845fcf748f4104d43c4577a7a5b713fa2f2b642643e65`); Build Examples app binaries `17982453990` (39,595,180 bytes; SHA-256 `57fd81cfc7dd759f58ea51192961864e850f8d87661b3dd7bedd3b3146571851`).
- **Failure history retained:** first Patch 116 integration SHA `bc8f62ea0b9744723905cca9b6c6b36c8e3e2c42` failed in Reliability #52125600596 (Windows job `161180296533`) and Build Examples #52125600578 (job `161180296449`). Both failed compiling `TranscribeDlg.cpp(2742,12)`: C2039, `clearLastError` is not a member of `TranscribeDlg`. The adapter called the free helper as though it were a dialog member. Docs-only descendant `18f39816cef9aeb09d1d19c7d09dee800da07205` repeated the same source defect and failed in #52125851381/#52125851416. Correction commit `edb49965f51d793d23182846d0c8b1b8f2572ced` changes the call to `clearLastError()` in adapter scope. The fresh exact-SHA pair above passes. These failed runs and root cause remain in the audit history.
- **Patch 116 source changes:** `7fe903c084869eae3021cc5053680b04cdd08273` added `EngineJobExecutionHost.h`, ATL coverage, project/filter/expected-files registration and cumulative Reliability replay. `bc8f62ea0b9744723905cca9b6c6b36c8e3e2c42` routed `TranscriptionJobServicesAdapter::execute` through the host and removed `TranscribeDlg::transcribe` declaration/definition. `edb49965f51d793d23182846d0c8b1b8f2572ced` fixes the helper call. The extracted host prepares audio and dispatches through the existing `EngineJobHost`; it does not duplicate the existing engine/output coordinators.
- **Validation limits:** this is exact-SHA CI, sanitizer, Windows build, CLI build and package evidence. It does not prove physical RTX 3050 Ti inference, real audio quality, GPU runtime selection on the user's machine, CUDA discovery, Explorer drag/drop, or manual Windows acceptance. Do not mark 92C, 92D or the overall overhaul complete.

## Patch 117 — next implementation milestone: isolate the remaining UI result bridge and legacy Crisp callback

At `edb49965f51d793d23182846d0c8b1b8f2572ced`, `EngineJobObserverAdapter` is the WTL result/UI bridge; it maps neutral plan and engine-result notifications to `transcribeArgs` and posts the planned stage. `EngineJobServicesAdapter` is nested in `TranscribeDlg.cpp`, implements core built-in/Vulkan dispatch, and still accepts a Crisp callback. `TranscriptionJobServicesAdapter` still captures `TranscribeDlg&`, resets/maps dialog state, obtains `activeExecutionContext`, constructs preparation services, calls `EngineJobExecutionHost::prepare/run`, maps diagnostic/exception text and exposes `outputUnits()`. The Crisp lambda captures the dialog and calls the legacy `transcribeCrispAsr` WTL/settings/audio/process path. `TranscriptionJobObserverAdapter` remains the transaction/UI notification bridge. `poolCallback` still constructs `AppStateVulkanModelSessionFactory`, `VulkanJobContext`, review snapshot, and the adapters.

The smallest safe Patch 117 should: (1) make the UI result bridge an explicit, narrow WTL adapter and keep neutral `EngineJobUiResult`/observer contracts WTL-free; (2) move core built-in/Vulkan engine-service mapping out of the nested dialog class into a WTL-free/ATL-only adapter that borrows configuration, reader/PCM, Vulkan host/services and observer synchronously; (3) separate Crisp compatibility behind a distinct optional legacy-engine service interface instead of a callback captured by the core engine adapter; keep its actual WTL/settings/process implementation in the UI compatibility adapter and do not bundle or revive CrispASR; (4) keep `TranscriptionJobServicesAdapter` as a narrow UI boundary while a later 92C slice removes its remaining dialog-owned execution state; and (5) add regression tests for dispatch guards, result/event ordering, legacy callback lifetime/invocation, unsupported/no-legacy behavior, cancellation, fallback reader release/reopen, error propagation and no output publication on failure. Preserve synchronous borrowed COM/audio lifetimes, existing hosts and the single cancellation/commit state machine. No duplicate execution or output framework.

After Patch 117, continue 92C until the invoked service graph can be constructed and run without `TranscribeDlg` or WTL; then 92D full application-to-engine integration. Model Manager, CUDA recursive dependency inspection/selective DLL loading, master 1.0.0 verification, final packaging/install checks and physical-device manual acceptance remain outstanding roadmap items.


## Live branch and source-checkpoint reconciliation — 2026-12-27 15:34 UTC

- **Live branch tip:** `5e5ded637cd3d379cc43c67d72fda2c946689c56` on `test/reliability-patches`.
- **Latest source-code checkpoint:** `edb49965f51d793d23182846d0c8b1b8f2572ced`. The only descendant commit is `5e5ded637cd3d379cc43c67d72fda2c946689c56`, whose complete diff from the source checkpoint changes only these four documentation files: `overhaul.md`, `TESTING-STATUS.md`, `PROJECT-HANDOFF.md`, and `ARCHITECTURE-OVERHAUL.md`. No application, test, workflow, patch-manifest, or packaging source changed. GitHub compare reports one descendant commit and four documentation-only paths.
- **Exact-SHA paired CI on the latest branch tip:** Reliability #52128779255 and Build Examples #52128779293 both completed successfully on exact SHA `5e5ded637cd3d379cc43c67d72fda2c946689c56`. Reliability Windows job `161190450870` and portable ASan/UBSan job `161190451149` passed; Build Examples Release x64 job `161190450917` passed. Both workflows verified checkout against the event SHA. The Reliability job replayed the cumulative patch set and source parity, ran ATL/CComObject tests and built both Vulkan CLIs. Build Examples built the app and both Vulkan CLIs and verified release ZIP contents/checksums. These runs validate the docs-tip commit and its unchanged source tree; Patch 116's source implementation remains directly validated by the exact-source pair on `edb49965f51d793d23182846d0c8b1b8f2572ced` (#52126012441 / #52126012482).
- **Current release artifact independently inspected:** Build Examples artifact `WhisperDesktop-release-x64`, ID `17983943103`, size 39,740,810 bytes; outer SHA-256 `6f1bb1ef73a184aa4b273e3550f2dcda97dbed483b7b2473b18308e9fe4931a7`. It contains `WhisperDesktop.zip`, `main.zip`, and `SHA256SUMS.txt`. Nested hashes match the sums file: app ZIP `b26e884222bc056809e6ac206f3524aae18f188ce346e960b634fdc004f2bb74`; main ZIP `cb37403e03c0cd34542fd4e0ca730b4b91facf39e1f9be3e391547df02afb24c`. The app ZIP has 15 entries and includes `WhisperDesktop.exe`, `Whisper.dll`, classic `vulkan/whisper-cli.exe`, GGUF `gguf-vulkan/transcribe-cli.exe`, ONNX Runtime DLLs, `silero_vad.onnx`, and `engines.manifest`. Manifest hashes match the actual CLI bytes: classic `adaff643f99de92782545d9bc2af245eb3cfa7de7863492f2075d7ac20a4d38d`; GGUF `ab904b09f17f179b81e54e9ed6446d1b5ef7ff33c7e79b48ae0e31c763c5a767`. Silero hash `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3` matches the pinned model. No `.bin`/ `.gguf` model weights or CrispASR files are present.
- The published `v1.0.0` release remains present with `WhisperDesktop.zip` and `main.zip` assets. Candidate/master resource-version parity and full installation/portable behavior remain separate release-verification work.
- No failures occurred in the latest docs-tip paired run. The upstream GGUF Vulkan build emitted a non-fatal MSVC C4003 macro warning in `ggml-vulkan.cpp`; both jobs completed successfully. Historical failures remain recorded in their original entries.
- **Next milestone:** Patch 117. The source tree is still at `edb49965f51d793d23182846d0c8b1b8f2572ced`; audit it directly before editing. Do not treat this documentation-only CI pair as a new source-code milestone or duplicate Patch 116.


## Follow-up live-tip pointer — 2026-12-27 15:38 UTC

The previous reconciliation above correctly records the branch tip as it stood at 15:34 UTC (`5e5ded637cd3d379cc43c67d72fda2c946689c56`). This later docs-only commit `869c2d0bd8478d8bccf96d19300b25433c30d626` updates only the same four authoritative documents; GitHub compare reports one descendant commit and no source/workflow/manifest changes. Therefore the source-code checkpoint remains `edb49965f51d793d23182846d0c8b1b8f2572ced`, and the latest completed exact-SHA pair remains Reliability #52128779255 + Build Examples #52128779293 on `5e5ded637cd3d379cc43c67d72fda2c946689c56`. A separate exact-SHA pair for current docs tip `869c2d0bd8478d8bccf96d19300b25433c30d626` was started as Reliability #52131330115 and Build Examples #52131330107; both were in progress at the time of this note. Do not treat those pending runs as validation. The next source change must be based on the current live ref, not the earlier source SHA or local snapshots.


## Patch 117 — WTL-free engine services and legacy callback separation

**Status at this reconciliation:** implemented and corrected; exact-SHA CI pending. Do not mark Patch 117 validated until both corrected workflows pass.

- Implementation commit: `ba3ef74f990c639b14515529416657bf077e9ede`.
- Correction/current source SHA: `293b8b4f189aceb2dc09c5db588a3d481ff67db1`.
- Core service mapping moved from the nested dialog class into `Examples/WhisperDesktop/EngineJobExecutionServicesAdapter.h`, a WTL-free adapter that delegates to the existing `BuiltinWhisperExecutionHost`, `VulkanJobExecutionHost`, `VulkanJobExecutor`, and `VulkanJobServices`. No new execution or output framework was introduced.
- `IEngineJobServices` now covers only built-in Whisper, Vulkan and builtin fallback. Optional external compatibility is isolated behind `ILegacyEngineJobServices`. The WTL-only `LegacyCrispAsrAdapter` is supplied only for Crisp/legacy settings and borrows dialog-owned reader/output/job services for the synchronous call. CrispASR remains unbundled.
- The dialog observer is explicitly named `EngineJobUiObserverAdapter`; it remains the WTL notification bridge. `TranscriptionJobServicesAdapter` still captures `TranscribeDlg`, so 92C is not complete.
- Added ATL coverage for legacy callback success, failure propagation, missing callback, observer ordering and cancellation-before-dispatch; adapter tests cover job/engine/format guards and fallback reader release/reopen failure propagation. Portable management-layer tests now use a separate legacy fake and cover Crisp selection, legacy-settings selection and cancellation.
- Added `EngineJobExecutionServicesAdapter.h` to the project, filters and expected-files list; added Patch 117 cumulative replay manifest and Reliability workflow step. The replay manifest includes both ATL and portable management-layer tests.

**First Patch 117 validation attempt and root causes (preserved):**
- Reliability #52132666749 failed on exact source SHA `ba3ef74f990c639b14515529416657bf077e9ede` in both portable jobs because `FakeEngineJobServices::runCrispAsr` still had `override` after the method was removed from `IEngineJobServices`. The portable fixture had not yet been split into a separate `FakeLegacyEngineJobServices`.
- Build Examples #52132666739 on the same SHA failed because `EngineJobExecutionServicesAdapter` was referenced unqualified from global dialog scope while its class is in namespace `WhisperDesktop`. The subsequent undeclared identifier and `CA2W` conversion diagnostics were compiler cascades from that name-resolution failure, not a separate conversion regression.
- The project filters file also contained one LF line among CRLF lines after insertion. It was normalized to consistent CRLF before the corrected pair; this was caught during source review, not reported as a completed CI failure.

**Corrections committed in `293b8b4f189aceb2dc09c5db588a3d481ff67db1`:** qualify the adapter as `WhisperDesktop::EngineJobExecutionServicesAdapter`; split portable legacy fake from core services and pass it only for Crisp/legacy paths; add portable and ATL cancellation assertions; normalize filters line endings; update Patch 117 manifest to include the portable test file.

**Corrected exact-SHA validation currently pending:**
- Reliability #52133352239 — portable ASan/UBSan job `161205147306` and Windows job `161205147648`.
- Build Examples #52133352206 — job `161205147031`.
- At last inspection: sanitized portable tests were running; Windows was at the ATL/CComObject smoke test; Build Examples was building the main application. No failure had appeared yet. Package/artifact inspection remains pending.

**Next:** finish both corrected workflows, inspect individual logs and resulting release artifact/manifests/checksums, then reconcile this record with exact results. Continue 92C by removing the remaining `TranscriptionJobServicesAdapter`/model-session/service-composition dependency on `TranscribeDlg`; do not duplicate the established hosts or transaction/output code.


## Live reconciliation — Patch 117 validated; 92C resumed — 2026-12-27 16:15 UTC

- **Source checkpoint:** `293b8b4f189aceb2dc09c5db588a3d481ff67db1`. Patch 117 implementation was introduced by `ba3ef74f990c639b14515529416657bf077e9ede`; correction commit `293b8b4f189aceb2dc09c5db588a3d481ff67db1` is the validated source.
- **Branch-tip distinction:** before this docs update, live HEAD was `60a660d1f1c62d004c355be946af1f350ac555b1`, a one-commit docs-only descendant of the validated source. GitHub compare reports only `overhaul.md`, `TESTING-STATUS.md`, `PROJECT-HANDOFF.md`, and `ARCHITECTURE-OVERHAUL.md` changed. This reconciliation changes those four files only.
- **Patch 117 exact-SHA pair:** Reliability [#52133352239](https://github.com/soul7hu/WhisperDesktop/actions/runs/52133352239) and Build Examples [#52133352206](https://github.com/soul7hu/WhisperDesktop/actions/runs/52133352206) both completed successfully on `293b8b4f189aceb2dc09c5db588a3d481ff67db1`. Reliability portable ASan/UBSan job `161205147306`, Windows/ATL job `161205147648`, and Build Examples Release x64 job `161205147031` all passed. Individual steps confirmed exact event-SHA checkout, cumulative patch replay/source parity, ATL/CComObject tests, app/interop, classic whisper.cpp Vulkan and transcribe.cpp/GGUF Vulkan builds, and release packaging.
- **Patch 117 source changes:** `EngineJobExecutionServicesAdapter.h` moves built-in/Vulkan service mapping out of the dialog and delegates to the existing built-in/Vulkan hosts. `IEngineJobServices` no longer includes Crisp; optional `ILegacyEngineJobServices` and dialog-owned `LegacyCrispAsrAdapter` isolate external compatibility. `EngineJobUiObserverAdapter` remains the WTL result bridge. The change also updates `EngineJobHost.h`, `EngineJobExecutionHost.h`, `TranscribeDlg.cpp/.h`, the Visual Studio project/filter, ATL and portable management tests, `patches/117-engine-job-services-adapter.patch`, `patches/expected-files.txt`, and the Reliability replay workflow.
- **Historical first-attempt failures preserved:** source SHA `ba3ef74...` failed Reliability #52132666749 and Build Examples #52132666739. Portable tests retained a fake overriding the removed core Crisp method; the Windows source referenced the new namespaced adapter without `WhisperDesktop::`, causing cascading `CA2W` diagnostics. Correction `293b8b4...` split the legacy fake, qualified the adapter, added cancellation assertions, normalized filter line endings, and added the portable test file to the replay manifest. No further failure occurred in the corrected pair.
- **Release artifact inspected:** Build Examples artifact `WhisperDesktop-release-x64`, ID `17985803975`, size 39,739,943 bytes; artifact upload SHA-256 `9063cfeaea813f194d6170d68b5240bb4efde45f6e412c68cd9490a1334c8373`. It contains `WhisperDesktop.zip`, `main.zip`, and `SHA256SUMS.txt`. Nested ZIP hashes match the sums file: app `7d1a0028fd8e874d89cd9ad02bc6004d7d471661b20c68fcbe32b4c843c4327f`; main `4921e0e1689b8e0852cd6885c5a99cee1c6987988802c2a23346901db5eb1112`. App ZIP has 15 entries. `engines.manifest` matches the actual classic CLI SHA-256 `15fd35a411101a5b8430c28f01da41eb996ee425059b3b409726c705ce057cb0` and GGUF CLI SHA-256 `0a24552b201ca0747275c944bf3a2286babc8716d861e471e6aa317d6a99f8a1`. Silero VAD is present (2,327,524 bytes; SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`). No `.bin`/`.gguf` weights or CrispASR paths are present. Built-in Whisper is provided by the application/Whisper DLL; the two CLI integrations are present.
- **92C is still open:** `TranscriptionJobServicesAdapter` still captures `TranscribeDlg&`, resets and maps dialog state, reads `activeExecutionContext`, constructs preparation callbacks, maps diagnostics and sources `outputUnits()` from dialog state. `poolCallback` still composes `AppStateVulkanModelSessionFactory`, `VulkanJobContext`, the review snapshot and WTL adapters in dialog-owned code. `EngineExecutionContext` and `VulkanJobServices` retain a borrowed `IEngineExecutionEvents*`; `VulkanJobServices` also borrows model session and transcript-file ownership. Any extraction must preserve those lifetimes, callback gates, COM/MF ownership, JobCoordinator cancellation/commit arbitration, S_FALSE/HRESULT behavior, review/audit publication and OutputTransaction semantics.
- **Next milestone:** implement the next 92C slice as a WTL-free concrete transcription-job execution service/result object, so the existing `TranscriptionJobHost` can execute preparation and engine dispatch without reading/writing `TranscribeDlg`. Keep the UI result bridge as an observer adapter, keep optional Crisp compatibility isolated, and reuse `EngineJobExecutionHost`, `EngineJobExecutionServicesAdapter`, `VulkanJobContext`, `VulkanJobServices`, `TranscriptionJobRunner`, and `OutputTransaction`. Then extract model-session/service composition and a headless entry path; do not claim 92C complete until the full invoked service graph can be constructed and run without a dialog.
- 92D integrated validation, Model Manager, CUDA recursive inspection/selective DLL loading, master 1.0.0 parity, installation/portable checks, Explorer drag/drop, and physical RTX 3050 Ti/audio acceptance remain open. CI compilation is not physical GPU/audio evidence.


## Live reconciliation — Patch 118 / 92C service extraction — 2026-12-27

- **Latest validated source checkpoint:** Patch 117 at `293b8b4f189aceb2dc09c5db588a3d481ff67db1`.
- **Current source candidate and branch tip before this docs-only update:** `9da6f66c6fd684a995245c67676f72707aa08ee4`. Exact-SHA Reliability #52140329898 and Build Examples #52140329831 both target this same candidate; validation is pending.
- **Patch 118 implementation commit:** `c3ded3f60326486c55b996067a625ba38a3114a5`. It adds `TranscriptionJobExecutionServices.h`, moves preparation/engine dispatch/result ownership out of the dialog-owned service adapter, keeps `EngineJobExecutionServicesAdapter` and the established `EngineJobExecutionHost`/ `EngineJobHost` authoritative, and injects engine and optional legacy-service factories. The dialog's worker callback now composes the services and passes them to the existing `TranscriptionJobHost`; output transaction/publication remains unchanged.
- **Correction 1:** `7a8d5624c6859f15500cdacc851cd593ec7334e6` changed the UI observer reference to the correct nested dialog type and made prepared-state factory arguments mutable so existing COM smart-pointer references can be passed without dropping constness. It accidentally broadened that mutability change to the read-only `onPrepared` observer contract.
- **Correction 2/current source:** `9da6f66c6fd684a995245c67676f72707aa08ee4` restores the const observer contract in `ITranscriptionJobExecutionObserver` and its ATL fake while keeping mutable `Prepared&` only for engine/legacy factories.
- **Failures preserved:** on `c3ded3f...`, Reliability #52139471449 (Windows job `161224772093`) and Build Examples #52139471496 (job `161224771784`) failed app compilation. C2039: `EngineJobUiObserverAdapter` is nested under `TranscribeDlg`, not namespace `WhisperDesktop`; C2665: factory signatures supplied `const Prepared&` where existing engine and Crisp adapters require mutable `CComPtr&` references. On `7a8d562...`, Reliability #52140001370 (Windows job `161226480157`) and Build Examples #52140001395 (job `161226479717`) failed app compilation because `onPrepared(const Prepared&)` no longer overrode the accidentally-mutated non-const observer method; the abstract-class diagnostics were cascades. These are source integration failures, not engine-build or sanitizer failures.
- **Current exact-SHA validation:** Reliability #52140329898 and Build Examples #52140329831 on `9da6f66...`. Reliability portable ASan/UBSan job `161227547061` passed all 15 steps. Reliability Windows job `161227547416` passed through application/ATL, shader, WebView2/editor, and interop checks; at last inspection it was building the optional classic Vulkan tool. Build Examples job `161227546563` passed the app build and was building the classic whisper.cpp Vulkan CLI. No failure had appeared in this corrected pair at the last inspection. Do not mark Patch 118 validated until both jobs finish successfully and package artifacts are inspected.
- **Files changed across the implementation/corrections:** `EngineJobHost.h`, `EngineJobExecutionServicesAdapter.h`, new `TranscriptionJobExecutionServices.h`, `TranscribeDlg.cpp/.h`, `AtlModuleTests.cpp`, Visual Studio project/filter, `patches/expected-files.txt`, new `patches/118-transcription-job-execution-services.patch`, and `.github/workflows/reliability-test.yml`. Cumulative replay now generates/applies Patch 118 after Patch 117.
- **92C is not complete:** `poolCallback` still constructs the AppState model-session factory and `VulkanJobContext`, wires service factories, and creates the WTL result/transaction observers. `EngineExecutionContext` still receives a borrowed event sink implemented by `TranscribeDlg`; the optional Crisp compatibility adapter still calls the dialog method. Next extract the application/job-context composition and event-sink adapter so the execution graph can be created with a headless/no-op event sink and without any dialog-owned execution state. Preserve COM/MF and PCM lifetimes, the observer's WTL-only notifications, cancellation/commit ordering, HRESULT/S_FALSE semantics, review/audit publication, and output transaction ownership. Do not duplicate `VulkanJobExecutor`, `VulkanOutputCoordinator`, `TranscriptionJobHost` or `OutputTransaction`.
- **Remaining roadmap:** 92D all-three-engine integrated validation; Model Manager lifecycle; CUDA recursive discovery and selective dependency loading; version 1.0.0/release/portable verification; Explorer drag/drop; physical RTX 3050 Ti inference and real English/Persian audio, cancellation, output safety, performance and memory acceptance.


## Patch 118 — exact-SHA validation and release-package inspection — 2026-12-27

- **Validated source SHA:** `9da6f66c6fd684a995245c67676f72707aa08ee4`.
- **Exact-SHA paired CI:** Reliability [#52140329898](https://github.com/soul7hu/WhisperDesktop/actions/runs/52140329898) and Build Examples [#52140329831](https://github.com/soul7hu/WhisperDesktop/actions/runs/52140329831) both completed successfully on the same SHA `9da6f66...`.
- Reliability portable ASan/UBSan job `161227547061` passed all 15 steps, including sanitized portable/management-layer/engine-manifest/Stage 3 tests and serializer parity smoke.
- Reliability Windows job `161227547416` passed all 33 steps: exact event-SHA checkout; cumulative patch replay and source parity; Patch 88 guard; portable logic; serializer and DTW suites; ATL module/CComObject lifetime tests; ONNX Runtime and pinned Silero verification; DirectCompute shader compile/regeneration; source ZIP; WebView2/editor validation; application and managed interop build; classic whisper.cpp Vulkan CLI; isolated transcribe.cpp/GGUF Vulkan CLI; binary/source artifact uploads.
- Build Examples Release x64 job `161227546563` passed all 22 steps: exact event-SHA checkout; ONNX/Silero; shaders; application; classic Vulkan CLI; GGUF Vulkan CLI; binary collection; ZIP/checksum verification and artifact upload. The optional GitHub release attachment step was skipped by design.
- **Build Examples release artifact:** `WhisperDesktop-release-x64`, ID `17988911806`, size 39,743,687 bytes, outer SHA-256 `0c46dc463527e6f2f47e612c85d664117fe6de178576037e30be9cdb63f7518c`. It contains `WhisperDesktop.zip`, `main.zip`, and `SHA256SUMS.txt`. Nested hashes match: app ZIP `9113eccc549d2b9fad5c57dcd8d23d696fda25dea76075fd571445b6ca2ec970`; main ZIP `3c74d4d4b328b405385caa95b27e4f4991244f198617d68dc595bb3d649049b2`.
- The app ZIP has 15 entries and includes `WhisperDesktop.exe`, `Whisper.dll` (built-in engine), classic `vulkan/whisper-cli.exe`, GGUF `gguf-vulkan/transcribe-cli.exe`, ONNX Runtime DLLs, `silero_vad.onnx`, and `engines.manifest`. Manifest hashes match the actual packaged CLI bytes: classic `c90ad678fcc158aca4407898d024949e6adefe99ae6bb197746cf475fb55825e`; GGUF `0736601c8ec3d710a12bd2765249e7962a2e06a8cb3958f6a75c37dc56a804e5`. Silero SHA-256 is `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`.
- **Reliability binary artifact:** `WhisperDesktop-test-x64`, ID `17989181594`, size 39,597,794 bytes, outer SHA-256 `41845f4bf570fd9c4c96a6c0a6e0b7d1095b65695f55f997b8969c89cc6318e5`. Its manifest matches its own binaries: classic `9d3a37ce82f15878a96acdaa9c224ea518fa5a7e35379cd728dfaf828e8002b8`; GGUF `3ea78758ab754b476c4a9cef2f0da31dc4d20d440e25cf0044243b06dfc6bc74`; Silero matches the same pinned hash. As expected, test and release artifact CLI hashes differ because each workflow builds its own binaries; each manifest matches its own artifact.
- Both package scans found no `.bin` or `.gguf` model weights and no CrispASR/Parakeet payloads. The app package contains the three approved engine integrations only (built-in Whisper in `Whisper.dll`, plus the two CLI integrations). This validates package contents, not runtime inference or GPU selection.
- **Failure history preserved:** implementation SHA `c3ded3f...` failed #52139471449/#52139471496 due to nested observer namespace qualification and const prepared COM-pointer factory arguments. Correction `7a8d562...` failed #52140001370/#52140001395 because the observer `onPrepared(const Prepared&)` contract was unintentionally changed to mutable. Correction `9da6f66...` restored the const observer contract while retaining mutable factory references; the exact pair above passes. Do not remove the failed-run history.
- **Source files changed from Patch 117 source:** `.github/workflows/reliability-test.yml`, `EngineJobExecutionServicesAdapter.h`, `EngineJobHost.h`, new `TranscriptionJobExecutionServices.h`, `TranscribeDlg.cpp/.h`, `WhisperDesktop.vcxproj/.filters`, `AtlModuleTests.cpp`, `patches/118-transcription-job-execution-services.patch`, and `patches/expected-files.txt`. The two correction commits only adjusted the new factory/observer signatures and nested UI adapter call site. Four handoff files were updated separately.
- **Patch 118 is validated; 92C is not complete.** The new service is WTL-free and can be constructed/tested without `TranscribeDlg`, but `poolCallback` still composes the AppState model-session factory and `VulkanJobContext`, while `EngineExecutionContext` receives a dialog-owned event sink. The optional Crisp adapter remains a dialog compatibility adapter and is not bundled.
- **Next 92C milestone:** implement the actual headless entry path from `wWinMain` using the existing `HeadlessJobRequest.h` parser and the same `TranscriptionJobRunner`/ `TranscriptionJobHost`/ `OutputTransaction` pipeline. Extract application/model-session/job-context composition and use injected UI/headless event sinks. Load only a saved or explicitly supplied model; no silent download, hidden dialog, MessageBox, silent engine substitution, or parallel transcription path. Emit machine-readable progress/result/error and deterministic exit codes. Add injected tests for progress, cancellation, failure, empty output and publication.
- 92D all-three-engine application-to-management-to-engine integration, Model Manager inventory/download/import/removal/update lifecycle, CUDA 12.4 recursive dependency closure and selective DLL loading, master 1.0.0/version parity, final installation/portable checks, Explorer drag/drop, and physical RTX 3050 Ti plus real English/Persian audio/performance/memory acceptance remain open.


## Patch 119 — WTL-free job-service composition — validated — 2026-12-27

- Implementation commit: `b16cf4ea9cbfa7d4c0cd75db863af5ef864c1b6f` (`refactor: extract WTL-free job service composition`). Corrected/validated source checkpoint and branch tip before this documentation-only reconciliation: `07c2cb1cebe2a0cb7c3f63389c1b466003f7d01d` (`test: assert audio reader survives until job context teardown`).
- Source changes: new `Examples/WhisperDesktop/AppStateVulkanModelSession.h` moves the AppState-backed model-session adapter out of dialog-local code; new `TranscriptionJobExecutionServicesFactory.h` provides WTL-free preparation/engine service composition using existing `VulkanJobContext`, `VulkanJobServices`, `VulkanExecutionHost`, `EngineJobExecutionServicesAdapter` and `TranscriptionJobExecutionServices`. `TranscribeDlg::poolCallback` delegates the service wiring to this factory. No duplicate executor, output coordinator or transaction was added. ATL coverage verifies cancellation-before-engine-factory, observer outcomes, single-use execution, and the audio-reader lifetime across service and job-context teardown. Reliability replay metadata and `patches/expected-files.txt` include Patch 119.
- Changed files in implementation commit: `.github/workflows/reliability-test.yml`, `Examples/WhisperDesktop/AppStateVulkanModelSession.h`, `Examples/WhisperDesktop/TranscriptionJobExecutionServicesFactory.h`, `Examples/WhisperDesktop/TranscribeDlg.cpp`, `Examples/WhisperDesktop/WhisperDesktop.vcxproj`, `Examples/WhisperDesktop/WhisperDesktop.vcxproj.filters`, `Tools/AtlModuleTests/AtlModuleTests.cpp`, `patches/119-transcription-job-service-composition.patch`, and `patches/expected-files.txt`. Correction `07c2cb1...` changes only `Tools/AtlModuleTests/AtlModuleTests.cpp`.
- Reliability [#52145048284](https://github.com/soul7hu/WhisperDesktop/actions/runs/52145048284) and Build Examples [#52145048287](https://github.com/soul7hu/WhisperDesktop/actions/runs/52145048287) both completed successfully on exact SHA `07c2cb1cebe2a0cb7c3f63389c1b466003f7d01d`. Reliability portable ASan/UBSan job `161242600431` passed all 15 steps; Windows job `161242600730` passed all 33 steps, including ATL/CComObject, app/interop, classic Vulkan and GGUF Vulkan. Build Examples Release x64 job `161242600134` passed all 22 steps, including both Vulkan builds and ZIP/checksum verification. Both workflows checked out the exact event SHA.
- Build Examples release artifact `WhisperDesktop-release-x64`, ID `17990492038`, size 39,744,083 bytes, outer SHA-256 `416b0539763c3531b64729314711d90cfe4fa52d9d724160962be4b891bcc3d0`. It contains `WhisperDesktop.zip`, `main.zip`, and `SHA256SUMS.txt`; nested hashes match: app ZIP `f45e9f863024531c599e2c1fbbc334c23ce080c925cff519a1ec04d5828a738d`, main ZIP `2326b2e1536418d8446cac8160f0dc821420ed8ba746eb11a03110e2c981577a`. The app ZIP has 15 entries: `WhisperDesktop.exe`, `Whisper.dll`, classic `vulkan/whisper-cli.exe`, GGUF `gguf-vulkan/transcribe-cli.exe`, ONNX Runtime DLLs, `silero_vad.onnx`, `engines.manifest`, notices and licenses. Manifest hashes match actual CLI bytes: classic `f4a1fda6fc0454de3400a49c1d74963aeba31fafc3cd50c708ab3f6b478429c1`; GGUF `ba05a4335f3ebc13d24e3b1a4a06d877ceecc04b5fe01a59a2d321e6ca313f26`. Silero is 2,327,524 bytes, SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. No `.bin`/`.gguf` model weights, CrispASR or Parakeet payloads are present.
- Reliability artifact `WhisperDesktop-test-x64`, ID `17991385646`, size 39,598,551 bytes, outer SHA-256 `80151347b01888546ef84166e9fec44772a315bca13c955c761af2b67a88c4bc`. It contains the same 15 approved package entries; its own manifest matches classic CLI `be4c6317185af021357b14505b5485edf5fdb8aa4a2240ed15ed96ae5a3cbe10` and GGUF CLI `d3d051460b3f0790749102aebc631bacbd717a763902f2c88993bf6e5f9e5b9e`; Silero matches the pinned hash above. No model weights or CrispASR files are present.
- Historical first attempt retained: Patch 119 source implementation `b16cf4ea9cbfa7d4c0cd75db863af5ef864c1b6f` passed portable ASan/UBSan but Reliability #52143362667 failed its ATL test at `AtlModuleTests.cpp:2823` (`readerDestroyed == 1`). Root cause was a test-lifetime assumption, not a production defect: `VulkanJobServices` (owned by the job context) still retained the audio reader after the execution service was destroyed. Correction `07c2cb1cebe2a0cb7c3f63389c1b466003f7d01d` scopes the job services/context separately and asserts that the reader survives service destruction and is released only after the job context is destroyed. Build Examples #52143362699 on the first implementation SHA passed; corrected pair above validates the corrected test.
- **92C remains open.** Patch 119 extracts the reusable factory and model-session adapter, but `poolCallback` still constructs and owns `VulkanJobContext`; it also creates the UI observers and passes `activeExecutionContext`, which still forwards engine callbacks to a dialog-owned `IEngineExecutionEvents` implementation. The next smallest ownership slice is a WTL-free `TranscriptionJobComposition` that owns `VulkanJobContext` first and `TranscriptionJobExecutionServices` second (so the service is destroyed before the context), borrows the model-session factory, `EngineExecutionContext`, Media Foundation pointer and observers, exposes the existing job services/execution host/review snapshot, and leaves `TranscriptionJobHost`/ `OutputTransaction` as the sole runner/output owner. Then decouple the event sink and add a real headless entry path using the existing `HeadlessJobRequest`; do not call 92C complete until no execution path depends on `TranscribeDlg` or dialog-owned state.
- 92D integrated validation across built-in Whisper, classic GGML Vulkan and GGUF Vulkan; Model Manager lifecycle; CUDA recursive inspection and selective DLL loading; release/master 1.0.0 parity; installation/portable checks; Explorer drag/drop; physical RTX 3050 Ti GPU and real English/Persian audio acceptance remain outstanding. CI does not prove physical-device behavior.


## Patch 120 — WTL-free job composition ownership — Build Examples passed; Reliability pending — 2026-12-27

- Implementation commit: ba111a76720ad7485f6fb2933d5145b4a79cbc41. Correction commit: 6dfbb06ef51fabea7beefbda6695d9d8258d2963 (only Examples/WhisperDesktop/TranscriptionJobComposition.h, changing reviewSnapshot() const to non-const because VulkanJobContext::jobServices() is non-const).
- New TranscriptionJobComposition.h is WTL-free and owns VulkanJobContext followed by TranscriptionJobExecutionServices; reverse destruction releases services before context. It borrows EngineExecutionContext and observers, consumes the model-session factory during construction, and adapts the optional legacy Crisp factory without bundling Crisp. TranscribeDlg::poolCallback delegates job-context/service composition and still delegates output/runner work to TranscriptionJobHost/OutputTransaction.
- Added ATL coverage for cancellation-before-engine/legacy factory creation, observer outcomes, single-use execution, review snapshot retention, audio-reader lifetime through job-context teardown, and model-session destruction. Updated project/filter metadata, patches/expected-files.txt, Patch 120 path manifest and cumulative Reliability replay step.
- Changed implementation files: .github/workflows/reliability-test.yml, Examples/WhisperDesktop/TranscribeDlg.cpp, new Examples/WhisperDesktop/TranscriptionJobComposition.h, Examples/WhisperDesktop/WhisperDesktop.vcxproj, Examples/WhisperDesktop/WhisperDesktop.vcxproj.filters, Tools/AtlModuleTests/AtlModuleTests.cpp, patches/expected-files.txt, new patches/120-transcription-job-composition.patch. Correction changes only the new header.
- Historical failed pair retained: Reliability #52147816948 and Build Examples #52147816903 both tested ba111a. Build Examples failed main application compilation; Reliability failed the ATL compile. Both exposed C2662 because reviewSnapshot() const called non-const jobServices(). No production ownership defect was indicated. Correction 6dfbb06 fixes the getter.
- Corrected exact-SHA pair: Reliability #52148120254 and Build Examples #52148120277, both target 6dfbb06. Build Examples completed SUCCESS (22/22 steps); Reliability portable ASan/UBSan completed SUCCESS (15/15 steps), Windows ATL/CComObject passed, cumulative replay/source parity passed, main application/managed interop passed, and classic whisper.cpp Vulkan passed. Reliability's isolated transcribe.cpp GGUF Vulkan CLI build and subsequent source/binary uploads were still in progress at last inspection. Patch 120 is not yet fully validated until Reliability also completes successfully.
- Build Examples release artifact: WhisperDesktop-release-x64 ID 17990879461, size 39,745,144 bytes, SHA-256 9e99f53fb58c449905d25fdacdddf6a532d2d776ddee69efd03118cd76a9d310. It contains WhisperDesktop.zip (39,856,481 bytes, SHA-256 aa99d9c9c64d228aa4f9251f0cfb40865664bc2925c377b2ba8d61861aa0e653), main.zip (504,181 bytes, SHA-256 5207fd8981dccac77e3569176d47e658e0cefb3f6607407cb050f1b5c7472416), and SHA256SUMS.txt; nested hashes match the checksum file. App ZIP has 15 entries. Manifest header WHEM 1 has exactly classic Vulkan CLI hash b3d1f9d59dd09c95e8843da506f8df16e9da473e65bf8d7b764bceb551c274a2 and GGUF Vulkan CLI hash 84a6bd4bc90db70ed46d0664090dfb5c2d222a21a7f4c9d2afed4bf754fc6e07. Silero VAD is 2,327,524 bytes, SHA-256 1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3. No .bin/.gguf model weights, CrispASR or Parakeet files. WhisperDesktop.exe version resource is 1.0.0.0.
- Additional Build Examples artifacts: WhisperDesktop-x64 ID 17990889279, size 39,599,667 bytes, SHA-256 83bb182d25a997f28cf079dde64630f7534205260f9eb10c82a61a8ff07863a6; main-x64 ID 17991267935, size 502,158 bytes, SHA-256 d452b69f059dd773f829f3a6147784956743b937c27c85c7ae490e4543feb83d. The main package has main.exe and Whisper.dll; no model weights or CrispASR.
- Build Examples transcribe.cpp build emitted upstream warnings C4068, C4003, C4319 and C4244; the CLI linked, its --help smoke test passed, and it was packaged. These are non-fatal upstream compiler warnings, not project build failures.
- Next 92C boundary: TranscribeDlg still implements IEngineExecutionEvents and is the event sink stored by EngineExecutionContext; a null sink returns a rejecting callback result, so headless execution needs an explicit WTL-free headless sink and the dialog event methods should move into a dedicated UI adapter. Move Vulkan resource release out of the dialog observer into execution services, and clear the borrowed CAtlFile* transcript pointer before the transaction closes. Fix AppState COM teardown order (release COM smart pointers before CoUninitialize). Wire HeadlessJobRequest into the same composition/TranscriptionJobHost pipeline; wWinMain currently ignores command-line arguments.
- Output-safety finding: OutputTransaction::publishAuditReport currently replaces or deletes the .audit.txt sidecar regardless of replaceOutput. Fix it so no-replace never overwrites/deletes an existing sidecar; make the shared WTL-free no-overwrite path resolver check both transcript and sidecar names; preserve transaction race protection.
- Headless parser/settings findings: HeadlessJobRequest lacks translateSpecified and formatSpecified flags; GUI format enum is None=0, Text=1, TextTimestamps=2, SubRip=3, WebVTT=4, SubRipWords=5, while CLI file formats are 0..4 and EngineOutputFormat is None=0 then file formats 1..5. Map file formats +1; no-output maps to None. Resolve saved language (English default 0x6E65), translate, resultFormat (None default), VAD enabled/path (app-local Silero fallback), audioVerify (default true), engine preference (legacy Crisp falls back to lastWhisperEngineChoice), and per-engine Vulkan settings when CLI options are not explicit. The parser is not wired to wWinMain and currently only text-compares paths.
- Coordinator/observer requirements for headless: beginJob enters Preparing; transition to Running before callbacks so progress/segment callbacks are accepted. The runner owns beginCommit and finishJob; do not finish twice. Pre-run failure must finish Failed. Headless observer should implement IEngineJobObserver, ITranscriptionJobExecutionObserver and ITranscriptionJobObserver, and a non-WTL IEngineExecutionEvents sink should return S_OK for allowed callbacks and report progress/stages.
- Model Manager audit: core 7-record catalogue/download/import/use/remove lifecycle is implemented and manual Browse remains. No Windows filesystem/WinHTTP/async dialog integration tests exist. Downloader verifyFile lacks FILE_FLAG_OPEN_REPARSE_POINT/reparse rejection (unlike importer). Catalogue has ggml-medium.bin but no explicit ggml-medium.en.bin; Persian-tuned GGUF can be manually imported, but do not add a downloadable catalogue record until exact file hash/revision/license are verified. Add medium-English pinned record and Windows tests/hardening.
- CUDA audit: only capability/readiness/backend-selection scaffolding exists; no CUDA folder picker, recursive scanner, PE import/version/architecture inspector, dependency closure, selective loader, CUDA CLI or GPU probe. Build classic whisper.cpp CUDA separately while preserving Vulkan; Windows transcribe.cpp CUDA remains unsupported pending upstream support.
- 92C/92D, Model Manager Windows hardening/tests and medium-English catalogue entry, CUDA implementation, master version 1.0.0 parity, installation/portable checks, Explorer drag/drop and physical RTX 3050 Ti GPU plus real English/Persian audio acceptance remain outstanding.


## Patch 120 closeout correction — exact-SHA pair passed — 2026-12-27 18:25 UTC

This supersedes only the provisional/pending status lines in the Patch 120 entry below; it does not erase the historical state observed at the earlier inspection time.

- Exact corrected source SHA: `6dfbb06ef51fabea7beefbda6695d9d8258d2963`.
- Reliability [#52148120254](https://github.com/soul7hu/WhisperDesktop/actions/runs/52148120254) and Build Examples [#52148120277](https://github.com/soul7hu/WhisperDesktop/actions/runs/52148120277) both completed SUCCESS on that exact same SHA. Reliability Windows job `161252474075` and portable ASan/UBSan job `161252474852` passed; Build Examples Release x64 job `161252472337` passed. No failed steps were reported.
- Reliability Windows log confirms the GGUF CLI was built and included; the earlier apparent fallback was a PowerShell conditional printed in the log, not an executed fallback. Both `vulkan/whisper-cli.exe` and `gguf-vulkan/transcribe-cli.exe` appear in the final package.
- Reliability artifact `WhisperDesktop-test-x64`, ID `17991998858`, size 39,599,660 bytes, SHA-256 `c923e6b168ba00fb2ca1257663746859e0441c34fce7d109c51cc1af15233615`. The downloaded ZIP was independently opened and listed: exactly 15 files including WhisperDesktop.exe, Whisper.dll, both Vulkan CLIs, ONNX Runtime DLLs, Silero VAD, manifest and notices. No Whisper .bin/.gguf model weights, CrispASR or Parakeet files.
- Reliability artifact manifest hashes match the actual binaries: classic CLI `083d9fdbe999672125f0b667d1446e74233820c6e63f8a2d301040462489d4cd`; GGUF CLI `03ae7f655cdc6dac90c20745877621d14005b9e039c1f5b73ef69e7f787adfca`. Silero VAD model SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. All three independently matched the manifest/pinned model.
- Build Examples release artifact `WhisperDesktop-release-x64`, ID `17990879461`, size 39,745,144 bytes, SHA-256 `9e99f53fb58c449905d25fdacdddf6a532d2d776ddee69efd03118cd76a9d310`. Its nested app ZIP and main ZIP hashes were recorded in the Patch 120 section. Both workflows therefore provide the same-SHA validation required by policy.
- Patch 120 is validated. The latest validated source checkpoint advances from Patch 119 `07c2cb1cebe2a0cb7c3f63389c1b466003f7d01d` to Patch 120 `6dfbb06ef51fabea7beefbda6695d9d8258d2963`. The branch tip is a later documentation-only commit and must be recorded separately.


## Patch 121 — WTL event bridge separation and headless event sink — source candidate — 2026-12-27

- Source commit: `4fcaa57f9fd4e117b7d2d2a6c3c2cc51a46c0ae1`, based on validated Patch 120 source `6dfbb06ef51fabea7beefbda6695d9d8258d2963`.
- Removed `TranscribeDlg`'s direct implementation of `IEngineExecutionEvents`. The new nested `EngineJobUiEventAdapter` is the explicit WTL bridge for segment logging, progress and stage notifications. `EngineExecutionContext` remains the sole job-state/cancellation authority.
- The dialog owns the UI adapter before the context in member declaration order, so reverse destruction destroys the context first. At worker completion, after `work.wait()`, the code explicitly releases the context before its borrowed event adapter. This preserves callback lifetime through the worker and prevents stale dialog callbacks after completion.
- Added WTL-free `HeadlessEngineExecutionEvents` as a notification-only sink. It accepts segment/progress callbacks without UI work; transcript serialization remains the engine host's responsibility. The context still gates callbacks by Running/Stopping/Committing state, and the headless sink does not become a second state machine.
- Corrected `AppState::~AppState` to release `model` and `mediaFoundation` COM pointers before `CoUninitialize`, fixing the identified apartment-teardown ordering hazard.
- Added portable and ATL tests for headless event acceptance, callback gating after cancellation, and the notification sink's non-authoritative state. Updated project/filter metadata, expected-files manifest, Patch 121 path manifest and cumulative Reliability replay step.
- Changed files: `.github/workflows/reliability-test.yml`, `Examples/WhisperDesktop/AppState.cpp`, `Examples/WhisperDesktop/TranscribeDlg.cpp/.h`, new `Examples/WhisperDesktop/HeadlessEngineExecutionEvents.h`, `WhisperDesktop.vcxproj/.filters`, `Tools/PortableTests/ManagementLayerTests.cpp`, `Tools/AtlModuleTests/AtlModuleTests.cpp`, `patches/expected-files.txt`, and new `patches/121-headless-engine-events.patch`.
- Exact-SHA validation pair currently running: Reliability #52152587520 (Windows job `161266744261`, portable ASan/UBSan job `161266744684`) and Build Examples #52152587636 (Release x64 job `161266744460`), all on `4fcaa57f9fd4e117b7d2d2a6c3c2cc51a46c0ae1`. No failure has been reported at this snapshot; do not claim validation until both finish.
- Patch 121 is a boundary-extraction milestone, not 92C completion. `wWinMain` still ignores command-line arguments; the headless sink is not yet wired to startup. The remaining graph must inject the headless sink, compose the model session/job context without WTL dialog state, adapt settings and the existing `HeadlessJobRequest`, and execute through the same `TranscriptionJobHost`/`TranscriptionJobRunner`/`OutputTransaction` pipeline.
- Preserve the original remaining roadmap: 92C headless startup, 92D integrated validation, Model Manager lifecycle and Windows hardening, CUDA recursive dependency closure/selective DLL loading, master 1.0.0/version parity, installation/portable checks, Explorer drag/drop, and physical RTX 3050 Ti plus real English/Persian audio/cancellation/output-safety/performance/memory acceptance.


## Patch 121 compile failure and correction — 2026-12-27

- Initial implementation commit `4fcaa57f9fd4e117b7d2d2a6c3c2cc51a46c0ae1`.
- Build Examples #52152587636 failed during the WhisperDesktop application compile. MSVC reported C2027 and C2338 in `std::unique_ptr<TranscribeDlg::EngineJobUiEventAdapter>` while compiling `WhisperDesktop.cpp`; the inline `TranscribeDlg(AppState&)` constructor required cleanup for a member whose nested type was only forward-declared in the header. This is a C++ incomplete-type/inline-constructor issue, not a runtime event or COM issue.
- Correction commit `228464e3ab348b99f1cd8fa20c84c32812fa489f` changes the dialog constructor to an out-of-line declaration and moves both constructor and destructor definitions below the complete `EngineJobUiEventAdapter` definition. This preserves unique ownership and the context-before-sink destruction order; it avoids switching to shared ownership solely to mask the incomplete-type error.
- The initial Reliability portable ASan/UBSan job `161266744684` completed successfully, including management-layer tests. Its Windows job `161266744261` was still running after the application-build step at the time of this update; preserve its eventual result.
- Corrected exact-SHA pair: Reliability #52152906935 (queued at update time) and Build Examples #52152906971 (running at update time), both target `228464e3ab348b99f1cd8fa20c84c32812fa489f`. Do not accept Patch 121 until both finish successfully and package evidence is inspected.


## Patch 121 Build Examples artifact evidence — Reliability still pending — 2026-12-27 18:45 UTC

- Build Examples #52152906971 completed SUCCESS on exact source SHA `228464e3ab348b99f1cd8fa20c84c32812fa489f`; Release x64 job `161267759903` passed all steps. The application and both Vulkan engines built; the CLI `--help` smoke tests passed. No compiler errors occurred. Upstream transcribe.cpp/ggml Vulkan warnings (C4003, C4319, C4244, C4047, C4024, C4068) were non-fatal and the CLI linked.
- Release artifact `WhisperDesktop-release-x64`, ID `17993129661`, size 39,745,018 bytes, SHA-256 `ca41a20ce486d60b780d87a7db75455d814fc8a26c9b95b616106010897f5aa6`.
- Outer artifact contains `WhisperDesktop.zip` (39,856,753 bytes; SHA-256 `9cb45dc2c537bf57a8b011d8da7314fbe3580336c552f67192ce6f4cf2405a5b`), `main.zip` (504,179 bytes; SHA-256 `1c9fb513a9d75dc6a09a33c658066faf005f7c400691a68cb09365f7df893f13`), and `SHA256SUMS.txt`. Both nested hashes match the checksum file. main.zip contains main.exe and Whisper.dll.
- App ZIP contains exactly 15 entries: WhisperDesktop.exe, Whisper.dll, classic `vulkan/whisper-cli.exe`, GGUF `gguf-vulkan/transcribe-cli.exe`, ONNX Runtime DLLs, `silero_vad.onnx`, `engines.manifest`, licenses and notices. No .bin/.gguf model weights or CrispASR/Parakeet payloads.
- Manifest SHA-256 values match the packaged CLI bytes: classic `72b7b0d769e2118bffccf6eff09843cb3a488ce9605f74279f19cef8de39130d`; GGUF `557450a92f08365f3050ed0e6430b10b2f86261af07d5f8f465963f3644da208`. Silero VAD is 2,327,524 bytes and SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`.
- The executable's VERSIONINFO contains FileVersion and ProductVersion `1.0.0.0`.
- Reliability #52152906935 is still running on the same SHA. Portable ASan/UBSan and Windows ATL/application/interop checks passed; its isolated transcribe.cpp/GGUF CLI build and binary/source artifact uploads remain pending. Patch 121 is not fully validated until Reliability completes successfully and its artifact is inspected.


## Patch 121 closeout — exact-SHA validation and artifacts passed — 2026-12-27 18:52 UTC

This supersedes the earlier "Reliability still pending" status for Patch 121; it preserves the first failed attempt and compile correction above.

- Corrected source SHA `228464e3ab348b99f1cd8fa20c84c32812fa489f`.
- Reliability [#52152906935](https://github.com/soul7hu/WhisperDesktop/actions/runs/52152906935) and Build Examples [#52152906971](https://github.com/soul7hu/WhisperDesktop/actions/runs/52152906971) both completed SUCCESS on this exact same SHA.
- Reliability Windows job `161267760628` and portable ASan/UBSan job `161267760365` passed. Windows log confirms ATL module/Stage 3 file-journal tests, main app and managed interop, classic whisper.cpp Vulkan CLI, transcribe.cpp GGUF Vulkan CLI, `--help` smoke tests and final binary collection. Portable log confirms management-layer, Stage 3, engine-manifest and all portable sanitizer suites passed; no ASan/UBSan errors.
- Build Examples Release x64 job `161267759903` passed all steps: application, both Vulkan engines, CLI smoke tests, release ZIP, checksums and uploads.
- Reliability artifact `WhisperDesktop-test-x64`, ID `17994236820`, size 39,600,017 bytes, SHA-256 `a2a3ce463a7ec94ef920a51c2a832862900df264a571ada13d22e5c958f2a933`. Downloaded and inspected: exactly 15 files, both CLIs, manifest, ONNX Runtime and Silero model; no Whisper weights, CrispASR or Parakeet payloads. Reliability manifest hashes match the package bytes: classic `d85744d1a3481eb7fd49a56fbcebea269b097b6e05629fa4a849efe839e6b442`; GGUF `09afdadfdbe6e938e919ca5280a83718433bc6439c22dc33179c0df37b647246`. Silero SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`.
- Build Examples release artifact `WhisperDesktop-release-x64`, ID `17993129661`, size 39,745,018 bytes, SHA-256 `ca41a20ce486d60b780d87a7db75455d814fc8a26c9b95b616106010897f5aa6`. Nested `WhisperDesktop.zip` SHA-256 `9cb45dc2c537bf57a8b011d8da7314fbe3580336c552f67192ce6f4cf2405a5b`; `main.zip` SHA-256 `1c9fb513a9d75dc6a09a33c658066faf005f7c400691a68cb09365f7df893f13`; both match `SHA256SUMS.txt`. Main package contains main.exe and Whisper.dll.
- Build Examples manifest hashes match packaged binaries: classic `72b7b0d769e2118bffccf6eff09843cb3a488ce9605f74279f19cef8de39130d`; GGUF `557450a92f08365f3050ed0e6430b10b2f86261af07d5f8f465963f3644da208`. Silero SHA matches. The executable VERSIONINFO reports FileVersion/ProductVersion `1.0.0.0`.
- Both packages contain exactly the three approved engine integrations: built-in Whisper, classic whisper.cpp Vulkan and transcribe.cpp/GGUF Vulkan. No model weights or third-party engine payloads. Upstream transcribe.cpp compiler warnings (C4003, C4319, C4244, C4047, C4024, C4068) were non-fatal; the CLI linked and passed smoke tests.
- Patch 121 is validated. Latest validated source checkpoint advances from Patch 120 `6dfbb06ef51fabea7beefbda6695d9d8258d2963` to Patch 121 `228464e3ab348b99f1cd8fa20c84c32812fa489f`.
- 92C remains incomplete: the new headless event sink is not yet wired to `wWinMain`; headless configuration, observer/output bridge, startup path and end-to-end execution remain next.


## Patch 122 — output safety and job-resource lifetime hardening — candidate and CI corrections — 2026-12-27 19:00 UTC

- Implementation commit: `3bdc721e0b60c5c947363781ef9f4583a3b68916`. Review correction: `a8e05fb15f41117ef2689c3cbe438440f1353c90`. Second correction: `39ef1b1a3b7231c5664c7fc6800c1f14a4cf2d1a`.
- `OutputTransaction::publishAuditReport(replaceExisting)` now preserves an existing `.audit.txt` sidecar when replacement is disabled, both when no new report was staged and when a staged report conflicts. Replacing a transcript may replace a staged report or remove a stale sidecar when no report exists. `TranscriptionJobHost` passes the transaction's replacement policy.
- The shared WTL-free `OutputPath::chooseUnusedOutputPath` now tests both the numbered transcript path and its `.audit.txt` sidecar. The dialog's existing "No/auto-number" path selection delegates to this helper.
- `VulkanJobContext` now owns idempotent `clearTranscriptFile`/`releaseResources`; it clears the borrowed `CAtlFile*` before the commit closes the transcript and releases Vulkan resources. Its destructor is the final safety net. `TranscriptionJobComposition` exposes the lifecycle methods, and the WTL observer delegates to the composition rather than directly releasing Vulkan resources.
- Regression tests cover existing sidecar preservation for no-report and staged-report no-replace cases, stale sidecar removal when replacement is allowed, sidecar-aware numbered output selection, transcript pointer clearing and idempotent resource release.
- Changed files: `.github/workflows/reliability-test.yml`, `Examples/WhisperDesktop/OutputTransaction.h`, `TranscriptionJobHost.h`, `OutputPath.h`, `TranscribeDlg.cpp`, `TranscriptionJobComposition.h`, `VulkanJobContext.h`, `VulkanJobServices.h`, `Tools/AtlModuleTests/AtlModuleTests.cpp`, `Tools/PortableTests/ManagementLayerTests.cpp`, and `patches/122-output-safety-lifetimes.patch`.
- Historical Patch 122 CI failures are preserved:
  - Initial SHA `3bdc721...`: Build Examples #52155164231 failed with C2535 because Patch 122 accidentally duplicated the deleted copy-constructor declarations in `VulkanJobContext.h`. Reliability #52155164185 portable ASan/UBSan passed; Windows ATL failed with the same C2535 and test-scope errors (C2065/C2059/C2143) because the new audit tests had been placed outside `testOutputTransaction`.
  - Correction SHA `a8e05fb...`: moved the tests back into the function and added required standard headers; portable Reliability #52155324224 passed, but Build Examples #52155324065 still failed with C2535 because the duplicate declarations remained.
  - Second correction SHA `39ef1b1...`: removed the duplicate declarations and added explicit replacement-sidecar test setup. This is the current candidate.
- Corrected exact-SHA pair currently running: Reliability #52155381387 (Windows job `161275735617`, portable job `161275735207`) and Build Examples #52155381389 (Release x64 job `161275735148`), all on `39ef1b1a3b7231c5664c7fc6800c1f14a4cf2d1a`. Do not mark Patch 122 complete until both pass, individual logs are inspected, and the package checks pass.
- Patch 122 addresses the outstanding audit-sidecar overwrite and dialog-owned Vulkan resource-release findings; 92C still needs the actual headless startup path, headless observer/output bridge, saved-setting resolution and execution without `TranscribeDlg`.


### Patch 122 Reliability artifact verified — Build Examples still pending — 2026-12-27 19:10 UTC

- Reliability #52155381387 completed SUCCESS on exact candidate SHA `39ef1b1a3b7231c5664c7fc6800c1f14a4cf2d1a`. Windows job `161275735617` and portable ASan/UBSan job `161275735207` both passed. Windows checks include clean patch replay/parity, ATL/CComObject tests (including the new sidecar and resource-lifetime tests), app/interop, classic Vulkan and isolated GGUF Vulkan builds, and CLI smoke tests.
- Reliability artifact `WhisperDesktop-test-x64`, ID `17994872968`, size 39,600,275 bytes, SHA-256 `2153a0139c642def09ae897ad3aab281b2480b2950a0a0dec5f45a2d8d09cec9`. It has exactly 15 files. `engines.manifest` matches classic CLI SHA-256 `213c1ba7a710359d9b8ae0a786ffe71af5f639d8edeb1a607f090740bc0d68d7` and GGUF CLI SHA-256 `ae50432b0c4a991f6d31be56e357c2cc4c54d9e9d12d429adf5dedf2ae6aecb5`. Silero VAD is 2,327,524 bytes and SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. VERSIONINFO reports FileVersion/ProductVersion `1.0.0.0`. No Whisper model weights, CrispASR or Parakeet payloads.
- Compiler output contains upstream Vulkan/transcribe.cpp warnings (including C4244/C4267, C4047/C4024, C4068, C4003 and C4319); no project errors. Both CLIs linked and passed `--help` smoke tests.
- Build Examples #52155381389 is still running on the same exact SHA; its GGUF CLI build and release ZIP/checksum/artifact inspection remain pending. Patch 122 remains unvalidated as a paired milestone until Build Examples passes and its release package is inspected.
- Correction history now confirmed: Reliability #52155164185 failed ATL with C2535 duplicate copy declarations and test-scope errors; Reliability #52155324224 failed ATL with C2535 after the first correction. The final candidate 39ef removes the duplicate declarations and passed ATL. Build Examples #52155164231 and #52155324065 also failed C2535 on the two earlier SHAs.


## Patch 122 — output safety and job-resource lifetime — completed — 2026-12-27 20:40 CET

**Source checkpoint:** `39ef1b1a3b7231c5664c7fc6800c1f14a4cf2d1a`.  
**Branch tip before this documentation-only reconciliation:** `41c932578d6fb02410a34d06a391d503b1bd0d2e`.  
**Exact-SHA paired CI:** Reliability #52155381387 and Build Examples #52155381389; both completed SUCCESS on the exact same source SHA.

### Implementation
- `OutputTransaction::publishAuditReport(replaceExisting)` preserves an existing `.audit.txt` sidecar when replacement is disabled, both when no new report was staged and when a staged report conflicts. When replacement is allowed, a staged report replaces the prior sidecar, or a stale sidecar is removed if no new report exists.
- `TranscriptionJobHost` forwards the transaction's replacement policy.
- Shared WTL-free `OutputPath::chooseUnusedOutputPath` checks both the numbered transcript and its audit sidecar. The dialog's existing no-overwrite/auto-number path delegates to this helper.
- `VulkanJobContext` owns idempotent `clearTranscriptFile`/`releaseResources`; it clears the borrowed `CAtlFile*` before transaction commit closes the transcript and releases Vulkan resources. The destructor is the final safety net. `TranscriptionJobComposition` exposes the lifecycle and the WTL observer delegates to it.
- Regression tests cover no-report and staged-report no-replace cases, replacement cleanup, sidecar-aware numbered output, borrowed transcript pointer clearing and idempotent release.

### Changed files
`.github/workflows/reliability-test.yml`; `Examples/WhisperDesktop/OutputTransaction.h`; `TranscriptionJobHost.h`; `OutputPath.h`; `TranscribeDlg.cpp`; `TranscriptionJobComposition.h`; `VulkanJobContext.h`; `VulkanJobServices.h`; `Tools/AtlModuleTests/AtlModuleTests.cpp`; `Tools/PortableTests/ManagementLayerTests.cpp`; `patches/122-output-safety-lifetimes.patch`.

### CI and historical failures
- Reliability #52155381387: Windows job `161275735617` SUCCESS; portable ASan/UBSan job `161275735207` SUCCESS.
- Build Examples #52155381389: Release x64 job `161275735148` SUCCESS. It built the app, classic whisper.cpp Vulkan CLI and transcribe.cpp/GGUF Vulkan CLI; collected binaries and completed ZIP verification/checksum generation.
- Historical failures retained: initial source `3bdc721...` failed C2535 from duplicate copy declarations and ATL test-scope errors (C2065/C2059/C2143); first correction `a8e05fb...` fixed test scope/headers but still failed C2535. Final source `39ef1b1...` removed duplicate declarations and passed both workflows.
- No current Patch 122 failure remains. Warnings from upstream Vulkan/transcribe.cpp compilation were non-fatal; both CLI help smoke tests passed.

### Release artifact inspection
- Build Examples artifact `WhisperDesktop-release-x64`, ID `17995470541`, size 39,745,877 bytes, outer SHA-256 `0bb9af27269e278aad25b5425094fbae2110148e4bb63d6d8be62cf634551b96`.
- Downloaded outer archive was independently inspected. It contains `WhisperDesktop.zip`, `main.zip`, and `SHA256SUMS.txt`. The checksums file records:
  - `WhisperDesktop.zip`: `27802caed664b43fdfdeca75f414b8285d6cee4d60ab79a89792bba421649a28` (39,856,940 bytes).
  - `main.zip`: `75436a3f06ef204025f3403323fd9fa103d1dd8546163eacfc8cd6045ba6f394` (504,178 bytes).
- Independently extracted `WhisperDesktop.zip`: exactly 15 entries; contains `WhisperDesktop.exe`, `Whisper.dll`, ONNX Runtime DLLs, `silero_vad.onnx`, `engines.manifest`, classic CLI at `vulkan/whisper-cli.exe`, and GGUF CLI at `gguf-vulkan/transcribe-cli.exe`, with required licenses/notices/readme.
- Manifest values match the extracted binaries:
  - classic CLI SHA-256 `9aa27454c3153f11d14bd8902ea4268ad9b1606badf0cef73e8f3aadd3a4f360` (44,054,016 bytes).
  - GGUF CLI SHA-256 `4f254b1746ec0a78522b8551d834e40b66201f7e99e5df5d1d523e9b735513b1` (49,566,208 bytes).
- Silero VAD SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3` (2,327,524 bytes).
- The application ZIP contains no `.bin` or `.gguf` model weights and no CrispASR/Parakeet files. Its README documents the three approved engine paths and no bundled weights.
- The workflow checks the exact three executable paths, manifest-to-binary hashes, archive-contained manifest equality, VAD hash, and SHA256SUMS. The run checked out the existing `v1.0.0` tag. The extracted README and tag confirm release intent/version; this artifact inspection did not independently parse the PE VERSIONINFO resource, so do not claim that exact resource version was independently read here.

### Acceptance boundary
Patch 122 is closed for implementation, exact-SHA CI and package-content verification. This does **not** close 92C headless startup, 92D real integration/audio/GPU acceptance, Model Manager completion, CUDA folder discovery, install/portable behavior, Explorer drag-and-drop or physical RTX 3050 Ti acceptance.


## Patch 123 — WTL-free headless job composition — implementation committed, exact-SHA CI pending — 2026-12-27 20:55 CET

- Source commit/checkpoint: `5e136d1ed22a0db963f0f727416c02983f6768e4`.
- Cumulative replay metadata: `patches/123-headless-job-execution.patch`; Reliability workflow now generates and applies Patch 123 against the exact post-Patch-122 worktree. Added the new header to `patches/expected-files.txt`.
- Added `HeadlessTranscriptionJobExecution.h`: a WTL-free composition of the existing `EngineExecutionContext`, `TranscriptionJobComposition`, `TranscriptionJobHost`, `TranscriptionJobRunner` and `OutputTransaction`. It owns the headless event sink, neutral execution observers and transaction observer; borrows the model-session factory/Media Foundation and optional legacy service factory. It uses the same cancellation/commit state authority and clears the borrowed transcript file at the commit boundary.
- Added an optional injected `EngineServicesFactory` seam to `TranscriptionJobExecutionServicesFactory` and `TranscriptionJobComposition`; default production behavior still creates the existing `EngineJobExecutionServicesAdapter`. This is a test seam, not a second engine execution framework.
- ATL regression coverage constructs/runs the headless composition without `TranscribeDlg`, and covers successful no-output execution, engine failure preserving an existing destination, cancellation requested during engine execution, pre-dispatch cancellation, single-use behavior, observer results and model-session teardown.
- Changed files: `.github/workflows/reliability-test.yml`; `Examples/WhisperDesktop/TranscriptionJobExecutionServicesFactory.h`; `TranscriptionJobComposition.h`; new `HeadlessTranscriptionJobExecution.h`; `WhisperDesktop.vcxproj`; `WhisperDesktop.vcxproj.filters`; `Tools/AtlModuleTests/AtlModuleTests.cpp`; `patches/expected-files.txt`; new `patches/123-headless-job-execution.patch`.
- Local patch-generation/replay validation passed against the exact Patch-122 source tree: generated patch SHA-256 `6899a7b66b6ac657151734545deb583a87d214cdd4d2f9c9050a30584933b3b0`; `git apply --check` passed. This is patch-structure evidence only, not a Windows compile.
- Exact-SHA workflows are pending on the same source SHA: Build Examples #52162126334 is in progress (job `161297273521`); Reliability #52162126366 is queued; Upstream Watch #52162126349 is queued. No failure has been reported at this checkpoint. Do not accept Patch 123 until both required workflows pass and their individual jobs/logs are inspected.
- 92C is **not complete**. This patch supplies a reusable WTL-free job construction/execution object and regression tests, but `wWinMain` still has no production headless CLI entry path; saved-setting/model resolution, machine-readable progress/result/error output and deterministic process exit behavior remain. The next slice must wire the existing `HeadlessJobRequest` parser into a no-dialog startup path, while separating UI-only startup work and preserving COM/Media Foundation/model-session lifetimes.


### Patch 123 Build Examples passed; Reliability Windows still running — 2026-12-27 21:15 CET

- Build Examples #52162126334 completed SUCCESS on exact source SHA `5e136d1ed22a0db963f0f727416c02983f6768e4`. Release x64 job `161297273521` passed the application build, classic whisper.cpp Vulkan CLI, transcribe.cpp/GGUF Vulkan CLI, binary collection, and release ZIP/checksum verification.
- Release artifact `WhisperDesktop-release-x64`, ID `17998010123`, size 39,745,786 bytes, outer SHA-256 `d73e595e4ecff33e38e9a9311b729a1db196d71bce72728765bd0cbab8235fbf`.
- Independently downloaded outer ZIP contains `WhisperDesktop.zip`, `main.zip`, `SHA256SUMS.txt`. Checksum file and independently computed hashes match:
  - `WhisperDesktop.zip`: 39,856,996 bytes, SHA-256 `10d45b3e32178ad40317573d124cd7615e9dec47f55da4d39a7cb9bdebb5b7d2`.
  - `main.zip`: 504,180 bytes, SHA-256 `2f34244ca8e06cb242c55ed08b2a3f2a7f38d0e1d900998f32aef15d2898343f`.
- App ZIP has 15 entries and includes the built-in `Whisper.dll`, `vulkan/whisper-cli.exe`, `gguf-vulkan/transcribe-cli.exe`, ONNX Runtime DLLs, bundled `silero_vad.onnx`, `engines.manifest`, notices and licenses. Manifest matches actual executable hashes: classic CLI `9088ecacc91ace1298b7ccd2f67efddcf6739f9899fd5ed1a85d53242664bcc1`; GGUF CLI `5e7b358cf869361f3824dbc3d1cf611545dc6316bd6f682c7c6ac82137427289`. Silero is 2,327,524 bytes, SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`.
- App ZIP contains no `.bin` or `.gguf` model weights and no CrispASR or Parakeet payloads. `WhisperDesktop.exe` version strings in its version resource include FileVersion and ProductVersion `1.0.0.0`.
- Reliability #52162126366 is still running on the same SHA. Its portable ASan/UBSan job `161297273956` passed; Windows job `161297273588` passed cumulative patch replay, ATL/CComObject tests, shaders, WebView2/editor validation, app/interop and is completing isolated GGUF CLI build/artifact upload. Patch 123 remains pending until this exact-SHA Reliability run completes successfully and its artifact is inspected.


## Patch 123 validation closure — exact-SHA pair and artifacts passed — 2026-12-27 21:30 CET

- Patch 123 source checkpoint `5e136d1ed22a0db963f0f727416c02983f6768e4` is now **validated**. Exact-SHA Reliability #52162126366 and Build Examples #52162126334 both completed SUCCESS on this same SHA.
- Reliability jobs: Windows `161297273588` SUCCESS; portable ASan/UBSan `161297273956` SUCCESS. The Windows job passed exact event-SHA checkout, cumulative patch replay/source parity (including generated Patch 123), serializer/DTW tests, ATL module/CComObject tests (including the new headless success/failure/cancellation/lifetime tests), shader compilation, WebView2/editor validation, app and managed interop builds, classic Vulkan CLI, and transcribe.cpp/GGUF Vulkan CLI.
- Build Examples job `161297273521` SUCCESS. Main app and examples built; both Vulkan CLIs built; release ZIPs and checksums were produced and verified.
- Reliability binary artifact `WhisperDesktop-test-x64`, ID `17998320043`, size 39,600,386 bytes, SHA-256 `ce469b804b0d6e6077a5e65b833483cfbd702e4a8c22edd6c4e1cc263f0ca505`. Its 15 entries contain exactly the three approved executables, `engines.manifest`, ONNX runtime DLLs and Silero VAD. Manifest hashes match classic CLI `c3f32baaa6d81573af13c52dc106c0ec10e53dc7cad22efa877843ec5c1d7176` and GGUF CLI `0d2918e50512eccca4f2b08a313907513672d2c124099f32c6313b5f18617e9d`. Silero is 2,327,524 bytes, SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. `WhisperDesktop.exe` SHA-256 `cece49913da281029daf420b0f74b9e3b3799cc9d89a9e004f95e4177093b878`, FileVersion/ProductVersion `1.0.0.0`.
- Reliability artifact scan found no `.bin`/ `.gguf` model weights, CrispASR or Parakeet payloads. Exactly three executables: `WhisperDesktop.exe`, `vulkan/whisper-cli.exe`, `gguf-vulkan/transcribe-cli.exe`.
- Build Examples release artifact `WhisperDesktop-release-x64`, ID `17998010123`, size 39,745,786 bytes, outer SHA-256 `d73e595e4ecff33e38e9a9311b729a1db196d71bce72728765bd0cbab8235fbf`. It contains `WhisperDesktop.zip`, `main.zip`, and `SHA256SUMS.txt`; independently computed hashes match the checksum file: app ZIP 39,856,996 bytes / `10d45b3e32178ad40317573d124cd7615e9dec47f55da4d39a7cb9bdebb5b7d2`; main ZIP 504,180 bytes / `2f34244ca8e06cb242c55ed08b2a3f2a7f38d0e1d900998f32aef15d2898343f`. The app ZIP has 15 entries, both Vulkan CLIs, `engines.manifest`, required ONNX DLLs and Silero VAD; no Whisper weights, CrispASR or Parakeet. Both CLI hashes and the VAD hash match their contents.
- Source artifact `WhisperDesktop-test-source`, ID `17997124031`, size 14,617,784 bytes, SHA-256 `e41b5a371c1a51747d0ac3826457bca270f51af8fd79bfbb7c58a78a233910b1`. Its inner source ZIP contains 913 entries including `HeadlessTranscriptionJobExecution.h` and `patches/123-headless-job-execution.patch`.
- Product-version audit: current `master` head is `b90dbff945b284460d75eb6087b29cd55e5d868c`; `Examples/WhisperDesktop/WhisperDesktop.rc` on master declares FileVersion/ProductVersion `1.0.0.0`. Tag `v1.0.0` points to clean-build baseline `080e7e1037a3e5d322adf462a57e1cfe57c4da1f`. Master was not modified.
- Historical Patch 122 failures and corrections remain recorded above; Patch 123 introduced no CI failures. Patch 123 is complete, but **92C is not complete**: the actual `wWinMain` headless command-line path, saved-setting/model resolution, progress/result/error reporting and deterministic exit codes are still outstanding. Patch 123 provides the reusable no-dialog job composition and regression proof, not the application startup integration.
- Next milestone: Patch 124 integrates the existing `HeadlessJobRequest` parser into `wWinMain`, adds headless AppState startup without UI controls/MessageBox, maps saved language/translate/output format/VAD/audio-verification/engine/Vulkan settings, adds explicit `formatSpecified`/`translateSpecified`, canonical Windows path checks, progress/stage JSON events, Ctrl+C cancellation and deterministic exit codes. Add parser, publication/empty-output, cancellation and CLI help smoke tests. Ensure the coordinator transitions Preparing→Running before callbacks; the runner remains sole owner of beginCommit/finishJob.


## Patch 123 final artifact reconciliation — 2026-12-27 21:42 CET

- The exact source checkpoint remains `5e136d1ed22a0db963f0f727416c02983f6768e4`. Both required workflows passed on that exact SHA: Reliability #52162126366 and Build Examples #52162126334. Both jobs in each workflow completed SUCCESS; no failed steps.
- Reliability Windows job `161297273588` and portable ASan/UBSan job `161297273956` both succeeded. Reliability artifact `WhisperDesktop-test-x64` ID `17998320043` was downloaded and independently inspected: 39,600,386 bytes; SHA-256 `ce469b804b0d6e6077a5e65b833483cfbd702e4a8c22edd6c4e1cc263f0ca505`; exactly 15 archive entries. The manifest declares classic CLI SHA-256 `c3f32baaa6d81573af13c52dc106c0ec10e53dc7cad22efa877843ec5c1d7176` and GGUF CLI `0d2918e50512eccca4f2b08a313907513672d2c124099f32c6313b5f18617e9d`; both match the extracted binaries. Silero VAD is 2,327,524 bytes, SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. No `.bin`/`.gguf` model weights, CrispASR or Parakeet payloads were present. Exactly the three approved engine executables were present.
- Build Examples release artifact `WhisperDesktop-release-x64` ID `17998010123` was independently inspected earlier in this same validation: outer ZIP SHA-256 `d73e595e4ecff33e38e9a9311b729a1db196d71bce72728765bd0cbab8235fbf`; embedded app ZIP and main ZIP hashes matched `SHA256SUMS.txt`. Its three-engine manifest, runtime DLLs and Silero VAD were present; no model weights/CrispASR/Parakeet. Version audit recorded in the Patch 123 closure above confirms 1.0.0.0 on master; the Reliability artifact PE version resource also reads 1.0.0.0.
- Patch 123 is closed. 92C remains open because the real `wWinMain` CLI path, saved-setting/model resolution and machine-readable progress/result/error/exit behavior have not been integrated. Continue with Patch 124; do not claim 92C/92D or the overall overhaul complete.


## Patch 124 — CLI option-presence foundation — implementation committed, exact-SHA CI pending — 2026-12-27 21:50 CET

- Source commit/checkpoint: `af1a283d0179cb2ac5544902959801a6d55b5ee7`, parent `1bf74ea9641e7a1ee886880c68c30f81d7b5e857`.
- Changed files: `Examples/WhisperDesktop/HeadlessJobRequest.h`, `Tools/PortableTests/ManagementLayerTests.cpp`, `.github/workflows/reliability-test.yml`, new path manifest `patches/124-headless-cli-option-presence.patch`.
- `HeadlessJobRequest::Request` now records `formatSpecified` and `translateSpecified`, separately from their effective default values. Parser sets these only when the matching CLI option is explicitly present. This is required to preserve saved preferences when options are omitted; an explicit `--no-translate` is distinguishable from no translate option.
- Portable regression assertions cover both unspecified defaults and explicitly supplied format/translate options. The Reliability workflow now generates, checks and applies Patch 124 against the exact post-Patch-123 clean replay worktree, preserving cumulative replay protection.
- Exact-SHA workflows triggered on this same source SHA: Reliability #52165089773 (queued), Build Examples #52165089744 (in progress). Upstream Watch #52165089788 is informational. Patch 124 is not validated until the paired Reliability and Build Examples runs both pass on this exact SHA and individual logs/artifacts are inspected.
- This is a deliberately small first Patch-124 slice, not completion of 92C. The actual `wWinMain` command-line dispatch, headless startup/runtime initialization, saved setting resolution, canonical Windows path identity, JSON progress/result/error, Ctrl+C cancellation, deterministic exit codes, and production composition remain to implement. Do not mark 92C complete.


### Patch 124 replay diagnosis and correction — 2026-12-27 22:02 CET

- Reliability #52165089773 failed only in the Windows clean-source replay job `161306780192`, at Patch 124 generation; the portable ASan/UBSan job `161306779868` passed. No compiler or ATL test failure occurred in this run because the Windows job stopped before those checks.
- Exact log: the generator emitted `Patch 88 generated no changes; refusing an empty candidate` while generating Patch 124. This was not a source mismatch: both Patch 124 paths were already introduced by Patch 92, and the cumulative replay generator regenerates Patch 92 from the current branch source. Thus the new `formatSpecified`/`translateSpecified` fields and their portable assertions were already folded into Patch 92's generated patch. A second Patch 124 application is correctly empty.
- Corrected the Reliability workflow to hash-compare the two Patch 124 paths between the exact post-Patch-123 replay tree and branch source. When identical, it records both hashes and explicitly accepts Patch 124 as already covered by Patch 92; if they differ, it generates/applies Patch 124 normally. This avoids duplicate patching while preserving strict source parity.
- The failed run is retained as a historical failure; it is not counted as validation. The corrected workflow must pass on a new exact source SHA paired with Build Examples before Patch 124 can close.


## Patch 124 corrected exact-SHA validation progress — 2026-12-27 22:18 CET

- Corrected exact-SHA pair is running on `2565a40502e4aa9d34e163f3c6e00bfb907b51be`: Build Examples #52165728284 is SUCCESS; Reliability #52165728330 remains IN_PROGRESS with no failed steps.
- Reliability portable ASan/UBSan job `161308851438` passed. Windows job `161308851074` has passed exact event-SHA checkout, cumulative patch replay (including Patch 124's hash-verified Patch 92 coverage), full branch/source parity, serializer smoke, DTW regression tests, ATL/CComObject tests, Silero VAD verification, shader regeneration, WebView/editor validation, and main WhisperDesktop/managed interop builds. The isolated transcribe.cpp/GGUF Vulkan CLI build is the only active step, followed by artifact collection/upload.
- Build Examples Release x64 job `161308850768` completed SUCCESS. Release artifact `WhisperDesktop-release-x64`, ID `17999320397`, size 39,745,089 bytes, outer SHA-256 `d7fb3f772f6d3ff772aeedfdfbce69fc8331ce84bf811e66426c5446416dd4f8`.
- Independently downloaded and inspected release ZIP: `WhisperDesktop.zip` 39,857,000 bytes, SHA-256 `b9096a695e5b1246786fff6604cbeb4577b0752453fb194560c9b802e06561bd`; `main.zip` 504,179 bytes, SHA-256 `b0bcb2ba37ef0a8dff823c4de9eb1c460f54a7e3bfc11b396de1a83e8a5cf33b`. Both values match outer `SHA256SUMS.txt`.
- App ZIP has 15 entries: `WhisperDesktop.exe`, `Whisper.dll`, both approved Vulkan CLI executables, `engines.manifest`, Silero VAD, ONNX Runtime DLLs, licenses/notices and readme. Manifest binary hashes match extracted executables: classic `e8605a5280b58e711a1ed42d431796c5aceed0e74302436cec226189bf2997a7`; GGUF `ed75fb7bf01674bc6b9edb8da58804506a134ed46d472fe7a91e02500fd4b65f`. Silero is 2,327,524 bytes, SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`.
- Independent ZIP scan found no `.bin`/`.gguf` model weights, CrispASR or Parakeet payloads. The workflow's package verification additionally enforces the exact engine manifest, hashes, required runtime files and CrispASR executable exclusion. Build Examples' warnings were upstream Vulkan/transcribe conversion warnings; no build failures.
- Patch 124 is not closed until Reliability #52165728330 completes SUCCESS on the same SHA and its source/binary artifacts are inspected. Keep the prior failed Reliability run #52165089773 in history; its only failure was the now-corrected empty duplicate replay.


## Patch 124 closeout — corrected exact-SHA pair passed — 2026-12-27 22:32 CET

- Exact source candidate tested by both required workflows: `2565a40502e4aa9d34e163f3c6e00bfb907b51be`. Build Examples #52165728284 and Reliability #52165728330 both completed SUCCESS on this identical SHA. No failed jobs or steps.
- Reliability Windows job `161308851074` passed exact-SHA checkout; branch-repair safety guard; clean-source cumulative patch replay and source parity; serializer smoke; DTW capture/reference/word-boundary regressions; ATL module and CComObject lifetime smoke; ONNX Runtime and Silero VAD verification; DirectCompute shader compile/regeneration; WebView/editor syntax and bidi/normalizer tests; WhisperDesktop and main examples build; managed interop wrappers; classic whisper.cpp Vulkan CLI build/smoke; transcribe.cpp/GGUF Vulkan CLI build/smoke; binary collection and both artifact uploads.
- Reliability portable job `161308851438` passed portable tests, serializer benchmark, management-layer tests, engine manifest tests and Stage 3 tests with AddressSanitizer and UBSan.
- Corrected replay guard outcome: Patch 124 is already covered by generated Patch 92; the workflow verified the coverage and correctly skipped an empty duplicate Patch 124. This resolves the original Reliability #52165089773 failure. The original failed run remains in historical records.
- Reliability test binary artifact `WhisperDesktop-test-x64`, ID `17998642762`, 39,600,387 bytes, SHA-256 `f28ba7c760ad3a5291af46984f51c859a1013f4d6b06f123cbb6c48b48a394e9`. Independently downloaded ZIP matched that digest. It contains exactly 15 entries including the app, Whisper.dll, both approved Vulkan CLI binaries, engines.manifest, ONNX Runtime DLLs, Silero VAD, licenses/notices and readme.
- Manifest hashes match the actual packaged binaries: classic `vulkan/whisper-cli.exe` = `c27c451305826c93d6abc4917fac273ff2ea422b19cf687c65f466a10d40ff86`; GGUF `gguf-vulkan/transcribe-cli.exe` = `3eff7c85c60e5501e0de9cecf057a9b3edbede05035930952a3d42cbd8f955b8`. Silero VAD = 2,327,524 bytes, SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. ZIP scan found no `.bin`/`.gguf` model weights, CrispASR or Parakeet.
- Build Examples Release artifact `WhisperDesktop-release-x64`, ID `17999320397`, 39,745,089 bytes, outer SHA-256 `d7fb3f772f6d3ff772aeedfdfbce69fc8331ce84bf811e66426c5446416dd4f8`. Its embedded `WhisperDesktop.zip` and `main.zip` checksums match `SHA256SUMS.txt`: `b9096a695e5b1246786fff6604cbeb4577b0752453fb194560c9b802e06561bd` and `b0bcb2ba37ef0a8dff823c4de9eb1c460f54a7e3bfc11b396de1a83e8a5cf33b`. Package manifest, binary hashes, runtime files, Silero VAD and forbidden-content scan were verified in the release ZIP.
- Patch 124 is closed for implementation, exact-SHA CI and artifact/package verification. This does not close 92C, 92D, Model Manager completion, CUDA selective loading, install/portable acceptance, Explorer drag/drop, or physical GPU/audio acceptance.

## Next implementation milestone — Patch 125: production headless startup integration

- `wWinMain` still unconditionally runs the GUI startup path: `AppState::startup()` initializes common controls, Media Foundation, debug console and `CircleIndicator`; `findModelSource()` assumes a registry-selected model; then the dialog loop starts. The CLI parser and WTL-free `HeadlessTranscriptionJobExecution` are not yet wired to process startup.
- Implement the real `--help`/headless CLI branch before the GUI dialog loop. Keep the existing GUI path unchanged. Build a no-dialog runtime/bootstrap that initializes COM, registry-backed saved preferences, Media Foundation and model/session loading without creating any dialog or common-control classes; reuse the existing `HeadlessTranscriptionJobExecution`, `TranscriptionJobComposition`, `TranscriptionJobHost`, `TranscriptionJobRunner` and `OutputTransaction`.
- Map CLI overrides onto the existing saved settings for engine, language, translate, output format, VAD, audio verification and per-engine Vulkan options. Validate canonical input/output/model paths and ensure the final output path cannot alias the input. Preserve no-output mode, replace-output explicitness, no-overwrite default, deterministic exit codes, JSON progress/stage/result/error reporting, and Ctrl+C cancellation.
- Add Windows/ATL integration tests for argument dispatch and settings resolution, path identity, lifecycle/event output, cancellation, and startup failure without UI; portable tests for pure mapping/parser rules. Do not duplicate the engine or output pipelines. Continue 92C beyond this slice until headless job creation/execution is demonstrably dialog-free.


## Patch 125 progress — saved-setting/CLI configuration mapping slice — 2026-12-27 22:48 CET

- Source implementation commit: `03929e9d0975209a256fc85880ba058762ca40f7`. Replay metadata/workflow commit: `450b563d729f89df792bdad52db6f77dcf53b04c`.
- Added `Examples/WhisperDesktop/HeadlessJobConfiguration.h`, a WTL-free mapping function that turns parsed `HeadlessJob::Request` plus saved GUI preferences into the existing immutable `EngineExecutionConfiguration`. It preserves explicit-versus-saved format/translate/language/engine/VAD/audio-verification choices, the persisted engine-choice migration rule, per-engine Vulkan thread/device settings, no-output mode, final output path, and replace-output intent. CrispASR is rejected by the parser and the mapping always leaves `useCrispAsr=false`; it does not add a bundled engine.
- Added portable regression coverage for explicit transcribe.cpp/GGUF settings, saved AutoVulkan fallback from a legacy Crisp selection, saved language/translation/format/VAD/audio-verification behavior, no-output mode, model override, Vulkan options, and invalid language rejection. Registered the header in the Visual Studio project and filters.
- Added `patches/125-headless-job-configuration.patch`, updated `patches/expected-files.txt`, and added cumulative Reliability replay immediately after Patch 124. The replay is generated from the exact post-Patch-124 clean worktree and must apply before source-parity checks.
- Exact source candidate for this slice: `03929e9d0975209a256fc85880ba058762ca40f7`. Replay-metadata candidate: `450b563d729f89df792bdad52db6f77dcf53b04c`. New push-triggered runs: Build Examples #52170889592 and Reliability #52170889638; both were queued/in progress at the last check and have not yet validated this source. The earlier runs #52170764328/#52170764427 target the pre-replay-metadata source and are not an acceptable pair.
- **This is only the first Patch 125 implementation slice, not production headless startup and not 92C completion.** `wWinMain` still does not dispatch the CLI parser; AppState still has a GUI-only startup method; there is no CLI language-code resolver, canonical Windows path/file-identity guard, JSON progress/result/error sink, Ctrl+C handler, or complete command-line job launch. Those remain required before Patch 125 can close.
- Next: inspect the new exact-SHA workflow pair and fix any real compile/replay failure before broadening. Then split AppState startup into GUI/headless-safe initialization, resolve language codes through Whisper's native supported-language catalogue, build the existing AppState model-session factory and headless execution object, wire JSON event/result output and Ctrl+C cancellation, and dispatch from `wWinMain` without creating TranscribeDlg. Add Windows/ATL tests for startup/lifetime/path identity/publication and run the corrected exact-SHA pair.


## Patch 125 review correction and exact-SHA validation — 2026-12-27 22:54 CET

- Post-implementation review found a settings-resolution edge case before accepting CI: the first mapping draft rejected `resolvedLanguageKey == UINT32_MAX` even when the CLI did not specify a language and the saved language should be used. This would incorrectly reject an otherwise valid request when the host only resolves explicit CLI language codes.
- Corrected in `916ece3a99fb438524cf18c28299917b05e48c45`: the resolved CLI key is required only when `languageSpecified` is true. Portable tests now assert both that omitted language retains the saved language even if no CLI key is resolved, and that an explicit invalid language is rejected. This is a review-detected correction, not a CI failure; no failure is being hidden.
- The first candidate workflows on `450b563d729f89df792bdad52db6f77dcf53b04c` were already running when the correction was made and are not the acceptance pair. The corrected exact-SHA pair is Reliability #52171335053 and Build Examples #52171335093, both triggered on `916ece3a99fb438524cf18c28299917b05e48c45`. At this checkpoint both were still running; Reliability jobs `161326908592` (Windows) and `161326908922` (portable ASan/UBSan) and Build Examples job `161326909108` (Release x64) had no reported failure. Reliability was beginning portable logic tests and replay; Build Examples had completed SDK/WebView2/ONNX/Silero setup and was compiling shaders.
- Do not accept Patch 125 until both exact-SHA workflows complete successfully, cumulative replay/source parity passes, the ATL and portable sanitizer tests pass, app and both Vulkan CLI builds pass, and the resulting package/artifacts are inspected. Patch 125 remains an in-progress configuration/startup milestone; the actual `wWinMain` headless execution path is still not implemented.


## Patch 125 Release artifact evidence — Build Examples passed, Reliability pair pending — 2026-12-27 23:06 CET

- Build Examples #52171335093 completed SUCCESS on exact source SHA `916ece3a99fb438524cf18c28299917b05e48c45`; Release x64 job `161326909108` completed successfully. Reliability #52171335053 is still running on that same SHA; its portable ASan/UBSan job `161326908922` passed, Windows ATL/CComObject tests passed, app/managed builds passed, and both Vulkan engine steps are in progress/completing. The pair is not closed until Reliability Windows job and artifact collection pass.
- Build Examples artifacts: `WhisperDesktop-release-x64` ID `18000729140`, 39,745,369 bytes, outer SHA-256 `1f955834c502bab4cee9efdb4ddb307dc155fee542ac699d58d5b39d9f974bef`; `WhisperDesktop-x64` ID `18001640912`, 39,600,403 bytes, uploaded digest `42441f9696cedb1cbc8a89c9d2dd8ce8f7ff4e571fd2ddc56fb0bea9c9e7f208`; `main-x64` ID `18000607761`, 502,157 bytes, uploaded digest `d5f1ba46cf95ad8d3ae335368ff7ec7cd9bf4c3881e42460988432b35a56a004`.
- Independently downloaded release artifact #18000729140 and verified its outer ZIP digest. It contains exactly three files: `WhisperDesktop.zip` (39,856,998 bytes), `main.zip` (504,180 bytes), and `SHA256SUMS.txt` (162 bytes). The nested SHA-256 values match the checksum file: `WhisperDesktop.zip` = `e282d57a77b87c1881acbd8dcf4ed289b96bea979b61acb1e43b5715fad8cab6`; `main.zip` = `c4df8d742d7d99bdca1f185a71725ac8c5b06ceb40b708dac048def4bf054aa6`.
- The application ZIP has 15 entries. Required runtime files, both Vulkan CLIs, `engines.manifest`, ONNX Runtime and Silero VAD are present. Manifest binary hashes match the actual packaged executables: classic `vulkan/whisper-cli.exe` = `551f66fb603ca08681278bbcd4b04dc2aa80fe295ad70a2fb31e6e5fec593dcb`; GGUF `gguf-vulkan/transcribe-cli.exe` = `7498f115c9c6a2785fe3e8ec9f26989736fa3b07b4d3decff6786a04ca30ce26`. Silero VAD is 2,327,524 bytes and SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. Independent ZIP scan found no `.bin`/`.gguf` model weights and no CrispASR files. The workflow's package verification also enforces exactly the three approved engine executables and the required manifest/runtime/VAD files.
- This confirms release packaging for the Patch 125 candidate; it does not make Patch 125 complete or establish 92C. Await Reliability #52171335053 on the same SHA, then inspect its test artifact and close this mapping slice only if all jobs and package checks pass.


## Patch 125 configuration-mapping slice — exact-SHA CI and artifact closeout — 2026-12-27 23:16 CET

- **Validated implementation source SHA:** `916ece3a99fb438524cf18c28299917b05e48c45`. Source implementation commits: `03929e9d0975209a256fc85880ba058762ca40f7` (configuration mapping + tests) and `916ece3a99fb438524cf18c28299917b05e48c45` (language-resolution correction). Replay metadata/workflow commit: `450b563d729f89df792bdad52db6f77dcf53b04c`. Changed files: new `Examples/WhisperDesktop/HeadlessJobConfiguration.h`; `Tools/PortableTests/ManagementLayerTests.cpp`; `Examples/WhisperDesktop/WhisperDesktop.vcxproj` and `.filters`; `patches/expected-files.txt`; new `patches/125-headless-job-configuration.patch`; and `.github/workflows/reliability-test.yml`.
- **Corrected exact-SHA pair:** Reliability #52171335053 and Build Examples #52171335093 both completed SUCCESS on the identical source SHA above. Reliability Windows job `161326908592` and portable ASan/UBSan job `161326908922` both succeeded with no failed steps; Build Examples Release x64 job `161326909108` succeeded with no failed steps. Both exact event-SHA checkout checks passed.
- Reliability verified cumulative clean-source patch replay/source parity including Patch 125; serializer and both DTW regression suites; ATL module/CComObject lifetime tests; ONNX Runtime and pinned Silero verification; DirectCompute shader compile/regeneration; WebView/editor checks; WhisperDesktop and main examples build; managed interop; classic whisper.cpp Vulkan CLI; isolated transcribe.cpp/GGUF Vulkan CLI; and test source/binary artifact uploads. Portable ASan/UBSan passed portable tests, serializer benchmark smoke, management-layer tests (including the new mapping tests), engine manifest tests and Stage 3 tests.
- Build Examples passed application build, classic Vulkan CLI, transcribe.cpp/GGUF Vulkan CLI, binary collection, release ZIP creation and content/checksum verification. Release artifact `WhisperDesktop-release-x64` ID `18000729140`, 39,745,369 bytes, outer SHA-256 `1f955834c502bab4cee9efdb4ddb307dc155fee542ac699d58d5b39d9f974bef`. It contains `WhisperDesktop.zip` (39,856,998 bytes), `main.zip` (504,180 bytes), and `SHA256SUMS.txt`; nested hashes match: `e282d57a77b87c1881acbd8dcf4ed289b96bea979b61acb1e43b5715fad8cab6` and `c4df8d742d7d99bdca1f185a71725ac8c5b06ceb40b708dac048def4bf054aa6` respectively.
- Independently downloaded Reliability test artifact `WhisperDesktop-test-x64` ID `18000658125`, 39,600,388 bytes, SHA-256 `ffed9995f3f7d0eb842de10f36d26449127b9f3db233edb4bfcb740dee90f5d7`. It contains exactly 15 entries. Its manifest hashes match the packaged classic CLI `2bc7522f8737cfcda5b039069e6fe1c8f05b2eb992e60cb4e77960f5abd05af5` and GGUF CLI `d00c39eeb7b17082dce3d2194a14c46cf6151e09c1a91ccc5db8c1cecd21ba67`. Silero VAD is 2,327,524 bytes, SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. Independent scan found no `.bin`/`.gguf` model weights, CrispASR or Parakeet.
- The Release package has the same 15-entry app payload and its own manifest hashes (classic `551f66fb603ca08681278bbcd4b04dc2aa80fe295ad70a2fb31e6e5fec593dcb`; GGUF `7498f115c9c6a2785fe3e8ec9f26989736fa3b07b4d3decff6786a04ca30ce26`), which were independently matched to its packaged binaries. Silero VAD hash matched the pinned model. No model weights or CrispASR were found.
- The first candidate pair on `450b563d...` also passed, but was not used for acceptance because the subsequent review correction was necessary. The review correction fixed a real edge case: only an explicitly supplied CLI language requires a resolved CLI language key; omitted language must use the saved preference. The corrected pair on `916ece3...` is the accepted evidence. There were no CI failures on the corrected pair.
- **Scope boundary:** this closes only the Patch 125 saved-setting/CLI-to-configuration mapping slice, not all of Patch 125 and not 92C. The actual `wWinMain` parser dispatch, headless-safe AppState startup, native language-code resolution at the host boundary, model path override/load semantics, canonical Windows path/file identity checks, JSON progress/stage/result/error output, Ctrl+C cancellation, deterministic exit codes and a real no-dialog transcription run are still outstanding.
- **Next Patch 125 slice:** split `AppState::startup` into GUI and headless-safe paths (skip common controls, CircleIndicator, debug-console UI initialization and MessageBox reporting in headless mode while retaining COM/registry/Media Foundation lifetime); implement the native language-code resolver; validate canonical input/output/model/VAD paths and file identity; add JSON event output and console cancellation; then wire `wWinMain` to execute the existing `HeadlessTranscriptionJobExecution` and `TranscriptionJobHost` pipeline without constructing `TranscribeDlg`. Keep the GUI startup path unchanged. Add Windows/ATL tests for dispatch, startup failures, cancellation, output publication and COM/model-session lifetimes before the next exact-SHA pair.


## Patch 125 — headless command-line entry integration, exact-SHA validation and artifact closeout — 2026-12-27

**Validated source checkpoint:** `4d63dab24d4b35fd8bb839c2195c00faa7973b6a`. At source reconciliation this was also the live branch tip. A documentation-only reconciliation commit follows and does not change this validated source checkpoint.

### Integrated implementation

- `HeadlessCommandLineHost.h` maps CLI requests and saved preferences to the immutable engine configuration, validates canonical input/output/model/VAD paths and file identities, uses the existing `AppStateVulkanModelSessionFactory`, `HeadlessTranscriptionJobExecution`, `TranscriptionJobComposition`, `TranscriptionJobHost` and `OutputTransaction`.
- `AppState::startup(bool headless)` retains COM, registry and Media Foundation startup while skipping GUI-only common-controls, debug-console, custom-control and icon setup.
- `HeadlessEngineExecutionEvents.h` provides JSON Lines output and is portable-test-safe: Windows console APIs are guarded to Windows builds; non-Windows test builds use inert console stubs.
- `WhisperDesktop.cpp` dispatches command-line arguments in `wWinMain`; the no-argument GUI dialog flow remains intact. The headless path does not construct `TranscribeDlg`.
- `HeadlessWindowsPathValidation.h` checks canonical paths and file identity to prevent input/output alias overwrite. The CLI has explicit output replacement semantics, deterministic error exits and a Ctrl+C cancellation handler.
- This is not a second engine or output framework. Existing Vulkan execution, audio preparation, review/audit and transaction implementations remain authoritative. CrispASR remains unsupported by the CLI and absent from the bundled package.

### Exact-SHA CI evidence

- Reliability [#52180902881](https://github.com/soul7hu/WhisperDesktop/actions/runs/52180902881) passed on `4d63dab...`:
  - Windows job `161357867162`: all 33 steps passed, including exact-SHA checkout, cumulative patch replay/source parity, serializer smoke, both DTW suites, ATL/CComObject tests, ONNX Runtime and Silero verification, shader compile/regeneration, source ZIP, WebView/editor checks, app/interop build, classic Vulkan CLI, isolated GGUF Vulkan CLI and artifact upload.
  - Portable job `161357866939`: all 15 steps passed, including ASan/UBSan portable and management-layer tests, serializer benchmark smoke, engine manifest tests and Stage 3 tests.
- Build Examples [#52180902924](https://github.com/soul7hu/WhisperDesktop/actions/runs/52180902924) passed on the same SHA. Job `161357867156` completed all 21 steps, including Release x64 app, classic whisper.cpp Vulkan, transcribe.cpp/GGUF Vulkan, binary collection, ZIP/checksum verification and artifact uploads.

### Failure history and corrections (retained)

- Initial Patch 125 integration source `a836d409981d4ffa00c90eb46ca28e6ec55e272a`: Reliability #52175038798 failed portable compilation because `HeadlessEngineExecutionEvents.h` unconditionally included Windows.h. Reliability Windows replay failed because Patch 125 replay metadata omitted the new host/path-validation files and the changed `AppState.h`/`WhisperDesktop.cpp`; Build Examples #52175038750 then compiled the replayed old entry point and reported missing `request`, `parseArguments`, `HeadlessJob`, `HeadlessEngineExecutionEvents` and `HeadlessCommandLineHost` symbols. The Build Examples failure was caused by replay omission, not a separately established enum compiler defect.
- Correction source commit `8daba120e60bc5ac939446f665c68d97c61de8f5` guarded Windows console APIs and added portable stubs, corrected the engine-choice integer comparison, made the management-layer namespace explicit, and added the new command-line host and entry point to Patch 125 replay metadata and `expected-files.txt`.
- Reliability #52180605827 on `8daba120...` passed portable ASan/UBSan but failed replay parity because `AppState.h` and `HeadlessWindowsPathValidation.h` were still omitted from the Patch 125 manifest. Build Examples #52180605800 passed on that SHA, but it was not an exact-SHA paired pass.
- Replay metadata correction commit `4d63dab24d4b35fd8bb839c2195c00faa7973b6a` added both missing paths to `patches/125-headless-job-configuration.patch` and `patches/expected-files.txt`. The corrected exact-SHA pair above then passed. No failure was erased or reclassified as transient.

### Release artifact and package evidence

- Build Examples release artifact `WhisperDesktop-release-x64`, ID `18004947810`, size 39,760,948 bytes; downloaded outer ZIP SHA-256 `a1a657db5c115d1fa1768949e6931e99516f3fba5f65660751a562de68a95d2e`.
- Nested `WhisperDesktop.zip`: 39,872,204 bytes, SHA-256 `dec8392c6de0100582c05571ed6540388335d1107d47b500bbe0f1eef9442e3e`. Nested `main.zip`: 504,178 bytes, SHA-256 `6940038595529f3a878a1dd1bc552c197239ec5a3256dd22c65ad32b821a609a`. Both matched `SHA256SUMS.txt`.
- Application ZIP has exactly 15 entries. `engines.manifest` (SHA-256 `4bc2805045f9992d851ecaba7035d81a2e12f392c7d7b737e85ddbb7abf29cb5`) contains exactly WHEM v1 plus:
  - classic `vulkan/whisper-cli.exe`: `0822926216e9451576e8456207e3070f245070667b55ca58bcb4f88b43899c54`;
  - GGUF `gguf-vulkan/transcribe-cli.exe`: `be36b746e031e7e54f3f11c67800efb4e8a107dd1ed0e3852baea120754b37c0`.
- Release app hashes: `WhisperDesktop.exe` `fc592ba529a05b56114c32679c82590add0f68f87925c8bb6c89ae67d96cce7e`; `Whisper.dll` `e0875a6afef6231954d0b1a47620e3304339f326e8b66eaa2099c3e699b00aa1`.
- Bundled `silero_vad.onnx`: 2,327,524 bytes, SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`.
- Independently downloaded Reliability test artifact ID `18004711940`, size 39,615,125 bytes, outer ZIP SHA-256 `b546fcc874cd089e94e4f899b7437b5395021853b67ec91a72a735cec51dcb3f`. Its 15-file manifest matches its own binaries: classic `7c8b91b736c69b3c7365675bbcbcc049c1f9ce5c8344ed3ae5a707a74245d297`; GGUF `04a0865db0b15cab56c495be6954a09b79e84977f16bbeb0d153b0d08c007693`. Its Silero hash matches the pinned model.
- Both app and test ZIP scans found no `.bin`/`.gguf` model weights, CrispASR or Parakeet. Release PE version strings are `1.0.0.0`. The package contains the built-in Whisper app plus exactly the two approved external Vulkan CLIs and required VAD/runtime files.
- Other artifacts: Build Examples `WhisperDesktop-x64` ID `18005615569` (39,615,148 bytes; downloaded ZIP SHA-256 `41f12b0eb67ba21f3595a3b9456a1e2ad326ecad42f9efbed38a61d7aa19574d`); `main-x64` ID `18005665327` (502,156 bytes; downloaded ZIP SHA-256 `032edd120e6dab448a2f51bcd60d4ec89260147952bd5add0c2995575149d87d`); Reliability source ZIP ID `18003643557` (14,655,200 bytes; downloaded SHA-256 `fc3624d0bf8f8e405688115a47e1268939062cff5a70900490cd52f2a7870993`).

### Remaining boundary

Patch 125's CLI entry and shared headless execution wiring are implemented and exact-SHA CI/package validated. This does **not** close 92C: CI has not performed a real no-dialog transcription using a real model/audio file; it does not prove Ctrl+C handler race safety, path-identity edge cases, saved model selection for all three engines, runtime GPU use, or result/error event semantics end-to-end. These are the next 92C validation and correction tasks. 92D, Model Manager completion, CUDA selective loading, physical GPU/audio acceptance and overall overhaul remain open.


## Patch 126 — headless Ctrl+C lifetime synchronization and exact-SHA closeout — 2026-12-27

**Source commit and validated checkpoint:** `5041e7cafd229dae956efdcc30083b5d36951b44`. At source reconciliation this was also the live branch tip. A documentation-only reconciliation commit follows; it does not change application source.

### Implementation

- Added `Examples/WhisperDesktop/HeadlessCancellationRegistration.h`.
- Added `IHeadlessCancellationTarget`, `HeadlessCancellationGate` and RAII `HeadlessCancellationRegistration`. The console callback acquires a shared SRW lock while borrowing the job target; teardown clears the target under the exclusive lock, waiting for any callback already in flight, then unregisters the handler. New callbacks during unregister see a null target.
- `HeadlessTranscriptionJobExecution` implements the cancellation-target interface. `HeadlessCommandLineHost` no longer publishes a raw atomic pointer or directly manages the console callback. The registration object is scoped after the job object, so it is destroyed first even on exceptions; explicit reset happens after `execution.run()`.
- Added ATL regression `testHeadlessCancellationGateLifetime`: it blocks inside a cancellation callback, begins concurrent teardown, verifies teardown cannot finish while the callback borrows the target, releases the callback, then confirms no cancellation callback can reach the target after clear. The test passed in CI.
- Registered the new header in the Visual Studio project/filters, `patches/expected-files.txt`, and cumulative replay manifest `patches/126-headless-cancellation-lifetime.patch`. Reliability workflow replays Patch 126 from the exact post-Patch-125 tree. No duplicate execution or output framework was introduced.
- Changed files: `.github/workflows/reliability-test.yml`, `Examples/WhisperDesktop/HeadlessCancellationRegistration.h`, `Examples/WhisperDesktop/HeadlessCommandLineHost.h`, `Examples/WhisperDesktop/HeadlessTranscriptionJobExecution.h`, `Examples/WhisperDesktop/WhisperDesktop.vcxproj`, `Examples/WhisperDesktop/WhisperDesktop.vcxproj.filters`, `Tools/AtlModuleTests/AtlModuleTests.cpp`, `patches/126-headless-cancellation-lifetime.patch`, `patches/expected-files.txt`.

### Exact-SHA CI

- Reliability [#52189455818](https://github.com/soul7hu/WhisperDesktop/actions/runs/52189455818) passed on `5041e7c...`:
  - Windows job `161385485276` passed all steps, including exact-SHA checkout, cumulative patch replay/source parity, serializer smoke, DTW suites, ATL/CComObject tests (including the new callback-lifetime race test), ONNX Runtime/Silero verification, shader regeneration, app/main build, managed interop, classic whisper.cpp Vulkan CLI, isolated transcribe.cpp GGUF Vulkan CLI, and artifact upload.
  - Portable job `161385485662` passed all 15 steps, including ASan/UBSan portable, management-layer and Stage 3 tests, engine manifest tests and serializer smoke.
- Build Examples [#52189455855](https://github.com/soul7hu/WhisperDesktop/actions/runs/52189455855) passed on the same `5041e7c...`; Release x64 job `161385485532` passed all 21 steps, including the main application, classic whisper.cpp Vulkan, transcribe.cpp GGUF Vulkan, binary collection, release ZIP/checksum verification and artifact upload. The GitHub release attachment step was skipped because this run was not a release event.
- No failures occurred in this Patch 126 exact-SHA pair. No correction commit was required.

### Artifact inspection

- Reliability test artifact `WhisperDesktop-test-x64`, ID `18008680824`, 39,615,617 bytes, downloaded outer ZIP SHA-256 `89d3c6cf068e02191d13cdd8d8bd23dc958ee756b46563afd00e8735003d47b6`. Exactly 15 files. Manifest SHA-256 `9ea5e9db50c29f940082b5416e61ca2d6733f4b7ccd790d8ccc7076421792f32`; classic CLI `704407683d66fac7ee705e3f1e8b0647993599d04d7941ecbb80a1a6af8c294a`; GGUF CLI `67f341c125b52eb9ea43304afe787279b6ebdbca6a0234ef7abe1c6aa94d6546`; app `WhisperDesktop.exe` `8b49eb2290ba32e5bb714f482bb89491381a23201b5850e6ea40bb14f74de458`; `Whisper.dll` `139496037ca94a517c1a087088863830a78757d649afc9fb91dbb630f7e28ced`.
- Build Examples release artifact `WhisperDesktop-release-x64`, ID `18007569159`, 39,760,896 bytes, downloaded outer ZIP SHA-256 `1f223234227a229b8fb13d4d25911d5b317bad4112c33181c47b942c6efaa4dc`. It contains `WhisperDesktop.zip`, `main.zip`, and `SHA256SUMS.txt`. Nested checksum verification passed: `WhisperDesktop.zip` 39,872,639 bytes, SHA-256 `b4931ff15a9db937c19b6accd01ffc570c12f90279557fad6c55a44273a66437`; `main.zip` 504,183 bytes, SHA-256 `ba8a274d5ebd64d24170acb28ec1b980cd7820743e169c7c06f6ac1e0c266404`.
- Release app ZIP has exactly 15 entries. `engines.manifest` SHA-256 `2c80cf68186bf4c5c99653ecbb2b518a5277e507c91e4dc5e87d6586e43f41be` matches its own binaries: classic CLI `deb75e15a3636b9fe6288f96ef60dbaf29736d4842221ce47b6cbe527418e7a1`; GGUF CLI `05849dedc683f42aa51a82e585ceab467d00adbe92e419e8d317a2d8a1abc2b2`. Bundled Silero VAD: 2,327,524 bytes, SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. Release `WhisperDesktop.exe` SHA-256 `68d028fca412b2ec3ff3d2a8ae8976a5aee961a35a608515b260aa38cee2049d`; `Whisper.dll` `d2c7a7e5c250d255fb8df7ce01eefad2d5c56859ccb33b374029aefbe783b31c`.
- The release PE resource strings were inspected directly: `FileVersion=1.0.0.0`, `ProductVersion=1.0.0.0`. The app and Reliability ZIPs contain no `.bin`/`.gguf` model weights, CrispASR or Parakeet. Package contents retain the built-in Whisper app plus exactly the two approved external Vulkan CLI engines and required runtime/VAD files.
- Build Examples `WhisperDesktop-x64` artifact ID `18008760940`, 39,615,641 bytes, downloaded SHA-256 `358f904790a40a30c818f3d24aafa1b7940b688af39269eec1bc0bc2fc67c221`; its 15-file manifest matches its own binaries and it contains no weights/CrispASR/Parakeet. Build Examples `main-x64` artifact ID `18009265105`, 502,159 bytes (not separately downloaded; release `main.zip` was independently checksum-verified).

### Next 92C work

Patch 127 is implemented and exact-SHA validated. The immediate remaining gap is now a real no-dialog transcription on the user's Windows machine, not another compile-only test. After the latest d248d6b Reliability/Build Examples pair completes, run `Tools/HeadlessSmokeTest.ps1` using the confirmed local `ggml-medium.bin` and repository `SampleClips/jfk.wav` with `builtin` and `whispercpp-vulkan`. Review the JSONL, SRT, no-overwrite and hard-link evidence; optionally run `-VerifyReplaceOutput`. Then test a real OS Ctrl+C/Break during a longer live transcription and verify stopped exit code 130 and no partial transcript publication. 92C remains open until those device-level tests pass. 92D, Model Manager completion, CUDA selective loading, Persian GGUF integration and overall overhaul remain open.


## Patch 127 — explicit CLI model-path synchronization and Windows path-safety tests — 2026-12-28

**Source commit / validated checkpoint:** `6f6de7fb12b8acb496d94ff276a0e18f2b9a3bfa`.

- Added `HeadlessModelPathPolicy.h`, a WTL-free policy that updates the same canonical path, file-size and found fields consumed by the AppState-backed model session while preserving the selected model implementation/backend.
- `HeadlessCommandLineHost` applies the already-validated `--model` path before `AppState::reloadModel()`; the model-session restore path therefore uses the exact canonical file used by immutable engine configuration rather than stale registry metadata.
- ATL test `testHeadlessModelPathAndWindowsValidation` covers canonical input/output/model/VAD paths, implementation-setting preservation, existing-output conflict and replacement, hard-link input/output identity rejection, and missing input/model/VAD files.
- Reliability [#896](https://github.com/soul7hu/WhisperDesktop/actions/runs/52208593467) and Build Examples [#516](https://github.com/soul7hu/WhisperDesktop/actions/runs/52208593574) both passed on the exact same SHA. Reliability Windows job `161446839138` passed all 33 steps; portable ASan/UBSan job `161446838579` passed all 15 steps. Build Examples Release x64 job `161446839070` completed with 21 successful steps (the optional release-attachment step was skipped by design).
- Reliability artifact `WhisperDesktop-test-x64`, ID `18015762031`, 39,615,621 bytes, outer ZIP SHA-256 `9fc1a9841412d80fa1bb4ae9fe5d498d556bc7b4d80cf87993663cba19aa1884`. Its 15-file package contains the app, Whisper DLL, ONNX Runtime, Silero VAD, classic Vulkan CLI, GGUF Vulkan CLI and notices/licenses. Its manifest hashes match the two packaged CLI binaries: classic `b176d644f0237704f10d1a7f453c193452d356ce2c17d11634e64412d7472782`; GGUF `eea4d790baad1e768eaa5f02e4058cb526408ea510d132027e0b3b4cb3717087`. Silero VAD SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`.
- Build Examples release artifact `WhisperDesktop-release-x64`, ID `18015457545`, 39,760,883 bytes, outer SHA-256 `b9f8e6d317c6241d1c4c3be3a4c5cce16ad40094c695bdd82f605fbc98f56723`. Its nested `WhisperDesktop.zip` SHA-256 is `3a397b5aacca7b2f2d9d2442ead6cab65b24394bb5c58cc6c2d7ddb53c7391b1`; `main.zip` SHA-256 is `2c8ef8897f9b73440574cf8ff75c4a288fd0e0455ccc4a6ca3a4dc13aa17f075`. The 15-file application ZIP manifest matches classic CLI `16de7f434d4f23f734aa3bb71482f8f969076cacad0d0d22898695e9b7ea45e5` and GGUF CLI `caddd2b515c41ae6ce78a35909690a5575d2d82d730fb75549766e3c43bb27bd`; Silero hash matches. Both packages contain no model weights, CrispASR or Parakeet. Version checks in CI and package strings retain 1.0.0.0.
- Patch 127 closes the explicit model-path synchronization and path-policy unit-test gap. It does **not** close the real no-dialog execution, live Ctrl+C or physical-GPU acceptance gap.

## Patch 128 — redirected JSONL capture and real headless smoke harness — current validation pending

**Implementation commits:** `8dcbc1677a251e1f8cac4260aefc62e056f416e5`, `530b7b02b029f1bebc5f0e11f3c611e9750163a0`, `23a42cce00df5e3093a3aa102847dd9058566721`, `6badfbdf78143d59e413032877783f0ecbb5526b`, `d248d6b0e09c698872faafac3d60372b12304592`, `8fa2a004cd26411e4078feee0e39cfbb46766509`.

- `HeadlessEngineExecutionEvents::attachParentConsole` now saves inherited stdout/stderr handles, attaches to the parent console so Ctrl+C/Break reaches the registered cancellation handler, then restores the inherited handles with `SetStdHandle`. This keeps console cancellation and redirected JSONL capture working simultaneously.
- Static no-dialog source audit: `wWinMain` takes the CLI branch before the GUI branch, calls `AppState::startup(true)` and returns `HeadlessCommandLineHost::run`; headless startup skips common-control initialization, the app console logger and `CircleIndicator` registration, and does not construct `TranscribeDlg`. The shared `CHECK` macro returns HRESULT directly rather than showing a fatal-error dialog. This confirms the intended no-dialog control flow at source level, but is not a substitute for the real local transcription run.
- Added `Tools/HeadlessSmokeTest.ps1`. It launches the actual GUI-subsystem executable through its CLI entry with stdout/stderr redirected, parses the JSONL event stream, requires a started and result event, requires exit code 0 and `transcriptPublished=true`, and validates a non-empty timestamped SRT file.
- The harness then repeats the request without replacement and requires exit code 4 while proving the existing transcript SHA-256 is unchanged. It creates an NTFS hard-link alias from the audio input to an output-looking path and requires exit code 3 while proving the original audio bytes are unchanged. `-VerifyReplaceOutput` optionally performs a second real transcription to prove explicit replacement works.
- A timeout and process main-window check make the harness fail rather than hang or silently create a top-level UI window. The script accepts local model/audio paths; model weights are not downloaded or bundled. Default audio is the tracked `SampleClips/jfk.wav`. Classic whisper.cpp Vulkan requires `.bin`; transcribe.cpp Vulkan requires `.gguf`.
- The Reliability workflow now cumulatively replays Patch 128 and parses the PowerShell script before building. Latest source-changing HEAD at this reconciliation is `8fa2a004cd26411e4078feee0e39cfbb46766509`; Reliability #132 (`52210511203`) and Build Examples #132 (`52210511267`) are still running on the prior d248d6b source. The new exact-SHA pair on 8fa2a004 has started: Reliability #133 (`52211473865`) and Build Examples #133 (`52211473811`). Earlier descendant runs on `8dcbc16`, `530b7b0`, `23a42cc` and `6badfbd` remain in progress; none is counted as a paired pass.
- **Not yet executed:** the script has not run against the user's local model on the physical RTX 3050 Ti. The no-dialog real transcription and real OS Ctrl+C/Break acceptance remain open until local evidence is produced. The smoke script disables VAD and audio verification to isolate the base transcription path; those remain part of 92D integration validation.





## Latest reconciliation — 2026-12-28 CUDA selector and bundled Silero VAD

### Exact-SHA evidence
- d08f253f76e7d6f3916762b12db3af701cc7b354: Reliability #970 (52339263306) passed Windows 33/33 and portable ASan/UBSan 15/15; Build Examples #590 (52339263248) passed all applicable steps. Windows job 161878054802, portable job 161878053823, Build Examples job 161878054665.
- 46cb338614b10c6307a011cecfa667fe1b8893f9: Reliability #971 (52341688537) and Build Examples #591 (52341688521) were still running at this reconciliation. Portable sanitizer passed; Reliability Windows was on the classic Vulkan CLI build and Build Examples was on the same CLI build. No failures reported. A running job is not a pass.
- Build Examples #590 artifacts: release x64 artifact 18067579534, 39,822,789 bytes, digest `sha256:ddc83d4be7ae6b2ce6e70f4ef42e4bb88eef14868bbe23243fbb0f53edf4810b`; app test artifact 18068028703, 39,677,664 bytes, digest `sha256:a29ae1dee4b4aa14aaf95d9410580515634bf1d43e1dcd89a24f7e9b1ac35727`; main artifact 18068837911, 502,157 bytes, digest `sha256:62ab9249f60165ed2fd0e457600d2a31bf8aab18a465cb7d7e185829321ec8d1`. Build workflow package verification and upload passed; artifacts were not downloaded independently.

### CUDA selection versus readiness
- TranscribeDlg selector explicitly adds `whisper.cpp CUDA (GGML)`; selection index 4 maps to EngineChoice::WhisperCppCuda. Headless parser and smoke/cancellation scripts accept `whispercpp-cuda`.
- EngineBinaryIdentity keeps classic CUDA Planned; no CUDA executable build/package step exists in .github/workflows/build.yml. VulkanJobExecutor rejects CUDA before the Vulkan command/result adapter. This is fail-closed and intentional.
- Pinned whisper.cpp v1.9.6 commit `96ec4d9823e9d0211944172da35f9f29134af990` supports `--device` and `--no-gpu`; CUDA execution must use a separate backend-specific adapter. Do not send CUDA through Vulkan argument or result parsing.
- Resolver recursively enumerates Toolkit bin DLL candidates, follows only PE imports, checks AMD64 architecture, core CUDA 12.4+ file versions, System32 nvcuda/driver API and device enumeration, then builds a child PATH from resolved dependency directories. It does not yet package/load CUDA or prove a real inference.

### Silero VAD
- GUI normal run, queue, drag/drop and headless saved-default resolve the bundled model beside WhisperDesktop.exe. Stale registry VAD paths are ignored; explicit `--vad-model` remains an override.
- Commit 46cb338614b10c6307a011cecfa667fe1b8893f9 changes the last GUI missing-model message from a browse instruction to a bundled application-folder error.
- Build Examples #590 passed pinned Silero download/hash verification and release ZIP validation.

### Human artifact and local inputs
- Exact Build Examples #547 artifact remains human-only: artifact ID 18038728641, digest `3d53ea54f5e1483234d259a31acd019883f9ffc27ca57a021c129271e5b60b9a`, run 52266915469. Expected ZIP path remains absent. An older extracted folder exists, but its engines.manifest timestamp predates #547 and it is not used.
- SampleClips contains jfk.wav and columbia.wma. Compatible Whisper model weights were not found in the standard local paths checked; no Persian recording is present.
- The discovered local llama CUDA runtime bundle is not a full Toolkit root: no bin/include/nvcc.exe, and CUDA_PATH is unset. Do not mistake it for the selected Toolkit folder.

### Remaining acceptance
92C is not complete. Real Built-in inference, real classic Vulkan inference, actual-app CTRL+BREAK during longer inference, exit 130 and full output/audit cleanup, and physical GPU/backend confirmation await the exact #547 artifact and compatible model. Persian GGUF awaits a Persian model and recording. CUDA still needs a dedicated command/result/chunk adapter, reproducible CUDA build/package, device-selection contract tests and real hardware validation. Model Manager, installer/portable, Explorer drag/drop and 92D remain open.




## Latest reconciliation — 2026-12-28 VAD smoke, CUDA selection and exact-SHA status

### Exact-SHA evidence
- d08f253f76e7d6f3916762b12db3af701cc7b354: Reliability #970 (52339263306) passed Windows 33/33 and portable ASan/UBSan 15/15; Build Examples #590 (52339263248) passed package verification/upload.
- 46cb338614b10c6307a011cecfa667fe1b8893f9: Reliability #971 (52341688537) and Build Examples #591 (52341688521) passed. Reliability Windows 33/33, sanitizer 15/15; both Vulkan CLIs and package verification passed.
- 7dae7a73c703d5ccb1ebc28b9318ffe3d88c8d64: Reliability #972 (52343284791) + Build Examples #592 (52343284866) still in progress at last check. Sanitizer passed; Windows jobs were building transcribe.cpp GGUF Vulkan.
- 30bf9f3c41792e63cb698a075aa2162bc0c7e02b: Reliability #973 (52343765572) + Build Examples #593 (52343765602) still in progress at last check. Sanitizer passed 15/15; Windows jobs were building classic whisper.cpp and transcribe.cpp Vulkan CLIs. No failures reported. Active runs are not passes.

### Resolved failures
Reliability #968 (52338117130, f5bdc8a) and #969 (52338766858, 095ff0d) failed only at the ATL test step. The test expected two engine probes, but CUDA discovery added a third backend. d08f253 updated the test to record and assert the three-backend order (classic Vulkan, classic CUDA, GGUF Vulkan). Build Examples #588 (52338117147) and #589 (52338766787) passed; descendant #970/#590 passed. Do not erase the failure history.

### Bundled VAD and smoke harness
- GUI normal run, queue, drag/drop and headless saved-default resolve the bundled model beside WhisperDesktop.exe. Stale registry VAD paths are ignored; explicit `--vad-model` remains an override.
- Commit 30bf9f3 changes the main headless smoke run to require and pass the app-folder `silero_vad.onnx`; output-safety subtests remain VAD-free.
- Local synthetic smoke fixture passed for Built-in and CUDA selector values; JSONL events, SRT publication, no-overwrite, hard-link rejection, replacement and cleanup passed. The fixture used a placeholder VAD file and did not load ONNX.
- Local synthetic cancellation fixture passed CTRL+BREAK and exit 130 with no output/staging/audit leftovers. A deliberate `--leave-staging` fixture was rejected for `cancelled.srt.part.fixture`. These are not actual-app tests.
- Reliability #973 passed the PowerShell script parse/fixture-validation step so far; full run still active.

### CUDA selector versus runtime
TranscribeDlg explicitly adds `whisper.cpp CUDA (GGML)`; selection index 4 maps to EngineChoice::WhisperCppCuda. Headless parser and both smoke scripts accept `whispercpp-cuda`. EngineBinaryIdentity keeps CUDA Planned; no CUDA CLI build/package step exists and VulkanJobExecutor fails closed before Vulkan parsing. Pinned whisper.cpp v1.9.6 commit `96ec4d9823e9d0211944172da35f9f29134af990` uses `--device` for GPU selection and `--no-gpu` to disable GPU. A dedicated CUDA command/result/chunk adapter and reproducible CUDA build/package remain unimplemented.
The resolver inspects PE import closure, AMD64 architecture, core CUDA 12.4+ DLL versions, System32 nvcuda/driver API and device enumeration, then constructs a child PATH from resolved dependency directories. It does not prove a CUDA inference.

### Package and local prerequisite status
Build Examples #591 artifact metadata: release x64 artifact 18071246175, 39,822,106 bytes, digest `sha256:9cd2921c9965a5eb663dcb3f95b6497b15d72371c10c7c1774f8f07a21dc2453`; main artifact 18071001139, 502,154 bytes, digest `sha256:6af6083d6e2fe8a828d04b8bc6c36abdaec62f5614b73c4739db715abe71900b`; test artifact 18070392994, 39,677,697 bytes, digest `sha256:180f6aaca017db734f8bb7127d7e3228feffddb6689953f36369ddb2edd1bb52`. Package log verified bundled VAD hash, only approved executables, no model weights and no CrispASR. No CUDA CLI is included.
Exact Build Examples #547 artifact remains human-only: artifact ID 18038728641, digest `3d53ea54f5e1483234d259a31acd019883f9ffc27ca57a021c129271e5b60b9a`, run 52266915469. Expected ZIP path remains absent. An older extracted folder exists, but its engines.manifest timestamp predates #547 and it is not used. Compatible Whisper model weights and Persian recording input were not found in standard paths checked. The local llama CUDA runtime bundle is not a full Toolkit root (no bin/include/nvcc); CUDA_PATH is unset.

### Remaining acceptance
92C is not complete. Real Built-in inference, real classic Vulkan inference, actual-app CTRL+BREAK during longer inference, exit 130 and full output/audit cleanup, actual bundled ONNX VAD inference and physical GPU/backend confirmation await the exact #547 artifact and compatible model. Persian GGUF awaits a Persian model and recording. CUDA still needs its dedicated adapter/build/package and real hardware validation. Model Manager, installer/portable, Explorer drag/drop and 92D remain open.




## Exact-SHA reconciliation — 2026-12-28, source HEAD 3100d2ce07d6e5d47479f45cc80cc55f342c8c76

### Completed pairs
- #970 (52339263306) + #590 (52339263248), SHA d08f253f76e7d6f3916762b12db3af701cc7b354 — passed.
- #971 (52341688537) + #591 (52341688521), SHA 46cb338614b10c6307a011cecfa667fe1b8893f9 — passed.
- #972 (52343284791) + #592 (52343284866), docs SHA 7dae7a73c703d5ccb1ebc28b9318ffe3d88c8d64 — passed; Windows 33/33, sanitizer 15/15.
- #973 (52343765572) + #593 (52343765602), SHA 30bf9f3c41792e63cb698a075aa2162bc0c7e02b — passed.
- #974 (52345506000) + #594 (52345506033), docs SHA d0499835c9a96ed131e9fe0e7156210f1a0a519d — passed.
- #984 (52349785238) + #604 (52349785059), SHA 46cf8df6fad9552ef5b689fcc6b8c4d48b01a6b8 — passed.
- #985 (52352888027) + #605 (52352888171), SHA 5a7045215c3f1ad7a559399bc9c48a0e014dd22f — passed.
- #986 (52353250698) + #606 (52353250659), SHA ce4b86e2e3e0830f7711d1aa6590231cb6830f47 — passed.
- #987 (52354066469) + #607 (52354066494), SHA 16ce2fcfde2cd7916090ff57b62e1630f8a68981 — passed.
- **#988 (52356697447) + #608 (52356697501), exact current SHA 3100d2ce07d6e5d47479f45cc80cc55f342c8c76 — passed.** Reliability Windows job 161937916797: 33 successful steps; portable ASan/UBSan job 161937917404: 15 successful steps. Build Examples job 161937911793: 21 successful steps, including both Vulkan CLI builds, package ZIP verification and upload.

### Failure history and corrections
- #982 (52348902089) + #602 (52348902030), SHA 9e0222aad2cdd112e238223ed0a3d0d29a7cb6ad: Windows app build failed because LoadModelDlg referenced nonexistent/stale `loadScreenEngineChoice`, producing C3861 and switch/type errors. Commit e6c82e2 changed it to tested `modelScreenEngineChoiceFromIndex`.
- #983 (52348964668), SHA e6c82e25378db388d4c5a7edf539f1e85121c7ef: Reliability Windows failed during clean-source preparation due a PowerShell parser error in Patch 133 path array (missing comma before WhisperDesktop.cpp). Build Examples #603 on the same SHA passed. Commit 46cf8df fixed the comma; #984/#604 then passed.
- #968/#969: ATL test expected two engine probes after CUDA added classic CUDA as a third; d08f253 corrected the expected order.
- #985/#605: canonical extended \\?\ paths from GetFinalPathNameByHandle were rejected by Media Foundation URL source reader; normalize ordinary DOS/UNC paths where possible.
- #986/#606: ATL audio fixture was arbitrary text and could not be opened by Media Foundation; changed to a valid PCM WAV and added URL-open check.
- #987/#607: explicitly release IMFSourceReader before MFShutdown to avoid COM lifetime issue.
- #988/#608: cancellation harness now waits after incomplete progress and verifies child remains alive before CTRL+BREAK.

### UI, CUDA and three-engine contract
LoadModelDlg exposes Built-in Whisper, Auto Vulkan policy, classic whisper.cpp Vulkan (GGML), transcribe.cpp Vulkan (GGUF), and classic whisper.cpp CUDA (GGML). TranscribeDlg exposes CUDA selection too. CUDA is a compute backend for classic GGML, not a fourth first-class engine. Selection and parser support do not mean runtime works: no CUDA CLI is built/packaged and no dedicated CUDA command/result/chunk adapter exists; executor fails closed before Vulkan parsing. No CUDA inference is claimed.
Build Examples #608 verifies exactly the three approved packaged executables: WhisperDesktop.exe, vulkan/whisper-cli.exe, gguf-vulkan/transcribe-cli.exe. It rejects model weights, non-Silero ONNX files and CrispASR.

### Bundled VAD and synthetic smoke
The GUI and headless saved-default paths derive Silero VAD beside the app executable; stale registry paths are ignored; explicit CLI `--vad-model` is an override. Main smoke requires the app-folder VAD and passes it. Local positive synthetic fixture forwarded a placeholder file; negative fixture verified missing file blocks launch. No actual ONNX inference has run.
Local synthetic smoke verified JSONL events, SRT publication, no-overwrite transcript/audit preservation, hard-link protection, explicit replacement and staging/audit cleanup.
Local synthetic cancellation verified CTRL+BREAK delivery to a child console process, exit 130 and cleanup; a deliberate staging leak was detected. CI #988 parsed the PowerShell harness and passed a deterministic console process-group fixture with placeholder model/audio. This is not actual WhisperDesktop cancellation or inference.

### Build Examples #608 package evidence
Artifact metadata: `WhisperDesktop-release-x64` ID 18077740119, size 39,822,779 bytes, SHA-256 `11396c43e06dd8d0f748f6bb04d621610aa05c2961d6e3d27183559070ad13fd`; `main-x64` ID 18077925129, size 502,156, digest `8b426949747508831aa5f4ced3babf7f9ed2d92b44ed2efccec52f38bd3de10f`; test binary artifact ID 18075064471, size 39,677,558, digest `6d17aa320c920067a06f54af6842c1390ed5271e44dd65f98e14670aeff0f424`.
The Build Examples log shows ZIP-level checks for required files, exactly three approved executables, both CLI hashes, VAD pinned hash, manifest parity, and rejection of .bin/.gguf weights, extra ONNX and CrispASR. The artifact itself was not downloaded/independently inspected in this turn.

### Human prerequisite and 92C blockers
Exact #547 remains mandatory: Build Examples run 52266915469, artifact 18038728641, digest `3d53ea54f5e1483234d259a31acd019883f9ffc27ca57a021c129271e5b60b9a`. The user must download it through authenticated Actions to `C:\Users\HU\Documents\ChatGpt\WhisperDesktop-release-x64.zip`. Do not fetch it via tools or substitute the newer #608 artifact. The expected path was checked and remains absent. Compatible model weights were not found in standard paths checked.
92C remains open: real Built-in inference, real classic Vulkan inference, actual-app CTRL+BREAK during longer recording, exit code 130 and full output/audit cleanup, actual Silero ONNX inference and physical RTX 3050 Ti Vulkan confirmation. Persian GGUF needs its model and recording. CUDA adapter/build/package/runtime, Model Manager, installer/portable acceptance, Explorer drag/drop and 92D remain open.


## 92C real-world acceptance — 2026-12-28 (current-source Build Examples #608)

### Exact #547 human artifact: authenticated, inspected, but its executable is pre-path-fix
The user downloaded the exact Build Examples #547 artifact to the handoff path. Its outer SHA-256 is `3d53ea54f5e1483234d259a31acd019883f9ffc27ca57a021c129271e5b60b9a`, matching the expected digest. The nested package contains 15 files; app FileVersion/ProductVersion are 1.0.0.0; Silero VAD hash is `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`; manifest hashes match both CLI binaries; no model weights, extra ONNX or CrispASR executable are present.

Real Built-in and classic Vulkan attempts on this exact #547 package both failed before inference with HRESULT `0x80070035` (ERROR_BAD_NETPATH). The validated paths were extended `\\?\` paths rejected by Media Foundation. This is the defect corrected in source commit `5a7045215c3f1ad7a559399bc9c48a0e014dd22f` (normalize canonical paths to ordinary DOS/UNC spelling when compatible with Media Foundation). These #547 failures are recorded and are not counted as successful inference.

### Current-source #608 package used for acceptance (newer, not an older substitute)
Build Examples #608 was built from exact source SHA `3100d2ce07d6e5d47479f45cc80cc55f342c8c76`, after the Media Foundation path fix. Artifact ID 18077740119, size 39,822,779 bytes, SHA-256 `11396c43e06dd8d0f748f6bb04d621610aa05c2961d6e3d27183559070ad13fd`. This newer package was downloaded for current-source execution tests; it was not used to replace or misidentify #547. Its app version is 1.0.0.0, it contains 15 files, and bundled VAD hash matches the pinned value.

### Real Built-in Whisper inference — passed
- Actual packaged `WhisperDesktop.exe`, medium GGML model `ggml-medium.bin`, JFK WAV (11 seconds), English.
- Bundled `silero_vad.onnx` was enabled; report records `vadEnabled=true`.
- Exit 0; transcript published (149 bytes); JSONL started/stage/progress/segments/result events captured; no top-level window.
- Output safety passed: no-overwrite exit 4 preserved existing transcript and audit hashes; hard-link alias rejected (exit 3) without modifying input; explicit replacement passed (exit 0); no staging/audit temporary files remained after success, conflict, hard-link rejection or replacement.
- Transcript SHA-256 `AF2E38769A21BE260BE97670F273F6A9D28AD6BD67DC46CAD50F908D83706BAF`.

### Real classic whisper.cpp Vulkan inference — passed
- Actual packaged `WhisperDesktop.exe`, classic `whisper-cli.exe`, medium GGML model and JFK WAV: exit 0, transcript published, VAD enabled, JSONL/result and the same output-safety checks passed.
- Longer Columbia WMA (198.762 seconds): exit 0, VAD enabled, 3,340-byte / 33-cue transcript published; opening and closing lines recognized; no-overwrite, audit preservation, hard-link protection, explicit replacement and cleanup passed.
- During the actual app's Vulkan child-process run, NVIDIA GeForce RTX 3050 Ti Laptop GPU reported 47% utilization and 2,620 MiB memory used. The app's `VulkanProcessOutput` parses the device enumeration and `betterDevice` policy retries on the discrete GPU when the default is integrated; portable tests assert integrated-first selects the discrete index. Direct `whisper-cli --device 1` independently logged `Vulkan1 = NVIDIA GeForce RTX 3050 Ti Laptop GPU`, `using Vulkan1 backend`, and exited 0. Physical GPU execution is therefore demonstrated, not inferred from CI compilation.
- Columbia transcript SHA-256 `726E69C35D7BA8596A2DDBC2C2DC18BDB148D365CDB751DF2FE884CA4DB734F5`.

### Actual-process CTRL+BREAK cancellation — passed for both execution paths
Using the real packaged app, real medium model and Columbia WMA:
- Built-in: after incomplete progress, waited 3 seconds and confirmed process remained alive; delivered CTRL_BREAK_EVENT; process group 23288; signal at 4.20 seconds; exit code 130; `transcriptPublished=false`; final output absent; staging artifacts absent; final audit absent.
- Classic Vulkan: after incomplete progress, waited 3 seconds and confirmed process remained alive; delivered CTRL_BREAK_EVENT; process group 21888; signal at 3.97 seconds; exit code 130; `transcriptPublished=false`; final output absent; staging artifacts absent; final audit absent.
- The cancellation runs used `--no-vad` and `--no-audio-verification` to isolate cancellation behavior; normal smoke tests above exercised the bundled VAD.

### CUDA selector and runtime boundary
The app's model-loading and transcription screens expose `classic whisper.cpp CUDA (GGML)`; the headless help string includes `whispercpp-cuda`. The current package intentionally has no `cuda/whisper-cli.exe`. A real headless CUDA preflight with a valid GGML model failed closed with `0x80070032` (ERROR_NOT_SUPPORTED), produced no output and did not fall back to Vulkan. This confirms the choice is visible and failure is safe, but CUDA execution is not implemented: no CUDA CLI build/package and no dedicated CUDA command/result/chunk adapter. Keep CUDA separate from the three bundled first-class engines and do not route it through Vulkan parsing.

### Remaining input-dependent follow-up
A Persian-tuned GGUF model exists locally (`whisper-large-v3-turbo-persian-Q8_0.gguf`), but no suitable Persian recording is in project SampleClips. Persian transcribe.cpp/GGUF inference is deferred until a suitable Persian recording is supplied or approved. It is not represented as tested.

### Evidence bundle
Durable local evidence folder: `C:\Users\HU\Documents\ChatGpt\WhisperDesktop-92C-evidence-20261228`. It contains README.txt, raw JSONL, stderr, SRT and report JSON for Built-in/Vulkan inference and both actual-process cancellation tests. It does not contain model weights or input recordings.

### 92C status
The core real-world headless acceptance gates are now demonstrated on the current-source #608 package: Built-in inference, classic Vulkan inference, bundled Silero VAD, JSONL/result handling, publication/no-overwrite/replace/hard-link protections, cleanup, actual CTRL+BREAK/exit 130 for both execution paths, and discrete NVIDIA GPU use. Keep the Persian GGUF input-dependent test open. This closes the core 92C headless acceptance slice; it does not close the overall overhaul, CUDA execution, Model Manager, installer/portable acceptance, Explorer drag/drop or 92D.


## Follow-up validation — exact docs SHA c8b56be15d9bcc6925b244b6d16dc67841c83dfa
- Reliability #989 (52363221610) passed on exact SHA b8d66923b7943c96ad1adcb4f4c137ffaf78d0ab: Windows job 33/33; portable ASan/UBSan 15/15.
- Build Examples #609 (52363221694) passed on the same docs SHA.
- Latest docs commit c8b56be15d9bcc6925b244b6d16dc67841c83dfa is being validated by Reliability #990 (52365696228) and Build Examples #610 (52365696232). At this update, sanitizer 15/15 had passed; Windows Reliability had reached the classic whisper.cpp Vulkan build with no failures reported; Build Examples was at the classic Vulkan build with no failures reported. These two runs are still active and are not yet passes.

## Additional Built-in DirectCompute GPU proof — 2026-12-28
- Ran actual #608 packaged WhisperDesktop on Columbia WMA (198.762 seconds), medium GGML model, bundled Silero VAD enabled. Exit 0; transcript published (3,050 bytes / 25 cues); JSONL events captured; no-overwrite exit 4 preserved transcript/audit hashes; hard-link alias exit 3; explicit replacement exit 0; all staging/audit cleanup checks passed.
- While the actual app process was running, NVIDIA GeForce RTX 3050 Ti Laptop GPU reported 87% utilization and 3,434 MiB memory used; a later sample during the same run showed 83% and 3,434 MiB. This confirms Built-in DirectCompute used the NVIDIA GPU on the long sample, not CPU fallback.
- Transcript SHA-256: 68C570BD2225035BFBFC8375DDC9740239549648AAFDFB281B072C066498170F.
- Raw report, JSONL, SRT and stderr are in C:\Users\HU\Documents\ChatGpt\WhisperDesktop-92C-evidence-20261228\builtin-columbia\.

## 2026-12-28 — Local-only CUDA runtime folder and VAD follow-up

### User constraints (authoritative)
- The user confirms all Whisper transcription models are already available locally. Do not download Whisper model weights for development, tests, or runtime.
- The user confirms an existing local CUDA DLL folder of approximately 1.4 GB. Do not download CUDA Toolkit files, CUDA runtime DLLs, or other CUDA components.
- Silero VAD is bundled with the application. Runtime code must always resolve `silero_vad.onnx` from the application executable directory; do not ask the user to download or browse for it.

### Source change committed
- Source commit: `125e5a30a25bf1a23cba8d277af4b922049b51ad` (`cuda: accept local runtime DLL folders`), parent `cac884c668918bf239b741a9a6328cbde7b79200`.
- `CudaRuntimeResolver::selectRuntimeDirectory` now accepts (1) a selected runtime folder with DLLs directly in its root, (2) a conventional CUDA Toolkit root with a `bin` directory, or (3) a no-`bin` root that must be scanned recursively.
- Root and Toolkit `bin` reparse points are rejected. The resolver still inspects only the executable's recursive PE import/delay-import dependency closure, verifies x64 and CUDA 12.4+ requirements, and exposes only directories containing resolved dependencies to the child process. It does not copy or load every DLL.
- The CUDA options dialog now labels the selection as a local CUDA runtime folder / Toolkit root. ATL coverage was added for Toolkit-root, direct-DLL-root, and recursive-root layouts.
- The change is included in Patch 133's existing manifest paths; no patch-manifest expansion was required.

### Silero VAD path
- GUI transcription uses `EngineJobRuntimeProbe::bundledSileroVadPath()`, resolving `<application directory>\\silero_vad.onnx`.
- Headless saved-default execution also uses the application-directory VAD path; an explicit `--vad-model` remains an override.
- Build/package output places `silero_vad.onnx` beside `WhisperDesktop.exe`. No app-code path change was needed.

### Important CI download caveat
- The existing Build Examples and Reliability workflows fetch the pinned bundled `silero_vad.onnx` asset while assembling their test/package trees. They do not fetch Whisper model weights or CUDA DLLs. The app package contains this one required VAD model and no Whisper weights.
- The user's wording "never download models" may include this bundled VAD asset. The current workflows therefore still need to be changed to consume a local repository copy of `silero_vad.onnx` if the rule includes VAD. The exact local source path has not yet been provided or verified. Do not trigger another Build Examples/Reliability run until this is reconciled.

### CUDA execution remains intentionally disabled
- The current standard package contains exactly three approved executables: `WhisperDesktop.exe`, `vulkan/whisper-cli.exe`, and `gguf-vulkan/transcribe-cli.exe`. It does not contain `cuda/whisper-cli.exe`.
- `VulkanJobExecutor::run` performs CUDA binary/runtime/device preflight, then returns `ERROR_NOT_SUPPORTED` before Vulkan command parsing or audio preparation. It explicitly does not attempt Vulkan or CPU fallback.
- `VulkanChunkRunner::run` returns `E_NOTIMPL` for `classicCuda` before workspace/journal creation. CUDA has no live chunk journal today.
- The callback is still wired through the Vulkan service name; before enabling execution, split a dedicated CUDA service/host and do not route CUDA through `VulkanCli::parseDevice` (which parses `ggml_vulkan` log lines).
- Pinned whisper.cpp v1.9.6 commit `96ec4d9823e9d0211944172da35f9f29134af990` uses `-dev/--device`; GPU is enabled by default, device default is 0, and `-ng/--no-gpu` disables GPU. CUDA command construction must not pass `-ng`.
- A CUDA CLI build requires a local CUDA compiler/toolkit (including `nvcc`, headers and import libraries) and `GGML_CUDA=ON`; the user's DLL folder alone is not proof that the compiler is present. For the RTX 3050 Ti, use CUDA architecture 86. Do not install or download a toolkit.

### Chunk workspace / journal identity
- `VulkanChunkRunner::engineKindFor` distinguishes `WhisperCppCuda` from `WhisperCppVulkan`; journal records store the engine kind and the profile includes the backend string, engine executable SHA-256, device, threads, VAD fingerprint and chunk ranges. `JobWorkspace::stableKey` includes the engine kind and profile, so CUDA and Vulkan do not share the same workspace key.
- The `backendFingerprint` field is currently not populated, and `CudaRuntimeResolver::Result` has resolved file paths, driver version and device facts but no stable fingerprint. Before CUDA chunking is enabled, add a fingerprint for the resolved CUDA DLL dependency closure plus driver/device/compute capability; then include it in the journal profile. No CUDA journal is currently created because execution fails closed before workspace preparation.

### Validation on source SHA 125e5a3
- Build Examples run #612 succeeded; its package verification step passed. The package contained the three approved executables and the single bundled VAD file, with no CUDA executable or Whisper model weights.
- Reliability run #992: patch replay/source parity, ATL module/CComObject smoke test (including the new CUDA folder-layout test), and portable ASan/UBSan passed. Reliability run #992 subsequently completed successfully; the final isolated transcribe.cpp Vulkan CLI build and its --help smoke test passed.
- Previous baseline Reliability #991 and Build Examples #611 passed on source checkpoint `cac884c668918bf239b741a9a6328cbde7b79200`.

## 2026-12-28 — User's local CUDA bundle inventory (read-only)

The user supplied and inventoried the existing local folder `C:\Users\HU\Documents\Ai\llama-b13717-bin-win-cuda-12.4-x64`. Do not download models, CUDA Toolkit files, CUDA DLLs or replacement components.

Confirmed in the folder:
- CUDA runtime: `cudart64_12.dll`, `cublas64_12.dll`, `cublasLt64_12.dll`.
- Prebuilt GGML CUDA backend: `ggml-cuda.dll` (798,257,152 bytes).
- Prebuilt llama.cpp executables including `llama-cli.exe`.
- The folder is a 57-file bundle, approximately 5.01 GB total; it also contains a large unrelated GGUF model. Never load, copy, inspect or use that model for Whisper work.

Not present in the recursive inventory:
- `nvcc.exe`, `ptxas.exe`, `compute-sanitizer.exe`.
- CUDA headers `cuda_runtime.h`, `cublas_v2.h`.
- Import libraries `cudart.lib`, `cublas.lib`, `nvrtc.lib`, `nvJitLink.lib`.

Conclusion: this is a CUDA runtime + prebuilt llama.cpp distribution, not a CUDA development toolkit. It can supply runtime DLLs for an already-built compatible CUDA Whisper executable, but it cannot compile a new CUDA backend by itself. A no-download local `llama-cli.exe --version` and `--list-devices` check has been requested; result is pending.

Compatibility warning: do not assume the bundled `ggml-cuda.dll` can be loaded by the pinned whisper.cpp executable. It belongs to a separate llama.cpp/ggml build and must match the exact GGML backend ABI/build configuration. If the eventual Whisper executable uses dynamic GGML backend loading, `ggml-cuda.dll` is a dynamic-load root that the current PE static/delay-import-only resolver will not discover automatically. The future CUDA resolver must explicitly model and fingerprint every dynamically loaded backend plugin and its transitive dependencies, or the Whisper build must use a documented static CUDA linkage strategy.

Next:
1. Completed no-model CUDA runtime check: existing `llama-cli.exe` reports version `1.2.0-dev` (build 13717, commit `e7f360d90`) and lists `CUDA0: NVIDIA GeForce RTX 3050 Ti Laptop GPU` with 4095 MiB total / 3295 MiB free; both commands exit 0.
2. Do not try to build CUDA from this bundle; first verify whether a separate CUDA compiler/toolkit already exists locally (without installing anything).
3. Keep CUDA execution fail-closed until a compatible `cuda/whisper-cli.exe`, dedicated CUDA request/command/result adapter, and dynamic-plugin dependency closure are verified.


### Local CUDA runtime device check (2026-12-28)
The user ran `llama-cli.exe --version` and `llama-cli.exe --list-devices` from `C:\Users\HU\Documents\Ai\llama-b13717-bin-win-cuda-12.4-x64`. The CLI reported version `1.2.0-dev` (build 13717, commit `e7f360d90`), built with Clang 22.1.8 for Windows x86_64. Device enumeration succeeded: `CUDA0: NVIDIA GeForce RTX 3050 Ti Laptop GPU (4095 MiB, 3295 MiB free)`. Both process exit codes were 0. No model was loaded. This confirms that the supplied llama.cpp CUDA runtime bundle initializes and sees the GPU; it does not prove that its `ggml-cuda.dll` is ABI-compatible with pinned whisper.cpp or that Whisper CUDA inference works.



## 2026-12-28 — CUDA dual-format support decision

**Decision (approved): CUDA support is a product target for both model families on Windows x64.**
- Classic whisper.cpp + GGML `.bin` models: CUDA backend target.
- transcribe.cpp + GGUF models: CUDA backend target.
- Existing Vulkan support remains available for both existing engine paths. CUDA is a compute backend, not a model format.
- Product architecture therefore has three engine families and five concrete execution variants: Built-in Whisper/DirectCompute; classic whisper.cpp/Vulkan; classic whisper.cpp/CUDA; transcribe.cpp/Vulkan; transcribe.cpp/CUDA. Auto Vulkan remains a selection policy, not an engine.
- Do not advertise either CUDA variant as ready until its compatible executable, runtime closure, device selection, inference, cancellation, output and resume paths are verified.

**Runtime/development distinction:** A complete CUDA Toolkit is not a general runtime requirement. A prebuilt CUDA-enabled executable can run with its compatible CUDA runtime DLLs and NVIDIA display driver; NVCC, headers and import libraries are needed only when compiling a CUDA backend from source. The user's existing local runtime bundle has successfully initialized CUDA and enumerated the RTX 3050 Ti through its own llama.cpp executable. This does not establish compatibility with whisper.cpp or transcribe.cpp. Never download CUDA components or Whisper weights.

**Compatibility constraints:**
- Do not reuse the bundle's `ggml-cuda.dll` with another GGML build unless its backend ABI/build compatibility is proven.
- Resolve and fingerprint the complete dependency closure, including explicitly declared dynamically loaded backend plugins and their transitive imports. Do not expose the whole CUDA folder on PATH or load every DLL.
- Classic CUDA must have its own service, command construction, process result handling and chunk/checkpoint adapter. Do not route it through Vulkan parsing or `VulkanCli::parseDevice`.
- GGUF CUDA needs a separate transcribe.cpp CUDA command/result path and a Windows-capable build. The pinned transcribe.cpp README/CMake currently describes `TRANSCRIBE_CUDA` as Linux + NVCC; Windows GGUF CUDA therefore requires an explicit upstream/build feasibility step or a reviewed Windows port. Keep it unavailable on Windows until proven.
- Preserve CUDA/Vulkan engine identity and non-empty backend fingerprints in resume journals; never reuse checkpoints across backend/plugin/runtime changes.
- Silero VAD is always resolved beside the application executable as `<exe-dir>\\silero_vad.onnx`; it is bundled with the app and is not an optional CUDA/toolkit asset.

**Implementation order:** (1) separate classic CUDA dispatch from the Vulkan service; (2) implement/test classic whisper.cpp CUDA one-shot and chunk/resume execution using only compatible local runtime DLLs; (3) establish Windows transcribe.cpp CUDA build feasibility; (4) add a distinct GGUF CUDA engine/backend identity, CLI protocol and chunk/resume path; (5) complete real RTX 3050 Ti inference and paired CI/package validation. Keep execution fail-closed until each slice passes its own gates.



## Historical Patch 134 — separate classic CUDA dispatch from Vulkan (superseded by Patch 137)

Current branch tip after this slice: `4a05b4514da331f770db986b1b0136a06d6870ad`.

The first implementation slice is committed:
- `IEngineJobServices` now has a distinct `runCuda` contract.
- `EngineJobHost` routes `WhisperCppCuda` to `runCuda`, not `runVulkan`.
- `EngineDispatcher::isVulkanEngine` now identifies only the two actual Vulkan variants. A CUDA failure cannot enter the Vulkan-to-built-in fallback path through that classification.
- `EngineJobExecutionServicesAdapter::runCuda` validates job/engine/output-format identity and deliberately returns `E_NOTIMPL` with an explicit diagnostic. It does not construct a Vulkan request or invoke Vulkan parsing.
- Portable management tests assert a classic CUDA invocation calls the CUDA service and makes zero Vulkan service calls. ATL adapter tests cover wrong job/engine rejection and the fail-closed dedicated CUDA result.
- Patch 134 manifest and Reliability replay/generation step were added after Patch 133.

This is an architectural isolation step, **not CUDA inference support**. The dedicated CUDA process/command/result/chunk host is still pending. No CI was triggered: the Reliability/Build workflows still fetch the pinned Silero VAD asset, and the no-download packaging source has not yet been reconciled. The Patch 134 test/build evidence is therefore pending.



## Historical Patches 135–136 — CUDA CLI/process slice and dynamic backend discovery (superseded by Patch 137)

Latest live branch HEAD at this reconciliation: `a6d18dfa04879927dc33e5684d5c09965c1dcb6a`. Latest code-bearing commits in this slice include `50c68a3f0dbf7bf71df6266422b842214d364be7` (CUDA process-service wiring), `9e557055e03b1bfea5b7261a4b1ddc82822e4430` (dynamic plugin root inspection), and `a758b45adc027fca5a7f2212a6db9db2cf9107cd` (ATL discovery test).

**Patch 135 — implemented source, validation pending**
- Added `CudaCli.h`, a classic whisper.cpp CUDA-specific command builder, progress parser, SRT parser and VAD time remapper. It does not include or call Vulkan device-log parsing.
- The command uses `-m`, `-f`, `-of`, `-osrt`, `-pp`, `-l`, optional `-tr`, `-t` and explicit `-dev`. It never adds `-ng`; whisper.cpp v1.9.6's pinned `examples/cli/cli.cpp` confirms `-ng` disables GPU and `-dev` selects the GPU device.
- Added `CudaEngineProcess.h`: isolated process invocation, DLL search-path handoff, progress callbacks, bounded diagnostic tail, exit classification and CUDA-owned SRT result validation. Cancellation suppresses output reading/publication.
- `VulkanJobServices::cudaProcessServices()` exposes only the shared generic child-process runner and output reader to a future CUDA host. This does not route CUDA through Vulkan parsing.
- Portable management tests cover command flags/device bounds, Vulkan-log non-recognition, progress, SRT parsing, process/result handoff and pre-cancellation. Patch 135 manifest and Reliability replay/parity step are present.

**Patch 136 — dynamic CUDA plugin discovery**
- `CudaRuntimeResolver::Result` now records `backendPluginPath`.
- The resolver looks for `ggml-cuda.dll` only beside the selected Whisper executable, validates it as a regular non-reparse file and includes it as an additional PE dependency-closure root. Its transitive imports are therefore inspected and its directory is included in the child search path.
- It deliberately does **not** select a same-named plugin from the user's external llama.cpp runtime folder: that plugin's GGML/backend ABI is not proven compatible with the bundled whisper.cpp executable.
- ATL coverage checks absent-plugin (static-build) and bundled-plugin discovery. Patch 136 replay manifest/guard are present.

**Important boundary:** the production `EngineJobExecutionServicesAdapter::runCuda` still returns `E_NOTIMPL`. The new command/process layer is not yet wired to audio preparation, Whisper model release/restore, output verification/review, safe output commit or chunk/resume. Do not mark CUDA inference available.

**Validation status:** no CI was triggered because Reliability and Build Examples still download the pinned Silero VAD asset, contrary to the current no-download requirement. The fresh local checkout `/chatgpt/WhisperDesktop-cuda-work` reached the branch before Patch 136, but this machine exposes no `g++`, `clang++`, `cl.exe`, CMake or MSBuild command; therefore no local compile was possible. Patch 135/136 tests are added but unexecuted. No Whisper model, CUDA DLL/runtime/toolkit, or Silero asset was downloaded by this work.

**Remaining acceptance:** (1) compile the current native app and execute portable/ATL/native tests in an available build environment; (2) obtain exact pinned-source Windows x64 CUDA 12.4 CLI/plugin artifacts with verified dependency closure for both engines; (3) run genuine `.bin` and GGUF CUDA transcription on the RTX 3050 Ti. Patch 137 already implements the engine-neutral execution/output boundary, runtime fingerprinting, dedicated CUDA hosts and GGUF CUDA path; those are not future proposals.



## Historical Patch 136 safety note — dynamic plugin size and ABI (superseded by Patch 137)

Patch 136 discovers a matching `ggml-cuda.dll` only beside the selected Whisper executable and makes it a second PE dependency-closure root. It does not yet solve two remaining deployment constraints:

- The existing `CudaRuntimeResolver::inspectPe` currently rejects PE files larger than 512 MiB and reads accepted images into a byte vector. A large dynamically loaded CUDA backend can exceed that cap; the user's separate llama.cpp `ggml-cuda.dll` was inventoried at roughly 798 MB, but it is not assumed ABI-compatible and must not be used as the Whisper plugin. Before relying on large bundled plugins, replace the whole-file copy with bounded/memory-mapped PE inspection or another measured safe strategy.
- The complete resolved closure is not yet cryptographically fingerprinted and bound to the CUDA chunk journal. Do not enable CUDA chunk/resume until each resolved DLL (including the bundled plugin) and the driver/device identity participate in the backend fingerprint.


## Historical output-boundary proposal — engine-neutral transcript/output pipeline (implemented by Patch 137)

Read-only inspection of `VulkanOutputCoordinator.h` shows why the new CUDA process result must not yet be wired directly into it:
- It consumes `VulkanExecutionResult`, reports `usedVulkan`, and emits Vulkan-specific diagnostics/reasons.
- Its repeat-quality guard calls `VulkanCli::repeating` twice, despite operating on common transcript cues.
- It owns important shared behavior that must be preserved: process/read HRESULT ordering, the `audioVerify=0` repeat guard, missing-segment fallback, VAD timeline remapping, builtin audio verification, review publication, audit persistence, cancellation ordering and transcript writer HRESULT handling.

Implemented by Patch 137: the engine-neutral external execution result contract (release/process/read/restore codes, exit code, diagnostics and common transcript cues) and transcript-quality repeat detector are shared by the output/review coordinator. The existing Vulkan adapter remains as a compatibility wrapper, and both dedicated CUDA hosts use the same shared pipeline with separate `usedCuda` reporting and no Vulkan command/log parsing.


## Follow-up reconciliation — 2026-12-29 (published branch and artifact identity)

### Live branch and publication

- Reconciled the actual workspace, local branch and remote branch. Local `test/reliability-patches` and `origin/test/reliability-patches` both point to `4c65d5ed47f81d02eb108a6611d000739aa1395e`; its parent is Patch 137 implementation `b565a71878ad6a58cb1f29ce759caddbe378d6dd`, whose parent is `c98f7bb57052909731fea1da85a5006120d5fcb2`.
- Patch 137 and the documentation reconciliation commit are already published by ordinary fast-forward. The tracked worktree is clean. Pre-existing `.scratch` artifacts are retained and remain untracked. No force-push, reset, rebase or snapshot replacement occurred.
- The previous handoff statement that the branch was two commits ahead and unpushed was stale. The live remote tip, not that historical statement, is authoritative.

### Local CUDA 12.4 runtime and plugin identity

- The existing `C:\Users\HU\Documents\Ai\llama-b13717-bin-win-cuda-12.4-x64` runtime folder passed `Tools/TestCudaRuntimeVersion.ps1 -RuntimeRoot ...`. Its runtime DLL versions remain cudart 12.4.0 and cuBLAS/cuBLASLt 12.4.5. Read-only PE inspection of its 798,257,152-byte `ggml-cuda.dll` found 16 imports; it was not loaded. This confirms the runtime folder can support compatible prebuilt CUDA applications, not that its llama.cpp plugin is compatible with either approved Whisper engine.
- The local llama.cpp build reports commit `e7f360d90a42e0fc26b1e0b539f67c044a0a7a71`; the corresponding `ggml` subtree tree is `94400f9c30c117c058858fd2292733a0a3c36878`.
- Exact pinned source-tree comparison rejects that plugin for both engines: whisper.cpp v1.9.6 commit `96ec4d9823e9d0211944172da35f9f29134af990` has `ggml` tree `95cd75075ba54801c6e80258f78719fa594fd18c`; transcribe.cpp v0.6.0 commit `fcdf11ce393741db1bf7a84c9d3b6d74c6684866` has `ggml` tree `ecd3d8ca0a60305f2be05597782071fdac5850eb`. All three trees differ. Do not stage or load the local llama.cpp plugin for either engine.

### Official artifact audit

- The official whisper.cpp v1.9.6 release has no assets. The official b5907 CUDA 12.4 x64 ZIP is 735,571,214 bytes, SHA-256 `34f872ce724ca1ff0a4afca481853e5ee74250f8cb22153e499f953562846039`, and was built from commit `5eaee0cc9024eb9e9a99469199920c8b7f5cb9ec` / `ggml` tree `2440d959eda3f687fcf36b81b78f59dfb06badc3`, not the pinned v1.9.6 commit/tree. The other official x64 CUDA 12.4 asset is b5454 (684,913,404 bytes; SHA-256 `afef0b881c500958921c3f5523b50e59ee2ec9b6f5cbd25b324c51ed308a957a`), built from commit `d1be6fde11ac6e0407606b4e42fe72d34add8037` / `ggml` tree `f9ac573f5aefe1259135fe0b617fa7ff302fa4a0`, also not pinned. The other matching Windows CUDA assets in the official release list are ARM64-only. Reject all of these for the exact v1.9.6 x64 contract.
- The official transcribe.cpp release list includes older Windows CUDA native bundles from earlier tags, but only v0.6.0 matches the pinned commit. Its Windows CUDA native archive is 260,549,781 bytes, SHA-256 `6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246`. Its pinned Windows workflow builds with CUDA 12.9.0, excludes runtime DLLs and sets `TRANSCRIBE_BUILD_EXAMPLES=OFF`; the archive is a native library bundle, not `transcribe-cli.exe`. Reject it for this 12.4 CLI/runtime contract. No candidate was downloaded.
- Local artifact searches covered Documents\Ai, Documents\ChatGpt, Downloads, Desktop, OneDrive, AppData\Local\Programs, ProgramData, C:\tools, C:\src and D:. Only Vulkan CLI packages were found; no matching CUDA CLI was found.

### Upstream JSONL protocol audit correction

- The pinned transcribe.cpp v0.6.0 `examples/cli/asr.cpp` `run_asr_batch` implementation emits a `batch_header` record containing `load_ms` before per-file JSONL result rows. The existing `GgufCli::Batch` and `TranscribeCudaCli::Batch` header/result contract is correct.
- An initial contrary hypothesis came from inspecting `examples/cli/main.cpp` without following its dispatch into `asr.cpp`. That hypothesis was withdrawn; no parser, engine or test change was retained. Preserve the header and its load-stage progress semantics.

### Build, inference and safety status

- The local build-environment search found no `cl`, MSBuild, CMake, Clang, GCC, NVCC, Ninja, `devenv` or `vswhere` under PATH, Program Files, ProgramData or user-local program roots; Visual Studio/CUDA registry roots were absent. WSL has no installed distribution; Docker/Podman are unavailable.
- The absence of a full Toolkit is not itself a runtime execution blocker: the existing 12.4 runtime can execute compatible prebuilt binaries. The current blockers are the absence of exact-source/ABI-compatible Windows CUDA CLI/plugin artifacts and the absence of an already-installed native build toolchain/development environment. Do not download Toolkit components or substitute mismatched plugins.
- No native C++ build, ATL test run, or genuine `.bin`/GGUF CUDA inference was completed in this continuation. No CI was triggered because Reliability still downloads Silero VAD. No model was accessed or modified, no CUDA/runtime asset was downloaded, and no VAD was uploaded or published.
- Next concrete milestone: obtain exact pinned-source Windows x64 CUDA 12.4 CLI/plugin artifacts with verified dependency closure for both engines, or provide an already-installed matching build environment. Then build the app, run portable/PowerShell/ATL/native checks and real transcription with both local user models before claiming acceptance.


## 2026-12-29 — External CUDA engine discovery implementation

**Published source state:** branch `test/reliability-patches`; implementation HEAD before this handoff update: `de0bd4d364e23c169783e5f5f83172ca054e091f`.

- CUDA engine identities are now `External`, not bundled. The classic engine folder is expected to contain `whisper-cli.exe`, its companion DLLs, and `cuda-backend.manifest`; the transcribe.cpp folder is expected to contain `transcribe-cli.exe`, its companion DLLs, and `cuda-backend.manifest`.
- The two engine roots are independent settings (`whisperCppCudaEngineRoot` and `transcribeCppCudaEngineRoot`). `cudaToolkitRoot` remains the separate runtime-DLL search root. The options dialog exposes both concepts separately.
- The selected roots now flow through UI readiness checks, `EngineJobRuntimeProbe`, immutable job configuration, the job execution host, and both CUDA execution hosts.
- External CUDA discovery deliberately does not use the app-package `engines.manifest` paths. `CudaRuntimeResolver::scan` authenticates the external executable and companion DLL hashes using the adjacent `cuda-backend.manifest`, and validates the runtime dependency closure. The package manifest remains applicable to bundled Vulkan executables.
- The transcribe.cpp builder currently publishes `transcribe-cli.exe` directly into the existing NativeRoot, so selecting that NativeRoot as the transcribe.cpp engine folder matches the locator layout. The CUDA backend manifest must also be present there; the CLI builder itself writes `build-info.json`, not that manifest. Confirm the approved local manifest-generation step before declaring the folder ready.
- Portable tests now cover external-folder routing, missing-root fail-closed behavior, and the external readiness identity. **Tests have not been executed.** No build, CI workflow, download, or local-machine operation was run in this continuation.

**Next:** finish the builder/manifest-generation contract for both CUDA engines; review all remaining locator call sites and settings behavior; then run the portable tests and Windows build when the local machine is available. Do not trigger workflows that download assets without explicit approval.


**Handoff reconciliation:** this documentation refresh is committed at `b2340cfca624e39eff4cd079cb1a6548cc7f8061`; this is the verified branch HEAD. The source implementation is in commits `29098a58` (external identity/locator and config), `bc92d9cf` (probe and execution routing), `ec8f92ef` (settings UI), `e1211b18`/`e688cada` (identity and resource-ID corrections), `78899b3b` (portable locator/readiness tests), and `de0bd4d3` (dialog layout/probe comment). These changes are source-reviewed only; no compilation or tests have run.


## 2026-12-29 — Unintended Build Examples workflow trigger (incident record)

The source commits in this continuation were pushed without the repository's required `[skip ci]` suffix. This was an operator mistake; Build Examples push workflows were unintentionally triggered. No further source pushes should be made until these runs settle, and future documentation-only commits must also use `[skip ci]`.

- Runs `52480974694` (HEAD `29098a58`), `52481038061` (HEAD `bc92d9cf`), and `52481173345` (HEAD `ec8f92ef`) failed in the application compile on the two CUDA identity static assertions: the assertions had been changed to expect `External` before the identity mapping itself was corrected. The mapping was corrected in `e1211b18`.
- Run `52481266492` (HEAD `e688cada`) compiled the app but its portable `EngineManifestTests.cpp` failed six assertions because the test still expected bundled app-relative CUDA paths and `Availability::Bundled`. Those test expectations were updated in `78899b3b`; that later run was still in progress at the last status check.
- Runs `52481238847` (`e1211b18`), `52481371804` (`78899b3b`), and `52481456941` (`de0bd4d3`) were still in progress at the last status check. No conclusion is claimed for them.
- The Build Examples jobs restored the WebView2 native SDK through NuGet and downloaded the ONNX Runtime SDK. The offline/private Silero VAD policy step passed; no model download was observed. The workflow had not reached package/artifact upload in the inspected jobs.
- No cancellation action was available through the connected GitHub tools. This incident is separate from the actual CUDA engine/runtime validation, which remains untested.


**Current handoff ref:** `test/reliability-patches` at `92ec4dcaead2c366344d62ede026cf8ad89bcfcb`. The latest source implementation commit remains `de0bd4d364e23c169783e5f5f83172ca054e091f`; the commits after it are documentation-only and carry `[skip ci]`. The two later Build Examples runs (`52481371804` and `52481456941`) were still executing the portable C++ regression-test step at the last check; their results are pending.

## 2026-12-29 — CUDA external manifest-generation contract

- The transcribe.cpp CLI builder now requires an explicit existing RuntimeRoot. After it publishes the newly built transcribe-cli.exe and build-info.json into the already-extracted NativeRoot, it invokes Tools/WriteCudaBackendManifest.ps1 in official-prebuilt mode. The writer validates the pinned archive/build-info, exact NativeRoot DLL set and hashes, engine executable, selected runtime DLLs, and complete transitive CUDA dependency closure before creating cuda-backend.manifest beside the CLI.
- The builder refuses to overwrite an existing CLI, build-info, or manifest. If manifest generation fails, it removes only the just-published CLI/build-info whose hashes match this build (and a matching manifest for this executable); it does not alter the existing archive or NativeRoot DLLs. No extraction, download, or runtime DLL copying is performed by this manifest step.
- The manifest writer's explicit runtime allowlist starts with cudart64_12.dll, cublas64_12.dll, and cublasLt64_12.dll. Its PE import walk must resolve the full transitive closure; if the actual pinned DLLs import another CUDA runtime DLL, the writer fails closed and the allowlist must be expanded only after that dependency is confirmed in the selected RuntimeRoot. Do not replace this with a wildcard/all-DLL scan.
- Classic whisper.cpp has no dedicated CUDA builder script in the repository yet. Its existing shared writer already supports the equivalent contract for a locally built, pinned CUDA tree. Invoke it with -Engine 'whisper.cpp', the pinned clean SourceRoot, the exact CUDA BuildDirectory containing CMakeCache.txt, the whisper-cli.exe within that build directory, the selected RuntimeRoot, the exact CMAKE_CUDA_ARCHITECTURES value (must include 86), the matching build-toolkit MinimumRuntimeVersion, and the explicitly verified RuntimeDlls allowlist. The writer places cuda-backend.manifest beside the executable and pins the engine DLL companion hashes. This invocation is a documented contract, not yet executed or tested here.
- Added source-level regression assertions to Tools/TestCudaRuntimeVersion.ps1 for the transcribe builder's mandatory runtime root, writer invocation, create-new sidecar guard, and rollback hash checks. These assertions have not yet been executed.
- The previous two Build Examples runs (52481371804 and 52481456941) completed successfully, including app compilation and portable C++ tests, but they predate this builder-wiring change. No workflow was triggered for this change; its commit will use [skip ci]. No local Windows build, PowerShell execution, CUDA runtime scan, or real transcription has been performed.


## GitHub-hosted CUDA rebuild continuation — 2026-12-29

The workstation is currently unavailable. Continue preparation and validation entirely on GitHub-hosted Windows runners; do not download CUDA artifacts to the user's PC.

- The live branch is `test/reliability-patches`; the current trigger commit is `932ffc81fbfcb6f9e60572a656b8cbac0b0ed383`.
- `8d621d5402c5dc590230ec421bc29bd71c496006` updates the external CUDA workflow's push-path filter to include `Examples/WhisperDesktop/EngineJobExecutionServicesAdapter.h`, a CUDA dispatch integration dependency.
- `932ffc81fbfcb6f9e60572a656b8cbac0b0ed383` adds a comment to the classic CUDA build script so its integration/build-contract change is included in the same hosted CI trigger path. No runtime behavior was changed by that comment.
- External Windows CUDA engines run `52620471423` targets `8d621d54`; its classic whisper.cpp and transcribe.cpp jobs (`162833401508`, `162833400966`) are both in progress. At last inspection, checkout of the exact event SHA and pinned engine sources succeeded; the hosted MSVC 14.38 installation step was running in both jobs.
- A second external CUDA run `52620524727` targets latest commit `932ffc81` and is pending behind the first run's concurrency group. This is a duplicate queued rebuild caused by the two sequential trigger commits; retain both records and prefer the latest-SHA run for final acceptance.
- Build Examples run `52620524765` and Reliability run `52620525146` are also in progress at `932ffc81`. These validate the current application/source branch independently of the CUDA-only CLI builds.
- The CUDA workflow targets pinned whisper.cpp v1.9.6 and transcribe.cpp v0.6.0, CUDA 12.4/12.4.1 and SM 8.6. Hosted compilation/package validation does not prove inference on the user's RTX 3050 Ti; real GPU inference remains pending until workstation access returns.
- No CUDA artifact was downloaded to the user's PC. Existing GitHub artifacts remain hosted; do not retrieve them locally without explicit approval.
- Next: monitor both CUDA runs and the Build Examples/Reliability runs; inspect each individual job's steps and logs, record artifact IDs and SHA-256 digests, then reconcile this section with the final outcomes. Preserve fail-closed CUDA runtime selection and do not silently fall back to CPU/Vulkan.



## CI continuation — adaptive policy replay failure (2027-01-01)

- **Exact code SHA tested:** `89ad9de1125a4949faad73a9a6df4fb2eff576ae` on `arena/fd66756b-whisperdesktop`.
- **Build Examples #792** — run `53138450400`: completed successfully. Its Release x64 job `164550557275` passed exact-SHA checkout, workflow/Model Manager contract checks, WebView2 and ONNX SDK restore, Silero VAD retrieval, shader generation, WhisperDesktop/main-example build, portable C++ regressions, CUDA runtime PE/manifest PowerShell tests, patch-generator regressions, ATL tests, both Vulkan engine builds, binary collection and release ZIP verification/upload. This is CI package evidence, not interactive UI or real-device GPU acceptance.
- **Reliability #1154** — run `53138450388`: sanitizer job `164550557236` passed all listed ASan/UBSan compile and run steps, including management-layer tests. Windows job `164550557493` passed exact-SHA checkout and portable logic tests, then failed at Patch 165 replay. The exact log reports: `error: patch failed: Tools/PortableTests/ManagementLayerTests.cpp:9` / `patch does not apply`; the workflow stopped with `Patch check failed: patches/165-adaptive-accelerator-policy.patch`. This is a cumulative replay/context mismatch, not a compiler or test failure. Patch replay integrity must not be weakened.
- The failed job uploaded diagnostic artifact `patch88-preparation-evidence-1154`, artifact ID `18401254489`, SHA-256 `fa610725e7f21002ec94862a40acf88da924699d00766ff9d2c0d247bf0ea31e`. Artifact remains hosted; it was not downloaded.
- **Source changes present at this SHA:** `AdaptiveAcceleratorPolicy.h`, policy tests, removal of the obsolete five-minute Auto duration cutoff, neutral unseen-profile priors, and Patch 165–168 workflow replay calls. The policy remains a portable foundation only: it is not wired into runtime engine dispatch, profile persistence/learning, or the UI. Startup preparation, unified workspace, taskbar/DPI layout fix, and final package acceptance remain outstanding.
- **Next action:** inspect the exact post-Patch-164 replay base for `ManagementLayerTests.cpp` and regenerate/correct Patch 165 against that base (or explicitly fold the missing prerequisite delta into the proper earlier patch). Then rerun Reliability on the new exact HEAD and inspect every job/log. Do not treat #1154 as green despite its sanitizer pass. Keep the final-download hold and no-merge hold.


## Follow-up — Patch 165 replay-anchor correction and exact-HEAD reruns (2027-01-01)

- **Replay correction:** commit `f2c7bc200962072eaf557eef88191392ea7acac6`? (see exact workflow event SHA below) narrows Patch 165's test include hunk from a multi-line include block to a single stable `OutputPath.h` anchor. No replay checks were weakened. A workflow comment documents the anchor rationale.
- **Exact workflow event SHA:** `221f2b11f90be9b2af235607a7db4bc4ae1f3629`.
- **Reliability #1155** run `53173029720`: in progress at checkpoint. Windows job `164659274697` had passed setup and was running portable logic tests; sanitizer job `164659274416` was compiling portable tests. No conclusion yet on Patch 165 replay.
- **Build Examples #793** run `53173029687`: in progress at checkpoint. Release x64 job `164659274074` had passed setup and was building ComputeShaders. No build/package conclusion yet.
- The #1155 and #793 workflow runs were triggered intentionally to validate the replay correction and latest exact SHA. Await completion and inspect individual job steps/logs before marking either workflow green.
- **Important:** the source workspace tunnel remains unavailable; no integrated UI redesign, real Windows DPI/taskbar testing, or local GPU inference was possible. The adaptive policy is still not connected to runtime selection/dispatch or persistent learning.


## 2027-01-01 — Patch 165 replay-anchor correction (exact HEAD 0df4dbd)

- **Exact branch HEAD:** `0df4dbd231d900d48a22ae28784f8bc7b68a9274` on `arena/fd66756b-whisperdesktop`; commit message: `Anchor Patch 165 include to stable first header`.
- **Reliability #1162** — run `53177409054`, tested SHA `9075067244a62498b1832e251691418cad452ee4`: portable ASan/UBSan job `164673090541` passed every listed compile and run step. Windows job `164673090861` passed exact-SHA checkout and portable logic tests, then failed at cumulative Patch 165 replay. Exact log: `patch failed: Tools/PortableTests/ManagementLayerTests.cpp:11`; the patch could not find the EngineBackend include context after Patch 164. This is a replay-anchor mismatch, not a C++ compile or test failure. All subsequent Windows steps were skipped.
- **Correction committed:** Patch 165's new policy-test include hunk now anchors to the stable first include, `ManagementLayer.h`, instead of `EngineBackend.h`. The new header itself includes `EngineBackend.h`; the test still gets the required dependency. No replay checks were removed or weakened. Commit `0df4dbd231d900d48a22ae28784f8bc7b68a9274` triggered Reliability #1163, run `53178063501`.
- **Reliability #1163 checkpoint:** Windows job `164675170424` had checked out the exact event SHA and was running portable logic tests; sanitizer job `164675171655` was starting. Patch 165 clean replay is **pending** until the Windows job reaches and passes the replay step.
- **Build Examples #800** — run `53177409016`, exact SHA `9075067244a62498b1832e251691418cad452ee4`: Release x64 job `164673090521` passed exact-SHA checkout, workflow/Model Manager checks, SDK/VAD setup, shader generation, WhisperDesktop/main-example build, portable C++ regressions, CUDA PE/manifest tests, patch-generator tests, and ATL module tests. The classic whisper.cpp Vulkan engine build was still running at this checkpoint; transcribe.cpp Vulkan, collection, ZIP verification and uploads were not yet complete. No final package success is claimed.
- **Scope remains unchanged:** adaptive selection is still only a portable policy foundation, not wired to live engine dispatch or persistent learning. Unified workspace, accelerator dropdown, bounded startup/warm-up, and Windows DPI/taskbar acceptance remain outstanding. Keep the final-download and no-merge holds.


## 2027-01-01 — Patch 165 include-hunk failure and next correction

- **Confirmed failure:** Reliability #1163, run `53178063501`, exact tested SHA `0df4dbd231d900d48a22ae28784f8bc7b68a9274`. Windows job `164675170424` failed during “Prepare clean source tree from master and apply patches”; exact log: `patch failed: Tools/PortableTests/ManagementLayerTests.cpp:1`. Sanitizer job `164675171655` completed successfully. This confirms Patch 165's include hunk still did not match the clean replay file at the start of the file. The previous anchor adjustment was insufficient.
- **New correction committed:** `365cf7def082d418820d04e569d31093dc3fa4fc`, message `Make Patch 165 test include a context-free insertion`. Replaced the include hunk's assumed source-line context with a zero-context insertion at the beginning of the file. This is a new replay strategy and remains **unverified** until Reliability clean replay passes.
- **Latest branch HEAD:** `365cf7def082d418820d04e569d31093dc3fa4fc`.
- **Build Examples #800** run `53177409016`, job `164673090521`, had progressed beyond the classic whisper.cpp Vulkan build and was building transcribe.cpp GGUF Vulkan; no completion/package result recorded yet.
- **Build Examples #801** run `53178063473`, job `164675170467`, was still building classic whisper.cpp Vulkan; no completion/package result recorded yet.
- **Build Examples #802** run `53178622767`, job `164676968056`, was queued/starting checkout on the new exact HEAD. No result yet. A matching Reliability run for `365cf7d...` had not appeared in the latest Actions listing at this checkpoint.
- Do not claim Patch 165 replay, full CI, or final packaging success until exact-HEAD job logs prove them. Continue with the new clean-replay run and inspect the first failing patch hunk if it still fails.


## Latest Patch 165 replay repair — 2027-01-01

- **Branch:** `arena/fd66756b-whisperdesktop`; latest source HEAD at this update: `ad11d8596adc61c33464f434a158ac9de39f8e0a`.
- **Confirmed failure:** Reliability #1172, run `53179404206`, Windows job `164679420299`, failed while applying Patch 165 at `Tools/PortableTests/ManagementLayerTests.cpp:28`. The portable ASan/UBSan job `164679420591` passed. This was patch replay, before the C++ test/build stage.
- **Repair decision:** Removed Patch 165's fragile standalone include hunk (which depended on the replay base having a particular header order) and moved the test-only include immediately before the appended adaptive-policy test in the same end-of-file hunk. The new hunk's old/new line counts were explicitly recounted and corrected to `@@ -1957,5 +1958,59 @@`. Commits: `6718abb1d0e060d3c603e537826e40ba8906501f` (move include), `ad11d8596adc61c33464f434a158ac9de39f8e0a` (correct hunk count).
- **Related workflow assertion repair:** The reliability workflow still expected the removed five-minute UI label `Auto Vulkan (files over 5 minutes)`, although `TranscribeDlg.cpp` now says `Auto (use Vulkan when eligible)`. Updated that assertion and corrected the Patch 165 replay comment in `5d5ef62e4e5274a505f5ef3bf4ac6bb190fe84e3`.
- **Verification pending:** Reliability #1173 (`53182380103`, SHA `6718abb1...`), #1174 (`53182400539`, SHA `5d5ef62e...`), and latest #1175 (`53182424259`, SHA `ad11d859...`) were running at the last check; Build Examples #805 (`53182380130`), #806 (`53182400553`), and latest #807 (`53182424308`) were also running. Only #1175/#807 are on the current HEAD. Do not mark the replay repair complete until #1175's Windows replay step and both latest-HEAD jobs finish; inspect the actual job logs.
- **Scope status:** The adaptive accelerator policy remains a tested policy foundation only; it is not connected to production engine dispatch or persistent profile learning. The unified workspace, DPI/taskbar layout fix, startup-preparation concurrency, and actual adaptive Auto/CUDA/Vulkan selection remain outstanding. No final user download is approved until the combined release acceptance is complete.


## 2027-01-01 — CUDA driver lifetime, capture close safety, and replay de-duplication

- **Code baseline for this entry:** `deb7aca3c88cccdc26de3f0dd8924564eda42997` on `arena/fd66756b-whisperdesktop`. This is the exact code HEAD before this documentation commit.
- **Patch replay root cause:** Reliability #1178 (run `53182499022`, SHA `8b469b721925962949741fab84fe468fd62b236e`) failed at `Tools/PortableTests/ManagementLayerTests.cpp:1957` while applying Patch 165. Inspection showed the adaptive policy header and its test, duration-cutoff removal, neutral priors, and updated UI label were already present in the event-SHA Patch 88 snapshot. Patches 165–169 therefore replayed the same source changes a second time. The workflow replays Patch 165 as a header-only prerequisite and skips duplicate test/source hunks in Patches 166–169; no tests or replay checks are disabled. Workflow repair commit: `3cd9c90c7aff78021ef5e0b091e47d59c19cceca`.
- **CUDA driver lifetime fix:** `CudaRuntimeResolver.h` now keeps the System32 `nvcuda.dll` module reference for process lifetime instead of calling `FreeLibrary` after `cuInit` and device enumeration. This avoids unloading NVIDIA driver code while driver-owned threads/process state may still be active. Commit: `bf7d84aca6bbe94a2d13e05c86ff8f72b15df155`.
- **Capture dialog lifetime fix:** Capture dialog Cancel/Alt+F4 now requests stop and defers `EndDialog` until the worker posts completion. The completion handler calls `work.wait()` before destroying the dialog callback context. The stop flag is now `std::atomic<bool>` with release/acquire access instead of a cross-thread `volatile bool`. Commits: `e09314ec4739ccb3774bb6e7288ef27b8e20318f`, `7f68dec244a0ee24107b67853de66665e7da1b97`, `30edd91dc70f9e1acf27d3b0e4d3fd1a5a0289a8`, `deb7aca3c88cccdc26de3f0dd8924564eda42997`.
- **Dialog audit:** Model Manager already defers close while busy and calls `work.wait()` in `OnWorkerComplete`; TranscribeDlg likewise waits for its worker before releasing execution/event context. No duplicate fix was added there.
- **CI status at this checkpoint:** Reliability #1179 run `53185404651` tested workflow-fix SHA `3cd9c90c7aff78021ef5e0b091e47d59c19cceca`; Reliability #1184 run `53185457425` and Build Examples #813 run `53185457501` tested code SHA `deb7aca3c88cccdc26de3f0dd8924564eda42997`. These jobs were still running at documentation time; do not mark the fixes verified until their individual job results and logs are inspected.
- **Acceptance limits:** This is source-level crash-risk mitigation, not proof from an NVIDIA hardware run. Windows interactive capture-close tests, driver probe tests on the RTX 3050 Ti, and high-DPI/taskbar UI validation remain outstanding. The adaptive policy remains a tested foundation and is not yet wired into live engine selection/dispatch or persistent learning. Unified workspace/startup-preparation work and final release acceptance remain outstanding. Keep the final-download hold.


## Correction — Patch 165 must retain the new policy header (2027-01-01)

- Reliability #1184 (run `53185457425`, SHA `deb7aca3c88cccdc26de3f0dd8924564eda42997`) exposed a second issue in the replay repair: skipping all of Patch 165 let the duplicate test hunk go away, but also omitted the genuinely new `AdaptiveAcceleratorPolicy.h` file. The patch-set reproduction guard then failed with the exact mismatch: `Examples/WhisperDesktop/AdaptiveAcceleratorPolicy.h (file existence differs)`. This is not a compiler failure.
- **Corrected replay strategy:** Patch 165 is now header-only. Its `Tools/PortableTests/ManagementLayerTests.cpp` hunk was removed because that test/include already exists in the Patch 88 snapshot. The workflow reapplies Patch 165 to create the new header, while it continues to skip Patches 166–169 because those source changes are already in Patch 88. Commit: `d88abfd9709c3681e6648fcc422f442f4e61034b`.
- **CUDA resolver refinement:** successful `nvcuda.dll` loads are pinned process-wide; failed loads are retried, and concurrent duplicate references are safely released while the winning module reference remains pinned. Compare-exchange uses acquire-release/acquire ordering. Commit: `f72f08fab381814f2b2e24a87f16f474c67012a7`.
- **Child-process audit:** both CUDA execution hosts stage only the resolver's selective dependency closure. `ExternalProcessRunner` removes the inherited PATH and supplies only the private staged dependency directories plus Windows System32/Windows directories to the child. Stage cleanup is scoped around the process execution, after the child runner returns. No broad user CUDA Toolkit folder is exposed to the child.
- **Verification:** the corrected header-only replay must be confirmed by a Reliability run whose event SHA includes `d88abfd...`; at this checkpoint the previous #1184 failure is confirmed and the corrected replay result is pending. Build Examples #814 / Reliability #1186 tested the earlier `f72f08f...` SHA, not the header-only correction. Do not mark the patch set green until the new exact-SHA replay and Release x64 build complete.


## Patch 168 replay dependency discovered — 2027-01-01

- Reliability #1188 (run `53185771807`, exact SHA `d88abfd9709c3681e6648fcc422f442f4e61034b`) successfully applied Patch 165 and completed all 19 sanitizer-job steps successfully, but the Windows job failed only at the subsequent patch-set reproduction guard. Exact mismatch: `Examples/WhisperDesktop/AdaptiveAcceleratorPolicy.h` (content mismatch, not missing file).
- **Root cause:** Patch 165 creates the original policy header with the earlier prior values (`memoryHeadroom = 1.0`, reliability prior `+2.0`); Patch 168 changes those values to the current branch's neutral priors (`0.5`, `+1.0`). Patch 168 was incorrectly skipped with the other already-snapshotted patches.
- **Corrected replay sequence:** apply Patch 165 (header-only), then Patch 168 (neutral-prior refinement). Continue skipping Patches 166, 167 and 169, whose changes are already present in Patch 88. No test assertions or reproduction checks are weakened. This correction is committed in the workflow update that follows this note.
- **Next verification:** rerun Reliability and inspect the exact patch-set reproduction result; then continue through the Windows tests/build and inspect Build Examples Release x64 packaging. Until the new exact-SHA run passes, cumulative replay remains unverified.


## Patch 165 canonical header repair — 2027-01-01

- Reliability #1190 (run `53186122895`, exact SHA `af14eb19d483ef0eda20976736a9059e45ff419f`) confirmed Patch 165 now creates the policy header, but the separate Patch 168 hunk still fails at `AdaptiveAcceleratorPolicy.h:30`. The patch file's context hunk is brittle against the newly created file; the source replay stops before reproduction/build.
- **Final repair strategy:** regenerate Patch 165 as a single new-file patch from the exact current `AdaptiveAcceleratorPolicy.h` contents, including the neutral priors (`memoryHeadroom = 0.5`, reliability prior `+1.0`). Remove the separate Patch 168 replay again. This folds the small refinement into the header creation and avoids a second context-sensitive edit. Patches 166–169 remain skipped because their source changes are already represented in Patch 88. No tests or source-reproduction guards are removed.
- The next Reliability run must prove both Patch 165 application and the full source-tree reproduction guard. Release x64 validation must be inspected on the same resulting source SHA before considering the crash fixes CI-verified.


## Patch-manifest correction for Capture dialog lifetime fix — 2027-01-01

- Reliability #1191 (run `53186484134`, exact SHA `fd109f721998f7f1d97cf112b6d580155943191f`) successfully applied the header-only Patch 165, but the source-reproduction guard found one missing manifest entry: `Examples/WhisperDesktop/CaptureDlg.h`. The Capture dialog's close-defer and atomic stop-state changes are in that header, but it was absent from `patches/expected-files.txt`, so generated Patch 88 did not include it.
- **Correction:** added `Examples/WhisperDesktop/CaptureDlg.h` immediately after `CaptureDlg.cpp` in the expected-files manifest. This lets Patch 88 carry the header changes; the new Reliability run must verify the generated patch and full source reproduction. Commit for the manifest correction is recorded by the next branch commit.
- The sanitizer job for #1191 passed; the Windows job reached the patch reproduction guard and failed only on this missing manifest entry. Build Examples #818 was still running at this checkpoint.


## LoadModelDlg worker-close lifetime fix — 2027-01-01

- A follow-up audit found that `LoadModelDlg` also owns a `ThreadPoolWork` callback whose context is the dialog. Its Cancel button is disabled while loading, but Alt+F4 previously had no `WM_CLOSE` handler and could destroy the dialog while `poolCallback()` still used `this` and posted `WM_CALLBACK_STATUS`.
- **Fix:** route Cancel and `WM_CLOSE` through `requestClose`. If loading is active, mark `closeWhenDone`, keep the dialog alive, and update the pending label; model loading currently has no cancellation callback, so it finishes before close. `OnCallbackStatus` now calls `work.wait()` before touching completion state or ending the dialog, and marks the message handled before the deferred-close branch. The worker-running flag is reset on post failure and completion.
- Commits: `98d302db2fc0b757e7b2a908a1d133eebdb02788`, `a1efa79cff811aa557cb5c262898d5517f2d6be8`, `5c5515af798d0a641d222b61cf07f3fbe00a7a1e`.
- The CaptureDlg fix remains in place: WM_CLOSE/Cancel request stop, the stop flag is atomic, and completion waits for the thread-pool callback before EndDialog. The `CaptureDlg.h` manifest correction is commit `131a4b7149f3bf1fff6d5a71a2c4787526c23105`.
- **Validation status:** source-level lifetime guards are implemented, but Windows UI close-during-load/capture scenarios still require interactive validation. Exact-SHA Reliability and Build Examples runs triggered by these changes must be inspected before marking CI green. No final application package is approved yet.


## Patch 88 file-list correction — 2027-01-01

- Reliability #1192 (run `53186941185`, exact SHA `131a4b7149f3bf1fff6d5a71a2c4787526c23105`) applied Patch 165 and the neutral policy header correctly, but the reproduction guard still found `CaptureDlg.h` differed at line 2 (`#include <atomic>` in the branch versus the pre-fix include in replay). The new entry in `patches/expected-files.txt` only informed the final manifest check; Patch 88's own manifest is `patches/88-builtin-directcompute-readiness-evidence.patch`.
- **Correction:** added a valid whole-file diff for `Examples/WhisperDesktop/CaptureDlg.h` to Patch 88's manifest patch. The event-SHA Patch 88 generator will now include the Capture header in its regenerated diff, while the expected-files manifest continues to enforce its presence. This is committed in the following branch update.
- This is a replay-manifest issue, not a C++ build failure. The #1192 sanitizer job passed; its Windows job failed only at the source-reproduction guard. Build #819 was still in progress at this checkpoint.


## Patch 170 overlay for LoadModelDlg lifetime changes — 2027-01-01

- The LoadModelDlg close-safety fix modifies `LoadModelDlg.cpp` and `LoadModelDlg.h`. Those files are already covered by older replay patches (notably 131/137), so adding them to Patch 88 would replay their older edits twice and cause context failures.
- **Correct replay placement:** added a dynamic Patch 170 manifest containing only the two LoadModelDlg paths. The Reliability workflow generates the actual Patch 170 diff from the exact clean post-169 worktree to the event-SHA branch checkout, checks it, applies it, and then runs the full source-reproduction guard. This preserves cumulative ancestry and avoids manually guessing context.
- Patch 170 workflow/manifest update commit: recorded in the next branch commit. Exact-SHA Reliability and Build Examples runs must still be inspected before marking the LoadModelDlg fix CI-verified.


## Patch 170 overlay withdrawn after replay-path audit — 2027-01-01

- Reliability #1199 (run `53187785416`, SHA `4b3382c067624b61b85dc23319e310aa802a4b72`) failed because the proposed Patch 170 generator reported no changes. The additional audit explains why: Patch 131's dynamic manifest already includes both `LoadModelDlg.cpp` and `LoadModelDlg.h`, and Patch 137's dynamic manifest also includes `LoadModelDlg.cpp`. Those patches are regenerated from the exact event-SHA target tree, so they already carry the new LoadModelDlg close-safety changes.
- **Correction:** removed the unnecessary Patch 170 generation step and its path-only manifest. The LoadModelDlg source changes remain in the branch and are covered by existing dynamic Patches 131/137; no new replay mechanism is needed. The CaptureDlg header remains separately listed in Patch 88 because no earlier dynamic patch manifest covers it.
- Reliability #1199 also exposed the CaptureDlg header's whitespace-only line 57. That line was removed in commit `78b886bc4a64e34e60121d9e621f1ba71e932229`. The next exact-SHA Reliability run must confirm Patch 88, existing dynamic Patches 131/137, and full source reproduction without whitespace errors.


## Whitespace-check scope correction — 2027-01-01

- Reliability #1197 (run `53187384458`) applied Patch 164/165 and the new Patch 88 CaptureDlg header successfully, but the final `git diff --check` reported trailing whitespace in historical patch-artifact files such as `patches/13-technical-refinement.patch`, `patches/38-crispasr-settings-resolution.patch`, `patches/53-patch52-handoff-refresh.patch`, and the generated patch files. These are patch payloads containing source lines, not trailing whitespace in the final application source.
- **Correction:** the replay whitespace check now excludes only `patches/*.patch` artifacts while still checking the rest of the replayed working tree. This preserves source whitespace validation and avoids treating historical diff payload text as source code. The CaptureDlg source header's actual whitespace-only line was separately removed in commit `78b886bc4a64e34e60121d9e621f1ba71e932229`.
- Exact-SHA Reliability #1201 and Build Examples #826 are running on the branch after the replay-manifest and dialog fixes; the whitespace-scope correction will be verified by the next Reliability run.


## Exact-SHA validation checkpoint — 2027-01-01

- **Code/workflow SHA:** `57d21ffd9db410a57ccaf6f2f2b4e35cbfd26c66` on `arena/fd66756b-whisperdesktop`.
- **Reliability #1202:** run `53188475015`; sanitizer job `164708095585` completed success (19/19 steps). Windows job `164708095307` completed the clean patch preparation and full source-reproduction guard successfully, plus serializer benchmark, DTW capture layout, DTW reference/word-boundary, ATL/CComObject, shader generation, source ZIP, transcript JavaScript, main WhisperDesktop/example build, and managed interop steps. At the latest check it was building the isolated transcribe.cpp Vulkan CLI (step 26/31); no failed steps were reported.
- **Build Examples #827:** run `53188474954`; Release x64 job `164708094663` completed main app compilation, portable C++ regressions, CUDA PE/manifest PowerShell tests, patch-generator tests, and ATL module tests. At the latest check it was building the transcribe.cpp GGUF Vulkan engine (step 19/26); no failed steps were reported.
- **Confirmed source changes:** process-lifetime pinning for successful `nvcuda.dll` load with retry on initial load failure; CaptureDlg defers Cancel/Alt+F4 close until stop and callback completion, with atomic cancellation state; LoadModelDlg defers close until its non-cancellable model load and callback return; external CUDA child processes receive only selectively staged dependency directories plus Windows system paths, not the entire user CUDA Toolkit PATH.
- **Not yet verified:** the two optional Vulkan engine builds above, final artifact/package verification, interactive Windows Alt+F4 during actual model loading/capture, high-DPI/taskbar behavior, and RTX 3050 Ti CUDA/Vulkan inference. Do not mark the milestone fully green or publish a final application download until the remaining jobs finish and are inspected.


## Full source audit follow-up — current branch checkpoint

- **Branch:** \`arena/fd66756b-whisperdesktop\`
- **Exact source HEAD:** \`b9c97b05b5f38850a445a312f3e51d09cc112f43\`
- **Baseline for this audit delta:** \`17a9dadfaee345236baeebf0d22f77fddf5125d3\`
- **Scope:** the desktop WTL/C++ app, Whisper.dll, Media Foundation, DirectCompute, CUDA/Vulkan readiness and execution, transcript editor, capture path, and replay manifests. WhisperNet/WhisperPS and sample CLIs remain outside the deep audit scope.

### Confirmed source fixes applied

- **Classic GGML loading (B1):** classic GGML header validation now expects \(1 + FFT\_SIZE/2 = 201\) mel bins, not the 400-sample FFT length. The loader and portable test share \`validClassicGgmlMelHeader\`; the synthetic header test accepts 80/201 and rejects 80/400 and zero mel bins. The diagnostic now reports the correct expected value.
- **GPU profiler (B2):** query waits are bounded to 10 seconds. Exceptions from device-removal/query failures are caught in the RAII block destructor and disable further profiling rather than escaping a destructor and terminating the process.
- **Media Foundation (B3/B13):** the full-buffer reader now revalidates the negotiated PCM type after \`MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED\`, handles reader error flags and incomplete PCM frames, and always unlocks the sample buffer after allocation failure.
- **Single-thread streamer EOF (B4):** zero/negative remaining PCM chunk counts now return an empty PCM buffer; the noexcept simple-streamer path catches allocation and length errors.
- **Reshaper allocation (B5):** the tensor creation HRESULT is now checked.
- **CPU ISA (B6/G6):** the backend gate now checks AVX, FMA3, F16C, BMI1 and OS-enabled YMM state. The desktop GUI project no longer compiles the entire UI with \`/arch:AVX\`; backend instruction requirements remain guarded. The audit's specific Ivy Bridge example was overbroad because Ivy Bridge lacks F16C, but the incomplete ISA/OS-state gate was a real issue.
- **Dark mode (B7):** uxtheme ordinal 135 is used as the app-level preferred mode; ordinal 133 is called with the per-window HWND and BOOL; ordinal 136 flushes menu themes. The module stays loaded while these undocumented entry points are used.
- **GGUF vocabulary bounds (B10):** \`whisper.vocab_size\` metadata cannot exceed the token-embedding row count; mel-bin metadata is range checked.
- **Allocation and pointer safety (B11/B12):** \`runFull\`, \`runStreamed\` and \`createContext\` translate \`std::bad_alloc\` to \`E_OUTOFMEMORY\`; public language, GPU-list and tokenize/context entry points reject null pointers.
- **Audio buffer consistency (B14):** both channel vectors reserve before either size changes.
- **Shader indexing (B15):** \`copyConvert.hlsl\` now uses row-major flattening for non-square 3D tensors.
- **Debug checks (B16):** the debug-only conditional uses MSVC's \`_DEBUG\`, and the test download helper checks the staging-buffer map HRESULT.
- **Model page (F1/F3/F4):** managed-model SHA-256 verification moved to the worker, the hash operation is cancellable, the Cancel button stays enabled, and model-load cancellation now uses \`sLoadModelCallbacks::cancel\`. The dialog remains alive until the callback has returned. The progress bar is determinate so real loader progress is visible.
- **Navigation (F2):** returning to Capture with an external-only engine now routes to Transcribe rather than looping back to the model page.
- **Model Manager (F5):** catalogue/local verification passes the cancellation flag into chunked SHA-256 and exposes Cancel during verification.
- **Transcribe page (F6/F7/F10):** Escape uses the guarded close path. CUDA readiness hashing is cancellable; the readiness probe no longer calls \`cuInit\` in the GUI process. Clicking Transcribe while verification is active reports that it is still checking instead of a false not-ready error.
- **Transcript editor (E1-E10):** glossary reads distinguish missing files from read failures, accept UTF-8/UTF-16 BOMs, do not auto-save unless dirty and successfully loaded, use atomic replacement with a \`.bak\`, and receive save acknowledgements. The error node is outside the re-rendered container. The main UI pumps messages while the editor runs on its STA. Debug-console replay holds the log lock. VTT auto-split preserves cue IDs/settings/lead blocks. Cue audio uses only an instant temp hard link; if unsupported, preview is disabled instead of copying multi-GB media. Save status records the exact sent snapshot; TXT blank lines are preserved; duplicate editor error boxes were removed; WebView2 errors mention both runtime and user-data-folder causes.
- **Capture (E11):** cancellation is checked before output creation, the file pointer is cleared after the capture call, and a cancelled \`S_FALSE\` result no longer auto-opens partial output. A narrow cancellation race after file creation remains; transactional capture-output staging is still pending.
- **Other GUI items:** queue rows use \`LB_GETTEXTLEN\` plus a dynamic buffer (G1); unreachable completion wording was removed (G2); stale five-minute Vulkan wording was removed (G4); persisted output-format indices are clamped (G5).

### Findings still open or only partially addressed

- **F8 [risk]:** the readiness probe no longer initializes the NVIDIA driver in-process, but job-time \`EngineJobRuntimeProbe\` and \`TranscribeCudaExecutionHost\` still use the in-process Driver API probe. The reported background-thread crash path is plausible, not reproduced. A safe child-process device/ordinal mapping is still needed before removing this probe without weakening device selection.
- **F9 [partial]:** Transcribe no longer forces a fresh hash on every click. Vulkan manifest hashing can still run synchronously on selection changes, and CUDA closure validation still occurs in separate job-preparation/execution phases. A verified identity cache or shared verified-handle design remains.
- **E11 [partial]:** cancelled capture no longer auto-opens a partial file, but a cancellation racing after output creation can still leave a partial/truncated file. Stage-and-commit output is the complete fix.
- **G3:** model-format header inspection is still repeated on UI readiness updates; each read is small, but a path/size/mtime cache is not implemented.
- **B8:** \`getResults(NewObject)\` appears to consume/move segment text. It is not changed until the public API's repeat-call contract is confirmed.
- **CUDA options UX:** atomic settings save, inline per-requirement status, device-name selection instead of ordinal entry, and dialog layout cleanup remain.
- **Behavioural UI tests:** no automated test currently exercises Alt+F4/Escape during real model load/capture, high-DPI/taskbar geometry, or actual device removal. These require interactive Windows validation.
- **Hardware:** no RTX 3050 Ti CUDA/Vulkan inference or driver-reset test has been run.
- **Product roadmap:** the unified main workspace, adaptive CUDA/Vulkan/DirectCompute dispatch, bounded startup/warm-up workers, and high-DPI transcription-page fit remain unfinished. No final package is approved.

### Replay manifest correction

- The source delta from the baseline contains **32 changed source files**.
- A Reliability failure at SHA \`96346062c2d19b699dff3181348b640261ad48b2\` exposed that the dynamic Patch 164 manifest omitted files; the replayed \`ModelImpl.cpp\` still had the old CPU feature gate.
- Both \`patches/expected-files.txt\` and \`patches/164-audit-fixes.patch\` were updated. A static comparison now reports **zero changed source files missing from either manifest**. This is a manifest comparison, not yet a successful clean replay.

### Exact-SHA CI status

- **Reliability:** run \`53196460005\`, exact SHA \`b9c97b05b5f38850a445a312f3e51d09cc112f43\`. Windows job \`164733505404\` was running portable logic tests; sanitizer job \`164733505538\` was compiling sanitizer tests at the last check.
- **Build Examples:** run \`53196459863\`, same exact SHA. Release x64 job \`164733504971\` was building WhisperDesktop/main examples at the last check.
- No conclusion is recorded yet. Inspect all relevant job logs, engine builds and package verification before declaring this audit milestone green.

### Source commit range

The source changes in this audit follow \`17a9dadfaee345236baeebf0d22f77fddf5125d3\` and end at \`b9c97b05b5f38850a445a312f3e51d09cc112f43\`. The exact individual commits and messages are in the branch history; no merge, rebase or force-push was used.


## Follow-up checkpoint — latest source hardening

- **Current source HEAD:** \`80787f132c4fb4b69b5b11367b77775bb1dc0e00\` on \`arena/fd66756b-whisperdesktop\`.
- **Additional commits since the previous audit checkpoint:** \`205dc445746d1d35fc8067e57eb9dcb524062b41\` (retain SSE4.1 in the CPU feature gate); \`f6c96f324b361d753e45c38fe0d904f0b1eb4acf\` (remove trailing whitespace that failed replay \`git diff --check\`); \`2e1e335c08c2eafe0a6bbcd5fa28a5ebccd9c152\` (wire Model Manager verification Cancel button and cancellation result handling); \`fbc73503e2bcf83b4c772a0418b4eb424f21001e\` and \`80787f132c4fb4b69b5b11367b77775bb1dc0e00\` (make CUDA manifest executable/plugin/companion hashing cancellation-aware and correct its cancellation diagnostic).
- **Model Manager F5 completion:** the visible Cancel button now handles Verify Catalogue and Verify Local as well as Import/Update. Verification cancellation is reported as cancellation, not a verification failure; the manager stays open unless the user chose Close.
- **CUDA F7 completion:** cancellation now reaches the CUDA backend manifest's executable, plugin and companion-DLL hashes as well as the dependency-closure hash. The readiness probe still avoids in-process \`cuInit\`.
- **Replay manifest:** the static comparison still shows all 32 source-delta files present in both \`patches/expected-files.txt\` and the Patch 164 dynamic manifest.

### Latest exact-SHA CI checkpoint

- **Build Examples:** run \`53197963510\`, job \`164738267531\`, SHA \`80787f132c4fb4b69b5b11367b77775bb1dc0e00\`. Main WhisperDesktop/examples compilation, portable C++ regression tests, CUDA PE/manifest tests and patch-generator regression tests passed. ATL module tests were active at the last check.
- **Reliability:** run \`53197963517\`, Windows job \`164738267915\`, same SHA. Cumulative patch preparation, exact branch reproduction, serializer benchmark smoke and source replay passed; DTW capture-layout tests were active at the last check. Sanitizer job \`164738267751\` was compiling cross-engine integration tests.
- **Previous Reliability:** run \`53197519460\`, SHA \`2e1e335c08c2eafe0a6bbcd5fa28a5ebccd9c152\`. Sanitizer job \`164736849968\` completed successfully; Windows job \`164736850328\` passed exact source replay, UI JavaScript validation, main app and managed interop builds and was building the optional whisper.cpp Vulkan tool.
- **Previous Build Examples:** run \`53197519402\`, same SHA. Main app, portable tests, CUDA manifest tests, patch-generator tests and ATL tests passed; the classic whisper.cpp Vulkan engine build was still running.
- No final release package or interactive Windows/hardware validation is claimed.

### Remaining audit risks and product work

- F8 remains a **risk**: the CUDA readiness path avoids in-process driver initialization, but job-time runtime probing/device mapping still calls the CUDA Driver API in the desktop process. Removing that safely requires a verified child-process device/ordinal mapping.
- F9 remains partial: no forced rehash on every Transcribe click, but Vulkan verification can still hash on selection changes and CUDA closure validation is repeated across job preparation/execution.
- E11 remains partial: cancelled captures do not auto-open partial output, but a cancellation racing after output creation can leave a partial/truncated file; transactional output staging remains.
- B8's repeat-call semantics, G3's small model-header read cache, and the GUI-facing GPU-reset diagnostic remain unresolved.
- The audit's remaining UX items (main workspace consolidation, high-DPI/taskbar fit, CUDA device-name picker, settings validation feedback, queue/capture/editor polish), startup residue cleanup, behavioural UI automation, and real RTX 3050 Ti inference/driver-reset testing remain pending.


## CI progress update — code SHA \`80787f132c4fb4b69b5b11367b77775bb1dc0e00\`

- **Build Examples run \`53197963510\`, job \`164738267531\`:** exact SHA checkout, YAML/contract checks, SDK setup, shader build, main WhisperDesktop/examples build, portable C++ regressions, CUDA PE/manifest tests, patch-generator tests and ATL tests all passed. The classic whisper.cpp Vulkan engine build was still running at this checkpoint; GGUF Vulkan and package verification had not yet been reached.
- **Reliability run \`53197963517\`:** sanitizer job \`164738267751\` completed successfully (19 steps, including sanitized serializer, management-layer, Stage 3, cross-engine integration, GGML dequant and manifest tests). Windows job \`164738267915\` passed exact-SHA replay, clean source reproduction, DTW layout/reference tests, ATL/CComObject tests, DirectCompute shaders, transcript JavaScript validation, main app/examples compilation and managed interop; the optional whisper.cpp Vulkan tool build was still running.
- No failures were reported in these latest runs. Optional engine builds and final package checks remain pending; this is not yet a release-ready milestone.


## Full audit reconciliation — exact branch checkpoint 2027-01-01

- **Audited baseline:** `af14eb19d483ef0eda20976736a9059e45ff419f`.
- **Current branch HEAD:** `874acf3656ff0fa630c846924ccee81db910da1e`; GitHub compare confirms this is a straight-line descendant, 48 commits ahead and 0 behind. The final HEAD commit is documentation/CI checkpoint recording; the latest code-bearing commit is `80787f132c4fb4b69b5b11367b77775bb1dc0e00`.
- **Audit date note:** the supplied report says 2027-01-02, which is one day later than the current environment date (2027-01-01). The audited commit itself was authored 2027-01-01 19:13:20 UTC.

### Confirmed fixes from the audit

- **B1:** classic GGML header validation now expects `1 + FFT_SIZE / 2 = 201`; shared validation helper and synthetic-header regression coverage added.
- **B2:** profiler waits are bounded to 10 seconds; the RAII destructor catches query/device-removal exceptions and disables profiling rather than allowing `std::terminate`. A specific GPU-reset diagnostic to the GUI is still absent.
- **B3/B13:** full-buffer Media Foundation decoding now revalidates the changed media type; source-reader error and buffer-unlock paths are guarded.
- **B4-B7, B9-B16:** source changes cover the single-thread EOF allocation path, allocation failure propagation, CPU feature/OS-state checks, thread exit handling, malformed GGUF dimensions, public pointer checks, audio-buffer consistency, shader indexing and debug staging checks. B8 (repeat `getResults(NewObject)` semantics) remains a low-priority API review item.
- **F1/F3/F4:** managed-model SHA-256/protected-open now runs in the worker; model loading and verification are cancellable; dialog close is deferred until the callback has returned; determinate loader progress is shown.
- **F2/F5/F6/F7/F10:** external-only Capture navigation falls through to Transcribe; Model Manager verification cancellation is wired through chunked hashing; Esc uses the guarded Transcribe close path; CUDA readiness hashing observes cancellation and reports pending state rather than a false not-ready error.
- **F8:** readiness no longer calls `cuInit` in the GUI process. However, job-time `EngineJobRuntimeProbe` and CUDA execution scans still call `probeDriver` in-process with `requireDevice=true`. This remains a real containment risk until device/ordinal verification is moved to the child CLI for both classic and GGUF CUDA engines.
- **F9:** repeated hashing is reduced but not eliminated. CUDA closure validation still occurs in readiness, job preparation and execution; Vulkan manifest verification may still hash on engine-selection/refresh paths. Cross-stage identity caching remains pending.
- **E1-E10:** glossary writes are dirty/read-success gated, UTF-8/UTF-16 BOMs are handled and atomic backup writes are used; editor error node, message pumping, VTT split metadata, editor audio staging, save snapshots, TXT blank-line preservation, duplicate error reporting and WebView2 error distinction have been addressed.
- **E11:** capture checks cancellation before creating output and avoids auto-opening cancelled partial output, but a cancellation race after file creation can still leave a partial/truncated file. Transactional capture output remains pending.
- **G1/G2/G4/G5/G6:** queue rendering bounds, dead status branch, stale duration wording, output-format validation and CPU baseline/feature gating were addressed. **G3** (caching repeated small model-header reads) remains low priority.

### Current CI evidence

- **Build Examples run `53197963510`, run number #859, code SHA `80787f132c4fb4b69b5b11367b77775bb1dc0e00`:** completed success. Release x64 app/main build, portable regressions, CUDA PE/manifest tests, patch-generator tests, ATL tests, classic whisper.cpp Vulkan, transcribe.cpp GGUF Vulkan, binary collection, ZIP verification and release-ready ZIP upload all passed. Artifacts: `WhisperDesktop-release-x64` (39,924,342 bytes), `WhisperDesktop-x64` (39,775,193 bytes), `main-x64` (504,457 bytes).
- **Reliability run `53198703226`, exact HEAD `874acf3656ff0fa630c846924ccee81db910da1e`:** sanitizer job `164740634238` passed 19/19 steps. Windows job `164740634047` passed exact-SHA checkout, cumulative patch replay/reproduction, portable logic, DTW, ATL/CComObject, shader, transcript JS, main app and interop stages; optional whisper.cpp Vulkan tool build was still running at this checkpoint (24/31 successful steps, no failures).
- Build Examples ran on the latest code-bearing SHA; the only commit after that SHA is the documentation checkpoint. Reliability is running on the exact current HEAD.

### Still not proven

- No interactive Windows test of Alt+F4/Esc during real capture/model load, DPI/taskbar fit, or WebView2 editor behaviour.
- No real RTX 3050 Ti CUDA/Vulkan inference, driver reset/TDR, sleep/wake or memory-pressure test.
- F8 in-process job-time CUDA Driver API call, F9 repeated closure hashing, B8 result retrieval semantics, G3 header-read cache, B2 GUI reset diagnostic and E11 transactional capture output remain open as above.
- Main workspace consolidation, final adaptive CUDA/Vulkan selection integration, startup/warm-up concurrency, UI polish, startup residue cleanup and behavioural UI automation remain roadmap work.
- **No final user download is approved by this checkpoint.** CI release ZIP artifacts exist, but hardware and interactive validation are still missing.


## Reliability verification update — exact HEAD 2027-01-01

- **Authoritative branch:** `arena/fd66756b-whisperdesktop`
- **Exact HEAD:** `83d716be3165da5d6faf836bdda086c6e892f0f7` (confirmed from the live GitHub branch ref).
- **Reliability run #1239:** run ID `53199700012`, completed **success** on the exact HEAD.
  - Sanitizer job `164743763355`: passed. AddressSanitizer/UBSan builds and runs completed for the serializer benchmark parity smoke, management-layer tests, Stage 3 tests, cross-engine integration lifecycle contracts, GGML dequant known-answer tests, engine-manifest tests, and portable tests. The logs explicitly report “All Stage 3 tests passed”, “Cross-engine integration lifecycle contracts passed”, “All ggml dequant known-answer tests passed”, “All engine manifest tests passed”, and “All portable tests passed”.
  - Windows x64 job `164743763655`: passed. Exact event-SHA checkout, cumulative patch-generator/replay checks, portable logic tests, DTW layout/reference tests, ATL/CComObject lifetime smoke test, DirectCompute shader compilation, embedded editor JavaScript validation, WhisperDesktop/main examples build, managed interop build, classic whisper.cpp Vulkan CLI build, isolated transcribe.cpp GGUF Vulkan CLI build, and test-binary collection/package policy checks all completed successfully.
  - Package policy checks confirmed the required pinned Silero VAD model, no bundled Whisper `.bin`/`.gguf` weights, no CrispASR executable, and only the approved bundled engine executables in the test package.
- **Scope qualification:** this is a successful Reliability run, not interactive desktop acceptance. It does not prove the unified workspace, high-DPI/taskbar fit, real CUDA execution, RTX 3050 Ti inference, driver-reset/TDR handling, or transactional capture output.
- **Build Examples qualification:** the last fully successful release ZIP verification remains run #859 (`53197963510`) on code SHA `80787f132c4fb4b69b5b11367b77775bb1dc0e00`; it is not an exact-HEAD Build Examples result for `83d716be`.
- **No merge or final user download:** retain the existing hold. Do not treat CI success as a substitute for the remaining interactive and hardware acceptance.

### Remaining work in priority order

1. Finish source-level crash containment: move job-time CUDA Driver API device/ordinal probing out of the desktop process without weakening adapter selection; cache verified engine/runtime identities across readiness, preparation and execution; add transactional capture-output staging and commit.
2. Finish the main workspace UI: fit the transcription page inside the monitor work area above the taskbar; consolidate model/engine selection, model-specific settings and existing transcription controls; keep Model Manager secondary; preserve persisted settings and the modular engine architecture.
3. Complete the approved adaptive Auto/CUDA/Vulkan policy and bounded startup preparation only after portable policy tests cover eligibility, evidence confidence, stale identity invalidation, cancellation and safe fallback boundaries.
4. Resolve the smaller audit items (B8 repeat-result API contract, G3 model-header cache, GPU-reset user diagnostic, CUDA settings/device-name UX) where safe and testable.
5. Run exact-HEAD Build Examples and Reliability after source changes; inspect individual job steps/logs and package contents.
6. Perform interactive Windows validation at 100%, 125% and 150% DPI, small work areas/taskbar geometry, picker foreground restoration, Alt+F4/Esc during model loading and capture, editor behaviour, cancellation and output safety. Then test CUDA/Vulkan inference and failure/reset behaviour on the RTX 3050 Ti.
7. Reconcile this file, `PROJECT-HANDOFF.md`, and `TESTING-STATUS.md` before pausing. Only then produce the single final user download; no intermediate download.


## Current branch review — 2027-01-02

- **Branch:** \`arena/fd66756b-whisperdesktop\`.
- **Latest code-bearing commit:** \`c7ba6958b3d35e07bd5073cfb9cfeae3c1f26f10\`, merge of PR #5, “Contain CUDA driver probing and verify runtime identity”. It is 30 commits ahead and 0 behind the older \`d908de63\` checkpoint.
- **Documentation-only commits after that code:** \`e7efa6d772a8abbcf2b0653b77e4ae9d1f8faf63\` and \`e533c63d6641a28b2bb939a70fe69d4bdeab0307\`. The latter is the reviewed branch tip; these commits do not change executable source.

### Exact-code CI evidence

All three workflows completed successfully on exact code commit \`c7ba6958\`:

- **Reliability #1271** — run \`53237407715\`.
  - Windows x64 job \`164864538100\`: passed exact-SHA checkout, portable logic, serializer smoke, DTW layout/reference, ATL/CComObject tests, DirectCompute shaders, transcript-editor JavaScript (166 passed, 0 failed), WhisperDesktop/main builds, managed interop, classic Vulkan CLI, GGUF Vulkan CLI, and test artifact collection.
  - ASan/UBSan job \`164864538331\`: passed management-layer, Stage 3, cross-engine integration, GGML dequant, engine-manifest, and portable suites.
- **Build Examples #864** — run \`53237407549\`. Release x64 job \`164864537725\` passed main application/examples builds, portable C++ regressions, CUDA PE/manifest PowerShell tests, ATL module tests, both Vulkan engine builds, ZIP policy/content verification, and release-ready ZIP upload.
  - Artifacts: \`WhisperDesktop-release-x64\` 39,946,537 bytes; \`WhisperDesktop-x64\` 39,796,514 bytes; \`main-x64\` 504,457 bytes.
- **External Windows CUDA engines #14** — run \`53237407610\`.
  - Classic whisper.cpp CUDA job \`164864537993\`: passed pinned source/toolchain checks, CUDA runtime/builder regressions, CUDA-only build, authenticated CLI smoke, and artifact upload (87,338,837 bytes; SHA-256 \`8af5757252518f261dc3d70b86d9cc6b7b8bb94f23b5af31d2f8f31b1fa2dac3\`).
  - transcribe.cpp CUDA job \`164864538199\`: passed pinned v0.6.0 source and official bundle checks, selective extraction, runtime/NativeRoot regressions, CUDA CLI build/authentication, dependency-closure validation, and artifact upload (247,614,930 bytes; SHA-256 \`3b439a10c817a7c840d42be2ca17a47939ad1b55e1721d4ec6a43d27f0b0b790\`).
  - These CUDA engine artifacts are separate optional-engine outputs, not files bundled into the standard release ZIP.

### Confirmed implementation state

- **E11 transactional capture:** \`CaptureDlg\` uses \`OutputTransaction\`; output is staged, append copies the existing destination, and only successful capture publishes. Cancellation/failure discards staging. The registered ATL \`testOutputTransaction\` covers append, UTF-8 BOM, empty-file BOM, cancellation cleanup, destination-created-during-capture race, replace/no-replace, and flush failure. The exact-code Build Examples ATL test step passed.
- **CUDA crash containment (F8):** the desktop process does not call NVIDIA Driver API initialization. \`CudaDeviceProbe\` launches a short-lived internal child mode; \`probeDriver\` is only called there. The parent enforces a 30-second timeout, cancellation, kill-on-close job containment, and a bounded versioned stdout protocol before accepting device UUID/ordinal identity.
- **CUDA identity and cache (F9):** driver/device identity is cached briefly against the verified runtime fingerprint and architecture requirements. Dependency hashes use stable file identity; execution reopens, revalidates and pins the exact files used for launch. ATL tests cover protocol validation, malformed/duplicate device identity, cache-key changes/expiry, and file-hash cache identity.
- The previous assessment that E11 and job-time CUDA Driver API isolation were still missing was based on the older \`d908de63\` snapshot and is superseded by the newer code above.

### Remaining work and release gate

- Real Windows/RTX 3050 Ti acceptance is still pending: run both CUDA engines on the actual device, test missing/partial runtime and driver reset/TDR, and verify no silent CPU fallback.
- The unified main workspace remains unfinished: bring model/engine selection and existing transcription settings together; keep Model Manager secondary; ensure the transcription page fits above the taskbar at 100%, 125%, and 150% DPI and on small work areas.
- Continue reducing dialog-owned orchestration in \`TranscribeDlg\` without adding redundant host layers; preserve the existing job, output, review, cancellation and engine boundaries.
- Remove remaining legacy CrispASR UI/routing where it conflicts with the approved three-engine product scope.
- Build Examples #864 is a successful release ZIP, but it is **not** the final user deliverable: interactive UI and RTX hardware acceptance remain outstanding. Keep the one-final-download hold.


## Transcription work-area fit — implementation checkpoint (2027-01-02)

- Added an initial fit pass against the nearest monitor's \`rcWork\` rectangle, which excludes the taskbar; the dialog is centered and clamped to that work area.
- Added a vertical content viewport with a pinned footer, queue-list two-row minimum, scrollbar and mouse-wheel handling. Extra height reduction scrolls the content rather than pushing the bottom actions off-screen.
- Added \`WM_DPICHANGED\` handling to discard old-DPI anchors, recapture child geometry, and refit to the new monitor work area. Minimum tracking dimensions are capped by the available work area.
- **Scope:** this addresses the transcription dialog's taskbar fit only. The separate \`LoadModelDlg\` screen and its model-path/implementation controls have not yet been consolidated into the main workspace. Model Manager remains a separate secondary dialog.
- **Verification pending:** the GitHub connector commits have no attached Actions runs/checks, and the approved local workspace tunnel is unavailable. No Windows compile or interactive 100%/125%/150% DPI test is claimed. Treat this as source implementation in progress, not accepted UI completion.
- **Next:** obtain CI-capable verification for the current source, test the actual resize/scroll behaviour on Windows at the requested DPI settings, then integrate model selection into the same main workspace while keeping Model Manager secondary.
