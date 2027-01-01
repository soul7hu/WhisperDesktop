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

## Current handoff — 2027-01-01 replay whitespace fix and UI redesign queued

- **Branch:** `arena/fd66756b-whisperdesktop`; exact code/replay HEAD `332b884c2bd410d7cb5a9e5f485299e0e97083e5`.
- Reliability #1125 (`53133086518`) failed because `Examples/main/params.cpp` had a trailing tab after `#endif`; the generated Patch 164 had the same added trailing tab. Fixed source in `a195eb3d490ef06935d28f80d4c04d6c2d794e69` and the added line in `patches/164-audit-fixes.patch` in `332b884c2bd410d7cb5a9e5f485299e0e97083e5`. Latest exact-HEAD CI: Reliability #1127 (`53133913108`) and Build Examples #771 (`53133913094`) in progress. Do not mark the batch complete until both jobs finish and patch replay is inspected.
- **Next user-requested work after CI:** consolidate the startup `LoadModelDlg` and `TranscribeDlg` into one main workspace. Model selection and engine choice should be together with the selected model's settings beside them; bring all existing first-page settings (model path, implementation, advanced, and manager access) into that workspace, while retaining the second-page transcription controls. Model Manager remains a secondary management action. Keep the modular engine backend architecture. First fix the current second-page work-area/taskbar clipping with a robust fit/scroll/reflow approach; current vertical shrink is constrained by queue-list minimum height. Preserve model-loading lifecycle, validation, settings keys, GPU readiness, output safety, and cancellation semantics. No UI source changes have been made for this redesign yet.

## CI follow-up — patch replay manifest correction

Reliability run #1122 (`53132465727`) failed before compilation because `Examples/main/params.cpp` was absent from both `patches/expected-files.txt` and `patches/164-audit-fixes.patch`. The portable sanitizer job passed. This was a patch replay bookkeeping omission, not a C++ compile failure.

Fixed by adding a complete diff for `Examples/main/params.cpp` to patch 164 and adding the source path to the expected-files manifest. Commits: `b83b3b6ec3f440c248138474053608e05976a1a2`, `88e62e9fc0837bff3cf8af10163ea6721652ce93`; removed placeholder index metadata in `45b389130668ee3c5fa5b3f2d4bfa0da3dc30ca3`. Current HEAD: `45b389130668ee3c5fa5b3f2d4bfa0da3dc30ca3`.

Exact latest reruns are pending: Reliability #1124 / `53133057394`; Build Examples #768 / `53133056961`. #1123 / `53133053573` is running on the preceding patch commit. Verify #1124 patch-reproduction step and Build #768 jobs before proceeding.

## Current handoff update — 2027-01-01 (audit stability fixes)

**Active branch:** `arena/fd66756b-whisperdesktop`  
**Latest source HEAD:** `1bd9ebd5d10570846aab6f2d03e61f2b9cec94a4`  
**Target:** `test/reliability-patches` — no merge/rebase.

### Confirmed user issue and applied changes
The user reports that the app sometimes goes behind other windows after a picker and must be restored from the taskbar. Treat this as a user-reported reproduction of the earlier picker z-order concern. The STA picker now has a worker-owned popup in the application's owned-window z-order group and restores foreground only if the app was foreground before the picker. Open/save pickers use `OFN_NOCHANGEDIR`, report common-dialog errors (not ordinary cancellation), and normalize quoted initial paths.

Other source fixes: Capture entry and worker guard against a missing built-in model; unavailable saved GPU selections are preserved; command-line parsing rejects missing/malformed values; stale CUDA readiness results invalidate the cache and cause a fresh current-selection probe; unreadable unrelated CUDA runtime subfolders are skipped with a warning while dependency-closure validation remains strict.

### Source commits
- `d5e4a699694f33f5a1836dbcbf368ae7aa61629f` — picker foreground/z-order + common-dialog diagnostics + no-changedir.
- `39d2820c4e3b2d54ca736460f3c7673be7536e2b`, `0ef76fa040c616543dbb03bbbcc53a27552d60af` — Capture null-model guards.
- `04cc0b6f2d2d1587bf7302f723ef56e997276e38` — preserve unavailable saved GPU.
- `4713ef5a49dfb1e8c7f22eecfdf5b59cef18575b` — safe main.exe option parsing.
- `a72e1e95c170ffff0b4eb58f3b5dd856c36fe290` — stale CUDA probe cache invalidation/reschedule.
- `2b2b5bc06a78f3c912264b0c236c16c0a2703728` — skip inaccessible unrelated CUDA subfolders with warning.
- `1bd9ebd5d10570846aab6f2d03e61f2b9cec94a4` — quoted/whitespace picker path normalization.

### Validation / next actions
Latest exact-HEAD CI was queued: Reliability #1122 / run `53132465727`; Build Examples #766 / run `53132465647`. Older #1114/#758 success applies only to `7ed89ef`. No local build, interactive Windows picker test, CUDA engine build, or GPU inference was performed. Inspect individual jobs/logs before marking green.

F4/F5/F10 remain deferred pending a sound cancellation, worker lifetime, and file-handle design. F8 remains unproven; F9 needs high-DPI interactive validation. CrispASR UI work is deferred because it is not in the current three-engine first-class product scope. Next: verify latest CI and have the user exercise open/save/folder pickers to confirm foreground stability. Do not merge yet.

## Current handoff update — 2027-01-01

**Active branch:** `arena/fd66756b-whisperdesktop`  
**Code/test candidate:** `7ed89ef9834a0453a84fc0f63c4bef1f64409e61`  
**Target:** `test/reliability-patches`  
**Merge base:** `5e3848383ba8358d6092174b79eea3f025a05b15` — 90 ahead / 0 behind at this checkpoint. No merge or rebase.

### Audit review
The two newly supplied audit reports are not implementation-accurate: they describe WPF/C# and SenseVoice/ONNX code paths that are not present in this WTL/C++ branch. Their proposed C# async manager, ONNX CUDA provider loader, `SetDllDirectory`, P/Invoke marshalling changes, and `GC.Collect()` are rejected as inapplicable. Their broad themes were checked against actual code: model loading already runs through the worker; model selection mapping has portable tests; DPI/resizing, cancellation, drag/drop, wide-path handling, output transactions, and model verification already have branch implementations/tests. No unverified memory-leak/OOM/FLAC/scheduler claims were changed.

### Confirmed and applied
- Existing fix `99c64a1f1a998ec7069b3e8ce09b9615d2b23fe3`: fixes STA shell-dialog ownership/pumping for model and CUDA folder pickers; wraps NVIDIA driver DLL/API calls with SEH guards.
- `179cf25b0c17b62b7680ddefc1ee446894a3d408`: fixes shared CUDA staging-root races. Root creation tolerates a concurrent creator only after rechecking directory/non-reparse attributes; per-job cleanup removes only its unique GUID child and leaves the shared root in place.
- `4523f33953f97db7f4a2eca6b614704cf377ba63`: removes unsafe MTA fallback when STA event/thread/COM initialization fails.
- `ccdcad31305a83dd94d719644fb13911d8ca4de1` / `784d71e4597b03d69389e8c652241420523ed533`: add an eight-worker × twelve-iteration overlapping CUDA stage/cleanup stress test in `Tools/AtlModuleTests/AtlModuleTests.cpp`.
- `7ed89ef9834a0453a84fc0f63c4bef1f64409e61`: includes the ATL test file in `patches/164-audit-fixes.patch`; `expected-files.txt` already contains it.

### CI and pending work
- Exact candidate CI: Reliability run `53129457629` (#1114) and Build Examples run `53129457628` (#758), both in progress at handoff. Inspect individual jobs, especially patch replay and the ATL module test step.
- No CUDA engine build/GPU inference workflow run for this arena branch. Do not claim runtime validation from PE/manifest checks alone.
- Next: wait for both exact-SHA workflows; fix any compile/test/replay failure; update this handoff with job-level outcomes. Then request Windows acceptance of first-page model switching and CUDA runtime selection, followed by real RTX 3050 Ti CUDA inference. Do not merge until those are complete.

## ▶ AI AGENT PICKUP — READ THIS FIRST (written 2026-12-30, Patch 163 complete)

**If you are a fresh AI agent (or the user) picking this project up cold, read this section, then `git log --oneline -15`, then the dated sections below. Everything needed to continue safely is here.**

### 0. TL;DR state right now

- **App:** WhisperDesktop — native **WTL/C++ Windows** desktop app (transcription via built-in whisper.cpp / CUDA / Vulkan / transcribe.cpp GGUF / CrispASR engines, Media Foundation audio, WebView2 transcript editor). Version `1.0.0.0`, portable ZIP (`WhisperDesktop-x64` artifact from the Build Examples workflow). **Rust and Tauri/Web rewrites are rejected by the user — never propose them again.**
- **Branch:** all work happens on **`arena/fd66756b-whisperdesktop`** (this branch), branched from `5e38483` = tip of `test/reliability-patches`. Validated code tip **`90df934`** (Reliability `53033655729` + Build `53033659327`, both success, 2026-12-31); docs commits are `[skip ci]` on top.
- **⚠️ USER HOLD (2026-12-30, extended 2026-12-31):** the user is personally testing Patch 163 (+164+165, the UI/UX round, and the 2026-12-31 batch: go-to-line, per-row queue buttons, CrispASR presence-gating, DPI) and wants it **stable before any merge** into `test/reliability-patches`. **Do not merge/push this branch into `test/reliability-patches` or `master` until the user explicitly says it is stable.** `test/reliability-patches` still stops at `5e38483`; patches 89–164 exist only here.
- **Patches:** base `5e38483` already contains patches 01–87 applied + 88 committed. Patches **89–164** are *generator* patches replayed at CI time (see §2). `patches/expected-files.txt` = **240** files.

### 1. Where things live

| What | Where |
|---|---|
| Repo | `soul7hu/WhisperDesktop` (GitHub); sandbox clone at `/home/user/WhisperDesktop` |
| Working branch | `arena/fd66756b-whisperdesktop` — **only branch you may commit/push to** in an Arena session |
| Upstream tracks | `test/reliability-patches` (= `5e38483`, patches 01–88 committed) and `master` (older, `b90dbff`) — **do not touch until user approves merge** |
| App sources | `Examples/WhisperDesktop/` (single big WTL app; `TranscribeDlg.cpp` alone is ~3,700 lines) |
| Portable tests | `Tools/PortableTests/` (g++-compilable suites; 5 suites compiled in CI) |
| Patch system | `patches/*.patch` (manifests for 89–164) + `scripts/generate_patch_from_worktree.py` |
| CI | `.github/workflows/reliability-test.yml`, `.github/workflows/build.yml` |
| Docs (read in this order) | this file (`PROJECT-HANDOFF.md`), `overhaul.md` (latest addendum on top), `TESTING-STATUS.md` |

Sandbox gotchas: local git fetch refspec is narrow (only `master` + the arena branch) — use `git ls-remote` or explicit `git fetch origin <ref>:<ref>` for other refs. `/tmp` artifacts from prior sessions (`editor_test.mjs`, `venv-yaml`) are ephemeral; recreate if missing (Node 22 and Python are available; system pip is PEP-668-blocked — use `/tmp/venv-yaml` or `python3 -m venv`).

### 2. The patch/replay system — understand this or you will break CI

The branch tree is the *complete current source*, but CI additionally proves it is reproducible by **replaying** history onto the base commit:

1. CI checks out base `080e7e1…`, applies a CR/EOF fix, applies `patches/01`–`87` (`Apply-Patch`), then committed `88`.
2. For each patch **89–164**, the workflow runs `scripts/generate_patch_from_worktree.py --base-root <replayed tree> --target-root <branch checkout> --manifest-patch patches/NN-*.patch`. The manifest is just `diff --git a/<path> b/<path>` lines; the generator diffs base vs branch for exactly those paths and emits a real patch. CI `git apply --ignore-whitespace` it, then **SHA-256-compares** each replayed file against the branch file. Mismatch = failure.
3. A later step zips exactly the 238 `expected-files.txt` paths (+ handoff docs) and verifies each is present and that no *unexpected* source extensions appear (`.cpp/.h/.manifest/.html`; repo-root `WhisperDesktop-fixer.html` is an excluded reference page).
4. **Consequence for you:** any file you change that is part of the app must be listed in the *next* patch's manifest (e.g. Patch 164), and you must add a replay block in `reliability-test.yml` copied from the Patch 163 block (renumbered; exactly one copy must remain). New *source* files must also be added to `expected-files.txt`, and the verify step enforces manifest ≤≥ changed-source-vs-v1.0.0-tag equality in both directions (currently 240 entries). Note a file can enter that changed set merely by being edited for the first time since the tag (audit2: `ggufFile.cpp`, `modelFactory.cpp`) — fold it into the Patch 164 manifest the same way. Docs-only changes (`*.md`) need no patch/manifest but must be in the workflow's `$handoffFiles` list if they should ship in the archive (`PROJECT-HANDOFF.md`, `overhaul.md`, `TESTING-STATUS.md` already are).

### 3. How to make and validate a change (the only safe loop)

1. Edit on the arena branch. Match each file's existing conventions (**tabs** in `TranscribeDlg.cpp/.h`; 4-space indent in `TranscriptEditor.cpp`; no BOM except `WhisperDesktop.rc` which is UTF-8-BOM; LF everywhere — see §6).
2. Local checks as applicable:
   - HTML/JS: extract first `<script>` → `node --check`; run both workflow bidi tests **verbatim** (copy them from `reliability-test.yml` "Validate embedded transcript editor JavaScript" step — do not just run `node --check`, CI failed on that once, Patch 162); run/extend the DOM-stubbed Node harness (`Tools/editor-harness.mjs`, 127 cases, runs in CI).
   - Patches: simulate locally — build a base dir from `HEAD` versions of the manifest paths (that *is* the previous post-patch tree), run the generator against your working tree, `git apply --ignore-whitespace` into the base copy, SHA-256-compare all paths. 7/7 must match.
   - YAML: `python3 -c "import yaml; yaml.safe_load(open('.github/workflows/reliability-test.yml'))"` (venv at `/tmp/venv-yaml`).
3. Commit (style: `feat(scope): … (Patch NNN)` / `fix(…): …` / `docs: record … [skip ci]`), push **only** to `arena/fd66756b-whisperdesktop`.
4. CI does **not** auto-trigger on this branch. Dispatch both: `gh workflow run reliability-test.yml --ref arena/fd66756b-whisperdesktop` and same for `build.yml`. Each takes ~16 min. Watch with `gh run view <id>`; if a step fails and logs are empty, use Checks API annotations: `gh api repos/soul7hu/WhisperDesktop/check-runs/<id>/annotations`.
5. When green, append dated sections to `TESTING-STATUS.md` + `PROJECT-HANDOFF.md` and a "Latest addendum" on top of `overhaul.md`; commit as `docs: … [skip ci]` and push. **The user explicitly wants docs updated as work proceeds — do not skip this.**

### 4. Architecture map (files that matter)

- `Examples/WhisperDesktop/TranscribeDlg.cpp/.h` — the main dialog (~3,700 lines): engine selection, queue (`SequentialJobQueue`), transcription callbacks, `onRefineOutput()` → `openPostEditor(path, audioHintPath)` (post-edit entry; hint mode = prompt-free after-transcription flow), completion hook in `onCallbackStatus` that auto-opens the editor. Dialog template `IDD_TRANSCRIBE_DIALOG` 470×560 in `WhisperDesktop.rc`; new control `IDC_AUTO_OPEN_EDITOR` (1125) persisted as registry `autoOpenEditor` (default **on**). The dialog is **resizable** (`WS_THICKFRAME`): `captureResizeLayout()` snapshots template rects before the fit pass, `onSize` repositions from the snapshot (path/result/VAD edits and the result summary stretch right, the queue list + its group box grow vertically, queue buttons and the bottom row anchor to the bottom edge, `IDCANCEL` also to the right), `onGetMinMaxInfo` floors the track size at 75% of design size. The queue listbox is owner-drawn with per-row **Cancel / Retry / Remove** buttons (`WM_QUEUE_ROW_ACTION`, `JobQueue::retry/remove`); the global Cancel Selected is unchanged.
- `Examples/WhisperDesktop/TranscriptEditor.h/.cpp` — WebView2 host. `showTranscriptEditor(owner, TranscriptEditorRequest, TranscriptEditorResult)` runs a modal dialog on a joined STA thread. **The host writes files**: `SAVE`/`SAVE_STRUCTURE` + mode line (`copy`/`replace`) → validate → atomic temp+`MoveFileEx` → `STATUS` message to page; dialog stays open after save. Copy mode never overwrites (`OutputPath.h` numbered suffixes, audit sidecar respected); replace mode overwrites the source. Posts `LOAD`, `FLAGS` (button enablement), `TERMINOLOGY`, `SILENCE_POINTS` after navigation. Glossary persists at `%LOCALAPPDATA%\WhisperDesktop\TranscriptEditorGlossary.txt`.
- `Examples/WhisperDesktop/TranscriptEditor.html` — the editor page (Toolbox): Quick fix (timing review + auto-split), Offline polish (glossary), AI polish (clipboard presets + direct Google Translate), Find repeats, selection scoping, per-cue ops, undo snapshots, and the **preview system** (every bulk op previews with per-segment exclusion checkboxes before applying). Exposes `window.TranscriptEditorCore` for tests. **Invariant: `normalizePersianText` must remain a single self-contained line** (see §6).
- `Examples/WhisperDesktop/TechnicalRefinement.h` — save validators: `sameSubtitleTiming` (exact structure equality — plain saves), `validRegeneratedTiming` (structure-op saves: parseable, end>begin, non-decreasing begins, sequential SRT numbers), `parseClock/parseTimeRange/cueTimeAt`, `stripRtlMarks/addRtlMarks`. **BOM + LF** — preserve.
- `Examples/WhisperDesktop/AudioVerify.h` — `SpeechMap` (hop=160 samples=10 ms @16 kHz, `db` vector "kept for choosing cut points", `reliable` = percentile range ≥15 dB) + `analyseEnergy` (adaptive threshold). Source of silence points for auto-split.
- `Examples/WhisperDesktop/Win11Chrome.h` — feature-detected Win11 chrome (DWM corners/Mica, uxtheme dark ordinal 135 — must be `MAKEINTRESOURCEA(135)`, never `W`). Native look only; no custom-drawn fake theme. Also hosts the shared display adaptation: `FitWindowToWorkArea` (per-monitor work-area shrink+center, called at the end of `ApplyWindows11Chrome`, which every dialog calls first in `OnInitDialog`), a `WM_DPICHANGED` subclass installed there (dynamic comctl32 loads), `EnableNonClientDpiScaling`, and the dynamic `GetWindowDpi`/`TryGetWindowFontHeight` helpers (see trap 11).
- Engines/queue: `Engine*`, `TranscriptionJob*`, `QueueDropPolicy.h`, `SequentialJobQueue` in TranscribeDlg; built-in whisper.cpp is the bundled GPU path; CUDA/Vulkan/external variants are fail-closed (pending user's RTX 3050 Ti acceptance).

### 5. Editor bridge protocol (page ↔ host, plain text messages)

- Host → page: `LOAD\n<fmt>\n<content>` · `FLAGS\n<copy 0/1>,<replace 0/1>` · `TERMINOLOGY\n<tsv lines>` · `SILENCE_POINTS\n<ms,ms,…>` · `GLOSSARY\n<text>` · `STATUS\n<text>`
- Page → host: `SAVE\n<copy|replace>\n<content>` (strict timing) · `SAVE_STRUCTURE\n<copy|replace>\n<content>` (regenerated timing) · `CANCEL` · `GLOSSARY_SAVE\n<text>` · `GLOSSARY_REQUEST`
- File convention: **BOM + LF** in/out (page preserves input BOM/EOL; RTL bidi marks wrap each line on serialize — do not remove, mixed Persian/English lines break in PotPlayer/MPC otherwise).

### 6. Hard-won traps (each cost a CI cycle — do not rediscover)

1. **`normalizePersianText` must stay ONE line**, self-contained except the `RTL` regex: CI regex-extracts `normalizePersianText(text){[^\n]*}` plus `stripMarks…linesOf` into a sandbox with only `RTL` defined. Multi-line bodies or references to page constants (`ZWNJ` etc.) pass `node --check` locally and fail CI. Literal ZWNJ in regexes breaks too — use `\u200c` escapes.
2. **Reproduce the whole CI JS step locally**, not just `node --check` (see §3.2).
3. **Step-11 extension list**: adding a source file with a new extension (`.manifest`, `.html`…) requires adding the extension (and any exclusion, like `WhisperDesktop-fixer.html`) in the workflow *in the same commit*, plus expected-files + count updates, or step 11 rejects it as unexpected even though replay matches.
4. **BOM/CRLF churn (F6)**: do not renormalize line endings/BOMs wholesale — verified replay hashes will churn. Preserve per-file conventions: `TechnicalRefinement.h` BOM+LF; `TranscriptEditor.html/.cpp`, `TranscribeDlg.*` no-BOM LF; `.rc` UTF-8 BOM.
5. **`MAKEINTRESOURCEA(135)`** for `GetProcAddress(uxtheme, …)` — the `W` variant is an MSVC compile error.
6. **ATL conversion classes**: `CStringA x = CW2A(...)` does not compile here. Use explicit `WideCharToMultiByte`-style helpers (`utf8FromWide`/`wideFromUtf8` in TranscribeDlg.cpp) — see Patch 163 fix `a9ae762`.
7. **Cumulative generator first-touch rule (learned 2026-12-31, Patch 165)**: each generator patch diffs the replayed tree against the *final* branch source, so a file jumps to its final content at the **first** patch listing it. A later patch whose files were all touched earlier generates an **empty** patch and the generator refuses it (CI step 9 fails at generation). Fix: fold such files into the earliest manifest that first-touches them (Patch 165's files folded into `patches/164-audit-fixes.patch`; there is no 165 replay block). Diagnostic trick when logs are unreachable: `Write-Host "##[error]MARKER"` stage lines surface via the check-runs annotations API.
8. **ATL member hiding**: inside `CDialogImpl` classes, `MessageBox(m_hWnd,…)` (4-arg) and `SetWindowPos(m_hWnd,…)` (7-arg) resolve to `CWindow` members and fail to compile — use the 3-arg member `MessageBox`/`MessageBoxW` or `::SetWindowPos` (Patch 165 compile fix `bb0f6c1`).
7. **Patch replay pitfalls**: lexical vs numeric patch ordering (workflow handles it — don't add patches out of order); three-dot diffs fail; hosted log endpoints can return zero bytes (use Checks API annotations); `git worktree add` needs prune + fetch base by SHA.
8. **Parallel same-file edits race** — edit one file at a time (or use a single assert-checked Python replacement script that writes only after all anchors matched; that's how Patches 162–163 were applied).
9. **WebView2 virtual-host interface**: `SetVirtualHostNameToFolderMapping` is declared on **`ICoreWebView2_3`** in the SDK (pinned 1.0.4402.50) — QI the `ICoreWebView2` to `_3` first. Calling it on `ICoreWebView2Environment`, `ICoreWebView2Environment3`, or base `ICoreWebView2` all fail C2039 (four CI cycles, 2026-12-31). Verified against vendored SDK headers and Microsoft's WebView2APISample (`m_webView3->…`).
10. **Verify scripted edits before committing**: after any agent/script edit, run `git diff` on the file plus a paren/brace balance scan — a phantom 3-line duplicate splice (`7f1ff0c`) ate a lambda's closing brace and cost a CI cycle. Also fetch check-run annotations with `?per_page=100`; the default first page can hide the real failure lines.
11. **Headers predate several Win10 APIs** — `GetDpiForWindow`, `GetTextMetricW`, `LB_GETTEXTW` and the `WM_DPICHANGED` macro are **not declared** at this project's header version (no `_WIN32_WINNT`/`WINVER` defines anywhere; only `WindowsTargetPlatformVersion 10.0`). Resolve dynamically at runtime (`WhisperDesktop::GetWindowDpi`/`TryGetWindowFontHeight` in `Win11Chrome.h`; spell `WM_DPICHANGED` as `0x02E0`) and use `LB_GETTEXT`. Calling them directly fails **both** workflows at compile (`3121919`).
12. **CI surface assertions encode UI policy** — `reliability-test.yml` regex-enumerates `engineSelector.AddString(...)` items in `TranscribeDlg.cpp`/`LoadModelDlg.cpp` and hard-checks count+order (post-Patch-164 block), plus Patch 129/131 CrispASR bans. Adding/removing a selector item requires updating those assertions **in the same commit** (CrispASR presence-gating: `2e7aeb9` failed Reliability step 9, `52999027450`; fixed by `e53d78f` encoding the gated policy). The headless CLI is held to the same policy since `606ed26`: `--engine crispasr` parses, the builder fails closed (`CrispAsrUnavailable`) without the exe, and CI asserts the probe + `HeadlessCrispAsrAdapter` dispatch — CrispASR stays unbundled in all packages. When logs are unreachable, the jobs-API step list plus a local regex simulation against the sources identifies the throwing assertion.
13. **Log/artifact downloads EOF from the sandbox** — `gh run view --log-failed` and `gh run download` both die with EOF against results-receiver/blob storage. Diagnose via `gh run view --json jobs` + `gh api repos/<r>/actions/jobs/<id>` (per-step conclusions), check-run annotations `?per_page=100`, and local reproduction (fetch base `080e7e1…` by SHA, build the post-87 tree, run `scripts/generate_patch_from_worktree.py`).
14. **`MapWindowPoints` takes `POINT*`** — cast `RECT*` explicitly (`reinterpret_cast<POINT*>(&rect)`, count 2 maps left/top + right/bottom). MSVC rejects `RECT*` implicitly (`247dd3b` → `a9f3b8a`).
15. **Local base drift** — the sandbox clone can sit on a stale local HEAD while the remote branch tip is newer (observed twice, once with a spurious commit + rejected push). Before every commit/push: `git log --oneline -3` and compare `git rev-parse HEAD origin/arena/fd66756b-whisperdesktop`. Recovery that worked: cancel any mistakenly dispatched CI, `git fetch origin <branch>`, `git reset --soft origin/<branch>`, `git reset` (index only), verify `git diff origin/<branch> --stat` shows exactly the intended files, re-commit.

### 7. CI evidence (recent, exact-SHA)

| Source SHA | Reliability | Build | Note |
|---|---|---|---|
| `90df934` | `53033655729` ✅ | `53033659327` ✅ | **Current validated tip (second-audit fixes H1–H6/M1–M9/L1–L6; manifest folds for ggufFile/modelFactory; WebView2 accelerator fix)** |
| `0de2b5f` | `53029507677` ✅ | `53029510803` ✅ | External-audit validation; capture disconnect message (superseded) |
| `606ed26` | `53025380187` ✅ | `53025383352` ✅ | CLI CrispASR enablement (superseded) |
| `6282cc9` | `53009215150` ✅ | `53009218945` ✅ | Comment-only (stale 'until Engine Manager' wording); code = `a9f3b8a` |
| `a9f3b8a` | `53005215852` ✅ | `53005219455` ✅ | DPI batch (superseded) |
| `e53d78f` | `53001846461` ✅ | — | Workflow-only (gated-CrispASR assertions); code = `2e7aeb9` |
| `2e7aeb9` | `52999027450` ❌ (step 9) | `52999005441` ✅ | CrispASR presence-gating; Reliability needed `e53d78f` |
| `5a2c010` | `52996069488` ✅ | `52996073119` ✅ | Queue buttons header fix (dynamic DPI/textmetric) |
| `3121919` | `52995030323` ❌ | `52995033783` ❌ | Queue buttons; undeclared `GetDpiForWindow`/`GetTextMetricW`/`LB_GETTEXTW` |
| `b9cc8c2` | `52992425750` ✅ | `52992428945` ✅ | Go-to-line |
| `68c3df8` | `52949498592` ✅ | `52949501689` ✅ | UI/UX Suggestions round (superseded) |
| `40a89ee` | `52942999080` ✅ | `52943002325` ✅ | Audit rounds 1+2 (superseded by UI/UX round) |
| `bb0f6c1` | `52940388047` ❌ (step 9) | `52940391278` ✅ | Audit round 2 code; replay needed the 164-fold fix |
| `7bebdf7` | `52878688319` ✅ | `52878691258` ✅ | Patch 164 (superseded) |
| `a9ae762` | `52870490567` ✅ | `52870493919` ✅ | Patch 163 (superseded by 164) |
| `3bccb04` | `52869817252` ❌ | `52869820188` ❌ | CW2A compile error (both) |
| `8dbcd6f` | `52860899845` ✅ | `52860903573` ✅ | Patch 162 |
| `ad5aa8d` | `52859137673` ❌ (JS step) | `52859141261` ✅ | single-line normalizer fix → `8dbcd6f` |
| `9c6fbd6` | `52847921067` ✅ | `52847926021` ✅ | Patch 161 (Win11) |

Workflows evidence only when dispatched on the arena branch (`workflow_dispatch`); trigger branches are `master`/`test/reliability-patches` only.

### 8. Standing user decisions & constraints (do not relitigate)

- **Test before merge:** user is validating Patch 163 personally; merge to `test/reliability-patches` only on their explicit stability approval.
- Native WTL forever; Rust/Tauri rejected. Win11 = native look only (no Tier 3, no fake custom-drawn theme).
- Editor scope: keep **all polish** (quick fix, glossary, AI both paths, find repeats, selection scoping, +Empty/Merge/Split, undo); **no import, no shift/sync, no video, no create-timing-from-media** (Whisper timings stand; auto-split shares the cue span, coverage unchanged). One deduplicated Persian-normalizer button does all RTL/script jobs.
- Safety model: every bulk edit **previews with per-segment exclusion checkboxes**; cue mini-buttons hover/focus-only; timing text off cue cards but kept in previews.
- **Naming unification (Refine/Glossary/Normalize…) deferred** — user wants to think about names later; do not finalize renames.
- Update handoff docs as you go. Answer questions plainly and short; user is in Frankfurt (CET), casual English.

### 9. Pending / next steps

1. **User testing Patch 163 → 164 → 165 → UI/UX round → 2026-12-31 batch now** (preview panel, terminology section, both save paths, auto-open flow, silence-aware splits, light theme; go-to-line; per-row queue buttons; CrispASR absent/present; DPI fit + Transcribe resize at 150%). Await their stability verdict → then (and only then) merge arena → `test/reliability-patches`.
2. Deferred naming unification (user-led).
3. Standing local acceptance: Win11 visual check; RTX 3050 Ti CUDA both variants (fail-closed); Persian GGUF recording; interactive Windows acceptance; WebView2 clipboard/Google-Translate reachability eyeball.
4. Roadmap stages 0–4 are CI-verified; remaining work is acceptance + polish, not architecture.

---


## Post-UI/UX batch — 2026-12-31 (go-to-line, queue buttons, CrispASR presence-gating, DPI)

All four items below are CI-green on validated tip **`a9f3b8a`** (Reliability `53005215852` + Build `53005219455`). No new replay block (files first-touched by Patches 163/164-era commits; `expected-files.txt` still **238**). **No-merge hold extended to this batch.**

- **Go-to-line (`b9cc8c2`; Reliability `52992425750` + Build `52992428945` ✅):** in the transcript editor, clicking anywhere on a preview row (checkbox still only toggles) or a Quick-fix/findings row jumps to the cue and flashes it (reduced-motion safe); Enter/Space on a focused row/label does the same; changes without an `index` resolve by `from` text. Harness `Tools/editor-harness.mjs` **127/127** (+8 cases; stub gained `pause()`/`play()` no-ops — missing `pause` was the LOAD-after-AUDIO crash root cause).
- **Per-row queue buttons (`3121919` + header fix `5a2c010`):** the queue listbox is owner-drawn; right-edge buttons per state (Pending→Cancel; Failed/Stopped/Cancelled→Retry+Remove; Completed→Remove; Running→none). The existing drag-drop subclass hit-tests via `LB_ITEMFROMPOINT` and forwards `WM_QUEUE_ROW_ACTION = WM_APP+5`; the handler re-verifies geometry against the cached snapshot (`queueItemsCache_`). `JobQueue` gained `retry(id)`/`remove(id)`; global Cancel Selected unchanged. First attempt failed compile on undeclared `GetDpiForWindow`/`GetTextMetricW`/`LB_GETTEXTW` (trap 11) — fixed with the dynamic helpers in `Win11Chrome.h`.
- **CrispASR presence-gating (`2e7aeb9` + workflow fix `e53d78f`):** bundled defaults stay Whisper-only. Neither engine combo listed CrispASR and the direct path hard-set `useCrispAsr=false`, so the feature was unreachable. Now a **"CrispASR (external executable)"** item (index 6) appears in both the Transcribe and Load-model combos **only when `CrispAsrEngineLocator` finds `crispasr.exe` next to the app** (`<appdir>\CrispASR\` preferred, `<appdir>\crispasr\` alternate); a saved CrispASR choice falls back to a Whisper choice when absent. The three "disabled until Engine Manager" gates became presence re-checks (queue-add/drop fail with a clear not-installed error; queued jobs fail closed in `startNextQueuedJob` if the exe vanished). Direct transcribe sets `useCrispAsr` from the selection — queued jobs dispatch through `onTranscribe()`, so they are covered. Load-model: selecting CrispASR skips Whisper model validation/load, persists via `planEngineChoiceTransition`, shows the CrispASR options button, disables Whisper-only controls (`crispAsrOnly` activates its dormant paths). `modelScreenEngineChoiceFromIndex` gained case 6 (PortableTests pins for 0–5/99 unchanged; ASan job green). CI surface assertions moved from blanket ban to gated policy (`e53d78f`, trap 12). Headless CLI still rejects `crispasr` (asserted; `HeadlessJobConfiguration` untouched).
- **DPI awareness (`247dd3b` + cast fix `a9f3b8a`):** manifest was already PerMonitorV2 but there was no runtime handling, so at 150% tall dialogs extended below the taskbar/display edge. `FitWindowToWorkArea` (monitor work area via `MonitorFromWindow`/`GetMonitorInfoW`, SPI fallback) shrinks+centers every dialog at init from inside `ApplyWindows11Chrome`; a marker-guarded `WM_DPICHANGED` subclass (0x02E0 literal, dynamic comctl32/user32 loads) applies the OS suggested rect + refit on monitor/DPI changes; `EnableNonClientDpiScaling` for crisp title bars. Plain screen-centered `CenterWindow()` calls were dropped in Transcribe/LoadModel/Capture/AudioReview (work-area centering subsumes them) and the editor's primary-monitor SPI clamp was replaced by the shared helper; parent-centered dialogs keep `CenterWindow(parent)`. `IDD_TRANSCRIBE_DIALOG` is now resizable with the anchored layout described in §4. Fixed-size dialogs other than Transcribe/Editor were intentionally not made resizable (no anchor system) — fit+center+DPICHANGED rect only.
- **Windows acceptance still pending for this batch:** go-to-line feel; queue row buttons (hit-testing, Retry/Remove semantics); CrispASR absent (no item anywhere, saved-choice fallback) and present (transcribe a file end-to-end, queued CrispASR job, Load-model CrispASR path); DPI at 150% on 2560×1440 (dialogs fully visible, Transcribe resize behaves, moving windows between monitors of different scaling).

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
- Follow-up closure commit `964dee3` replaced the stale live roadmap state, completed the Model Manager architecture note, and made the first handoff explicitly mandatory. All four handoffs were checked and the documentation commit was pushed normally; the final documentation follow-up records this evidence. No source, artifact or local GPU acceptance state changed.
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


## Model Manager handoff — 2026-12-30

**Authoritative branch/HEAD:** \`test/reliability-patches\` / \`983532d9a9038d14375aa85c586f26a91f149e7c\`.

### Completed on GitHub

- Integrated Model Manager UI actions for version-aware inventory, import, verify/use, update, cancel and remove.
- Managed catalogue revisions are keyed by model ID, format and full SHA-256. Legacy 12-character filenames remain discoverable and are rehashed to recover the complete digest before use.
- Update stages into a unique create-new temporary file, checks regular-file identity, extension, model magic/format, size and full hash, flushes, then publishes without overwrite. Failure/cancellation cleans staging and leaves the previous revision untouched; older versions remain selectable for rollback.
- Import still copies, never moves, the original file; duplicate recognition, temp cleanup and create-new publication are retained.
- LoadModelDlg now uses \`openVerifiedModelForLoad\` and holds validated directory/file handles through \`Whisper::loadModel\`. Active-model removal, digest mismatch, reparse points and replacement races are protected.
- Engine selection, model path persistence, manual Browse and the three-engine product policy remain unchanged.

### Code and tests

Key commits: \`fe68d518ad8d1c942d86a1a3ad0b0b7e9cc1e496\`, \`0db3f7afc20f6bbd72640370471b30e19a7d966c\`, \`28b352c29865b35809c137d99e3359df2518c7f9\`, \`436690b4e7347d0c5577facf187c237032cc28e9\`, \`983532d9a9038d14375aa85c586f26a91f149e7c\`. Main changed files: \`WindowsModelStore.h\`, \`WindowsModelImporter.h\`, \`ModelCatalogue.h\`, \`ModelManagerDlg.cpp/.h\`, \`LoadModelDlg.cpp/.h\`, \`WhisperDesktop.rc\`, \`Resource.h\`, \`AtlModuleTests.cpp\`, \`ManagementLayerTests.cpp\`.

ATL coverage now checks multiple changed full-SHA revisions, legacy filename discovery and full-digest recovery, update success, hash-failure rollback, cancellation and temp cleanup, duplicate import, active-model protection, wrong-digest removal rejection, reparse rejection, and the actual shared load-protection helper's replacement lock.

### CI evidence

- Build Examples #695: run \`52651716729\`, source \`436690b4e7347d0c5577facf187c237032cc28e9\`, job \`162938328793\` completed successfully; both Vulkan engine builds and release ZIP verification passed. Artifacts: release \`18199657701\`, x64 \`18200042019\`, main \`18200506187\`.
- Reliability #1049: run \`52651716696\`; ASan/UBSan job \`162938328778\` passed. Windows job \`162938329599\` passed ATL and app build, with optional engine stages running at last inspection.
- Build Examples #696: run \`52652305782\`, exact source HEAD \`983532d9a9038d14375aa85c586f26a91f149e7c\`, job \`162940278952\`: main build, portable, CUDA manifest, patch generator and ATL passed; classic Vulkan passed; transcribe.cpp Vulkan stage running.
- Reliability #1050: run \`52652305772\`, exact source HEAD above; ASan/UBSan job \`162940279248\` passed. Windows job \`162940279678\` passed ATL, shaders and main app; optional Vulkan stages running.
- Earlier failures and causes: Win32 rename buffer sizing/root-directory/NUL termination were corrected; the one cancellation assertion failure was caused by a double-escaped GGML test fixture, corrected in commit \`3025e7bbc3902bb61cfbf9b0c9e8ddeca18a2094\`. Subsequent ATL runs passed.

### Do not lose this distinction

External CUDA run #12 and its artifacts remain hosted and untouched: run \`52620524727\`; transcribe artifact \`18190250392\` SHA-256 \`92ca3165257d62d2ff352c3ec57973b2e4d41cd4580fe55a292409a64f746f16\`; classic artifact \`18189033563\` SHA-256 \`9c75ce6c2fcac51bb43606f107c91fba5324b8aa8fe1c9be1790baa78f9bd51f\`. No assets were downloaded. Physical RTX 3050 Ti CUDA inference remains pending for when the user can test; do not block GitHub work on it.

**Next:** inspect final completion of Build Examples #696 and Reliability #1050, record exact final outcomes/artifact metadata, and then leave local GPU acceptance as the only user-dependent gate.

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

# WhisperDesktop — project handoff

## Live project state — 2026-12-29 (GitHub validation in progress at 329a4b4d)

**Repository:** \`soul7hu/WhisperDesktop\`  
**Branch:** \`test/reliability-patches\`  
**Code/source commit under validation:** \`329a4b4d0463db18436296ad845609eb0420c76f\`  
**Current handoff base:** \`a87a1c02d547248e718b8c882ebd81ebf5baaa2c\` (documentation-only, \`[skip ci]\`). The completion update is documentation-only and does not schedule another build.

### Current build status

Builds are running on GitHub commit `329a4b4d0463db18436296ad845609eb0420c76f`. See the exact run/job evidence and current no-new-download VAD input policy below.

### Local-only Model Manager — implementation and tests

The remote model-download capability is removed; it is not an outstanding implementation task.

- \`132eb54f\` removes \`WindowsModelDownloader.h\`, \`ModelDownloadPolicy.h\`, the Model Manager download button/worker and related project/resource wiring.
- \`6c063b8d\` removes the final stale \`AppState.cpp\` include, extends the local-only static guards and adds \`AppState.cpp\` to Patch 158's replay-owned paths.
- \`9500221a\` fixes cumulative replay ownership: Patch 155 defers its five paths superseded by Patch 158 until Patch 158 is applied. The two Patch 155 intermediate checks use the filtered manifest; the full final branch/source parity check remains active and passed on Reliability #1014.
- The manager retains seven local catalogue records, installed inventory, local GGML/GGUF import, pre-use format/SHA-256 verification and managed-copy removal. Imported files are content-addressed copies under the managed Models folder; cancellation cleans the temporary copy and leaves the original source intact. Removal is restricted to managed regular files and blocked for the active/selected model. Manual model paths are not removed.
- ATL \`testModelManagerFileSafety\` is invoked by the test executable and covers file/hash/format checks, directory/junction/symlink rejection, duplicate import, source preservation and cancellation cleanup. Build Examples #665 passed the full ATL module test step.

### Exact-SHA CI results — source 9500221a

**Build Examples #665** — run \`52595778374\`, exact SHA \`9500221a01a2c90a488e395025c615021e253d2a\`, completed successfully.
- App/examples and ComputeShaders built; classic whisper.cpp Vulkan and transcribe.cpp GGUF Vulkan CLIs built and their smoke steps passed.
- Portable C++ regressions, CUDA runtime/manifest PowerShell tests, patch-generator regression tests and ATL module tests passed.
- The package validator passed: required app/runtime/VAD/manifest/notices present; exactly the three approved executables; executable and engine hashes verified; no CUDA binaries/plugins/runtime files, Whisper .bin/.gguf model weights or extra ONNX models.
- GitHub Release attachment was skipped because this was a push-triggered run. No formal GitHub Release was published.

Artifacts (expire 2027-01-28):
- \`WhisperDesktop-release-x64\`: ID \`18175504246\`, 39,859,460 bytes, SHA-256 \`82773af7def660f1399a44cd256306933eec1c9db021a7a344c41523b5328cf2\`. [Artifact](https://github.com/soul7hu/WhisperDesktop/actions/runs/52595778374/artifacts/18175504246)
- \`WhisperDesktop-x64\`: ID \`18176887029\`, 39,712,779 bytes, SHA-256 \`d8931309c3a4a15054ee545f3753885c0c0c5a8da80264acecd444ce5dcfbc03\`.
- \`main-x64\`: ID \`18175034968\`, 502,156 bytes, SHA-256 \`f638d98dd1c96f99ba8c094e0b319d1a845d61d53096e0638aa0c75e4ed4f8a1\`.

**Reliability #1014** — run \`52595778592\`, exact SHA \`9500221a01a2c90a488e395025c615021e253d2a\`, completed successfully. Both jobs passed with zero failed steps:
- Linux AddressSanitizer/UBSan job \`162748604588\`: 15 successful steps, including serializer benchmark, management-layer, engine-manifest, Stage 3 and portable sanitizer suites.
- Windows job \`162748604925\`: 33 successful steps. Exact SHA checkout, Patch 88 safety guard, clean-source reconstruction, cumulative patch replay and final source parity, serializer/DTW/ATL regressions, shader and editor checks, app and managed wrappers, classic whisper.cpp Vulkan CLI, isolated transcribe.cpp GGUF Vulkan CLI and CLI smoke test all passed.

Artifacts (expire 2027-01-28):
- \`WhisperDesktop-test-x64\`: ID \`18177632854\`, 39,712,760 bytes, SHA-256 \`06c323741001d210c2c05c59c49742efd50456dac5a0abc1e1e54de1c46a61a2\`.
- \`WhisperDesktop-test-source\`: ID \`18177592869\`, 15,129,046 bytes, SHA-256 \`56f5e14e15d9002c4402d9dbb44d97e6bcd90b929bdcd3a02515c45bc1f29dd5\`.
- \`patch88-preparation-evidence-1014\`: ID \`18176218914\`, 1,458,041 bytes, SHA-256 \`165ce1ee678ab70cbb6e911cc1caf796e448851428b4b7c09edce7b3037d055f\`.

Upstream update watch #246 (\`52595778404\`) succeeded; it is maintenance-only. A non-fatal compiler warning \`C4013: 'logError' undefined; assuming extern returning int\` was emitted from \`Whisper/source/ggml.c\`; the app, tests and both workflows still passed. Keep this warning visible for future review rather than silently treating it as resolved.

### Current GitHub validation — source 329a4b4d

**Build Examples #666** — run `52610049350`, exact SHA `329a4b4d0463db18436296ad845609eb0420c76f` — **in progress**. Exact checkout, workflow YAML validation, local-only Model Manager static guard, .NET/MSBuild setup, WebView2 and ONNX Runtime setup, VAD artifact reuse/hash verification, ComputeShaders, shader compression, main app build, portable C++ regressions, CUDA PE/manifest PowerShell tests, patch-generator tests and ATL tests have passed. Classic whisper.cpp Vulkan CLI is building; transcribe.cpp GGUF Vulkan, ZIP validation and uploads remain queued.

**Reliability #1015** — run `52610049397`, exact SHA `329a4b4d0463db18436296ad845609eb0420c76f` — **in progress**. Exact checkout, Patch 88 safety guard, portable logic tests, clean-source patch generation/replay and final source parity, serializer benchmark, both DTW suites, ATL/CComObject lifetime tests, VAD artifact reuse/hash verification, DirectCompute shader generation, source ZIP, transcript editor JavaScript, app build, managed wrappers and source staging have passed. Classic whisper.cpp Vulkan is building; transcribe.cpp GGUF Vulkan, binary uploads and completion remain queued. Linux ASan/UBSan job `162797643144` completed successfully across serializer, management-layer, engine-manifest, Stage 3 and portable sanitizer tests.

### No-new-download Silero VAD build input

The user supplied PowerShell evidence for two already-existing local copies:
- `C:\Users\HU\Documents\ChatGpt\WhisperDesktop-cuda-work\Examples\WhisperDesktop\silero_vad.onnx`
- `C:\Users\HU\Documents\ChatGpt\WhisperDesktop-release-x64\WhisperDesktop\silero_vad.onnx`

Each is 2,327,524 bytes and has the pinned SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`.

To avoid depending on the disconnected workstation and avoid another upstream model fetch, both GitHub workflows now reuse the existing successful GitHub Actions artifact from Build Examples #665:
- Source run: `52595778374`, artifact ID `18175504246`, name `WhisperDesktop-release-x64`, retained through 2027-01-28.
- The artifact's `WhisperDesktop.zip` is independently pinned by its artifact `SHA256SUMS.txt`: SHA-256 `ed93268721af893d586896880779bb23d3adbb85b106e4977192ce29c4ac2dc3`.
- The inner `silero_vad.onnx` was extracted and independently verified as 2,327,524 bytes, SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`.
- Commit `329a4b4d` changes both workflows to use `actions/download-artifact@v4` with `actions: read`, verify the retained package checksum, extract only the VAD file, and verify its exact size and pinned SHA before packaging. The direct raw-GitHub and codeload VAD download/retry code has been removed.
- Both #666 and #1015 have passed the artifact-reuse and VAD verification steps. No VAD model was downloaded to the user's PC or fetched anew from its upstream model repository by these runs. Hosted jobs do still retrieve the retained artifact from GitHub.

The original #665/#1014 hosted build did fetch VAD from upstream before this reuse mechanism was added; this historical policy deviation remains recorded. The workstation tunnel was unavailable during this continuation, and no workstation files were changed. The user will advise when workstation access is available.

### 92C, 92D and remaining acceptance

- **Core 92C headless acceptance is complete** on the user's Windows machine using current-source Build Examples #608: real Built-in and classic Vulkan transcription, bundled Silero VAD, JSONL/result handling, output no-overwrite/replace/hard-link protections, cleanup, real CTRL+BREAK cancellation/exit 130 for both paths, and discrete NVIDIA GPU execution. Persian GGUF real-audio testing remains input-dependent and open.
- **92D remains open.** Existing portable/ATL tests cover progress and cancellation, process/restore failures, stop-versus-commit arbitration, empty/no-output handling, transcript publication, audit warnings/failures, review/audit persistence and transaction cleanup. The complete cross-engine integrated matrix for progress, cancellation, nonzero process exits, malformed/empty output, review/audit publication and cancellation ordering still needs reconciliation; unit/adapter tests do not close it.
- Manual Windows acceptance remains: Model Manager inventory/import/use/remove and active-model protection; installer/portable startup and version \`1.0.0.0\`; Explorer multi-file drag/drop and queue order; duplicate/unsupported file handling; long-recording chunk/resume/restart; Persian real-audio/repeat/missing-segment verification.
- CUDA remains separate and fail-closed until exact-compatible Windows x64 CUDA executables, runtime/plugin dependency closure and real .bin and GGUF inference are proven on the RTX 3050 Ti. A Vulkan build or the user's llama.cpp GPU enumeration is not Whisper CUDA inference evidence.

### Product and machine constraints

Keep C++/WTL, English UI, Persian RTL correction and product version 1.0.0/1.0.0.0. Bundle exactly three first-class engine families: Built-in Whisper, classic whisper.cpp Vulkan (GGML .bin), and transcribe.cpp Vulkan (GGUF). Do not bundle Whisper model weights; the required \`silero_vad.onnx\` is the only model-file exception, subject to the no-download rule above. CUDA variants are separate external execution backends, not extra bundled engine families. CrispASR and the future modular Engine Manager remain deferred. No C# or Rust migration.

Preserve the user's metered-connection rule: do not download Whisper weights, VAD assets, CUDA Toolkit/runtime components, toolchains or other packages to the local PC without explicit approval. Do not fetch a VAD asset on hosted CI until the policy prerequisite above is resolved. Preserve existing local assets; do not delete or overwrite them. Never silently fall back from a requested GPU path to CPU or another engine.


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

### Cumulative source commits since the previous handoff baseline

The following are ordinary fast-forward commits after `515b0a06eb21243a72d6f60d54b138100949e92d`, in ancestry order:

`ac9fc4b5a1b15694cad4f182a9fef5fee7b7f5d9` — same-handle Model Manager verification and initial GGUF-CUDA dispatch tests.  
`919c95fd3e87d44f90715b078e13c13895a5c0c7` — restore Reliability replay and pinned Silero packaging policy.  
`3d3d4018987d6618ca2877e945d08ed2179e1504` — isolate the GGUF-CUDA observer in the ATL test.  
`94eaaf5b5ae2759eadd52296c29ade6aebf5e901`, `458f977d0c7752fa45646f81ff88fce5670ae6af`, `b0064824eb16046fa6e7c3ff9b9290a27c93e418`, `8804c8f9425f7a4314da761b96ee4767f5d5a8dd` — Patch 155 replay wiring, repair/validation of its workflow block, YAML-tail cleanup and hosted YAML validation.  
`5abc0c921e91d2a022d27f1f793893d3386bfb26` — reject directory reparse points for the managed Models folder.  
`9fd81582c1eb18cae8c2cd6196892219d4a19838` — tolerate stale manifest paths absent from both source trees and guard Windows-only resolver tests from Linux builds.  
`67e6038e65a17cf4438fc7f96c80586df7c3fd7c`, `a0d1a322011d17ec11780955bf70bb17871292c3`, `0eb2a4fb714e46e32428fa41f72c3d38c5fbeef5`, `f8542cdba83337a406096d2150a17386fb36e592` — historical replay-existence checks, loop-boundary corrections, injected fake CUDA runners and Patch 152 syntax correction. The failed intermediate workflow states remain in Actions history; do not rewrite or suppress them.  
`ca29bc7ce40892001536587e12495b481018a664` — remove the added English-medium model download record and restore the seven-entry local catalogue.  
`ffb6e8aa0ecd1eafa11f1c31dcd94259cade8b8c` — Patch 156 clean-replay parity check; already-covered source files no longer cause an empty generated patch to fail.

No reset, rebase or force-push was used. The four-document refresh is a documentation-only child of the source HEAD above and is committed with `[skip ci]`; CI remains tied to its exact event SHA.

### Immediate continuation

1. Monitor Reliability #1009 first. Confirm Patch 156 is accepted as already-covered only after exact file existence and SHA-256 equality, then verify the source replay continues through all later patch checks and reaches the Windows build/tests.
2. Monitor Build Examples #660 through ATL tests, both Vulkan engine builds, exact app ZIP inspection and uploads. The pinned Silero VAD hash step passed only after the actual run reaches it; verify the ZIP entry and SHA.
3. Reconcile results from #658/#659/#1008 as historical/intermediate runs, never as validation of a later SHA.
4. After the latest runs settle, fix concrete failures and rerun. Keep the latest code SHA and exact run/job IDs at the top of this file and `TESTING-STATUS.md`.
5. Continue the original 92C/92D, Model Manager local-only lifecycle, installer/portable/Explorer, Persian audio, long-recording and RTX 3050 Ti inference gates. Do not claim full overhaul completion from CI success alone.




## CUDA artifact and integration status at that checkpoint

- The branch tip before this handoff update was `935ba13c04b6ea42187f1414d88abe0baee69d5e`, published on `test/reliability-patches` by ordinary fast-forward from source base `7be9ee2c6f50253c4b47a0c3a5ce89f3bf48f21b`. Cumulative commits after that base, in order: `cd50e3b07a6df678938ccb14c9a9fd25438cf0a3`, `f2ec08881ab2204b392cdc9f77264465cdfcd3b8`, `2fcf9fac682496397dec31411364d5b4a87db67c`, `e4f003d875e3ee3c7a028447ed3968119efa0994`, `3442669512ae107eccf91fbc2cd9581d3c6bec01`, `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89`, `0653328e7219f2b636e3bd092894eceebf21507e`, `25268d7fe19df412baca20c7708ba2b0a2bcadbc`, `d97c94ad9b312e8dc6c43197e7aa0e735483f022`, `48a75a2c13c6557c954b73693933d764790d9a4d`, `c15fbd23a0dfc130263273396db59909107ed50f`, `38b576f6978ea905030c99088c6e2d823e0c9d26`, `fb62a45d2769289415857b40457bcd83ee3c5243`, `f9141a78cc689c0da01289c86749115ea643d65a`, and `935ba13c04b6ea42187f1414d88abe0baee69d5e`. All are ordinary fast-forward commits; no reset, rebase or force-push was used.
- CUDA run #10 `52562499431`, event SHA `c15fbd23a0dfc130263273396db59909107ed50f`, completed SUCCESS. Transcribe job `162642873434` and classic job `162642873866` both passed all steps: pinned source/toolchain checks, compilation/linking, manifest generation, x64/import/package validation, GPU-less CLI help and artifact upload.
- Classic artifact `WhisperDesktop-classic-whisper-cuda-x64`: ID `18164817821`, 87,338,792 bytes, ZIP SHA-256 `c9ca0ae25bd0182cfd89d6206e6bc93be6f1421010a749d99348265fac2428e7`. All nine checksum entries pass; all six PE files are x64. Executable SHA-256 `a490ba6482ce9c506f8abd60d97753190caf332472e0c11894a05d1fefe8a001`; CUDA plugin SHA-256 `29f1895c0d9eff8c17a3d3d95788cc3b87a8e6e76c9d5fe562ff9552adaf02e7`. Source/GGML pins are whisper.cpp `96ec4d9823e9d0211944172da35f9f29134af990` / `95cd75075ba54801c6e80258f78719fa594fd18c`; configuration is dynamic CUDA-only, Vulkan OFF, SM 8.6, runtime minimum 12.4.
- Transcribe artifact `WhisperDesktop-transcribe-cuda-x64`: ID `18165035290`, 247,614,928 bytes, ZIP SHA-256 `92b2129f2eb8213733ffcc539aee0bfcdbc47a257acb9124ed663125b422d21b`. All fourteen checksum entries pass; all six PE files are x64. Executable SHA-256 `c02afbb50c140cf772ab5033ac2baa3a2ada860b3afbb88a486b8c16e973790f`; CUDA plugin SHA-256 `e2ec487def48f15f1993c8a562efdf588455f7f66a118538859949b5e0ef866b`. Source/GGML pins are transcribe.cpp `fcdf11ce393741db1bf7a84c9d3b6d74c6684866` / `ecd3d8ca0a60305f2be05597782071fdac5850eb`; it reuses the unchanged official v0.6.0 native bundle, 260,549,781 bytes, SHA-256 `6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246`. Bundle build toolkit 12.9.0/upstream runtime minimum 12.1 are separate from the selected application runtime floor 12.4.
- Both packages are separate external engine folders and contain no models, Silero VAD, CUDA runtime DLLs, development toolchains or unrelated engines. Silero VAD remains an app-level asset and its packaging requirement is unchanged. Their CUDA import closure is `cudart64_12.dll`, `cublas64_12.dll`, `cublasLt64_12.dll`, plus Windows driver `nvcuda.dll`. The transcribe archive deliberately stages CPU+CUDA only and omits `ggml-vulkan.dll`; upstream `contract.backends` is source capability metadata, distinct from `staged_backends`.
- Hosted versions: Windows 2022 image `20261213.394.1`, MSVC `19.38.33145.0`/toolset `14.38`, CMake `3.31.6`, Ninja `1.13.2`, CUDA Toolkit `12.4.1`, classic NVCC `12.4.131`. The user's PC already has the required CUDA 12.4 runtime DLLs and VC++ x64 runtime `14.52.37029.00`. Both hosted `--help` smoke tests passed, but neither runner has a physical NVIDIA GPU. The local transcribe native test initialized CUDA and enumerated RTX 3050 Ti SM 8.6; this is device initialization, not inference.
- The application resolves each CUDA executable from its separately selected external engine folder and loads runtime DLLs from the independent CUDA runtime folder. Classic remains GGML `.bin`; transcribe remains GGUF. Explicit CUDA is fail-closed. Build Examples #645 (run `52562499474`) passed app compilation, portable/ATL tests, both Vulkan engine builds, release ZIP verification and upload. The #645 validation ZIP still omits the private Silero VAD asset under the existing CI policy and is not a release-ready app package. The app remains C++/WTL, version `1.0.0.0`, with the existing bundled engine families and model architecture unchanged.

### Previous continuation snapshot — superseded by current artifact status

Current local and remote HEAD is `c15fbd23a0dfc130263273396db59909107ed50f`, pushed as a normal fast-forward commit on `48a75a2c13c6557c954b73693933d764790d9a4`. The latest fix corrects PowerShell single-item array unrolling in `WriteCudaBackendManifest.ps1`: the previous code indexed the first character of the path, `C`, rather than the DLL path. It now stores candidates in a typed `string[]`, and the runtime test checks that contract. Local reproduction and all three CUDA DLL PE checks pass.

Recent cumulative ancestry after `a4ff3b07`: `0653328e7219f2b636e3bd092894eceebf21507e` (PE export parser), `d97c94ad9b312e8dc6c43197e7aa0e735483f022` (handoff checkpoint), `25268d7fe19df412baca20c7708ba2b0a2bcadbc` (PE section-boundary hardening), and `48a75a2c13c6557c954b73693933d764790d9a4d` (explicit Vulkan-off assertion). All are ordinary fast-forward commits.
- Current tip `c15fbd23a0dfc130263273396db59909107ed50f` is the next ordinary fast-forward commit after `48a75a2c13c6557c954b73693933d764790d9a4d`.

CUDA run #6 `52554867950`: transcribe job `162609699725` failed in the old parser. Classic job `162609700777` compiled and linked `whisper-cli.exe` in all 191 Ninja steps, then failed in manifest generation due the single-item string-array bug. Run #9 `52560854240`: both jobs compiled and linked their CLIs, then failed at the same manifest check. Run #10 `52562499431`: transcribe job `162642873434` succeeded and uploaded `WhisperDesktop-transcribe-cuda-x64`, artifact ID `18165035290`, size 247,614,928 bytes, SHA-256 `92b2129f2eb8213733ffcc539aee0bfcdbc47a257acb9124ed663125b422d21b`; classic job `162642873866` is still building. The transcribe ZIP has 14 verified SHA256SUMS entries, six x64 PE files, the exact source/GGML/native bundle pins, CPU+CUDA staged backends, and the expected three-DLL CUDA runtime closure. It excludes Vulkan, CUDA runtime DLLs, models and VAD. Hosted toolchain: CUDA 12.4.1, MSVC 19.38.33145.0/toolset 14.38, CMake 3.31.6, Ninja 1.13.2, Windows 2022 image `20261213.394.1`. The local PC already has VC++ redist x64 `14.52.37029.00` and all three required CUDA 12.4 runtime DLLs. Next steps: inspect the classic build/artifact, then complete package integration checks. Physical inference on the RTX 3050 Ti remains pending.

### Historical branch snapshot (superseded by the latest continuation above)

### Previous checkpoint — 2026-12-29 16:54 CET (superseded by the latest continuation above)

Branch HEAD is `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89` locally and remotely. The working tree includes the four handoff documents and a PE export-table parser fix. CUDA run #6 `52554867950`: transcribe job `162609699725` failed at `build-transcribe-cuda-cli.ps1:68` after all setup, pinned source/native-bundle and runtime checks passed. The `dumpbin` parser found 100 names but missed `transcribe_version` and `transcribe_version_commit`; direct inspection of the exact native DLL shows 171 named exports including those functions. The new working-tree parser reads the PE32+ export directory, checks RVA bounds and ordinals, and requires exactly 171 exports plus all three required API names. Local regression against the exact preserved DLL passed. Classic job `162609700777` passed setup, runtime regressions and CUDA-only CMake configuration; its CLI build was still active at the latest check. No CUDA CLI artifact is confirmed.

Build Examples #641 `52554867944` completed successfully on the same HEAD, including the app, portable/ATL tests, runtime/manifest tests, classic Vulkan and transcribe GGUF Vulkan builds, packaging and uploads. Job `162606514710`. Artifact IDs and SHA-256 values are in the current checkpoint at the top of `overhaul.md`. The next actions are to capture the classic job's final result, commit/push the PE parser correction with the reconciled handoffs, rerun CUDA CI, then inspect both CUDA artifacts. Real inference on the RTX 3050 Ti remains the final device acceptance test.

Repository: `soul7hu/WhisperDesktop`; branch: `test/reliability-patches`. Current local and remote HEAD: `0653328e7219f2b636e3bd092894eceebf21507e`, cumulative from source base `7be9ee2c6f50253c4b47a0c3a5ce89f3bf48f21b` through seven ordinary fast-forward commits: `cd50e3b07a6df678938ccb14c9a9fd25438cf0a3`, `f2ec08881ab2204b392cdc9f77264465cdfcd3b8`, `2fcf9fac682496397dec31411364d5b4a87db67c`, `e4f003d875e3ee3c7a028447ed3968119efa0994`, `3442669512ae107eccf91fbc2cd9581d3c6bec01`, `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89`, `0653328e7219f2b636e3bd092894eceebf21507e`. Tracked working tree is clean at 0653328e7219f2b636e3bd092894eceebf21507e; untracked .scratch assets remain preserved and unchanged. No reset, rebase or force-push was used.

**Goal:** build the exact classic whisper.cpp v1.9.6 CUDA CLI and transcribe.cpp v0.6.0 CLI on hosted Windows runners. Do not install Visual Studio/MSVC/CUDA Toolkit on the user's PC. Remote Actions may download pinned sources/toolkit/bundle to the ephemeral runners; no such downloads are to the metered PC. Existing CUDA 12.4 files, the official transcribe native bundle and all scratch assets remain untouched.

**Pinned inputs:** classic `ggml-org/whisper.cpp` commit `96ec4d9823e9d0211944172da35f9f29134af990`, GGML tree `95cd75075ba54801c6e80258f78719fa594fd18c`; transcribe `handy-computer/transcribe.cpp` commit `fcdf11ce393741db1bf7a84c9d3b6d74c6684866`, GGML tree `ecd3d8ca0a60305f2be05597782071fdac5850eb`; official transcribe v0.6.0 CUDA bundle SHA-256 `6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246` (260,549,781 bytes).

Official-prebuilt check: the exact whisper.cpp `v1.9.6` GitHub release has no binary assets, so no provenance-verified exact-version CUDA CLI is available. Build `whisper-cli.exe` from the pinned source; do not substitute another release's executable.

**Implementation now in the candidate:** `.github/workflows/cuda-engine-build.yml` defines separate Windows 2022 classic/transcribe jobs. Each runner adds the CUDA-12.4-supported MSVC 14.38 side-by-side component to its ephemeral VS 2022 installation; CMake 3.31.6, Ninja 1.13.2 and CUDA 12.4.1 are pinned. The classic job targets SM 8.6, builds a dynamic CUDA backend and explicitly disables Vulkan. The transcribe job selectively extracts only the existing bundle's CPU+CUDA files, excludes `ggml-vulkan.dll`, compiles the pinned CLI against `transcribe.dll`, and uses `-SkipCudaDeviceProbe` because hosted runners have no guaranteed NVIDIA GPU. Both jobs build external engine folders and upload separate artifacts; neither package includes models or CUDA runtime DLLs, and neither is added to the app release ZIP.

**Local checks passed:** PowerShell parser checks; `Tools/TestCudaRuntimeVersion.ps1` against the existing CUDA 12.4 runtime in direct-root and toolkit-root/`bin` layouts (the latter used temporary hard links, not copies); `Tools/TestCudaNativeBundleContract.ps1`; `Tools/TestTranscribeCudaRuntime.ps1` against the preserved official bundle/runtime (CUDA init result 0, CPU+RTX 3050 Ti device count 2); selective archive extraction (no Vulkan plugin); `git diff --check`; `git diff --cached --check`. The local YAML parser/actionlint is unavailable. No native CLI build or new manifest has been produced locally.

**Latest CI handoff (16:30 CET):** CUDA run #3 `52550785037` failed after successful MSVC/CUDA setup and runtime tests. The classic job configured the CUDA backend successfully (NVCC 12.4.131, MSVC 19.38, SM 8.6) but its workflow cache assertion falsely rejected `GGML_CUDA=ON`; the transcribe job verified and staged the exact official v0.6.0 archive but PowerShell 7 treated `cl /Bv`'s missing-source stderr as fatal. Commit `e4f003d875e3ee3c7a028447ed3968119efa0994` replaces the cache regex with parsed entries and checks `cl.exe` file version directly. CUDA run #4 `52552704479` on that commit has checked out both pinned sources; jobs `162598948776` and `162598948946` were still installing hosted MSVC 14.38 at last inspection. Run #5 `52553013133` on current HEAD `3442669512ae107eccf91fbc2cd9581d3c6bec01` is pending behind workflow concurrency. This commit also removes `cl /Bv` from the transcribe CLI builder and classic artifact evidence. The builder script and all 12 embedded workflow PowerShell blocks parse locally. No CUDA CLI/manifest/artifact has been produced yet.

**Run #4 progress update:** classic job `162598948776` has now completed hosted MSVC 14.38 installation and x64 toolchain initialization and is installing CUDA Toolkit 12.4.1. Transcribe job `162598948946` has completed MSVC installation and x64 toolchain initialization and is installing only the CUDA 12.4 runtime packages. Both jobs remain active; no compilation result is available yet.

**Run #4 outcome:** run `52552704479` completed with both jobs failed after setup. Classic job `162598948776` passed CUDA-only CMake configuration and cache assertions, then the builder failed because CMake's CUDA compiler version is not a cache entry; the generated `CMakeCUDACompiler.cmake` metadata and selected nvcc path contain it. Transcribe job `162598948946` passed pinned source, archive hash/size, selective extraction, NativeRoot contract, runtime closure and DLL loading/version checks; it then rejected the export table despite finding 100 `transcribe_*` names because the parser retained the entire export-field tail instead of only the symbol token. Commit `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89` fixes both. Local CUDA 12.4 runtime tests, NativeRoot contract tests, local transcribe DLL loading/CUDA initialization/device enumeration, metadata/export parser fixtures, PowerShell parsing and `git diff --check` all pass. This remains device-initialization evidence, not inference.

Run #5 `52553013133` on `3442669512ae107eccf91fbc2cd9581d3c6bec01` is now active; jobs `162604437968` (transcribe) and `162604438633` (classic) were in hosted MSVC installation at last inspection. It includes the earlier `cl /Bv` fix but not the new CMake metadata/export parser corrections. Run #6 `52554867950` on current HEAD `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89` is pending behind workflow concurrency. Build Examples #641 `52554867944` is running SDK setup on the current HEAD.

**Run #5 progress update:** both hosted MSVC 14.38 installations and x64 toolchain initialization steps have passed. Classic job `162604438633` is installing CUDA Toolkit 12.4.1; transcribe job `162604437968` is installing only the CUDA 12.4 runtime libraries. Neither has reached compilation yet.

**Run #5 outcome:** run `52553013133` completed with both jobs failed after setup. Classic job `162604438633` passed the corrected CUDA-only CMake configuration/cache checks, then failed at the old builder's CUDA version lookup in `CMakeCache.txt`; this confirms the workflow cache fix but predates the new nvcc/generated-metadata fallback. Transcribe job `162604437968` passed the pinned source/bundle, runtime, DLL load and GPU-less probe checks; the `cl /Bv` problem is resolved, but the old export parser still failed to recognize the required API names among 100 exports. Neither CLI compiled. Run #6 `52554867950` on current HEAD `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89` is now active: jobs `162609699725` (transcribe) and `162609700777` (classic) have checked out the exact app commit and are checking out their pinned upstream sources. Build Examples #641 `52554867944` is at the classic whisper.cpp Vulkan build.

Build Examples #638 `52550785128` remains in the transcribe.cpp GGUF Vulkan build; #639 `52552704512` on `e4f003d8...` is at portable C++ regressions; #640 `52553013107` on `34426695...` is at CompressShaders. Earlier runs #636/#637 completed successfully and their artifact IDs/hashes are recorded in `overhaul.md` and `TESTING-STATUS.md`.

**First hosted attempt:** CUDA workflow run `52547945321` (run #1) on `cd50e3b07a6df678938ccb14c9a9fd25438cf0a3`. Both pinned source checkout actions succeeded. Classic job `162582454295` and transcribe job `162582454822` both failed at MSVC toolset installation step 4 with Visual Studio Installer exit code 87; CUDA toolkit setup, configure/build, validation and artifact upload were skipped. The invalid invocation used `vs_installer.exe` and `--wait` (unsupported by the installed setup executable) and did not robustly quote the install path. The correction uses documented `setup.exe modify`, a quoted install path and process-level `-Wait`; both jobs in run #2 subsequently verified successful MSVC 14.38 installation and initialization.

Build Examples runs #636 `52547945238` (job `162582454611`) and #637 `52548428941` (job `162584094301`) both completed SUCCESS: app/examples, runtime/manifest tests, package verification and both Vulkan CLI builds passed. Run #637 artifacts: `WhisperDesktop-x64` ID `18158075486` (37,773,527 bytes; SHA-256 `602dcf0bcaa558904aa6078652e728ae3b524b03bc6fa1b71e7a5aedc5c27098`); `main-x64` ID `18157502729` (502,156 bytes; SHA-256 `152eb438a47e057f576d478e50445b41ef267da5560dce7f8fec71af4200fa53`); `WhisperDesktop-release-x64` ID `18156333659` (37,928,802 bytes; SHA-256 `564b0e89308822fa29413966f9da9a1ae40a46ed748aea839bf72905b3e21f5f`). The ZIP verifier confirms the normal package contains the app, engines manifest and Vulkan CLIs, but no CUDA payload, models or CrispASR. The CI package intentionally omits private Silero VAD under the no-model-download policy and is not release-ready. Both runs reported two non-fatal MSVC C4456 shadow warnings in `CudaRuntimeResolver.h` lines 995-996. Build Examples run #638 `52550785128` is still running ATL module tests.

**Second hosted attempt:** CUDA workflow run `52548428973` (run #2) on `f2ec08881ab2204b392cdc9f77264465cdfcd3b8`. Both jobs successfully installed and initialized MSVC 14.38 and installed CUDA 12.4.1/toolkit-runtime components. Both then failed the runtime regression step at `Tools/TestCudaRuntimeVersion.ps1:186`, before compilation: the test expected `cudart64_12.dll`, `cublas64_12.dll` and `cublasLt64_12.dll` directly under `CUDA_PATH`, while the hosted toolkit root places them under `bin`. The builder's shared `Get-CudaRuntimeDllInventory` already handles both layouts; the local fix now reuses it in the test and has been regression-tested in both layouts. Fix commit `2fcf9fac682496397dec31411364d5b4a87db67c` is pushed; CUDA run #3 `52550785037` is now in progress on that exact SHA. Both jobs have started hosted MSVC 14.38 installation. No CUDA CLI has yet been compiled or packaged.

**Current validation state:** no CUDA executable, new manifest, or artifact has been built yet. Do not claim a hosted build, artifact, hash or successful compilation until the corrected exact-SHA jobs and artifacts are inspected. GitHub-hosted success can prove compilation and static/package validation, not real GPU execution. Final acceptance still requires both `.bin` classic CUDA and GGUF transcribe CUDA inference on the RTX 3050 Ti; explicit CUDA remains fail-closed without silent CPU/Vulkan fallback.

**Next concrete steps:** (1) inspect CUDA run #3 `52550785037` on commit `2fcf9fac682496397dec31411364d5b4a87db67c`, including runtime-inventory regression, CMake/NVCC compile, CLI smoke, manifest and artifact packaging; (2) fix any real build/configuration failures and rerun; (3) inspect both CUDA artifact contents, DLL dependency closure, manifests and SHA-256 hashes; (4) reconcile this handoff and `TESTING-STATUS.md` with exact workflow run/job/artifact IDs; then arrange user-side GPU inference.

## Historical live remote reconciliation — 2026-12-29 (pre-remote-build approval)

Repository: `soul7hu/WhisperDesktop`  
Branch: `test/reliability-patches`  
Source base reconciled before the four-document update: `5ccc9b44d58134bcf476a06149ef67384f8ca156`; the handoff reconciliation was published in `be1eb8a99b46ba4c80fdaa59ac64fe9df1de7ba4`. The subsequent CUDA-DLL denylist extension is `c16f78959cf687aa5bd0934a8c68665c2aadd9ac`.

The published ancestry after Patch 152 is cumulative and fast-forward only:
- Patch 153: `b7af590463cbeb5cda5ef4e0321dbf25a4df6e67`.
- Patch 154: `42b3b753b46700acbc5240f8eeae5de8bb3b066d`.
- Exact NativeRoot DLL-set validation: `c43921ca15ef2af6c2f69a49d0fc8a7283797449`.
- Remove CUDA payloads from the app package: `276354aed6239ad2525f25628640ed7e711c3296`, with ZIP path normalization correction `88b23faa17b739a8d01095e3def2fa6617bb7810` broader native-DLL rejection `5ccc9b44d58134bcf476a06149ef67384f8ca156` and expanded CUDA runtime-family rejection `c16f78959cf687aa5bd0934a8c68665c2aadd9ac`.
- External CUDA engine identities/settings/routing and options UI: `29098a58`, `bc92d9cf`, `ec8f92ef`, `e1211b18`, `e688cada`, `78899b3b`, `de0bd4d3`.
- Authenticated transcribe CUDA manifest generation: `7be9ee2c6f50253c4b47a0c3a5ce89f3bf48f21b`.

**CUDA packaging decision (user-confirmed):** do not bundle CUDA executables, `ggml-cuda.dll`, GGML/transcribe native companion DLLs, or CUDA runtime DLLs in WhisperDesktop or its release ZIP. Keep CUDA binaries and runtime external to the app and user-selected/detected. The standard release ZIP is restricted to the three existing app/Built-in/Vulkan executables; its verifier rejects CUDA engine directories, CUDA backend manifests, GGML/transcribe DLLs, and CUDA runtime/driver DLLs. This does not remove either CUDA execution target from the product roadmap.

**Exact NativeRoot validation:** `Tools/CudaNativeBundleContract.psm1` is used by the offline transcribe CLI builder and official-prebuilt manifest writer. It requires the exact five expected DLL basenames at the NativeRoot top level, rejects unexpected or nested DLLs and reparse points, and has negative tests in `Tools/TestCudaNativeBundleContract.ps1`. The intentional CPU+CUDA staged set remains distinct from the archive's upstream `contract.backends=cuda,vulkan,cpu`; the selected `staged_backends=cpu,cuda` remains intentional. The absent `ggml-vulkan.dll` is not a defect.

**External CUDA discovery implementation is present and traced:** the options dialog persists separate classic/transcribe engine roots and a distinct runtime root; GUI and headless job configuration both load those settings. The readiness probe and both execution hosts route through the selected external root, then validate `cuda-backend.manifest` and the exact runtime dependency closure. Explicit CUDA probes inspect only the selected engine. The UI rejects reparse-point roots; the resolver rejects reparse-point executable/manifest files. Missing executable/manifest, invalid provenance, changed hashes, missing/ambiguous dependencies, incompatible runtime and unavailable device remain fail-closed. C++/ATL regression coverage was expanded but cannot be executed locally without a compiler.

**Validation status:** the 21-commit continuation from local ancestor `42b3b753` was fetched with `--filter=blob:none` and integrated using `git merge --ff-only` to `7be9ee2`. The original Patch 155 and `stash@{0}` recovery copy remain intact. Local PowerShell tests now pass against the reconciled source, including recursive/reparse-safe runtime inventory, exact NativeRoot DLL contract, atomic no-overwrite publication, and builder/UI/headless/host wiring. The existing transcribe v0.6.0 native bundle also initializes CUDA 12.4 and enumerates the RTX 3050 Ti. No packages, SDKs, models, runtime files, engine bundles or CI artifacts were downloaded locally; no workflow was triggered during this continuation. Native C++/ATL compilation, CLI builds, generated manifests and transcription inference remain unverified.

**Remaining acceptance:** both genuine CUDA inference paths are still mandatory and unproven: classic whisper.cpp CUDA/GGML `.bin`, and transcribe.cpp CUDA/GGUF. Device initialization/enumeration is not inference. Preserve the existing five-variant product target, keep explicit CUDA fail-closed without silent CPU/Vulkan fallback, and do not weaken source/ABI/runtime provenance to accept incompatible binaries.

## Original Patch 155 — manifest publication and rollback safety

- The original seven-file patch remains at `.scratch\patch155-manifest-builder-atomic.patch` (SHA-256 `69d46e563bbb7760cac0b1d442a69dffe570c7318f030a3729daee5d3af20fcd`); the exact pre-sync tracked diff is also preserved in `stash@{0}`. Neither recovery copy is to be dropped until final verification.
- The transcribe builder rejects a missing/non-directory RuntimeRoot before doing work. Its failure rollback removes only newly published CLI/build-info files whose hashes match this invocation; it must never delete a manifest based only on matching executable identity, because a competing writer may own that sidecar.
- The shared writer publishes through a unique same-directory `CreateNew` temporary file and `File.Move` without overwrite. Temporary cleanup is limited to the file successfully created by this invocation.
- `Tools/TestCudaRuntimeVersion.ps1` checks the real `File.Move` no-overwrite behavior and source-level builder/writer ownership invariants. It passes with no RuntimeRoot and with the existing CUDA 12.4 folder.

## Additional local integration hardening — uncommitted

- Added `scripts/build-whisper-cuda-cli.ps1`: builds only `whisper-cli` from an already-configured, clean, pinned whisper.cpp v1.9.6 CUDA CMake tree; validates SM 8.6 and toolkit/runtime alignment; never configures or fetches dependencies; writes the authenticated sidecar beside the executable through the shared writer. It is not executable in the current environment because the pinned source and CMake/MSVC toolchain are absent.
- `Tools/CudaRuntimeVersion.psm1` now exposes a bounded recursive runtime DLL inventory matching the native resolver's root/bin selection, depth/file limits and reparse-point policy. Both builders and the writer use it. The test exercises nested Toolkit `bin`, duplicate DLL names, junction skipping and depth rejection.
- `CudaRuntimeResolver` rejects reparse-point executable and manifest files. GUI settings reject reparse-point engine/runtime roots and persist only after both selections validate. Headless configuration now loads both external engine-root settings. Explicit CUDA readiness probes inspect only the selected engine family.
- Added C++ negative tests for a missing external executable, selected-only CUDA probing and reparse-point manifest/executable rejection. These are source changes only until ATL/portable C++ tests can be compiled locally.
- Added `Tools/TestTranscribeCudaRuntime.ps1`. It validates the existing five-DLL bundle and hashes, recursively resolves the complete current native DLL import closure, loads the native backend with only the three required CUDA runtime DLLs, and checks initialization/device count. Local result: transcribe v0.6.0 / commit `fcdf11c`, init result `0`, device count `2`, RTX 3050 Ti SM 8.6 detected. This is backend initialization, not inference.
- Current local tracked change set (16 paths): `Examples/WhisperDesktop/CudaRuntimeResolver.h`, `EngineJobRuntimeProbe.h`, `HeadlessCommandLineHost.h`, `TranscribeDlg.cpp`, `Tools/AtlModuleTests/AtlModuleTests.cpp`, `Tools/CudaRuntimeVersion.psm1`, `Tools/PortableTests/EngineManifestTests.cpp`, `Tools/TestCudaRuntimeVersion.ps1`, `Tools/TestTranscribeCudaRuntime.ps1`, `Tools/WriteCudaBackendManifest.ps1`, `scripts/build-transcribe-cuda-cli.ps1`, `scripts/build-whisper-cuda-cli.ps1`, `overhaul.md`, `ARCHITECTURE-OVERHAUL.md`, `PROJECT-HANDOFF.md`, and `TESTING-STATUS.md`.
- The final consolidated recovery patch is `.scratch\patch158-final-cuda-integration.patch`; its SHA-256 is recorded in the final handoff message and sidecar. Obsolete standalone Patch 155/156 patch files were removed; the Patch 155 Git stash remains as a recovery point.
- Workspace cleanup removed 88 obsolete Patch 137–156 scratch snapshots/reports/diffs, two superseded untracked patch helper scripts, and `scripts/__pycache__`. The tracked `.scratch\port_fix.py` and `.scratch\strip_ws.py` helpers were preserved. The approved transcribe CUDA archive/extracted native bundle and two F3 test sources remain untouched. No model weights or user model directories were deleted; no model files were present in the preserved NativeRoot.

## Next concrete work

1. The remote build and artifact-validation milestone is complete. The user can manually download both artifacts from [CUDA workflow run #10](https://github.com/soul7hu/WhisperDesktop/actions/runs/52562499431); artifact IDs, ZIP hashes and contents are recorded above and in `overhaul.md`.
2. Extract each artifact into its own folder. In WhisperDesktop's CUDA options, select the classic artifact folder or transcribe artifact folder as the external engine folder, and set the separate CUDA runtime folder to the existing `C:\Users\HU\Documents\Ai\llama-b13717-bin-win-cuda-12.4-x64` directory. Do not merge the engine folders or copy files into the existing runtime folder.
3. Run real classic GGML `.bin` transcription and transcribe.cpp GGUF transcription on the RTX 3050 Ti. For transcribe.cpp, enumerate devices first and use the CUDA registry index reported by `--list-devices`; the app maps the selected driver device by UUID. Record output files, selected device, runtime versions and any error logs.
4. Device enumeration and `--help` smoke tests are not inference. The task is complete after both engines produce actual transcription output on the user's GPU; no further hosted build or source changes are currently required.


## Historical handoff — Patch 152 snapshot (superseded by live reconciliation above)

- Repository: `soul7hu/WhisperDesktop`; branch: `test/reliability-patches`.
- Last published commit: Patch 152 `39348e115d75570fa09b79fb5f1b2cc1b2e60df5`. Read-only GitHub branch metadata rechecked the live remote at the same SHA; no repository objects were fetched. Patch 153 and Patch 154 are uncommitted candidates. No force-push or history rewrite.
- **Absolute resource rule:** no network downloads, package restores, source retrieval, Actions artifact downloads or workflows that might download dependencies. Preserve all existing assets and scratch worktrees. Build Examples restores WebView2/NuGet dependencies; Reliability still has a Silero VAD download path. Neither was run.

### Existing transcribe.cpp CUDA bundle and runtime

- Existing archive: `.scratch\transcribe-native-0.6.0-windows-x86_64-cuda.tar.gz`; 260,549,781 bytes; SHA-256 `6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246`.
- Selected existing extraction: `.scratch\transcribe-cuda-native\transcribe-native-windows-x86_64-cuda`. DLL sizes: `transcribe.dll` 2,636,288; `ggml.dll` 61,952; `ggml-base.dll` 712,192; `ggml-cpu.dll` 862,208; `ggml-cuda.dll` 261,259,264 bytes. All five SHA-256 values match the pinned official bundle (see `overhaul.md`). The archive also contains `ggml-vulkan.dll` (43,355,648 bytes), intentionally excluded from this CPU+CUDA selected extraction. The contract lists upstream capabilities cuda/vulkan/cpu; `staged_backends` records cpu/cuda.
- Existing CUDA 12.4 runtime successfully loads transcribe v0.6.0 / commit `fcdf11c`, initializes backends and enumerates CPU plus RTX 3050 Ti (SM 8.6, 4095 MiB). Runtime closure: `cudart64_12.dll`, `cublas64_12.dll`, `cublasLt64_12.dll`; versions 12.4.0 / 12.4.5 / 12.4.5. This is **not inference**.
- Existing Persian model: `C:\Users\HU\Desktop\Models\whisper-large-v3-turbo-persian-Q8_0.gguf` (886,381,920 bytes). Existing Persian MP4: `C:\Users\HU\Desktop\Movie\نپوویپیان - نسخه 2 1 0 با قابلیت مدیریت کاربران و حجم مصرفی\نپوویپیان - نسخه ۲.۱.۰ با قابلیت مدیریت کاربران و حجم مصرفی.mp4` (111,296,884 bytes). Reuse; do not download or modify.

### Last published CI evidence

- Build Examples #628 / run `52446892338` / job `162243203057` passed on SHA `39348e1`: no-Silero gate, app build, portable tests, PowerShell/patch-generator tests, ATL, classic Vulkan, GGUF Vulkan and packaging. Artifact ID `18114707165`, 37,925,343 bytes, SHA-256 `60d1a570638226ca7ea3a9d6f8ee4205f25480df34f3005bc8ee651494c9bf03`; not downloaded.
- Upstream Watch #232 / run `52446892318` / job `162243202854` passed.
- Old transcribe CUDA CLI workflow #2 / run `52446892343` / job `162243203429` failed before compilation: nested `powershell.exe` lacked `Get-FileHash`; helper property `.DllName` was wrong; workflow downloaded the archive. Script fixes are local; that workflow is deleted and was not retried.

### Patch 153 — offline official-release provenance

- Seven paths: manifest v5; exact official bundle provenance; exact dynamic plugin and architecture list; v4 rejects every v5-only field; Build Examples/release-ZIP/Reliability validator alignment; runtime closure/allowlist parity; create-new manifest writing; safe offline CLI builder; removal of network-fetching workflow.
- Builder validates the existing selected extraction and never re-extracts. It rejects reparse-point inputs/existing outputs, builds into a fresh separate intermediate directory, uses create-new build-info and rolls back a newly created CLI if build-info publication fails.
- Exact-base replay from Patch 152 passed seven-path byte parity. SHA-256 `fc7fdbd7b39b81efcb6f062d3ae4c7732e670a067b125e689bfca9fc317f0007`.

### Patch 154 — classic CUDA completed-workspace cleanup

- Three paths: `CudaExecutionHost.h`, ATL tests, Reliability replay block.
- Fixed a confirmed leak: classic CUDA success after `Disposition::Written` did not call `session.releaseResources(true)`. The host now calls `completeWrittenOutput`; successful publication releases the completed workspace/lease, while failed output preserves resumable checkpoints. ATL fixture tests success cleanup, failed-output retention and resume.
- Replay from exact post-Patch-153 tree passed three-path byte parity. SHA-256 `8a4e16d5a48c488b36bea6cbf8ce410b322a2e9bf59bc87526e5c3cec053dd02`.

### Static integration audit

- No other verified routing defect was found. The `VulkanOutputCoordinator` name is only a compatibility wrapper; it forwards to `EngineOutputCoordinator` with `Backend::Cuda` and does not parse Vulkan commands or device logs. GGUF CUDA maps CUDA driver ordinal to transcribe registry index by normalized UUID; classic CUDA fingerprints CUDA ordinal/UUID for resume identity.
- Shared output retains cancellation/HRESULT ordering, VAD timeline remapping, original PCM reuse/audio reload, audio verification/repeat detection, missing-segment handling, review publication and audit persistence. AutoVulkan remains a planning policy, not a sixth variant. This is static source review, not runtime acceptance.

### Offline discovery and remaining blockers

- Searched mounted C:, D:, E: and F: drives plus Documents/Ai, Documents/ChatGpt, Downloads, Desktop, OneDrive, AppData, Program Files, ProgramData caches, D:\Library, D:\Programs, tools/SDK roots and scratch worktrees. No exact transcribe.cpp v0.6.0 or whisper.cpp v1.9.6 source checkout/archive, matching CUDA CLI/import library or exact upstream commit object was found. No MSVC/ATL, Clang, GCC/MinGW, CMake, Ninja, NVCC or VS Build Tools; no WSL distro, Docker or Podman. Handy's additional transcribe DLL is a different Vulkan-only build and is not accepted. The other local WhisperDesktop package is Vulkan-only.
- Local checks passed: PowerShell parsing of the CLI builder and manifest writer; Build Examples and Reliability PowerShell block parsing; `Tools/TestCudaRuntimeVersion.ps1`; patch-generator regression; Patch 88 repair guard; `git diff --check`; Patch 153 and Patch 154 clean replay/parity; archive/DLL hashes; CUDA initialization and dependency closure.
- Not run: native C++ compilation, ATL executable, CLI build/`--help`, GGUF inference or classic `.bin` CUDA inference. No CI ran on these candidates. Both CUDA hosts remain fail-closed.
- Next indispensable prerequisite: make the exact pinned source checkouts and an already-installed compatible C++ toolchain available locally. Do not download them. Then build transcribe CLI and perform actual GGUF inference; separately build/verify exact classic whisper.cpp CUDA and perform `.bin` inference. Built-in/Vulkan 92C acceptance does not satisfy CUDA acceptance.

## Historical Patch 149 handoff snapshot (superseded)

- Repository: soul7hu/WhisperDesktop
- Branch: test/reliability-patches
- Current local and remote branch tip: Patch 149 `2e0cb6203c47536760cd2596b58a613408130801`, published by ordinary fast-forward from Patch 148 `a1206f7a6961fa1a2679134095190a9156aaa2df`, Patch 147 `4aca8d14be52b35b744e24502e77b399dcabeadf`, Patch 146 `5e788bfca3d3e1a4093d9563db14de6708044329`, Patch 145 `36c8656a6664e1f8458f330c712e5b14debd7d8b`, Patch 144 `cd9d938244c3fb2bc73fddece9338714b2a86a18`, Patch 143 `9643ab3601d8c72455bc13fbc0282b02c5c01d14`, Patch 142 `2fac18f50c26f607b23693aeec53d2b373fb8672`, Patch 141 `011b35923cadf05df5d16bd55681eed7a3170e39`, Patch 140 `38ff1ac5d951c84c404f75958cc6c2c310c047ca`, Patch 139 `4f3d6ccfc29e9d30253b7684fbbdf81e17ccfdaa`, and the Patch 138/137 ancestry. No force-push.
- Approved product decision: three engine families and five variants — Built-in Whisper/DirectCompute; classic whisper.cpp `.bin` on Vulkan and CUDA; transcribe.cpp GGUF on Vulkan and CUDA. Auto Vulkan is policy only.
- Patch 135 established the dedicated classic CUDA command/process boundary; Patch 136 added app-bundled plugin dependency discovery. Patch 137 now integrates both CUDA hosts, shared output/review pipeline, chunk identity, headless/queue paths and runtime manifest v4 hardening.
- `runCuda` and `runGgufCuda` now dispatch to dedicated hosts rather than returning E_NOTIMPL. Both remain fail-closed until matching prebuilt executables and genuine inference are verified.
- Last paired CI: Reliability #992 (52375440122) + Build Examples #612 (52375440252) on exact SHA `125e5a30a25bf1a23cba8d277af4b922049b51ad`. Patch 139 MSVC application build passed but portable tests failed; Patch 140 fixes the CUDA headless and stderr fixture assertions. Build Examples #616 passed no-Silero gate and app MSVC build, then failed stale CUDA readiness assertions; Patch 141 fixes those. Build Examples #617–#624 passed no-Silero gate, app build, portable C++ tests, CUDA runtime PowerShell tests and patch-generator tests, then exposed sequential ATL test/API mismatches. Patch 149 fixes the remaining stale Vulkan chunk, runtime probe, adapter constructor and CUDA manifest validator tests. Build Examples #625 (run `52442856767`) is running on exact Patch 149 SHA; no Reliability run was created for Patch 149.
- Historical assessment at this snapshot: the official transcribe workflow used CUDA 12.9.0 as its build toolkit and did not publish `transcribe-cli.exe`. The later Windows workflow builds the CLI from the exact pinned source and reuses the official native bundle unchanged. Its metadata declares upstream runtime minimum 12.1; the app manifest records the selected runtime floor as 12.4, and local native initialization passed on the existing CUDA 12.4 runtime. Build-toolkit provenance must not be treated as the runtime minimum.
- The fresh local checkout is `/chatgpt/WhisperDesktop-cuda-work`; `cl`, MSBuild, CMake, Clang and GCC were not found, so native C++/ATL compilation was not possible.

## Latest continuation evidence — 2026-12-29

- Passed: patch-generator mixed-line-ending/EOF test, Patch 88 repair guard test, CUDA runtime version tests, PowerShell parsers for the manifest/headless/runtime scripts, `git -c core.whitespace=cr-at-eol diff --check`, and clean Patch 137 replay with byte-for-byte parity on all 76 manifest paths in both the Windows checkout and CI-style LF checkout.
- The existing CUDA 12.4 runtime DLLs were read-only inspected: `cudart64_12.dll` reports 12.4.0; cuBLAS and cuBLASLt report 12.4.5. The 798,257,152-byte llama.cpp `ggml-cuda.dll` was inspected as x64 PE with 16 static/delay imports; it was not loaded or accepted as a pinned Whisper plugin.
- Two local correctness fixes: reject nonzero fields in PE null import/delay-import descriptors; bounds-check the entire declared PE import directories in the PowerShell scanner. The shared output coordinator now validates chunk/process/exit/parser failures before the valid SubRipWords built-in fallback; ATL assertions cover `S_FALSE`, nonzero exit and cancellation precedence but cannot yet be compiled here.
- PowerShell PE string reads are now bounded by raw bytes available in the containing section, matching C++ `readCString`. `TestCudaRuntimeVersion.ps1` builds a synthetic x64 PE with a DLL name NUL only in an overlay and verifies the scanner rejects it; Reliability runs this fixture after Patch 137 replay.
- PowerShell import-name validation now matches C++ safe-DLL rules (printable ASCII, no path/drive/semicolon characters, `.dll` basename) and enforces the same 16 MiB/4096-descriptor static/delay limits. Synthetic fixtures reject control bytes, semicolons and oversized static/delay directories.
- `Test-CudaSafeDllName` is now the shared PowerShell validator for PE import names and manifest runtime/dynamic/engine-companion allowlists; direct valid/invalid basename tests pass.
- ATL now has the equivalent synthetic PE fixture for the C++ scanner (valid in-section name accepted; overlay-only terminator rejected), registered after the large sparse-PE mapping test. It is not executed until a Windows C++ toolchain is available.
- GGUF device selection is ordinal-safe: the UI's CUDA ordinal is matched to the transcribe.cpp global registry entry by UUID, then that registry index is passed to `--device`. The CLI parser now accepts upstream `GPU-`-prefixed UUIDs; the ATL fake device list covers CPU index 0 and CUDA index 1 and has the required `load_ms`/`text` JSONL fields.
- The ATL negative JSONL fixture now uses a valid `load_ms` header before checking untimed-result rejection. Device-registry diagnostics are retained when audio-preparation notes are appended.
- Both CUDA hosts now adapt process diagnostics into the shared deque-based `ExecutionResult` through type-correct string/deque helper overloads; the ATL test checks ordered retention and empty-input handling.
- Portable dispatch coverage now asserts classic CUDA and GGUF CUDA never fall back to built-in or reopen audio, even when `allowBuiltinFallback=true`; only Vulkan variants retain the established runtime fallback.
- transcribe.cpp's pinned batch JSONL protocol does not emit incremental decode progress. The current wrapper reports stage changes (about 10% during inference, then 95–99% at completion); cancellation still terminates the child. This is a known progress-quality limitation, not a reason to synthesize misleading progress.
- At this historical snapshot, existing local packages contained only Vulkan executables and no CUDA CLI had been built. That state is superseded by successful run #10 and the two verified CUDA artifacts recorded at the top of this handoff.
- Historical official-artifact audit: the pinned whisper.cpp v1.9.6 release has no assets; the b5907/b5454 x64 nightlies do not match the pinned commit/tree and remain rejected. The official transcribe.cpp v0.6.0 archive is a native DLL bundle rather than a CLI, but it is now reused unchanged by the hosted workflow to build the exact pinned `transcribe-cli.exe`. Its CUDA 12.9.0 build-toolkit provenance is separate from the declared upstream runtime minimum 12.1 and the selected app runtime floor 12.4.
- Final Patch 137 generator/replay: 76 manifest paths, 61 source paths, no expected-files gaps; CI-style LF replay at `c98f7bb57052909731fea1da85a5006120d5fcb2` passed byte parity for all paths. Current candidate hashes and sizes are in `.scratch/patch137-report.json` and `.scratch/patch137-report-ci.json`. The implementation commit `b565a71878ad6a58cb1f29ce759caddbe378d6dd` and documentation reconciliation commit `4c65d5ed47f81d02eb108a6611d000739aa1395e` are both published; remote and local branch tips match.
- Patch 140 source scope: only corrects CUDA headless `useVulkan=false` and the separated stderr fixture's `cmd.exe` redirection whitespace. The initially proposed JSONL headerless parser change was withdrawn after exact pinned-source inspection confirmed `asr.cpp` emits `batch_header`/`load_ms`; no parser code change remains.
- Upstream watch #220 (run `52439715350`) succeeded with zero failed source checks. It reports whisper.cpp mainline 305 commits beyond pinned v1.9.6 (296 code-path changes) and Silero VAD v6.3 as a review candidate; neither is adopted. The pinned transcribe.cpp source remains current.
- Patch 140 clean replay covered two paths with zero byte mismatches; PowerShell replay-block parsing passed. Local patch-generator, Patch 88 guard and CUDA PE/runtime tests passed. Build Examples #616 must still be inspected step-by-step; its no-Silero policy gate runs before build/test/package operations. Genuine CUDA inference remains pending.
- Patch 141 commit `011b35923cadf05df5d16bd55681eed7a3170e39` changes both Windows CUDA readiness expectations to `Bundled` + `RuntimeUnknown` + `!ready()` until runtime evidence is present. Patch 141 clean replay: 2 paths, zero mismatches; PowerShell block parser passed.
- Patch 142 commit `2fac18f50c26f607b23693aeec53d2b373fb8672` adds `Tools/PortableTests/EngineManifestTests.cpp` to the Reliability no-VAD path exclusions. Patch 143 commit `9643ab3601d8c72455bc13fbc0282b02c5c01d14` adds Patch 142/143 manifest paths to the same exclusions. Patch 142 and 143 clean replays each passed with zero mismatches. Latest Patch 143 push created Build Examples #619 and upstream watch #223 only.
- Patch 144 commit `cd9d938244c3fb2bc73fddece9338714b2a86a18` adds `VulkanOutputReview.h` to the ATL fixture includes. Root cause in Build Examples #617/#618: ATL code used the `VulkanOutputReview` alias and its `Cue`/`Services`/`Request` types without including the header that defines the alias. Patch 144 clean replay passed two paths with zero mismatches; PowerShell block parser, patch-generator test, Patch 88 guard and CUDA PE/runtime tests passed. Build Examples #620 is the pending compile validation.
- Patch 145 commit `36c8656a6664e1f8458f330c712e5b14debd7d8b` adds `paths-ignore: '**'` to Reliability's push and pull-request triggers. This VAD-downloading workflow is now automatic-trigger-inert under the no-VAD rule; Build Examples remains the automatic no-VAD validation workflow. Patch 145 clean replay passed one path with zero mismatches; PowerShell replay-block parser, patch-generator test and Patch 88 guard passed. Build Examples #621 and upstream watch #225 are the only workflows created by the Patch 145 push.
- Patch 146 commit `5e788bfca3d3e1a4093d9563db14de6708044329` adds the missing `runCuda(const EngineInvocation&)` override to the headless ATL `EngineServices` mock. Patch 146 clean replay passed two paths with zero mismatches; PowerShell block parser, patch-generator, Patch 88 guard and CUDA PE/runtime tests passed. Build Examples #622 validates the fix.
- Patch 147 commit `4aca8d14be52b35b744e24502e77b399dcabeadf` expands the patch source audit extension list to include `.py`, `.ps1` and `.psm1`, matching script paths already tracked in `patches/expected-files.txt`. The Reliability #994/#995 patch-set audit errors were false negatives caused by filtering out those extensions. Local check confirmed all 219 expected-files paths are covered. Patch 147 clean replay passed one path with zero mismatches; PowerShell block parser, patch-generator and Patch 88 guard passed. Build Examples #623 validates the change; no Reliability run was created.
- Patch 148 commit `a1206f7a6961fa1a2679134095190a9156aaa2df` adds `runCuda()` to the second ATL `EngineServices` mock and updates the `TranscriptionJobExecutionServicesFactory::create` call to pass `CudaExecutionHost::Session` and `TranscribeCudaExecutionHost::Session`. Patch 148 clean replay passed two paths with zero mismatches; PowerShell block parser, patch-generator, Patch 88 guard and CUDA PE/runtime tests passed. Build Examples #624 validates the change.
- Patch 149 commit `2e0cb6203c47536760cd2596b58a613408130801` aligns ATL fixtures with current APIs: VulkanChunkRunner request no longer fabricates a CUDA field; runtime probe tests use `requestsExternalEngine` and four family/backend probes; adapter tests pass both CUDA sessions; CUDA manifest fixtures include `dynamic_dlls`/`runtime_closure` and pass runtime allowlist, dynamic dependency, closure and exact engine BuildSpec outputs. Patch 149 clean replay passed two paths with zero mismatches; PowerShell block parser, patch-generator, Patch 88 guard and CUDA PE/runtime tests passed. Build Examples #625 is the validation run.
- Expanded read-only local search across AppData Local/Roaming, Program Files, Program Files (x86) and common tools/dev roots found only existing 92C package `whisper-cli.exe` files in Vulkan folders and `transcribe-cli.exe` in `gguf-vulkan` folders. No CUDA Whisper executable/plugin or native toolchain (`nvcc`, `cl`, `clang-cl`, CMake, MSBuild) was found in those additional roots. These Vulkan executables are not CUDA candidates; none was executed or modified.
- The hosted Build Examples runner is `windows-2022`. The official GitHub Windows 2022 runner-image software inventory lists MSVC/CMake/LLVM but no CUDA Toolkit or NVCC. A CUDA setup action would download prohibited toolkit components, so no remote source-build avenue is available on this runner under the current resource policy.
- Historical provider audit: at exact transcribe.cpp v0.6.0 commit `fcdf11ce393741db1bf7a84c9d3b6d74c6684866`, official `cuda-windows.yml` builds the native DLL bundle with CUDA Toolkit 12.9.0 and does not output `transcribe-cli.exe`; the default PyPI wheel is CPU+Vulkan. The current workflow reuses the exact official bundle unchanged and builds `transcribe-cli.exe` from the pinned Windows source. The bundle declares upstream runtime minimum 12.1; the app-selected runtime floor is 12.4 and local initialization on 12.4 passed. This remains device initialization, not inference.
- Safety incident: Reliability #994 (run `52440253308`) and #995 (run `52440418108`) were unintentionally triggered by incomplete path exclusions. #994 failed at Linux sanitizer compile (`CudaRuntimeResolver.h` includes Windows-only `windows.h`) and Windows source patch-set reproduction. #995 failed at the same source patch-set reproduction step. Silero download step 17 was skipped in both; no VAD was downloaded. User was asked to cancel both, but connected GitHub tools exposed no cancel action and local terminal had neither `gh` CLI nor a GitHub API token. Patch 145 now prevents all automatic Reliability push/PR runs; Patches 146/147 pushes created Build Examples #622/#623 and upstream watch #226/#227 only, no Reliability run.
- Exact local plugin provenance now rejects reuse: the user's llama.cpp build commit `e7f360d90a42e0fc26b1e0b539f67c044a0a7a71` has GGML subtree `94400f9c30c117c058858fd2292733a0a3c36878`, which differs from pinned whisper.cpp `95cd75075ba54801c6e80258f78719fa594fd18c` and pinned transcribe.cpp `ecd3d8ca0a60305f2be05597782071fdac5850eb`. The local `ggml-cuda.dll` was not loaded. Its runtime DLL folder itself passed `TestCudaRuntimeVersion.ps1`; cudart is 12.4.0 and cuBLAS/cuBLASLt are 12.4.5.
- Rechecked pinned transcribe.cpp v0.6.0 `examples/cli/asr.cpp`: `run_asr_batch` emits `batch_header` with `load_ms` before per-file result rows. The existing GGUF Vulkan and CUDA parsers' header/result contract is correct. An initial contrary hypothesis came from inspecting `main.cpp` without following its dispatch to `asr.cpp`; no parser or test change was retained.

## Read before work

1. Read root `overhaul.md`.
2. Read the relevant recent sections of `ARCHITECTURE-OVERHAUL.md`.
3. Read the latest run ledger in `TESTING-STATUS.md`.
4. Re-fetch the live branch HEAD and Actions runs before editing.

These files are authoritative. Reconcile them with the live source before pausing.

## Current implementation

- The argument-driven wWinMain path initializes AppState in headless mode, attaches the parent console for JSONL output and avoids the GUI dialog path.
- HeadlessCommandLineHost validates input/model/VAD/output paths, synchronizes the canonical model path into AppState before reload, installs process cancellation handling and executes the shared job path. A stopped job maps to exit code 130.
- HeadlessModelPathPolicy updates AppState.source path/size/found fields while preserving the saved implementation selection; an explicit CLI model override is not persisted to settings.
- HeadlessSavedPreferences now uses UINT32_MAX as the missing-choice sentinel for current and remembered engine choices. With no remembered choice, the legacy Vulkan toggle resolves consistently with the GUI to Auto Vulkan or Built-in Whisper. Portable regression tests cover both cases.
- OutputTransaction and HeadlessWindowsPathValidation preserve no-overwrite semantics, hard-link identity protection, atomic publication and transcript/audit staging cleanup. ATL tests cover these Windows file/journal behaviors.
- `CudaExecutionHost` owns classic whisper.cpp `.bin` CUDA request/process/result handling; `TranscribeCudaExecutionHost` owns transcribe.cpp GGUF CUDA `--backend cuda`/`--device` and batch-JSONL result handling. Neither uses Vulkan command/device/result parsers, and neither emits `-ng`.
- `EngineOutputCoordinator` and `TranscriptionReviewPipeline` are shared by Vulkan and CUDA. `VulkanOutputCoordinator` remains a compatibility wrapper. The extraction preserves VAD timeline remapping, repeat detection, audio verification, missing-segment fallback, review/audit publication, warning notes, writer HRESULTs and cancellation ordering.
- `CudaRuntimeResolver` manifest v4 pins engine commit, exact GGML tree identity, executable/plugin/companion DLL hashes, minimum CUDA runtime, runtime DLL allowlist and compute architecture 8.6. The manifest generator checks the pinned Git source/tree, CMake CUDA option/toolchain and explicit `CMAKE_CUDA_ARCHITECTURES`. The resolver memory-maps large PE images, checks x64 DLL architecture, validates static/delay/dynamic dependencies, matches transcribe.cpp device UUIDs to driver-enumerated GPUs and stages only declared runtime DLLs. User-folder GGML DLLs not in the pinned app bundle are rejected.
- Classic CUDA chunk/resume identity includes engine kind, backend, `.bin` format, executable hash, runtime/plugin fingerprint, CUDA device identity (UUID/PCI), threads, VAD fingerprint and chunk ranges. Queue jobs snapshot classic and GGUF CUDA thread/device options independently.
- The user's local CUDA 12.4 folder successfully ran a local model with its bundled llama.cpp executable and enumerated CUDA0 on the RTX 3050 Ti. This is valid runtime evidence for that llama.cpp build only. It does not prove compatibility with the pinned Whisper executables. No compatible `whisper-cli.exe` or `transcribe-cli.exe` is present in that folder; do not download one or any model/runtime components.
- The application always resolves bundled `silero_vad.onnx` from its own directory. CI packaging still downloads VAD, and the user has not authorized publishing the local VAD asset. Do not trigger Build Examples or Reliability workflows until this no-download issue is resolved.
- Tools/HeadlessSmokeTest.ps1 accepts all five variants plus Auto Vulkan, validates CRLF/LF SRT timestamps, verifies JSONL events and output publication, preserves existing transcript/audit files on conflict, and checks for leftover .part.* and audit-writing files after each run.
- Tools/HeadlessCancellationSmokeTest.ps1 uses shared-read stdout access, sends CTRL_BREAK_EVENT to the child process group, requires exit 130 and checks final transcript, staging and audit cleanup.
- The standard UI contract is guarded in Reliability: TranscribeDlg and LoadModelDlg expose all five variants plus Auto Vulkan policy; Model Manager/catalogue/advanced screens expose no CrispASR; the CLI rejects CrispASR and accepts both CUDA selectors.
- CrispASR legacy enum/adapter code remains dormant for compatibility only. It is not selectable in standard UI/CLI and is not packaged. No Whisper model weights are bundled; Silero VAD ONNX remains bundled.
- Patch 137 has its own cumulative replay manifest because it spans the shared execution/output/runtime integration. Its replay and source parity must be validated before acceptance. Patches 125, 128 and 131 remain intact.

## Workflow policy and cumulative history

- A paired pass requires Reliability and Build Examples on the same exact SHA. A sanitizer-only result or a pass on another SHA is not a pair.
- Patch 125, Patch 128 and Patch 131 remain cumulative; update their existing source paths rather than creating duplicate patch manifests. Reliability #937 confirmed replay and source parity.
- Upstream update watch is read-only. Run #203 passed on c9d185b and did not create a branch commit.
- Preserve failed-run root causes and fixes in TESTING-STATUS.md; do not hide or silently rewrite failures.

## Recent CI snapshot

| Exact SHA / commit | Reliability | Build Examples | Result |
|---|---:|---:|---|
| 0bdbb4f — headless smoke harness | #927 | #547 | Passed; #547 is the required human-download artifact |
| 19c6209 — docs reconciliation | #928 | #548 | Passed |
| fa9f033 — docs run-number correction | #929 | #549 | Passed |
| fe7cf12 — cancellation staging assertions | #930 | #550 | Passed |
| fd54fb2 — handoff reconciliation | #931 | #551 | Passed |
| 93e0995 — initial CRLF smoke assertion | #932 failed | #552 passed | Superseded; malformed PowerShell regex |
| a889efd — attempted CRLF correction | #933 failed | #553 passed | Superseded; duplicate script tail |
| e3cbf3a — corrected smoke harness | #934 | #554 | Passed |
| a8930f2 — saved-engine migration fallback | #935 | #555 | Passed |
| 7aaa036 — initial UI contract workflow | #936 failed | #556 passed | Superseded; PowerShell $i: interpolation |
| c9d185b — corrected UI contract workflow | #937 | #557 | Passed |

## Next implementation order

1. Keep the exact Build Examples #547 artifact as the only requested manual package prerequisite. The user downloads it from the authenticated Actions run; do not substitute #554/#555/#557.
2. Locate a compatible model file or use Model Manager after the package is downloaded. The model weights were not found in the standard local folders searched on 2026-12-28.
3. Run real Built-in Whisper and classic Vulkan inference with SampleClips/jfk.wav.
4. Run actual-app CTRL+BREAK during SampleClips/columbia.wma and verify exit 130 plus complete output/audit cleanup.
5. Verify real RTX 3050 Ti Vulkan backend use. CI build success is not hardware runtime evidence.
6. Add Persian GGUF inference only when the Persian model and a suitable Persian recording are available.
7. Continue 92D, Model Manager and CUDA recursive dependency/selective DLL loading without unrelated scope changes.

## Product constraints

- Exactly three first-class bundled transcription engines: Built-in Whisper; classic whisper.cpp Vulkan (GGML .bin); transcribe.cpp/GGUF Vulkan.
- Auto Vulkan is an engine-selection policy, not a fourth engine.
- Do not bundle Whisper model weights or CrispASR. Bundle the required Silero VAD ONNX.
- Preserve Vulkan/GPU behavior, cancellation, VAD, output safety, settings compatibility and Persian RTL correction.
- Keep future third-party engines behind a separate on-demand Engine Manager; do not revive CrispASR in standard UI/CLI.
- Master/tag v1.0.0 remain untouched; this is the reliability candidate branch.

## Pending manual validation

- [ ] Download the exact Build Examples #547 artifact WhisperDesktop-release-x64 (artifact ID 18038728641, SHA-256 3d53ea54f5e1483234d259a31acd019883f9ffc27ca57a021c129271e5b60b9a) from the authenticated Actions run. Expected path: C:\Users\HU\Documents\ChatGpt\WhisperDesktop-release-x64.zip. Current status: not present; user handoff remains open.
- [ ] Confirm a real model path. The exact medium GGML and Persian GGUF filenames were not found in the standard local paths searched; they may exist elsewhere.
- [ ] Run real no-dialog Built-in Whisper and classic Vulkan inference with JFK audio.
- [ ] Run actual-app CTRL+BREAK on the longer Columbia audio; verify exit 130, no published transcript, no .part.* staging files and no audit sidecars.
- [ ] Verify physical RTX 3050 Ti backend selection.
- [ ] Persian GGUF test awaits a suitable Persian recording and model.
- [ ] Continue Model Manager, CUDA selective DLL loading, installer/portable, Explorer drag/drop and 92D integration work.

## Pause/resume checklist

- Re-fetch live branch HEAD and ancestry.
- Inspect every active/completed/failed/cancelled Reliability and Build Examples run and job log.
- Verify latest Reliability cumulative replay and exact source parity.
- Verify latest Build Examples artifact inventory, engine manifest, CLI hashes, Silero hash and outer/nested checksums.
- Update all four handoff files with exact SHAs, run IDs, failures/root causes and next action.
- Do not declare the overhaul complete because one pair or one extraction passes.


## Latest validation correction — Patch 95 VAD note assertion

Three Reliability runs (#51968116212 on `f3bea89...`, #51968505543 on `003c328...`, #51968735683 on `733e909...`) failed the same single ATL assertion. The VAD note preserves its historical leading newline; the test expected the phrase at offset 0 instead of offset 1. The source correction is included in the child of this handoff refresh. Do not mark Patch 95 accepted until the new exact-SHA Reliability + Build Examples pair completes.


## Latest reconciliation — December 26, 2026

The latest reconciled parent is `228dcff482158f28c2089672a9e3a76f1760d856`; it retains all coordinator, SubRip, cancellation-policy, Vulkan-host, VAD and packaging ancestors. The exact-SHA pairs on b3 (#51962417543/#51962417558) and b17 (#51963472651/#51963472636) passed. SubRipWords is therefore formally closed: the explicit real-tab regression `db569e8...` is included in both cumulative descendants.

Recent failed Reliability runs and confirmed causes:
- #51967046161 / #51967046125 on `dbd703d...`: C2440/C2064 in the first chunk process adapter; const atomic was incorrectly wrapped as CancellationToken. Fixed by forwarding the original token in `abc56c3...`.
- #51967508957 on `abc56c3...`: invalid SRT fixture line endings and unrealistic 1 ms WAV/0.5 ms chunk threshold; corrected in `003c328...`.
- #51968116212, #51968505543, #51968735683 and #51969005458: stale VAD-note test expected index 0 instead of 1 because the established note begins with a newline. `228dcff...` corrects the test, not production behavior. Their paired Build Examples runs passed.
- On `228dcff...`, Reliability #51969143729 and Build Examples #51969143669 were in progress. Reliability sanitizer and Windows regression steps through ATL passed; remaining engine builds/package steps were not complete at last inspection.

Patch 96 now extracts temporary audio workspace, Media Foundation reader-to-WAV conversion, PCM WAV writing and WAV sample loading into WTL-free `VulkanAudioInputHost.h`. CrispASR's legacy GUI-only path uses a small compatibility wrapper and remains excluded from the standard package. Windows ATL tests cover the new helper; exact-SHA validation is pending on the next commit. Do not mark Patch 94/95/96 or the mandatory packaging gate accepted until a descendant pair and its artifact checks complete.

The next substantial milestone is moving audio verification, review/report persistence and transcript-result publication behind explicit host-owned contracts. Preserve COM model/session lifetime, callback/event-sink routing, cancellation-versus-commit arbitration and OutputTransaction. 92C remains blocked until the execution host is genuinely WTL-free.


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

A separate Reliability integrity defect was found: when Patch 88's committed artifact differed from the generated patch, the old repair handler stashed and rebased the main \`GITHUB_WORKSPACE\` checkout onto the latest branch. That made \`github.sha\`/run metadata differ from the actual source tree later used for replay and parity. The correction now keeps the event checkout pinned, verifies it against \`GITHUB_SHA\`, repairs Patch 88 in a detached isolated worktree based on the latest branch tip, retries push races, then applies the patch generated from the original event SHA to the clean replay base. It verifies the primary checkout still equals the event SHA before replay continues. The sanitizer job also asserts its checkout SHA. The branch repair commit, if needed, remains an ordinary descendant commit; it does not rewrite or omit earlier history.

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


## Exact cumulative checkpoint — December 26, 2026, 17:17 CET

Live branch checkpoint: `test/reliability-patches`, HEAD `8189e234dbef31a7299d08777bf887a8be2f5915` (parent `381bf07...`). This remains a descendant of the management coordinator (`b3dbc971...`), cancellation-policy fix (`b17a3a70...`), Vulkan execution host (Patch 94), VAD preparation (Patch 95), audio-input host (Patch 96), and the SubRipWords real-tab regression correction (`db569e8...`). No reset, snapshot replacement, or ancestry-breaking cherry-pick was performed.

### Patch 96 now accepted at exact cumulative HEAD

- Reliability run **#51972000381** succeeded on this SHA. Portable ASan/UBSan job **#160688812319** passed all portable, management-layer, Stage 3 and engine-manifest tests. Windows x64 job **#160688812731** passed the cumulative replay, source parity, DTW regressions, ATL module/CComObject lifetime tests, and Windows x64 test build.
- Build Examples run **#51972000441** succeeded on the same SHA. Release x64 job **#160688812071** built WhisperDesktop, classic whisper.cpp Vulkan, transcribe.cpp/GGUF Vulkan, staged all package files, validated the ZIP, and uploaded the release artifacts.
- Reliability replay explicitly generated and applied Patches 94, 95 and 96 in sequence from the clean post-93 source tree. The Windows job log confirms each generated patch applied, then the ATL and Stage 3 file/journal tests passed. This is cumulative source validation, not a patch-only build.
- Earlier failures remain recorded, not erased: Patch 94's first integration (`dbd703d...`) failed because the chunk adapter tried to construct a mutable-token wrapper from a const atomic and used an incompatible callback signature. `abc56c3...` forwards the original job-scoped token and exact `LineHandler` type. Patch 96's first interface attempt (`6079937...`) mixed ComLight and Windows Media Foundation interfaces; `5bd50e4...` removed Whisper interface declarations from the WTL-free host contract and leaves conversion in the dialog adapter. Reliability #51971514566 then caught a test-only PCM expectation error: PCM16 maps -1.0 to -32767/32768. `8189e234...` corrects the expected quantization range without changing production conversion.

### Exact artifact inspection — Build Examples #51972000441

Downloaded release artifact **17921124592** (`WhisperDesktop-release-x64.zip`) and inspected the actual nested ZIP bytes. It contains exactly 15 entries, including `WhisperDesktop.exe`, `Whisper.dll`, `vulkan/whisper-cli.exe`, `gguf-vulkan/transcribe-cli.exe`, `silero_vad.onnx`, and `engines.manifest`. No `.bin`, `.gguf`, CrispASR executable or unapproved ONNX model is present. The manifest contains WHEM v1 and exactly the two approved Vulkan CLI paths; both SHA-256 values match the executable bytes in the ZIP:
- classic Vulkan: `3b10aa4ee9913f59f990ceb1895a3d5cada2e479999cd1bad3c6b0eadce051ad`
- GGUF Vulkan: `78841210df25669328e774026d5c5e7dfce606663969928dbf52251d2404ea79`
- Silero VAD: `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`, matching the pinned model hash.

The embedded `SHA256SUMS.txt` matches the downloaded ZIP contents: `WhisperDesktop.zip` = `df825292fb1a239af60936657abaea6e9957a9c88544008f254801790457413c`; `main.zip` = `05c94c4ca26df4b64a23e135be3d083064266d72b93e07f72b7c088b24659c32`. Package inspection confirms redistribution policy and integrity, not physical GPU inference or real-audio quality.

### Build-history safeguards verified

- Both Reliability and Build Examples use `actions/checkout@v7`, explicitly set `ref: ${{ github.sha }}`, and use `fetch-depth: 0`.
- Neither workflow defines a concurrency cancellation group. Pushes do not silently cancel useful active/pending validations.
- Reliability keeps its event checkout pinned and verifies it against `GITHUB_SHA`. Patch 88 repair is performed in a separate detached worktree from the latest branch tip; the generated patch for the original event SHA is replayed in the pinned validation checkout. The workflow verifies that checkout SHA is unchanged after repair.
- Reliability replays the cumulative patch stack and checks exact source parity. Build Examples builds the complete triggering commit and now requires both approved Vulkan CLI engines in the release package.
- Older cancelled runs remain cancelled validations, never passes. Their commits remain ancestors and the successful exact-HEAD pair above validates the inherited cumulative source. No useful run was cancelled to clear the queue.

### Remaining implementation — do not overstate completion

Patch 94/95/96 are accepted at this exact cumulative SHA. SubRipWords was already formally closed by the exact-SHA pairs on `b3dbc971...` and `b17a3a70...`, including the real leading-tab regression. The planning/dispatch coordinator and cancellation arbitration are integrated. The job-scoped Vulkan host now owns process/chunk execution, resumable workspace lease, audio temporary workspace, PCM/WAV conversion and Media Foundation audio input. `VulkanEngineProcess`/output parsing remain separate helpers.

The next substantive extraction is **Vulkan output verification/review and transcript-result publication**: move suspect detection, audio reload policy, built-in Whisper verification invocation, review publication, audit report persistence and fallback decision into a WTL-free coordinator with explicit services. Keep the dialog as a UI adapter only. Preserve COM model/session lifetime, verifier/event-sink callback lifetime, cancellation checks, exact repeat/missing-segment policy, note text, output format serialization and OutputTransaction commit arbitration. The dialog still owns overall Vulkan planning/CLI option setup and post-process orchestration, so the execution host is not yet a complete headless execution host.

92C headless startup remains blocked until a genuinely WTL-independent execution host is integrated. CUDA folder discovery/dependency analysis/selective DLL loading, Explorer drag/drop manual smoke test, and real RTX 3050 Ti GPU/audio smoke tests remain pending. CI does not prove hardware inference. Keep product version 1.0.0 on master, exactly three bundled engines, no bundled Whisper model weights/CrispASR/other third-party engines, Silero VAD ONNX bundled, English UI and Persian RTL corrections, and no Rust migration.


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


## Live GitHub checkpoint — December 26, 2026

- Live HEAD: `17147ba535794e2e786f98e08440a1ca1a584f66` (parent `599c2d12a7996a2a96de2fc741bae149b3c3a643`). Repository work is being done directly through GitHub; no local branch or exported snapshot is authoritative.
- Exact paired pass: Reliability #52007578256 and Build Examples #52007578215 both completed successfully on this exact SHA.
- Reliability passed portable ASan/UBSan, cumulative patch replay/source parity, Windows ATL/CComObject smoke, main app build, classic Vulkan CLI and transcribe.cpp GGUF CLI.
- Build Examples passed Release x64 app, both Vulkan CLI builds, package validation and artifact upload.
- Package inspection verified the three bundled Whisper paths, pinned Silero VAD, no Whisper model weights, no CrispASR/Parakeet, engine-manifest executable hashes, resource version 1.0.0.0 and nested ZIP checksums. Exact artifact IDs/hashes are in `TESTING-STATUS.md`.

### Recent failures now resolved

The latest test failures were caused by intermediate refactor drift: missing ATL include/link wiring; a stale writer-service test method; a success fixture with invalid default output status; missing changed headers in `expected-files.txt`; incomplete migration from external cancellation atomics to per-job tokens; and missing namespace qualification in ATL tests. Earlier app compile failures came from stale dialog callback signatures/static-member declarations after moving built-in output into job services. The current exact-SHA Reliability workflow passed every corresponding stage. Preserve all earlier run IDs as historical failures; do not erase or relabel them.

### Current cancellation contract

`JobCoordinator::beginJob()` allocates job-owned shared cancellation state and returns a token that keeps that state alive. The dialog no longer owns `TranscribeArgs::cancelRequested`. `EngineExecutionContext` and `VulkanJobServices` retain the token by value; stale tokens cannot see later job cancellation. Allocation failure yields an empty job handle. The latest portable sanitizer and ATL suites pass.

### Next action

Continue the execution-host extraction. `TranscribeDlg::transcribe()` still owns engine callback wiring, and `transcribeVulkan()` still maps `appState`/`transcribeArgs` into the executor request. Move that orchestration and the remaining model/session/event/audio/review/writer adapters into a job-scoped host. Do not duplicate the existing output coordinator or change fallback/commit semantics. Keep 92C blocked until the complete service graph is WTL/dialog independent. CUDA selective dependency discovery and physical GPU/real-audio tests remain pending.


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

## Live handoff — 2026-12-26 — EngineJobHost and Patch 88 guard

Repository: soul7hu/WhisperDesktop  
Branch: test/reliability-patches  
Source checkpoint: 3e741c50458652fe44d5e87f77692c7c0ef10be5 (the documentation commit appending this note advances the branch without changing source).

### Completed since the previous checkpoint
- Patch 88 branch-repair guard committed in ea8b6b0645aafde4f9a6cea4c79d61235b546346. It checks event-SHA ancestry and exact Patch 01–87 filenames/SHA-256 before branch repair. Unsafe repair is skipped with evidence while event-SHA replay continues.
- Added WTL-free EngineJobHost.h and IEngineJobServices; moved engine request building, callback wiring, coordinator dispatch and result mapping out of TranscribeDlg::transcribe.
- Added private TranscribeDlg::EngineJobServicesAdapter delegating to existing backend methods.
- Added portable fake-service tests and registered EngineJobHost.h in the project, filters, expected-files list and Patch 106 manifest.
- EngineJobHost portable tests passed under ASan/UBSan; corrected Release application compilation passed.

### Intermediate failure — already corrected
Commit 92898bb98bfbb7b574870f0992704a531ce512c9 left a stale tail of the old result-mapping block after the new host return. Release run #52016713516 and Reliability run #52016713517 failed with C2059, C2143, C2447 in TranscribeDlg.cpp lines 3538–3558. Commit 3e741c50458652fe44d5e87f77692c7c0ef10be5 removes that tail. The current branch is fixed; the old runs are pinned to the intermediate commit.

### Current CI snapshot
- #52014899985 / #52014899988 (5cd02be8): Reliability and Release success.
- #52014978583 / #52014978547 (e055b199): Reliability and Release success.
- #52015909973 / #52015909959 (ea8b6b0): Reliability and Build Examples Release both completed successfully.
- #52016713516 / #52016713517 (92898bb): intermediate commit failed due stale TranscribeDlg result-mapping tail; fixed in 3e741c50.
- #52016835250 / #52016835255 (3e741c5): Release and Reliability both completed successfully. Release passed main app, Classic Vulkan, transcribe.cpp GGUF Vulkan and ZIP verification; Reliability passed clean replay/source parity, ASan/UBSan 15/15, Windows app, ATL and optional-engine checks.

### Next
1. Implement the recommended WTL-free TranscriptionJobHost slice: move OutputTransaction, no-output CAtlFile, final-path snapshot, RunnerServices callback composition and the synchronous TranscriptionJobRunner::run call out of poolCallback.
2. Keep a narrow TranscribeDlg service adapter for execution, output-unit count, staging-path propagation, commit UI, audit warning, event handling and resource release. Snapshot the final path before Runner starts when hasOutput is true so pre-cancel cannot restore an empty path.
3. Add ATL host tests for pre-cancel, begin/execute failure, cancel-before-commit, successful publication, publish failure, audit warning, exactly-once release and callback order. Reuse existing portable Runner tests rather than duplicating their state-machine assertions.
4. Keep AppStateVulkanModelSession, VulkanExecutionHost, VulkanJobServices and the dialog-backed event sink outside this slice. 92C remains blocked; do not create a duplicate Vulkan output host.
5. Update all handoff documents after the next verified slice.

overhaul.md remains the primary roadmap and must be read before major work.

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
- Stage 2 JobCoordinator/cancellation tokens, job-ID progress events, EnginePlanner/dispatcher, typed versioned settings/migration and three first-class engine adapters; legacy CrispASR is compatibility-only.
- Stage 3 chunk/resume/journal/checkpoint/hash foundations and runtime engine-manifest integrity checks. Real long-recording/restart behavior with installed engines remains a manual acceptance test.
- Stage 4 engine selection/readiness UI, independent per-engine settings, result/review A/B and uncertain-span surfaces, RTL-aware editor, output conflict choices and three-engine package gate.
- Patches 90A/90B sequential multi-job queue and Patch 91 multi-file Explorer intake are implemented; manual Explorer multi-file/drop/duplicate/unsupported-file smoke validation remains pending.
- Patches 92A/92B and 92B2 prerequisites are implemented incrementally: immutable CLI request/parser, shared runner/OutputTransaction host, callback router, built-in session/VAD/full-file/audio-verification/review boundaries, serializer/writer, coordinator, Vulkan execution/audio input hosts, Patch 110 job-context composition, Patch 111 built-in Whisper execution host, and Patch 112 Vulkan request/execution host (CI-validated).

**Still open — implementation or explicit acceptance required:**
1. Complete the remaining WTL-independent execution graph: Patch 111 built-in orchestration is implemented and CI-validated; Patch 112 Vulkan request/result mapping is exact-SHA CI-validated; next extract remaining runtime probing from `TranscribeDlg`, then replace dialog-capturing engine/service callbacks and event sink with host-owned contracts/queue. Preserve `EngineExecutionCoordinator`, `EngineJobHost`, `TranscriptionJobHost`, `VulkanJobExecutor`, `VulkanOutputCoordinator`, `VulkanJobServices` and `OutputTransaction`; do not create a duplicate result host.
2. **92C headless startup and 92D integration validation:** branch from `wWinMain` before dialogs; initialize only required runtime services; load the saved/explicit model without silent download; run one immutable request through the same shared runner; emit machine-readable progress/result/error and deterministic exit codes; no hidden dialog, MessageBox, silent engine substitution or second transcription path. Add injected/fake-adapter tests for progress, cancellation, failure, empty output and publication.
3. **Model Manager UI/lifecycle:** catalogue and secure download/integrity foundation exists (Patches 76–77); still build installed inventory, explicit Download/Cancel/Use flows, managed-only safe removal/update, local-file import/verification, and licence/source presentation. Never silently download and preserve arbitrary manually selected model paths.
4. **CUDA/local GPU integration:** recursively inspect the user's CUDA Toolkit 12.4 folder for DLL versions, architecture, exports and dependency closure; load only the required DLL set for a CUDA-capable engine. Folder presence alone is not capability. Preserve Vulkan/GPU paths and never silently fall back to CPU.
5. **Product/release acceptance:** exactly three bundled engines (built-in Whisper, classic whisper.cpp Vulkan/GGML, transcribe.cpp/GGUF Vulkan); bundle Silero VAD ONNX only; no bundled Whisper model weights, CrispASR, Parakeet or other third-party transcription engines; product version 1.0.0 on master; English UI and Persian RTL fixes; verify release ZIP contents, manifest hashes and checksums, then install/smoke-test the exact newest package on Windows.
6. **Hardware/audio/manual acceptance:** physical RTX 3050 Ti Vulkan and GGUF runs with explicit proof of selected GPU backend/no CPU fallback; real English and Persian audio transcription and repeat/missing-segment verification; Explorer multi-file drag/drop queue behavior; long-recording/chunk-resume restart. CI is not evidence for these.
7. **Performance follow-up, evidence-gated:** measure Vulkan per-chunk process/model startup overhead and built-in long-audio/chunking needs; optimize only with output-parity and cancellation/resume tests. Do not trade correctness for speed.
8. **Future modular engine manager:** preserve the approved three-engine bundle now; the later on-demand core/engine update manager is a separate product stage, not permission to bundle extra engines or weights in this overhaul.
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
- The host is WTL-free but currently accepts the existing `VulkanJobServices` job-scoped bundle. This is deliberate minimal reuse, not a new parallel service framework.
- `TranscribeDlg` still owns the narrow UI/event adapter and remaining Vulkan request/result mapping and runtime probing. Dialog-capturing event/service callbacks have not all been removed; 92C headless startup is not complete.
- After the exact corrected Patch 111 CI pair passes, continue with the smallest remaining Vulkan request/result/runtime-probe extraction, then complete the full invoked service graph boundary, 92C headless startup and 92D end-to-end integration validation.
- All earlier Stage 0–4, queue/Explorer, model manager, CUDA selective-loading, release policy, hardware/audio/manual acceptance, future modular manager and no-Rust items remain in the master roadmap ledger above; none is dropped or reclassified as complete by Patch 111.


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


## Patch 113 source boundary — completed

`EngineJobRuntimeProbe.h` is WTL-free and reuses `WindowsEngineBinaryLocator`/manifest verification. `TranscribeDlg::transcribe` still opens audio and queries Media Foundation duration; the probe supplies runtime facts before `EngineJobHost::run`. Duration-known semantics, raw progress ticks, selected-format reason and non-Vulkan short-circuit are preserved and CI-validated. Patch 114 now targets the dialog-capturing engine services and UI observer boundary; 92C remains blocked.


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

## Patch 115 — validated

The WTL-free `ITranscriptionJobObserver` now owns transaction/output notifications; `ITranscriptionJobServices` is limited to execution/output units. The WTL adapter still calls `dialog_.transcribe()` in `execute()`. Patch 116 moves that engine-job body behind a WTL-free host. Keep `TranscriptionJobHost`, `TranscriptionJobRunner` and `OutputTransaction` authoritative; preserve final-path snapshot before cancellation, staging path/audit path updates, begin/publish failures, audit warning semantics, commit boundary ordering, releaseResourcesOnce behavior, diagnostic routing, and the worker/UI wait boundary. Add fake observer tests for ordering and resource release. A following slice must move the body of `TranscribeDlg::transcribe` behind a WTL-free engine-job execution host; do not claim 92C headless startup is complete until `TranscriptionJobServicesAdapter` no longer calls the dialog. Preserve the current `VulkanJobContext` lifetime and reviewSnapshot ownership when doing so.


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


## Patch 117 — current implementation and next boundary

- Source implementation: `ba3ef74f990c639b14515529416657bf077e9ede`; correction/current source SHA: `293b8b4f189aceb2dc09c5db588a3d481ff67db1`.
- The WTL-free `EngineJobExecutionServicesAdapter` now owns only built-in/Vulkan service mapping and fallback audio-reader reopening. It delegates to existing execution hosts; it does not duplicate execution or output ownership.
- `IEngineJobServices` no longer exposes CrispASR. Optional `ILegacyEngineJobServices` is passed only for Crisp/legacy settings. The dialog-specific `LegacyCrispAsrAdapter` keeps WTL access out of the core. `EngineJobUiObserverAdapter` remains the narrow WTL result/notification bridge.
- Regression tests cover legacy callback success/error/no-service/cancellation and order, plus adapter request guards, format validation and fallback reader release/reopen error propagation. Portable fakes were updated to mirror the new split.
- First exact-SHA pair failed on `ba3ef74...`: portable fake still overrode removed core Crisp method; WTL build used unqualified namespaced adapter. Both causes corrected in `293b8b4...`; project filters line endings normalized.
- Corrected exact-SHA pair #52133352239 / #52133352206 is running on `293b8b4...`. Last seen: sanitizer tests active, ATL smoke active, main application build active. Patch 117 remains unvalidated until both workflows pass and the package is inspected.
- 92C remains open: `TranscriptionJobServicesAdapter` still captures `TranscribeDlg&`, reads dialog-owned state and maps UI result fields; model-session/service composition still occurs in the dialog-owned worker flow. The next extraction must remove those dependencies without duplicating `VulkanJobExecutor`, `VulkanOutputCoordinator`, `OutputTransaction`, or audio preparation.



## Patch 117 closeout and 92C continuation — 2026-12-27

Patch 117 is validated on `293b8b4f189aceb2dc09c5db588a3d481ff67db1`. Exact paired runs: Reliability #52133352239 and Build Examples #52133352206. The first implementation SHA `ba3ef74f990c639b14515529416657bf077e9ede` failed because the portable fake still overrode the removed core Crisp operation and the WTL caller omitted the `WhisperDesktop::` namespace; correction `293b8b4...` fixed both, added cancellation assertions and updated cumulative replay metadata.

The Build Examples release artifact ID `17985803975` (39,739,943 bytes; SHA-256 `9063cfeaea813f194d6170d68b5240bb4efde45f6e412c68cd9490a1334c8373`) was downloaded. Nested ZIP checksums, both Vulkan CLI hashes in `engines.manifest`, and Silero VAD hash all matched. The 15-entry app ZIP contains built-in Whisper, both Vulkan CLIs and required runtime/VAD files; it contains no Whisper weights or CrispASR.

**Next execution boundary:** `TranscriptionJobServicesAdapter` still captures `TranscribeDlg&`, resets and maps dialog state, reads `activeExecutionContext`, wires preparation callbacks, maps errors and gets output units from the dialog. `poolCallback` still creates the AppState-backed model-session factory, `VulkanJobContext`, review snapshot and UI adapters. Move the concrete execution work into a WTL-free job service/result object; keep UI-only state/result mapping in observers. Then move model-session/service composition into an application/job factory that can be used by both the WTL UI and a headless entry path. Do not create a second executor, output coordinator or transaction.


## Live continuation — Patch 118 / 92C

- Latest validated source: Patch 117, `293b8b4f189aceb2dc09c5db588a3d481ff67db1`.
- Current source candidate: `9da6f66c6fd684a995245c67676f72707aa08ee4`; exact-SHA pair Reliability #52140329898 + Build Examples #52140329831 is pending on this same SHA.
- Patch 118 adds WTL-free `TranscriptionJobExecutionServices.h`. It owns the prepared audio state and dispatches through the existing `EngineJobExecutionHost` and `EngineJobHost`. The output transaction remains in `TranscriptionJobHost`/ `OutputTransaction`. It accepts injected factories and observers; it does not create another executor or output framework.
- Corrections: `c3ded3f...` failed due to nested observer namespace and const COM pointer factory arguments; `7a8d562...` failed because the read-only observer signature was accidentally made mutable. Current `9da6f66...` fixes both; details and exact job IDs are in `TESTING-STATUS.md`.
- At last check on current SHA: portable ASan/UBSan passed; ATL/CComObject and main app builds passed; Reliability was building classic Vulkan and Build Examples was building classic Vulkan. Both workflows must complete, then inspect GGUF Vulkan builds, ZIPs, checksums, manifest, CLI hashes, Silero model and forbidden package contents.
- 92C is still open: extract `AppStateVulkanModelSessionFactory`/ `VulkanJobContext` composition from `poolCallback`, and remove the direct `TranscribeDlg` event-sink dependency by injecting a WTL UI adapter or a headless no-op event sink. Keep optional Crisp callback isolated in the UI compatibility adapter. Preserve lifetimes and all output/cancellation/review semantics.
- Do not begin a broad next build until the exact pair is complete and any failures are explained and fixed.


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



## Current resume point — 2026-12-28

Source HEAD: 46cb338614b10c6307a011cecfa667fe1b8893f9. The previous exact pair #970/#590 passed on d08f253 (Reliability Windows 33/33, portable ASan/UBSan 15/15, Build Examples applicable steps passed). The exact pair #971/#591 on 46cb338614b10c6307a011cecfa667fe1b8893f9 is currently in progress; sanitizer passed, while both Windows jobs are still building the classic Vulkan CLI. No failures have been reported. Do not treat either active run as a pass.

Silero VAD resolution is now consistent across GUI transcription, queue, drag/drop and headless saved defaults: always derive the bundled `silero_vad.onnx` path from the application directory, ignore stale saved paths, and retain explicit CLI override semantics. Commit 46cb338614b10c6307a011cecfa667fe1b8893f9 corrects the final obsolete browse prompt.

CUDA now appears in the transcription selector as `whisper.cpp CUDA (GGML)` and in the headless parser as `whispercpp-cuda`. It is still intentionally unavailable for execution: EngineBinaryIdentity says Planned, Build Examples does not build/package a CUDA CLI, and the executor fails closed rather than routing CUDA through Vulkan parsing. Do not claim CUDA inference. The current resolver checks dependency closure/architecture/runtime/driver/device, but there is no dedicated CUDA command/result/chunk adapter.

The exact #547 artifact remains the only approved manual package. Its ZIP is not present at the expected path. The extracted local package folder is older (its engines.manifest timestamp predates the #547 workflow), so do not use it. The local llama CUDA runtime bundle is not a full Toolkit root (no bin/include/nvcc); a separate Toolkit path is still unconfirmed.

Next steps: finish #971/#591 and inspect all job steps; if green, update this handoff with the final exact-SHA result. Then keep 92C open pending the user's exact #547 download and compatible Whisper model, run real Built-in/classic Vulkan inference and actual-process CTRL+BREAK cleanup, and test Persian GGUF only with suitable Persian audio. Continue CUDA adapter/build work separately without weakening the three-engine product rule or Vulkan behavior.


## Current resume point — 2026-12-28

Live source HEAD: 30bf9f3c41792e63cb698a075aa2162bc0c7e02b. The exact source pair #971/#591 on 46cb338 passed (Reliability Windows 33/33, portable ASan/UBSan 15/15, Build Examples both Vulkan CLIs/package verification). The latest source pair #973/#593 on 30bf9f3c41792e63cb698a075aa2162bc0c7e02b was still running at last check: portable sanitizer 15/15 passed; Windows jobs were building the classic whisper.cpp and transcribe.cpp Vulkan CLIs. The docs-only pair #972/#592 on 7dae7a7 was also still running. No failures were reported in these active pairs.

Resolved failures: Reliability #968/#969 failed because the ATL test expected two engine probes after CUDA added a third backend. d08f253 corrected the test to assert classic Vulkan, classic CUDA, then GGUF Vulkan; #970/#590 passed afterward. Preserve those failures and root cause in the testing ledger.

The main headless smoke harness now requires the bundled `silero_vad.onnx` beside the executable and passes it via `--vad-model`. The current local synthetic fixture run passed for Built-in and CUDA selector values, JSONL capture, output publication, no-overwrite, hard-link protection, replacement and staging/audit cleanup. The synthetic cancellation fixture received CTRL+BREAK and exited 130; the deliberate staging-leak fixture was rejected. These do not count as actual Whisper inference, ONNX VAD inference or actual-app cancellation.

CUDA is visible in TranscribeDlg and accepted by the headless parser, but remains Planned: no CUDA CLI build/package and no dedicated backend-specific command/result/chunk adapter. The current resolver inspects the PE dependency closure, x64 architecture, core DLL versions, driver and device, but it does not prove execution. The discovered local llama CUDA runtime folder is not a full Toolkit root (no bin/include/nvcc); a separate Toolkit path remains unconfirmed.

The exact #547 artifact is still the only approved manual package. Its ZIP is absent at the expected path. The local extracted package folder is older (its engines.manifest timestamp predates the #547 run), so do not use it. Compatible Whisper model weights and Persian recording input are also not available in the standard local paths checked.

Next: finish #972/#592 and #973/#593, inspect every job and package log, then reconcile this handoff again with their exact conclusions. 92C remains open pending the exact #547 download and compatible model: run real Built-in and classic Vulkan inference, actual-app CTRL+BREAK during the longer recording, verify exit 130 and complete output/audit cleanup, and test actual bundled VAD. Persian GGUF requires the Persian model and recording. Continue the CUDA execution/build roadmap separately without weakening Vulkan or the three-engine product rule.


## Resume state — 2026-12-28

The current branch tip is 3100d2ce07d6e5d47479f45cc80cc55f342c8c76. The UI now exposes the classic whisper.cpp CUDA (GGML) selection in LoadModelDlg and TranscribeDlg, and model-screen index mapping uses the tested `modelScreenEngineChoiceFromIndex` helper. This resolves the missing selection affordance. CUDA execution is still Planned: no CUDA CLI build/package and no dedicated CUDA command/result/chunk adapter; the executor fails closed before Vulkan parsing.

Reliability #988 + Build Examples #608 passed on the exact current SHA. Reliability Windows 33/33 and portable ASan/UBSan 15/15; Build Examples 21/21, including both Vulkan CLIs and ZIP verification. Artifact metadata and package verification are recorded in overhaul.md and TESTING-STATUS.md. Do not download this newer artifact in place of exact #547.

The main headless smoke script requires bundled `silero_vad.onnx` beside the executable and passes it explicitly. Local synthetic tests cover JSONL events, output commit/conflict/hard-link safety, replacement, cleanup and missing-VAD failure. The cancellation script waits after incomplete progress and confirms the child remains alive before sending CTRL+BREAK; CI tests it with a deterministic console fixture and placeholder model/audio only. No real inference or actual-app cancellation has passed.

Failures preserved:
- #982/#602: stale model-screen helper mapping caused compile failures; `e6c82e2` corrected it.
- #983: PowerShell parse error from missing comma in Patch 133 path array; `46cf8df` corrected it, then #984/#604 passed.
- #985/#605 fixed canonical DOS path compatibility for Media Foundation; #986/#606 replaced an invalid audio fixture with a valid WAV; #987/#607 released the source reader before MFShutdown; #988/#608 passed the cancellation settle/active-process fixture.
- Earlier #968/#969 stale backend-probe expectation and correction remain in the testing ledger.

**Human-only prerequisite:** download the exact Build Examples #547 artifact ID 18038728641, digest `3d53ea54f5e1483234d259a31acd019883f9ffc27ca57a021c129271e5b60b9a` to `C:\Users\HU\Documents\ChatGpt\WhisperDesktop-release-x64.zip`. Do not download it through tools and do not substitute a newer package. The expected ZIP is currently absent. Compatible Whisper model weights are also needed; Persian GGUF/model/audio are separate prerequisites.

Next: after that ZIP and a compatible medium GGML model are available, run real Built-in and classic Vulkan transcription, then actual-app CTRL+BREAK during longer audio and verify exit 130 plus complete transcript/audit cleanup. Verify actual Silero ONNX inference and physical Vulkan GPU use. Persian GGUF needs its model and recording. Keep 92C open until all real-world gates pass; continue the CUDA adapter/build/package, Model Manager, installer/portable, Explorer drag/drop and 92D roadmap separately.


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

## Resume checkpoint — 2026-12-28

- Repository: `soul7hu/WhisperDesktop`
- Branch: `test/reliability-patches`
- Latest source commit at validation: `125e5a30a25bf1a23cba8d277af4b922049b51ad` (`cuda: accept local runtime DLL folders`)
- Parent: `cac884c668918bf239b741a9a6328cbde7b79200`
- The source commit accepts the user's existing direct CUDA DLL folder as well as a Toolkit `bin` layout. It does not download, copy or load all DLLs; only the required PE import dependency closure is exposed to the child process.
- User confirms all transcription models are local and the CUDA DLL folder is approximately 1.4 GB. Never download Whisper weights or CUDA components. The exact local CUDA folder path is not yet available in the handoff; inspect it before attempting a local CUDA CLI build.
- Silero VAD runtime lookup is already app-folder based: `<exe-dir>\\silero_vad.onnx` for GUI and headless saved-default. Explicit headless `--vad-model` remains an override.
- Caveat: current GitHub Actions Build Examples and Reliability workflows download the pinned Silero VAD ONNX asset as a packaging dependency. They do not download Whisper model weights or CUDA DLLs. If "never download models" includes Silero VAD, replace those workflow downloads with the user's existing local VAD file committed/copied into the repository. No local VAD source path is yet recorded.
- CUDA execution is not enabled. The standard package still has only the three approved engines and no `cuda/whisper-cli.exe`. CUDA preflight fails closed before Vulkan parsing and CPU fallback; no CUDA chunk workspace/journal is created.
- Build Examples #612 succeeded on source SHA 125e5a3. Reliability #992 completed successfully: patch replay, ATL smoke test (including folder-layout test), whisper.cpp Vulkan build, transcribe.cpp Vulkan build and --help smoke test, plus portable ASan/UBSan all passed.
- Next: obtain the exact CUDA folder path and verify whether it contains `nvcc.exe`, `include/cuda_runtime.h` and x64 import libraries. If it is runtime-only, it can satisfy execution DLL loading but cannot compile the CUDA CLI. Also obtain/locate the existing app folder containing `silero_vad.onnx` if CI must become fully no-download.

## Resume update — 2026-12-28: verified local CUDA bundle

Local CUDA directory supplied by user: `C:\Users\HU\Documents\Ai\llama-b13717-bin-win-cuda-12.4-x64`.

Read-only inventory:
- Present: CUDA 12 runtime DLLs (`cudart64_12.dll`, `cublas64_12.dll`, `cublasLt64_12.dll`), prebuilt `ggml-cuda.dll` (798 MB), and llama.cpp CLI tools.
- Missing: NVCC, PTX assembler, CUDA headers, CUDA import libraries and Compute Sanitizer.
- This is a runtime/prebuilt llama.cpp bundle, not a complete CUDA development toolkit. No model was loaded or downloaded. Do not touch the unrelated GGUF model in this folder.
- Completed harmless verification: `llama-cli.exe --version` reports `1.2.0-dev` (build 13717, commit `e7f360d90`); `--list-devices` reports `CUDA0: NVIDIA GeForce RTX 3050 Ti Laptop GPU (4095 MiB, 3295 MiB free)`. Both commands exited 0; no model was loaded.

Engineering consequence: current resolver parses static/delay PE imports, not arbitrary `LoadLibrary` plugin discovery. The `ggml-cuda.dll` in the user's llama.cpp bundle is not automatically reusable by whisper.cpp: exact GGML ABI/build compatibility must be proved. If Whisper CUDA uses dynamic GGML backend loading, add explicit plugin-root inspection and fingerprinting before execution; do not broaden PATH to the full 1.4 GB+ folder. Keep current CUDA path fail-closed. A separate local compiler installation may exist elsewhere, but has not been searched or established.


### CUDA device-enumeration evidence (2026-12-28)
The supplied local llama.cpp bundle successfully initialized CUDA and enumerated the user's RTX 3050 Ti Laptop GPU. Available memory reported by the CLI: 4095 MiB total, 3295 MiB free. This is a positive runtime check, not an end-to-end Whisper inference test. The bundle still lacks NVCC, CUDA headers and import libraries; its `ggml-cuda.dll` ABI is not proven compatible with pinned whisper.cpp. CUDA execution remains fail-closed.



## Handoff decision — CUDA targets both GGML BIN and GGUF (2026-12-28)

**Approved scope:** Keep Built-in Whisper; classic whisper.cpp Vulkan + CUDA for GGML `.bin`; transcribe.cpp Vulkan + CUDA for GGUF. This yields three engine families and five concrete engine/backend variants. Auto Vulkan remains a policy choice.

**Current verified state:** Classic CUDA is selectable and has runtime-folder/device preflight, but execution deliberately fails closed before Vulkan parsing/audio work. The existing `EngineJobHost` currently wires the classic CUDA callback to the Vulkan-named service; separating that callback is the first implementation task. `VulkanChunkRunner` returns `E_NOTIMPL` for CUDA before workspace creation. No CUDA Whisper CLI is packaged. The user's llama.cpp runtime bundle successfully enumerated the RTX 3050 Ti, but no Whisper inference was performed.

**Important correction:** The complete CUDA Toolkit is not required just to run a prebuilt CUDA-enabled executable. NVCC, headers and import libraries are needed to compile a backend from source. Use the user's existing local runtime DLLs only after proving compatibility; do not download CUDA components or models. Do not assume its `ggml-cuda.dll` is compatible with the pinned whisper.cpp GGML ABI.

**GGUF CUDA feasibility:** The pinned transcribe.cpp commit's CMake option and README currently describe CUDA as Linux + NVCC. Windows GGUF CUDA is an approved target but remains an engineering feasibility/port task. Do not expose it as ready or alter the support matrix until a real Windows build and tests prove it.

**Next work:**
1. Split classic CUDA dispatch into a dedicated service/host; no CUDA callback may call `runVulkan`.
2. Implement classic CUDA one-shot command/result handling, driver/device verification, runtime/plugin closure and cancellation.
3. Add classic CUDA chunk/resume support with a stable dependency/backend fingerprint.
4. Audit and establish Windows transcribe.cpp CUDA build feasibility.
5. Add a distinct GGUF CUDA engine/backend identity, command/result protocol and chunk/resume support.
6. Verify real inference on the RTX 3050 Ti for both formats when compatible binaries are available.

Keep both CUDA paths fail-closed until their own tests pass. Do not trigger CI while the Silero VAD packaging source still requires an unapproved download. Runtime always uses the bundled `<exe-dir>\\silero_vad.onnx`.



## Resume update — Patch 134 classic CUDA dispatch isolation (2026-12-28)

Latest branch tip: `4a05b4514da331f770db986b1b0136a06d6870ad`.

**Implemented (not yet CI-validated):**
- The engine-job service contract now has a distinct `runCuda` method.
- Classic CUDA dispatch no longer calls the Vulkan service.
- CUDA is no longer classified as a Vulkan engine for fallback policy.
- The production adapter validates job ID, selected engine and output format, then reports `E_NOTIMPL` explicitly. It does not enter Vulkan command construction, parsing or output coordination.
- Portable and ATL tests cover service isolation and fail-closed adapter behavior.
- Patch 134 replay manifest and Reliability workflow generation/parity step are committed.

**Next implementation slice:** create the dedicated classic whisper.cpp CUDA one-shot host: backend-specific command construction, shared external-process lifetime/cancellation with a narrowly resolved DLL search path, driver/device identity from CUDA Driver API, progress/result parsing that does not consume Vulkan device logs, and the existing safe output publication path. Then add CUDA chunk/resume support with a stable runtime/plugin fingerprint.

**GGUF CUDA:** remains an approved target, but pinned transcribe.cpp commit `fcdf11ce393741db1bf7a84c9d3b6d74c6684866` documents `TRANSCRIBE_CUDA` as Linux + NVCC. First prove or implement Windows build support, then add a separate GGUF CUDA engine identity and protocol. Do not mark it ready prematurely.

No CI was run. Both CI workflows currently fetch the pinned Silero VAD asset; the no-download source/packaging issue must be reconciled before triggering builds.



## 2026-12-28 — CUDA CLI/process slice and dynamic backend discovery (Patches 135–136)

Latest live branch HEAD at this reconciliation: `a6d18dfa04879927dc33e5684d5c09965c1dcb6a`. Latest code-bearing commits in this slice include `50c68a3f0dbf7bf71df6266422b842214d364be7` (CUDA process-service wiring), `9e557055e03b1bfea5b7261a4b1ddc82822e4430` (dynamic plugin root inspection), and `a758b45adc027fca5a7f2212a6db9db2cf9107cd` (ATL discovery test).

**Patch 135 — implemented source, validation pending**
- Added `CudaCli.h`, a classic whisper.cpp CUDA-specific command builder, progress parser, SRT parser and VAD time remapper. It does not include or call Vulkan device-log parsing.
- The command uses `-m`, `-f`, `-of`, `-osrt`, `-pp`, `-l`, optional `-tr`, `-t` and explicit `-dev`. It never adds `-ng`; whisper.cpp v1.9.6's pinned `examples/cli/cli.cpp` confirms `-ng` disables GPU and `-dev` selects the GPU device.
- Added `CudaEngineProcess.h`: isolated process invocation, DLL search-path handoff, progress callbacks, bounded diagnostic tail, exit classification and CUDA-owned SRT result validation. Cancellation suppresses output reading/publication.
- `VulkanJobServices::cudaProcessServices()` exposes only the shared generic child-process runner and output reader to a future CUDA host. This does not route CUDA through Vulkan parsing.
- Portable management tests cover command flags/device bounds, Vulkan-log non-recognition, progress, SRT parsing, process/result handoff and pre-cancellation. Patch 135 manifest and Reliability replay/parity step are present.

**Historical Patch 136 — dynamic CUDA plugin discovery (superseded by Patch 137)**
- `CudaRuntimeResolver::Result` now records `backendPluginPath`.
- The resolver looks for `ggml-cuda.dll` only beside the selected Whisper executable, validates it as a regular non-reparse file and includes it as an additional PE dependency-closure root. Its transitive imports are therefore inspected and its directory is included in the child search path.
- It deliberately does **not** select a same-named plugin from the user's external llama.cpp runtime folder: that plugin's GGML/backend ABI is not proven compatible with the bundled whisper.cpp executable.
- ATL coverage checks absent-plugin (static-build) and bundled-plugin discovery. Patch 136 replay manifest/guard are present.

**Important boundary:** the production `EngineJobExecutionServicesAdapter::runCuda` still returns `E_NOTIMPL`. The new command/process layer is not yet wired to audio preparation, Whisper model release/restore, output verification/review, safe output commit or chunk/resume. Do not mark CUDA inference available.

**Validation status:** no CI was triggered because Reliability and Build Examples still download the pinned Silero VAD asset, contrary to the current no-download requirement. The fresh local checkout `/chatgpt/WhisperDesktop-cuda-work` reached the branch before Patch 136, but this machine exposes no `g++`, `clang++`, `cl.exe`, CMake or MSBuild command; therefore no local compile was possible. Patch 135/136 tests are added but unexecuted. No Whisper model, CUDA DLL/runtime/toolkit, or Silero asset was downloaded by this work.

**Next steps:** (1) validate source syntax/tests when a no-download build path is available; (2) fingerprint the complete resolved DLL + dynamic plugin closure and include driver/device identity in chunk journal profile; (3) implement a dedicated CUDA job executor that preserves audio/VAD, model release/restore, cancellation, review and atomic output publication; (4) investigate Windows transcribe.cpp CUDA separately before enabling GGUF CUDA.



## Additional safety note — dynamic plugin size and ABI

Patch 136 discovers a matching `ggml-cuda.dll` only beside the selected Whisper executable and makes it a second PE dependency-closure root. It does not yet solve two remaining deployment constraints:

- The existing `CudaRuntimeResolver::inspectPe` currently rejects PE files larger than 512 MiB and reads accepted images into a byte vector. A large dynamically loaded CUDA backend can exceed that cap; the user's separate llama.cpp `ggml-cuda.dll` was inventoried at roughly 798 MB, but it is not assumed ABI-compatible and must not be used as the Whisper plugin. Before relying on large bundled plugins, replace the whole-file copy with bounded/memory-mapped PE inspection or another measured safe strategy.
- The complete resolved closure is not yet cryptographically fingerprinted and bound to the CUDA chunk journal. Do not enable CUDA chunk/resume until each resolved DLL (including the bundled plugin) and the driver/device identity participate in the backend fingerprint.


## Next integration boundary — engine-neutral transcript/output pipeline

Read-only inspection of `VulkanOutputCoordinator.h` shows why the new CUDA process result must not yet be wired directly into it:
- It consumes `VulkanExecutionResult`, reports `usedVulkan`, and emits Vulkan-specific diagnostics/reasons.
- Its repeat-quality guard calls `VulkanCli::repeating` twice, despite operating on common transcript cues.
- It owns important shared behavior that must be preserved: process/read HRESULT ordering, the `audioVerify=0` repeat guard, missing-segment fallback, VAD timeline remapping, builtin audio verification, review publication, audit persistence, cancellation ordering and transcript writer HRESULT handling.

Next safe refactor: extract an engine-neutral external execution result contract (release/process/read/restore codes, exit code, diagnostics and common transcript cues) and a transcript-quality repeat detector. Make the output/review coordinator consume those common contracts while preserving the existing Vulkan adapter as a compatibility wrapper. Add parity tests for Vulkan before connecting CUDA. Then build the dedicated CUDA job host over the same shared output pipeline, with separate `usedCuda` reporting and no Vulkan command/log parsing.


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


## 2026-12-30 — Patch replay verification restored; Unsupported/fallback integration coverage

**Current branch:** `arena/fd66756b-whisperdesktop` (branched from `5e38483` of `test/reliability-patches`). Source HEAD before this docs update: `4a62323`. Replay base remains `080e7e1` (v1.0.0), 232 manifest files in `patches/expected-files.txt`.

**Patch-set replay is green again.** The Reliability exact-reproduction step failed on three defects, fixed in sequence and each proven by an exact-worktree local replay before dispatch:

1. `7afede4` — three-dot diff failed (unrelated root histories, no merge base); now a two-dot tree comparison.
2. `b24c178` — blob-based `missingFromPatches` falsely failed on `WhisperNet/API/eLanguage.cs`, whose only base→branch change is line endings (a no-op under `--ignore-whitespace` apply). It is informational now; the normalized content check remains authoritative.
3. `97ea18a` — `d1d1164` deleted *both* copies of the Patch 159 replay block while removing one duplicate, so `IntegrationContractTests.{cpp,h}` never entered the replayed tree. One block restored after the Patch 158 verification, with a guard comment. Local exclusion replay confirmed this was the only content/existence delta (92b2b2a and patch 00 are redundant and need no workflow reference).

**CI evidence (exact-SHA):** Reliability `52819899538` and Build Examples `52819904524` succeeded on `97ea18a`; Reliability `52823292803` and Build Examples `52823296840` succeeded on `4a62323` (both jobs of Reliability, including ASan/UBSan portable tests and the Windows replay + builds).

**Integration coverage completed (`4a62323`):** `IntegrationOutcome::Unsupported` is now exercised end to end in `Tools/PortableTests/IntegrationContractTests.{h,cpp}` — explicit choices fail closed on all five engines (builtin crosses the commit gate and fails no-output; externals stop at `unsupportedPlanCode`), and AutoVulkan Vulkan declines fall back to the builtin engine and publish through the shared commit boundary (with the single audio re-prepare when no reusable PCM buffer exists). Host-level fallback policy was already covered in `ManagementLayerTests.cpp`; this closes the composition-level gap. Details in TESTING-STATUS.md (2026-12-30 section) and AUDIT-FINDINGS.md §11, which also closes F3 and records F5 as fixed in-tree.

**Next:** when the workstation is available — RTX 3050 Ti CUDA inference with real models/audio, interactive Windows acceptance, and the external CUDA engine workflows above. Do not download CUDA artifacts to the user's PC without explicit approval; keep CUDA fail-closed (no silent CPU/Vulkan fallback).

## 2026-12-30 — ATL application-to-engine/output composition coverage (92D GitHub-side closure)

- `2ca24b4` adds `testTranscriptionJobHostEngineComposition` to `Tools/AtlModuleTests/AtlModuleTests.cpp`: it drives `TranscriptionJobHost` (real `OutputTransaction` on disk) through production `TranscriptionJobExecutionServices` → `EngineJobExecutionHost` → `EngineJobHost` with an injected engine-service double that mirrors the production adapter contract (preparation stores the staging file; the run writes transcript/audit into it and reports units). Scenarios: Built-in publish+audit; engine-failure preservation; cancellation-before-commit; explicit classic and GGUF Vulkan publish through the real runtime probe with injected availability; preparation-failure isolation (no engine services created, destination untouched).
- The file's last replay touch is manifest patch 158, so the patch set and `expected-files.txt` needed no change; Reliability step 11 reproduced it exactly. Exact-SHA evidence on `2ca24b4`: Build Examples `52829919586` success (ATL step incl. the new test); Reliability `52829914566` success (ASan/UBSan job + all 33 Windows steps incl. ATL smoke test, patch replay and exact reproduction).
- With this, the GitHub-side 92D residue is finished. `overhaul.md` (new top reconciliation, 92D closure addendum, live-state source/table/next-action updates) and `ARCHITECTURE-OVERHAUL.md` (top closure note + 92D bullet addendum) are reconciled to the same state in this documentation commit, so all four handoffs agree. Remaining overhaul work is local acceptance only: RTX 3050 Ti CUDA inference (both external CUDA variants, fail-closed), Persian GGUF recording test, interactive Windows acceptance. Keep CUDA fail-closed; never download assets to the user's PC without explicit approval.

## 2026-12-30 — CPU ggml dequant precision tests landed

- `551b845` adds `Tools/PortableTests/GgmlDequantTests.cpp`: known-answer vectors for `Whisper/Whisper/ggmlQuants.cpp` computed independently from the ggml block layouts (all ten quant types to fp32, q4_0/q4_K to fp16, 4096-chunk-boundary checksum, plain-float pass-throughs, metadata, GPU repack layout). This closes the last zero-coverage numeric path on the load-time dequantization route used for quantized catalogue models (base-q5_1, small-q8_0). Wired into all three portable gates (Windows g++ step, Linux ASan/UBSan job, build.yml loop); new manifest patch 160 (replay block after Patch 159) + two `expected-files.txt` entries (234 total); production sources untouched.
- Evidence: faithful local replay reproduced 234/234 manifest files; exact-SHA CI on `551b845` — Reliability `52839401812` success, Build Examples `52839406136` success. Validated source tip is now `551b845` (this docs commit on top). Remaining overhaul work is still local acceptance only: RTX 3050 Ti CUDA inference (both external variants, fail-closed), Persian GGUF recording test, interactive Windows acceptance.

## 2026-12-30 — WhisperDesktopNG (other repo) evaluation closed; dequant tests adopted from it

- At the user's direction the other repo, `LINSUISHENG034/WhisperDesktopNG` (fork of the same Const-me DirectCompute engine; HEAD `657cdba`, 2025-06-29, MPL-2.0), was re-inventoried for anything ours lacks. **Taken (what we got from it):** the CPU-reference dequant validation idea — implemented independently as exact known-answer vectors in `Tools/PortableTests/GgmlDequantTests.cpp` (`551b845`; all ten quant types, fp16 chunk boundary, repack contract; CI green, see TESTING-STATUS.md). No literal code merge was performed or needed — confirmed with the user 2026-12-30: the CPU dequant precision tests from the other repo are adopted into the portable suite; only NG's literal test-project files were not merged (dependency reasons in the next bullet).
- **Deliberately not taken:** NG's GPU/WARP quantization test projects (`GPUQuantizationTest`, `EndToEndQuantizationTest`, `QuantizationReferenceChecker`, `QuantizationIntegrationTest`, `QuantizedBufferTest`, `QuantizedDataIntegrityTest`, `QuantizedTypeValidation`, `ConstMeGpuTest`) — Windows/MSVC-only, dependent on NG's vendored ggml + real model files, tolerance-based; our exact vectors are stronger and run in both the Linux ASan/UBSan and Windows g++ gates. Standalone `dequantizeQ4_0/Q5_1/Q8_0.hlsl` shaders — a subset of our fused inline dequant (tiled matmuls) plus `addRowsQ40/Q41/Q5/Q51/Q8` covering five types. Vendored whisper.cpp ggml (`GGML/`) — conflicts with the three-engine-family architecture. `Spike/` prototype, NG `Docs/`, and test audio — not production assets. NG's app sources are also absent at HEAD (only `Examples/WhisperDesktop/WhisperDesktop.vcxproj`) and its README claims are self-assessed; nothing else qualified.
- Net effect on the roadmap: none. Remaining work is still local acceptance only (RTX 3050 Ti CUDA inference, Persian GGUF recording, interactive Windows acceptance). Rust/Tauri remain rejected/out of scope; the Win11 Tier 1+2 native refresh remains parked pending the user's word.

## 2026-12-30 — Windows 11 Tier 1+2 native UI refresh landed (supersedes the "parked" note above)

- The user approved both tiers ("do both"): a modern native Win11 look with no framework/layout redesign (Tier 3 excluded) and no fake custom-drawn theme. Delivered as manifest Patch 161 (`patches/161-win11-window-chrome.patch`, replay block after Patch 160; `expected-files.txt` now 237 entries): DWM rounded corners + Mica + system-following dark title via feature-detected `Examples/WhisperDesktop/Win11Chrome.h` (dynamic loads, no new link deps); uxtheme dark mode (ordinal 135) for standard controls when the system is dark; manifest `supportedOS` for Win8/8.1/10/11; Segoe UI Variable Text in seven dialog templates. `ApplyWindows11Chrome(m_hWnd)` opens `OnInitDialog` in ten dialog classes.
- Two CI-found fixes to remember: the ordinal lookup must be `MAKEINTRESOURCEA(135)` for `GetProcAddress` (`a2cbd2c`), and `.manifest` must be in the verify step's source-extension list or step 11 rejects the entry as unexpected despite exact replay (`9c6fbd6`). Details in TESTING-STATUS.md (2026-12-30 Win11 section).
- Evidence: faithful local replay 237/237; exact-SHA CI on `9c6fbd6` — Reliability `52847921067` success, Build Examples `52847926021` success. Validated source tip is now `9c6fbd6` (this docs commit on top). Remaining: user visual acceptance on Win11, plus the standing local items (RTX 3050 Ti CUDA both variants fail-closed, Persian GGUF recording, interactive Windows acceptance). Rust/Tauri remain rejected; the app stays native WTL.

## 2026-12-30 — Transcript editor Toolbox landed (Patch 162, CI green on 8dbcd6f)

- The user merged two smart-tools HTML versions into one minified bundle (`WhisperDesktop-merged.html`, no source) and asked for its polish layer inside the native editor. Delivered as manifest Patch 162 (replay block after 161; `expected-files.txt` now 238, with `.html` added to the verify step's extensions and the repo-root fixer reference page excluded): **Toolbox** panel with Quick fix (overlap/too-short timing review + repair, auto-split of >84-char cues into two sharing the cue span), Offline polish (persistent token-aware glossary — `کت = Cat` motivation: Whisper-Persian renders spoken English tech terms in Persian letters — plus punctuation cleanup), AI polish (merged-app prompt presets via validated clipboard round-trip, term-finder→glossary, direct Google Translate), Find repeats beside Find & replace, per-cue selection scoping, + Empty line/Merge/Split-at-caret, and undo snapshots for every op. Import, create-timing-from-media and Smart sync were deliberately dropped (Whisper timings stand). The Persian normalizer absorbs the merged app's RTL jobs (stuck suffixes like `configش`, half-space fixes); it must stay **single-line** for the workflow's regex extraction bidi tests (see TESTING-STATUS.md).
- Host side: glossary persists to `%LOCALAPPDATA%\WhisperDesktop\TranscriptEditorGlossary.txt` via new bridge messages; deliberate structure edits save through `SAVE_STRUCTURE` + `validRegeneratedTiming`, ordinary saves keep the strict timing equality.
- Evidence: local node --check, verbatim workflow bidi tests, and a 67-case Node harness; exact-SHA CI on `8dbcd6f` — Reliability `52860899845` success, Build Examples `52860903573` success (first attempt `ad5aa8d` failed only at the bidi extraction, fixed by the single-line normalizer). Validated source tip is now `8dbcd6f`. Remaining: workstation visual acceptance (Toolbox in WebView2, clipboard/translate reachability), Win11 eyeball, RTX 3050 Ti CUDA, Persian GGUF recording.

## 2026-12-30 — Editor preview flow, terminology merge, silence-aware split, explicit saves (Patch 163, CI green on a9ae762)

- Delivered the user-approved UX batch as manifest Patch 163 (replay block after 162; `expected-files.txt` unchanged at 238 — the seven touched paths were already listed): **preview-before-apply for every bulk Toolbox operation** (checkbox per segment excludes it; one undo snapshot per apply; Google Translate fetches fully before previewing), **terminology suggestions moved into the Toolbox** (the `RefinementReviewDlg` window, its rc template and Resource.h ids are deleted; rows arrive as TSV and apply through the same preview), **silence-aware auto-split** (host computes quiet-moment timestamps from `AudioVerify::analyseEnergy` over the ≤90 min mono PCM it already decodes and posts `SILENCE_POINTS`; the page picks the quiet point nearest the proportional cut inside a guarded window, else falls back — native decode only, no `decodeAudioData`), **explicit host-written saves** ("Save refined copy" never-overwrite with numbered variants / "Replace original" with confirm; atomic temp+rename; `STATUS` line in the page; editor stays open after saving; `FLAGS` disables destination-less buttons), **back-to-back Transcribe→post-edit** (new persisted `autoOpenEditor` checkbox, default on; direct jobs only — queue and close-when-done are excluded; the just-used media is passed as an audio hint so the flow never prompts), plus system light/dark for the editor page, timing text dropped from cue cards (kept in previews), hover/focus-only cue mini-buttons, and the final Calibri→Segoe UI Variable Text font sweep. `onRefineOutput` is now a picker over `openPostEditor(path, audioHintPath)`; manual audio-check prompts/errors are preserved, hint mode degrades softly to "Not checked".
- Invariants re-checked: `normalizePersianText` remains single-line (workflow bidi extraction); strict `sameSubtitleTiming` for plain saves; previews apply in descending index order inside the undo snapshot; RTL bidi wrapping untouched.
- Evidence: local Patch 163 replay simulation 7/7 SHA-256 match; `node --check`; verbatim workflow bidi tests; 77-case Node harness (10 new silence-split cases). Exact-SHA CI on `a9ae762` — Reliability `52870490567` success, Build Examples `52870493919` success. First attempt `3bccb04` failed both workflows at compile (`CStringA`←`CW2A`); `a9ae762` replaces ATL conversion classes with explicit MultiByte/WideChar helpers. Validated source tip is now `a9ae762` (this docs commit on top).
- Remaining: workstation visual acceptance of Patch 163 (preview panel, light theme, terminology section, both save paths, auto-open flow, silence-aware split on a real recording), Win11 Tier 1+2 eyeball, RTX 3050 Ti CUDA inference (both variants, fail-closed), Persian GGUF recording, interactive Windows acceptance. Naming unification (Refine/Glossary/Normalize) deferred by user decision; Rust/Tauri remain rejected; the app stays native WTL.

## 2026-12-31 — 31-point audit validated and fixed (Patch 164, CI green on 7bebdf7)

The user's 31-finding audit (1 Critical, 12 High, 13 Medium, 5 Low) was validated finding-by-finding against the code at `e45aa06` (Node reproductions for the editor logic; direct code reads for native/CI). Most findings were confirmed verbatim and fixed in Patch 164 (`7bebdf7`): F01 broken `escapeRegExp`; F02 repeat-squeeze mangling digits/Roman/URLs; F03 auto-split duplicating untouched lines; F04 one-digit-hour timestamps dropped; F05 blank-line paragraphs lost; F06 structural VTT saves losing header/meta/ids/settings/NOTE/STYLE/REGION; F07 TXT timestamp prefixes duplicated after split; F09 single-line previews; F15 Persian-normalizer mid-word می/نمی half-spaces and silently deleted glued suffixes; F16 `.env`/`.NET` glued by punctuation cleanup; F17 `1.29` treated as a sentence break; F24 AI chatter appended to the last line; F27 glossary chaining + digit boundaries. Native: F12 editor minimum window size; F14 queued failure parking the queue behind a modal; F25 capture file truncated before context exists; F26 per-job engine settings leaking into global prefs; F28 unbounded vocabulary/MEL header allocations; F30 bare-name system DLL loads. CI: F11 upstream Silero download (live-verified SHA-256 `1a153a22…`, 2,327,524 B) replacing the run-`52595778374` artifact pin that expires 2027-01-28; F29 least-privilege workflow permissions; F31 committed headless editor harness (`Tools/editor-harness.mjs`, 93 checks) now run by the reliability JS step. F21 resolved as tooltip-only (cue cards stay label-free per the Patch 163 decision). Refuted on inspection: F20 (`parseTimeRange` already enforces end>begin; monotonic begins checked), F22 (host caps 1 MiB load / 4 MiB save), F23 (fresh ids on split). Still open: F08/F10 (exact wording lost in an earlier context compaction — re-send to validate), F13's modal-to-modeless refactor and any remaining resize-input issue (needs a Windows session). **The user no-merge hold still applies: Patch 164 awaits the same personal testing as 163 before anything merges to `test/reliability-patches`.**

- **Patch system:** manifest Patch 164 (`patches/164-audit-fixes.patch`, 8 paths: CaptureDlg.cpp, TranscribeDlg.cpp/.h, TranscriptEditor.cpp/.html, Win11Chrome.h, Vocabulary.cpp, WhisperModel.cpp) + replay block after 163; `expected-files.txt` unchanged at **238**. Workflows and the harness are not replay inputs (`.yml`/`.mjs` are outside step-11's source extensions).
- **Evidence:** local Patch 164 replay simulation (8/8 SHA match); `node --check`; both workflow bidi tests verbatim; harness 93/93. Exact-SHA CI on `7bebdf7`: Reliability `52878688319` **success** (both jobs); Build Examples `52878691258` **success** (incl. live upstream VAD download). Artifacts: WhisperDesktop-x64 39,741,917 B, release-x64 39,888,736 B, main-x64 502,389 B (expire 2027-01-30).
- **Pending:** user acceptance of Patches 163+164 on Windows (editor flows incl. new VTT/TXT fidelity, queue error behaviour, settings non-leak with a multi-job queue, capture overwrite safety), re-send of audit F08/F10 text, Win11 eyeball, RTX 3050 Ti CUDA, Persian GGUF recording.

## 2026-12-31 — Audit round 2: discard guards, undo/preview safety, save validation, choices (CI green on 40a89ee)

The user re-sent the full 31-finding audit; re-validation showed Patch 164 had mapped F18–F23/F31 to the wrong issues and missed F08/F09/F10 entirely. Round 2 (`c45824f` + compile fix `bb0f6c1` + replay fix `40a89ee`) closes them: **F08** dirty-flag discard guard (page baseline vs last save; Cancel sends the flag, WM_CLOSE/Esc query the page via `QUERY_CLOSE`/`CLOSE_OK` with a pumped wait and dirty-safe timeout, then confirm); **F09** Reset confirms and pushes undo state instead of wiping history; **F10** AI paste resolves by cue ID + stored source texts, rejecting replies whose targets changed; **F18** Ctrl+Z works in cues, header Undo/Redo buttons, focus-preserving restore; **F19** coalesced typing snapshots join the undo history and previews skip changes whose source text moved; **F20** structural saves may keep pre-existing timing violations (count compared in `validRegeneratedTiming`, error names the cue); **F22** light-mode root text colour; **F23** Translate-now consent once per session, labelled “(online)”, line-by-line preserving dialogue breaks; **F25** capture overwrite asks Replace/Numbered/Cancel; **F26** Stop asks file-vs-queue when a queue is active; **F31** glossary flush on pagehide/hide/Cancel + atomic host write; **F12** editor clamped to the work area. F14/F15–F17/F24/F27/F28–F30 were already fixed in Patch 164. Still open, needing a Windows session: F13 (worker-thread prep + modeless editor) and the F12 main-dialog resize. Audit suggestions (audio playback in editor, tabs, retiring the replay) remain future/rejected items; the Readme model-download wording was fixed.

- **Patch mechanics:** there is **no Patch 165 replay block** — its five files were already final-content by Patch 164's generation (see trap 7 above), so `TechnicalRefinement.h` joined `patches/164-audit-fixes.patch` (9 paths) and the generated 164 diff carries round-2 content. `expected-files.txt` unchanged at **238**. Failed attempts: `c45824f` (ATL member-hiding compile errors, Build `52939936171` / Reliability `52939932668`), `bb0f6c1` (Build `52940391278` ✅, Reliability `52940388047` ❌ step-9 empty generation), `87fae42` (diagnostic run). Fixed in `40a89ee`.
- **Evidence:** harness 109/109 (16 new round-2 cases driving LOAD/dirty/reset/AI-paste through the real page script); `node --check`; both CI bidi tests verbatim; exact-SHA CI on `40a89ee`: Reliability `52942999080` **success** (replay incl. folded manifest, step-11, JS+harness, portable/ASan), Build `52943002325` **success**.
- **Environment note:** the sandbox was rebuilt mid-round (fresh shallow clone, HEAD at base `5e38483`); recovered by fetching the pushed branch tip `9eb478a` from origin and soft-resetting HEAD/index — worktree untouched. Remote had everything pushed; nothing was lost.
- **Pending:** user acceptance of Patches 163+164+165 on Windows (discard prompts, undo in cues, stale-preview skip, AI paste after edits, queue stop choice, capture overwrite choice, light-mode title, Translate consent/per-line), F13/F12-main-dialog Windows work, RTX 3050 Ti CUDA, Persian GGUF recording. **No-merge hold still applies.**

## 2026-12-31 — UI/UX Suggestions round: cue timing/CPS cards, cue audio playback, copy-update saves, side-panel Toolbox (CI green on 68c3df8)

- **What landed (no new replay block — all five files are first-touched by the Patch 163/164 manifests, so the cumulative generator carries final content; `expected-files.txt` still 238):** the audit's UI/UX *Suggestions* that are safe without a Windows session. Cue cards show `start → end · duration · cps` (muted mono) with amber warn styling; `analyzeTimings` gains fixable `fast` findings (>25 cps → extend toward 20 cps) and informational `long` findings (needs split; excluded from timing fixes); the quick-findings list remains the jump-to-problem list. **Cue audio playback:** new `TranscriptEditorRequest::audioPath` (set from the transcription media hint); host QIs `ICoreWebView2_3` and maps the media folder to `https://whispermedia.local`, posts `AUDIO\n<filename>`; page adds a ▶ button per cue + a slim audio bar and auto-stops at cue end. No media → no buttons. **Copy-update saves:** first Ctrl+S/Save-a-copy writes a numbered copy and remembers it (`lastCopyPath`); later saves send `SAVE\ncopy-update\n<path>\n<payload>` and the host atomically rewrites that same file only if it still exists inside the refined-copy folder. Plainer labels: **Save a copy** / **Overwrite original** (danger-styled); Reset edits moved from the header into the Toolbox Quick-fix group (still confirm + undoable). Toolbox is now a right-hand side panel (`#tools[open]` fixed; content shifts via `body:has`); cue row buttons are faint (50%) until hover/focus. Queue rows show running % and the stored per-job status/failure reason (`QueueItem::status`).
- **Evidence:** harness **119/119** (10 new UX cases: labels, Reset-in-Toolbox, fast/long findings, copy-update protocol, side-panel CSS, faint buttons, live card timing text after LOAD, AUDIO bar virtual-host src); `node --check`; both CI bidi tests verbatim; replay generation sim 4/4 SHA match. Exact-SHA CI on `68c3df8`: Reliability `52949498592` **success**, Build `52949501689` **success**. Failed attempts: `5afb5af` (Environment3 member), `c11be07` (Environment member), `7f1ff0c` (base ICoreWebView2 member + phantom splice), `b0c7687` (splice removed; member error remained) — see traps 9–10.
- **Deferred (unchanged):** main-dialog tabs/resize (F12 remainder), F13 modeless/worker editor refactor, `TranscribeDlg.cpp` split, editor-script modules, per-row queue buttons, CrispASR dead-code removal. Windows acceptance still pending for this round (card timings visual, cue playback incl. non-WAV codecs via the WebView2 media stack, side-panel layout, copy-update flow). **No-merge hold still applies** — user is testing Patches 163+164+165 (+ this round) on Windows; do not merge until declared stable.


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


## Reliability verification update — exact HEAD d908de63 (2027-01-01)

- **Authoritative branch:** `arena/fd66756b-whisperdesktop`
- **Exact HEAD:** `d908de63fcb825479ecb6bbe8d2fbb4a694dfcb0`; live branch ref and Reliability run #1242 agree.
- **Reliability run #1242:** run ID `53203604766`, completed **success** on the exact HEAD.
  - Sanitizer job `164756134191`: passed. Exact-SHA checkout, sanitized portable tests, serializer benchmark parity smoke, management-layer tests, engine-manifest tests, Stage 3 tests, cross-engine integration contract tests and GGML dequant tests all completed successfully.
  - Windows x64 job `164756134677`: passed. Exact-SHA checkout, portable logic tests, cumulative patch replay/reproduction, serializer benchmark smoke, DTW layout/reference tests, ATL/CComObject lifetime smoke, pinned Silero VAD staging, DirectCompute shader compilation, embedded editor JavaScript validation, WhisperDesktop/main examples build, managed interop build, classic whisper.cpp Vulkan CLI build, isolated transcribe.cpp Vulkan CLI build, binary collection, source ZIP packaging and Windows x64 binary upload all completed successfully.
- **Qualification:** this is exact-HEAD CI evidence for sanitizer, Windows compilation, test coverage and artifact staging/upload. It does not replace interactive Windows acceptance, DPI/taskbar checks, real RTX 3050 Ti CUDA/Vulkan inference, driver-reset/TDR tests, or capture cancellation/output-safety testing.
- **Local workspace status:** the Chat On Steroids local tunnel remained unavailable when checked (NOT_FOUND; tunnel-client not seen for 300 seconds). No local source edits, local builds, or hardware tests were performed in this continuation.
- **Next action:** resume source work when local workspace access is restored. Priority remains transactional capture output using the existing `OutputTransaction`, then child-process CUDA device/ordinal probing and runtime identity caching, followed by the unified responsive workspace and adaptive dispatch policy. Do not treat this CI pass as release acceptance; no final user download is approved yet.
