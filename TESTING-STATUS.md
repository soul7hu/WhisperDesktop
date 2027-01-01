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

## Latest replay verification and pending UI milestone — 2027-01-01

- Exact current code/replay HEAD: `332b884c2bd410d7cb5a9e5f485299e0e97083e5` on `arena/fd66756b-whisperdesktop`.
- Reliability #1125 (`53133086518`) failed at patch whitespace validation because `Examples/main/params.cpp` and the corresponding added line in Patch 164 contained a trailing tab after `#endif`. Both were corrected in commits `a195eb3d490ef06935d28f80d4c04d6c2d794e69` and `332b884c2bd410d7cb5a9e5f485299e0e97083e5`. Exact-HEAD Reliability #1127 (`53133913108`) and Build Examples #771 (`53133913094`) are in progress; results not yet known. Earlier #1125 failure must not be reported as a compiler failure.
- UI acceptance remains untested. Next user-requested UI work after the reliability batch: make the second/transcription page fit above the taskbar, then merge model selection and its settings into the main transcription workspace. Bring the existing first-page engine/model/path/implementation/advanced/manager controls across; keep Model Manager as a secondary action and retain the modular engine architecture. Validate work-area fit and layout at multiple DPI scales; no implementation has started.

## Patch replay failure and correction — 2027-01-01

- Reliability #1122 (`53132465727`): failed at "Verify the patch set reproduces the branch"; log identified `Examples/main/params.cpp` missing from `patches/expected-files.txt`. Portable ASan/UBSan job passed. This was not a compiler failure.
- Corrected replay by adding a complete `Examples/main/params.cpp` diff to `patches/164-audit-fixes.patch` and adding the file to `patches/expected-files.txt`. Commits: `b83b3b6e`, `88e62e9f`, and cleanup `45b38913`.
- Latest exact HEAD `45b389130668ee3c5fa5b3f2d4bfa0da3dc30ca3`: Reliability #1124 (`53133057394`) and Build Examples #768 (`53133056961`) in progress at last check. #1123 (`53133053573`) running on preceding commit.
- Status remains pending until #1124 replay validation and #768 build/package finish.

## Audit stability fixes — 2027-01-01

- **Code HEAD:** `1bd9ebd5d10570846aab6f2d03e61f2b9cec94a4` on `arena/fd66756b-whisperdesktop`.
- **Picker foreground fix:** `d5e4a699` puts the worker-owned STA owner window in the application's owned-window z-order group and restores the app foreground only when it was foreground before the picker. Open/save dialogs now use `OFN_NOCHANGEDIR`, distinguish cancellation from extended common-dialog errors, and normalize quoted initial paths.
- **Other fixes:** Capture null-model guards (`39d2820c`, `0ef76fa0`); unavailable GPU preference preservation (`04cc0b6f`); checked CLI argument values (`4713ef5a`); stale CUDA probe cache invalidation/reschedule (`a72e1e95`); unreadable unrelated CUDA subfolder skip + warning with strict dependency closure (`2b2b5bc0`).
- **CI pending on exact latest HEAD:** Reliability run `53132465727` (#1122) and Build Examples run `53132465647` (#766) were queued when recorded. Earlier #1114/#758 passed only on older `7ed89ef`. No local Windows build or interactive UI test was run.
- **Not run:** CUDA engine build, real GPU inference, and Windows foreground/z-order acceptance. User must verify picker behavior on Windows after CI passes.
- **Deferred:** F4/F5/F10 require careful cancellation and worker/file-handle lifetime work; F8 is not causally established; F9 needs high-DPI interactive validation; F1 CrispASR model/backend changes are outside the current three-engine scope.

## CUDA staging concurrency + STA picker fail-closed — 2027-01-01

- **Code candidate:** `7ed89ef9834a0453a84fc0f63c4bef1f64409e61` on `arena/fd66756b-whisperdesktop`.
- **Audit disposition:** supplied reports describe WPF/C#/ONNX/SenseVoice components absent from this native WTL/C++ branch; their code snippets are not applicable. Existing `99c64a1` already fixes the actual picker STA ownership/message-pump deadlock and SEH-guards NVIDIA Driver API calls.
- **Resolver fix:** `CudaRuntimeResolver::stageSelectiveDependencies` now tolerates the shared staging-root create race only when the competing creator produced a normal directory (not a reparse point). `cleanupSelectiveDependencies` no longer removes the shared root, preventing one job from deleting it while another creates its unique GUID child.
- **STA fallback fix:** `runModalDialogOnStaThread` no longer runs shell-dialog work on the caller's MTA thread when event creation, worker-thread creation, or COM STA initialization fails. It returns failure instead.
- **Regression coverage:** ATL test runs eight concurrent workers, each performing twelve stage/verify/cleanup iterations against the same source DLL. The test asserts each staging call gets a valid private child containing the dependency and that all iterations succeed. Patch 164 manifest now includes the ATL test source; `expected-files.txt` already listed it.
- **Exact-SHA CI pending at record time:** Reliability run `53129457629` (#1114), Build Examples run `53129457628` (#758), both running on `7ed89ef`. Their results must be read from individual jobs before marking passed.
- **Not run:** CUDA engine build workflow and real GPU inference on the RTX 3050 Ti. Windows interactive picker/runtime acceptance remains pending.

## Second external audit fixes — 2026-12-31 (H1–H6, M1–M9, L1–L6; CI green on 90df934)

- **Scope:** a second user-supplied audit against `0de2b5f` (headless-Chromium editor findings + Linux-compiled native spots; Windows/GPU never run by the auditor). Every finding re-read in the real code before fixing; partial/stale items noted below. Code commits `fa733a6` + `90df934`.
- **H1 (real, data-loss class) — FIXED.** `translateNow` keyed results by array index and captured `from` *after* fetching, so edits/inserts during a slow translation landed on wrong cues. It now snapshots `{id, from}` before fetching and matches back by stable id; the same id-resolution + `from` guard was applied to every preview producer (`textChanges`, replace-all, glossary, terminology, AI paste, timing fixes) and to `applyPreview`'s skip check. Functional harness case: insert + edit during a stubbed fetch — untouched segments translate, the edited one keeps the user's text, the inserted one is untouched.
- **H2 (real) — FIXED.** Ctrl+Z/Y ran editor undo everywhere; now only inside cue textareas (`data-idx`), other fields keep native undo. Harness fires the real document keydown handler for both cases.
- **H3 (real by code inspection) — FIXED.** The WebView2 host registered no `NavigationStarting`/accelerator guard, so F5/Ctrl+R/drop navigation would reinitialize the page and silently lose edits. Host now cancels every navigation after the first load completes and handles F5/Ctrl+R accelerators. **Windows confirmation still needed** (auditor's Chromium/Linux evidence + code reading here; not run on Windows).
- **H4 (real) — FIXED.** `showTranscriptEditor` joins its worker thread on the UI thread with a null modal owner, leaving the main window drivable behind the editor. The owner is now disabled for the modal duration.
- **H5 (real by geometry) — FIXED, needs Windows visual check.** The queue group box (Button-class, so the tall-Static grow rule missed it) stayed fixed while its list/buttons moved; several right-anchored controls could slide over fixed left neighbours on shrink; vertical shrink at <75% let the list floor overlap its buttons. The group box is now `IDC_QUEUE_GROUP` and grows with the list; growRight/anchorRight pairings are explicit; shrink is clamped to the queue-list floor (`LB_GETITEMHEIGHT`×2+4).
- **H6 (real) — FIXED.** Toolbox drawer 400px vs 538px grid minima → 560px drawer, grid minima 220/260px, content margin only above 720px viewport.
- **M1/M2 (real) — FIXED.** GGUF `general.alignment` was narrowed to `uint32_t` unchecked (2^32 → 0 → divide by zero) and tensor/KV counts allowed 2^28 preallocations (~21 GB `bad_alloc`, uncaught → host crash). Alignment now range-checked (≤4096) before narrowing plus nonzero check; counts capped at 2^20 (tensors/KV) / 2^24 (array elements); `Whisper::loadModel` converts `bad_alloc`/unexpected exceptions into HRESULTs.
- **M3 (real) — FIXED.** `gtStop` was only reset at translation start, so after one stop the button could never stop/start cleanly again; separate `gtRunning` flag now guards both.
- **M4 (real) — FIXED.** `parseNumberedResult` accepted `1.5 percent` as item 1 (`5 percent` applied). Delimiters now require following space/EOL (or ` - `), numbers must arrive in order, ``` fences are stripped, trailing chatter after completion is flagged instead of appended.
- **M5 (real) — FIXED.** Terminology preview changes lacked `from`/`detail`; the preview could blindly overwrite edits made while it was open.
- **M6 (real) — FIXED.** Structural SRT regeneration dropped parsed cue settings/coords (VTT kept them); settings are re-emitted.
- **M7 (real) — FIXED.** `parseTimingMs` required both sides in the same form; mixed `59:59.500 --> 01:00:01.000` parsed as null (→ 00:00:00.000). Sides now parse independently.
- **M8 (real; supersedes the F05 expectation) — FIXED.** Blank lines inside cue text were written back verbatim, splitting the cue for strict parsers. Saves now drop in-cue blank lines (words survive as consecutive lines); the F05 harness expectation was updated accordingly.
- **M9 (real) — FIXED.** `SequentialJobQueue::retry()` skipped the output-path collision guard that `enqueue()` enforces, allowing two pending jobs to write the same output. Portable test added.
- **L1 (partially real) — FIXED in part.** Conjunctions و/یا were treated as clitics (half-space joins like `tunnel‌و`); they are separate words and now get a real space. `ة`/`ى` conversion is now gated on Persian-specific letters being present, so Arabic-only text is not Persianized. The می-rule misfire after ماه could not be reproduced (the F15 word-boundary guard already covers the intra-word cases) — left as is.
- **L2 (real) — FIXED.** Punctuation cleanup ate the space before `:`/`;` in emoticons (`hello :)` → `hello:)`); a negative lookahead now protects emoticon openers.
- **L3 (real) — FIXED.** Glossary flushed on Cancel-button/pagehide only; the window-✕/Esc QUERY_CLOSE path dropped it (host unregisters handlers before pagehide). The QUERY_CLOSE reply now flushes first.
- **L4 (partially addressed).** Parser now rejects negative tensor dims; the load boundary catches allocation exceptions (M1/M2). A full expected-shape table vs model params was **not** added: there is no pre-shaped expectation table at load time (file dims define the GPU tensors), and a wrong-direction check could reject every valid model — deferred pending a Windows test session with real GGUFs.
- **L5 (mostly already done; remainder fixed).** All workflows already default to `contents: read`; the build job still carried job-level `contents: write` for its final step. Release attachment moved to its own job (the only write token in the repo's workflows), and `softprops/action-gh-release` is pinned by full commit SHA (`4b16ca36ffa0…`, v3). Other actions remain major-tag pinned (status quo; Dependabot would be the follow-up).
- **L6 (real, partial) — FIXED for the Transcribe dialog.** 18 mnemonics with unique letters (verified programmatically); the runtime-captioned VAD checkbox and the 15px `…` browse buttons are excluded by design. Other dialogs still have none — follow-up if wanted.
- **UI suggestions (all taken):** footer wording now matches the actual button labels; orange timing headers gained a footer legend; status line shows an explicit `unsaved changes` marker (vs last save, not vs loaded original); cue textareas estimate wrapped rows (`estimateRows`, ~84 chars/line) instead of clipping at newline count.
- **Process suggestions — reported, not executed:** retiring the patch-replay generation system, auto-CI on this branch, and splitting `TranscribeDlg.cpp` are larger decisions for the user; nothing was changed there. (Two replay-mechanics traps were exercised instead: files edited for the first time since the v1.0.0 tag must join `expected-files.txt` **and** the Patch 164 manifest — `ggufFile.cpp`/`modelFactory.cpp` folded in `90df934`, manifest now 240 entries / 11 Patch-164 paths; and `COREWEBVIEW2_PHYSICAL_KEY_STATUS` has no modifier fields — the accelerator handler reads `GetKeyState(VK_CONTROL)`.)
- **Evidence:** editor harness **160/160** (+33 cases); portable tests pass locally under g++ (all six binaries, incl. new M9 case); first attempt `fa733a6` failed Build (accelerator compile error) + Reliability (manifest folds missing) — both diagnosed from check-run annotations (log downloads EOF from the sandbox) and fixed in `90df934`: Reliability `53033655729` ✅ + Build `53033659327` ✅. **No-merge hold remains; H3/H5 still need the user's Windows pass.**

## External audit validation — 2026-12-31 (12 items checked; 1 small fix, CI green on 0de2b5f)

- **Scope:** a user-supplied "Comprehensive Codebase & UI/UX Audit" (12 numbered issues + 3 patches + 3 enhancements) describing a C# WPF app with `ModelLoader.cpp`/`Tokenizer.cpp`/`MatMul_Q4_0.hlsl`/`WhisperNative.cs`. Validated item-by-item against `arena/fd66756b-whisperdesktop` @ `83d305e`. **Headline: the audit targets a codebase that is not this one.** The shipped app is native WTL/C++ (`Examples/WhisperDesktop`) on the Const-me DirectCompute engine (`Whisper/`, `ComputeShaders/`); C# exists only as upstream samples (`Examples/TranscribeCS`, `MicrophoneCS`) and the `WhisperNet` binding library — no WPF, no `whisper.dll` P/Invoke API, none of the named files. Per-item verdicts:
- **#1 GGUF 32-bit string truncation — INVALID (already correct).** `Whisper/Whisper/ggufFile.cpp:37` `readGgufString` reads a `uint64_t` length and rejects >64 MiB (`maxStringLen`) before allocating, exactly the suggested remediation.
- **#2 Special-token shift (large-v3/Cantonese) — INVALID (already correct; audit's constants are wrong).** `Vocabulary::finalizeSpecialTokens` (`Whisper/Whisper/Vocabulary.cpp:124`, called by both `load` and `loadFromTokens`) adjusts `token_eot/sot/translate/transcribe/prev/solm/nosp/not/beg` from `n_vocab` (51865 vs 51866, `extra = n_vocab - 51865`). The audit's snippet (eot=50257, transcribe=50359 for 51866) does not match the real v3 layout the code implements.
- **#3 D3D11 >2GB single buffer — INVALID.** No monolithic weights buffer exists: weights upload per-tensor (`Whisper/ML/Tensor.cpp` via `Whisper/D3D/createBuffer.cpp`, which rejects >INT_MAX and CHECKs every `CreateBuffer` HRESULT). Largest large-v3 tensor (token embedding, 51866×1280 FP16 ≈ 133 MB) is far under limits.
- **#4 Q4_0/Q5_0 nibble bias — INVALID.** `ComputeShaders/dequant.hlsli`: q4_0 `(int)nib - 8`, q5_0 `((nibble|highBit) - 16)`, q4_1/q5_1 include the min term; CPU parity covered by Patch 160 known-answer tests (`GgmlDequantTests`, checksum `0xbd26c2694840f73b`).
- **#5 Hardcoded 80 mel — INVALID.** `n_mels` is model-derived (`WhisperModel.cpp`: conv1 dims, GGUF `whisper.mel_bins`, max-checked) and flows through encoder params / `MelStreamer` (`Filters::n_mel`) / `MelInputTensor`; 128-mel handled by construction.
- **#6 FLAC 24-bit as int16 — INVALID.** All MF paths force float: `Whisper::createMediaType` (Float, 16 kHz, 32-bit) + `SetCurrentMediaType`, re-validated by `validateCurrentMediaType`; the external-engine WAV prep (`EngineAudioInputHost.h`) sets Float and verifies subtype/channels/rate. FLAC is selectable (dialog filters include `*.flac`) and decodes through the MF resampler.
- **#7 P/Invoke delegate GC — INVALID as stated.** No `WhisperNative.whisper_transcribe` exists. The real bindings (`WhisperNet`) pass COM-style interfaces; segment callbacks are delegates stored in the `Context.fullParams` **field**, invoked only during the synchronous native call, and cleared in `finally` — rooted via `this` for the call's duration. The sample apps pass a `Callbacks` object, not ephemeral lambdas.
- **#8 ANSI path marshaling — INVALID.** `WhisperNet` uses `UnmanagedType.LPWStr` for every path (`Library.loadModel`, `iMediaFoundation.openAudioFile/loadAudioFile`, …); no `CharSet.Ansi` anywhere. Native side is wide (`*_W`). (External-engine *command lines* intentionally use 8.3 short ASCII paths — separate, handled.)
- **#9 Synchronous model load freezes UI — INVALID.** `LoadModelDlg::poolCallback` loads on a threadpool worker with progress callbacks (`progressCallback` posts `PBM_SETPOS`); the dialog stays responsive with a progress bar.
- **#10 Unvirtualized transcript ListBox — NOT APPLICABLE.** No WPF/ListBox in the shipped app: results render in the result text + the WebView2 editor (HTML cue cards). DOM size on very long transcripts is a known design tradeoff of the editor, not the audited control; no ListBox fix applies.
- **#11 SRT/VTT delimiters + UTF-8 BOM — INVALID (already correct in the shipped app).** `TranscriptSerializer.h` writes the EF BB BF BOM for every format, `,` for SRT and `.` for VTT (built-in `ContextImpl::to_timestamp(comma)` likewise); the C# sample also uses comma/period correctly.
- **#12 Mic disconnect crash — PARTIALLY REAL (message quality only); FIXED in `0de2b5f`.** Capture is MF-based (no raw WASAPI exceptions): a device-loss `ReadSample` HRESULT already propagated `Capture → runCapture → CaptureDlg` (noexcept pool callback, `CHECK_EX` preserves the HRESULT), reset pending state via `setPending(false)`, and showed a generic "Capture failed" dialog. `onThreadQuit` now names `AUDCLNT_E_DEVICE_INVALIDATED` (0x88890004, literal per trap 11) as "Audio device disconnected".
- **§7 enhancements — already present / out of scope:** Silero VAD pre-pass ships (bundled `silero_vad.onnx`, `BuiltinVadTimeline`); structured subtitle writing ships (`TranscriptSerializer`); a CPU fallback engine beyond the existing multiple engines (built-in DirectCompute, whisper.cpp Vulkan/CUDA, transcribe.cpp variants, CrispASR — GPU variants fail-closed with readiness errors) is a product decision, not a defect.
- **Evidence:** `0de2b5f` Reliability `53029507677` + Build `53029510803` ✅ first attempt (comment+message-only change, one file). **No-merge hold remains.**

## CLI CrispASR enablement — 2026-12-31 (CI green on 606ed26)

- **Scope:** `--engine crispasr` is now accepted by the headless CLI, presence-gated exactly like the GUI (user confirmed the old "disabled until Engine Manager" blocks were early-build scaffolding, and the Engine Manager has since shipped). `HeadlessJobRequest` parses `crispasr` to a new `Engine::CrispAsr`; `buildHeadlessExecutionConfiguration` gained a `crispAsrAvailable` parameter (default false = fail-closed) — explicit CrispASR without the exe returns the new `CrispAsrUnavailable` error (host exits 2 with a "not installed" message), while a saved CrispASR choice falls back to the remembered Whisper engine when absent. A selected CrispASR forces translate off and the Whisper Silero VAD off (GUI parity; CrispASR's own stored settings apply), skips the saved-model requirement and `reloadModel()`, and dispatches through a new `HeadlessCrispAsrAdapter` in `HeadlessCommandLineHost.h` that mirrors `TranscribeDlg::transcribeCrispAsr` (stored `crispAsr*` settings, short-path conversion, temp WAV via the shared audio-input host, shared `CrispAsrProcess` lifecycle, output copy). `--model` with CrispASR overrides the stored CrispASR model. `--help` lists `crispasr`. CI surface assertions updated in the same commit; CrispASR remains unbundled in test/release packages (`606ed26`).
- **Local evidence:** portable test suite compiled and run locally with g++ (`All management-layer tests passed`, including new parse + builder cases: explicit-present, explicit-absent fail-closed, saved-default present/absent fallback, translate/VAD forced off); YAML validated; CI regex assertions simulated against the sources with Python `re`; paren/brace balance checks.
- **Hosted evidence:** `606ed26` Reliability `53025380187` + Build `53025383352` ✅, first attempt. (Preceding comment-only cleanup `6282cc9`: Reliability `53009215150` + Build `53009218945` ✅.)
- **Pending:** Windows acceptance of the CLI path — `--engine crispasr` with the exe present (direct transcription incl. `--no-output`, `--format` variants, `--model` override) and absent (clear error, exit 2; saved-default fallback). **No-merge hold remains.**

## Post-UI/UX batch — 2026-12-31 (go-to-line, queue buttons, CrispASR presence-gating, DPI; CI green on a9f3b8a)

- **Scope:** four user-requested items on `arena/fd66756b-whisperdesktop`, no new replay block (files first-touched by Patches 163/164-era commits; `expected-files.txt` still 238). (1) **Go-to-line** in the editor: whole preview-row click and findings rows jump to the cue with a flash highlight, Enter/Space support, `from`-text fallback when no `index` (`b9cc8c2`). (2) **Per-row queue buttons**: owner-drawn queue rows with Cancel / Retry / Remove (`JobQueue::retry/remove`, `WM_QUEUE_ROW_ACTION`), global Cancel Selected unchanged (`3121919`, header fix `5a2c010`). (3) **CrispASR presence-gating**: bundled defaults stay Whisper-only; a "CrispASR (external executable)" item appears in both engine combos only when `crispasr.exe` sits next to the app, saved CrispASR choices fall back to Whisper when absent, the three "disabled until Engine Manager" gates became presence re-checks (queued jobs fail closed), direct transcribe wires `useCrispAsr` from the selection, Load-model skips Whisper validation for CrispASR (`2e7aeb9` + workflow assertion update `e53d78f`). (4) **DPI awareness**: shared `FitWindowToWorkArea` + `WM_DPICHANGED` subclass in `Win11Chrome.h` applied via `ApplyWindows11Chrome` for every dialog, screen-centered `CenterWindow()` dropped where fit-centering subsumes it, and the Transcribe dialog made resizable with an anchored layout (`247dd3b`, cast fix `a9f3b8a`).
- **Local evidence:** editor harness **127/127**; asserted-anchor patch scripts with `git diff` + paren/brace balance checks; regex simulation of the updated CI surface assertions against the C++ sources; local Patch-88 generator reproduction (post-87 tree from base `080e7e1…`) while diagnosing the step-9 failure.
- **Hosted evidence:** `b9cc8c2` Reliability `52992425750` + Build `52992428945` ✅; `5a2c010` Reliability `52996069488` + Build `52996073119` ✅; `2e7aeb9` Build `52999005441` ✅ but Reliability `52999027450` ❌ step 9 (surface assertion still banned any CrispASR selector item) → `e53d78f` Reliability `53001846461` ✅; `a9f3b8a` Reliability `53005215852` + Build `53005219455` ✅ (first DPI attempt `247dd3b` failed compile on the `MapWindowPoints` RECT*/POINT* cast only).
- **Pending:** Windows acceptance of this batch — go-to-line feel, queue row buttons, CrispASR absent (no combo item, fallback) vs present (direct + queued transcription, Load-model path), DPI at 150% on 2560×1440 (fit, Transcribe resize, second-monitor move) — plus prior pending items (F12 main-dialog remainder, F13 modeless/worker editor, RTX 3050 Ti CUDA both variants, Persian GGUF recording). **No-merge hold remains** until the user declares the accumulated rounds stable.

## UI/UX Suggestions round — 2026-12-31 (CI green on 68c3df8)

- **Scope:** audit UI/UX Suggestions feasible batch on `arena/fd66756b-whisperdesktop` — cue-card timing range/duration/CPS with warn state, `fast`/`long` timing findings, in-editor cue audio playback (host maps media folder to `https://whispermedia.local` via `ICoreWebView2_3`, page ▶ + audio bar), `copy-update` Ctrl+S protocol (host rewrites the same copy atomically, folder-scoped), plainer **Save a copy** / **Overwrite original** labels (danger-styled), Reset moved to Toolbox, side-panel Toolbox, faint cue buttons, queue rows with progress % + failure status. No new replay block (files first-touched by Patches 163/164; `expected-files.txt` = 238).
- **Local evidence:** editor harness **119/119** (10 new UX cases), `node --check` on extracted page script, both workflow bidi tests verbatim, replay generation simulation 4/4 SHA-256 match.
- **Hosted evidence:** exact-SHA CI on `68c3df8` — Reliability `52949498592` **success**, Build `52949501689` **success**. Earlier attempts failed compile only: `5afb5af`/`c11be07`/`7f1ff0c` (wrong WebView2 interface for `SetVirtualHostNameToFolderMapping`); `7f1ff0c` also carried a phantom duplicated fragment (removed in `b0c7687`).
- **Pending:** Windows visual/playback acceptance of this round (WebView2 card timings and side panel, cue audio incl. codec coverage, copy-update flow), plus prior pending items (F12 main dialog, F13 modeless/worker editor, RTX 3050 Ti CUDA both variants, Persian GGUF recording). **No-merge hold remains** until the user declares Patches 163+164+165 stable.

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


## Model Manager Windows validation status — 2026-12-30

**Branch/HEAD:** \`test/reliability-patches\` / \`983532d9a9038d14375aa85c586f26a91f149e7c\`.

| Validation | Exact evidence | Status at checkpoint |
|---|---|---|
| Model Manager ATL lifecycle suite | Build Examples #696 run \`52652305782\`, job \`162940278952\`, step 18 | Passed |
| Main Windows application build | Build Examples #696, same job, step 14 | Passed |
| Portable C++ regressions | Build Examples #696, step 15 | Passed |
| CUDA runtime PE/manifest checks | Build Examples #696, step 16 | Passed |
| Patch-generator regressions | Build Examples #696, step 17 | Passed |
| Classic whisper.cpp Vulkan build | Build Examples #696, step 19 | Passed |
| transcribe.cpp GGUF Vulkan build | Build Examples #696, step 20 | In progress at last inspection |
| Reliability ASan/UBSan suite | Reliability #1050 run \`52652305772\`, job \`162940279248\` | Passed |
| Reliability Windows ATL suite | Reliability #1050, job \`162940279678\`, step 15 | Passed |
| Reliability Windows app build | Reliability #1050, same job, step 24 | Passed |
| Reliability optional Vulkan CLI builds/package | Reliability #1050, steps 27–31 | In progress at last inspection |

The ATL suite includes version-aware inventory for two full-SHA revisions and a legacy 12-character revision, legacy full-digest recovery and load, update success, invalid-hash failure with old-version retention, cancellation with temporary-file cleanup, duplicate import, active-model removal denial, wrong-digest removal denial, reparse-point rejection, and the shared verified-load helper's file replacement lock.

### Earlier full successful package baseline

Build Examples #695 run \`52651716729\`, source \`436690b4e7347d0c5577facf187c237032cc28e9\`, job \`162938328793\` completed successfully, including both Vulkan engine builds, binary collection and release ZIP verification. Hosted artifacts: \`WhisperDesktop-release-x64\` ID \`18199657701\` (39,870,915 bytes), \`WhisperDesktop-x64\` ID \`18200042019\` (39,724,632 bytes), \`main-x64\` ID \`18200506187\` (502,157 bytes). No artifact was downloaded.

Reliability #1049 run \`52651716696\` had ASan/UBSan job \`162938328778\` pass; its Windows job \`162938329599\` passed ATL and app build, with optional transcribe.cpp CLI packaging still running at last inspection.

### Failure history / root causes

- Early ATL publication failures with \`0x80070057\` were traced to the variable-tail \`FILE_RENAME_INFO\` buffer sizing and use of a non-null \`RootDirectory\`. The helper now uses offset-based allocation, a null root directory and the pinned directory's absolute final path.
- \`ERROR_INVALID_NAME\` was traced to missing NUL backing storage for the UTF-16 rename destination; the buffer now includes the terminator while the recorded filename byte length excludes it.
- Reliability #1040 / Build Examples #686 failed the cancellation assertion because the test fixture double-escaped C++ hexadecimal bytes. Commit \`3025e7bbc3902bb61cfbf9b0c9e8ddeca18a2094\` corrected the fixture to valid GGML magic; subsequent ATL runs passed. No production cancellation defect remained.

### CUDA and local testing separation

External CUDA run #12 is preserved: run \`52620524727\`; transcribe job \`162850470355\`, artifact \`18190250392\`, 247,614,929 bytes, SHA-256 \`92ca3165257d62d2ff352c3ec57973b2e4d41cd4580fe55a292409a64f746f16\`; classic job \`162850470778\`, artifact \`18189033563\`, 87,338,839 bytes, SHA-256 \`9c75ce6c2fcac51bb43606f107c91fba5324b8aa8fe1c9be1790baa78f9bd51f\`. Hosted build/package success does not prove real RTX 3050 Ti CUDA inference. The user will perform that local test later; no downloads were made.

**Next:** refresh Build Examples #696 and Reliability #1050 until their remaining optional engine/package steps finish, capture final job conclusions and artifact metadata, then update this status without closing the pending local GPU acceptance gate.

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

# WhisperDesktop — current testing status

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

### Build interpretation

- Build Examples #658 has passed the app, portable C++ tests, CUDA manifest/PE PowerShell regressions, patch-generator tests and ATL module tests; at last inspection it had moved to the classic Vulkan CLI build. The transcribe.cpp Vulkan CLI, release ZIP contents, artifact upload and actual ZIP Silero hash still require completion/inspection.
- Build Examples #659 is older than the current source SHA; its app/packaging result cannot validate the final Patch156 workflow correction.
- Build Examples #660 is the exact current code SHA at this handoff point; only the initial runner setup and YAML validator were complete at the last inspection.
- Reliability #1007 is a failed Windows replay run with a successful portable sanitizer sibling. Its only final Windows failure was an empty candidate for Patch 156 even though the clean post-Patch155 tree already had identical bytes. Reliability #1009 adds the explicit precoverage SHA check; it remains in progress.
- A passing portable ASan/UBSan job does not substitute for the Windows ATL/UI, package, Vulkan, or GPU gates.




## Completed CUDA build and artifact results — 2026-12-29 (historical artifact milestone)

- CUDA workflow run #10 `52562499431` on event SHA `c15fbd23a0dfc130263273396db59909107ed50f` completed SUCCESS. Transcribe job `162642873434` and classic job `162642873866` both passed source/toolchain checks, compilation/linking, manifest generation, package validation, GPU-less `--help` smoke and upload.
- Classic artifact `WhisperDesktop-classic-whisper-cuda-x64`: ID `18164817821`, 87,338,792 bytes, ZIP SHA-256 `c9ca0ae25bd0182cfd89d6206e6bc93be6f1421010a749d99348265fac2428e7`. All nine checksum entries and all six x64 PE files validate. `whisper-cli.exe` SHA-256 `a490ba6482ce9c506f8abd60d97753190caf332472e0c11894a05d1fefe8a001`; `ggml-cuda.dll` SHA-256 `29f1895c0d9eff8c17a3d3d95788cc3b87a8e6e76c9d5fe562ff9552adaf02e7`. Exact source/GGML pins: whisper.cpp `96ec4d9823e9d0211944172da35f9f29134af990` / `95cd75075ba54801c6e80258f78719fa594fd18c`. CMake build is Release, `GGML_CUDA=ON`, `GGML_VULKAN=OFF`, dynamic CUDA, SM 8.6, minimum runtime 12.4.
- Transcribe artifact `WhisperDesktop-transcribe-cuda-x64`: ID `18165035290`, 247,614,928 bytes, ZIP SHA-256 `92b2129f2eb8213733ffcc539aee0bfcdbc47a257acb9124ed663125b422d21b`. All fourteen checksum entries and all six x64 PE files validate. `transcribe-cli.exe` SHA-256 `c02afbb50c140cf772ab5033ac2baa3a2ada860b3afbb88a486b8c16e973790f`; `ggml-cuda.dll` SHA-256 `e2ec487def48f15f1993c8a562efdf588455f7f66a118538859949b5e0ef866b`. Exact source/GGML pins: transcribe.cpp `fcdf11ce393741db1bf7a84c9d3b6d74c6684866` / `ecd3d8ca0a60305f2be05597782071fdac5850eb`; official native bundle SHA-256 `6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246`, unchanged. Native build toolkit 12.9.0/upstream minimum 12.1 are recorded separately from the app-selected runtime floor 12.4.
- Both packages are separate external engine folders and include no model weights, Silero VAD, CUDA runtime DLLs, development toolchains or unrelated engines. Silero VAD remains an app-level asset and its packaging requirement is unchanged. Their CUDA import closure is `cudart64_12.dll`, `cublas64_12.dll`, `cublasLt64_12.dll`, plus Windows driver `nvcuda.dll`. Transcribe deliberately stages CPU+CUDA and omits `ggml-vulkan.dll`; upstream capability metadata remains distinct from staged backend metadata.
- Hosted versions: Windows 2022 image `20261213.394.1`, MSVC `19.38.33145.0`/toolset `14.38`, CMake `3.31.6`, Ninja `1.13.2`, CUDA Toolkit `12.4.1`, classic NVCC `12.4.131`. The PC already has CUDA 12.4 runtime DLLs and VC++ x64 runtime `14.52.37029.00`. Local native transcribe initialization returned `0` and enumerated RTX 3050 Ti SM 8.6; this is device initialization only.
- Build Examples #645 (run `52562499474`) passed app compilation, portable/ATL tests, both Vulkan builds, release ZIP verification and artifact upload. Its validation ZIP still omits the private Silero VAD asset under the existing CI policy and is not a release-ready app package. App remains C++/WTL, version `1.0.0.0`; CUDA executables are external, the three bundled engine families and model architecture remain unchanged, and explicit CUDA stays fail-closed. Actual classic `.bin` and transcribe GGUF inference on the RTX 3050 Ti is the remaining test.

## Previous continuation snapshot — superseded by current CUDA results

- Current branch HEAD is `c15fbd23a0dfc130263273396db59909107ed50f` locally and remotely. Commits `0653328e`, `25268d7f`, `48a75a2c` and `c15fbd23` are pushed. The tracked working tree contains only the four handoff-document updates; untracked `.scratch` files and the existing native bundle remain untouched.
- CUDA run #6 `52554867950`: transcribe job `162609699725` failed in the old export parser. Classic job `162609700777` compiled and linked `whisper-cli.exe` in all 191 Ninja steps, then failed in manifest generation because a one-item string path array became a scalar and `[0]` selected `C`. Run #9 `52560854240`: both jobs compiled and linked their CLIs, then failed at the same manifest check. Run #10 `52562499431`: transcribe job `162642873434` succeeded and uploaded artifact `WhisperDesktop-transcribe-cuda-x64` (ID `18165035290`, 247,614,928 bytes, SHA-256 `92b2129f2eb8213733ffcc539aee0bfcdbc47a257acb9124ed663125b422d21b`); classic job `162642873866` is still building.
- Build Examples #641–#645 have all passed both classic whisper.cpp Vulkan and transcribe.cpp GGUF Vulkan builds. Runs #644 and #645 also completed Windows x64 collection, release ZIP verification and artifact upload. Run #645 validated the manifest-array regression under hosted PowerShell 7.
- The transcribe artifact's 14 file checksums all match; its executable and five DLLs are x64 PE32+. The CUDA plugin imports the expected `cudart64_12.dll`, `cublas64_12.dll`, `cublasLt64_12.dll` and NVIDIA driver `nvcuda.dll`. The artifact has no Vulkan plugin, CUDA runtime DLLs, model weights or VAD model. Hosted versions: CUDA Toolkit 12.4.1, MSVC 19.38.33145.0/toolset 14.38, CMake 3.31.6, Ninja 1.13.2, Windows 2022 image `20261213.394.1`; the native bundle was built with CUDA 12.9.0 and declares runtime minimum 12.1; the selected runtime minimum is 12.4. Local PC prerequisites are present: VC++ redist x64 `14.52.37029.00` and the three CUDA 12.4 runtime DLLs. Native v0.6.0 CUDA initialization returned 0 and enumerated RTX 3050 Ti SM 8.6; this is device initialization only, not CLI transcription inference.
- Recent cumulative ancestry after `a4ff3b07`: `0653328e7219f2b636e3bd092894eceebf21507e` (PE export parser), `d97c94ad9b312e8dc6c43197e7aa0e735483f022` (handoff checkpoint), `25268d7fe19df412baca20c7708ba2b0a2bcadbc` (PE section-boundary hardening), and `48a75a2c13c6557c954b73693933d764790d9a4d` (explicit Vulkan-off assertion). All are ordinary fast-forward commits.
- Current tip `c15fbd23a0dfc130263273396db59909107ed50f` is the next ordinary fast-forward commit after `48a75a2c13c6557c954b73693933d764790d9a4d`.

## Previous CUDA and Vulkan checkpoint — 2026-12-29 16:54 CET (superseded by the latest continuation above)

- Source HEAD: `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89` on `test/reliability-patches`, same locally and remotely. Tracked working tree is clean at 0653328e7219f2b636e3bd092894eceebf21507e; untracked .scratch assets remain preserved and unchanged.
- CUDA run #6 `52554867950`: transcribe job `162609699725` failed in the old dumpbin export parser. Classic job `162609700777` compiled and linked `whisper-cli.exe` in all 191 Ninja steps, then failed in manifest generation because a one-item string path array became a scalar and `[0]` selected `C`. Run #9 `52560854240` on `48a75a2c` is running; run #10 `52562499431` on `c15fbd23` is pending with the typed-array fix.
- Build Examples #641 `52554867944` passed both Vulkan CLI builds. #642 `52558715828` passed classic Vulkan and is building transcribe Vulkan; #643 `52560117879` passed portable/runtime/patch-generator tests and is building classic Vulkan; #644 `52560854283` is in progress; #645 `52562499474` is in progress on current HEAD.
- Local native validation passed: 171 named exports; all required names; exact CUDA runtime closure; native v0.6.0 / commit `fcdf11c`; CUDA initialization result 0; CPU and RTX 3050 Ti SM 8.6 enumerated. `TestCudaRuntimeVersion.ps1`, `TestCudaNativeBundleContract.ps1`, `TestTranscribeCudaRuntime.ps1`, PowerShell syntax checks and `git diff --check` passed. This proves backend initialization/device enumeration only, not transcription inference.
- Next: obtain the classic CUDA job's final result, commit and push the parser correction, rerun the CUDA workflow, and inspect both resulting CUDA artifacts. Physical `.bin` and GGUF inference on the RTX 3050 Ti remains pending.

## Remote Windows CUDA build lane — historical implementation and CI record (latest status above)

Current source HEAD: `0653328e7219f2b636e3bd092894eceebf21507e` on `soul7hu/WhisperDesktop:test/reliability-patches`, published from source base `7be9ee2c6f50253c4b47a0c3a5ce89f3bf48f21b` through seven ordinary fast-forward commits. CUDA run #6 `52554867950` has transcribe job `162609699725` failed in the old export parser and classic job `162609700777` still in the CLI build step at last check. CUDA run #7 `52558715806` for current HEAD is queued behind run #6. No CUDA artifact has yet been confirmed.

Pinned source requirements:

- Classic whisper.cpp v1.9.6: `ggml-org/whisper.cpp` commit `96ec4d9823e9d0211944172da35f9f29134af990`; GGML tree `95cd75075ba54801c6e80258f78719fa594fd18c`.
- The exact official `v1.9.6` GitHub release has no binary assets; there is no exact-version prebuilt CUDA CLI to reuse. The workflow compiles the pinned source.
- transcribe.cpp v0.6.0: `handy-computer/transcribe.cpp` commit `fcdf11ce393741db1bf7a84c9d3b6d74c6684866`; GGML tree `ecd3d8ca0a60305f2be05597782071fdac5850eb`.
- Official transcribe Windows CUDA bundle: 260,549,781 bytes; SHA-256 `6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246`. Remote extraction is selective and omits `ggml-vulkan.dll`; the upstream contract's `backends=cuda,vulkan,cpu` remains distinct from the chosen `staged_backends=cpu,cuda` subset.

Build contract: classic installs the CUDA-12.4-supported MSVC 14.38 side-by-side component on the hosted VS 2022 runner, then pins CMake 3.31.6, Ninja 1.13.2 and CUDA Toolkit 12.4.1; it builds dynamic CUDA with `GGML_VULKAN=OFF`, shared CUDA runtime and SM 8.6. transcribe compiles the pinned CLI sources against the official prebuilt native DLL bundle and uses the CUDA 12.4 runtime for dependency-closure/manifest validation. Its hosted job passes `-SkipCudaDeviceProbe`; this skips physical device initialization only and is not GPU execution evidence. Expected artifacts are `WhisperDesktop-classic-whisper-cuda-x64` and `WhisperDesktop-transcribe-cuda-x64`. Neither should contain model weights, Silero VAD, CUDA runtime DLLs, Vulkan plugins or toolchains.

Local validation completed: PowerShell parsing of both builders, manifest writer, runtime module and test scripts; `Tools/TestCudaRuntimeVersion.ps1` against the existing CUDA 12.4 runtime in direct-root and toolkit-root/`bin` layouts (the latter used temporary hard links, not copies); `Tools/TestCudaNativeBundleContract.ps1`; `Tools/TestTranscribeCudaRuntime.ps1` against the preserved official bundle/runtime (native init result 0, CPU+RTX 3050 Ti device count 2); selective extraction test confirming the Vulkan plugin remains excluded; `git diff --check`; `git diff --cached --check`. No YAML parser/actionlint is installed locally. No Visual Studio, C++ tools, CUDA toolkit, source checkout, package, runtime or artifact was installed/downloaded on the user's PC; existing local assets remain untouched.

Latest hosted attempts: run #3 `52550785037` on `2fcf9fac682496397dec31411364d5b4a87db67c` passed the CUDA runtime regression. Classic job `162592252410` installed MSVC 19.38 and CUDA 12.4.1, verified the pinned source/GGML tree, found NVCC 12.4.131, and completed CUDA CMake configuration for `GGML_CUDA=ON`, `GGML_VULKAN=OFF`, dynamic backend and SM 8.6. It failed only because the workflow's CMake-cache regex falsely rejected `GGML_CUDA=ON`; no engine compile was reached. Transcribe job `162592252949` verified source/GGML identities, exact native archive SHA/size, selectively extracted only the approved CPU+CUDA files and licenses, passed runtime and NativeRoot contract tests, then failed at `cl /Bv`: PowerShell 7 treated its expected missing-source stderr diagnostic as a terminating error. No CLI compile was reached. Commit `e4f003d875e3ee3c7a028447ed3968119efa0994` replaces the fragile cache regex with key/value parsing and checks the compiler file version directly.

Run #4 `52552704479` on `e4f003d875e3ee3c7a028447ed3968119efa0994`: classic job `162598948776` and transcribe job `162598948946` checked out the pinned sources and were still in hosted MSVC 14.38 installation at last inspection. Run #5 `52553013133` on current HEAD `3442669512ae107eccf91fbc2cd9581d3c6bec01` is pending behind concurrency; this commit also removes `cl /Bv` from `build-transcribe-cuda-cli.ps1` and classic artifact evidence. The transcribe builder parses and all 12 embedded workflow PowerShell blocks parse locally. No CUDA executable, manifest or artifact exists yet.

Run #4 progress update: classic job `162598948776` has completed hosted MSVC 14.38 installation and x64 toolchain initialization and is installing CUDA Toolkit 12.4.1. Transcribe job `162598948946` has completed MSVC installation and x64 toolchain initialization and is installing only the CUDA 12.4 runtime packages. Both jobs remain active; compilation has not started.

Run #4 outcome: classic job `162598948776` passed hosted MSVC/CUDA setup, exact source/GGML verification, runtime tests, CUDA-only CMake-cache assertions and CMake configuration, then failed at `build-whisper-cuda-cli.ps1:97` because the builder expected CUDA compiler version information in `CMakeCache.txt`; CMake keeps `CMAKE_CUDA_COMPILER_VERSION` in generated `CMakeCUDACompiler.cmake` metadata (or it can be read from the selected nvcc). CLI compilation did not begin. Transcribe job `162598948946` passed hosted MSVC/runtime setup, exact source/GGML verification, exact official archive SHA/size, selective CPU+CUDA extraction, NativeRoot contract, DLL loading/version and runtime checks; it then failed the export validation after finding 100 names but not recognizing the required API symbols. The parser captured the entire export field, not just its first symbol token. No transcribe CLI compilation began.

Commit `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89` fixes both. Local validation passed: `TestCudaRuntimeVersion.ps1` against the existing CUDA 12.4 runtime (including synthetic CMake metadata and dumpbin-forwarder fixtures), `TestCudaNativeBundleContract.ps1`, and `TestTranscribeCudaRuntime.ps1` (native v0.6.0 loaded, CUDA initialization result 0, CPU+RTX 3050 Ti SM 8.6 enumerated; not inference). Both builders and the test script parse; all 12 workflow PowerShell blocks parse; `git diff --check` passes. Run #5 `52553013133` on `34426695...` is active on both hosted jobs; run #6 `52554867950` on current HEAD is pending. Build Examples #641 `52554867944` is running SDK setup.

Run #5 progress update: both hosted MSVC 14.38 installations and x64 toolchain initialization steps passed. Classic job `162604438633` is installing CUDA Toolkit 12.4.1; transcribe job `162604437968` is installing the CUDA 12.4 runtime-only packages. Both remain active; compilation has not started.

Run #5 outcome: classic job `162604438633` passed the corrected CMake cache assertions and CUDA-only configure, then failed at the old builder's CUDA version lookup in `CMakeCache.txt`; the run predates the new nvcc/generated-metadata fallback. Transcribe job `162604437968` passed pinned source/archive checks, selective CPU+CUDA staging, runtime/NativeRoot validation, DLL loading and the GPU-less probe; the `cl /Bv` problem is resolved, but the old export parser still failed to recognize required API symbols among 100 exports. Neither CLI compiled. Run #6 `52554867950` on current HEAD `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89` is now active; jobs `162609699725` (transcribe) and `162609700777` (classic) have checked out the exact app commit and are checking out the pinned sources. Build Examples #641 `52554867944` is at the classic whisper.cpp Vulkan build.

Build Examples #636 `52547945238` and #637 `52548428941` completed SUCCESS; #638 `52550785128` remains in the transcribe.cpp GGUF Vulkan build; #639 `52552704512` on `e4f003d8...` is at portable C++ regressions; #640 `52553013107` on `34426695...` is at CompressShaders. Run #637 artifact IDs and SHA-256 values are recorded in the ledger below.

First hosted CUDA run `52547945321` (run #1, commit `cd50e3b07a6df678938ccb14c9a9fd25438cf0a3`) checked out both pinned upstream sources, then failed both jobs at MSVC installation (exit code 87). The corrected `setup.exe modify` invocation with quoted path and process-level wait was verified by both jobs in second run `52548428973` (commit `f2ec08881ab2204b392cdc9f77264465cdfcd3b8`): MSVC 14.38 initialized successfully and CUDA 12.4.1/toolkit-runtime components installed. Both jobs then failed at `Tools/TestCudaRuntimeVersion.ps1:186`, before compilation, because the test expected CUDA DLLs directly under `CUDA_PATH` instead of `CUDA_PATH\bin`. The test now uses `Get-CudaRuntimeDllInventory`, the same bounded recursive inventory used by the production builders; local direct-root and toolkit-root/`bin` regression tests pass. Fix commit `2fcf9fac682496397dec31411364d5b4a87db67c` is pushed; CUDA run #3 `52550785037` is in progress on that exact SHA with both jobs installing MSVC 14.38. No CUDA CLI, new manifest or artifact has been built yet.

Build Examples runs #636 `52547945238` (job `162582454611`) and #637 `52548428941` (job `162584094301`) both completed SUCCESS: app/examples, runtime/manifest PowerShell tests, package verification and both Vulkan CLI builds passed. Run #637 artifacts: `WhisperDesktop-x64` ID `18158075486` (37,773,527 bytes; SHA-256 `602dcf0bcaa558904aa6078652e728ae3b524b03bc6fa1b71e7a5aedc5c27098`); `main-x64` ID `18157502729` (502,156 bytes; SHA-256 `152eb438a47e057f576d478e50445b41ef267da5560dce7f8fec71af4200fa53`); `WhisperDesktop-release-x64` ID `18156333659` (37,928,802 bytes; SHA-256 `564b0e89308822fa29413966f9da9a1ae40a46ed748aea839bf72905b3e21f5f`). The release-validation ZIP contains the app, engines manifest and Vulkan CLIs, while its verifier excludes CUDA payloads, models and CrispASR. It intentionally omits private Silero VAD under the existing CI no-model-download policy, so it is not release-ready. Both runs reported two non-fatal MSVC C4456 shadow warnings in `CudaRuntimeResolver.h` lines 995-996. Build Examples run #638 `52550785128` is still running ATL module tests.

Hosted build success must be established from individual job logs and independently inspected artifacts. A hosted Windows runner has no guaranteed NVIDIA GPU, so successful compilation, PE/import validation, `--help` and manifests do not prove GPU execution. Final acceptance requires real classic GGML `.bin` CUDA inference and transcribe.cpp GGUF CUDA inference on the RTX 3050 Ti. Explicit CUDA must remain fail-closed without silent CPU/Vulkan fallback.

## Historical pre-remote-build testing snapshot — 2026-12-29

Last reconciled before the remote build workflow: authoritative GitHub/local branch HEAD `7be9ee2c6f50253c4b47a0c3a5ce89f3bf48f21b`; external CUDA discovery and local manifest/runtime hardening were present; CUDA inference remained unaccepted.
Repository: soul7hu/WhisperDesktop
Branch: test/reliability-patches
The pre-sync local HEAD `42b3b753b46700acbc5240f8eeae5de8bb3b066d` is the exact ancestor of the GitHub branch tip (`21 ahead, 0 behind`). Local branch was fast-forwarded to `7be9ee2c6f50253c4b47a0c3a5ce89f3bf48f21b` without reset/rebase. Original Patch 155 is retained in `.scratch\patch155-manifest-builder-atomic.patch` and `stash@{0}`; current implementation and documentation edits are uncommitted. No workflow was triggered during this continuation. No CI artifacts or packages were downloaded locally.

## User-confirmed CUDA deployment rule

Do not bundle CUDA executables, `ggml-cuda.dll`, GGML/transcribe native companion DLLs, or CUDA runtime DLLs into WhisperDesktop or its release ZIP. They remain external user-selected/detected inputs. The build workflow no longer stages optional CUDA payloads into the app; the ZIP verifier rejects CUDA directories/manifests, GGML/transcribe DLLs and CUDA runtime/driver DLLs. This deployment rule does not remove either CUDA variant from the five-variant product target.

## Latest source-only implementation

- `c43921ca15ef2af6c2f69a49d0fc8a7283797449`: shared exact NativeRoot DLL-set validator, invoked by the offline transcribe CUDA CLI builder and official-prebuilt manifest writer. It rejects unexpected DLL basenames, nested DLLs and reparse points. Added negative tests for the expected set, unexpected helper DLL, nested Vulkan plugin and missing required DLL.
- `276354aed6239ad2525f25628640ed7e711c3296`: removed CUDA executable/plugin/companion DLL staging into app package and removed optional CUDA ZIP payload handling.
- `88b23faa17b739a8d01095e3def2fa6617bb7810`: corrected release ZIP entry path normalization.
- `5ccc9b44d58134bcf476a06149ef67384f8ca156`: release ZIP now rejects all GGML/transcribe native DLLs and CUDA payload directories; `c16f789` extends the denylist to cuDNN, cuFFT, cuRAND, cuSOLVER, cuSPARSE, NPP, NVRTC, NVJitLink, NVTX, NVJPEG, NVBLAS and related CUDA DLL families.

## External CUDA engine-root integration — source implementation present, acceptance pending

Commits `29098a58` through `de0bd4d3` add separate external engine-root settings, classic/transcribe CUDA engine identities, locator routing, job/readiness probe routing, options UI folder selection and portable discovery tests. Local hardening now wires both roots into GUI and headless configuration, rejects reparse-point engine/runtime roots and executable/manifest files, uses bounded recursive runtime inventory, and avoids hashing unrelated engines for explicit CUDA selections. Both execution hosts validate the sidecar and exact dependency closure. Source implementation is traced; C++/ATL tests are added but not executable locally.

## Workflow safety

Intermediate commits without `[skip ci]` unintentionally triggered seven Build Examples runs: `52480974694`, `52481038061`, `52481173345`, `52481238847`, `52481266492`, `52481371804`, and `52481456941`. The first three failed app compilation while CUDA identity mappings were being corrected; the next two compiled the app but failed portable tests on stale expectations. Runs `52481371804` (SHA `78899b3b`) and `52481456941` (SHA `de0bd4d3`) passed the full job, including app build, portable tests, PowerShell tests, ATL, Vulkan smoke tests and packaging. These validate the discovery integration through `de0bd4d3`, not the later manifest-builder commit `7be9ee2` or local edits. The runner restored WebView2/NuGet/ONNX SDK dependencies; no Silero model was downloaded. No workflow was triggered during this continuation; no run exists for `7be9ee2`. Do not dispatch Build Examples or Reliability: the former restores dependencies and the latter retains a Silero VAD download path.

| Build Examples run | Exact commit | Outcome |
|---|---|---|
| `52480974694` | `29098a58d0d16a94f76d7552cb5c386a02dd6ccf` | App compile failed during initial CUDA identity integration |
| `52481038061` | `bc92d9cfcde4f67ef93d8d6eeeecc383c9473270` | App compile failed during external-root routing integration |
| `52481173345` | `ec8f92ef4f0f91c04a68fdfbb8df342d9e35a6f7` | App compile failed during settings integration |
| `52481238847` | `e1211b18d92d1cb86bec4dbd41db1b89022fd9d2` | App compiled; portable regression tests failed |
| `52481266492` | `e688cada4c6a845489774b4c0617b5c062cfa77a` | App compiled; portable regression tests failed |
| `52481371804` | `78899b3b94f1f1a87d445c835a4ddf502526e3c6` | Full Build Examples job passed |
| `52481456941` | `de0bd4d364e23c169783e5f5f83172ca054e091f` | Full Build Examples job passed |

The authoritative current commit `7be9ee2c6f50253c4b47a0c3a5ce89f3bf48f21b` has no associated push workflow run. The local uncommitted changes have not been published or tested by CI.

## CUDA acceptance remains pending

- `Tools/TestTranscribeCudaRuntime.ps1` was executed locally against the existing NativeRoot and CUDA 12.4 folder. It validated the five pinned native DLL hashes, the full current native DLL import closure, and the runtime allowlist; loaded `transcribe.dll` v0.6.0 / commit `fcdf11c`; initialized CUDA successfully (`0`); loaded `ggml-cuda.dll`; and enumerated CPU plus RTX 3050 Ti (SM 8.6, 4095 MiB). This is backend initialization/device enumeration, not GGUF inference.
- Classic whisper.cpp CUDA/GGML `.bin` has no accepted exact-source executable/inference result.
- transcribe.cpp CUDA/GGUF has no accepted exact-source CLI/inference result.
- Passed locally after reconciliation: `Tools/TestCudaRuntimeVersion.ps1` both without RuntimeRoot and with the existing CUDA 12.4 folder; `Tools/TestCudaNativeBundleContract.ps1` including expected-set and three negative fixtures; bounded recursive runtime inventory tests (nested Toolkit `bin`, duplicate basenames, junction skip and depth rejection); actual no-overwrite `File.Move` fixture; builder/writer/GUI/headless/readiness/host source-wiring assertions; PowerShell parser checks for both builders, writer, runtime module and test scripts; and `git diff --check`.
- Not run: native C++ compilation, portable C++ executable, ATL executable, either CUDA CLI build, real manifest generation from a built CLI, CLI `--help`, or GGUF/classic `.bin` inference. No MSVC/ATL, CMake, Clang, GCC or NVCC toolchain is installed, and exact pinned whisper.cpp v1.9.6 / transcribe.cpp v0.6.0 source checkouts are absent. No dependencies were installed or downloaded.
- Workspace cleanup removed 88 obsolete Patch 137–156 scratch snapshots/reports/diffs, two superseded untracked patch helper scripts, and `scripts/__pycache__`. The tracked `.scratch/port_fix.py` and `.scratch/strip_ws.py` project helpers were preserved. Patch 158 is the current recovery patch; the approved transcribe CUDA archive and extracted native bundle remain untouched. No model files were deleted; the preserved NativeRoot contains no model weights.
- The five approved variants remain Built-in Whisper/DirectCompute; classic whisper.cpp Vulkan/GGML; transcribe.cpp Vulkan/GGUF; classic whisper.cpp CUDA/GGML; transcribe.cpp CUDA/GGUF. AutoVulkan is a selection policy, not another variant.

## Historical Patch 152 testing snapshot (superseded by this current summary)

## Metered-connection and local-asset policy

No network downloads or dependency restores are allowed. Do not download models, runtime DLLs, CUDA Toolkit, engine bundles, source trees, CI artifacts or dependencies. Preserve all existing assets and scratch worktrees. Build Examples restores WebView2/NuGet dependencies; Reliability still contains the Silero VAD download path. Neither workflow was triggered or manually dispatched.

## Existing transcribe.cpp CUDA bundle — local verification

- Archive: `.scratch\transcribe-native-0.6.0-windows-x86_64-cuda.tar.gz`; 260,549,781 bytes; SHA-256 `6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246`. Existing extracted directory: `.scratch\transcribe-cuda-native\transcribe-native-windows-x86_64-cuda`.
- Rechecked extracted DLL sizes: `transcribe.dll` 2,636,288; `ggml.dll` 61,952; `ggml-base.dll` 712,192; `ggml-cpu.dll` 862,208; `ggml-cuda.dll` 261,259,264 bytes. Pinned native DLL SHA-256 values: `transcribe.dll` `d9234957f00818c099453f0eb900de385fd12a236349ec602755703cbc82c50a`; `ggml.dll` `83dd7e54f74daba793064e72e16773006fc6cdd06cdf65b722e92b5eac4b5583`; `ggml-base.dll` `d8f06a0a82bd0f899d42876c54aca52e1d794bb22bea2850e9d571c275313889`; `ggml-cpu.dll` `a0fabf134cb7d755534ae552f8cebd113c0f7a2947d8e5721e43db0b74eea09f`; `ggml-cuda.dll` `e2ec487def48f15f1993c8a562efdf588455f7f66a118538859949b5e0ef866b`. The archive also contains `ggml-vulkan.dll` (43,355,648 bytes), deliberately excluded from the selected CPU+CUDA extraction.
- Using the existing CUDA 12.4 runtime: native DLL reports v0.6.0 / commit `fcdf11c`; `transcribe_init_backends_default()` succeeds; device count is 2 (CPU plus RTX 3050 Ti, SM 8.6, 4095 MiB). Runtime closure is exactly `cudart64_12.dll`, `cublas64_12.dll`, `cublasLt64_12.dll`; no unresolved/ambiguous dependencies. Existing runtime versions: cudart 12.4.0, cuBLAS/cuBLASLt 12.4.5. This is device-initialization evidence, not inference.
- Existing Persian inference inputs were rechecked read-only: `C:\Users\HU\Desktop\Models\whisper-large-v3-turbo-persian-Q8_0.gguf` exists (886,381,920 bytes), and the Persian test MP4 exists (111,296,884 bytes) at `C:\Users\HU\Desktop\Movie\نپوویپیان - نسخه 2 1 0 با قابلیت مدیریت کاربران و حجم مصرفی\نپوویپیان - نسخه ۲.۱.۰ با قابلیت مدیریت کاربران و حجم مصرفی.mp4`. Reuse these exact files; do not download replacements.

## Patch 153 — offline official-release provenance (uncommitted)

- Seven-path exact-base replay from Patch 152 `39348e1` passed apply/check and byte parity. SHA-256 `fc7fdbd7b39b81efcb6f062d3ae4c7732e670a067b125e689bfca9fc317f0007`.
- C++ resolver and Build Examples/release-ZIP/Reliability validators enforce v5 official transcribe.cpp v0.6.0 provenance, dynamic `ggml-cuda.dll` mode, exact architecture list `75;80;86;89;90`, and v4 rejection of all v5-only fields. Reliability now checks required `dynamic_dlls`, `runtime_closure`, runtime allowlist/closure relationships and companion reparse points.
- Manifest writer validates exact archive/source/GGML/contract/DLL/runtime provenance and uses `FileMode.CreateNew` to prevent manifest overwrite races. CLI builder no longer extracts over the existing selected native folder; it verifies existing hashes, rejects reparse-point inputs/existing outputs, builds separately and rolls back a newly created CLI if build-info publication fails. The download-based CLI workflow is deleted.

## Patch 154 — classic CUDA completed-workspace cleanup (uncommitted)

- Three-path replay from the exact post-Patch-153 tree passed apply/check and byte parity. SHA-256 `8a4e16d5a48c488b36bea6cbf8ce410b322a2e9bf59bc87526e5c3cec053dd02`.
- Fixed a confirmed leak: classic `CudaExecutionHost` did not release its chunk workspace/lease after successful transcript publication. `completeWrittenOutput` now performs cleanup only after successful output; failed output retains checkpoints for resume. ATL coverage checks success cleanup, failed-output retention and resume. Reliability has a separate Patch 154 replay guard.

- Static source audit found no other verified CUDA routing/device-map or shared output regression: the Vulkan-named output wrapper forwards to engine-neutral `Backend::Cuda`; GGUF CUDA maps by UUID/ordinal; classic CUDA fingerprints device identity; shared cancellation/HRESULT, VAD/audio verification, repeat/missing-segment, review/audit and AutoVulkan policy paths remain intact.

## Local checks and limitations

- Passed: `Tools/TestCudaRuntimeVersion.ps1`; PowerShell parsers for `build-transcribe-cuda-cli.ps1` and `WriteCudaBackendManifest.ps1`; PowerShell block parsing for the changed Build Examples/Reliability sections; patch-generator mixed-line-ending/EOF regression; Patch 88 repair guard; `git diff --check`; Patch 153 and Patch 154 exact replay/parity; archive and five native DLL hashes; CUDA initialization and dependency closure.
- Offline discovery searched C:, D:, E: and F: plus Documents/Ai, Documents/ChatGpt, Downloads, Desktop, OneDrive, AppData, Program Files, ProgramData caches, D:\Library, D:\Programs, tools/SDK roots and scratch worktrees. No exact transcribe.cpp v0.6.0 or whisper.cpp v1.9.6 source checkout/archive, matching CUDA CLI/import library or exact upstream commit object was found. No MSVC/ATL, Clang, GCC/MinGW, CMake, Ninja, NVCC or VS Build Tools; no WSL distro, Docker or Podman. Handy's additional transcribe DLL is a different Vulkan-only build; local WhisperDesktop executables are Vulkan-only.
- Not executed: C++ compile, ATL executable, CLI build/`--help`, GGUF inference or classic `.bin` CUDA inference. The local transcribe native bundle successfully initializes CUDA 12.4 and enumerates RTX 3050 Ti, but this is not inference. Both CUDA hosts remain fail-closed.

## Remaining CUDA blockers

- Genuine transcribe.cpp GGUF CUDA inference requires exact pinned v0.6.0 source and an already-installed compatible compiler; exhaustive offline search found neither. Do not download either.
- Classic whisper.cpp CUDA requires exact pinned v1.9.6 source or a matching ABI-proven artifact; neither is present. Reject b5907/b5454 and the unrelated llama.cpp plugin.
- Reuse the user's existing Persian GGUF model and MP4 once prerequisites are available. Built-in/Vulkan 92C acceptance is separate and does not satisfy CUDA acceptance.

## Historical Patch 149 status (superseded by this current summary)

## Patch 137 — local implementation and validation ledger

## Patch 140 — portable CI regression corrections (published)

- Commit: `38ff1ac5d951c84c404f75958cc6c2c310c047ca`; parent: Patch 139 `4f3d6ccfc29e9d30253b7684fbbdf81e17ccfdaa`. Ordinary fast-forward push succeeded; remote HEAD was queried and matched local HEAD.
- Scope: `Tools/PortableTests/ManagementLayerTests.cpp` now expects CUDA headless configuration to keep `useVulkan=false` and uses `echo stderr-line>&2` to avoid a whitespace-sensitive stderr fixture. `.github/workflows/reliability-test.yml` includes a Patch 140 manifest/replay guard; `patches/140-portable-ci-regressions.patch` is the two-file manifest.
- The first proposed parser change was not retained. Exact pinned transcribe.cpp v0.6.0 `examples/cli/asr.cpp` `run_asr_batch` emits `batch_header` with numeric `load_ms` before per-file rows; the existing GGUF parser's header/result protocol was correct. No parser code changed.
- Patch 140 clean replay from Patch 139: two paths, zero byte mismatches; generated patch SHA-256 `e5c8d6b5a835c495aee393694c123bb913ce906c651ddf0ba63592b5d6760c32`. PowerShell replay block parser reported zero syntax errors.
- Local checks passed: `python scripts/test_generate_patch_from_worktree.py`; `python scripts/test_patch88_repair_guard.py`; `Tools/TestCudaRuntimeVersion.ps1`; source/workflow whitespace check with repository CRLF handling. The patch manifest itself intentionally contains unified-diff context lines and is not included in the source-file whitespace check.
- Build Examples #616, run `52439715315`, job `162219469410`, completed with failure after steps 1–11 passed, including exact-SHA checkout, no-Silero policy gate, ComputeShaders, CompressShaders and full application MSVC build. The portable engine-manifest test failed on stale assertions at lines 336/338; Patch 141 corrects them. The portable management-layer tests passed. Later PowerShell, patch-generator, ATL and Vulkan engine steps were skipped.
- Upstream watch #220, run `52439715350`, completed successfully on the same SHA with zero source-check failures. Its report artifact ID is `18108989753` (SHA-256 `40abff0f25275dae0fa24151bb7e6b82b2450cda73e8be0a736fd2b336ffa850`). Two review-only candidates: whisper.cpp mainline 305 commits beyond pinned v1.9.6 with 296 code-path changes, and Silero VAD v6.3 beyond pinned v6.2.1. No upstream change was adopted and no VAD model was downloaded.
- Patch 139's prior portable failure: job `162213719568` in Build Examples #615/run `52437990294`; stale CUDA `useVulkan=true` expectation and whitespace-sensitive stderr command. Patch 140 addresses both. MSVC application build had passed in #615.
- Patch 141 — commit `011b35923cadf05df5d16bd55681eed7a3170e39`; parent Patch 140 `38ff1ac5d951c84c404f75958cc6c2c310c047ca`. Updates `EngineManifestTests.cpp` so both Windows CUDA variants require `Availability::Bundled`, `Status::RuntimeUnknown`, and `!ready()` while runtime evidence is unknown. This matches `EngineBinaryIdentity::resolve` and preserves fail-closed behavior. Two-path clean replay passed with zero mismatches; PowerShell replay-block parse passed. Patch SHA-256 `1872e1f97416004f4c047ae6d2f291ba0ace85139d7c08a0596c5bfb97053664`.
- Patch 142 — commit `2fac18f50c26f607b23693aeec53d2b373fb8672`; parent Patch 141. Adds `Tools/PortableTests/EngineManifestTests.cpp` to both Reliability `paths-ignore` lists so portable-test-only changes are covered by Build Examples without invoking the VAD-downloading Reliability workflow. One-path clean replay passed, zero mismatches; PowerShell block parse passed. Patch SHA-256 `5a4ff888f11381327c302486835eb3ce16d7e55b50a142e86378efd8af708cf1`.
- Patch 143 — commit `9643ab3601d8c72455bc13fbc0282b02c5c01d14`; parent Patch 142. Adds Patch 142 and Patch 143 manifest files themselves to both Reliability `paths-ignore` lists. One-path clean replay passed, zero mismatches; PowerShell block parse passed. Patch SHA-256 `d7fef0314b55b6b6a07bb546dbbf5b8062a1370b4ec30f0f9a2858882b4aefbc`. Latest push produced Build Examples #619 and upstream watch #223; no Reliability run was created for exact SHA `9643ab3`.
- Patch 144 — commit `cd9d938244c3fb2bc73fddece9338714b2a86a18`; parent Patch 143. Adds `VulkanOutputReview.h` to `Tools/AtlModuleTests/AtlModuleTests.cpp`, defining the compatibility alias and exposing `Cue`, `Services`, `Request` and `run` from `TranscriptionReviewPipeline`. Patch 144 clean replay: 2 paths, zero mismatches; PowerShell replay-block parse passed; local patch-generator, Patch 88 guard and CUDA PE/runtime tests passed. Patch SHA-256 `363a6f27c2f72be5f406f382ebe01d8c2af17e3991ca2c7048b6c12af870f1ab`.
- Patch 145 — commit `36c8656a6664e1f8458f330c712e5b14debd7d8b`; parent Patch 144. Adds `paths-ignore: '**'` to Reliability's push and pull-request triggers, making the VAD-downloading workflow automatic-trigger-inert under the no-VAD rule. Build Examples remains the automatic no-VAD validation workflow. Patch 145 clean replay passed one path with zero mismatches; PowerShell replay-block parser, patch-generator test and Patch 88 guard passed. Patch SHA-256 `852b3774b1c1357aecc946dd8f06e14bd26e7de55707b8f562cee725d252eece`.
- Patch 146 — commit `5e788bfca3d3e1a4093d9563db14de6708044329`; parent Patch 145. Adds `runCuda(const EngineInvocation&)` to the headless ATL `EngineServices` mock, matching the required `IEngineJobServices` interface. Patch 146 clean replay: 2 paths, zero mismatches; PowerShell replay-block parser, patch-generator test, Patch 88 guard and CUDA PE/runtime tests passed. Patch SHA-256 `70206279194859ad39bb07b2ac06a76bb1a2e770d00fa7a5c92a9ddc0a904ecc`.
- Patch 147 — commit `4aca8d14be52b35b744e24502e77b399dcabeadf`; parent Patch 146. Adds `.py`, `.ps1` and `.psm1` to the Reliability patch source audit extension list. This fixes the #994/#995 audit false negatives: those script paths are in `patches/expected-files.txt`, but the source filter previously omitted them. Local coverage check: 219 manifest paths, zero unsupported. Patch 147 clean replay: 1 path, zero mismatches; PowerShell block parser, patch-generator test and Patch 88 guard passed. Patch SHA-256 `3c4d2a0e8e62fdeeef2a59d78a39c2b40b8fcd9bc62cda473745868649c31b80`.
- Patch 148 — commit `a1206f7a6961fa1a2679134095190a9156aaa2df`; parent Patch 147. Adds `runCuda(const EngineInvocation&)` to the second ATL `EngineServices` mock and updates the `TranscriptionJobExecutionServicesFactory::create` call to supply both `CudaExecutionHost::Session` and `TranscribeCudaExecutionHost::Session`. This resolves the remaining ATL compile errors exposed by Build Examples #622. Patch 148 clean replay: 2 paths, zero mismatches; PowerShell replay-block parse, patch-generator, Patch 88 guard and CUDA PE/runtime tests passed. Patch SHA-256 `0db1488845d194cb27e61466c4dde6664eeb55adf91fd95eac4549ff2ee79ff7`.
- Patch 149 — commit `2e0cb6203c47536760cd2596b58a613408130801`; parent Patch 148. Aligns remaining ATL tests with current APIs: removes the invalid `classicCuda` member from `VulkanChunkRunner::Request` tests; replaces removed `requestsVulkan` with `requestsExternalEngine`; expects all four family/backend probes including both CUDA variants; supplies both CUDA sessions to `EngineJobExecutionServicesAdapter` tests; updates CUDA manifest fixtures/calls for the current validator outputs, required runtime allowlist/dynamic dependency/runtime closure fields, and exact classic/transcribe `BuildSpec`. Patch 149 clean replay: 2 paths, zero mismatches; PowerShell replay-block parser, patch-generator, Patch 88 guard and CUDA PE/runtime tests passed. Patch SHA-256 `540bf1387472a22562eebcca8379a0acb555a5a2419c1a9868eab8f190834404`.
- Build Examples #617–#624 (runs `52440253540`, `52440418082`, `52440519262`, `52440908568`, `52441190306`, `52441403588`, `52441617772`, `52441878047`) passed no-Silero gate, app build, portable tests, PowerShell and patch-generator tests but failed ATL sequentially: missing `VulkanOutputReview.h` (Patch 144), missing `runCuda()` in first mock (Patch 146), missing `runCuda()`/CUDA sessions in second mock/factory (Patch 148), then stale API uses in the ATL test suite (Patch 149). Build Examples #625 (run `52442856767`, SHA `2e0cb62`) is running; inspect ATL and Vulkan-engine steps when reached. No Reliability run was created for Patch 145–149.
- CI safety incident: Reliability #994 (run `52440253308`) and #995 (run `52440418108`) were unintentionally triggered by incomplete path exclusions. #994 failed at Linux sanitizer compile (`CudaRuntimeResolver.h` includes Windows-only `windows.h`) and Windows source patch-set reproduction. #995 failed at the same source patch-set reproduction step. Silero download step 17 was skipped in both runs; no VAD was downloaded. Patch 145 prevents all automatic Reliability push/PR runs; Patch 149 push created Build Examples #625 and upstream watch #229 only, no Reliability run.

- Implemented in the working tree: dedicated classic `.bin` CUDA and transcribe.cpp GGUF CUDA hosts; engine-neutral output/review pipeline; CUDA runtime manifest v4 with exact engine/GGML identity, executable/plugin/companion DLL hashes, per-build minimum runtime and compute architecture 8.6; build provenance checks against pinned Git/CMake source and CUDA build settings; memory-mapped large PE inspection; x64/DLL checks; CUDA device UUID/PCI/compute fingerprint; explicit runtime-DLL allowlist and selective staging; classic CUDA chunk/resume identity; five-variant headless/queue/UI wiring.
- Historical assessment at this snapshot: the official transcribe workflow used CUDA 12.9.0 as its build toolkit and did not publish the required CLI. The current hosted workflow builds `transcribe-cli.exe` from the exact pinned source and reuses the official native bundle unchanged. That bundle declares upstream runtime minimum 12.1; the application manifest selects runtime floor 12.4, and native initialization on the existing 12.4 runtime passed. Build-toolkit provenance is distinct from runtime compatibility.
- The user's llama.cpp `ggml-cuda.dll` and GGML companion DLLs are not accepted as Whisper/transcribe plugins or companion libraries unless their exact pinned build identity and hashes match. The resolver rejects unmanifested GGML DLLs found in the selected runtime folder.
- Passed locally on 2026-12-29: patch-generator mixed-line-ending/EOF regression; Patch 88 repair guard; CUDA runtime version tests; PowerShell parsing of `WriteCudaBackendManifest.ps1`, `CudaRuntimeVersion.psm1`, `HeadlessSmokeTest.ps1`, `HeadlessCancellationSmokeTest.ps1` and `TestCudaRuntimeVersion.ps1`; `git -c core.whitespace=cr-at-eol diff --check`; clean Patch 137 replay and exact byte parity across all 76 manifest paths in both the Windows checkout and CI-style LF checkout. All 61 source-extension paths in the Patch 137 manifest are covered by `patches/expected-files.txt`.
- The PowerShell scanner read-only inspected the existing runtime DLLs: `cudart64_12.dll` 12.4.0, `cublas64_12.dll` 12.4.5 and `cublasLt64_12.dll` 12.4.5. It also inspected the 798,257,152-byte llama.cpp `ggml-cuda.dll` as x64 PE and enumerated 16 static/delay imports without loading it. This does not establish plugin ABI compatibility.
- Source review found and fixed: (1) C++ import/delay-import table terminators now require every descriptor field to be zero; (2) PowerShell PE scanning now bounds the entire declared import directory against section/file-backed bytes; (3) shared output coordination validates chunk/process/exit/parser failures before the SubRipWords built-in fallback. ATL assertions cover failed HRESULTs, `S_FALSE`, nonzero exit, cancellation precedence and valid fallback, but native tests are not yet executed.
- PowerShell PE scanning also bounds each ASCII-Z DLL import name to the containing section's raw bytes. `Tools/TestCudaRuntimeVersion.ps1` now creates a synthetic x64 PE whose NUL terminator is only in an overlay and verifies the scanner rejects it; the valid in-section fixture is accepted. This script is included in the Patch 137 Reliability replay step and downloads nothing.
- Aligned PowerShell PE policy with C++: import names reject control/DEL/non-ASCII bytes, path/drive/semicolon characters and non-`.dll` basenames; static and delay-import directories share the 16 MiB and 4096-descriptor limits. The no-download synthetic suite now rejects control-byte, semicolon and oversized static/delay fixtures; it passed locally.
- Centralized `Test-CudaSafeDllName` and applied it to manifest runtime, dynamic and engine-companion allowlist inputs as well as PE imports. Direct valid/invalid basename tests pass.
- Final Patch 137 replay evidence at base `c98f7bb57052909731fea1da85a5006120d5fcb2`: manifest has 76 unique paths (61 source paths, zero `expected-files.txt` gaps). Applied with the Reliability workflow's `core.autocrlf=false`/`core.whitespace=cr-at-eol` settings; byte parity passed for all 76 paths with zero mismatches. Current generated patch byte counts and SHA-256 values are kept in `.scratch/patch137-report.json` and `.scratch/patch137-report-ci.json`, which are regenerated after documentation changes.
- ATL now includes a matching C++ PE import-name boundary fixture, called alongside the 600 MB sparse-PE mapping test; valid in-section import is accepted and overlay-only NUL is rejected. It is source-added but unexecuted pending MSVC/ATL availability.
- GGUF CUDA device mapping was rechecked: the UI value is a CUDA ordinal, matched to the transcribe.cpp global device index by UUID; `--device` receives the global index. Fixed UUID validation to accept upstream `GPU-` prefixes while still requiring 32 nonzero hex digits. The ATL device-registry fixture includes CPU index 0, CUDA index 1, a valid UUID, `load_ms`, and result `text`.
- Fixed the ATL malformed-untimed test header to include the required numeric `load_ms` field before testing missing segment timestamps. Preserved device-registry diagnostics by appending audio-preparation notes instead of replacing earlier notes.
- Fixed shared-result type mismatches in both CUDA hosts: classic whisper.cpp's deque and transcribe.cpp's string diagnostics are now appended to the `ExecutionResult` diagnostic deque through type-correct helper overloads; ATL coverage checks ordered retention and empty-input handling. Native compilation remains pending.
- Added portable dispatch assertions that both CUDA variants remain Unsupported and never invoke built-in fallback or reopen audio even with `allowBuiltinFallback=true`; the runtime fallback remains restricted to Vulkan. These C++ assertions are present but not executable in the current workspace because no C++ toolchain is installed.
- Known progress limitation: pinned transcribe.cpp batch JSONL provides a header before decoding and a result after decoding, with no incremental decode records. The wrapper reports phase changes but remains near 10% during inference, then jumps to 95–99%; cancellation is still supported. Do not fake time-based progress.
- Existing local WhisperDesktop packages contain only Vulkan `whisper-cli.exe` and `transcribe-cli.exe`; no CUDA executable was found in Documents\Ai, Documents\ChatGpt, Downloads, Desktop, OneDrive, AppData\Local\Programs, ProgramData, C:\tools, C:\src or D:. No model/runtime was downloaded, no CUDA plugin was loaded, and no CI was triggered.
- Historical official-artifact audit: the pinned whisper.cpp v1.9.6 release has no assets; the b5907/b5454 x64 nightlies do not match the pinned commit/tree and remain rejected. The official transcribe.cpp v0.6.0 archive is a native DLL bundle rather than a CLI, but the current workflow reuses it unchanged and builds the exact pinned `transcribe-cli.exe`. Its CUDA 12.9.0 build-toolkit provenance is separate from the upstream runtime minimum 12.1 and the selected application runtime floor 12.4.
- Native MSVC/ATL compilation remains unverified because no `cl`, MSBuild, CMake, Clang, GCC, NVCC, Ninja, `devenv` or `vswhere` was found under PATH, Program Files, ProgramData or user-local program roots; Visual Studio/CUDA registry roots are absent. WSL has no installed distribution; Docker/Podman are unavailable. Real classic `.bin` CUDA and transcribe.cpp GGUF CUDA inference remain unverified; both hosts remain fail-closed.

## 2026-12-29 follow-up reconciliation — live branch and exact plugin provenance

- Reconciled local and remote refs: both `test/reliability-patches` tips equal `4c65d5ed47f81d02eb108a6611d000739aa1395e`, with ancestry `4c65d5e` → Patch 137 `b565a71` → `c98f7bb`. The two commits are already published; the tracked worktree is clean and existing `.scratch` artifacts are preserved.
- The existing CUDA 12.4 runtime folder passed `Tools/TestCudaRuntimeVersion.ps1 -RuntimeRoot C:\Users\HU\Documents\Ai\llama-b13717-bin-win-cuda-12.4-x64`. The local llama.cpp plugin's source identity is now verified: build commit `e7f360d90a42e0fc26b1e0b539f67c044a0a7a71`, GGML subtree `94400f9c30c117c058858fd2292733a0a3c36878`. This differs from pinned whisper.cpp GGML tree `95cd75075ba54801c6e80258f78719fa594fd18c` and pinned transcribe.cpp GGML tree `ecd3d8ca0a60305f2be05597782071fdac5850eb`; reject the local plugin for both engines. It was not loaded.
- Verified the pinned transcribe.cpp v0.6.0 `examples/cli/asr.cpp` `run_asr_batch` implementation emits a `batch_header` with `load_ms` before per-file rows. The existing GGUF Vulkan and CUDA parsers' header/result contract is correct. The contrary initial hypothesis came from inspecting `main.cpp` alone; no parser or test change was retained.
- Both official x64 CUDA 12.4 whisper nightlies (b5907 and b5454) are rejected because their source commits/GGML trees differ from the pinned v1.9.6 commit/tree. The official transcribe.cpp v0.6.0 Windows CUDA native archive is 260,549,781 bytes, SHA-256 `6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246`; its workflow uses CUDA 12.9.0, excludes runtime DLLs and disables examples, so it is not the required CLI. Neither artifact was downloaded.
- The absence of a full Toolkit is not itself a runtime execution blocker: the local 12.4 runtime can execute compatible prebuilt CUDA applications. The unresolved blockers are exact pinned-source/ABI-compatible CLI/plugin artifacts and an already-installed native build environment. No CUDA Toolkit/runtime/model download, VAD upload or CI trigger occurred; Reliability still downloads Silero VAD.

## Latest CI evidence

## Latest reconciliation — 2026-12-28 92C headless execution and acceptance-preparation closeout

### Exact-SHA CI evidence

- Current HEAD c9d185bc7aeafd28ed987a6eb9c39c3adbbce408: Reliability #937 (52279166941) and Build Examples #557 (52279166924) both passed.
  - Reliability Windows job 161674853054: 33/33 steps passed.
  - Reliability portable ASan/UBSan job 161674853534: 15/15 steps passed.
  - Build Examples job 161674852900: 21/21 applicable steps passed; classic whisper.cpp Vulkan, transcribe.cpp GGUF Vulkan, package verification and release artifact upload all succeeded.
  - The Reliability log confirms generated Patch 125 replay, Patch 128 replay and parity, Patch 131 replay, exact source parity, headless smoke script syntax, three-engine UI contract, ATL/Stage 3 Windows file/journal tests, DTW tests, ONNX Runtime 1.32.0 and Silero VAD v6.2.1 hash verification.
- Saved-settings migration source a8930f2eb0ac97ab44919828a23f754b7fc6ac7d: Reliability #935 (52278332402) + Build Examples #555 (52278332442) passed. Portable ASan/UBSan 15/15; Windows 33/33; Build Examples 21/21 applicable steps.
- Corrected smoke harness source e3cbf3aa9d7f8ac373e659c099e593ba3d718737: Reliability #934 (52277999482) + Build Examples #554 (52277999402) passed. Reliability portable 15/15 and Windows 33/33; Build Examples 21/21 applicable steps.
- Previous exact-SHA pairs also passed: #931/#551 on fd54fb2, #930/#550 on fe7cf12, #929/#549 on fa9f033, #928/#548 on 19c6209, and #927/#547 on 0bdbb4f.

### Failures and root causes retained

- Reliability #925 on ca422aaa failed because the cancellation harness used File.ReadAllText on redirected stdout while the child process still held the file open. The follow-up changed the reader to shared FileStream access and a supported StreamReader construction; the current local synthetic CTRL+BREAK fixture exercises that shared-read path.
- Reliability #932 on 93e0995 failed because the first CRLF timestamp regex repair inserted a literal newline into the PowerShell string. Reliability #933 on a889efd failed because the attempted correction left a duplicated trailing script block. e3cbf3a fixed both; #934/#554 passed.
- Reliability #936 on 7aaa036 failed because PowerShell parsed $i: as an invalid scoped variable in the UI contract error string. c9d185b changed it to ${i}:; #937/#557 passed.
- Build Examples #552, #553 and #556 passed on their respective SHAs. The failed intermediate Reliability commits are superseded and are not accepted as passing.

### Implementation decisions and replay integrity

- HeadlessSavedPreferences now uses UINT32_MAX for missing current and remembered engine choices. HeadlessCommandLineHost uses the same missing-value sentinel when lastWhisperEngineChoice is absent. This allows resolveWhisperEngineChoice to fall back to the legacy Vulkan toggle instead of silently defaulting to Built-in. Portable tests cover invalid legacy CrispASR choice plus missing remembered choice with Vulkan enabled/disabled.
- No new patch manifest was created. Headless host/configuration changes remain in Patch 125, smoke harness changes in Patch 128, and model-loading UI plus management regression test changes in Patch 131. Reliability #937 regenerated and verified these cumulative patches and exact source parity.
- Product contract is three engine families and five execution variants: Built-in Whisper/DirectCompute; classic whisper.cpp `.bin` on Vulkan and CUDA; transcribe.cpp GGUF on Vulkan and CUDA. TranscribeDlg and LoadModelDlg expose all five plus Auto Vulkan. ModelManagerDlg, ModelCatalogue and ModelAdvancedDlg expose no CrispASR. The headless CLI accepts all five plus Auto Vulkan and explicitly rejects CrispASR. Legacy CrispASR enum/adapter code remains dormant for compatibility only and is not bundled.
- Package workflow retains three base executables and may add the two CUDA executables only when each has a v3 backend manifest. CUDA packaging copies only the executable, authenticated engine companion DLLs and optional matching plugin; CUDA runtime DLLs remain external and are never bundled. The manifest authenticates the exact engine/ggml build and minimum runtime. The #608 package is the accepted 92C real-world checkpoint; #547 is historical.
- Non-fatal MSVC C4003 macro warnings were observed in upstream ggml-vulkan.cpp (IM2COL, CREATE_CONVS, GDN_CM1_SHADER). The classic and GGUF Vulkan builds completed successfully; no associated build failure occurred.

### Local Windows synthetic harness evidence — not real Whisper inference

- Downloaded the exact live HeadlessSmokeTest.ps1 and HeadlessCancellationSmokeTest.ps1 scripts; both parsed successfully. The native CTRL+BREAK helper compiled locally.
- A purpose-built synthetic executable was used; it did not load a Whisper model or decode the audio. The harness passed for builtin, auto-vulkan, whispercpp-vulkan and transcribecpp-vulkan argument modes.
- Normal synthetic run: JSONL started/progress/result captured; synthetic SRT published; exit 0.
- No-overwrite synthetic run: exit 4; existing transcript hash and existing audit-sidecar hash preserved.
- Hard-link synthetic run: exit 3; input bytes unchanged.
- Explicit replace synthetic run: exit 0; old output replaced.
- No .part.* staging files or audit-writing temp files remained after success, conflict, hard-link rejection or replacement.
- Synthetic CTRL+BREAK run: process-group signal delivered; exit 130; transcriptPublished=false; no final transcript, no staging artifact and no audit sidecar.
- Negative cancellation fixture deliberately left a transcript .part file, staged audit file and audit-writing file; the harness rejected it as expected.
- These results validate harness behavior and Windows signal delivery to the fixture only. They do not prove actual WhisperDesktop inference, actual-app cancellation or physical GPU use.

### Package and local-input evidence

- Required human artifact: Build Examples #547, artifact WhisperDesktop-release-x64, ID 18038728641, size 39,761,296 bytes, SHA-256 3d53ea54f5e1483234d259a31acd019883f9ffc27ca57a021c129271e5b60b9a. It remains unexpired until 2027-01-27 09:47 UTC. The expected local file C:\Users\HU\Documents\ChatGpt\WhisperDesktop-release-x64.zip is not present; the handoff request remains open. Do not download it through tools and do not substitute #554/#555/#557.
- #547 predates the later a8930f2 saved-engine migration fix. Explicit --engine smoke tests against #547 can validate the headless execution path, while the new saved-settings fallback itself is validated by current CI tests.
- SampleClips contains jfk.wav, columbia.wma and English reference text files. The exact model weights ggml-medium.bin, ggml-large-v3-turbo-q8_0.bin and whisper-large-v3-turbo-persian-Q8_0.gguf were not found in the standard local Documents, Downloads, AppData Local/Roaming, D:\Library, D:\Downloads, D:\Programs or F:\Library locations searched. Their location is unconfirmed, not globally disproven. No Persian recording is present in SampleClips.

### Remaining blockers and next executable steps

- 92C is not complete until the user downloads the exact #547 artifact and real application tests pass.
- Locate an existing medium GGML model or download it through Model Manager after the artifact is available. Run real Built-in Whisper and classic whisper.cpp Vulkan with jfk.wav.
- Run the actual app against columbia.wma, send CTRL+BREAK during live inference, and require exit 130, no published transcript, no .part.* staging files and no final/audit-writing sidecar.
- Verify actual RTX 3050 Ti Vulkan backend selection; CI compilation is not physical GPU runtime evidence.
- Persian GGUF testing awaits a compatible Persian model and suitable Persian recording.
- Model Manager, CUDA recursive version/architecture/dependency inspection and selective DLL loading, installer/portable acceptance, Explorer drag/drop and 92D all-engine integration remain open.

## Latest CI evidence

## Previous reconciliation — 2026-12-28 cancellation staging-cleanup assertion update (superseded by current 92C reconciliation)

- Source SHA: `fe7cf1275e94baf8e1e86fa2faa6e91f5983019f`; this commit changes only `Tools/HeadlessCancellationSmokeTest.ps1`.
- Reliability #930 [run](https://github.com/soul7hu/WhisperDesktop/actions/runs/52275471464) and Build Examples #550 [run](https://github.com/soul7hu/WhisperDesktop/actions/runs/52275471453) are the exact-SHA validation pair and remain in progress at this checkpoint.
- Reliability portable ASan/UBSan job `161662508110`: 15/15 steps passed. Reliability Windows job `161662508725`: 25/32 steps passed at last inspection, currently building classic whisper.cpp Vulkan. Build Examples Release x64 job `161662508116`: 11/21 steps passed, currently building classic whisper.cpp Vulkan. No failures reported.
- The previous exact source SHA `0bdbb4ffb33cdfa314d699120bfac716ed0598a` passed Reliability #927 and Build Examples #547; details and inspected artifact hashes are in the previous reconciliation below.
- New cancellation assertions mirror `OutputTransaction.h`: reject leftover `<output>.part.*` staging files, final audit sidecars and audit-writing files after exit 130. The report now records `stagingArtifactsAbsent` and `finalAuditAbsent`.
- Local Windows validation passed: PowerShell parser and native helper compile; positive process-group fixture returned 130 with no publication/staging/audit; negative fixture deliberately leaving `cancelled.srt.part.fixture` was rejected as expected.
- Local test assets confirmed: `ggml-medium.bin`, `ggml-large-v3-turbo-q8_0.bin`, Persian `whisper-large-v3-turbo-persian-Q8_0.gguf`, `jfk.wav` (11s) and `columbia.wma` (3m18s). Current app package is not yet present locally; old downloaded packages have different hashes and are not acceptable as current evidence.
- **92C remains incomplete:** real no-dialog transcription with the exact current app package and real model/audio, actual-app CTRL+BREAK during live inference, and RTX 3050 Ti GPU/backend selection are unproven. The current release artifact must be downloaded via the authenticated Actions UI. After that, run built-in and classic Vulkan with medium GGML + JFK; then actual-process CTRL+BREAK with a longer audio file and require exit 130, no final transcript, no staging artifacts and no audit sidecars. Persian GGUF requires a real Persian audio sample before quality acceptance.


## Previous reconciliation — 2026-12-28 Patch 130/131 closeout (superseded by staging-cleanup assertion update)

- Exact source SHA: `0bdbb4ffb33cdfa314d699d120bfac716ed0598a`.
- Reliability #927 [run](https://github.com/soul7hu/WhisperDesktop/actions/runs/52266915461) and Build Examples #547 [run](https://github.com/soul7hu/WhisperDesktop/actions/runs/52266915469) both completed successfully on that exact SHA.
- Reliability Windows job `161634073158`: all 33 steps succeeded. This includes clean cumulative replay and source parity, parser validation of both headless scripts, compilation of the native cancellation helper, deterministic CTRL+BREAK fixture, ATL/module and Stage 3 tests, shader/editor validation, app/examples and managed wrapper builds, and both Vulkan CLI builds.
- Reliability portable ASan/UBSan job `161634073546`: all 15 steps succeeded, including sanitized management, Stage 3 and engine-manifest tests.
- Build Examples Release x64 job `161634073072`: main app/examples, classic whisper.cpp Vulkan, transcribe.cpp GGUF Vulkan, binary collection, release ZIP packaging/checksum verification and artifact uploads succeeded. Release attachment was skipped as expected for a branch push.
- Reliability artifact `WhisperDesktop-test-x64`, ID `18039118656`, 39,615,881 bytes, SHA-256 `a7bf67b619ad1df34ca798f871dfeec28941fa3010f90b1479200fed10f95c6f`. Downloaded and inspected: exactly 15 files. Manifest matches classic CLI `1ed4efcc27bf4203a533a1061ca5eb8053f7b857c12e057a3342488539c8b026` and GGUF CLI `2ec18c9e5c4d5b514c49f32ce09eb70e85041487d298e457c9cec6779ccf1534`; Silero VAD hash `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. No model weights, CrispASR or Parakeet.
- Build Examples release artifact `WhisperDesktop-release-x64`, ID `18038728641`, 39,761,296 bytes, SHA-256 `3d53ea54f5e1483234d259a31acd019883f9ffc27ca57a021c129271e5b60b9a`. Downloaded and inspected. Outer archive has app ZIP, main ZIP and checksum file; checksum file matches app ZIP `1fd2d986bdd42d481a0a8def17ed44a128908e745423bd81386cbca0fecfad5b` and main ZIP `280005a776cd501a321b883a18ab641838be09227d1ee9be907d3701afed2e45`. The 15-file app ZIP manifest matches its own classic CLI `914c5fb7014da6da3a66915d3d504254bf9745c4da7570f7b64dff46a7107b15` and GGUF CLI `8627cdba56b00259b05ffffece661c73b924bff282f22056c2bab3a6c3c3ce5a`; Silero VAD hash matches. Neither ZIP contains model weights/CrispASR/Parakeet. The two workflows build separately, so their executable hashes differ; each manifest was verified against its own package.
- Patch 130 adds the Windows CTRL+BREAK cancellation harness. CI runs it against a deterministic console fixture, not Whisper inference. The fixture confirms process-group signal delivery, stdout capture, result parsing, exit 130 and absence of final output. The log explicitly records placeholder model/audio and “no inference was run.” This is signal/harness validation, not real application cancellation acceptance.
- Patch 131 removes the remaining legacy CrispASR model-screen selector and obsolete management-layer selection path. CrispASR remains excluded from the three first-class engines and packages.
- **92C remains incomplete:** no real local model/audio headless transcription and no live CTRL+BREAK against the actual WhisperDesktop process have been demonstrated; physical RTX 3050 Ti backend selection remains unverified. Next: run Built-in Whisper and classic Vulkan with a real local model and `SampleClips/jfk.wav`, inspect JSONL/SRT/output safety, then run a longer actual CLI job and send CTRL+BREAK; require exit 130 and no output publication. Then validate Persian GGUF/transcribe.cpp and 92D.
- Patch 130 harness failure/correction history is retained in commit ancestry: workflow here-string/YAML indentation; PowerShell automatic `$args` collision; preserving redirected handles while allocating a console; fixture source/project inclusion; using `dotnet.exe <fixture.dll>` rather than expecting an apphost; waiting for `progress`/`segments`; shared read access for stdout being concurrently written; supported `StreamReader` construction; and timeout bounds. The final exact-SHA pair passed all checks.


## Historical reconciliation — 2026-12-28 Patch 129 closeout (superseded by Patch 130/131)

- Exact source SHA: `0cc409eb03f9792d944e585ae5842c1c26d8a783`.
- Reliability #135 [run](https://github.com/soul7hu/WhisperDesktop/actions/runs/52214838195) and Build Examples #135 [run](https://github.com/soul7hu/WhisperDesktop/actions/runs/52214838175) both completed successfully on the same SHA.
- Reliability portable ASan/UBSan job `161466905464`: 15/15 steps succeeded. Reliability Windows job `161466905638`: 33/33 steps succeeded. Build Examples Release x64 job `161466905045`: successful, 21 successful steps; the optional “Attach binaries to release” step was skipped because this was a branch push, not a tagged release.
- Reliability artifact `WhisperDesktop-test-x64`, ID `18018173626`, 39,615,835 bytes, SHA-256 `be439da210c1b115779ee8b44e8ae1f15e8e3a436c96591264c36b79ca4ed56b`. Downloaded and inspected: 15 files. Engine manifest entries match actual classic Vulkan CLI SHA-256 `a4432369744a6a9d8fcff4771c0eac4dad7199bd0a1bba940e204b10b1d1d520` and GGUF Vulkan CLI SHA-256 `b41292972b41c871a5122f2829075ebb3b09194db50db4637a9c5ef7e76d1c0d`. Silero VAD SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`.
- Build Examples release artifact `WhisperDesktop-release-x64`, ID `18018821204`, 39,761,110 bytes, outer SHA-256 `8da0a4f875d3925b3837836b44eb6456130050986c1151f06652c37e9f923628`. Downloaded and inspected. Outer ZIP contains `WhisperDesktop.zip`, `main.zip`, `SHA256SUMS.txt`. The embedded checksum file matches app ZIP SHA-256 `37dce87b8c507a4a88a19be1936f1876c30138b543e7ecd625201c86171ff123` and main ZIP SHA-256 `37ad3a11464fa37f7f66096c8a5f262a4f32cdfb2948bc07fde013e9a76d43cc`. The app ZIP has 15 entries; engine manifest matches classic CLI SHA-256 `ec203e353915effb6536029a9a983dd35f8df1e672fa21d4f95863736ac5e120` and GGUF Vulkan CLI SHA-256 `114c083794eff2fbf47141d001ab2b7a30984598d6189048ea2fe3d254c6b0b6`. Silero VAD hash matches the pinned value. No `.bin`/`.gguf` model weights, CrispASR or Parakeet files.
- Patch 129 disables the legacy CrispASR selector, prevents saved legacy CrispASR preference from being restored as a first-class engine, normalizes invalid/legacy choices to supported Whisper engines, and updates UI/README/workflow text. The legacy code remains in source only for historical compatibility. The standard package README explicitly says CrispASR cannot be selected/launched through standard UI or headless CLI and is reserved for a future Engine Manager.
- Failure history: Reliability #134 [run](https://github.com/soul7hu/WhisperDesktop/actions/runs/52214145705) failed during clean-source replay because Patch 129's generated patch was empty. Earlier cumulative patch manifests already included all six Patch 129 source files. The fix in `0cc409e` compares each manifest path's presence and SHA-256 between post-Patch-128 replay and event checkout; exact matches are recorded as already covered, otherwise the patch is generated/applied and all paths are rechecked. This was a replay-manifest overlap, not a C++ or test failure. Reliability #135 passed.
- Build Examples job details: main app and examples, classic whisper.cpp Vulkan, transcribe.cpp GGUF Vulkan, binary collection, package/checksum verification and artifact upload all succeeded. The release-attachment step was skipped by design.
- **Validation boundary:** 92C remains incomplete. The headless script has only been syntax-parsed by CI, not run against a real local model/audio file. Real no-dialog inference, physical RTX 3050 Ti GPU/backend selection and real OS Ctrl+C/Break during a live transcription are unproven. 92D also remains open: all three engines plus VAD/audio verification, repeated/missing-segment handling, Persian RTL, fallback, settings compatibility and no silent CPU fallback need integrated acceptance.
- Next acceptance sequence: on the user's Windows machine run `Tools/HeadlessSmokeTest.ps1` first with Built-in Whisper and then classic Vulkan against a real local model and `SampleClips/jfk.wav`; inspect JSONL, exit code, transcript timestamps/content, no-overwrite and hard-link evidence. Then run a longer live transcription and send real Ctrl+C/Break; require exit 130 and prove no partial/final transcript publication. Extend to Persian GGUF/transcribe.cpp, then complete 92D. Do not mark the overhaul complete based on CI alone.


## Latest reconciliation — 2026-12-28

- Patch 127 validated source SHA: `6f6de7fb12b8acb496d94ff276a0e18f2b9a3bfa`.
- Reliability #896 [run](https://github.com/soul7hu/WhisperDesktop/actions/runs/52208593467) and Build Examples #516 [run](https://github.com/soul7hu/WhisperDesktop/actions/runs/52208593574) both completed successfully on the same SHA. Reliability Windows job `161446839138`: 33/33 successful steps. Reliability portable job `161446838579`: 15/15 successful ASan/UBSan steps. Build Examples Release x64 job `161446839070`: 21 successful steps; optional release attachment skipped by design.
- Reliability test artifact ID `18015762031`, 39,615,621 bytes, outer ZIP SHA-256 `9fc1a9841412d80fa1bb4ae9fe5d498d556bc7b4d80cf87993663cba19aa1884`. Independently downloaded and extracted. Exactly 15 files. `engines.manifest` matches classic CLI SHA-256 `b176d644f0237704f10d1a7f453c193452d356ce2c17d11634e64412d7472782` and GGUF CLI SHA-256 `eea4d790baad1e768eaa5f02e4058cb526408ea510d132027e0b3b4cb3717087`. Silero VAD SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`.
- Build Examples release artifact ID `18015457545`, 39,760,883 bytes, outer ZIP SHA-256 `b9f8e6d317c6241d1c4c3be3a4c5cce16ad40094c695bdd82f605fbc98f56723`. Independently downloaded and extracted. Outer ZIP contains `WhisperDesktop.zip`, `main.zip`, `SHA256SUMS.txt`; nested hashes match the checksum file: app ZIP `3a397b5aacca7b2f2d9d2442ead6cab65b24394bb5c58cc6c2d7ddb53c7391b1`, main ZIP `2c8ef8897f9b73440574cf8ff75c4a288fd0e0455ccc4a6ca3a4dc13aa17f075`. The 15-file app ZIP manifest matches classic CLI `16de7f434d4f23f734aa3bb71482f8f969076cacad0d0d22898695e9b7ea45e5` and GGUF CLI `caddd2b515c41ae6ce78a35909690a5575d2d82d730fb75549766e3c43bb27bd`. VAD hash matches. Neither package contains model weights, CrispASR or Parakeet. Version remains 1.0.0.0.
- Patch 127 implementation: `HeadlessModelPathPolicy.h` applies the canonical validated `--model` path to AppState model-source metadata while preserving the selected implementation. ATL tests cover canonical path checks, output conflict/replacement, hard-link alias rejection and missing paths.
- Patch 128 source descendants: `8dcbc167` added stdout-handle preservation and the smoke script; `530b7b0` added window/timeout guards; `23a42cc` added PowerShell parser validation; `6badfbdf` corrected Windows argument quoting; `d248d6b` made UTF-8 writer construction explicit. These commits are cumulative descendants of the validated Patch 127 checkpoint.
- Current HEAD `8fa2a004cd26411e4078feee0e39cfbb46766509`: Reliability #132 [run](https://github.com/soul7hu/WhisperDesktop/actions/runs/52210511203) and Build Examples #132 [run](https://github.com/soul7hu/WhisperDesktop/actions/runs/52210511267) were in progress at last inspection. Reliability portable ASan/UBSan passed 15/15; clean source replay, source parity, ATL and VAD steps passed; Windows app build was active. Build Examples had passed the main app build and was building the classic Vulkan CLI. No failed steps were reported at last inspection.
- Intermediate descendant runs are also still active at last inspection: #128 SHA `8dcbc16` (#52210167238/#52210167250); #129 SHA `530b7b0` (#52210305482/#52210305470); #130 SHA `23a42cc` (#52210380752/#52210380645); #131 SHA `6badfbdf` (#52210469852/#52210469904). They are not paired passes until each workflow completes; the latest #132 pair is the primary validation target.
- The headless smoke script is syntax-checked by Reliability CI, but **has not yet been run against a real local model/audio file**. Real no-dialog transcription, live OS Ctrl+C/Break, and physical RTX 3050 Ti runtime/GPU acceptance remain pending.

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
## What CI executes

| Area | Coverage |
| --- | --- |
| Clean-source patch stack | Patches 01–57 replayed in run #354 and exact candidate/source parity passed. |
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

- **Latest fully green reliability run:** [#351](https://github.com/soul7hu/WhisperDesktop/actions/runs/50996487692), commit `d306526fda3f4f125bb59f1ca079008bb1aea860` (Patch 55). Windows x64 and Linux ASan/UBSan jobs both passed.
- Windows replayed patches 01–55 from the pinned master baseline and passed exact source parity, portable logic, both DTW suites, ATL/CComObject and process tests, shader compile/regeneration, WebView2/editor checks, the main application/managed wrappers and both Vulkan CLI builds.
- Linux passed portable, management, engine-manifest and Stage 3 suites under ASan/UBSan.
- Artifacts: x64 ID `17521107779` (39,505,492 bytes; SHA-256 `9c7f6df165bff6ed06fc097ee099daf305b9cd2429d2e7df17e80a6f986aa991`); source ID `17521885984` (13,792,545 bytes; SHA-256 `74d55ce2108cc0cb149965f20644c4feb8f7752375d700ff69118a1943c5a161`). Both expire January 21, 2027.
- Run #350 is a resolved manifest replay failure: the manifest file is copied from the candidate branch before patch replay, so Patch 55 must not insert its new path a second time. Corrected Patch 55 passed in #351.
- Still open: built-in Whisper DirectCompute/DTW/audio-verification extraction, complete manual engine selection and per-engine settings, real English/Persian/music calibration and actual >45-minute RTX 3050 Ti Stop/close/reopen/Resume validation. CI does not prove audio accuracy or physical GPU behavior.

## Patch 54 — distinct one-shot Vulkan process adapters (CI-validated)

- Classic whisper.cpp and transcribe.cpp have separate WTL-free one-shot process/result implementations.
- The classic path owns its whisper.cpp command, progress parsing, bounded diagnostics, integrated-to-discrete device retry, SRT read and result validation.
- The GGUF path owns its transcribe.cpp batch-JSONL command, strict one-header/one-result parser, stage progress and complete-result requirement.
- Both engines continue to share VulkanChunkRunner for long recordings and resume. WAV preparation, VAD, model restoration, audio verification, fallback and final output transaction remain host/shared orchestration.
- Patch 54 was fully validated by run #349; Patch 55 and its later CI result are recorded below.

## Patch 55 — built-in VAD timestamp restoration (CI-validated)

- Packed-to-original timestamp restoration from TranscribeDlg::transcribeBuiltin resides in WTL-free BuiltinVadTimeline.h.
- Segment/token/DTW/uncertain-interval mappings, source clamp, cut-boundary ownership, valid zero DTW start and missing-start sentinel have portable regression coverage.
- Run #351 passed Windows x64 and Linux ASan/UBSan, exact patch replay/source parity, app/interop and both Vulkan CLI builds. Artifact IDs/digests are listed in the current validation checkpoint.
- No real audio/GPU accuracy or performance claim is made from CI.

## Patch 55 validation attempt #350 and successful correction #351

- [Run #350](https://github.com/soul7hu/WhisperDesktop/actions/runs/50996061096), commit 0bc4c64c4424f73471e18ac881d224b385ed61f5: Linux ASan/UBSan passed; Windows failed clean replay because Patch 55 tried to insert the new header into a manifest that was already staged from the candidate branch.
- The correction removed only the manifest hunk from Patch 55; the candidate branch manifest still lists BuiltinVadTimeline.h. No application source or regression-test behavior changed for this correction.
- [Run #351](https://github.com/soul7hu/WhisperDesktop/actions/runs/50996487692) then passed the full Windows/Linux workflow and uploaded both artifacts. No real device/audio validation was reached or claimed.

## Patch 56 — built-in VAD path-selection policy (CI-validated)

- New WTL-free BuiltinVadPolicy.h owns pure decisions for detection cancellation/failure, no speech, insufficient savings, packed transcription failure and no-word results.
- TranscribeDlg::transcribeBuiltin delegates those decisions while preserving existing fallback messages and successful-Stop partial-result behavior.
- Portable Stage 3 tests cover cancellation priority, fallback reasons, no-speech and low-savings paths, packed-run failure, empty results and successful Stop.
- No Silero inference, DirectCompute execution, VAD packing/timestamp mapping, DTW, audio verification or output-publication behavior is changed intentionally.
- Initial source commit: ff31292e6564b5520f92e00f734207f1cf732aa4. Run #352 failed only during Windows patch replay because the numbered diff lacked context; Linux ASan/UBSan passed.
- Corrected patch diff commit: 436cbbcc3422f365c6b8defa86ba176c8d52a756. It adds three unchanged lines of context around each edited block; no application or test source changed in this correction.
- [Run #353](https://github.com/soul7hu/WhisperDesktop/actions/runs/51004027113): **success**. Windows job `157463739847` and Linux ASan/UBSan job `157463740407` both passed. Windows completed replay 01–56, exact source comparison, all DTW/ATL tests, shader generation, editor checks, application/interop builds, both Vulkan CLI builds and both artifact uploads. Artifact IDs/digests are recorded in `PROJECT-HANDOFF.md` §29.


## Patch 57 — built-in Whisper PCM audio-buffer boundary (CI-validated)

- Extracted the dialog-local COM-backed PCM buffer into `BuiltinWhisperAudioBuffer.h`; preserved the 16 kHz mono PCM, 1.3-second minimum, one-second trailing padding and 100 ns source-time mapping.
- Added pre-allocation bounds checks and Windows ATL tests for sample copy, padding, time mapping, mono/stereo access, invalid input and oversized input.
- `TranscribeDlg` delegates only buffer creation to the helper. No DirectCompute inference, VAD algorithm/plan, DTW, audio-verification threshold, external-engine or output-publication behavior was changed intentionally.
- [Run #354](https://github.com/soul7hu/WhisperDesktop/actions/runs/51027740003) passed clean replay/source parity, DTW suites, ATL/CComObject and new PCM-buffer tests, shader generation, application/interop builds, both Vulkan CLI builds (including transcribe.cpp `--help`), Linux ASan/UBSan and both artifact uploads.
- The x64 test archive and source archive IDs, sizes, digests and expiry are recorded at the top of this file and in `PROJECT-HANDOFF.md` §30. The x64 archive includes both classic whisper.cpp and transcribe.cpp GGUF Vulkan executables; their manifest hashes were checked against the extracted binaries.
- CI does not certify real-audio accuracy or the physical GPU. Manual English/Persian/music calibration and long-recording stop/resume behavior remain open.


## Non-fatal toolchain warnings observed in run #354

The pinned transcribe.cpp/ggml Vulkan build completed with third-party warnings C4003, C4319, C4244, C4068 and D9025; both CLI executables linked and the transcribe CLI passed `--help`. The GitHub workflow also reported that `actions/setup-dotnet@v4` is on a Node.js 20 deprecation path (the runner forced Node 24), plus a Node punycode deprecation. None failed the build. Review the action version and upstream warning sources separately; do not change engine pins solely to silence warnings.


## Patch 58 — built-in Whisper decode-parameter configuration (source candidate; run #355 pending)

- Source commit: `f1fa9285c7f852ac29e8605d6b3f078249faa037`; [reliability workflow #355](https://github.com/soul7hu/WhisperDesktop/actions/runs/51032496610).
- Extracted the duplicated `sFullParams` override logic from the initial built-in Whisper context setup and the VAD-fallback `resetContext` path into `BuiltinWhisperParams.h`.
- The helper is called only after each `fullDefaultParams(Greedy, ...)` call. It applies the existing language, Translate flag, PrintRealtime reset, optional word-level TokenTimestamps, new-segment callback and encoder-begin callback/user-data overrides.
- The previous exact behavior is preserved: Translate is explicitly set or cleared; PrintRealtime is cleared; TokenTimestamps is only set for word-level SRT and otherwise retains the `fullDefaultParams` default; unrelated flags/default decode settings are left intact.
- Added ATL coverage for both normal and word-timestamp configurations, preservation of unrelated default flags, callback function/user-data wiring, and identical overrides when a context is recreated.
- No context lifecycle, fallback/cancellation priority, model lifetime, callback implementation, VAD inference/packing, DirectCompute inference, DTW, audio verification or output-publication behavior was changed intentionally.
- Registered the header in the Visual Studio project/filter, source manifest and ordered patch replay as patch 58.
- Current run state at documentation checkpoint: Linux ASan/UBSan job `157559841703` **success**; Windows job `157559840975` **in progress** during .NET/MSBuild setup, before clean reconstruction and patch replay. No Patch 58 Windows result or artifacts yet; do not mark it green until workflow #355 completes successfully.
- Patch 57 remains the latest fully CI-verified source checkpoint (run #354). No real-audio or physical-GPU claim is made for Patch 58.


## Authoritative Patch 58 status — December 22, 2026

This supersedes previous notes that described run #355 as pending. Run #355 completed successfully. Windows job `157559840975` and Linux ASan/UBSan job `157559841703` both passed. Clean replay of patches 01–58 and exact source parity passed; new ATL parameter tests, DirectCompute checks, WebView2/editor, native app, managed interop, both optional Vulkan CLIs, GGUF `--help` smoke test and both artifact uploads passed. The two artifact IDs, sizes and digests are recorded above and in `PROJECT-HANDOFF.md` §34. The package's classic and GGUF CLI executable hashes were independently compared with `engines.manifest` and matched.

Patch 59 is design/review only. Normalize transcript output only after cross-engine differences and golden tests have been documented. CI does not replace real audio and physical GPU validation.


## Patch 59 — shared segment cue model (source candidate; CI pending)

- Source commit: `552045538220eaa8296823d04431fc4b5eb13243`; [reliability workflow #356](https://github.com/soul7hu/WhisperDesktop/actions/runs/51075477602); [upstream watcher #61](https://github.com/soul7hu/WhisperDesktop/actions/runs/51075477786).
- Added WTL-free `Examples/WhisperDesktop/TranscriptModel.h` with an owned segment cue (`begin`, `end`, UTF-8 `text`) and neutral namespace.
- Preserved `VulkanCli::Cue` source spelling as an alias to the shared model; existing SRT parsing, Vulkan chunk/checkpoint, JSONL parsing and audio-verification callers retain the same type layout/semantics.
- `AudioVerify.h` now includes `TranscriptModel.h` instead of `VulkanCli.h`. Audio verification can compile without depending on the optional Vulkan CLI layer.
- Portable tests assert type identity between `TranscriptModel::Cue`, `VulkanCli::Cue` and `AudioVerify::Cue`, and check preservation of timestamps and mixed Persian/Latin UTF-8 text.
- Registered the header in the Windows project/filter and source manifest; numbered patch 59 is wired after patch 58 in clean replay.
- No serializer, format bytes, writer dispatch, engine routing, CrispASR file protocol, audio-verification decisions, Whisper word-token/DTW path, cancellation, or output publication behavior was changed.
- Latest check: Windows job `157706670474` and Linux ASan/UBSan job `157706671245` were in progress; upstream watcher job `157706670157` was in progress. Do not mark Patch 59 validated until workflow #356 completes and its artifacts are checked. Patch 58/run #355 remains the latest fully validated source checkpoint.



## Patch 59 — shared segment cue model (CI-validated)

[Workflow #356](https://github.com/soul7hu/WhisperDesktop/actions/runs/51075477602) passed both Windows and Linux sanitizer jobs. Clean replay of patches 01–59 and exact source parity passed, along with DTW, ATL/CComObject, DirectCompute/editor, native app, managed interop, both Vulkan CLI builds and both uploads. The neutral cue model and AudioVerify dependency decoupling passed the portable ASan/UBSan suite. Artifact metadata, package contents and engine manifest hashes are recorded in `PROJECT-HANDOFF.md` §35.

## Patch 60 — portable segment serializer (planned)

Extract segment-level Text, timestamped Text, SRT and WebVTT output into a WTL-free sink-based helper. Require golden-byte parity for BOM, CRLF, leading whitespace, exact timestamps (100 ns ticks; milliseconds truncated; hours over 99), cue numbering, UTF-8 Persian/Latin text, empty output and sink failures. Keep Whisper word-level token/DTW SRT and CrispASR native CSV/word-SRT output separate. No Patch 60 code exists yet.


## Patch 60 — portable segment serializer (validation pending after correction)

- Initial run [#357](https://github.com/soul7hu/WhisperDesktop/actions/runs/51080894868) failed at the portable regression step on both platforms. The empty-result golden test forgot to clear its output string between the previous WebVTT case and BOM-only empty-SRT assertion. This was a test-fixture state leak, not an observed serializer-byte mismatch.
- Correction commit `a2314659aeebe97587218de0ed1a3d80abb660c9` adds the two missing `output.clear()` calls and updates `patches/60-portable-segment-serializer.patch` so clean replay includes the correction.
- Corrected run [#358](https://github.com/soul7hu/WhisperDesktop/actions/runs/51081823319) is pending. Do not mark Patch 60 green until Windows and Linux suites, ordered replay/source parity, native/managed builds, optional CLI builds and artifacts all succeed.


## Patch 60 — corrected replay run #359 pending

- Run [#357](https://github.com/soul7hu/WhisperDesktop/actions/runs/51080894868) failed because the empty-format golden tests did not clear a previous output buffer before checking BOM-only output. The production serializer's non-empty golden cases were not identified as failing.
- Run [#358](https://github.com/soul7hu/WhisperDesktop/actions/runs/51081823319) passed the corrected portable tests under Linux ASan/UBSan but failed Windows clean replay: the patch file had corrupt unified hunk counts at line 387 after manual editing.
- Commit `4d3bf9c89dd747fe3517e58af6d553f38f98d1c7` regenerates the complete patch diff from the Patch 59 baseline with valid hunk counts; test code is unchanged from the corrected #358 candidate.
- Run [#359](https://github.com/soul7hu/WhisperDesktop/actions/runs/51082395614) is pending. Latest full green remains Patch 59 / run #356. Wait for replay, exact parity, both sanitizer/portable test jobs, Windows ATL/app/interop/Vulkan builds and both artifacts before marking Patch 60 validated.


## Patch 60 — portable segment serializer (CI-validated)

[Workflow #359](https://github.com/soul7hu/WhisperDesktop/actions/runs/51082395614) completed successfully. Both Windows x64 and Linux ASan/UBSan passed. Patches 01–60 replayed from the pinned baseline with exact source parity. The corrected portable golden-byte serializer tests, DTW, ATL/CComObject, shader/editor, native app, managed interop, classic whisper.cpp Vulkan CLI, transcribe.cpp GGUF/Vulkan CLI and both uploads all passed. The x64 package engine hashes were verified against `engines.manifest`. The source artifact includes the corrected numbered patch and all current handoffs. Full sizes, digests and archive contents are recorded in `PROJECT-HANDOFF.md` §39.

The earlier #357/#358 failures are historical and corrected: #357 was stale output in the empty-result test; #358 was malformed hunk counts after manual diff editing. Do not treat them as current failures.


## Patch 61 — Vulkan cue serializer integration (review only)

Audit whether `VulkanCli::Cue` can be mapped losslessly to `TranscriptSerializer::CueView` at the app publication boundary. First inspect how each CLI result is validated, converted, written, counted and published. Preserve no-speech/empty output semantics, original CLI SRT validation, cue order and times, cancellation and audio verification. Require byte-parity tests before replacing any existing CLI file protocol. No Patch 61 source change is committed.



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



## Authoritative Patch 62 result — December 22, 2026

Run #365 completed successfully. Windows job `157770403557` and Linux ASan/UBSan job `157770404015` passed. Clean replay of patches 01–62 and exact source parity passed; portable byte-parity and early sink-failure tests passed. Windows app/interop and both optional Vulkan CLIs passed; both expected artifacts uploaded. Package hashes and the engine manifest were independently inspected. See `PROJECT-HANDOFF.md` §42 for full artifact evidence.

## Patch 63 — built-in Whisper segment streaming serializer (CI-validated)

- Corrected candidate commit: `d1a5443f4442f196fb0ec23f80bbef0a80b804fe`; [run #367](https://github.com/soul7hu/WhisperDesktop/actions/runs/51099081012).
- Adds `TranscriptSerializer::writeSegments`, a templated on-demand adapter from Whisper's segment shape to `CueView`; removes the temporary `std::vector<CueView>` in `writeSegmentCues`.
- Word-level SRT/DTW remains unchanged. Portable parity tests cover Text, timestamped Text, SRT and WebVTT, Persian/Latin text, null segment text, empty/null input and sink stop.
- Initial run #366 failed the new portable fixture because of the fixture's BOM expectation; it did not reach app or engine builds. Corrected source and regenerated patch are under run #367.
- At the handoff update, Windows had passed its portable logic gate and was setting up .NET; Linux portable compilation and management-layer tests passed, with Stage 3 compilation in progress.
- Patch 62/run #365 remains the latest green checkpoint until run #367 fully passes and both artifacts are uploaded.


## Patch 64 — serializer scratch-buffer reuse (validation pending, run #368)

The current shared `TranscriptSerializer::detail::writeRange` creates a fresh `std::string line` inside the cue loop. Timestamp formatting also returns temporary strings, while `appendPadded` currently uses `std::to_string`. A narrow follow-up could reduce per-cue heap churn by:

- Moving the output line buffer outside the cue loop and clearing it for reuse.
- Replacing temporary-returning timestamp formatting with an `appendTimestamp(std::string&, ...)` helper.
- Appending unsigned decimal fields directly into the destination buffer using a small stack digit array (no per-number string allocation).
- Keeping the existing public `write(CueView*)`, `writeModel(TranscriptModel::Cue*)` and `writeSegments(sSegment*)` adapter APIs unchanged.
- Preserving BOM, CRLF, punctuation, timestamp truncation, minimum two-digit hours (uncapped above 99), cue numbering, UTF-8 bytes, sink call ordering and early-stop behavior exactly.

This is a performance/allocation-churn hypothesis, not a measured result. Do not claim a speed improvement without measurement. Add or retain golden-byte tests for all four formats, including 0/1/99/100+ hour timestamps, leading whitespace, empty cues and failing sinks. Patch 64 must not change word-level SRT/DTW or the file-write/error/cancellation contract.

Patch 63 passed workflow #367. Patch 64 is the next source candidate; keep Patch 63/run #367 as the latest green checkpoint until Patch 64's complete workflow passes.


## Patch 63 package inspection — source handoff files

The successful run #367 source wrapper (artifact `17565096954`) was inspected. The nested archive contains Patch 63 and the core project/testing/architecture handoff files, but it does not contain the separate `REVIEWS-AND-AUDITS.md` or `docs/UPSTREAM_MAINTENANCE.md`. These files are present in the repository branch; they were not copied into the clean reconstructed tree by the existing package script.

The reliability workflow's source-packaging step has now been fixed in a workflow-only `[skip ci]` commit: it copies all seven continuity files from the checked-out candidate branch into the source archive, and explicitly verifies their presence before upload. This does not change application code or numbered patch replay, and it does not alter run #367's already-uploaded artifact. The next reliability run will verify the updated packaging behavior.


## Patch 63 final validation — run #367

Run [#367](https://github.com/soul7hu/WhisperDesktop/actions/runs/51099081012) completed successfully. Both Windows x64 and Linux ASan/UBSan jobs passed. The clean source was reconstructed from the pinned base, patches 01–63 replayed, and exact source parity passed. The new segment-adapter portable tests passed for all four formats and sink-failure behavior. Windows app/interop, DirectCompute, editor, both Vulkan CLI builds and both artifact uploads succeeded.

The run #367 source wrapper did not include two separately maintained handoffs (`REVIEWS-AND-AUDITS.md` and `docs/UPSTREAM_MAINTENANCE.md`). Workflow-only commit `0c0918fc61780dfccb2d6611e5a1ea2ae7e79fbb` updates the packager to copy all seven handoff files from the candidate checkout and assert their presence. This will be validated by the next reliability run; artifact #17565096954 is unchanged.

Patch 64 is review-only: reuse the serializer's scratch buffer and append timestamps/integers directly, preserving byte-for-byte output. No code change has been committed for Patch 64 yet.


## Patch 64 implementation candidate — validation pending

Patch 64 is being implemented on top of Patch 63. It reuses the `writeRange` output string and appends timestamp/unsigned-number components directly, avoiding a fresh line string and `std::to_string`/timestamp return strings per cue. Existing public adapter APIs and output formatting semantics are preserved. Portable golden-byte tests cover Text, timestamped Text, SRT and WebVTT with boundary timestamps, including 99-to-100-hour rollover and maximum `uint64_t`, plus sink early-stop. Patch 63/run #367 remains the latest validated checkpoint until Patch 64's run succeeds.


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



## Patch 65 — serializer benchmark (implementation candidate; reliability validation pending)

- Added standalone files `Tools/SerializerBenchmark/main.cpp` and `README.md`; no production application path is changed.
- The benchmark-only legacy formatter recreates the pre-Patch64 segment serialization path based on the exact historical file at `01ef2daaf7dd4c7acd69ac6b7bb3fc55d9b832a4`; the optimized implementation uses the current production header.
- All four formats require complete-string byte equality plus non-allocating byte/hash parity before timing. Timed sink work is allocation-free; ordinary global C++ new/new[] allocation counting is performed separately.
- GCC 14.2 optimized C++17 and ASan/UBSan builds passed locally on Linux x86_64. The default 50,000-cue run and a smaller sanitized run passed all format parity checks.
- The reliability workflow now applies Patch 65 after Patch 64, verifies the benchmark C++ source through the code-source manifest, and adds Windows MinGW and Linux ASan/UBSan build/run parity smokes. The README is replayed with the patch but is intentionally outside the compiled-source manifest. No timing threshold is imposed.
- MSVC and user-hardware validation are outstanding. Patch 64/run #368 remains the last fully green CI checkpoint.
- Exploratory local allocations per serialization (pre-Patch64 → Patch64): Text 85,714 → 3; timestamped Text 250,000 → 4; SubRip 250,000 → 4; WebVTT 192,857 → 4. Timing spread was material; these values are not a cross-machine performance claim. The allocation counter covers ordinary C++ global new/new[] only, not aligned new or C allocation APIs.

## Patch 64 — serializer scratch-buffer reuse (CI-validated)

- [Run #368](https://github.com/soul7hu/WhisperDesktop/actions/runs/51105471575) succeeded; both Windows x64 and Linux ASan/UBSan jobs passed.
- Ordered patch replay 01–64 and exact source parity passed. New portable golden tests passed for all four formats, timestamp rollover, 100-hour output, maximum `uint64_t`, and sink early-stop.
- Windows DTW/ATL, DirectCompute, editor, application/managed interop, both optional Vulkan CLIs and both artifact uploads passed.
- The source archive packaging fix was verified: the nested source ZIP contains all seven current handoff files.
- Artifact IDs/digests, package entry lists and both engine executable hashes are recorded in `PROJECT-HANDOFF.md`.
- Patch 65 implementation is present as a candidate; see the section above. Patch 64/run #368 remains the latest fully green source checkpoint until the Patch 65 run succeeds.


### Patch 65 CI attempt #369 — superseded

Run #369 tested pre-correction commit `a6a49f2891e4ca2475f9091c57a3149a2aa2788b`. Patch replay through Patch 65 succeeded. The Windows job then failed at exact source-manifest parity because `Tools/SerializerBenchmark/README.md` was incorrectly listed as a compiled-source manifest entry; the Linux ASan/UBSan job and benchmark parity smoke passed. The source-only manifest correction is in commit `3026e165c47069f9d76b15dea4774ad9d64c9572`: main.cpp remains covered, README remains in the replay patch but not the source manifest. A new run is required against the corrected branch.

## December 22, 2026 — Patch 65 final CI status

Run #370: **SUCCESS**

- Workflow run: https://github.com/soul7hu/WhisperDesktop/actions/runs/51121714711
- Tested commit: `8b7a52475f97b2c31783d9ba818a720f287ff198`
- Run conclusion: `success`; all 2 workflow jobs completed successfully.
- Windows x64: passed, including clean patch reconstruction/replay through Patch 65, source manifest parity, MinGW serializer benchmark parity smoke, main application/examples build, and the remaining Windows workflow steps.
- Linux ASan/UBSan: passed, including sanitizer build/run of the serializer benchmark parity smoke and existing portable/management/Stage 3/engine-manifest suites.
- Run #369 remains a superseded attempt: its Windows source-manifest check failed because README.md had incorrectly been listed as a source entry. The correction is in the source-manifest scope and run #370 verifies it.
- Patch 65 is now fully validated by the repository reliability workflow. This does not constitute a manual test on the user's Windows/GPU machine or an audio-accuracy benchmark.

### Next test focus

Test user-facing engine selection/configuration and run lifecycle end-to-end. Add portable plan/selection tests for uncovered mappings; continue to require Windows CI for each source patch. Manual GPU, real-audio, playback and MSVC coverage remain outside hosted CI.


## December 22, 2026 — Patches 66–68 final validation

Reliability workflow [#373](https://github.com/soul7hu/WhisperDesktop/actions/runs/51146344607) succeeded for commit `39d193d7fdda87138664439014b5f9d7320b20b0`. Windows x64 job `157954959235` and Linux ASan/UBSan job `157954959774` both completed successfully.

- Patch 66: persisted main-screen engine selection, automatic Vulkan policy, strict explicit GGML/GGUF selection, and planner/dispatcher regression tests.
- Patch 67: CrispASR no longer overwrites the user's saved Whisper/Vulkan profile; switching back restores the previous Whisper engine choice.
- Patch 68: fixed the MSVC C2440 conversion in the strict engine diagnostic. The native application build passed.
- Clean replay through Patch 68, source parity, Windows portable/DTW/ATL/shader/editor/application/interop checks, both optional Vulkan CLI builds and both package uploads passed. Linux sanitizer suites also passed.
- Artifact IDs and SHA-256 values are recorded in `PROJECT-HANDOFF.md`. These checks do not replace manual Windows/GPU/audio testing.

## Patch 69 — classic whisper.cpp Vulkan settings (candidate)

Adds saved CPU-thread count (0 = CLI default) and GPU device index (-1 = automatic) for classic-GGML whisper.cpp Vulkan. The settings flow into one-shot and long-recording chunk runs; the device is included in resume identity. Automatic device selection retains the existing discrete-GPU retry behavior. A portable regression test checks `-t` and `-dev` argument construction and confirms that a manually chosen device is not automatically overridden. The GGUF/transcribe.cpp command protocol is unchanged. Patch 69 awaits full reliability workflow validation; Patch 68/#373 remains the latest green checkpoint. Physical GPU and real-audio validation remain outstanding.


### Patch 69 validation attempt #374 — test-fixture correction

Reliability run #374 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51153068938) reached the portable management-layer tests on both Windows and Linux. The only reported test failure was the new manual-device case: the fixture contained double-escaped newline sequences, so its synthetic SRT output contained literal backslash characters and was rejected by the existing SRT validator. The command assertions for `-t 6` and `-dev 1`, the device-list callback, and the one-process manual-device path completed without separate failures. Corrected the synthetic SRT fixture to use real C++ newline escapes in both the working test source and Patch 69 replay file. No production engine code changed in this correction. A fresh workflow run is required before Patch 69 can be marked green.


## December 22, 2026 — Patch 69 final validation (run #375)

Reliability workflow [#375](https://github.com/soul7hu/WhisperDesktop/actions/runs/51153679583) succeeded for `300f9c31145d6435d242b7ce6e50ee7689b6a464`. Both Windows x64 job `157980553206` and Linux ASan/UBSan job `157980553861` completed successfully.

- Windows clean replay through Patch 69 and exact source parity passed.
- Portable logic, serializer benchmark, DTW layout/reference/word-boundary, ATL lifetime, shader generation, source packaging, WebView2/editor checks, main app/example build and managed interop passed.
- Optional whisper.cpp Vulkan and transcribe.cpp Vulkan CLI builds passed. Windows x64 binaries and source ZIP uploaded successfully.
- Linux sanitized portable, serializer benchmark, management-layer, engine manifest and Stage 3 suites passed.
- Artifacts: `WhisperDesktop-test-x64` ID `17589310717`, SHA-256 `5961e01c99d1daffa846c98e108951407caefae65d44e7eeb97170040b4ac751`; `WhisperDesktop-test-source` ID `17589515441`, SHA-256 `7c74968ea41296a838100ac4bda50ca5769a496ad3c2b264c0735e2dd369df3b`. Both expire January 21, 2027.
- Manual Windows/GPU/audio testing remains outstanding.

## Patch 70 — transcribe.cpp GGUF Vulkan options (candidate)

Adds separate persisted GGUF thread/device settings, engine-aware options-dialog title/selection, and `--threads N` / `--device N` command construction for the pinned transcribe.cpp CLI. Default thread count (0) and automatic device (-1) must be omitted from the command. Regression tests cover default omission and explicit values in both the command builder and engine adapter. The chunk resume profile already includes the common thread/device values. Patch 70 requires full reliability workflow validation; Patch 69/#375 is the latest green checkpoint.


## December 22, 2026 — Patch 70 final validation (run #376)

Reliability workflow [#376](https://github.com/soul7hu/WhisperDesktop/actions/runs/51158691925) succeeded for `4f9151d7552236f9f0586811a86350118ea0b82b`. Both Windows x64 job `157997917814` and Linux ASan/UBSan job `157997918354` completed successfully.

- Windows clean replay through Patch 70 and exact branch/source parity passed.
- Main application, managed interop, whisper.cpp Vulkan CLI and transcribe.cpp Vulkan CLI builds passed.
- Windows portable/DTW/ATL/VAD/shader/WebView2/editor checks passed; both source and x64 artifacts uploaded.
- Linux portable, serializer benchmark, management layer, engine manifest and Stage 3 tests passed under ASan/UBSan.
- Artifacts: x64 ID `17588434394`, SHA-256 `3596d29b2599a7466924b3dcecc73569ba534be81ec218cf9852925432f70704`; source ID `17591065584`, SHA-256 `e98e5c38c824d5e6f9f97e0d15010e408f0228d5e3eda9e2fe49ad99c0c50d88`. Both expire January 21, 2027.
- Manual Windows/GPU/audio testing remains outstanding.

## Patch 71 — CrispASR options access from the transcription screen (candidate)

Adds a second entry point to the existing CrispASR settings dialog. A small shared opener is implemented alongside the existing dialog in `LoadModelDlg.cpp`, declared in `CrispAsrOptions.h`, and called by both the model-selection screen and transcription screen. The CrispASR options button is visible only when CrispASR is selected and is included in the running-job pending control set. Existing control IDs, saved registry keys, validation and dialog implementation are reused. Patch 71 awaits clean replay and full reliability workflow validation; Patch 70/#376 is the latest green checkpoint.


### Patch 71 replay repair — workflow #377

Reliability run #377 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51161890805) passed the Linux ASan/UBSan job and Windows portable tests, then stopped at the clean-source replay of `patches/71-crispasr-options-access.patch`. The failing hunk attempted to add `Examples/WhisperDesktop/CrispAsrOptions.h` to `patches/expected-files.txt`. The clean-build workflow copies the candidate branch's `patches/expected-files.txt` into the temporary build tree before replaying the patch stack, so the new entry is already present at that point. The hunk is therefore redundant and fails on duplicate context. Removed only that expected-files diff from Patch 71's replay file; the manifest entry remains in the branch for source parity, and the new header's add-file hunk remains in Patch 71. No production C++/resource code changed in this repair. A fresh workflow run is required.


## December 22, 2026 — Patch 71 final validation (run #378)

Reliability workflow [#378](https://github.com/soul7hu/WhisperDesktop/actions/runs/51163163232) succeeded for `4b301a8f0adc0b9cf80685242a488b6e27c8c479`. Both Windows x64 job `158013438612` and Linux ASan/UBSan job `158013439333` completed successfully.

- Patch 71's corrected replay applied cleanly; exact source parity passed.
- Windows portable/serializer/DTW/ATL/VAD/shader/editor gates passed, as did the main application and managed interop builds.
- Both optional Vulkan CLI builds, Windows binary collection, source ZIP upload and x64 binary upload passed.
- Linux portable, serializer benchmark, management-layer, engine manifest and Stage 3 sanitizer suites all passed.
- Artifacts: x64 ID `17593826287`, SHA-256 `d11572f79307c9d8ff594c962b9b4c424f06d04eda322b23beb3f7b790b1ae7c`; source ID `17593547119`, SHA-256 `d38a6519aa700a87d25087f37a5e41b1708dc88b8b89da1bea13e83a5892b2c3`. Both expire January 21, 2027.
- The #377 replay failure was isolated to a redundant manifest hunk and corrected before #378. It did not require a production-code change.
- Manual Windows/GPU/audio testing remains outstanding.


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


 
## Patch 73 final test status — workflow #382

- Status: **PASS**. [Workflow #382](https://github.com/soul7hu/WhisperDesktop/actions/runs/51177979407) completed on repaired candidate `f9c86bf4e51d330ce4079e3e10ab4ae8b96b979d`.
- Windows x64 job `158064769608`: all steps passed, including clean patch-stack replay and exact source parity; portable logic; serializer; DTW; ATL; ONNX/VAD; DirectCompute shader compile/table generation; WebView2/editor; app and interop builds; whisper.cpp Vulkan CLI; transcribe.cpp Vulkan CLI; binary collection; source and x64 artifact uploads.
- Linux ASan/UBSan job `158064768884`: all steps passed, including the stateful management-layer transition tests, serializer parity, engine manifest, and Stage 3 tests.
- Artifacts: x64 ID `17599091993`, 39,509,387 bytes, SHA-256 `93a613e1b7fc358d67a67ce6c6568fcd9f786b30c8a4564f6c9f8674363ab263`; source ID `17599846836`, 14,031,584 bytes, SHA-256 `576b31678fca6dbc068b035b32a36f264f8d350d27dcb208b825d7e2d05ba91b`. Expiration: January 21, 2027, approximately 22:02 UTC.
- Still untested locally: interactive switching and registry persistence in the Windows app; RTX 3050 Ti enumeration/inference; real-audio quality and playback. These remain explicit manual release gates and must not be inferred from hosted CI.

 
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

- Test evidence split: (a) Windows interactive validation is marked user-reported complete, with no supplied per-test artifacts; (b) hosted CI is separately recorded by the run IDs above and must be marked complete only after GitHub reports final conclusions. The newly packaged ZIP itself still needs an install check.

## Final package prerequisites and readme update — December 23, 2026

- Added the optional-engine Microsoft Visual C++ x64 runtime prerequisite to `Examples/WhisperDesktop/Readme.txt` in commit `38fdf074039282724da702c94b1b91ea38572bef`. The note names the Microsoft Visual C++ 2015–2022 Redistributable (x64) and links to Microsoft's official `vc_redist.x64.exe` download. This applies only to optional `whisper-cli.exe` and `transcribe-cli.exe`; the Built-in Whisper DirectCompute path is separate.
- Evidence for the prerequisite came from PE import inspection of the actual packaged binaries: the optional classic and GGUF CLIs import Microsoft C++ runtime DLLs plus `vulkan-1.dll`; the app executable and `Whisper.dll` do not import those optional CLI runtime DLLs.
- The preceding package candidate `e4724d37500a2209f66ea19707b953fd9f7a0ce7` passed both final workflows: Build Examples run #10 at `https://github.com/soul7hu/WhisperDesktop/actions/runs/51224140521` and Reliability test build #388 at `https://github.com/soul7hu/WhisperDesktop/actions/runs/51224140592`. Both workflows completed successfully; Linux ASan/UBSan completed all 14 steps.
- The release artifacts from run #10 were downloaded and inspected. `WhisperDesktop.zip` had the app, `Whisper.dll`, `Readme.txt`, the full MPL-2.0 `LICENSE`, ONNX Runtime DLLs, pinned Silero VAD model, full ONNX Runtime MIT notice, engine manifest, both optional Vulkan CLIs and their license files. `main.zip` included `main.exe`, `Whisper.dll`, `Readme.txt`, and `LICENSE`. Both optional CLI hashes matched `engines.manifest`; both ZIP checksums matched `SHA256SUMS.txt`; the app and engine version metadata remains 1.0.0.0.
- Exact artifact IDs from run #10: release-ready bundle `17617382583`, app files `17617981467`, companion main files `17618270805`. Expiry was 2027-01-22. These artifacts are the `e4724d3` candidate and do not yet include the newer runtime-prerequisite readme line.
- Commit `38fdf074039282724da702c94b1b91ea38572bef` triggered Build Examples run #13 and Reliability test run #391. Both completed successfully; see the closeout section below for job and artifact evidence.
- No public tag or release was created. The existing public `v1.0.0` release and `master` were left untouched; `master` remains `b90dbff945b284460d75eb6087b29cd55e5d868c`.
- Final acceptance still includes: install the exact newest packaged ZIP on Windows, confirm both optional CLI folders are found, and verify any real inference/audio/GPU behavior. Hosted CI validates builds/package integrity; it does not prove real RTX 3050 Ti inference or real audio quality.

- Keep the e4724d3 full-green evidence distinct from the current `38fdf074` rerun. Do not mark the latter successful until GitHub closes both workflows and produces final artifacts.

## Final readme-updated release package — December 23, 2026

- Readme prerequisite commit: `38fdf074039282724da702c94b1b91ea38572bef`. `Examples/WhisperDesktop/Readme.txt` now states that the optional classic whisper.cpp and transcribe.cpp command-line engines require the Microsoft Visual C++ 2015–2022 Redistributable (x64) if it is not already installed, with Microsoft's official download link. This does not apply to the in-process Built-in Whisper DirectCompute path.
- Release workflow [#13](https://github.com/soul7hu/WhisperDesktop/actions/runs/51227195405) completed successfully against commit `38fdf074039282724da702c94b1b91ea38572bef`. It built the app, both pinned optional Vulkan CLIs, assembled `WhisperDesktop.zip` and `main.zip`, verified both package contents and licences, verified `engines.manifest`, generated `SHA256SUMS.txt`, and uploaded the release-ready artifact. The release attach step was skipped because this was a branch push, not a published-release event.
- Release-ready artifact ID `17619935179` (`WhisperDesktop-release-x64`), size 39,660,411 bytes, expires 2027-01-22 02:31:18 UTC. Separate app artifact ID `17620020496` (`WhisperDesktop-x64`), 39,515,583 bytes; companion main artifact ID `17619855337` (`main-x64`), 502,155 bytes. Artifact expirations are in the same 2027-01-22 window.
- Downloaded outer bundle inspected locally. `WhisperDesktop.zip` contains 15 files including `WhisperDesktop.exe`, `Whisper.dll`, app `Readme.txt`, the full MPL-2.0 `LICENSE`, ONNX Runtime DLLs, pinned Silero VAD model, full ONNX Runtime MIT licence in `THIRD_PARTY_NOTICES.md`, `engines.manifest`, classic `vulkan/whisper-cli.exe` and its licence, and `gguf-vulkan/transcribe-cli.exe` plus its licence files. `main.zip` contains `main.exe`, `Whisper.dll`, `Readme.txt`, and `LICENSE`.
- Inner archive SHA-256 values from `SHA256SUMS.txt` were recomputed and match: `WhisperDesktop.zip` `f41bd616988c9ee3fa62f8b993a4a7a66b6527c3a95276692387c8736222bf1e`; `main.zip` `e8f9891bc5acb1911c9c3e67dbccd26e291b42c793804251888bf98d1bf58585`. Both optional CLI executable hashes match the manifest: classic `0c21256b26cb063cbbdc6b1dedcbc65cf061c52c9a37ce458b8579dff8abf2a8`; GGUF `b3da532fe79e80c641183555b86750c8a2284b7e8e9647bc10b7673587858750`.
- The packaged app executable reports FileVersion and ProductVersion `1.0.0.0`. The branch still preserves the project version set on `master`; no version bump was made.
- Reliability workflow [#391](https://github.com/soul7hu/WhisperDesktop/actions/runs/51227195422) for the same commit is still running at this handoff checkpoint: Linux ASan/UBSan completed successfully; Windows completed all previous steps through the classic Vulkan CLI and is in the isolated transcribe.cpp GGUF CLI build. Do not mark the entire reliability workflow green until it completes.
- No tag or public release was created. The existing public `v1.0.0` release and `master` were not changed. `master` remains `b90dbff945b284460d75eb6087b29cd55e5d868c`.
- User reported completing the prior interactive Windows validation. This conversation did not include per-engine logs, GPU telemetry, screenshots or audio samples, so keep that as user-reported status rather than claiming independent verification. The newly packaged ZIP itself still requires an install check before publication.

- Both run #13 (release packaging) and run #391 (reliability) are complete and green. Real inference/device/audio checks remain separate from hosted CI; the earlier interactive Windows validation is user-reported only.

## Final package and reliability closeout — December 23, 2026

- Reliability workflow [#391](https://github.com/soul7hu/WhisperDesktop/actions/runs/51227195422) completed successfully against `38fdf074039282724da702c94b1b91ea38572bef`: Windows job `158231391923` passed all 25 steps; Linux ASan/UBSan job `158231392400` passed all 12 steps. Clean replay of Patches 1–74, exact source parity, native app/interop builds, DirectCompute shaders, both optional Vulkan CLIs, portable tests, management tests, serializer parity, engine-manifest tests and Stage 3 tests all passed.
- Run #391 artifacts: x64 ID `17619207907` (39,514,845 bytes; SHA-256 `c5cecccdaa1802d40ae613e1ade7f2cb29d5fa7144333cc22da9a40bdf4c03e8`); source ID `17620022007` (14,072,125 bytes; SHA-256 `670c2a0f551f3ab7e2a1bd6b0b0a560f4a79e66dd2b47f9907e4f2a0ec89692c`).
- Release workflow [#13](https://github.com/soul7hu/WhisperDesktop/actions/runs/51227195405) completed successfully against the same commit and uploaded `WhisperDesktop-release-x64` artifact ID `17619935179` (39,660,411 bytes; SHA-256 `8ffe26e7ce4ec262501226a07dcb14006b9c02a17bb9db30e642f070e7e9648e`). Separate artifacts: `WhisperDesktop-x64` ID `17620020496`; `main-x64` ID `17619855337`.
- The release ZIP was downloaded and inspected. Its outer hash matches the artifact digest; its inner app/main ZIP hashes match `SHA256SUMS.txt`; both optional Vulkan executable hashes match `engines.manifest`. The 15-file app archive contains the app, required ONNX/VAD assets, complete project/third-party notices, updated readme, engine manifest and both optional CLIs with licenses. `main.zip` contains the executable, library, readme and license. App version is `1.0.0.0`.
- Both workflows are green; do not retain the earlier 'run #391 still running' checkpoint as current status. No public tag/release was created; `master` and the public `v1.0.0` release remain untouched.
- Remaining manual acceptance: install this exact run #13 ZIP on Windows, confirm optional CLI discovery, and perform any required live inference/GPU/audio checks. The earlier general Windows validation was user-reported and is not independent proof that this newly packaged ZIP installs successfully.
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

## Patch 75 — first CI result and patch-replay correction (December 23, 2026)

- Candidate commit: afc38697355f3c319ab147b4f456927bb0d46395.
- Reliability workflow #394: https://github.com/soul7hu/WhisperDesktop/actions/runs/51306980922.
- Linux ASan/UBSan job 158496049593: passed all 12 steps, including the newly expanded management-layer planner matrix.
- Windows job 158496049009: portable tests and .NET/MSBuild setup passed; clean-source preparation failed while applying patches/75-engine-readiness-preflight.patch. The failure was an unmatched second hunk in Examples/WhisperDesktop/TranscribeDlg.cpp after the preceding helper insertion. Windows source-parity and application build steps were not reached.
- Classification: patch packaging/replay failure only. There is no Windows app-build result for this candidate.
- Repair: merged the readiness-helper insertion and the following updateEngineSelectionControls() refresh into one contiguous unified-diff hunk. Corrected Patch 75 blob: 1693bce3575e0542405c4d9e6f20a6a8d7d274f1. The follow-up commit must receive a fresh reliability run before Patch 75 can be accepted.
- The Build Examples run #16 (51306945632) was still in progress at the time of this log update; its result must be inspected separately.


## Patch 75 corrected replay verification — December 23, 2026

- Current candidate commit: `1243e06fb9e2f8a832e846900ee17e7e30f01058`.
- Reliability workflow #395: https://github.com/soul7hu/WhisperDesktop/actions/runs/51307923041.
- Passed at the last check: clean replay of all numbered patches through Patch 75; exact reconstructed source parity; serializer benchmark; DTW capture layout and reference/word-boundary regressions; ATL/CComObject lifetime smoke; ONNX Runtime and Silero VAD setup; DirectCompute shader compile; embedded shader regeneration; WebView2 restore; transcript editor JavaScript validation; WhisperDesktop and main examples build; managed interop; package source ZIP staging; Linux ASan/UBSan and all Linux portable tests.
- Windows was still building the optional whisper.cpp Vulkan CLI at the last check. The GGUF transcribe.cpp CLI, final binary collection/upload, and terminal workflow conclusion are pending. Do not mark Patch 75 fully CI-verified until every required job and step finishes successfully.
- Build Examples workflow #17 also ran against this candidate: its main application build had passed, while the optional whisper.cpp Vulkan build was still running at the last check.
- Initial Reliability #394 replay failure and its cause are retained above; #395 is the corrected candidate run.


## Patch 75 — fully CI-validated

- Reliability workflow [#395](https://github.com/soul7hu/WhisperDesktop/actions/runs/51307923041) passed its Windows x64 job (28/28 steps) and Linux ASan/UBSan job (14/14 steps) against corrected candidate `1243e06fb9e2f8a832e846900ee17e7e30f01058`.
- Build Examples [#17](https://github.com/soul7hu/WhisperDesktop/actions/runs/51307923026) passed all 20 steps, including main app, both optional Vulkan CLIs, ZIP verification and release artifact upload.
- Patch 75 engine readiness is now hosted-CI validated; live device/GPU/audio testing remains separate.

## Patch 76 — model catalogue verification tests (CI pending)

- Added the WTL-free `ModelCatalogue.h` with seven immutable GGML catalogue entries pinned to a single Hugging Face revision, full SHA-256 values, source attribution and MIT licence metadata.
- Management-layer tests cover uniqueness, record integrity, pinned URL/revision enforcement, valid file naming, file-size bounds, magic/format checks, full digest matching and rejection of invalid records.
- Windows app project/filter registration and clean-patch replay were updated. The reliability workflow applies Patch 76 after Patch 75.
- CI must pass clean replay, source parity, Windows/MSVC and Linux ASan/UBSan before this foundation is accepted. No download/install/UI/removal result is claimed yet.


## Patch 76 — final CI closeout

- Reliability #396 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51364668680): Windows x64 28/28 and Linux ASan/UBSan 14/14 succeeded. Patch 76 clean replay/source parity and model catalogue tests passed.
- Build Examples #18 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51364668628): all 20 steps succeeded, including app, two optional Vulkan CLIs, package checks and artifacts.
- CI artifacts: x64 17678380527 / 39,516,969 bytes / b4fc21f61b23a66e252581f5238ec71a5fc731d22fad98a3d022a4fb6c3494da; source 17678585404 / 14,111,978 bytes / f5129641a011c2fd9506ae42528310acb683756360e6e9e677964eebe42c77be.
- Release bundle #18: 17677826531 / 39,662,413 bytes / 7a8739d3b972a61abc4baca9b4ac531eb8488535270296b07a8f4c6d9b36f256. Its build predates Patch 77's stricter no-model package rule.

## Patch 77 — validation pending

- Added portable declared-length, streamed-byte and final-size policy tests for managed model downloads.
- Added Windows downloader that only accepts known catalogue IDs, downloads from the pinned HTTPS source into a unique sibling temporary file, checks cancellation and size limits, verifies complete SHA-256/format, and atomically publishes without replacing any existing path.
- Removed Silero VAD model weights from the app release and reliability test package. The standard bundle now enforces no .bin, .gguf, or .onnx models and no CrispASR/unexpected executable.
- README and VAD UI explain that local VAD model selection is required. ONNX Runtime runtime DLLs remain. The three bundled engine paths are first-class peers: built-in DirectCompute, classic whisper.cpp Vulkan and transcribe.cpp GGUF/Vulkan.
- Await clean replay/source parity, Linux ASan/UBSan, Windows/MSVC, release ZIP content checks and artifact upload. No UI/download claim is made; user-triggered manager controls follow.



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



## Patch 77 — final validation and package inspection

- Reliability #400 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51388296406): success, Windows x64 28/28 and Linux ASan/UBSan 14/14.
- Build Examples #22 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51388296265): all 20 steps passed, including the two optional Vulkan CLI builds, ZIP assertions and artifact uploads.
- Reliability artifacts: x64 17687162129 / 37,572,547 bytes / 0b921dbfc3e478adef4c8246d717e24937199471c3ab6e5035ae2c75d0fdfaa7; source 17688380471 / 14,127,702 bytes / b4f591ab2e61f35d5e2caba4b6176d52aed4d66037708dcbc86c4f105da3931f.
- Release ZIP outer SHA-256: 7568bed284372acc5d43c3c8d94d54d84a3aaf95bc686a75dcf1665f63071bb3. Inner app SHA-256: 3994c836bad22ea8fbb4b3c522a026d323768340f9c13f3c90680289a8420074; main SHA-256: 4d3c33468eadcb84fb2266850e0b1766ebc8cda5da7f75466c0f1523746f18ba. All match the downloaded ZIP's checksum file.
- Inspected app archive has exactly the three allowed executables and no `.bin`, `.gguf`, `.onnx`, or CrispASR executable. Both manifest CLI hashes match actual binaries.
- Patch 77 is now CI-validated. Remaining Model Manager work is user-facing installed inventory, explicit Download/Cancel, Use selected, licence/source display and safe managed-only removal/update. Manual model paths remain untouched.
- Real Windows install, GPU inference and representative-audio acceptance remain open.



## CUDA feasibility audit — source review only — December 23, 2026

- Reliability workflow #411 passed: Linux AddressSanitizer/UBSan 14/14 steps; Windows x64 29/29 steps. [Run #411](https://github.com/soul7hu/WhisperDesktop/actions/runs/51424829643).
- Build Examples #33 passed: 20 successful steps (GitHub reports one conditional/skipped step). [Run #33](https://github.com/soul7hu/WhisperDesktop/actions/runs/51424829723).
- The subsequent CUDA feasibility review inspected the pinned upstream CMake/build configuration and current engine source/build/locator paths. It is source-review evidence only, not a build or GPU test.
- Finding: classic whisper.cpp v1.9.6 has a credible Windows/MSVC CUDA path through `GGML_CUDA`; CUDA 12.4 with architecture 86 is a plausible RTX 3050 Ti prototype target. Built-in Whisper is DirectCompute-only. Pinned transcribe.cpp exposes `TRANSCRIBE_CUDA` but explicitly documents Linux + nvcc; its Windows guide covers CPU/Vulkan only, so Windows CUDA remains unproven and must not be presented as ready.
- No application code, workflow build flags, package contents, engine defaults or runtime loading behavior changed during this audit. Next validation must be a separate classic whisper.cpp CUDA prototype while preserving the existing Vulkan binary.


## Patch 79 — portable engine/backend capability contract (validation pending)

- Added WTL-free capability/readiness matrix tests for the three first-class engines and their platform/backend combinations.
- Tests cover unsupported engine/backend pairs, missing executable, model incompatibility, missing runtime, missing driver, missing device, and CPU readiness without GPU dependencies.
- Added the new header to the Windows app project and filters; clean replay applies Patch 79 after Patch 78.
- No CUDA build or GPU inference is part of Patch 79. Await Reliability workflow clean replay, source parity, Windows/MSVC and Linux ASan/UBSan results before accepting the contract.


## Patch 79 — final hosted CI result (December 23, 2026)

- Candidate/validated commit: `677befe61d0b3ef09c57d39c3468767e7b8c1ea8`.
- Reliability workflow [#416](https://github.com/soul7hu/WhisperDesktop/actions/runs/51430508786): Windows x64 29/29 steps passed; Linux AddressSanitizer/UBSan 14/14 steps passed. Clean numbered-patch replay, exact source parity, Windows application/examples build and portable sanitizer suite passed.
- Build Examples [#38](https://github.com/soul7hu/WhisperDesktop/actions/runs/51430508704): 20 successful steps; one conditional step was skipped; no failures. Main release x64 build and optional whisper.cpp Vulkan build completed.
- Patch 79 is CI-validated. This is not a CUDA build, runtime scan, GPU inference or performance result. Existing Vulkan and Built-in DirectCompute paths were not modified by the capability contract.
- Next implementation needs dedicated mapping tests, backend-specific CUDA process parsing/device selection, backend-aware checkpoint identity and child-process-only runtime environment. Real RTX 3050 Ti inference and same-input CUDA/Vulkan benchmark remain mandatory before any default change.


## Patch 80 — engine/backend mapping tests (CI pending)

- Added portable tests for concrete engine-kind and persisted-choice mappings into the Patch 79 engine-family/backend types.
- Tests verify Built-in/DirectCompute, classic whisper.cpp/Vulkan, transcribe.cpp/Vulkan, external CrispASR exclusion, AutoVulkan policy separation, Legacy resolution requirement, backend Automatic separation, unsupported Windows transcribe.cpp CUDA and unsupported Built-in CPU.
- Asserted persisted EngineChoice values remain 0–4. No registry migration or UI/runtime dispatch changed.
- Reliability and Build Examples must pass clean patch replay, exact source parity, Windows/MSVC and Linux ASan/UBSan before Patch 80 is accepted.


## Patch 80 — second replay failure (December 23, 2026)

- Reliability [#419](https://github.com/soul7hu/WhisperDesktop/actions/runs/51437970691): Windows clean replay failed again at `patches/80-engine-backend-selection-mapping.patch:182`; Linux ASan/UBSan passed 14/14. The Windows build/source-parity gates were not reached.
- Root cause: the previous hunk-count correction missed the final hunk. It declared 3 old / 4 new lines but contains 2 old / 3 new lines. This is patch syntax/packaging, not a source compile or runtime test failure.
- Corrected final hunk metadata to `@@ -196,2 +196,3 @@`. Recount all hunks programmatically before retrying. Patch 80 is still pending a fresh full green run.
- Build Examples #41 (`51437970641`) was still in progress at the time of this note; do not count it as passed.


## Patch 80 third replay failure and correction (December 23, 2026)

- Reliability #420 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51438586265): Windows clean replay applied Patches 01–79, then Patch 80 failed to apply three hunks. Linux ASan/UBSan passed 14/14; Windows source parity and build were not reached.
- The expected-files manifest and reliability workflow hunks belonged to the branch-side replay harness, not the clean product-source worktree reconstructed from pinned master. Removed them from the numbered source patch; the branch manifest/workflow continue to be updated directly by the candidate commit.
- Re-anchored the mapping-test insertion to the stable main() function and Patch 79's capability-test registration. All remaining hunk counts pass a programmatic audit. Fresh clean replay/build is still required.
- Build Examples #42 (51438586304) was in progress at the time of this note; do not count it as passed.


## Patch 80 fourth replay failure and correction (December 23, 2026)

- Reliability [#421](https://github.com/soul7hu/WhisperDesktop/actions/runs/51440744855): Linux ASan/UBSan passed 14/14; Windows clean replay applied Patches 01–79, then Patch 80 failed at `Tools/PortableTests/ManagementLayerTests.cpp:585`. Windows source parity and build were not reached.
- Root cause: the Patch 80 hunk incorrectly marked the existing `main()`, brace and Patch 79 test call as added lines rather than context. The line-count audit passed but could not detect this semantic context mistake.
- Corrected those three lines to context and retained only the new mapping-test registration as an addition. Programmatic recount confirms 3 old / 44 new lines for the corrected hunk.
- Fresh clean replay and all Windows build gates are still required. Build Examples #43 is tracked separately and must be checked independently.


## Patch 80 fifth replay failure and line-anchor correction (December 23, 2026)

- Reliability #422 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51441397969): Windows clean replay applied Patches 01–79, then Patch 80 failed at `Tools/PortableTests/ManagementLayerTests.cpp:585`. Linux ASan/UBSan passed 14/14; Windows source parity and build were not reached.
- Root cause: the insertion hunk used line 585 from the final branch tree, where the 40-line new mapping test already precedes `main()`. In the Patch-79-only clean replay tree, `main()` is at line 545. Context lines were correct; the pre-change line anchor was wrong by 40 lines.
- Corrected the hunk header to `@@ -545,3 +545,44 @@`. This is a patch coordinate correction only; no C++ behavior changed.
- Build Examples #44 was still running at this checkpoint; its result must be checked separately. Fresh Reliability replay remains mandatory.


## Patch 80 sixth replay failure and coordinate fix (December 23, 2026)

- Reliability #423 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51442183034): Windows clean replay applied Patches 01–79, then failed applying Patch 80 at Tools/PortableTests/ManagementLayerTests.cpp:545. Linux ASan/UBSan passed 14/14; Windows parity/build were not reached.
- Root cause: Patch 80 first inserts one additional include line at the top of this same file (hunk @@ -1,5 +1,6 @@). The later hunk therefore needs different old/new coordinates. Its old-side coordinate is 545, but its new-side coordinate must be 546. The prior correction changed the old-side anchor to 545 but left the new-side anchor at 545.
- Corrected the header to @@ -545,3 +546,44 @@. No C++ logic changed. Require a fresh clean replay, source parity, Windows/MSVC build, Linux sanitizer pass and independent Build Examples result before accepting Patch 80.
- Build Examples #45 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51442183077) was still running; app and ComputeShaders builds had passed, while whisper.cpp Vulkan was in progress.


## Patch 80 seventh replay failure and correction (December 23, 2026)

- Reliability #427 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51443329875): Patches 01–79 applied. Windows portable tests passed; Linux ASan/UBSan passed. Patch 80 failed at `Tools/PortableTests/ManagementLayerTests.cpp:545`; Windows source parity and MSVC build were not reached.
- Corrected the prior diagnosis: the target tree is post-Patch-79, before either Patch 80 hunk. The final branch's `main()` at line 585 includes both Patch 80 changes: 40 lines for the mapping test before `main()` and one include line at the top. Removing both places target `main()` at 544. Patch 80's include hunk shifts the new-file coordinate to 545.
- Updated the later hunk from `@@ -545,3 +546,44 @@` to `@@ -544,3 +545,44 @@`. Patch-coordinate-only change; no C++ logic changed. Fresh clean replay, source parity, Windows/MSVC, Linux sanitizer and Build Examples validation are mandatory.
- Corrected patch commit: `ec9202e14060a10d2f5145093bf4ca8ca1bf98a2`. Build Examples #46 passed on the preceding commit; verify the fresh run for this correction.


## Patch 80 eighth replay failure and source-verified correction (December 23, 2026)

- Reliability #431 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51445634133): Windows clean replay applied Patches 01–79 and passed the portable tests, then Patch 80 failed at `Tools/PortableTests/ManagementLayerTests.cpp:544`. Linux ASan/UBSan passed. Source parity and MSVC build were not reached.
- The previous seventh-failure calculation was wrong. Instead of deriving the line from the final branch, inspected the exact post-Patch-79 source at commit `677befe61d0b3ef09c57d39c3468767e7b8c1ea8`: `int main()` is line 546. Since Patch 80 first inserts one include line in the same file, the corresponding new-side coordinate is 547.
- Corrected the hunk to `@@ -546,3 +547,44 @@` in commit `ddd444ae4c00428224ca33326d98794b9a1c9040`. This changes patch coordinates only, not implementation or test logic.
- Reliability must be rerun against the final docs-updated HEAD. Build Examples #53 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51445634108) was still compiling the whisper.cpp Vulkan tool; app and ComputeShaders steps had passed. Do not count it as passed until its workflow completes successfully.
- Patch 80 remains unvalidated. Require clean replay, source parity, Windows/MSVC, Linux ASan/UBSan and independent Build Examples success before Patch 81.


## Patch 80 ninth replay failure and test-harness redesign (December 23, 2026)

- Reliability #435 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51447317616): clean replay again failed on the test-file hunk at `ManagementLayerTests.cpp:546`. Windows portable tests and Linux ASan/UBSan passed; source parity and MSVC were not reached.
- Stop trying to repair this by adjusting line numbers. Removed the fragile 40-line insertion before `main()` and its test-registration hunk.
- Regression checks are now compile-time `static_assert`s in `EngineBackendSelection.h`; the portable management-layer test includes that header, so its normal compile validates mappings, policy statuses, Windows CUDA support boundaries and persisted choice values without modifying `main()`.
- Redesign commit: `4d7fbcfb4f189d9461e0652f13aac95709967986`. No runtime behavior or mapping semantics changed.
- Fresh Reliability replay and independent Build Examples are required. Patch 80 remains unvalidated; Patch 81 remains blocked.


## Reliability #440 — Patch 80 parity diagnosis and correction (2026-12-23)

- Run: https://github.com/soul7hu/WhisperDesktop/actions/runs/51449234148
- Diagnostic instrumentation commit: `b85167538bb3b970870d9d3c6a2ae0e24da710a9`
- Linux AddressSanitizer/UBSan: **passed**.
- Windows portable tests: passed earlier in the job; clean-source parity then failed.
- Exact mismatch: `Tools/PortableTests/ManagementLayerTests.cpp`, first differing line 545. Branch had `static void testEngineBackendSelectionMapping()`; replay had `int main()`. Branch had 1269 lines; replay had 1228.
- Root cause: Patch 80 had moved mapping coverage to compile-time `static_assert` checks in `EngineBackendSelection.h`, but the now-redundant 40-line runtime test and its `main()` registration were accidentally left in the branch and not represented in the patch replay.
- Correction: removed the redundant function and call in commit `1385382634a6b54481f194a9a6dc5ac1c49dc693`. The compile-time assertions remain; runtime behavior is unchanged.
- Status: **Patch 80 not yet validated.** A new full Reliability run and Build Examples validation must pass on the final docs-updated HEAD. Patch 81 remains blocked.


## Patch 80 final green validation — 2026-12-23

Final tested HEAD: `6212a3fb549e5a802cc75c53efa5ea0bd5afa66c`.

- Reliability run #441: https://github.com/soul7hu/WhisperDesktop/actions/runs/51449809626 — **success**.
  - Windows clean-source patch replay/parity and Windows validation/build job: passed.
  - Windows portable tests: passed.
  - Linux ASan/UBSan: passed; portable, management-layer, Stage 3 and engine-manifest suites reported passing.
- Build Examples #62: https://github.com/soul7hu/WhisperDesktop/actions/runs/51449809705 — **success**.
  - Release x64 WhisperDesktop build and packaging: passed.
  - whisper.cpp Vulkan and transcribe.cpp GGUF Vulkan builds/package checks: passed.
  - Release artifacts uploaded.

Conclusion: Patch 80 is **validated** at this tested commit. This does not claim real-device GPU inference or CUDA runtime validation; those remain outstanding acceptance work.

## Patch 82 — backend-aware executable locator validation (2026-12-24)

- Product implementation: `546c594ea846aac0c5328f686a2b1546e47537e8`.
- Patch 82 initially failed Reliability #449 during clean-source replay because its numbered patch redundantly contained changes to the branch-side `patches/expected-files.txt` and `.github/workflows/reliability-test.yml` files. These are replay-harness inputs already updated directly on the branch; they must not be replayed as product-source patch hunks.
- Removed only those two redundant diff blocks from `patches/82-engine-binary-locator-integration.patch`; correction commit: `a55208e41ca425e6994d09c851c2edf7aeb6450b`. Product C++ source and regression tests were unchanged.
- Reliability #450: https://github.com/soul7hu/WhisperDesktop/actions/runs/51466339514 — **success**. Linux ASan/UBSan job and Windows clean-source patch replay/source parity/validation/build job passed.
- Build Examples #72: https://github.com/soul7hu/WhisperDesktop/actions/runs/51466339492 — **success**. Release x64 application build and packaging passed.
- Patch 82 is CI-validated on the correction commit. Validation covers clean patch reconstruction, portable tests/sanitizers, Windows build and release packaging. It does not cover real-device Vulkan inference, CUDA build/runtime, or GPU performance.

## Patch 83 — initial validation failure and patch correction (2026-12-24)

- Initial implementation commit: `6810523e88881a04b152bc3e8607f65b2620c650`.
- Reliability run #51474842755: Linux **AddressSanitizer/UBSan job passed**. Windows clean-source replay failed while applying Patch 83, before source parity and MSVC build.
- Exact log: Git reported `error: corrupt patch at patches/83-evidence-based-engine-readiness.patch:143`. Patches 01–82 had applied successfully. This was a unified-diff hunk-count defect in the new patch's portable test insertion, not a C++ compiler/test failure.
- Corrected the hunk count from `@@ -249,5 +249,57 @@` to `@@ -249,7 +249,55 @@` in commit `923504c77ec8b1e3d8393c5cbad79a70908d349c`.
- Reliability #51475209466 was queued against the corrected commit at the time of this update. Do not mark Patch 83 complete until clean replay/parity, Windows build, Linux sanitizer suite and independent Build Examples all pass.
- Build Examples #51474842702 was still running against the previous commit `6810523e...`; its result must be checked separately and does not validate the corrected patch.
- No readiness implementation semantics were intentionally changed by the correction; it only repairs patch metadata/hunk counts.


## Patch 83 second replay correction — 2026-12-24

- Latest-head Reliability #51475280058: **failed**. Linux ASan/UBSan job: **passed** all portable, management-layer, engine-manifest and Stage 3 tests. Windows job: **failed** at clean-source patch replay, before source parity or MSVC compilation.
- Exact failure remained `error: corrupt patch at patches/83-evidence-based-engine-readiness.patch:143`.
- Recounting the patch found two still-invalid hunk headers: the include hunk declared 5/6 lines but contained 4/5; the test hunk declared 7/55 but contained 5/53. Corrected to `@@ -2,4 +2,5 @@` and `@@ -249,5 +249,53 @@` respectively.
- Patch-file correction commit: `2f68794753265dc27aa37623f49378625ce147d8`. A programmatic audit verified all five hunk headers now exactly match their body counts.
- The earlier correction commit `923504c77ec8b1e3d8393c5cbad79a70908d349c` was insufficient; retain both failures/corrections in the history.
- Patch 83 remains **not validated**. Require a fresh Reliability run and Build Examples run on the latest corrected/docs-updated HEAD. Do not infer success from the green sanitizer sub-job alone.


### Patch 83 replay correction — blank context lines (2026-12-24)

- Reliability run #51476173628 on HEAD `9159dd266522bbb97b79b0e0dc3d4d90db3b42aa`: Linux ASan/UBSan job **passed**; Windows clean-source replay **failed** at `corrupt patch at patches/83-evidence-based-engine-readiness.patch:148`.
- Root cause: two empty lines inside the final test hunk lacked the required leading context-space. The preceding 5/53 recount also excluded these context lines and the trailing context line.
- Corrected both blank lines to unified-diff context lines and set the hunk header to `@@ -249,7 +249,55 @@`. Programmatic audit confirms all five Patch 83 hunk headers match their actual old/new body counts.
- Patch-only correction commit: `cbb9ffffb0f7885c3d0ea77107f5b7b723da9ff4`; no product logic or test behavior changed.
- Fresh Reliability #51476817929 and Build Examples #51476817970 were triggered on this commit. At documentation time, Reliability was queued/running and Build Examples was in progress; results not yet known.
- Patch 83 remains **not validated** until the fresh full Reliability run (clean-source replay, source parity, Windows/MSVC, Linux sanitizers) and Build Examples both pass on the final documented HEAD.


### Patch 83 replay correction — missing terminal newline (2026-12-24)

- Reliability run #51476930257 on HEAD `878110d681832ef62b8a428e116b63afad27e199`: Linux ASan/UBSan suite **passed**; Windows clean-source replay **failed** at Patch 83 line 198.
- Root cause: Patch 83's final hunk counts were already correct (7 old / 55 new), but the patch file ended immediately after its final context line without a terminating newline. This caused Git to report a corrupt patch at EOF. This was not a further hunk-count mismatch.
- A temporary edit changed the final hunk to 6/54; a full recount showed this was wrong. It was immediately reverted. Final patch keeps `@@ -249,7 +249,55 @@` and adds the required final newline.
- Temporary commit: `ddfa4b42d776887dc9e64515c4837761a6a16aa5`; final patch correction: `e9b870f7fcc071cacb3eb1b92a161b9694bbdf18`.
- Post-correction audit: all five hunk headers exactly match actual old/new body counts; no malformed patch lines; file terminates with newline.
- New runs #51478168923 (Reliability) and #51478168969 (Build Examples) were triggered by the intermediate commit `ddfa4b42...`; they do **not** validate the final newline fix. Await fresh runs on final documented HEAD.
- Patch 83 remains **not validated** until the final-head Reliability workflow completes clean-source replay, parity, Windows/MSVC and Linux sanitizer checks, and Build Examples passes.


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


## Patch 83 readiness integration audit — 2026-12-24

Patch 83's CI result remains valid on implementation commit `a06d7778ec281836a4ed1d16363a0aac82dc307f` (Reliability #51481173505 and Build Examples #51481173420 both succeeded). This is compile/replay/portable-test/package validation, not a real GPU readiness test.

A fresh review of current `test/reliability-patches` source found that the Windows UI has not yet consumed the new evidence contract:
- The preflight cache checks model format and external executable/manifest integrity.
- The explicit Vulkan status can still say **Ready** after package checks, while runtime/device is deferred to launch.
- Built-in Whisper can still say **Ready** based on model-loaded state alone.
- Vulkan device enumeration is currently parsed from actual `ggml_vulkan` process output during engine execution, not from preflight.
- The generic Windows locator does not test Vulkan loader, ICD, driver or physical-device availability.

**Testing implication:** do not interpret the existing UI's Ready label as proof of runtime/driver/device availability. The next implementation should wire evidence into the UI and represent unprobed layers as Unknown. A device-probe implementation must be tested against the exact pinned upstream CLI versions; do not assume that a current upstream `--list-devices` option or output protocol exists in the pinned binaries. A DLL-presence check alone is not device acceptance.

No code or tests were changed in this audit. Required future acceptance remains: portable tests for evidence mapping, Windows/MSVC build and patch replay, then real-device Vulkan smoke tests on supported hardware. CUDA build/runtime/inference remains unimplemented and unvalidated.


## Patch 84 — readiness UI wiring and replay correction (2026-12-24)

Implementation commit: `07a6a9333d8e9e43a5f1ad31dfac563548faa764`.

- The app UI now consumes Patch 83's evidence assessment. Model/package checks are distinguished from GPU runtime/driver/device evidence, which remains Unknown pending real probes.
- The first Reliability run [#51487800588](https://github.com/soul7hu/WhisperDesktop/actions/runs/51487800588) failed at Patch 84 clean-source application: `TranscribeDlg.cpp:1342`. Patches 01–83 had applied. The failure was caused by overlapping context ranges in two adjacent Patch 84 hunks, not a C++ compile or test failure.
- Correction: combine the built-in and Auto Vulkan UI edits into a single hunk. Corrected patch commit: `e5cb9329a312c01c53fcdf8c0b62ef3d41b24ecc`. All four unified-diff hunk counts were programmatically checked against their bodies.
- Corrected Reliability [#51488116373](https://github.com/soul7hu/WhisperDesktop/actions/runs/51488116373) and Build Examples [#51488116437](https://github.com/soul7hu/WhisperDesktop/actions/runs/51488116437) were running at the time of this update. Patch 84 is **not yet validated**.
- Build Examples [#51487800484](https://github.com/soul7hu/WhisperDesktop/actions/runs/51487800484) on the implementation commit successfully compiled WhisperDesktop and the main examples; optional CLI builds and packaging were not yet complete when checked. Treat this as partial build evidence only.
- No real Vulkan/DirectCompute runtime, driver or device probe was implemented in Patch 84. Those remain future validation work.


## Patch 85 — transcribe.cpp device-probe parser (2026-12-24)

- Added `Examples/WhisperDesktop/TranscribeDeviceProbe.h`, a WTL-free parser for the exact pinned transcribe.cpp `--list-devices` output.
- Positive Vulkan GPU/IGPU enumeration after process exit code 0 maps runtime, driver, and device evidence to Present. CPU-only output, failed process exit, or no Vulkan device leaves evidence Unknown; no negative layer is inferred.
- Added portable tests for integrated/discrete devices, CPU-only filtering, and failed probe evidence.
- The parser is not yet invoked by the application; asynchronous bounded process integration and UI display remain pending.
- Reliability and Build Examples validation are pending on the Patch 85 commit.


### Patch 85 code-review correction — allocation safety (2026-12-24)

- Review found that the portable parser's `field()` and `parseHeading()` helpers allocate `std::string` storage, so declaring them `noexcept` could terminate the process on allocation failure.
- Removed the incorrect `noexcept` qualifiers from those allocating helpers in both the product header and its replay patch. Parsing semantics and evidence policy are unchanged.
- The initial Patch 85 CI runs on `00ef28a04e7caa2f5b6806ea4838c86de826b905` are superseded for acceptance; validate the corrected HEAD instead.


### Patch 85 clean-replay correction — test include anchor (2026-12-24)

- Reliability run #51491324916 on the initial Patch 85 correction commit failed while checking Patch 85 against the clean source tree at the first hunk in `Tools/PortableTests/EngineManifestTests.cpp`, before compilation.
- Root cause: the generated include hunk placed the new header after `VulkanEngineLocator.h`, while the committed branch source places it immediately after `EngineReadiness.h`. The diff hunk also carried placeholder zero blob IDs for an existing file.
- Corrected the include hunk order to match the committed source exactly and removed placeholder index metadata. No parser logic, test assertions, or strict parity checks were changed.
- Recounted all Patch 85 hunks; clean replay and source parity must pass on the next HEAD before this patch can be accepted.


## Patch 86 — bounded transcribe.cpp probe runner (2026-12-24)

- Added optional timeout support to `ExternalProcess::runHiddenProcess`; default `INFINITE` preserves all existing transcription process behavior.
- Added `TranscribeDeviceProbeRunner.h`: invokes quoted executable path plus `--list-devices`, uses executable directory as working directory, 10-second default timeout, and existing kill-on-close Job Object containment.
- Only normal exit code 0 plus parsed Vulkan GPU/IGPU is positive. Timeout and all other failures remain non-ready/unknown.
- Header is registered in the Windows project and included for compile validation. UI invocation remains pending.
- Reliability and Build Examples validation pending.


Patch 86 replay failure and correction (2026-12-24)

- Reliability #486 (`51500017228`) on `4ba26253b03504731ef26342b8addf93b17a3aa5` failed at `Verify the patch set reproduces the branch`, not during compilation. All 86 patches applied; portable logic tests and the separate AddressSanitizer/UBSan job passed.
- Exact mismatch: `Examples/WhisperDesktop/WhisperDesktop.vcxproj.filters`, first difference at line 94. The replay contained an extra duplicate filter block for `TranscribeCppVulkanEngine.h`, causing the following `BuiltinVadTimeline.h` entry to be displaced.
- Corrected only the Patch 86 replay hunk in `patches/86-bounded-transcribe-device-probe-runner.patch`. Correction commit: `9b4b79b2f53d1dc7fa1037dc90ab489df21b6665`.
- Build Examples #108 (`51500017227`) had successfully compiled WhisperDesktop and the main examples; optional whisper.cpp Vulkan build was still running when checked. This is not a completed workflow result.
- Patch 86 remains **validation-pending** until corrected clean replay/parity and Build Examples both pass on the same corrected commit. Do not start Patch 87 before that acceptance gate.


## Patch 87 — asynchronous transcribe.cpp readiness probe integration (2026-12-24)

- Final implementation/replay commit: `19377a6832b884d4e2b13d6102c358e784364c24`.
- Reliability [#501](https://github.com/soul7hu/WhisperDesktop/actions/runs/51603517199): **success**.
  - Windows job `159497865422`: passed clean numbered-patch replay, exact source parity, validation and MSVC application/engine build.
  - Linux job `159497865660`: passed portable tests with AddressSanitizer and UBSan.
- Build Examples [#123](https://github.com/soul7hu/WhisperDesktop/actions/runs/51603517142): **success**.
  - Release x64 application build and packaging job `159497864426` passed.
- Both workflows completed successfully on the same final commit.
- Patch 87 integrates Patch 86's bounded `--list-devices` runner through a dedicated background worker. It is limited to transcribe.cpp Vulkan/GGUF, including Auto when GGUF selects that engine.
- Generation checks prevent stale results from applying after engine changes. CrispASR selection invalidates the probe; dialog close cancels and waits for worker teardown.
- Positive readiness requires normal exit, exit code 0 and parsed Vulkan GPU/IGPU. Timeout, cancellation, nonzero exit, missing executable, parser failure and no Vulkan device do not count as positive.
- Corrective implementation: worker notification now calls explicit `::PostMessageW` to avoid ATL overload resolution. CrispASR engine selection also invalidates the outstanding probe.
- Corrective replay: removed a duplicate `patches/expected-files.txt` hunk because Patch 86 already added `TranscribeDeviceProbeState.h`; the full replay/parity run then passed.
- Patch 87 is **CI-validated**. This includes Patch 86 in the full replay stack.
- Limits: no real-device inference or performance test is implied. whisper.cpp Vulkan remains unprobed because its pinned CLI has no verified standalone device-list option. Built-in DirectCompute probing remains separate. CUDA build/runtime/inference remains unvalidated.


## Patch 88 — DirectCompute evidence replay correction (validation pending)

- Reliability run [#523](https://github.com/soul7hu/WhisperDesktop/actions/runs/51684742118), commit `9f22c3d4e4905f3c274f88d1f1a4c2c498234526`, failed during Windows clean-source replay while applying Patch 88 to `Examples/WhisperDesktop/TranscribeDlg.cpp`; the exact error was `patch failed: ...:1400`. It did not reach the Windows compile. Linux ASan/UBSan passed all portable, management, engine-manifest and Stage 3 tests. Build Examples [#145](https://github.com/soul7hu/WhisperDesktop/actions/runs/51684742114) passed Release x64.
- Root cause: Patch 88's Auto-readiness hunk used the wrong pre-Patch-88 line anchor after accounting for Patch 87 and the earlier Patch 88 built-in-readiness hunk. The previous hunk-count-only correction fixed syntax but not source alignment.
- Corrected Patch 88 in commit `2425f5a1c08e629d54892aced4fcae62419b15c4`: merged the two small Auto-branch hunks into one context-rich hunk, anchored at pre-change line 1398 and post-change line 1402, including the existing `transcribeProbePassed` lines as context. No application logic changed beyond adding the built-in DirectCompute evidence argument.
- **Pending:** a fresh Reliability run must prove clean replay and Windows build, and a fresh Build Examples run must validate the corrected patch. Patch 88 is not accepted until both pass. The corrected commit currently has no associated workflow run recorded.


## Patch 88 — second Auto-hunk replay correction

- Reliability [#527](https://github.com/soul7hu/WhisperDesktop/actions/runs/51690207783), commit `457f1aa5fca8b007926825a70baf652bc95eb74c`, failed at the clean replay step while applying Patch 88 to `TranscribeDlg.cpp:1398`. All portable ASan/UBSan tests passed. Build Examples [#149](https://github.com/soul7hu/WhisperDesktop/actions/runs/51690207766) passed Release x64. The previous combined context-rich hunk therefore did not solve the replay mismatch.
- Correction commit `78da9c7adf6d0aaca0e769ad9c48552851188da5` narrows the Auto branch change into two minimal hunks: insert the DirectCompute evidence calculation immediately before the existing readiness call, then update only the existing `transcribeProbePassed` argument line. This removes the broader surrounding context that failed in #527. No intended runtime behavior changed.
- **Pending:** fresh clean replay and Windows build, plus Build Examples. Patch 88 remains unaccepted until both required workflows pass.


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
- Reliability [#541](https://github.com/soul7hu/WhisperDesktop/actions/runs/51697321626), head `d395298d03815bad74cf4061c8fd4e10ce2413b2`: Windows clean replay failed at Patch 88, `Examples/WhisperDesktop/TranscribeDlg.cpp:1390`, before compilation. Linux ASan/UBSan job `159810071543` passed. Patches 01–87 applied.
- The failing check is specifically the first Auto-readiness hunk. The current patch file on this branch still declares `@@ -1390,5 +1394,9 @@`; the previous correction narrative claiming old/new starts `1392/1396` did not result in a matching replayable patch. This confirms that further line-number guessing is unsafe.
- Build Examples #163 (run `51697321730`) had passed the main Release x64 application build and was compiling the optional whisper.cpp Vulkan tool at the time checked; full completion remains pending.
- Diagnostic correction: the Reliability workflow now prints the exact post-Patch-87 `TranscribeDlg.cpp` neighborhood (lines 1360–1465) and Patch 88 hunk bodies if Patch 88's `git apply --check` fails. This captures the actual source generated by patches 01–87, rather than relying on standalone implementation line numbers or an assumed coordinate calculation.
- No application code, readiness semantics, engine selection, inference, or fallback behavior is changed by this diagnostic. Next step is to use the captured context to regenerate only Patch 88's `TranscribeDlg.cpp` diff against the actual replayed source, then run both workflows on one commit. Patch 88 remains unaccepted; do not advance the architecture roadmap yet.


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


### Patch 88 corrected candidate — awaiting fresh validation

- Patch 88 cumulative new-side coordinates are corrected in commit `c52e4a69b0ddb4fd6da9fbeceac093bc7ae2913b`: AutoVulkan hunk `+1404`, explicit-engine hunk `+1452`.
- The correction was committed together with the architecture, handoff, and testing-status reconciliation. This status-only follow-up commit is intended to trigger one fresh CI pair after the batched update; it contains no product-source changes.
- Do not accept Patch 88 until a fresh Reliability clean replay and Build Examples package both pass on the same resulting commit.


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


## Patch 88 replay investigation — Reliability #575 (2026-12-25)

- Reliability [#575](https://github.com/soul7hu/WhisperDesktop/actions/runs/51762497545), candidate `0a9cf4962b7323d2a0bbcff2d394ede50f09bc74`: Windows portable tests and setup steps passed, but clean patch replay failed at Patch 88's AutoVulkan hunk; source parity and all later Windows build/test/package steps were skipped. Linux ASan/UBSan passed every suite.
- Build Examples [#197](https://github.com/soul7hu/WhisperDesktop/actions/runs/51762497606) completed successfully on the same SHA, including packaging. This proves the branch source builds; it does not prove that the ordered patch stack reconstructs it.
- Rechecked the line numbers against the full Windows diagnostic: the AutoVulkan old-side hunk starts at line 1391, so the existing `-1391` coordinate is correct. The earlier suggestion to change it to 1387 was mistaken and was not applied.
- A separate, confirmed source-parity mismatch was found: the branch's AutoVulkan and explicit-engine blocks declare `transcribeProbePassed` first and `builtinDirectComputeConfirmed` second, but Patch 88 inserted the new variable before `transcribeProbePassed`. This would make the reconstructed file differ from the committed branch even if replay passed.
- Patch 88 has been adjusted to put the new variable in the branch's actual order and to use short readiness-call context hunks. The AutoVulkan hunk is old line 1395/new line 1406 (3 old / 7 new); the explicit-engine hunk is old line 1436/new line 1451 (3 old / 7 new). All unified-diff hunk body counts passed an independent audit before committing.
- The exact reason Git rejected the previous 7-line AutoVulkan context remains unproven; do not describe the ordering mismatch as the proven replay cause. The next Reliability run must determine whether the narrowed hunk applies. Patch 88 remains **not accepted** until clean replay, exact source parity, all Windows regression/build steps, and Build Examples packaging pass on one identical SHA.


## Patch 88 retry — Reliability #576 (2026-12-25)

- Reliability [#576](https://github.com/soul7hu/WhisperDesktop/actions/runs/51766381902), commit `03384ac29e0ee9c35df0ea01dc1a3d5fb844f516`: Linux ASan/UBSan and all Windows portable/setup steps passed. Windows clean replay failed at Patch 88 in `TranscribeDlg.cpp`; parity and all later Windows tests/build/package steps were skipped.
- Exact Git diagnostic: while applying the AutoVulkan hunk, Git searched for the old readiness-call sequence (`const auto readiness...`, its argument line, and `transcribeProbePassed );`) and rejected it at old line 1395. The diagnostic's post-Patch-87 source shows the old sequence at lines 1395–1397. Thus the previous narrowed hunk still fails despite the old context appearing in the clean source.
- The previous repair's source-order adjustment was valid for branch parity, but its hunk reduction did not fix replay. The new candidate restores the preceding two-line `transcribeProbePassed` declaration as explicit context and carries the complete five-line old call sequence in one hunk, adding the DirectCompute evidence declaration between the probe and readiness call. Its header is `@@ -1393,5 +1404,9 @@`.
- All unified-diff hunk counts were re-audited after this change. This is still a patch-artifact-only repair; no product source was changed.
- Build Examples #198 (run `51766381868`) was still in progress at the time of this note and must be checked separately. Patch 88 remains **not accepted** until a new same-commit Reliability run passes clean replay, source parity, all Windows regression tests, and Build Examples finishes full packaging.


## Patch 88 retry — Reliability #577 (2026-12-25)

- Reliability [#577](https://github.com/soul7hu/WhisperDesktop/actions/runs/51766837480), candidate `2e12d01e28f5b09a5666437b025ea191ed8bb4cc`: Linux ASan/UBSan passed every suite. Windows portable tests and setup passed, but clean patch replay again failed in Patch 88 at `TranscribeDlg.cpp:1393`; source parity, Windows regression tests, app/CLI builds and packaging were skipped.
- The Windows diagnostic printed the complete old AutoVulkan source sequence at lines 1393–1397 exactly as expected, yet Git rejected the separate hunk. This confirms that repeating line-offset adjustments is not a reliable repair. The failure is still pre-compilation; no product-code defect has been demonstrated.
- Next patch-artifact experiment: merge the built-in-choice and AutoVulkan readiness edits into one exact 20-old-line / 28-new-line contiguous hunk spanning source lines 1378–1397. This removes the fragile adjacent-hunk transition while preserving the branch's existing variable order and behavior. The independent hunk-count audit passes; clean replay is the required proof.
- Build Examples [#199](https://github.com/soul7hu/WhisperDesktop/actions/runs/51766837579) remains in progress on the same candidate SHA at the time of this note; Build Examples [#198](https://github.com/soul7hu/WhisperDesktop/actions/runs/51766381868) also remains in progress on its earlier SHA. Neither is recorded as passed or failed until GitHub reports a conclusion.
- Patch 88 remains **not accepted**. Require a same-commit Reliability pass through clean replay, source parity and all Windows tests, plus a completed Build Examples run including both Vulkan CLI builds and packaging.


### Patch 88 consolidated-hunk failure — Reliability #578 (2026-12-25)

- Reliability [#578](https://github.com/soul7hu/WhisperDesktop/actions/runs/51767431758), candidate `357a675a3728d94474f74be599b232281beed501`: Linux ASan/UBSan passed all suites. Windows portable tests and toolchain setup passed, but clean replay failed at the first consolidated Patch 88 `TranscribeDlg.cpp` hunk, reported at line 1378. All Windows source-parity, regression, application/CLI build and packaging steps were skipped.
- The verbose Git diagnostic identifies the exact old-side context it could not match: the BuiltinWhisper readiness branch followed by the AutoVulkan branch. A line-by-line comparison of all 20 old-side lines against the workflow's post-Patch-87 diagnostic (lines 1378–1397) found **zero content differences**, including whitespace-normalized comparison. Therefore this is not explained by a missing or mistyped source line.
- The consolidated hunk experiment did not solve replay; it moved the failure from the later AutoVulkan hunk to the beginning of the combined block. Do not repeat another manual line-offset or context-size edit. Next investigation must reproduce the exact clean worktree and trace the sequential application of Patch 88's earlier `TranscribeDlg.cpp` hunks (at 18, 1208 and 1223) before the failing hunk. Regenerate the file patch from that actual post-Patch-87 worktree, then verify it locally with the same Git version/options used by Windows CI.
- Build Examples [#200](https://github.com/soul7hu/WhisperDesktop/actions/runs/51767431622) completed successfully on the same SHA, including the Release x64 build and packaging path. This confirms branch-source buildability, not patch-stack replay.
- Patch 88 remains **not accepted**. No product-source change was made in this attempt.


### Patch 88 preparation strategy change — Reliability #579 (2026-12-25)

- Reliability [#579](https://github.com/soul7hu/WhisperDesktop/actions/runs/51770300082), commit `0e7a9a396d64d7722ea1286b58b895f1188cb6c3`: Linux ASan/UBSan and Windows portable tests/toolchain setup passed; Windows clean replay again failed in Patch 88 at `TranscribeDlg.cpp:1378`. Source parity, later Windows regression/build/package steps were skipped. This is still a patch-replay failure, not a demonstrated application compile/runtime failure.
- The previous manual hunk-editing strategy is stopped. The Prepare stage now generates Patch 88 directly from two concrete inputs: the exact clean worktree after patches 01–87, and the final source files in the checked-out branch. The committed Patch 88 file supplies only the intended file list; no manually calculated hunk offsets or copied context are trusted.
- The generated candidate and report record old/new file hashes, byte sizes, line-ending counts, and the generated patch hash. The post-Patch-87 `TranscribeDlg.cpp`, branch target, original committed patch, Git version/config, and generated candidate are preserved in a run artifact even if preparation fails.
- The generated patch is applied in the clean worktree, then the existing independent source-parity gate must still prove that the reconstructed source exactly matches the branch (apart from the already documented BOM/line-ending allowances). This is a deterministic regeneration/verification path, not acceptance of Patch 88.
- Product source and readiness semantics are unchanged. Patch 88 remains **not accepted** until clean replay, source parity, Windows regression tests, app/CLI build, and packaging pass; Build Examples must complete on the same candidate SHA.

## December 25, 2026 — Patch 88 generation checkpoint

- Reliability workflow [#580](https://github.com/soul7hu/WhisperDesktop/actions/runs/51771531193) and Build Examples [#202](https://github.com/soul7hu/WhisperDesktop/actions/runs/51771530949) both completed successfully on candidate commit `7fce78635e7b6a5f2312503a78d54aa1429bcf70`.
- The Windows reliability job regenerated Patch 88 from the exact clean post-Patch-87 worktree, applied that generated candidate successfully, and passed the independent source-reproduction check. It also passed the portable logic tests, DTW regressions, ATL/CComObject lifetime smoke test, DirectCompute shader compilation, transcript-editor checks, native app/examples and managed interop builds, classic whisper.cpp Vulkan build, transcribe.cpp GGUF/Vulkan build and smoke test, and packaging.
- Linux AddressSanitizer/UBSan portable, management-layer, engine-manifest and Stage 3 tests passed.
- Evidence artifact: `patch88-preparation-evidence-580` (artifact ID `17842762795`). The generated candidate is 8,201 bytes with SHA-256 `170dc25132468df5b53608eaee3b71f95a0b0d90c9b8ccd58ce4d60be2687c4e`. Its report identifies the five intended changed paths and confirms CRLF-only line endings in the Windows source files.
- **Acceptance boundary:** #580 tested the generated candidate, not the committed static Patch 88 file. Patch 88 remains pending until the committed patch is replaced with this exact candidate and a subsequent clean replay validates that committed artifact itself. Do not start the next product patch before that gate passes.

## December 25, 2026 — Patch 88 committed-artifact replay gate

- Inspected the #580 evidence ZIP directly. The canonical generated patch is 8,201 bytes, SHA-256 `170dc25132468df5b53608eaee3b71f95a0b0d90c9b8ccd58ce4d60be2687c4e`; its five-path manifest and per-file hashes match the final branch target. The patch preserves the source files' CRLF content and was the exact candidate applied successfully in #580.
- Replaced `patches/88-builtin-directcompute-readiness-evidence.patch` with the exact generated bytes from that artifact.
- Changed the Prepare workflow to regenerate the expected diff, compare SHA-256 values, fail on any mismatch, and then apply the committed Patch 88 file itself. CI no longer silently substitutes the generated candidate.
- Patch 88 remains pending until this new committed-artifact replay, source parity, all Windows regression/build/package checks, Linux sanitizer tests, and Build Examples pass on the same commit.


## December 25, 2026 — Patch 88 canonical-artifact mismatch (Reliability #582)

- Reliability [#582](https://github.com/soul7hu/WhisperDesktop/actions/runs/51774110511), commit `45d853ce97294f3ce5932db04ab9681168d6caaf`, failed at the intended committed-vs-generated SHA-256 integrity gate. Linux ASan/UBSan passed. Windows replay reached post-Patch-87 generation, then stopped before applying Patch 88 because the committed file hash was `6dcb82072b32115cd0c99fd8228ac24af8ffbba025bd4a7666ec68caab0755ef`, while the newly generated canonical patch was 5,422 bytes with SHA-256 `cdd7a0c68e001cb69fe4d7198d47960c3adcb905dabaad2a5c344fdb0a3bd586`.
- Evidence artifact: [patch88-preparation-evidence-582](https://github.com/soul7hu/WhisperDesktop/actions/runs/51774110511/artifacts/17844490311), artifact ID `17844490311`. The artifact was downloaded and the generated patch's local SHA-256 independently verified as `cdd7a0c68e001cb69fe4d7198d47960c3adcb905dabaad2a5c344fdb0a3bd586`.
- **Correction to the preceding checkpoint:** the committed Patch 88 file at this revision does not match the canonical #580 artifact. The earlier statement that the exact #580 bytes had been committed is disproven by #582's hash comparison. Do not rely on that statement or accept Patch 88.
- Recovery transfer attempts in this session were stopped before any repository write when the locally assembled base64 length failed validation. No recovery commit was created. Branch head remains `45d853ce97294f3ce5932db04ab9681168d6caaf`.
- Build Examples [#204](https://github.com/soul7hu/WhisperDesktop/actions/runs/51774110574) was still in progress when this note was written; do not record it as passed or failed until GitHub reports its conclusion.
- Next action: replace the committed Patch 88 file using the exact bytes from artifact #582's `88-generated-from-post87.patch` (5,422 bytes, hash above), then verify the committed file hash against a fresh regeneration and replay that committed artifact. Patch 88 remains **not accepted**; no next product patch should begin before the complete replay/build gate passes.


## December 25, 2026 — Patch 88 repair retry and latest CI failures

- Reliability [#586](https://github.com/soul7hu/WhisperDesktop/actions/runs/51775052748), candidate `395181e9dc3142ebac7786db3fdd04543765873f`, regenerated the canonical post-Patch-87 Patch 88 successfully. The candidate remained 5,422 bytes with SHA-256 `cdd7a0c68e001cb69fe4d7198d47960c3adcb905dabaad2a5c344fdb0a3bd586`, matching the independently verified #582 artifact.
- The automatic repair created local commit `7d496a5` but its push was rejected as non-fast-forward. Therefore no canonical Patch 88 artifact was published by #586, and no fresh committed-artifact replay was triggered. Linux ASan/UBSan passed; the Windows job failed at the push step, before applying Patch 88.
- Build Examples [#208](https://github.com/soul7hu/WhisperDesktop/actions/runs/51775052715), on the same candidate SHA, failed while downloading the pinned Silero VAD model: GitHub/raw CDN returned HTTP 503 / Varnish “Backend.max_conn reached”. This is an external transient download failure, not a compiler or application test failure. Do not count #208 as a successful build.
- Build Examples [#207](https://github.com/soul7hu/WhisperDesktop/actions/runs/51774965233) and [#206](https://github.com/soul7hu/WhisperDesktop/actions/runs/51774958141) passed on older commits and do not validate the current branch head.
- Updated `.github/workflows/reliability-test.yml` in commit `8016e66de860e8d6e28fd61f63a00846d628f0ce` to retry the repair against the latest remote branch tip: fetch, rebase, regenerate Patch 88 against the latest target, and retry a rejected push up to three times. This change is committed; its workflow run and any resulting repair push still require verification.
- Patch 88 remains **not accepted**. Required next evidence: confirm the retry workflow executes, confirm the canonical patch file is committed on the branch, then require a fresh reliability run to verify hash equality, apply the committed artifact, pass source parity and all Windows/Linux gates, with Build Examples green on the exact same SHA.


## December 25, 2026 — Patch 88 repair working-directory defect (Reliability #590)

- Reliability [#590](https://github.com/soul7hu/WhisperDesktop/actions/runs/51796877043), candidate `bce5188a9561a7bd56e3536d0f3276af2c5659de`, failed in the Windows Prepare step before Patch 88 application. The committed artifact hash remained `6dcb82072b32115cd0c99fd8228ac24af8ffbba025bd4a7666ec68caab0755ef`; deterministic post-Patch-87 generation again produced 5,422 bytes with SHA-256 `cdd7a0c68e001cb69fe4d7198d47960c3adcb905dabaad2a5c344fdb0a3bd586`.
- Root cause confirmed from the job log: after `Set-Location $buildDir`, the repair block ran plain `git rebase` from the detached clean-source worktree. That worktree intentionally contains patches 01–87 as unstaged applied source changes, so Git correctly refused to rebase: `cannot rebase: You have unstaged changes`. The retry logic was operating in the wrong working directory; this was not a source conflict or permissions failure.
- Corrected `.github/workflows/reliability-test.yml` in commit `8b20626a4f224295db51e37ee570365bbe38ff61`: all repair-branch Git operations (fetch, rebase/abort, add, cached-diff check, commit, push) now explicitly use `git -C $env:GITHUB_WORKSPACE`. The detached post-Patch-87 worktree remains only the diff-generation base; the actual branch checkout is used for branch repair.
- GitHub confirmed push-triggered Reliability run [#591](https://github.com/soul7hu/WhisperDesktop/actions/runs/51797204386) queued on exact commit `8b20626a4f224295db51e37ee570365bbe38ff61`. This is not yet a pass; inspect its repair attempt and resulting branch head.
- Build Examples [#212](https://github.com/soul7hu/WhisperDesktop/actions/runs/51796877051) on `bce5188a9561a7bd56e3536d0f3276af2c5659de` passed the main WhisperDesktop/examples build after the Silero model download and shader compilation. The optional whisper.cpp Vulkan build was still running at this checkpoint; the overall run is not yet green.
- Linux ASan/UBSan in #590 passed all portable, management-layer, engine-manifest and Stage 3 tests. Windows portable/management/engine-manifest/Stage 3 tests also passed before the Prepare failure.
- Patch 88 remains **not accepted**. Next gate: verify #591 repairs and pushes canonical Patch 88, then verify a fresh committed-artifact replay and source parity, all Windows build/package checks, Linux sanitizers, and Build Examples on the same resulting commit.


## December 25, 2026 — Reliability #594: repair rebase still blocked by dirty checkout

- Reliability [#594](https://github.com/soul7hu/WhisperDesktop/actions/runs/51797273081) failed in Windows step `Prepare clean source tree from master and apply patches`, after the Patch 88 hash mismatch was correctly detected and the evidence artifact was uploaded. Linux ASan/UBSan passed all tests (portable, serializer benchmark parity, management layer, engine manifest, Stage 3).
- The previous `git -C $env:GITHUB_WORKSPACE` correction fixed the working-directory targeting, but #594 proves the checked-out workspace itself is dirty by the time repair begins: Git reports `cannot rebase: You have unstaged changes` and `Please commit or stash them`. The Windows portable tests execute before preparation in `GITHUB_WORKSPACE`; their build/test activity leaves a dirty checkout. The previous workflow also configured bot identity in the temporary source worktree rather than the branch checkout.
- Corrected `.github/workflows/reliability-test.yml` in commit `12a4348725d793d8e047ddd0564a00e43d6c0c47`: bot identity is configured explicitly in `GITHUB_WORKSPACE`; each repair attempt uses `git stash push --all` to preserve workspace outputs, fetches/rebases the actual branch checkout, then restores the stash before regenerating Patch 88. This is a targeted recovery change; it does not change application source or Patch 88 semantics.
- Validation is pending. The next run must prove stash/rebase/restore works, canonical patch is committed and pushed, and a fresh run replays the committed artifact. Patch 88 remains **not accepted**.
- Build Examples [#216](https://github.com/soul7hu/WhisperDesktop/actions/runs/51797273152) is on the superseded `c8e99141c203e9da88f5cd28df99328136f316e4` commit; at the last check its main app, examples, shader and whisper.cpp Vulkan builds passed, while transcribe.cpp Vulkan CLI build was still running. This does not validate the new workflow commit.


## December 25, 2026 — Patch 88 path-manifest omission (Reliability #599)

- Reliability [#599](https://github.com/soul7hu/WhisperDesktop/actions/runs/51799048716), commit `cceebf0aaab1d310791dbc9006ec4361db406609`, passed the Patch 88 SHA-256 comparison and applied the committed artifact, but failed the independent source-reproduction gate. Linux ASan/UBSan passed all suites.
- Exact parity mismatches: `Examples/WhisperDesktop/WhisperDesktop.vcxproj` (first difference at line 132), `Examples/WhisperDesktop/WhisperDesktop.vcxproj.filters` (line 97), and `Tools/PortableTests/EngineManifestTests.cpp` (line 5). In each case the branch contains the new `BuiltinDirectComputeEvidence` integration, while the replay tree still contains the pre-Patch-88 content.
- Root cause confirmed by inspecting `scripts/generate_patch_from_worktree.py` and the committed Patch 88: the generator takes its entire target-path list only from `diff --git` headers in the committed patch. The committed artifact listed only `BuiltinDirectComputeEvidence.h` and `TranscribeDlg.cpp`; it omitted the three project/test files above. Therefore the matching SHA proved equality only for an incomplete two-file manifest, not complete source reproduction.
- Corrective action: expanded the Patch 88 path manifest with the three missing paths. The current commit contains only path markers for those additional files; the next push-triggered Prepare step must regenerate the actual diffs from the post-Patch-87 worktree, commit the canonical artifact, and exit for a fresh run. Do not treat the marker-only intermediate artifact as accepted.
- Build Examples [#221](https://github.com/soul7hu/WhisperDesktop/actions/runs/51799048681) was in progress on the superseded `cceebf0` revision at this checkpoint. The next Build Examples run must be checked on the repaired artifact's exact SHA.
- Patch 88 remains **not accepted**. Acceptance still requires a fresh run to verify the expanded canonical artifact, apply it, pass exact source parity, all Windows regression/build/package checks, Linux sanitizers, and Build Examples on the same resulting commit.


## December 25, 2026 — Reliability #600 workflow environment fix

- Reliability [#600](https://github.com/soul7hu/WhisperDesktop/actions/runs/51800539875) passed Linux ASan/UBSan but failed the Windows source-reproduction step with PowerShell error `Join-Path: Cannot bind argument to parameter 'Path' because it is null` at `$env:BUILD_DIR`.
- Root cause: `BUILD_DIR` was appended to `GITHUB_ENV` at the end of preparation, but it was absent from the subsequent step environment. The parity step independently computes the same runner-temp worktree path, so this dependency was unnecessary there; later Windows build steps also consume `$env:BUILD_DIR`.
- Correction: define `BUILD_DIR` explicitly at workflow scope from `runner.temp` and `WhisperDesktop-clean-build`, and have parity verification use its local `$buildRoot`. This makes the worktree path explicit for all steps and removes the null lookup.
- Build Examples [#222](https://github.com/soul7hu/WhisperDesktop/actions/runs/51800539854) passed on `14702bb31694a56e527a8a106d0817be1cf448a6`.
- The same #600 preparation run also pushed the canonical Patch 88 generated from the expanded five-file path list. Its follow-up reliability run must validate that committed artifact.
- Patch 88 remains **not accepted** until a fresh reliability run passes source parity, all Windows regression/build/package checks, and Linux sanitizers, with Build Examples green on the same resulting head.


## December 25, 2026 — Follow-up correction to BUILD_DIR workflow fix

- The attempted workflow-scope expression `${{ runner.temp }}` was invalid because the `runner` context is not available in workflow-level `env`. GitHub rejected the workflow before starting the normal reliability job; run [#601](https://github.com/soul7hu/WhisperDesktop/actions/runs/51802911204) failed as a workflow-definition run on commit `f3c3ac6724a5f3274721a4e7257aab0a7215cbf1`.
- Corrected approach: remove the invalid workflow-level variable and stop relying on `GITHUB_ENV` for `BUILD_DIR`. All later path references now derive directly from `$env:RUNNER_TEMP` plus the fixed `WhisperDesktop-clean-build` folder. This is available inside each running step and avoids cross-step environment propagation.
- The previous #600 root cause remains: `$env:BUILD_DIR` was null in source parity. No source-replay result was established by #600.
- Patch 88 remains **not accepted**. Validate the corrected workflow on the new head before interpreting any replay/build results.



## December 25, 2026 — Patch 88 full validation passed

- Reliability [#603](https://github.com/soul7hu/WhisperDesktop/actions/runs/51803594343) passed on `a58c4c11b16836d441a5141c438fec7d7d7552f3`; both Windows and Linux jobs succeeded. Windows passed committed Patch 88 replay, exact source parity, portable and DTW regressions, ATL lifetime smoke test, Silero VAD validation, DirectCompute shader compilation, transcript-editor checks, app/examples and managed interop builds, both Vulkan CLI builds, and source/binary packaging. Linux ASan/UBSan passed portable, serializer benchmark parity, management-layer, engine-manifest and Stage 3 tests.
- Build Examples [#225](https://github.com/soul7hu/WhisperDesktop/actions/runs/51803594305) passed on the same exact SHA.
- **Patch 88 is accepted.** This supersedes all previous entries that left it pending/not accepted.
- Workflow-only correction in this commit replaced every remaining `$env:BUILD_DIR` reference with `Join-Path $env:RUNNER_TEMP 'WhisperDesktop-clean-build'`; the completed run proves the fix across replay, parity, build and packaging.
- Next planned implementation is the Model Manager UI/lifecycle audit and incremental implementation. Do not silently download models; preserve manually selected paths; distinguish managed catalogue files from arbitrary user files. Windows installation and real GPU/audio checks remain separate acceptance work.


## December 25, 2026 — Patch 89 validation pending

- Patch 88 remains accepted on `a58c4c11b16836d441a5141c438fec7d7d7552f3`; its follow-up documentation checkpoint passed Reliability #604 and Build Examples #226 on `8a0bed720894cbe9d5fee6a7a52b5a49ad261ce4`.
- Patch 89 adds explicit local GGML/GGUF import, managed inventory, asynchronous local integrity verification, and safe managed-copy removal. It adds portable format/magic/digest/name tests and a clean-source generated patch after Patch 88.
- Validation must prove: generated Patch 89 applies to the clean post-Patch-88 worktree; exact source parity includes every new/modified source path; portable management tests and Linux ASan/UBSan pass; Windows ATL/DTW/shader/editor/application/interop/Vulkan/package checks pass; Build Examples passes on the identical SHA.
- Local-file validation is intentionally limited to matching extension, recognized header magic and SHA-256 integrity. It is not full GGML/GGUF structural validation, publisher authentication, or an engine-load smoke test. Test the user's Persian GGUF on the target Windows/GPU build separately after CI.
- **Current status: CI pending.** Do not mark Patch 89 accepted until both workflows are green on one exact commit.


## December 25, 2026 — Patch 89 first validation failures and corrections

- Reliability #606 (run `51811445253`) ran all Linux ASan/UBSan suites successfully, including portable, management-layer, engine-manifest and Stage 3 tests. Windows portable logic tests also passed.
- Windows source parity did not complete because the Prepare step detected that the committed Patch 88 artifact differed from the canonical post-Patch-87 diff. It regenerated and pushed the canonical Patch 88 artifact as commit `8d0d8547bf764b39e29d9c005ee02e44eeb36f41` (SHA-256 `f037c3bdca55f561d945ba285f405d2bb333858a0b32e3c21bef0abd9278a87b`). The step's `exit 0` ended only that PowerShell step; subsequent parity then ran against the still-unpatched clean worktree and failed. This is a workflow control-flow defect, not evidence that Patch 89 source files failed to apply. A fresh run on the canonical-artifact head is required.
- Build Examples #228 (run `51811445196`) reached the main application compile and found three concrete MSVC errors in the new Patch 89 code: `StringFromGUID2` requires a GUID reference, not a pointer; two `makeUtf16` calls passed `std::string` instead of `const char*`. Corrected these exact call sites in the follow-up commit.
- The Linux management-layer suite passed with the new import-policy tests. No Windows application build or full patch replay is yet accepted.
- Next gate: run Reliability and Build Examples on the same updated head. Verify canonical Patch 88 replay/parity first, then generated Patch 89 application/parity, and continue through all Windows build/package and Linux sanitizer steps. Patch 89 remains pending.


## December 25, 2026 — Patch 89 accepted; Patch 90A validation pending

- Reliability [#607](https://github.com/soul7hu/WhisperDesktop/actions/runs/51811845958) passed on exact commit ef4a947776e80d706de7f3522fd845fac75d3895: Windows clean Patch 88 replay, generated Patch 89 application, exact source parity, portable logic, DTW, ATL lifetime, DirectCompute shader, transcript editor, application/interop, both Vulkan CLI builds, and packaging; Linux ASan/UBSan portable, management-layer, engine-manifest and Stage 3 tests.
- Build Examples [#229](https://github.com/soul7hu/WhisperDesktop/actions/runs/51811845866) passed on the same SHA. This closes Patch 89 acceptance. Earlier failed runs #606 and #228 are historical and superseded by #607/#229.
- Patch 90A adds WTL-free sequential queue state and portable tests. It has not yet been validated. The workflow now generates and applies Patch 90 from the exact clean post-Patch-89 source tree; source parity must include Examples/WhisperDesktop/JobQueue.h, project/filter registration and management-layer tests.
- Required next gate: inspect the new Reliability and Build Examples runs on one exact commit. If either fails, inspect the failing step/log, fix the root cause and rerun. Do not mark Patch 90A accepted until both are green.
- Scope boundary: Patch 90A is queue state only. Native UI/dispatch is Patch 90B; drag-and-drop follows the validated queue; headless execution follows the shared queue/job contract. No parallel inference.


## December 25, 2026 — Patch 90A first CI findings and corrections

- Reliability #608 on intermediate commit a4eb2199ecb41b7df79169eebd948fd8a7c29dc2 failed before source replay because the Git data API commit was initially created without the prior root tree. Root cause was commit construction: the new tree contained only the changed paths. Recovery commit 3fc769d8ac515ee0b72945d1452399dae83cfe2e rebuilt the commit tree using the full prior tree plus the intended changes. The active branch now contains the complete 778-entry repository tree; the main Whisper source and all workflow files were verified present.
- Reliability #610 on recovery commit 3fc769d8ac515ee0b72945d1452399dae83cfe2e exposed a queue-test fixture error: test items left outputFormat at 0 (the documented no-output mode), so the queue correctly did not reserve/check transcript output destinations. The test nevertheless expected duplicate-output rejection and two-item inventory. Corrected the fixture to select a real transcript output format before asserting collision behavior. This is a test setup correction; queue policy remains unchanged.
- The Linux management-layer sanitizer job was compiling the same test suite when this correction was prepared; the overall #610 result must be checked before recording its final conclusion. Build Examples #611 was still running at this checkpoint.
- Next gate: validate the corrected test fixture and Patch 90 clean replay/source parity on the new head. Patch 90A remains pending.


## December 25, 2026 — Reliability #612: Patch 88 repair control-flow defect

- Reliability [#612](https://github.com/soul7hu/WhisperDesktop/actions/runs/51814492823), commit 9fbbf411268670a1501ad994c6cff19b47cce4c8, passed Windows portable logic tests and all Linux portable/management-layer sanitizer tests, including the corrected queue tests. Windows clean-source replay failed at exact source parity.
- Root cause confirmed from the Prepare job log: the canonical Patch 88 SHA differed because the existing Patch 88 manifest includes shared project/filter files that later patches also modify. The workflow correctly regenerated and pushed a canonical Patch 88 artifact, but then executed exit 0. That exits only the Prepare step; the separate parity step still ran against an incomplete clean tree, so the overall job failed with missing Patch 89/90 files and mismatched overlapping sources. This is a workflow control-flow failure, not a queue implementation or compiler failure.
- The repair commit changed Patch 88's project/filter hunks to the exact current branch versions. That is acceptable for cumulative clean replay: Patch 89/90 then supply their remaining source files and test/UI changes.
- Corrected the workflow so a successful Patch 88 repair is hash-checked, the exact committed artifact is applied to the clean worktree, and Patch 89/90 generation plus source parity continue in the same run. The normal no-repair path applies the same committed artifact once.
- Patch 90A remains pending. Require a fresh run to pass committed Patch 88 replay, generated Patch 89 and Patch 90 application, exact source parity, all Windows checks and Linux ASan/UBSan, plus Build Examples on the same SHA.


## December 25, 2026 — Patch 90A/90B final validation (accepted)

| Workflow | Run | Exact SHA | Result |
| --- | --- | --- | --- |
| Reliability test build | [#623](https://github.com/soul7hu/WhisperDesktop/actions/runs/51825961626) | `6cd807a85e9e46ebef6eacd5edc3544455308608` | Passed |
| Build Examples | [#244](https://github.com/soul7hu/WhisperDesktop/actions/runs/51825961625) | `6cd807a85e9e46ebef6eacd5edc3544455308608` | Passed |

Reliability #623 passed committed Patch 88 replay, generated Patch 89 and Patch 90 application, exact source parity, portable logic tests, both DTW suites, ATL/CComObject lifetime smoke test, ONNX Runtime/Silero VAD verification, DirectCompute shader compile/regeneration, transcript-editor validation, native application and managed interop builds, classic whisper.cpp Vulkan CLI, transcribe.cpp GGUF/Vulkan CLI, x64 binary collection and both uploads. Linux portable, management-layer, engine-manifest and Stage 3 suites passed under ASan/UBSan. Build Examples #244 independently passed the Release x64 app, both Vulkan CLIs, collection, packaging and ZIP verification on the same SHA.

Artifacts from Reliability #623:
- Windows x64: ID `17865325289`, 39,551,415 bytes, SHA-256 `0a7dc612d1e1d49863f250e3063fd0699ee8ebe3ea84bb8a8eaf08f2e29bac89`.
- Patched source: ID `17864559175`, 14,292,366 bytes, SHA-256 `616027caa678aad3596656b4265a430e62e0d4b38c33882ed6bce8e6320d5e17`.
- Patch 88 preparation evidence: ID `17863448371`, 116,080 bytes, SHA-256 `0b3947131a423c5a1caa1d8c98c2fce14add32c9d447ece3070a0bb79f8cf42d`.
- Artifacts expire January 24, 2027. Hashes above are GitHub artifact ZIP digests; no claim is made here that the ZIP contents were independently extracted and re-inspected in this turn.

### Failed/superseded attempts during Patch 90B
- #613 failed at the Silero VAD model download; the portable Linux suite passed. This was a transient external download failure, not a queue test failure.
- #616 failed because generated Patch 90 was corrupt at line 470.
- #617, #618, #619 and #621 failed in clean patch preparation because the generated Patch 90 contained malformed diff records (reported at lines 607, 135, 135 and 217). Root cause: bare-CR and missing-final-newline legacy source files in the queue UI path. The workflow was changed to normalize line endings and EOF newline before patch generation.
- #620 was cancelled by a newer push; it is superseded and not a test failure.
- #622 failed exact source parity because `LanguageDropdown.h` was absent from the expected-files manifest. Commit `6cd807a` added the missing line; #623 passed.
- Earlier #608/#610/#612 failures are documented in the Patch 90A recovery log above; none is evidence of a current uncorrected product defect.

**Acceptance:** Patch 90A (queue state) and Patch 90B (native sequential UI/dispatch) are accepted. CI does not establish real-audio quality, Explorer drag-and-drop behavior, physical GPU performance or crash recovery across a full process restart.

### Next implementation stage — Patch 91
Multi-file Explorer drag-and-drop into the sequential queue. Use the same queue request snapshot and transcription path, deterministic per-input output naming, collision auto-numbering, bounded file count, supported media extension filtering, and no silent overwrite. Keep one active inference job and exclude CrispASR from queued intake. Add portable policy tests and retain a manual Windows Explorer smoke test as a separate acceptance gate.


## December 25, 2026 — Patch 91 final validation (accepted)

| Workflow | Run | Tested source SHA | Result |
| --- | --- | --- | --- |
| Reliability test build | [#628](https://github.com/soul7hu/WhisperDesktop/actions/runs/51830204319) | `6a839370bda85ddf1ebf99da1dd3d9b2ae590729` | Passed |
| Build Examples | [#249](https://github.com/soul7hu/WhisperDesktop/actions/runs/51830204295) | `6a839370bda85ddf1ebf99da1dd3d9b2ae590729` | Passed |

Reliability #628 passed clean reconstruction and ordered patch replay, exact source parity, Windows portable logic, DTW, ATL/CComObject, DirectCompute shader compile/regeneration, editor JavaScript, app and managed interop builds, classic whisper.cpp Vulkan CLI, transcribe.cpp GGUF/Vulkan CLI, source/binary packaging and uploads. Linux portable, management-layer, engine-manifest and Stage 3 suites passed under ASan/UBSan. Build Examples #249 independently passed the Release x64 application, both optional Vulkan CLIs, collection, release ZIP assembly and ZIP verification.

### Patch 91 failure/cancellation history

- Build Examples #246 on intermediate commit `c570b7cd6717ac9ad4954385520d880dce6acc13` failed at the native app compile. Root cause: `TranscribeDlg.cpp` used `maxQueueDropFiles`, `isSupportedQueueDropMediaPath` and `makeQueueDropOutputPath` without including `QueueDropPolicy.h`; MSVC reported C2039/C2065/C3861. This was a real compile failure, not an external download failure.
- Commit `7837b75089db436cb619a7bd5bae5a7f4955a4ec` added the missing helper include and corrected synchronous drop-message forwarding. Build Examples #247 passed on that intermediate source.
- Build Examples #248 passed on `9259e1e77efe88a05feb8b19e6e0aeb47f74f3a8`.
- Reliability #625, #626 and #627 were cancelled as newer commits superseded them. They are not failed test runs.
- Final #628/#249 passed on the same source SHA. The current branch's following commit `4406841d4f0d0948ef7de662f646b2b4f146bf2e` changes only the canonical Patch 88 artifact. #628 generated, hash-checked and applied the canonical bytes in its clean replay. The handoff documentation commit is being used to trigger validation of that committed artifact at the exact current head.

### Patch 91 artifacts

Reliability #628:
- Windows x64 artifact ID `17866540771`, 39,555,210 bytes, SHA-256 `42c706c1ceef9e120ab5c02db8f01f457eca578fd68bf31f343c61b3529b2b4a`.
- Patched source artifact ID `17865787717`, 14,300,075 bytes, SHA-256 `452ebf7f73822fddbcc3dbd32c00d963daff58b128a5d4cafa374ae4758d4a10`.
- Patch 88 preparation evidence ID `17865574342`, 125,457 bytes, SHA-256 `1b3c5496b0f7f63a347756646770686993d0d297e918f6e3669c8ee189b803d8`.

Build Examples #249:
- Windows x64 artifact ID `17866741198`, 39,555,232 bytes, SHA-256 `e949d3519c809212c19afcdc470241a613fad946fed8feb5d6f1c6a9b74edb46`.
- Release-ready bundle ID `17866123936`, 39,700,534 bytes, SHA-256 `1744f692ec28b4369bff32728456d35427626dae054cf5f175fc4fe0580abb14`.
- Companion main artifact ID `17866048327`, 502,160 bytes, SHA-256 `74c2aa8dffafd4feab11123703217d49bbd23e4e92d01333de9270af178309b2`.
- Artifacts expire January 24, 2027.

The release-ready outer ZIP was downloaded and inspected. `SHA256SUMS.txt` matches `WhisperDesktop.zip` SHA-256 `7106ef589f730c3789b59aeaecbada2013a65ab1ae5934d3ba749ce94192869e` and `main.zip` SHA-256 `d856021e5d99dc0c279a89d7c6369662245cdb7f1fa7b8ce9a500b5276c0bd4a`. The packaged classic CLI hash `522aa3e5c8d4f6e6adab6bbe20de723588e75d761fff09bf457f10264a1b86f6` and GGUF CLI hash `3c80de946bbaa45e56ce95a60208b1f770e2e90bbf907302a1ff6cb7972c924f` match `engines.manifest`.

**Manual UI gate remains open:** test Explorer drag-and-drop on Windows, including multi-file intake, FIFO execution, per-input outputs, numbered collision avoidance, unsupported files/folders, active-job rejection and existing-output preservation. CI cannot certify the shell interaction.

## Patch 92 — headless transcription jobs (audit complete; implementation not started)

The current entry point has no command-line handling: `wWinMain` ignores `lpCmdLine` and always enters the model-selection dialog loop. `AppState::startup()` owns COM, registry/settings migration, Media Foundation and logging. `TranscribeDlg` owns settings collection and validation, interactive overwrite prompts, ThreadPoolWork, worker result messages, and the worker-side OutputTransaction; `transcribe()` and its engine adapter callbacks still depend on dialog-owned state. A hidden-dialog shortcut would preserve these dependencies rather than provide a real headless host.

Patch 92 must first create a WTL-free immutable job request and strict argument parser, then extract a shared runner/event contract used by both GUI and headless execution. The shared runner must retain JobCoordinator cancellation/commit arbitration, the current OutputTransaction, engine planner/adapters, audio verification, Vulkan chunk/resume, model restoration and one-active-GPU-job policy. The first CLI release should run one job per process, use saved model settings unless an explicit model override is provided, never auto-download, avoid MessageBoxes, and return deterministic exit codes. CrispASR remains legacy GUI compatibility and is not added to the first-class bundled/headless engine set.

Planned slices: 92A request/parser + portable tests; 92B shared runner extraction; 92C headless startup/console reporting/exit codes; 92D fake-adapter integration tests and manual Windows/model/GPU/audio validation.


## December 25, 2026 — Patch 92A parser tests and replay validation

Patch 92A adds a WTL-free request/parser contract and tests to ManagementLayerTests:
- Success/default contract; output file and no-output selection.
- All existing output formats and the four supported first-class engines.
- Language normalization, translation, explicit model override, custom/disabled VAD, and audio-verification overrides.
- Help handling, missing required values, unknown options, positional arguments, duplicate flags, paired-option conflicts, invalid formats/engines/languages/paths, CrispASR rejection, input/output path identity, and invalid no-output/replacement combinations.

Reliability workflow now generates the candidate patch against the clean post-Patch-91 worktree and applies it before exact source parity. Both Reliability and Build Examples must pass on the same commit before this stage is accepted. Parser tests do not imply that the headless runtime is implemented.



## December 25, 2026 — Patch 92A final validation and next action

| Workflow | Run | Tested source SHA | Result |
| --- | --- | --- | --- |
| Reliability test build | [#633](https://github.com/soul7hu/WhisperDesktop/actions/runs/51836364377) | `c4e92a962afb88bce1972cb818fcedf95b65978b` | Passed |
| Build Examples | [#254](https://github.com/soul7hu/WhisperDesktop/actions/runs/51836364374) | `c4e92a962afb88bce1972cb818fcedf95b65978b` | Passed |

Reliability passed parser/management tests, clean patch replay, exact source parity, Windows app and managed interop builds, classic whisper.cpp Vulkan CLI, transcribe.cpp GGUF/Vulkan CLI, package collection and Linux ASan/UBSan suites. Build Examples independently passed the Release x64 app, both optional Vulkan CLIs, release artifact collection and ZIP verification.

The initial parser test failure on `836f67819f7cb4f2c0f129c17ab346a644ec668a` was a test-fixture error: the fixture combined `--output` with `--no-output`, so `ConflictingOptions` was correct. The fixture was narrowed to the intended `--format` plus `--no-output` conflict, and #633 passed. Superseded cancellation is not classified as a test failure.

Reliability artifacts: `17867999306` Windows x64 (39,555,210 bytes), `17867879788` patched source (14,314,845 bytes), `17867509776` preparation evidence (128,895 bytes). Build Examples artifacts: `17868821392` release bundle (39,700,413 bytes), `17868063355` main x64 (502,158 bytes), `17867848956` Windows x64 (39,555,232 bytes). Expiry: January 24, 2027.

**Current branch before this documentation commit:** `1857f21355d47b497500988481a57b715517dba0`. It is one commit ahead of the tested Patch 92A SHA and changes only the canonical Patch 88 generated artifact. The documentation commit must pass both workflows on its exact new head before 92B implementation begins.

**Next milestone — Patch 92B:** extract worker execution, cancellation/commit arbitration, OutputTransaction ownership, result classification and progress/diagnostic events behind a reusable runner. GUI and headless hosts must share this runner. Preserve JobCoordinator, EnginePlanner/adapters, audio verification, Vulkan chunk/resume, model restoration, transactional publication and the one-active-GPU-job rule. Add fake-adapter runner tests; do not add CLI startup yet (92C), a hidden-dialog shortcut, a second inference path or an alternate output writer.


## December 25, 2026 — Patch 92B implementation validation and exact-head checkpoint

| Workflow | Run | Tested source SHA | Result |
| --- | --- | --- | --- |
| Reliability test build | [#638](https://github.com/soul7hu/WhisperDesktop/actions/runs/51844013465) | `65b72c26b42e854fbbb1eb0ea97c8e207c0cd399` | Passed |
| Build Examples | [#259](https://github.com/soul7hu/WhisperDesktop/actions/runs/51844013172) | `65b72c26b42e854fbbb1eb0ea97c8e207c0cd399` | Passed |

Patch 92B extracts the shared WTL-free transcription runner and moves worker lifecycle/result classification, progress/diagnostic events, cancellation-versus-commit arbitration, OutputTransaction publication, audit-report handling and workspace cleanup behind that boundary. Existing engine services and GUI event consumption remain intact. Reliability #638 passed clean reconstruction/replay, exact source parity, portable runner/management tests, Linux ASan/UBSan, DTW/ATL, DirectCompute/editor, Windows app/interop and optional-engine/package checks. Build Examples #259 passed the Release Windows app, optional engine builds and package checks on the same SHA.

The implementation's first validation exposed an empty-transcript HRESULT issue; the final implementation commit uses the correct no-data HRESULT. Earlier Reliability #636/#637 attempts were cancelled by newer pushes; they are cancellations, not failed tests. Intermediate #257/#258 results are superseded by the paired final #638/#259 evidence.

The branch subsequently advanced to `bd2b4e1e6511cb760e1c9ffec8a050e5391ba36b`. Compare confirms the single intervening commit changes only `patches/88-builtin-directcompute-readiness-evidence.patch`, with no product source changes. No workflow was triggered for this bot-authored push. This documentation commit must be validated by both workflows on its exact new head before 92C begins.

**Next:** Patch 92C adds a real `wWinMain` headless branch, explicit runtime/model initialization, console progress/diagnostics and deterministic exit codes. It must route one job per process through the shared runner and immutable request. No hidden dialog, MessageBoxes, automatic model downloads, silent engine substitution, parallel inference or alternate output writer. Patch 92D adds fake-adapter integration tests. Manual Windows Explorer drag-and-drop testing from Patch 91 remains pending separately.


## December 25, 2026 — Patch 92B source audit and 92B2 prerequisite

The shared runner implementation passed Reliability [#638](https://github.com/soul7hu/WhisperDesktop/actions/runs/51844013465) and Build Examples [#259](https://github.com/soul7hu/WhisperDesktop/actions/runs/51844013172) on exact implementation SHA `65b72c26b42e854fbbb1eb0ea97c8e207c0cd399`. These results validate the orchestration/lifecycle boundary and its portable tests.

A follow-up code audit found the remaining host coupling:
- `RunnerServices::execute` is still supplied by a lambda that calls `TranscribeDlg::transcribe()`.
- The first-class engine implementations and their callbacks still read/write dialog-owned `transcribeArgs` and capture the dialog.
- The GUI's OutputTransaction, commit-boundary, workspace-lease cleanup and diagnostic/event callbacks also close over dialog state and HWND notifications.

This means 92B is an accepted orchestration slice, but not yet sufficient for headless execution. **Patch 92B2 is required before 92C:** create a job-scoped execution context and dialog-independent host for built-in, classic Vulkan and GGUF Vulkan; replace engine-to-dialog callbacks with host-neutral events/cancellation; move job resources and workspace ownership out of incidental dialog members; keep GUI as event consumer. Preserve legacy manual CrispASR GUI support but do not include CrispASR in headless mode. Add fake-host tests plus GUI regression tests.

The current branch advanced beyond the tested implementation through canonical Patch 88 artifact and documentation-only commits. The automated canonicalization commit was a one-file patch-artifact change, but no paired workflows were observed for the later exact branch heads. Validate the next code commit with both Reliability and Build Examples and inspect clean replay/source parity before acceptance. Manual Patch 91 Explorer drag-and-drop smoke test remains outstanding.

**Next milestone:** Patch 92B2 execution-host extraction. 92C command-line startup remains blocked until that host exists and is validated.


## December 25, 2026 — Patch 92B2A implementation and validation checkpoint

Patch 92B2A introduces `EngineExecutionEvents.h`, a WTL-free callback contract implemented by `TranscribeDlg`. Built-in Whisper segment, progress and encoder-state callbacks now receive the interface pointer instead of casting their opaque user-data directly to `TranscribeDlg*`. The GUI adapter preserves the existing progress and segment behavior. A fake portable host tests event forwarding and execution-state decisions. The new header is registered in the Windows project and filters.

Implementation commits: `8c2b6e1c82347398c5dcdde6cb12a107daa2da34`, `cbca3c8905bf3c86c231a9f888174f9516169efd`, `3fd84a93676ffc54a66a27d2f76919b73cb9fc71`. Reliability #641 on the first implementation commit was cancelled after a newer push. Build Examples #262 on that same first commit was still running at this checkpoint. The later two commits fixed interface-pointer adjustment and strengthened fake-host tests. No paired green evidence yet exists for the exact current head.

**Do not mark 92B2 complete:** the actual `transcribe()`, built-in engine, Vulkan engine, output transaction, workspace lease and job state still depend on `TranscribeDlg`. This callback seam is 92B2A only. Next is 92B2B: extract those first-class engine paths and their job-scoped context behind a dialog-independent execution host. Keep CrispASR legacy GUI-only. Then run clean patch replay/source parity, portable and sanitizer tests, Windows app build and optional engine/package checks on the exact head. Manual Patch 91 Explorer drag-and-drop smoke test remains outstanding.


## December 25, 2026 — Patch 92B2A failure history and correction

- Build Examples [#262](https://github.com/soul7hu/WhisperDesktop/actions/runs/51846603457) failed during the Windows app compile: `TranscribeDlg` was abstract because `onNewSegments`, `onProgress` and `executionState` were implemented but not declared in the class. Root cause was an LF-only scripted insertion against the CRLF `TranscribeDlg.h`; the insertion silently missed.
- Build Examples #263 was also failed/superseded on the same missing-declaration source state.
- Reliability #641 and #642 were cancelled after newer pushes; these are cancellations, not test failures.
- Correction commit: `9ff31de8733dd5878c4fcd2e65b141117d2ee529` inserts all three declarations preserving CRLF.
- Runs #265 and #644 tested the preceding docs commit `e1bdcb3406967d4c42c34575d9dc3338d4131ef3`, not the correction. Exact-head validation remains pending.

Patch 92B2A remains partial: it establishes a host-neutral callback seam, but engine entry points, execution state, output transactions and workspace ownership remain in `TranscribeDlg`. Next after 92B2A acceptance: 92B2B execution-host extraction. Manual Patch 91 Explorer drop test remains pending.


## December 25, 2026 — Patch 92B2A accepted; Patch 92B2B execution-context foundation

Paired validation passed on exact commit `68380cd05f7a91619e81d2e46069598819ecb6cc`: Reliability [#647](https://github.com/soul7hu/WhisperDesktop/actions/runs/51848163795) and Build Examples [#268](https://github.com/soul7hu/WhisperDesktop/actions/runs/51848163724). Reliability passed clean patch reconstruction/replay and exact source parity, portable tests and Linux ASan/UBSan, Windows validation, optional engine builds and package checks. Build Examples passed the Windows Release app, classic whisper.cpp Vulkan tool, transcribe.cpp GGUF/Vulkan CLI and release packaging. The previous #646 failure was specifically that Patch 92B2A was not replayed; the corrected workflow now generates and applies it after Patch 92B.

Patch 92B2A is accepted as a callback-seam slice only. The next 92B2B work is deliberately split into verifiable steps. The first step, 92B2B1, adds a WTL-free immutable per-job configuration and a host-owned atomic lifecycle/cancellation/commit context with portable tests. This is a foundation, not the completed execution host: `TranscribeDlg::transcribe()`, `transcribeBuiltin()` and `transcribeVulkan()` remain dialog-owned until later 92B2B extraction slices move the actual engine orchestration and job resources behind host services. Do not mark 92B2B complete or begin 92C headless startup on the strength of 92B2B1 alone.

92B2B1 must pass clean patch replay/source parity, portable and sanitizer tests, Windows app build, both optional Vulkan builds and packaging on the exact same SHA. After acceptance, continue extracting actual built-in and Vulkan execution behind a dialog-independent host while retaining the existing planner/adapters, VAD, audio verification, Vulkan chunk/resume, model restoration, transactional output and one-active-GPU-job rule. CrispASR remains legacy GUI-only.


## December 25, 2026 — Patch 92B2B2A callback router implementation

Implemented the first live connection between the job-scoped execution context and built-in Whisper callbacks. `EngineExecutionContext` now implements `IEngineExecutionEvents`, owns the callback-visible lifecycle state, and forwards segment/progress events to the GUI event sink only while Running. Stop transitions the context to Stopping and prevents later callback delivery; the commit boundary transitions it to Committing. `TranscribeDlg` creates the context before posting the worker, so an immediate user Stop cannot race context creation. Built-in Whisper callback user-data now points to the context rather than directly to the dialog. The context captures the job ID, input/output paths, language, backend, translation, VAD, audio-verification and replacement settings.

Portable tests cover event forwarding, lifecycle reporting and callback suppression after cancellation. This is a callback-routing slice only: `transcribe()`, `transcribeBuiltin()`, `transcribeVulkan()`, output transaction ownership, audio-review state and workspace lease ownership still remain in `TranscribeDlg`. It does not create a headless execution host or complete Patch 92B2B. Validation is pending on the exact implementation commit; do not mark accepted until Reliability and Build Examples both pass on that same SHA.


## December 25, 2026 — Patch 92B2B2A replay failure and workflow correction

Reliability [#651](https://github.com/soul7hu/WhisperDesktop/actions/runs/51853305793) failed in the clean-source preparation step, after the portable Windows logic tests passed; the Linux ASan/UBSan job also passed. The failure was not a compiler or callback-test failure. The replay generator refused an empty Patch 92B2B2A candidate. Root cause: Patch 92B2B1 and Patch 92B2B2A touch overlapping source files, and the generated Patch 92B2B1 can already include the later callback-router hunks when it diffs those whole files against the branch. The second generation then correctly finds no remaining delta, but the workflow incorrectly treated this verified no-op as fatal.

Workflow correction: before generating Patch 92B2B2A, compare every path in its manifest byte-for-byte between the replay worktree and branch target. Skip the second patch only when all paths are identical; otherwise generate, check and apply the remaining diff. Final exact source parity remains mandatory. Also normalize the new PowerShell Join-Path arguments to single Windows path separators. This prevents a false failure without weakening source-parity validation.

Reliability #651 is a workflow-preparation failure on implementation SHA 89edce62e12feb75f11a1e971d3dfe17731ef28a; it does not accept or reject the C++ implementation. Build Examples [#271](https://github.com/soul7hu/WhisperDesktop/actions/runs/51853305819) was still running when inspected: the main app build passed and the classic Vulkan tool build was in progress. Patch 92B2B2A remains unaccepted until corrected Reliability and Build Examples pass on the same exact SHA.


## December 25, 2026 — Reliability #652 workflow syntax failure and correction

The first replay no-op correction commit 8736b81cc8d6c8cbbb51c65500d39a269bc3b3dd produced Reliability [#652](https://github.com/soul7hu/WhisperDesktop/actions/runs/51854038723), which failed before any job was created. Root cause: the generated workflow block was truncated inside its PowerShell regex condition, leaving the workflow YAML invalid. This was an editing/serialization defect in the workflow patch, not a C++ or test failure. The block is being rewritten as explicit complete lines and will be validated by the next Reliability run. Build Examples #272 is running independently on the same workflow-fix commit; it does not validate the Reliability workflow syntax. Keep Patch 92B2B2A unaccepted until both corrected paired runs pass on one exact SHA.


## December 25, 2026 — Reliability #653 workflow validation failure and simplified fix

Reliability [#653](https://github.com/soul7hu/WhisperDesktop/actions/runs/51854129046) failed before any job was created after the first no-op handling rewrite. The failure occurred at workflow validation time, so no runner log or C++ test result exists for that run. The overcomplicated inline PowerShell path-comparison block is being removed. The replacement is deliberately smaller: the patch generator gains an explicit --allow-empty mode that still compares every manifest file byte-for-byte, writes an empty patch only when there is genuinely no remaining delta, and records the comparison report. The workflow skips git apply only for that zero-byte verified patch; its existing exact source-parity check remains mandatory. This is a workflow-only correction. Patch 92B2B2A remains unaccepted until paired Reliability and Build Examples pass on the same SHA.


## December 25, 2026 — Replay strategy simplified after workflow-validation failures

Reliability [#654](https://github.com/soul7hu/WhisperDesktop/actions/runs/51854205575) also failed before creating a job on the attempted --allow-empty workflow revision. Rather than add more conditional PowerShell to this already long replay job, the separate Patch 92B2B2A replay stanza and temporary generator change are removed. The clean replay's Patch 92B2B1 generation already covers the same overlapping source files and produces the exact final contents for those paths; the existing final source-parity step independently verifies the complete branch tree. This makes the replay sequence smaller and avoids an artificial second empty patch. The original, previously valid workflow/generator versions are restored, with only the implementation and handoff records retained. Patch 92B2B2A is still pending paired validation.


## December 25, 2026 — Patch 92B2B2A accepted; next extraction slice 92B2B2B

Patch 92B2B2A is accepted on exact implementation and workflow head `9f32878dda93ed03000478786d9c731c7fa7186b`. Both required workflows passed on that same SHA: Reliability [#655](https://github.com/soul7hu/WhisperDesktop/actions/runs/51854342279) and Build Examples [#275](https://github.com/soul7hu/WhisperDesktop/actions/runs/51854342309). Reliability completed both the portable AddressSanitizer/UBSan tests and Windows prepare/replay/source-parity/build validation successfully. Build Examples completed the Windows Release build and packaging successfully. This supersedes earlier notes saying 92B2B2A validation was pending.

Failure history retained: Reliability #651 failed because the replay generator treated an empty second patch as fatal after the overlapping Patch 92B2B1 replay had already reproduced all 92B2B2A source paths. Attempts #652, #653 and #654 failed during workflow validation before jobs ran due to malformed/overcomplicated inline PowerShell edits. The correction was to remove the redundant second replay stanza and temporary generator change, retain the established Patch 92B2B1 replay, and rely on the existing final exact source-parity check. The corrected Reliability #655 and Build Examples #275 both passed on the same final SHA.

Next: **Patch 92B2B2B — extract the actual built-in Whisper execution from `TranscribeDlg` behind host services.** Scope audit confirms `TranscribeDlg::transcribeBuiltin()` currently owns Whisper context creation/reset, parameter configuration, streamed/full inference, VAD planning/packing/fallback, timeline remapping, uncertain intervals, audio-verification coordination and output serialization. It directly reads `AppState`, `TranscribeArgs`, GUI stage/progress callbacks and dialog-owned output/audio-review state. The extraction must introduce explicit services for model/context access, cancellation/events, stage/progress reporting, audio verification/review publication and transcript writing; then move inference orchestration into a dialog-independent built-in executor. Preserve the existing callback router, VAD fallback policy, full-file fallback, uncertain-interval reporting, audio verification, word-level timestamps and result formats. Keep `transcribeVulkan()`, `transcribeCrispAsr()`, output transaction ownership, audio-review UI publication and resume workspace lease ownership out of this slice. Do not duplicate inference logic or route built-in execution through an external CLI. Add focused portable policy tests where possible, then run Reliability and Build Examples on the exact same SHA.


## December 25, 2026 — Patch 92B2B2B, first extraction slice: built-in Whisper session ownership

Implementation started from branch head `2414ee7a3481a709e8b89e5227671293001beeef`. The first low-risk extraction moves Whisper context lifetime and parameter initialization out of `TranscribeDlg::transcribeBuiltin()` into the new `BuiltinWhisperSession` engine-side class. The session owns the model reference, current context and full-parameter structure; `initialize()` creates/configures the first context and `reset()` recreates it with the same decode options and callback routing after a failed VAD-packed attempt. The dialog now supplies the model and callback configuration, then uses the session's context and parameters for the existing inference path.

This deliberately does **not** claim the full executor extraction is complete. VAD planning/inference, timeline remapping, audio verification/review publication and transcript writing remain in the dialog for the next 92B2B2B slice. No inference algorithm, GPU selection, fallback policy, output transaction or external engine path is changed. Validation is pending until Reliability and Build Examples pass on the same resulting SHA.

## December 26, 2026 — Patch 92B2B2B replay manifest correction

Reliability [#658](https://github.com/soul7hu/WhisperDesktop/actions/runs/51861951536) failed at the final clean-source replay/parity check. The earlier correction added `Examples/WhisperDesktop/BuiltinWhisperSession.h` to `patches/expected-files.txt`, but the generated Patch 92B2B1 is driven by the path list in `patches/92b2b-engine-execution-context.patch`. That path list did not include the new header, so replay correctly reported the manifest entry as untouched and the replayed file as absent. Root cause: updating the final expected-files manifest alone did not add the new file to the generator's input path set.

Correction: add the complete new-header diff to the Patch 92B2B1 manifest patch. The generator reads its `diff --git` paths, then regenerates exact content from the post-92B2A replay tree to the branch checkout; this should now include the header in generated Patch 92B2B1. Keep the final exact source-parity gate unchanged. Reliability #658 portable tests and ASan/UBSan passed; its Windows replay job failed for this missing-file reason. Build Examples #278 was still running when inspected and must be checked separately. Do not accept the session extraction until both required workflows pass on the same correction SHA.


## December 26, 2026 — Patch 92B2B2B session slice validation

Accepted source SHA: `68eb0df01244c99e6ab05486c232a926f754a5c2`.

- Reliability #662 (`51862540595`): **success** on the accepted SHA. Portable tests with AddressSanitizer/UBSan passed; Windows clean replay, exact source parity and validation/build job passed.
- Build Examples #282 (`51862540587`): **success** on the same SHA. Windows Release x64 app build and packaging passed.

The first `BuiltinWhisperSession` extraction is accepted. Reliability #658 remains recorded as a replay-manifest failure; the correction adds the new header path to the Patch 92B2B1 generator input. The source-parity gate was retained. No physical-GPU or real-audio smoke test is implied by these CI results.

Next: extract the VAD execution branch into a WTL-free built-in executor contract, with explicit cancellation/progress services and typed results. Test detection cancel/failure, no speech, savings-too-small, packed inference failure, no-word result and successful packed inference/timeline remapping. Audio verification, review publication, transcript writing and output transaction remain host-owned for this slice.


## December 26, 2026 — Patch 92B2B2B VAD executor extraction (implementation pending CI)

A second extraction slice moves the optional VAD accelerator path from `TranscribeDlg::transcribeBuiltin()` into the WTL-free `BuiltinVadExecutor` contract. The executor owns Silero detection, cancellation classification, speech-plan creation, packed PCM creation, built-in Whisper packed inference, full-file fallback decisions, result ownership, segment/token copying, source-timeline remapping, skipped-silence measurement and uncertain-interval remapping. The returned result retains the COM transcription object because copied segment/token text pointers are owned by that result.

The dialog remains the host: it translates typed fallback reasons into existing user-facing notes, appends uncertain-decode review items, obtains reader duration and timing diagnostics, coordinates audio verification, and serializes the selected output format. Full-file inference, callback routing, Whisper session lifetime, Vulkan/CrispASR paths and output transaction ownership are unchanged. The executor uses the existing loaded Whisper context and GPU path; Silero remains the existing CPU ONNX detector.

Existing Stage 3 portable tests cover VAD policy branches (detection cancellation/failure, no speech, insufficient savings, packed-run cancellation/failure, no-word fallback and successful packed result) plus packed/source timeline mapping, DTW sentinels and uncertain interval mapping. This extraction requires paired Reliability and Build Examples validation on one exact SHA. CI compilation is not a physical GPU/audio smoke test.


## December 26, 2026 — Patch 92B2B2B VAD executor validation

Accepted implementation SHA: `902307ddf16f6419daae87ced0d0f7bfa4e4967c`.

- Reliability [#666](https://github.com/soul7hu/WhisperDesktop/actions/runs/51867138885): **success**. Both portable sanitizer tests and Windows clean replay/source-parity/build validation passed.
- Build Examples [#286](https://github.com/soul7hu/WhisperDesktop/actions/runs/51867138921): **success**. Windows Release x64 application build and packaging passed.
- Both runs completed successfully on the exact same source SHA.
- The current branch head is `3c2f0fd7bbac60e54443dc37b7161a05b65df767`; the only commit after the validated SHA canonicalizes the Patch 88 artifact. The compare shows no product source changes.
- CI does not establish physical RTX 3050 Ti execution or real-audio quality. Those remain manual validation items.

The VAD executor extraction is accepted. Next implementation work is the remaining full-file built-in Whisper inference/result-handling extraction behind explicit WTL-free host services. Preserve the GPU path, VAD fallback policy, callback routing, result ownership/timestamps and serialization semantics. Keep UI publication and output transaction ownership outside the executor.


## December 26, 2026 — Patch 92B2B2B full-file executor validation

Accepted SHA: `7e3a28b49c979d21e978cc114c3750fa3dd989c8`.

- Reliability [#669](https://github.com/soul7hu/WhisperDesktop/actions/runs/51870574487): **success**. Portable ASan/UBSan, clean-source replay, exact source parity, Windows validation and optional Vulkan CLI builds passed.
- Build Examples [#289](https://github.com/soul7hu/WhisperDesktop/actions/runs/51870574529): **success**. Windows Release x64 app build, classic whisper.cpp Vulkan build, transcribe.cpp GGUF/Vulkan build and packaging passed.
- Both workflows completed on the exact same SHA.
- This validates the extracted full-file executor boundary at CI level only. No physical RTX 3050 Ti or real-audio smoke test was performed.

The dialog still owns model reload/session setup, VAD coordination, audio verification/review publication, timing diagnostics, transcript serialization and output transaction. Next work is to define the remaining WTL-free host-service contracts and move only engine execution responsibilities behind them.


## December 26, 2026 — Built-in Whisper audio-verifier validation

Accepted SHA: `d499e99588c1476f465527f5726e89399d16fccc`.

- Reliability [#672](https://github.com/soul7hu/WhisperDesktop/actions/runs/51873099653): **success**. Portable ASan/UBSan, clean-source replay, exact source parity, Windows validation and optional Vulkan CLI builds passed.
- Build Examples [#292](https://github.com/soul7hu/WhisperDesktop/actions/runs/51873099658): **success**. Windows Release x64 app build, classic whisper.cpp Vulkan build, transcribe.cpp GGUF/Vulkan build and packaging passed.
- Both workflows completed on the exact same SHA.
- Build Examples #291 failed with MSVC C3861 (`auditCues` identifier not found) at the Vulkan verification call. The same API passed subsequent paired validation #673/#293, so the exact cause of the initial compile error is unconfirmed. The final accepted commit renames the entry point to `verifyWithBuiltinWhisper`. Reliability #671 was cancelled as superseded; no validation gate was weakened.
- This is compile/CI validation only. Physical RTX 3050 Ti execution and real-audio verification remain untested.

The shared Whisper audio-verification decoder is now outside the dialog. Remaining host responsibilities include audio loading, review/report publication, progress/stage UI, model reload/context setup and transcript writing/output commit.


## December 26, 2026 — Audio-verification extraction accepted

Accepted SHA: `0032c0c31fff95e68b1c9054abcd4a94e823caf2`.

- Reliability #674 (`51876725489`): **success** — portable ASan/UBSan, clean patch replay and source parity, Windows x64 test build, DTW regression checks, ATL lifetime smoke test and both optional Vulkan CLI builds.
- Build Examples #294 (`51876725471`): **success** — Windows Release x64 app, classic whisper.cpp Vulkan, transcribe.cpp GGUF/Vulkan and release packaging.
- Both workflows tested the exact same SHA.
- Earlier Build Examples #291 failed with MSVC C3861 for `auditCues`; the subsequent paired #673/#293 run passed on `3bc3336f56a098902aabe53c3bcc88b241e75369` with that API still present, so the precise original cause is unconfirmed. The final accepted commit renames the entry point to `verifyWithBuiltinWhisper` and is fully green.
- Reliability #671 was cancelled after its sanitizer job passed; superseded by #673 and #674.
- CI evidence only; no physical GPU or real-audio smoke test is claimed.

The new WTL-free verifier owns suspicious-cue re-decoding, per-clip Whisper inference, confidence extraction and timeline mapping. The dialog still owns audio-review publication, audit report persistence, stage updates, fallback messaging and output transaction. Next: continue extracting explicit host-service seams for model/context setup, cancellation/progress, review publication and transcript/output services. Keep 92C blocked.

## December 26, 2026 — Next implementation boundary

The remaining built-in host work has been audited. Next bounded slice: define and integrate a WTL-free execution-host contract for model reload/access, cancellation, callback routing, progress and neutral stage notifications. Keep audio-review file persistence, transcript output and output transaction ownership as separate later host boundaries. Existing Text/TextTimestamps/SubRip/WebVTT already use `TranscriptSerializer`; SubRipWords still contains DTW word-boundary and file-writing logic. See the latest `PROJECT-HANDOFF.md` and `ARCHITECTURE-OVERHAUL.md` checkpoint for exact scope and invariants. 92C remains blocked.


## December 26, 2026 — Built-in host-services contract validation

Accepted SHA: `ed92b57e162e9bb5205d4096b3cfbba0ec62002b`.

- Reliability #678 (`51878689867`): **success** — portable ASan/UBSan, clean source replay/parity, Windows x64 test build, DTW regression tests, ATL lifetime smoke test and both optional Vulkan CLI builds.
- Build Examples #298 (`51878689889`): **success** — Windows Release x64 application, both optional Vulkan CLI builds and release packaging.
- Both workflows passed on the exact same SHA.
- This validates the first host-service contract and its dialog adapter at CI level only. No physical GPU or real-audio smoke test is claimed.

Next: route the remaining VAD/full-file executor cancellation, progress and callback plumbing through `IBuiltinWhisperHostServices`; then define separate contracts for audio-review/report publication and transcript output. 92C remains blocked.


## December 26, 2026 — Built-in host-service migration validation

Accepted SHA: `69c15bf0c68eb42dec6e10b8ed71259f737130a2`.

- Reliability #681 (`51880185845`): **success** — portable ASan/UBSan, clean patch replay/source parity, Windows x64 test build, DTW regression tests, ATL lifetime smoke test and both optional Vulkan CLI builds.
- Build Examples #301 (`51880185848`): **success** — Windows Release x64 app, classic whisper.cpp Vulkan, transcribe.cpp GGUF/Vulkan and release packaging.
- Both workflows tested the exact same SHA.
- The host-service contract is now wired through session setup, VAD cancellation/progress, full-file progress callback/ticks and verifier cancellation.
- CI only; no physical GPU or real-audio smoke test is claimed.

Next: define separate host contracts for audio-review/uncertain-interval publication and audit report persistence, then address the remaining SubRipWords writer seam while preserving DTW word timing and output transaction ownership. 92C remains blocked.


## December 26, 2026 — Review/report host-service boundary validated

Implementation SHA: `a9e979c6a09853328a87b8907ae4295236e6fc5b`.

A separate WTL-free `ITranscriptionReviewServices` contract is now defined alongside `IBuiltinWhisperHostServices` in `Examples/WhisperDesktop/BuiltinWhisperHostServices.h`. `TranscribeDlg` implements the adapter. Existing verification-review publication, uncertain-interval publication and audit-report persistence calls route through the service methods. Both built-in Whisper and Vulkan orchestration continue to use the same host-owned publication/persistence behavior. Review item data, preview-clip folder, job identity, staging output path, audit format and helper logic remain unchanged. Output transaction and commit ownership remain in the dialog/host. This is a contract/routing boundary, not a relocation of persistence logic out of `TranscribeDlg`; no WTL types are exposed by the interface.

Paired exact-SHA validation:
- Reliability #683 (`51885055765`): **success** — both jobs completed successfully, including portable sanitizer/replay/source-parity and Windows validation/build job.
- Build Examples #303 (`51885055679`): **success** — Windows Release x64 build and packaging job completed successfully.
- Both workflows tested the exact same implementation SHA above.

No physical GPU or real-audio smoke test is implied. Next bounded slice: inspect and extract the `SubRipWords` word-grouping/timing-resolution logic into a WTL-free seam, preserving DTW intervals, fallback timing, leading-space handling, CJK token grouping, special tokens, existing `printTime` formatting and UTF-8 BOM/output behavior. Keep the output transaction and final file commit host-owned. 92C remains blocked.


## December 26, 2026 — SubRipWords and management coordinator evidence

### SubRipWords
- Extraction commit: 66ab7a86cf09ed334a08cdaa376ae9381a54aa5a.
- Failure #690 (51929120580): word-cue test failed because the fixture encoded literal backslash + t instead of a real tab. The serializer's leading whitespace behavior was correct.
- Fix 6e0a389e8cb98de47aadb907a5732270840d3032; Reliability #702 (51932338073) and Build Examples #322 (51932338062) passed exact SHA.
- Later explicit tab test added at db569e83b67604c4c44c0b11b17334e89a038eaa.
- Reliability #704 (51933931883) cancelled: sanitizer job passed, Windows job cancelled during optional Vulkan setup/build; no failed step.
- Build Examples #324 (51933931873) passed exact SHA db569e8. This package was downloaded and inspected.

### Build Examples #324 package inspection
- Artifact WhisperDesktop-release-x64, ID 17907247508.
- Wrapper SHA-256: 931f4e103ddbb3e74e0b7754b2ee1a3563270f7dd0f9f2c392758d61f06e64c9.
- Wrapper SHA256SUMS.txt correctly matches nested WhisperDesktop.zip (0a0d3a4aa6918ef2009efd3fe4c4bcc59cb4e9a506abee2b0b7530e8b43462a6) and main.zip (a1e84883342b11042a513a7f1bcb562c5456cda678f4352ee4a7cee42ec78f4b).
- WhisperDesktop.zip contains built-in app/executable and Whisper.dll, classic Vulkan whisper-cli.exe, GGUF Vulkan transcribe-cli.exe, silero_vad.onnx, engines.manifest, licenses/notices and ONNX Runtime DLLs.
- It contains no .bin or .gguf model weights and no CrispASR files.
- engines.manifest hashes match both CLI executables. Silero SHA-256 matches the pinned upstream hash in .github/upstream-sources.json.
- This is release packaging/CI evidence, not a physical GPU or real-audio smoke test.

### Engine execution coordinator and lifecycle consolidation
- 8b59eeafb765aa6af44498779e69087749cd0895: WTL-free EngineExecutionCoordinator.h composes planEngine, adapter registry and existing dispatcher.
- 45b8b22dc59726b2d3592dae0a041a42c888da13: application integration into TranscribeDlg::transcribe().
- 389b8323cd57436af81176a4f14e98856f9a2601: coordinator tests for planning gates, Unsupported-only fallback, cancellation, audio reuse/reopen and failures.
- 5d67504d17eaf3db87816465ec8c3cd2b031764d: JobCoordinator job-scoped snapshots, cancellation latch and idempotent commit.
- 67ce8bf7cdffd211d320eb3bdf7df774373ba9d3: EngineExecutionContext delegates state/cancel/commit to JobCoordinator; duplicate atomics removed.
- 61eb88a6d2dbbc9429c04423f293ea3a6e1dc8db: dialog uses one cancellation path and coordinator-backed state.
- 92deab46e0cf764e1f4d1c6202e167204034c4d0 plus 389b8323cd57436af81176a4f14e98856f9a2601: stale-context, terminal cancellation, duplicate commit and concurrent cancellation-versus-commit tests.
- 2bba9cf6693a9c354a10fa2902b4bd98923a43e0: Patch 93 replay manifest updated to include the new coordinator and modified lifecycle/test source paths.

### Validation state
Intermediate runs were repeatedly superseded by subsequent commits. Do not count them as completed paired validation. At the last source checkpoint, the #389b run was cancelled after only early setup steps; it did not provide a test result. Require Reliability and Build Examples to complete on the exact current commit after this documentation update. Inspect completed job logs and all failed steps.

The previous #704 cancellation is not a code failure. The only confirmed SubRipWords regression failure was the invalid test fixture described above. No evidence currently establishes a physical GPU run or actual-audio smoke test.

### Next
1. Complete exact-SHA Reliability and Build Examples for the current coordinator/lifecycle/doc commit; fix any root cause without reducing tests.
2. Extract a concrete, WTL-independent execution host with owned backend adapters and explicit model/media/VAD/workspace/process/review/progress/output host contracts. The current coordinator still receives callbacks backed by dialog-owned COM/Media Foundation state.
3. Keep 92C headless startup blocked until that host executes without constructing TranscribeDlg/WTL.
4. Continue preserving the three bundled engines, no model weights, bundled Silero VAD, product version 1.0.0, English UI, Persian RTL fixes, GPU paths and selective future CUDA DLL loading.


## December 26, 2026 — Coordinator integration test extension

Source/test commit db73bd815a2b24a926ab33c2d5de5d93e6158b3b adds coordinator-level assertions for GGUF Vulkan adapter selection, cancellation before any adapter callback, and exception containment at the WTL-free host callback boundary. Earlier coordinator tests cover automatic classic Vulkan, exact five-minute eligibility, unknown duration, output requirements, unavailable engine, unsupported-only fallback, cancellation after engine execution, PCM reuse, reader reopen, failure without fallback, and preparation failure. Lifecycle tests cover stale job IDs, cancellation latching, idempotent commit and concurrent cancel-versus-commit arbitration.

The exact-SHA paired workflows for the complete implementation plus documentation checkpoint remain pending. A sanitizer-only success or a run cancelled by a subsequent push is not acceptance.


## December 26, 2026 — Execution host, VAD preparation and mandatory packaging checkpoint

### Exact-SHA workflow evidence

Earlier completed paired passes:
- `b3dbc971c9bd500359c86b4575b178c1a66e50df`: Reliability #51962417543 **success**; Build Examples #51962417558 **success**.
- `b17a3a70dbc19666a458c772cff7d0cfdfc05006`: Reliability #51963472651 **success**; Build Examples #51963472636 **success**. Upstream update watch #51963472637 also succeeded.

Later attempts:
- `dbd703da250bba79cab07f7bdcf63b09d75b8713`: Reliability #51967046161 **failure**; Build Examples #51967046125 **failure**. Both failed in Windows compilation of `VulkanExecutionHost.h`: const atomic-to-CancellationToken construction and the chunk process callback adapter did not match the declared contract. Linux sanitizer checks and cumulative replay/source parity had passed before the Windows failure. The correction is `abc56c3...`.
- `abc56c3db9e3c4b77011d3bd076d56ee88b4dcb5`: Reliability #51967508957 **failure**; Build Examples #51967509040 was still **in progress**. Reliability's ASan/UBSan sub-job passed and the Windows job passed clean replay/source parity and DTW regressions, then the ATL host test failed five assertions. The test SRT fixtures contained literal backslash-n sequences, and the WAV fixture was only 1 ms while the test forced a 0.5 ms chunk threshold.
- `f3bea89e287528aa6574cfecdc17372f576a7492`: Reliability #51968116212 and Build Examples #51968116174 were **in progress**. The sanitizer sub-job completed successfully; Windows validation and packaging were not yet complete.
- `003c3286735e0b3155026f3b799876c11738bb11`: Reliability #51968505543 and Build Examples #51968505563 were **in progress**. The ATL fixture now uses a 100-second WAV, a 60-second maximum chunk duration, 10-second overlap, valid SRT timestamps and explicit process-line callback coverage.
- `733e909a8edc58c97fbac86aceeb4bf2c4d597dd`: Reliability #51968735683 and Build Examples #51968735644 were **in progress**. This exact pair validates mandatory engine builds and actual ZIP-entry hashing.
- Upstream update watch #51968116229 completed successfully and canonicalized Patch 88. Bot commit `02321517c5c300f3ba7d0cca7721bfe2e814203d` is now the source parent for this handoff refresh.

All later pairs are on descendants of the earlier source history. The runs are not silently cancelled or superseded by a branch-wide concurrency group. Do not count any in-progress job as passed.

### Patch 94 — Vulkan execution host

`dbd703d...` added the job-scoped WTL-free Vulkan execution host. It owns model release/restore, one-shot classic/GGUF execution, chunk/resume execution, workspace lease lifetime and cleanup. `abc56c3...` corrected the cancellation adapter to forward the original job token. `003c328...` corrected unrealistic integration fixtures. The host still receives dialog-backed callbacks; 92C remains blocked.

### Patch 95 — Vulkan VAD audio preparation

`f3bea89...` added `VulkanAudioPreparation.h` and integrated it into `TranscribeDlg::transcribeVulkan`. Tests exercise VAD disabled, compaction, fail-open, no speech, insufficient savings and cancellation. The result owns packed PCM and timeline data until WAV writing completes. Exact-SHA acceptance is pending the descendant paired runs.

### Release packaging gate

`733e909...` makes the two approved Vulkan CLI builds mandatory on master and the test branch. Package validation requires exactly the three approved executables, the two CLI manifest entries, valid executable hashes, the required Silero VAD ONNX hash, no Whisper model weights, no extra ONNX model, and no CrispASR executable. The actual engine hashes, Silero hash and manifest bytes are checked inside the uploaded ZIP. Outer SHA256SUMS remains generated. Exact-SHA Build Examples #51968735644 was in progress; do not claim this new gate passed until its job and uploaded artifact are inspected.

### Previous package evidence (not a substitute for the new gate)

Build Examples #322 (run ID 51932338062) on `6e0a389...` was previously inspected:
- Artifact `WhisperDesktop-release-x64`, artifact ID 17907247508.
- Wrapper SHA-256: `931f4e103ddbb3e74e0b7754b2ee1a3563270f7dd0f9f2c392758d61f06e64c9`.
- Nested `WhisperDesktop.zip` SHA-256: `0a0d3a4aa6918ef2009efd3fe4c4bcc59cb4e9a506abee2b0b7530e8b43462a6`.
- `main.zip` SHA-256: `a1e84883342b11042a513a7f1bcb562c5456cda678f4352ee4a7cee42ec78f4b`.
- Inventory included `WhisperDesktop.exe`, `Whisper.dll`, classic Vulkan `whisper-cli.exe`, GGUF Vulkan `transcribe-cli.exe`, `silero_vad.onnx`, `engines.manifest`, notices/licenses and ONNX Runtime DLLs.
- No `.bin`/`.gguf` model weights and no CrispASR files.
- CLI manifest hashes matched both packaged CLI executables; Silero hash matched the pinned upstream hash; wrapper checksums matched both nested ZIPs.
- This older artifact is package evidence only; it is not physical GPU or real-audio validation and does not prove the new mandatory workflow gate passed.

### Cumulative-build safeguards

- Reliability and Build Examples have no concurrency cancellation group.
- Both workflows pin checkout to `${{ github.sha }}` and use full history.
- Reliability replays cumulative patches from its pinned clean base and checks exact source parity.
- Build Examples builds the complete checked-out commit.
- Patch 88 canonicalization bot commits remain in branch ancestry; the next exact-SHA pair must include them.

### Remaining limitations

- SubRipWords: the real leading-tab test is committed in `db569e8...`; formally close only after a successful exact-SHA pair includes it.
- No physical GPU execution, no real-audio English/Persian smoke test and no CUDA 12.4 dependency discovery/selective loading are established by CI.
- Explorer multi-file drag/drop manual smoke test remains pending.
- 92C headless startup remains blocked until the execution host can run without constructing `TranscribeDlg`/WTL.


## December 26, 2026 — Patch 95 VAD note test failure and correction

Reliability results:
- #51968116212 on `f3bea89e287528aa6574cfecdc17372f576a7492`: sanitizer job **success**; Windows job **failure**, only at the ATL VAD note assertion.
- #51968505543 on `003c3286735e0b3155026f3b799876c11738bb11`: sanitizer job **success**; Windows job **failure**, same single assertion.
- #51968735683 on `733e909a8edc58c97fbac86aceeb4bf2c4d597dd`: sanitizer job **success**; Windows job **failure**, same single assertion.

Confirmed root cause: the existing VAD note starts with a newline. The new assertion searched for `Speech detection skipped ` at index 0; its correct index is 1. The production note and user-visible text are unchanged. The test now checks index 1 and documents the preserved prefix.

At the time of this correction, Build Examples #51968116174, #51968505563, #51968735644 and #51969005441 were still running or queued on their respective exact SHAs. Reliability #51969005458 was also in progress on the documentation SHA `1e6318bfba895bce8d04257c8631e9dc7cfb86e0`; it cannot validate this later assertion correction.


## December 26, 2026 — Current branch, failed-run diagnosis and Patch 96

### Current branch ancestry

HEAD before Patch 96: `228dcff482158f28c2089672a9e3a76f1760d856`. The branch history contains the b3 coordinator milestone, b17 no-cancel workflow fix, coordinator lifecycle delegation to JobCoordinator, SubRip real-tab correction, Patch 94/95 Vulkan host work, mandatory-engine packaging gate and Patch 88 canonicalization. No incomplete snapshot replaced this ancestry.

### Exact-SHA results

- b3: Reliability #51962417543 **success**; Build Examples #51962417558 **success**.
- b17: Reliability #51963472651 **success**; Build Examples #51963472636 **success**.
- SubRipWords is accepted because `db569e8...` (the real-tab regression) is an ancestor of both successful cumulative pairs.
- #51967046161 and #51967046125 on `dbd703d...` failed Windows compilation: C2440/C2064 in `VulkanExecutionHost.h`, attempting to convert a const atomic to CancellationToken and mismatching the process-runner callback. `abc56c3...` forwards the original job token.
- #51967508957 on `abc56c3...` failed ATL tests due literal backslash-n SRT fixtures and a 1 ms WAV against a 0.5 ms chunk threshold. `003c328...` corrected the fixtures; Build Examples #51967509040 passed.
- #51968116212 (`f3bea89...`), #51968505543 (`003c328...`), #51968735683 (`733e909...`) and #51969005458 (`1e6318b...`) failed the same VAD-note assertion. The historical note starts with a newline; expected index is 1, not 0. Commit `228dcff...` fixes only the assertion. Build Examples #51968116174, #51968505563, #51968735644 and #51969005441 passed.
- Reliability #51969143729 and Build Examples #51969143669 on exact SHA `228dcff...` were still running at last inspection. Reliability sanitizer and Windows steps through ATL passed; its Windows job was building the transcribe.cpp Vulkan CLI. Build Examples was building the transcribe.cpp/GGUF Vulkan engine. Neither is counted as a pass yet.

### Cumulative safeguards

Both build workflows have no concurrency group or cancel-in-progress setting, check out `${{ github.sha }}` with full history, and validate their event SHA. Reliability replays all cumulative patches from its pinned clean base and verifies exact source parity. Build Examples builds the complete checked-out commit. Upstream Watch is read-only and does not modify the branch. A cancelled old run leaves that SHA unvalidated; a later descendant pair validates inherited source changes.

### Patch 96 — WTL-free Vulkan audio-input host (implementation pending CI)

Changed:
- New `Examples/WhisperDesktop/VulkanAudioInputHost.h`.
- `TranscribeDlg.cpp`, app project and filters.
- `Tools/AtlModuleTests/AtlModuleTests.cpp`.
- Reliability workflow, `patches/96-vulkan-audio-input-host.patch`, expected-files manifest.

The new host owns a GUID-named temporary workspace and RAII cleanup; PCM-to-WAV conversion; Media Foundation source-reader streaming/resampling and mono/stereo PCM16 WAV output; WAV sample loading for audio verification. It preserves 16 kHz conversion, progress and cancellation checks, PCM reuse and VAD-packed audio. The classic output-prefix separator is retained. The legacy CrispASR GUI path delegates through a narrow compatibility wrapper and remains excluded from the package. ATL tests cover PCM round-trip, MF source-reader conversion, sample count/progress, pre-start cancellation and explicit/destructor workspace cleanup.

The Patch 96 replay step generates a cumulative diff from the exact post-Patch-95 worktree using the committed path manifest. Patch 96 is not accepted until the next exact-SHA Reliability and Build Examples pair passes.

### Release artifact status and limitations

The older #322 artifact was inspected and contained the three approved executables plus Silero ONNX, excluded Whisper weights and CrispASR, and had matching CLI manifest hashes and pinned Silero hash. The newer mandatory-engine gate is in the workflow; inspect the actual latest successful Build Examples artifact and its manifest/ZIP hashes before accepting it. No physical GPU execution, real English/Persian audio quality or CUDA runtime discovery is proven by CI.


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


## Current exact-SHA validation and failure repair — December 26, 2026

### Current paired pass

Live candidate: `test/reliability-patches` at `17147ba535794e2e786f98e08440a1ca1a584f66` (parent `599c2d12a7996a2a96de2fc741bae149b3c3a643`). This is the latest fully validated source SHA.

| Workflow | Run | Result | Exact SHA |
|---|---:|---|---|
| Reliability | [#52007578256](https://github.com/soul7hu/WhisperDesktop/actions/runs/52007578256) | **success** | `17147ba535794e2e786f98e08440a1ca1a584f66` |
| Build Examples | [#52007578215](https://github.com/soul7hu/WhisperDesktop/actions/runs/52007578215) | **success** | `17147ba535794e2e786f98e08440a1ca1a584f66` |

Reliability jobs: portable ASan/UBSan passed all serializer, management-layer, Stage 3 and engine-manifest suites; Windows clean-source patch replay and exact source parity passed; ATL/CComObject smoke test passed; Release application, classic whisper.cpp Vulkan and isolated transcribe.cpp GGUF Vulkan builds passed. Build Examples passed the Release x64 application, both Vulkan CLI builds, package verification and uploads. No test assertion was removed or weakened to get this pass.

### Exact package artifacts and inspection

From Build Examples #52007578215:
- `WhisperDesktop-release-x64`: artifact ID `17936151224`, 39,732,498 bytes.
- `WhisperDesktop-x64`: artifact ID `17935548028`, 39,587,691 bytes.
- `main-x64`: artifact ID `17934874969`, 502,158 bytes.

The downloaded release artifact contains outer entries `WhisperDesktop.zip`, `main.zip` and `SHA256SUMS.txt`. `WhisperDesktop.zip` contains 15 entries including `WhisperDesktop.exe`, `Whisper.dll`, `vulkan/whisper-cli.exe`, `gguf-vulkan/transcribe-cli.exe`, ONNX Runtime DLLs, `silero_vad.onnx`, licences/notices, `Readme.txt` and `engines.manifest`. No `.bin`/ `.gguf` model weights, CrispASR or Parakeet entries are present. The readme describes the exact three bundled Whisper engine paths.

Verified hashes:
- `vulkan/whisper-cli.exe`: `0532c65431adeae8313efd1578996f21e4a68250e89f9bf80078090b4a134421` (matches `engines.manifest`).
- `gguf-vulkan/transcribe-cli.exe`: `d8611b5e037f4d939f86b1224def2a34592af3fc1c1a3f5c69280fcb5001a02e` (matches `engines.manifest`).
- Silero VAD v6.2.1: `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3` (matches `.github/upstream-sources.json`).
- `WhisperDesktop.zip`: `cf1481e75ae9b80771f78491f94dc436b169007d9fa9c845e9115358f533e6e7`.
- `main.zip`: `121785538d8b743356a86d23592eb1f538536a1449f355188f8455683ca68649`.

The embedded `SHA256SUMS.txt` matches both nested ZIP hashes. Reliability's resource check requires FileVersion/ProductVersion `1.0.0.0` and rejects `1.11.0.0`; the check passed. This is CI/package evidence only, not physical GPU inference or real-audio transcription validation.

### Recent failed runs — root causes and corrections

The following failed runs remain historical failures. Their fixes are included in the current exact-SHA pass:

| Failed run(s) | Confirmed root cause | Correction validated on current SHA |
|---|---|---|
| #51997382781 | ATL include errors: `Whisper::iContext` class/struct redefinition, cascading CComPtr interface errors, and incorrect/missing `iModel.h` include path. | Corrected interface declarations/include wiring. |
| #51999704753, #51999998607 | ATL test target did not link the `detectSileroSpeech` implementation. | Added/corrected test-target implementation wiring. |
| #51999704753, #52000317310 | Compile defects in the executor/output integration: void-returning `CAtlFile::Close()` treated as HRESULT and an undeclared VAD sample-rate symbol. | Propagate the actual flush HRESULT and use the defined sample-rate value. |
| #52001054099, #52000317271, #52004105829, #52004389208 | Intermediate dialog extraction had static/member mismatch, stale callback signatures, wrong argument counts and invalid `this` use. | Corrected declarations and callback routing through job services. |
| #52005383592, #52005424575 | Dialog/tests still called transcript-writer helpers after output writing moved behind job-owned services. | Updated call sites and tests to use the job-owned transcript-file writer. |
| #52002219469, #52002323537 | One ATL assertion: the synthetic successful execution left `outputCode` at its invalid default instead of modelling a successful output read. | Success fixture now explicitly sets `outputCode = S_OK`; failure assertions remain. |
| #52002792794, #52002934060 | Exact source parity failed because `VulkanTranscriptWriter.h` was missing from `patches/expected-files.txt`. | Added the file to the replay manifest. |
| #52003328862 | ATL test called removed `VulkanJobServices::setTranscriptWriter`. | Test uses the current job-owned transcript-file service and exercises serialization. |
| #52006610292, #52006688007, #52006777592 | Tests/call sites still used the old external-atomic `beginJob`/execution-context APIs after cancellation became per-job owned. | Migrated to returned `CancellationToken` values and added stale-token isolation assertions. |
| #52006900146 | Patch replay parity omitted the changed `BuiltinWhisperHostServices.h` contract comment. | Updated Patch 106 marker; current replay/source parity passes. |
| #52007222558, #52007432407 | ATL tests used `CancellationToken` without `WhisperDesktop::` namespace qualification. | Qualified test references in `17147ba`; ATL test passes. |

Other intermediate Build Examples/paired failures in this sequence are not independent regressions: #51998181579/#51998315078/#51998534238/#51998637998/#51998885639/#51999561292/#51999704758/#52001054142/#52004105885/#52004389302/#52005383597/#52005424577/#52006610273/#52006688039 are preserved by their exact run pages and correspond to the patch-replay, include/link, callback or writer integration defects above. Later runs on the corrected cumulative source passed. No failed run has been rewritten as a pass.

### Implementation state and next milestone

The latest commits establish per-job cancellation-state ownership, token propagation through `EngineExecutionContext` and `VulkanJobServices`, removal of `TranscribeArgs::cancelRequested`, and token-isolation tests. The WTL-free `VulkanJobExecutor` reuses the existing output coordinator and job-owned service adapters. The dialog still assembles Vulkan request settings from `appState`/`transcribeArgs`, and `TranscribeDlg::transcribe()` still owns engine callback wiring. The next milestone is to move that remaining orchestration and the model/session/event/audio/review/writer adapters into a job-scoped host. 92C remains blocked until the complete invoked service graph is independent of `TranscribeDlg`, WTL controls and dialog-capturing callbacks.

CUDA folder discovery/selective dependency loading, Explorer drag/drop manual validation, and physical GPU/real-audio smoke tests remain pending.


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

## 2026-12-26 verification update — Patch 88 guard and EngineJobHost

### Commits
- 5cd02be8e4c972cdfd3991056945cd2cae88a340: immutable engine execution config.
- e055b1995f6ba14b66158ca4e0c466edf72a4305: preserve final output path and engine request cases.
- ea8b6b0645aafde4f9a6cea4c79d61235b546346: Patch 88 repair ancestry/hash guard.
- 92898bb98bfbb7b574870f0992704a531ce512c9: EngineJobHost vertical slice (intermediate stale-tail issue).
- 3e741c50458652fe44d5e87f77692c7c0ef10be5: stale-tail correction.

### Recent run matrix
| Run ID | Commit | Workflow | Result at last inspection |
|---|---|---|---|
| 52014899985 | 5cd02be8 | Reliability | Success |
| 52014899988 | 5cd02be8 | Build Examples Release | Success |
| 52014978583 | e055b199 | Reliability | Success |
| 52014978547 | e055b199 | Build Examples Release | Success |
| 52015909973 | ea8b6b0 | Reliability | Success; portable ASan/UBSan 15/15 |
| 52015909959 | ea8b6b0 | Build Examples Release | Success; all 22 steps |
| 52016713516 | 92898bb | Build Examples Release | Failed at app compile |
| 52016713517 | 92898bb | Reliability | Failed at app compile |
| 52016835250 | 3e741c5 | Build Examples Release | Success; all 22 steps including app, Classic Vulkan, GGUF Vulkan and ZIP verification |
| 52016835255 | 3e741c5 | Reliability | Success; both jobs, clean replay/parity, ASan/UBSan 15/15, Windows app/ATL/optional engine checks |

### Failure details
The two 92898bb runs failed with cascading C2059, C2143, C2447 errors in TranscribeDlg.cpp lines 3538–3558. The old engineResult/enginePlan mapping remained after the new EngineJobHost::run return because the automated replacement matched the first inner return. 3e741c50 removes the entire stale tail. The portable EngineJobHost sanitizer tests passed on the intermediate commit; the WTL app compile was the failing surface. Do not classify these pinned intermediate runs as current unresolved failures.

### Patch 88 guard
reliability-test.yml now runs scripts/test_patch88_repair_guard.py. scripts/patch88_repair_guard.py requires event SHA ancestry and exact Patch 01–87 file-set/SHA-256 equality before branch repair. Unsafe repair exits 2, records JSON/text evidence, skips branch write, and leaves event-SHA replay intact. Synthetic tests cover safe descendant, hash mismatch, extra file, and unrelated history. Guard test passed in Reliability runs 52015909973 and 52016835255.

### EngineJobHost verification
- Added WTL-free Examples/WhisperDesktop/EngineJobHost.h.
- Added IEngineJobServices and EngineJobResult.
- TranscribeDlg::transcribe now delegates through TranscribeDlg::EngineJobServicesAdapter and EngineJobHost::run.
- Added testEngineJobHost() to ManagementLayerTests.cpp.
- The portable ASan/UBSan test job passed 15/15 on corrected commit 3e741c50.
- Release app compile and all optional engine/package steps passed on 3e741c50; Reliability app compile and all optional-engine checks also passed. Runs #52016835250 and #52016835255 are both fully green.

### Next verification
Exact-head source 3e741c50 is now fully verified: Release #52016835250 and Reliability #52016835255 both succeeded. The guard-commit pair #52015909973/#52015909959 also succeeded. Proceed with the TranscriptionJobHost slice described above and add ATL host-lifecycle tests. Keep overhaul.md as primary roadmap and preserve the engine/GPU/product constraints.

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


## Patch 112 package verification details

The release ZIP artifact was downloaded from the exact-SHA Build Examples run. Actual nested ZIP bytes were hashed independently; the outer `SHA256SUMS.txt` matched both. The application ZIP inventory was 15 entries and its engine manifest matched the bytes of both optional CLIs. The only required ONNX model was Silero VAD; no model weights or CrispASR executable were included. See the Patch 112 closeout above for exact artifact IDs and SHA-256 values.

## Patch 113 validation gate

Patch 113 passed the exact-SHA Reliability + Build Examples pair. See the closeout record for job-level evidence, downloaded release artifact inventory, manifest hashes and ZIP checks. Do not infer physical GPU/audio acceptance from CI.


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

## Patch 115 — validated output observer separation

`ITranscriptionJobObserver` now owns final/staging path, transaction failure, audit warning, commit, release and job-event notifications. `ITranscriptionJobServices` is limited to execution and output-unit reporting. `TranscriptionJobServicesAdapter::execute()` still calls `dialog_.transcribe()`; Patch 116 targets that remaining WTL execution boundary. Keep `TranscriptionJobHost`, `TranscriptionJobRunner` and `OutputTransaction` authoritative; preserve final-path snapshot before cancellation, staging path/audit path updates, begin/publish failures, audit warning semantics, commit boundary ordering, releaseResourcesOnce behavior, diagnostic routing, and the worker/UI wait boundary. Add fake observer tests for ordering and resource release. A following slice must move the body of `TranscribeDlg::transcribe` behind a WTL-free engine-job execution host; do not claim 92C headless startup is complete until `TranscriptionJobServicesAdapter` no longer calls the dialog. Preserve the current `VulkanJobContext` lifetime and reviewSnapshot ownership when doing so.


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


## Patch 117 — failed first attempt and corrected exact-SHA validation

- Implementation SHA `ba3ef74f990c639b14515529416657bf077e9ede`; correction SHA/current source checkpoint `293b8b4f189aceb2dc09c5db588a3d481ff67db1`.
- First attempt: Reliability [#52132666749](https://github.com/soul7hu/WhisperDesktop/actions/runs/52132666749) and Build Examples [#52132666739](https://github.com/soul7hu/WhisperDesktop/actions/runs/52132666739) both failed on the exact implementation SHA.
  - Reliability portable jobs `161202942587` and `161202942965` failed to compile because `FakeEngineJobServices::runCrispAsr` no longer overrode a method in `IEngineJobServices`. Root cause: portable test fake was not split with the production interface.
  - Build Examples job `161202942624` failed at `TranscribeDlg.cpp(2737)`: `EngineJobExecutionServicesAdapter` was unqualified even though it is in namespace `WhisperDesktop`. Later `CA2W`/initialization diagnostics cascaded from the undeclared type.
  - Correction also normalized the single mixed-ending line in `WhisperDesktop.vcxproj.filters` to CRLF.
- Correction SHA `293b8b4f189aceb2dc09c5db588a3d481ff67db1` qualifies the adapter, adds a separate `FakeLegacyEngineJobServices`, updates Crisp and legacy-settings tests to pass the optional interface, and adds cancellation checks proving no legacy callback runs after cancellation. ATL tests now cover the same cancellation boundary. Patch 117 replay manifest includes `Tools/PortableTests/ManagementLayerTests.cpp`.
- Corrected exact-SHA pair: Reliability [#52133352239](https://github.com/soul7hu/WhisperDesktop/actions/runs/52133352239) and Build Examples [#52133352206](https://github.com/soul7hu/WhisperDesktop/actions/runs/52133352206), both targeting `293b8b4f189aceb2dc09c5db588a3d481ff67db1`.
- At last inspection: portable ASan/UBSan job `161205147306` was running sanitized tests; Reliability Windows job `161205147648` was at ATL/CComObject smoke tests; Build Examples job `161205147031` was building WhisperDesktop/main examples. No failure was reported at that checkpoint. Do not call Patch 117 validated until all three jobs complete successfully and the package is inspected.


## Patch 117 — corrected exact-SHA validation and artifact inspection — 2026-12-27

- Source implementation commit: `ba3ef74f990c639b14515529416657bf077e9ede`; corrected and validated source checkpoint: `293b8b4f189aceb2dc09c5db588a3d481ff67db1`.
- Exact paired workflows both succeeded on the corrected SHA: Reliability [#52133352239](https://github.com/soul7hu/WhisperDesktop/actions/runs/52133352239), Build Examples [#52133352206](https://github.com/soul7hu/WhisperDesktop/actions/runs/52133352206). Reliability portable ASan/UBSan job `161205147306` passed all steps; Windows job `161205147648` passed exact-SHA verification, cumulative patch replay/source parity, ATL/CComObject, ONNX/Silero, shader/editor, application/interop, classic Vulkan and GGUF Vulkan steps. Build Examples job `161205147031` passed the main application, both Vulkan CLI builds and release ZIP checks.
- Failure history: initial source SHA `ba3ef74...` failed #52132666749/#52132666739. Portable fake still implemented the removed core Crisp method; Windows caller did not qualify `WhisperDesktop::EngineJobExecutionServicesAdapter`. Corrected in `293b8b4...` with separate portable legacy fake, namespace qualification, cancellation assertions, normalized filters and portable test in Patch 117 replay manifest. Corrected pair has no failures.
- Release artifact `WhisperDesktop-release-x64` ID `17985803975`, 39,739,943 bytes, artifact SHA-256 `9063cfeaea813f194d6170d68b5240bb4efde45f6e412c68cd9490a1334c8373`. It contains `WhisperDesktop.zip`, `main.zip`, `SHA256SUMS.txt`; nested hashes match: app `7d1a0028fd8e874d89cd9ad02bc6004d7d471661b20c68fcbe32b4c843c4327f`, main `4921e0e1689b8e0852cd6885c5a99cee1c6987988802c2a23346901db5eb1112`.
- App ZIP contains 15 entries and the required app/Whisper DLL, both Vulkan CLIs, ONNX runtime, Silero VAD and engine manifest. Manifest hashes match the actual binaries: classic `15fd35a411101a5b8430c28f01da41eb996ee425059b3b409726c705ce057cb0`; GGUF `0a24552b201ca0747275c944bf3a2286babc8716d861e471e6aa317d6a99f8a1`. Silero: 2,327,524 bytes, SHA-256 `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. No `.bin`/`.gguf` weights or CrispASR files.
- Other exact-run artifacts: Reliability test source `17986540434` (14,575,516 bytes); Reliability x64 `17985869107` (39,595,036 bytes); Build Examples x64 `17986447224` (39,595,071 bytes); main x64 `17985329622` (502,158 bytes). Release package evidence is the Build Examples release artifact above.
- The release attachment step was skipped by workflow design; the workflow uploaded a release-ready artifact, not new GitHub release assets. Existing published `v1.0.0` release remains separate; master/candidate resource-version parity and installation/portable behavior remain open.
- CI proves compile/test/package behavior only; it does not prove physical RTX 3050 Ti inference, real English/Persian audio quality, or CUDA discovery.


## Patch 118 — concrete WTL-free transcription-job service — validation pending

- Source implementation: `c3ded3f60326486c55b996067a625ba38a3114a5`.
- First correction: `7a8d5624c6859f15500cdacc851cd593ec7334e6`.
- Current corrected source SHA: `9da6f66c6fd684a995245c67676f72707aa08ee4`.
- Exact-SHA pair: Reliability [#52140329898](https://github.com/soul7hu/WhisperDesktop/actions/runs/52140329898) and Build Examples [#52140329831](https://github.com/soul7hu/WhisperDesktop/actions/runs/52140329831), both testing `9da6f66...`.
- Reliability portable ASan/UBSan job `161227547061` passed all 15 steps. Reliability Windows job `161227547416` had passed application and ATL/CComObject tests, shaders, WebView2/editor and interop; classic Vulkan CLI build was active at last inspection. Build Examples Release x64 job `161227546563` had passed the application build; classic whisper.cpp Vulkan CLI build was active. No failure had appeared on this corrected SHA at the last inspection.
- Earlier failed pairs and root causes: `c3ded3f...` failed #52139471449/#52139471496 due to nested observer namespace qualification and const Prepared factory signatures; `7a8d562...` failed #52140001370/#52140001395 because the observer `onPrepared` contract was unintentionally changed to non-const. The corrected SHA restores the read-only observer signature while retaining mutable factory access. Do not overwrite these failed-run records.
- ATL regression coverage exercises service construction/execution without `TranscribeDlg`, single-use behavior, prepared audio-reader lifetime, cancellation after open before engine-service creation, preparation HRESULT propagation, engine HRESULT failure and output-unit reporting. Existing ATL engine-host tests separately cover legacy Crisp callback success/failure/no-service/cancellation and observer ordering. Portable sanitizer suite passed; this new service's COM/ATL-specific behavior is covered in Windows ATL.
- No release artifact from the failed builds is accepted. Wait for the corrected pair and inspect its artifacts before closing Patch 118.
- Next 92C step: extract job-context/model-session/service composition and replace the dialog-as-`IEngineExecutionEvents` dependency with an injected event adapter/no-op headless sink. The WTL result/transaction observers remain UI adapters; Crisp stays optional external compatibility, never a bundled engine.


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
- 92D five-variant application-to-management-to-engine integration, local-only Model Manager inventory/import/removal/update lifecycle, CUDA runtime v4 dependency closure and selective DLL loading, master 1.0.0/version parity, final installation/portable checks, Explorer drag/drop, and physical RTX 3050 Ti plus real English/Persian audio/performance/memory acceptance remain open at this historical checkpoint.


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
- Historical Model Manager audit (pre-local-only resource decision): the old catalogue/download/import/use/remove lifecycle had no Windows filesystem/WinHTTP/async dialog integration tests. Current project policy is local inventory/import/use only; Whisper weights must not be downloaded. Retain the old security findings as history, not as permission to add download flows.
- Historical CUDA audit (before Patches 134–137): only capability/readiness/backend-selection scaffolding existed. Patch 137 supersedes that state with dedicated CUDA hosts, runtime manifest v4, selective DLL staging, shared output/review and chunk identity; actual inference remains pending compatible prebuilt executables.
- At this historical checkpoint, 92C/92D, Model Manager Windows hardening/tests, CUDA implementation, master version 1.0.0 parity, installation/portable checks, Explorer drag/drop and physical RTX 3050 Ti GPU plus real English/Persian audio acceptance were still outstanding. Current 92C acceptance is recorded at the top of this file.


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

Patch 127's CLI model-path synchronization and Windows path-safety tests are implemented and validated. Patch 128 adds redirected JSONL capture and a real local smoke harness, but the actual transcription has not yet been executed on the user's machine. After the latest d248d6b exact-SHA pair completes, run `Tools/HeadlessSmokeTest.ps1` with the confirmed `ggml-medium.bin` and repository `SampleClips/jfk.wav` for built-in Whisper and classic whisper.cpp Vulkan. Review the JSONL events and SRT; confirm no-overwrite/hard-link behavior and explicit replacement. Then perform a real OS Ctrl+C/Break during a longer live job and verify stopped exit code 130 with no partial output. 92C remains open until these local tests pass. 92D, Model Manager, CUDA selective loading, Persian GGUF integration and overall overhaul remain open.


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

### Historical UI/CUDA baseline at #608 (superseded by Patch 137)
At that checkpoint LoadModelDlg exposed Built-in Whisper, Auto Vulkan policy, classic whisper.cpp Vulkan (GGML), transcribe.cpp Vulkan (GGUF), and classic whisper.cpp CUDA (GGML). CUDA was only a selection/readiness option; no CUDA CLI or dedicated execution host existed yet. Patch 137 now exposes both CUDA formats and wires dedicated hosts, but real inference remains unverified.
Build Examples #608 verified the three base packaged executables: WhisperDesktop.exe, vulkan/whisper-cli.exe and gguf-vulkan/transcribe-cli.exe. No optional CUDA CLI was present. The package rejected model weights, non-Silero ONNX files and CrispASR.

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

## Validation status — 2026-12-28, source SHA 125e5a3

### Completed
- Build Examples workflow run #612 (`52375440252`): **success**. Build app/main examples, classic whisper.cpp Vulkan CLI, transcribe.cpp GGUF Vulkan CLI, package and verify release ZIPs all succeeded.
- Reliability workflow run #992 (`52375440122`):
  - Exact event SHA checkout: passed.
  - Patch 88 branch-repair safety guard: passed.
  - Portable logic tests: passed.
  - Patch generator line-ending test: passed.
  - Clean source tree + cumulative patch replay/source parity: passed, including Patch 133.
  - ATL module and CComObject lifetime smoke test: passed; includes `testCudaRuntimeDirectorySelection`.
  - Portable ASan/UBSan job: passed.
  - Isolated transcribe.cpp Vulkan CLI build and its --help smoke test completed successfully. Reliability run #992 finished with conclusion success; both Windows and portable ASan/UBSan jobs passed.

### Package evidence from Build Examples #612
- `WhisperDesktop-release-x64.zip`: 39,933,838 bytes; package verification succeeded.
- The app directory contains `WhisperDesktop.exe`, `Whisper.dll`, ONNX Runtime DLLs, `silero_vad.onnx` (2,327,524 bytes), manifest, licenses, and the two optional Vulkan CLI executables.
- The release ZIP verifier requires exactly the three approved engine executables and rejects extra ONNX files except the bundled `silero_vad.onnx`. No CUDA CLI or Whisper model weights were packaged.
- The CI step downloads the pinned Silero VAD asset and verifies its SHA-256. No CUDA DLLs/toolkit were downloaded. This is the one model-asset download that must be reconciled with the user's broad no-model-download rule before triggering further builds.

### CUDA-specific test coverage
- ATL test `testCudaRuntimeDirectorySelection` covers:
  1. Toolkit root with `bin` and no root-level DLLs.
  2. Direct runtime DLL folder with `cudart64_12.dll` at its root.
  3. A recursive root with no `bin`.
- The test passed in Reliability #992's ATL smoke-test step.
- This validates folder selection only. It does not prove a CUDA executable exists, that all real runtime dependencies resolve, or that GPU inference runs. No CUDA CLI binary is packaged, so end-to-end CUDA execution remains untested and intentionally disabled.

## 2026-12-28 — Local CUDA bundle audit

User-supplied folder inventory completed without modifying files or downloading anything.

Present: `cudart64_12.dll`, `cublas64_12.dll`, `cublasLt64_12.dll`, prebuilt `ggml-cuda.dll` (798,257,152 bytes), and `llama-cli.exe` plus other llama.cpp tools.

Absent: `nvcc.exe`, `ptxas.exe`, `cuda_runtime.h`, `cublas_v2.h`, `cudart.lib`, `cublas.lib`, `nvrtc.lib`, `nvJitLink.lib`, `compute-sanitizer.exe`. This is a runtime/prebuilt bundle, not a development toolkit; do not download missing components. A local Completed 2026-12-28 without loading a model: `llama-cli.exe --version` reported `1.2.0-dev` (build 13717, commit `e7f360d90`); `--list-devices` reported `CUDA0: NVIDIA GeForce RTX 3050 Ti Laptop GPU (4095 MiB, 3295 MiB free)`. Both exit codes were 0.

The bundled `ggml-cuda.dll` is not proven compatible with pinned whisper.cpp GGML ABI. Current `CudaRuntimeResolver` follows static/delay PE imports only; dynamic backend plugins require explicit dependency roots and fingerprints. CUDA Whisper execution remains disabled until this is addressed and a dedicated compatible CUDA CLI/adapter is available.

Local VAD evidence: an already-packaged `silero_vad.onnx` exists in the user's current release folder, size 2,327,524 bytes, SHA-256 `1A153A22F4509E292A94E67D6F9B85E8DEB25B4988682B7E174C65279D8788E3`. Runtime already resolves it beside the application executable. CI currently downloads this same pinned model during packaging; a no-model-download CI fix still requires placing this existing local asset into a source-controlled project path (or otherwise making it available to the workflow). Do not trigger new CI runs until the asset source is reconciled.


This confirms the existing llama.cpp CUDA runtime can initialize and enumerate the GPU. It does not validate Whisper CUDA execution, the pinned whisper.cpp GGML ABI, or model transcription. No CUDA/model downloads were performed.



## Historical Patch 134–136 CUDA checkpoint — superseded by Patch 137

**Decision:** CUDA is targeted for both classic whisper.cpp/GGML `.bin` and transcribe.cpp/GGUF on Windows x64, alongside the existing Vulkan variants. Three engine families / five concrete variants; Auto Vulkan remains a policy. This is an approved roadmap target, not a claim of current support.

**Implementation facts at historical branch checkpoint 8b035a770cae5894a4b68e0653755f0701140626:**
- UI and CLI expose classic whisper.cpp CUDA (GGML) only.
- `EngineBackend::supports` currently allows whisper.cpp CUDA on Windows, but transcribe.cpp CUDA only on Linux.
- Runtime preflight resolves the selected classic CUDA executable and recursively checks static/delay PE imports, x64 layout, driver API and device availability.
- `VulkanJobExecutor` intentionally returns unsupported after CUDA preflight and before Vulkan parsing/audio preparation. `VulkanChunkRunner` returns `E_NOTIMPL` before workspace/journal creation for CUDA.
- `EngineJobHost` currently routes `whisperCppCuda` to the Vulkan-named `runVulkan` service. This is an architectural seam to fix first; it is not evidence that CUDA uses Vulkan parsing.
- Resolver does not discover arbitrary dynamic `LoadLibrary` plugins. Any CUDA backend plugin must be an explicit dependency root with recursively resolved imports and a stable fingerprint.
- The user's existing llama.cpp runtime bundle enumerated the RTX 3050 Ti successfully with no model loaded. This does not prove Whisper CUDA compatibility or inference.
- The earlier audit incorrectly treated the transcribe.cpp documentation as settling Windows support. Subsequent inspection confirmed a Windows CUDA workflow, but it uses CUDA 12.9 and does not build the required `transcribe-cli.exe`; the user's runtime is 12.4.
- No CUDA executable is packaged. No CUDA or Whisper model downloads are permitted. A complete Toolkit is a source-build requirement, not a universal runtime requirement.
- Runtime Silero VAD lookup remains the bundled `<exe-dir>\\silero_vad.onnx`.

**Validation gate:** Separate command/device/result protocols; no Vulkan parser reuse; x64/runtime/plugin dependency closure; real inference on the intended model format; cancellation and output transaction safety; backend-specific chunk journal fingerprint; exact-SHA Reliability + Build Examples pair and package verification. CI remains paused until the existing VAD packaging download is reconciled with the user's no-download requirement.



## Patch 134 — classic CUDA dispatch isolation (2026-12-28)

Branch tip: `4a05b4514da331f770db986b1b0136a06d6870ad`.

**Source changes committed, validation pending:**
- `EngineJobHost.h`: new distinct `IEngineJobServices::runCuda`; classic CUDA callback routes to it.
- `EngineDispatcher.h`: CUDA removed from `isVulkanEngine`, preventing Vulkan fallback classification.
- `EngineJobExecutionServicesAdapter.h`: new guarded CUDA adapter returns `E_NOTIMPL` and an explicit diagnostic without invoking Vulkan code.
- `ManagementLayerTests.cpp`: portable assertion that a classic CUDA plan calls CUDA exactly once and Vulkan zero times.
- `AtlModuleTests.cpp`: wrong job/engine rejection and fail-closed CUDA adapter assertions.
- Added `patches/134-dedicated-cuda-dispatch.patch` manifest and Reliability workflow step to generate/apply/check Patch 134 from the exact post-Patch-133 clean tree and compare replayed source bytes.

No CI was triggered. Reliability and Build Examples still download the pinned Silero VAD asset, which must be reconciled with the user's no-model-download rule before any new run. Therefore Patch 134 is **not validated** yet; compile/test/replay checks remain pending.

The approved roadmap remains CUDA for both classic GGML `.bin` and transcribe.cpp GGUF. The latter is not currently Windows-capable in the pinned upstream configuration (documented Linux + NVCC); a reviewed Windows build/port is required before enabling it.



## 2026-12-28 — CUDA CLI/process slice and dynamic backend discovery (Patches 135–136)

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

**Important boundary at Patch 136:** `EngineJobExecutionServicesAdapter::runCuda` still returned `E_NOTIMPL`. Patch 137 supersedes this: both CUDA hosts are now wired through shared output/review and queue/headless dispatch, but remain fail-closed until matching prebuilt binaries and real inference are verified.

**Validation status:** no CI was triggered because Reliability and Build Examples still download the pinned Silero VAD asset, contrary to the current no-download requirement. The fresh local checkout `/chatgpt/WhisperDesktop-cuda-work` reached the branch before Patch 136, but this machine exposes no `g++`, `clang++`, `cl.exe`, CMake or MSBuild command; therefore no local compile was possible. Patch 135/136 tests are added but unexecuted. No Whisper model, CUDA DLL/runtime/toolkit, or Silero asset was downloaded by this work.

**Current next steps:** obtain or build compatible pinned CUDA executables with CUDA 12.4-compatible runtime and compute architecture 8.6, then verify `.bin` and GGUF inference on the RTX 3050 Ti. Do not download models, runtime components or CUDA Toolkit files. Keep CI paused until the VAD packaging download is reconciled.



## Historical Patch 136 safety note — dynamic plugin size and ABI (superseded by Patch 137)

Patch 136 discovers a matching `ggml-cuda.dll` only beside the selected Whisper executable and makes it a second PE dependency-closure root. It does not yet solve two remaining deployment constraints:

- The existing `CudaRuntimeResolver::inspectPe` currently rejects PE files larger than 512 MiB and reads accepted images into a byte vector. A large dynamically loaded CUDA backend can exceed that cap; the user's separate llama.cpp `ggml-cuda.dll` was inventoried at roughly 798 MB, but it is not assumed ABI-compatible and must not be used as the Whisper plugin. Before relying on large bundled plugins, replace the whole-file copy with bounded/memory-mapped PE inspection or another measured safe strategy.
- The complete resolved closure is not yet cryptographically fingerprinted and bound to the CUDA chunk journal. Do not enable CUDA chunk/resume until each resolved DLL (including the bundled plugin) and the driver/device identity participate in the backend fingerprint.


## Historical integration boundary — engine-neutral transcript/output pipeline (implemented by Patch 137)

Read-only inspection of `VulkanOutputCoordinator.h` shows why the new CUDA process result must not yet be wired directly into it:
- It consumes `VulkanExecutionResult`, reports `usedVulkan`, and emits Vulkan-specific diagnostics/reasons.
- Its repeat-quality guard calls `VulkanCli::repeating` twice, despite operating on common transcript cues.
- It owns important shared behavior that must be preserved: process/read HRESULT ordering, the `audioVerify=0` repeat guard, missing-segment fallback, VAD timeline remapping, builtin audio verification, review publication, audit persistence, cancellation ordering and transcript writer HRESULT handling.

Implemented by Patch 137: the engine-neutral external execution result contract (release/process/read/restore codes, exit code, diagnostics and common transcript cues) and transcript-quality repeat detector are shared by the output/review coordinator. The existing Vulkan adapter remains as a compatibility wrapper, and both dedicated CUDA hosts use the same shared pipeline with separate `usedCuda` reporting and no Vulkan command/log parsing.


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


## 2026-12-30 — Patch-set replay verification green; Unsupported/fallback integration coverage

**Branch context:** `arena/fd66756b-whisperdesktop`, branched from `5e38483` of `test/reliability-patches`. Patch replay base remains `080e7e1` (v1.0.0). The Reliability "Verify the patch set reproduces the branch" step failed on three successive defects, all now fixed and proven locally before dispatch:

- `7afede4` — step 11 used a three-dot diff (`080e7e1...HEAD`), but the v1.0.0 tag and the reliability branch are in unrelated root histories, so git exited 128 ("no merge base"). Switched to a two-dot tree comparison.
- `b24c178` — `missingFromPatches` was blob-based and over-strict: `WhisperNet/API/eLanguage.cs` differs from the base only by line endings, and patch 02's change to it is line-ending-only, so applying with `--ignore-whitespace` is a no-op and the file never enters the replay `touched` set. The normalized content comparison (line endings/BOM-insensitive) already proves reproduction for all 232 manifest files, so `missingFromPatches` is now informational only and reproduction stays enforced by the normalized content + existence check.
- `97ea18a` — commit `d1d1164` ("remove duplicate patch 159 replay block") deleted **both** copies of the Patch 159 replay block (42 lines = two identical 21-line blocks), so `Tools/PortableTests/IntegrationContractTests.{cpp,h}` (in `patches/expected-files.txt`) were never created in the replayed tree and step 11 failed on exactly those two missing files. One block was restored at its original location (after the Patch 158 verification), with a comment recording why a single copy must remain.

**Local evidence (exact-worktree replay):** replaying patches 01-87 plus generated manifests 88-159 from `080e7e1`, *excluding* 159 and 92b2b2a, reproduced the CI failure precisely: `contentMismatches: 0`, `existenceDiffers: 2` (only the two IntegrationContractTests files). Adding 159 back gave 0/0. Conclusions: patch `92b2b2a-context-callback-router.patch` is fully redundant (later manifests/planner sync its four files), and patch `00-reviewed-performance-and-loader-base.patch` is not required; neither needs a workflow reference.

**CI results (exact-SHA gates):**
- `97ea18a`: Reliability run `52819899538` **success** (patch preparation, exact reproduction step, serializer benchmark, isolated CLI/app builds; ASan/UBSan job also success); Build Examples run `52819904524` **success**.
- `4a62323`: Reliability run `52823292803` **success**; Build Examples run `52823296840` **success**.

**New integration coverage (`4a62323`):** the cross-engine harness defined `IntegrationOutcome::Unsupported` but never exercised it. Two tests now close that gap end to end (planner → dispatch → host → runner → commit boundary → publication), locally verified at `-O2` and under ASan/UBSan with `-Wall -Wextra -Werror`:
- `testExplicitUnsupportedFailsClosed` — all five engines with an explicit choice fail closed: external engines stop at `unsupportedPlanCode` before the commit gate (commitCalls/outputQueries 0, single dispatch, no publication); the builtin engine crosses the gate and fails with the runner no-output code (`0x800700E8`).
- `testAutoVulkanUnsupportedFallsBackToBuiltin` — AutoVulkan plans for both Vulkan engines (classic GGML and GGUF) fall back to the builtin engine on Unsupported, which completes and publishes through the shared commit boundary (`runtimeBuiltinFallback`, two dispatches); without a reusable PCM buffer the fallback prepares audio input exactly once. The harness fake now completes genuine fallback dispatches and reports output units for them; `runIntegrationJob` gained a `hasReusableAudioBuffer` parameter (default true). The edited files ride patch 159's manifest, so no patch-file edit was needed.

**Audit reconciliation (see AUDIT-FINDINGS.md §11):** F3 (no tests executed) is closed — portable tests, the integration harness, and the exact patch-replay verification run in CI on the gates above. F5 is fixed in the current tree (`Whisper/Whisper/MelStreamer.cpp:662` now multiplies by `sizeof( StereoSample )`). F6 (BOM/CRLF churn) is mitigated by the workflow's four-file normalization plus the normalized step-11 comparison, but remains a known wart.

**Still pending (unchanged):** physical RTX 3050 Ti CUDA inference, real model/audio acceptance, and interactive Windows acceptance require the workstation; hosted compilation/package validation does not prove GPU inference. The external CUDA engine workflows from the section above remain the path for that evidence.

## 2026-12-30 — ATL engine/output composition test (92D)

- New `testTranscriptionJobHostEngineComposition` in `Tools/AtlModuleTests/AtlModuleTests.cpp` (`2ca24b4`, +332 lines, additions only). It composes the production chain on real files — `TranscriptionJobHost` + `OutputTransaction` → `TranscriptionJobExecutionServices` (prepare/factory) → `EngineJobExecutionHost` → `EngineJobHost` — with an injected `IEngineJobServices` double that writes transcript/audit into the preparation-supplied staging file and reports output units. Scenarios: Built-in success publishes transcript + audit sidecar and removes staging; engine failure (`E_FAIL`) preserves the previous transcript, publishes no audit, cleans staging; cancellation during the run stops before the commit boundary; explicit classic Vulkan and explicit transcribe.cpp GGUF Vulkan (real `EngineJobRuntimeProbe` with injected format/availability) dispatch to `runVulkan` and publish; audio preparation failure creates no engine services and leaves the destination untouched.
- The ATL suite is Windows/MSVC-only, so this was verified by exact-SHA CI rather than locally: Build Examples `52829919586` **success**; Reliability `52829914566` **success**, including the "Run ATL module and CComObject lifetime smoke test" step, the ASan/UBSan job, patch replay, and the exact-reproduction step. `AtlModuleTests.cpp` is last touched by manifest patch 158, so `patches/` and `expected-files.txt` required no change.
- Together with the portable harness (patch 159, incl. the `4a62323` Unsupported/fallback coverage), the 92D GitHub-side matrix is closed. Still pending on the workstation: RTX 3050 Ti CUDA inference, Persian GGUF real-audio test, interactive Windows acceptance (see the `overhaul.md` top reconciliation).

## 2026-12-30 — GGML dequant known-answer precision tests

- New `Tools/PortableTests/GgmlDequantTests.cpp` (`551b845`) pins the numeric behavior of `Whisper/Whisper/ggmlQuants.cpp` — the load-time dequantizer for every quant type without a native GPU path — against vectors computed independently from the published ggml block layouts (seeded payloads, dyadic scale/min fields, exact fp32 results): all ten quant types to fp32 (incl. a two-block q5_1 stride case), q4_0/q4_K exact fp16 bit patterns, a 4352-element checksum crossing the 4096-element fp16 chunk boundary, plain f16/f32 pass-throughs, block/type-size/tensor-byte metadata and the native-GPU split, and the `computeQuantGpuLayout`/`repackQuantToGpu` planar contract. The TU includes the production `.cpp` directly (empty `GgmlStub/stdafx.h` satisfies the PCH include; a scoped `#pragma GCC target("avx2,f16c")` carries the arch requirement on the plain portable compile lines); production sources untouched. A runtime CPU guard skips loudly if AVX2/F16C are absent.
- Verified locally before dispatch at the exact CI flags (`-O2`, and ASan/UBSan with `-Wall -Wextra -Werror`) and by a faithful local patch replay: 234/234 expected-files entries reproduced (manifest now 234 files; new `patches/160-ggml-dequant-known-answers.patch` + one replay block after Patch 159).
- Exact-SHA CI on `551b845`: Reliability `52839401812` **success** (Windows portable gate, patch replay incl. Patch 160, exact-reproduction step, ATL smoke test; Linux ASan/UBSan job incl. sanitized dequant compile+run); Build Examples `52839406136` **success** (portable loop incl. `ggml-dequant-tests.exe`).
- **Provenance (WhisperDesktopNG):** NG's CPU dequant precision tests are **adopted into the portable suite** as `Tools/PortableTests/GgmlDequantTests.cpp` (`551b845`; all three gates — Windows g++ step, Linux ASan/UBSan job, `build.yml` loop), confirmed with the user 2026-12-30. The *approach* was adopted and re-implemented with exact known-answer vectors instead of NG's model-file reference checker, whose literal files cannot enter the g++ portable gates (needs NG's vendored `ggml.h` + real model files; tolerance-based, Windows/MSVC-only). NG's GPU/WARP quantization harness was evaluated and deliberately not adopted (see the `PROJECT-HANDOFF.md` 2026-12-30 NG section); no NG code was merged — MPL-2.0 would permit reuse, but nothing else qualified.

## 2026-12-30 — Windows 11 native UI refresh (Tier 1+2, Patch 161)

- User-approved ("do both") native Win11 refresh delivered through the patch-replay system as manifest patch 161 (`patches/161-win11-window-chrome.patch` + replay block after Patch 160; `expected-files.txt` 234→237). No framework or layout redesign (Tier 3 excluded), no custom-drawn fake theme.
- **Tier 1:** the application manifest gains `supportedOS` entries (Windows 8/8.1/10/11) with `<compatibility>` before `<asmv3:application>`; new header-only `Examples/WhisperDesktop/Win11Chrome.h` applies DWM rounded corners (`DWMWCP_ROUND`, attribute 33) and Mica backdrop (`DWMSBT_MAINWINDOW`, 38) and an immersive dark title bar following the system theme (20, fallback 19) — all feature-detected at runtime with dynamic loads, no new link dependencies, older Windows unaffected. Seven `IDD_*` dialog templates move from Calibri to Segoe UI Variable Text; other dialogs keep Calibri.
- **Tier 2:** standard Common Controls are darkened through the undocumented uxtheme `AllowDarkModeForWindow` (ordinal 135), only when the system is in dark mode (registry `AppsUseLightTheme`). A grep audit confirmed no owner-drawn controls among the wired dialogs, so darkening is safe. `ApplyWindows11Chrome(m_hWnd)` is the first line of `OnInitDialog` in ten dialog classes: Capture, LoadModel (incl. nested CrispAsrOptions), ModelManager, ModelAdvanced, Transcribe (incl. EngineBackendOptions, RefinementReview, AudioReview), TranscriptEditor.
- **CI findings (recorded because both are easy to reintroduce):** `GetProcAddress` takes `LPCSTR`, so the ordinal must be `MAKEINTRESOURCEA(135)`; `MAKEINTRESOURCEW` fails MSVC compilation (`4e3bcfe` Build gate `52844611297`). The patch-verification step's `$sourceExtensions` must include `.manifest`: Patch 161 lists `Examples/WhisperDesktop/WhisperDesktop.manifest` in `expected-files.txt`, but the extension filter excluded it from "changed sources", so step 11 failed on `unexpectedInManifest` while the replay itself was byte-exact — a gap the local content replay did not replicate because it did not model the extension filter (`9c6fbd6`).
- **Evidence:** faithful local replay reproduced 237/237 expected files. Exact-SHA CI on `9c6fbd6`: Reliability `52847921067` **success** (Patch 161 replay + exact-reproduction step incl. the `.manifest` fix); Build Examples `52847926021` **success**. Intermediate failures: `4e3bcfe` → Reliability `52844607378` / Build `52844611297` failure; `a2cbd2c` → Reliability `52845243955` failure (Build `52845247246` success).
- **Pending:** visual acceptance on Windows 11 (rounded corners, Mica, dark title/controls) — CI proves build + patch reproduction only. Standing local items unchanged: RTX 3050 Ti CUDA (both variants, fail-closed), Persian GGUF recording, interactive Windows acceptance.

## 2026-12-30 — Transcript editor Toolbox (Patch 162): quick fix, offline glossary, AI polish, find repeats

- **Scope (user-directed):** port the *polish* layer of the merged smart-tools HTML (`WhisperDesktop-merged.html`, a minified two-version merge with no source) into the native editor; drop import, Create-timing-from-media and Smart sync (Whisper's timings stand). Auto-split is kept: one long badly-written cue becomes two cues sharing the original time span — coverage unchanged, readability fixed.
- **Editor (`TranscriptEditor.html`):** the tools panel is now **Toolbox**: Find & replace (existing); **Find repeats** beside it (word runs ≥3, letter runs ≥3, identical neighbouring cues; click jumps to the cue; Clean collapses runs to one); **Quick fix** (timing review listing overlaps/too-short cues with per-item Fix and Fix-all, re-analysed after every edit — the merged app's stale-findings lesson); **Auto-split long cues** (>84 chars/line, break at sentence/word boundary, time divided by text length); **Offline polish** (glossary `form | alt = correct` per line with first-meaning-wins conflicts, token-aware apply — `کت = Cat` never touches `کتاب` — tidy/clear, language-neutral punctuation cleanup); **AI polish** (the merged app's presets — fix recognition mistakes, cleanup-only, professional/plain translate, custom prompt — via clipboard prompt with read-only context lines and paste-back count validation; a term-finder prompt whose `form = correct` replies append to the glossary; direct Google Translate for the translate presets with batch→per-line fallback); Display options (existing) plus Undo/Redo. Per-cue selection checkboxes scope every Toolbox operation (selected, else all); per-cue **+ Empty line / Merge ↓ / Split at caret**; a 40-deep snapshot undo stack wraps every mutating op (Ctrl+Z outside text fields). Reset now re-parses the loaded source so structure edits reset too.
- **Persian normalizer (extended, deduplicated):** the merged app's RTL jobs fold into the existing button — Persian suffixes stuck to English words removed (`configش`→`config`, `featureها`→`feature`, `tunnelو`→`tunnel`), half-space fixes (`می روم`→`می‌روم`, stray spaces around ZWNJ, doubled ZWNJ), `ة/ى/ە` conversions, space-before-`؟؛،` removal. **Constraint recorded:** `normalizePersianText` must stay a **single line** — the workflow bidi test regex-extracts `stripMarks…linesOf` and `normalizePersianText(text){[^\n]*}` by name and runs them in a sandbox providing only `RTL` (no page constants; trailing-ZWNJ preservation is pinned by its expectations). The first Toolbox run failed exactly there (`ad5aa8d`, Reliability `52859137673`) while `node --check` passed; fixed in `8dbcd6f`.
- **Host (`TranscriptEditor.cpp`, `TechnicalRefinement.h`):** glossary persistence bridge (`GLOSSARY_SAVE`/`GLOSSARY_REQUEST` → `%LOCALAPPDATA%\WhisperDesktop\TranscriptEditorGlossary.txt`, session-only fallback); new `SAVE_STRUCTURE` path for deliberate structure operations validated by `validRegeneratedTiming` (≥1 cue, parseable timings with end>begin, non-decreasing begins, sequential SRT numbers), while ordinary saves keep the strict `sameSubtitleTiming` equality.
- **Patch system:** manifest Patch 162 (`patches/162-transcript-editor-toolbox.patch`: TechnicalRefinement.h, TranscriptEditor.cpp/.html) + replay block after 161; `expected-files.txt` 237→238; `.html` added to the verify step's source extensions with the repo-root `WhisperDesktop-fixer.html` explicitly excluded (reference page, not a build input).
- **Evidence:** local `node --check`; both workflow bidi tests extracted verbatim and run locally; a 67-case Node harness (DOM-stubbed) covering parse, normalizer, glossary token safety, repeats, timing analysis/fixes, auto-split timing math, both serialize modes, and the AI prompt round-trip. Exact-SHA CI on `8dbcd6f`: Reliability `52860899845` **success** (Patch 162 replay, exact-reproduction step, JS syntax + bidi behavior tests); Build Examples `52860903573` **success**.
- **Pending:** workstation visual acceptance of the Toolbox in WebView2 (clipboard-permission fallback, Google Translate reachability/CORS from the embedded page, `confirm()` support for Clear glossary); Yandex direct API (key + folder ID) deliberately not ported. Standing local items unchanged: RTX 3050 Ti CUDA, Persian GGUF recording, Win11 visual check.

## 2026-12-30 — Editor preview safety, terminology in Toolbox, silence-aware auto-split, explicit saves, transcription→post-edit flow (Patch 163)

- **Scope (user-directed):** the approved UX batch after the Toolbox critique — silence-aware auto-split wired natively from the transcription media (not `decodeAudioData` in the page); cue-card timing label dropped (timings stay in previews) with RTL bidi marks kept; Transcribe flows back-to-back into post-edit; every edit section previews with per-segment exclusion checkboxes; terminology review merged into the Toolbox; editor follows system light/dark; hover/focus-only cue mini-buttons; explicit Save semantics; font sweep. Naming unification explicitly deferred.
- **Preview system (`TranscriptEditor.html`):** one shared preview panel (`#preview`) under the Toolbox. Bulk ops build change closures `{index, label, apply}` — text ops capture the computed new text, auto-split plans on per-cue clones (descending-index splice, first piece keeps the cue id), timing fixes reuse `applyTimingFindings` per finding — then `showPreview` renders checkbox rows (all ticked by default) with timing+text diffs (click jumps to the cue); Apply runs the ticked subset under one undo snapshot. Google Translate now fetches everything first, then previews (partial results kept when stopped). Per-cue +Empty/Merge/Split-at-caret remain direct (single explicit click). `render()` clears any open preview because indexes may have shifted.
- **Terminology:** host sends TSV rows (`current\treplacement\toccurrences\tmatchType\taudioStatus`, fields sanitized) as `TERMINOLOGY`; the Toolbox section lists them ticked by default; "Review affected segments" builds the standard preview via token-aware replacement (`replaceTokenWise`). The `RefinementReviewDlg` class, its rc template and Resource.h ids are deleted.
- **Silence-aware split:** `computeSilenceCutPoints` (TranscribeDlg.cpp) runs `AudioVerify::analyseEnergy` over the mono PCM already decoded for verification (≤90 min cap unchanged), requires `reliable` (percentile range ≥15 dB), takes runs ≥150 ms below floor+0.18·range at their minimum-db frame, ≥300 ms apart, and sends comma-ms (`SILENCE_POINTS`). Page-side `chooseSilentBreak` (pure, harness-tested) picks the quiet point nearest the char-proportional mid within `[t0+1000, t1-1000]`, re-breaks the text at the word nearest that fraction when it stays within 15–85% of the line, else keeps the proportional break with the silent mid-time; no points/no window → previous behaviour. When verification did not load audio, the after-transcription flow decodes the hint media on a best-effort basis just for the cut points.
- **Saves:** page sends `SAVE`/`SAVE_STRUCTURE` + mode line (`copy`/`replace`); `TranscriptEditorDlg::HandleSave` validates (strict equality vs regenerated, unchanged), then writes atomically from the host — copy mode never overwrites (requested name, then `withNumberedSuffix` variants, audit sidecar slot respected, mirroring the deleted caller-side `writeAtomicRefinedCopy`), replace mode overwrites via temp sibling + `MoveFileEx(REPLACE_EXISTING)`. Success replies `STATUS\nSaved …: <path>`; the dialog stays open (Cancel → Close). `FLAGS` disables buttons without destinations. "Replace original" confirms in-page first.
- **Back-to-back flow:** `onRefineOutput` splits into picker + `openPostEditor(path, audioHintPath)`; manual flow keeps the audio-check prompt/picker and hard-errors, hint flow (non-empty media path from the Transcribe dialog) runs prompt-free and degrades audio failures to "Not checked". `onCallbackStatus` captures `wasFromQueue` before the queue reset and, for direct jobs with published output and the new checkbox ticked (persisted `autoOpenEditor`, default on), calls `openPostEditor(pathOutput, mediaPath)`; `closeWhenDone` suppresses it.
- **Theme/declutter/fonts:** `color-scheme: light dark` + a `prefers-color-scheme: light` override block; cue cards show `Cue NNN` only (label span keeps its class); mini-buttons `opacity:0` until `.cue:hover`/`:focus-within`/`:focus-visible`; Calibri 11px in Capture/Advanced-GPU templates → Segoe UI Variable Text 9 (the RefineReview Calibri went away with its template).
- **Patch system:** manifest Patch 163 (`patches/163-editor-preview-flow.patch`: Resource.h, TranscribeDlg.cpp/.h, TranscriptEditor.cpp/.h/.html, WhisperDesktop.rc) + replay block after 162; `expected-files.txt` stays **238** (all seven paths already listed). Editor host API changed to `TranscriptEditorRequest`/`TranscriptEditorResult` — the only caller is TranscribeDlg; no test suite includes the header.
- **Evidence:** local Patch 163 replay simulation (HEAD tree as post-162 base → generator → apply → SHA-256, 7/7 match); `node --check`; both workflow bidi tests verbatim; 77-case Node harness (10 new silence cases). Exact-SHA CI on `a9ae762`: Reliability `52870490567` **success**; Build Examples `52870493919` **success**. Intermediate failure: `3bccb04` → Reliability `52869817252` / Build `52869820188` failure at MSVC compile (`CStringA` from `CW2A`); fixed in `a9ae762` (explicit conversion helpers, no ATL conversion classes).
- **Pending:** workstation visual acceptance of Patch 163 (preview panel behaviour, light theme, terminology section, both save paths incl. never-overwrite numbering, auto-open after a real transcription, silence-aware split positions), Win11 eyeball, RTX 3050 Ti CUDA, Persian GGUF recording.

## 2026-12-31 — Audit fixes (Patch 164)

- **Validated:** the 31-finding audit was checked item by item (Node reproductions + code reads). Confirmed and fixed: F01–F07, F09, F11–F17 (F12/F13 partial — see below), F21 (tooltip compromise), F24–F31. Refuted: F20 (timing validation already enforces end>begin + monotonic starts), F22 (1 MiB/4 MiB host caps exist), F23 (split ids are fresh).
- **Patch 164 (`7bebdf7`):** editor find/replace escaping, repeat/decimal/glossary matching, split partition, one-digit hours, blank-line cue text, VTT+TXT structural fidelity, preview detail text, debounced match count, Persian normalizer boundary/clitic handling; queued failures no longer modal-block the queue; per-job engine settings saved/restored around the queue; capture file created after context; vocabulary/MEL header caps; System32 DLL loading; editor min window size; upstream Silero download in both workflows; least-privilege workflow permissions; committed editor harness (93 checks) in CI.
- **Open:** F08/F10 need the original wording re-sent; F13 modeless-editor refactor and full resize-input audit need a Windows session; F12 page-side inputs do not exist in the native page (host clamp landed instead).
- **Evidence:** replay simulation 8/8; harness 93/93; bidi tests verbatim; CI on `7bebdf7` — Reliability `52878688319` success, Build `52878691258` success. User no-merge hold extended to Patch 164 pending personal testing.

## 2026-12-31 — Audit round 2 (F08/F09/F10/F18-F23/F25/F26/F31)

- **Re-validation:** with the full audit text re-sent, Patch 164's mapping errors were corrected — F08 (silent discard), F09 (Reset wipes history), F10 (AI paste shifts cues) were unaddressed; F18–F23/F31 are undo behaviour, pre-existing bad cues blocking saves, light-title CSS, Google Translate consent/line merging, and glossary flush/atomicity (not the issues assumed earlier).
- **Landed (`c45824f` + `bb0f6c1` + `40a89ee`):** dirty-flag close guard with host QUERY_CLOSE pump; confirming undoable Reset; cue-ID AI paste validation; Ctrl+Z in cues + header Undo/Redo + focus-preserving restore; typing snapshots + stale-preview skip; violation-count timing validation naming the cue; light-mode text colour; Translate-once-consent + per-line; capture Replace/Numbered/Cancel; Stop file-vs-queue; glossary flush + atomic write; editor work-area clamp; Readme wording. Replay: folded into Patch 164's manifest (cumulative generator first-touch rule — a standalone 165 generation is empty by construction).
- **Evidence:** harness 109/109; bidi verbatim; CI on `40a89ee` — Reliability `52942999080` success, Build `52943002325` success. Intermediate failures recorded in PROJECT-HANDOFF (compile member-hiding, then step-9 empty generation).
- **Open:** F13 modeless/worker prep and F12 main-dialog resize need a Windows session. No-merge hold extended to round 2.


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
