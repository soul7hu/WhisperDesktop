# WhisperDesktop — reliability review

Local candidate, not a published Windows release. Target: soul7hu/WhisperDesktop, test/reliability-patches.

## Baseline

- e73e8aa1d1a01376b34ae36e6ccbf386fda3d783. master and v1.0.0 both resolved to 080e7e1037a3e5d322adf462a57e1cfe57c4da1f. Neither was changed.
- [Build 126](https://github.com/soul7hu/WhisperDesktop/actions/runs/50335254558) succeeded at that baseline. GitHub reported WhisperDesktop-test-x64 (23,607,138 bytes) and WhisperDesktop-test-source (12,591,922 bytes). These do **not** contain the candidate.
- Preserved 01–10. Use the pinned clean source, the three EOF adjustments in reliability-test.yml and patches 01–12 (00 is historical, not additive). For the next patch freeze the HEAD endpoint of 12 and add a new boundary in scripts/regenerate_patches.py. Regenerate after committing source, not from an uncommitted tree. Keep full history.

## Failure hypothesis and patch 11

ContextImpl saved a best-scoring result even when the probability/entropy gate rejected it. After all six failures it could emit that result. Attempts reused the same contextual prompt. Low-temperature results could seed later windows. Timestamp tokens could raise measured entropy, and a repeating phrase with 16 equally frequent tokens has entropy ln(16) > 2.4. These are source findings, not a diagnosis of the absent recordings.

Score only text. Reject periodic tails (four cycles, at least 20 tokens, periods up to 48) and third near-identical text windows (equal lengths of at least 12 tokens; at most 10% substitutions). Allow a second refrain but clear context. Retry using only the initial language/task prompt. No rejected candidate wins. After the six-temperature schedule is exhausted, clear context and log the skipped second in centiseconds on the input timeline. No redesign of the 30-second window. VAD logs use packed time, not the original media timeline. Repeated genuine speech may still be suppressed and high-entropy loops with changing boundaries can escape. Low confidence across a long interval can cause many expensive retries.

Both MEL implementations consume PcmReader. A refill before EOF can compact buffered samples, invalidating the old offset for the last partial chunk. Recompute it, detect stalled reads, check frame size and handle Media Foundation errors. VAD and word modes still load full audio. 33 minutes at 16 kHz mono float32 is ~121 MiB before VAD packing, alignment buffers or GPU allocations. Incremental VAD needs recurrent state and boundary overlap; word alignment needs stable rolling sample offsets. Neither memory optimization is claimed here.

## Vulkan and patch 12

- Magic-based routing after built-in loading. Existing duration policy (at least five minutes), WAV preparation, VAD remapping and output writer retained. Word alignment uses the built-in path. Suspicious consecutive or periodic Vulkan cues trigger whole-file fallback before writing; the CLI doesn't expose reliable per-window retry state.
- Optional pinned handy-computer/transcribe.cpp fcdf11ce393741db1bf7a84c9d3b6d74c6684866 in gguf-vulkan. Vulkan backend, default device, one relative WAV per batch, language hint including fa, segment milliseconds to 100 ns ticks. Never use joined text. Error, empty, truncated or duplicate rows cause fallback. 32 MiB maximum pending line. GGUF progress is stage-based. Windows narrow paths use a short name or temporary same-volume hard link, otherwise built-in. External process termination and model restoration reuse the existing job-object path.
- The optional build is isolated but relies on the Vulkan SDK installation earlier in CI. Check its step outcome and actual package contents even on a green primary run. JSON library MIT notice in THIRD_PARTY_NOTICES.md.

## Evidence and remaining gates

Portable C++17 tests passed on baseline and reconstructed candidate. Normalized source comparison: 78 manifest files. Synthetic tests cover periodic and near-repeat text, a genuine double, context break, GGUF routes, escaped Persian, timestamps, duplicate/error/malformed batches, Vulkan repeats, VAD and existing tests. Not proof of real audio quality.

Run `python scripts/analyze_srt.py first.srt second.srt` locally. Compare candidate onset, previous cue, count and phrase to audio and decoder seek logs. Fixed 30-second clock boundaries cannot establish actual sliding windows. No source SRT, recording or Q8_0 model was supplied. No evidence here attributes repetition specifically to Persian.

Before merging: run Actions on Windows x64 and verify both artifacts and optional CLIs. Exercise Persian Q8_0 and a second supported model, Unicode and spaced paths, device selection, repeated GPU switches, cancellation at each stage, restoration, silence, genuine refrains and 33-minute audio. Compare all engines above/below five minutes with and without VAD, segment and word output, single/multi-thread MEL, collision handling and skipped intervals. Record elapsed time, peak RSS/VRAM, matched reference error and subtitle timing drift. No Windows, hardware or quality results are claimed.


## Patch 65 — benchmark scope and interpretation

The benchmark is an opt-in developer tool, not an application feature. It recreates the pre-Patch64 segment formatting path from the exact historical serializer header and compares it with the current production header, requiring byte-for-byte and non-allocating digest parity before timing. Allocation counts are measured outside the timed interval. Treat timings as machine/build-specific: the local samples had nontrivial spread, and no CI timing threshold or cross-device speed claim is warranted. The allocation counter intercepts ordinary global C++ new/new[]; aligned allocation forms and direct C allocator calls are outside its scope. The reliability workflow adds Windows MinGW and Linux sanitizer smoke runs; MSVC and user-hardware validation are outstanding.


### Patch 65 manifest scope

The expected-files manifest is source-only. It includes `Tools/SerializerBenchmark/main.cpp`; `Tools/SerializerBenchmark/README.md` is still applied by Patch 65 but is not a compiled-source manifest entry. This avoids treating documentation as a C/C++ source edit in the reliability workflow's source-extension parity check.


### CI run #369 — Patch 65 first attempt

Patch replay completed through Patch 65. Windows clean-source verification failed because README.md was incorrectly listed in the source-only manifest; this was a manifest authoring mistake, not a C++ build or replay failure. Linux ASan/UBSan and the benchmark parity smoke passed. Corrected the manifest in `3026e165c47069f9d76b15dea4774ad9d64c9572`; the follow-up run must verify the corrected source list on the Windows path.

## Patch 65 final validation — December 22, 2026

Reliability workflow run #370 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51121714711) completed successfully for `8b7a52475f97b2c31783d9ba818a720f287ff198`. Both Windows x64 and Linux ASan/UBSan jobs passed. The Windows path replayed the complete patch chain through Patch 65, verified the source-only manifest, ran the MinGW benchmark parity smoke, and completed its remaining build/package checks. The Linux job passed the sanitizer benchmark parity smoke and portable reliability suites.

The source manifest intentionally includes `Tools/SerializerBenchmark/main.cpp` but excludes `README.md`; both files are replayed by Patch 65. Run #369 is superseded and must not be treated as the final result.

The benchmark is opt-in and does not change production transcription. Timing is informational; allocation metrics cover ordinary global C++ `new`/`new[]` only. User-machine MSVC/GPU/audio playback validation remains outstanding.

## Patch 66 — engine selection invariants

- Legacy `transcribeEngine` and `vulkanEngineEnabled` remain in place; `transcriptionEngineChoice` is persisted separately and seeded from those values when absent.
- Automatic Vulkan keeps the established minimum duration and built-in fallback policy.
- Explicit Vulkan requires its matching model format and a transcript output path, and cannot use built-in-only word-level SRT. Explicit selections may run shorter recordings, but must fail visibly rather than switch engines.
- CrispASR remains independent of Whisper model loading and retains its saved backend/runtime options.
- Patch 65 / run #370 remains the validated checkpoint until Patch 66's workflow completes.

## Patch 67 — preserve per-engine preferences

CrispASR has its own engine/model profile. Selecting or running it must not clear the user's saved Whisper/Vulkan preference. The app now stores `lastWhisperEngineChoice`, leaves `vulkanEngineEnabled` unchanged while CrispASR is active, and restores the previous Whisper choice when switching back.

## Patch 68 — keep ATL string conversions MSVC-compatible

Avoid copy-initializing `CString` from `CA2W`. Append the converted value into an existing `CString` using the established ATL conversion pattern. This is a compile-compatibility correction only.


## December 22, 2026 — Patch 68 final validation

Reliability workflow #373 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51146344607) completed successfully for `39d193d7fdda87138664439014b5f9d7320b20b0`. Both Windows x64 and Linux ASan/UBSan jobs passed. Windows verified ordered clean replay through Patch 68, source parity, application/interop builds, both optional Vulkan CLI builds, and both artifacts. All Linux sanitizer suites passed. No physical GPU or real-audio accuracy claim is made.

## Patch 69 — classic whisper.cpp Vulkan option invariants (candidate)

- `whisperCppVulkanThreads`: 0 means the CLI default; the dialog accepts 0–256. Invalid stored values resolve to 0.
- `whisperCppVulkanDevice`: `0xFFFFFFFF` is the persisted sentinel for automatic selection (-1); explicit device indexes are 0–127. Invalid stored values resolve to automatic.
- The settings are applied only to the classic-GGML whisper.cpp path. The current GGUF batch command receives no speculative device/thread flags.
- With automatic device selection, the existing process-output parser can retry on a discrete GPU. A configured device index suppresses that automatic override and is used in each chunk.
- Long-recording resume identity includes the selected device and thread count so work is not silently resumed under a different device profile.
- Portable regression coverage asserts `-t` and `-dev` command arguments, a selected device list, and a single process invocation for a manually selected device. The existing automatic-device regression still verifies discrete-GPU retry.
- CI pending. Patch 68/run #373 remains the last fully validated checkpoint; no physical GPU or real-audio behavior is claimed.


### Patch 69 validation attempt #374 — test-fixture correction

Reliability run #374 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51153068938) reached the portable management-layer tests on both Windows and Linux. The only reported test failure was the new manual-device case: the fixture contained double-escaped newline sequences, so its synthetic SRT output contained literal backslash characters and was rejected by the existing SRT validator. The command assertions for `-t 6` and `-dev 1`, the device-list callback, and the one-process manual-device path completed without separate failures. Corrected the synthetic SRT fixture to use real C++ newline escapes in both the working test source and Patch 69 replay file. No production engine code changed in this correction. A fresh workflow run is required before Patch 69 can be marked green.


## Patch 69 final validation — workflow #375

- Reliability run: https://github.com/soul7hu/WhisperDesktop/actions/runs/51153679583
- Commit: `300f9c31145d6435d242b7ce6e50ee7689b6a464`
- Windows x64 and Linux ASan/UBSan jobs both succeeded. Main application, managed interop, both optional Vulkan CLIs, package steps, and both artifact uploads succeeded.
- Source artifact ID `17589515441`, SHA-256 `7c74968ea41296a838100ac4bda50ca5769a496ad3c2b264c0735e2dd369df3b`; x64 artifact ID `17589310717`, SHA-256 `5961e01c99d1daffa846c98e108951407caefae65d44e7eeb97170040b4ac751`.
- Hosted tests do not establish local GPU enumeration, real-audio accuracy or runtime behavior.

## Patch 70 — GGUF profile invariants (candidate)

- `transcribeCppVulkanThreads`: 0 = use the CLI default (all cores); accepted UI range 0–256. The CLI normalizes an explicit `--threads 0` to 1, so the builder must omit the argument when the stored value is zero.
- `transcribeCppVulkanDevice`: `0xFFFFFFFF` = automatic selection (-1); explicit indexes are 0–127. The builder emits `--device N` only for a nonnegative index.
- GGUF settings are independent of `whisperCppVulkanThreads` and `whisperCppVulkanDevice`. Switching engines must not overwrite the other profile.
- The batch command retains `--backend vulkan`, segment timestamps and JSONL result validation. Patch 70 adds only supported optional overrides.
- The chunk runner's existing resume profile includes both thread count and device index; those values are now taken from the GGUF-specific registry keys when that engine is selected.
- Portable tests cover default-flag omission and explicit CLI arguments at command-builder and adapter levels. Patch 70 CI pending.


## Patch 70 final validation — workflow #376

- Reliability run: https://github.com/soul7hu/WhisperDesktop/actions/runs/51158691925
- Commit: `4f9151d7552236f9f0586811a86350118ea0b82b`
- Windows x64 and Linux ASan/UBSan jobs both succeeded. Main application, managed interop, both optional Vulkan CLI builds, package collection and both uploads succeeded.
- Source artifact ID `17591065584`, SHA-256 `e98e5c38c824d5e6f9f97e0d15010e408f0228d5e3eda9e2fe49ad99c0c50d88`; x64 artifact ID `17588434394`, SHA-256 `3596d29b2599a7466924b3dcecc73569ba534be81ec218cf9852925432f70704`.
- Hosted tests do not establish local GPU enumeration, real-audio accuracy or runtime behavior.

## Patch 71 — CrispASR options dialog access (candidate)

- One dialog implementation remains in `LoadModelDlg.cpp`; a global opener declared in `CrispAsrOptions.h` reuses it from both screens.
- The transcription-screen button appears only when CrispASR is selected. It shares `IDC_CRISP_OPTIONS` with the existing model-screen control, which is safe because the controls belong to distinct dialog resources.
- The button is part of the pending-state disabled control set. Existing CrispASR registry keys and dialog validation are unchanged.
- Windows compile/replay and full CI pending. Patch 70/#376 remains the last green checkpoint.


### Patch 71 replay repair — workflow #377

Reliability run #377 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51161890805) passed the Linux ASan/UBSan job and Windows portable tests, then stopped at the clean-source replay of `patches/71-crispasr-options-access.patch`. The failing hunk attempted to add `Examples/WhisperDesktop/CrispAsrOptions.h` to `patches/expected-files.txt`. The clean-build workflow copies the candidate branch's `patches/expected-files.txt` into the temporary build tree before replaying the patch stack, so the new entry is already present at that point. The hunk is therefore redundant and fails on duplicate context. Removed only that expected-files diff from Patch 71's replay file; the manifest entry remains in the branch for source parity, and the new header's add-file hunk remains in Patch 71. No production C++/resource code changed in this repair. A fresh workflow run is required.


## Patch 71 final validation — workflow #378

- Reliability run: https://github.com/soul7hu/WhisperDesktop/actions/runs/51163163232
- Commit: `4b301a8f0adc0b9cf80685242a488b6e27c8c479`
- Windows x64 and Linux ASan/UBSan jobs both succeeded. Clean replay/source parity, application/interop builds, both optional Vulkan CLI builds, package collection and both uploads succeeded.
- Source artifact ID `17593547119`, SHA-256 `d38a6519aa700a87d25087f37a5e41b1708dc88b8b89da1bea13e83a5892b2c3`; x64 artifact ID `17593826287`, SHA-256 `d11572f79307c9d8ff594c962b9b4c424f06d04eda322b23beb3f7b790b1ae7c`.
- The Patch 71 replay repair removes an expected-files hunk because the workflow pre-copies the candidate manifest. The real manifest entry and new header remain in source; run #378 verifies exact parity.
- No local GPU or real-audio result is implied.

## Built-in Whisper model-advanced option invariant

`ModelAdvancedDlg` writes `gpuFlags` and `gpu`. These settings are read by `AppState::reloadModel()` only during an actual load; if a model is already active, the method returns `S_OK` without reloading. Keep the dialog on the model-selection screen unless an explicit unload/reload UX is designed. Do not surface these settings as though they take effect on the active model immediately.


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


 
## Patch 73 reliability closeout — workflow #382

- [Reliability workflow #382](https://github.com/soul7hu/WhisperDesktop/actions/runs/51177979407) is green for repaired candidate `f9c86bf4e51d330ce4079e3e10ab4ae8b96b979d`: Windows x64 job `158064769608` and Linux ASan/UBSan job `158064768884` both succeeded.
- Windows completed replay/parity, portable regressions, serializer/DTW/ATL/VAD/shader checks, WebView2/editor validation, app and interop builds, both Vulkan CLI builds, and source/x64 artifact uploads. Linux completed sanitized portable tests, serializer parity, stateful management-layer tests, engine-manifest tests, and Stage 3 tests.
- x64 artifact ID `17599091993`, 39,509,387 bytes, SHA-256 `93a613e1b7fc358d67a67ce6c6568fcd9f786b30c8a4564f6c9f8674363ab263`; source artifact ID `17599846836`, 14,031,584 bytes, SHA-256 `576b31678fca6dbc068b035b32a36f264f8d350d27dcb208b825d7e2d05ba91b`. Both expire January 21, 2027 (22:02 UTC).
- The new Patch 73 sequence passed under Linux sanitizers. It covers Built-in, explicit classic GGML, explicit GGUF, CrispASR handoff/restoration, Auto, and legacy invalid/missing-choice fallback while keeping the simulated per-engine profiles distinct.
- Run #381 was superseded by the replay-order repair and cancelled by concurrency; no failure should be attributed to the final candidate. Patch 73 is now fully hosted-CI validated.
- Hosted CI is not a substitute for testing the interactive Windows registry lifecycle, actual GPUs, or real audio. Preserve the separation between hosted build/test evidence and those manual checks.

 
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

- Reliability assessment: the packaging change is workflow/documentation scope; it does not alter transcription runtime code. Continue to require the existing portable, sanitizer, clean-patch-replay, and Windows build checks before promoting the candidate.

## Final package prerequisites and readme update — December 23, 2026

- Added the optional-engine Microsoft Visual C++ x64 runtime prerequisite to `Examples/WhisperDesktop/Readme.txt` in commit `38fdf074039282724da702c94b1b91ea38572bef`. The note names the Microsoft Visual C++ 2015–2022 Redistributable (x64) and links to Microsoft's official `vc_redist.x64.exe` download. This applies only to optional `whisper-cli.exe` and `transcribe-cli.exe`; the Built-in Whisper DirectCompute path is separate.
- Evidence for the prerequisite came from PE import inspection of the actual packaged binaries: the optional classic and GGUF CLIs import Microsoft C++ runtime DLLs plus `vulkan-1.dll`; the app executable and `Whisper.dll` do not import those optional CLI runtime DLLs.
- The preceding package candidate `e4724d37500a2209f66ea19707b953fd9f7a0ce7` passed both final workflows: Build Examples run #10 at `https://github.com/soul7hu/WhisperDesktop/actions/runs/51224140521` and Reliability test build #388 at `https://github.com/soul7hu/WhisperDesktop/actions/runs/51224140592`. Both workflows completed successfully; Linux ASan/UBSan completed all 14 steps.
- The release artifacts from run #10 were downloaded and inspected. `WhisperDesktop.zip` had the app, `Whisper.dll`, `Readme.txt`, the full MPL-2.0 `LICENSE`, ONNX Runtime DLLs, pinned Silero VAD model, full ONNX Runtime MIT notice, engine manifest, both optional Vulkan CLIs and their license files. `main.zip` included `main.exe`, `Whisper.dll`, `Readme.txt`, and `LICENSE`. Both optional CLI hashes matched `engines.manifest`; both ZIP checksums matched `SHA256SUMS.txt`; the app and engine version metadata remains 1.0.0.0.
- Exact artifact IDs from run #10: release-ready bundle `17617382583`, app files `17617981467`, companion main files `17618270805`. Expiry was 2027-01-22. These artifacts are the `e4724d3` candidate and do not yet include the newer runtime-prerequisite readme line.
- Commit `38fdf074039282724da702c94b1b91ea38572bef` triggers the current readme-updated verification runs: Build Examples run #11 `https://github.com/soul7hu/WhisperDesktop/actions/runs/51227195405`; Reliability test build #390 `https://github.com/soul7hu/WhisperDesktop/actions/runs/51227195422`. At the time this note was written, the release workflow had reached the isolated transcribe.cpp Vulkan build, the reliability Windows job was in the classic whisper.cpp Vulkan build, and the Linux ASan/UBSan job had passed. Await their final conclusions and use only their artifacts for the final downloadable package.
- No public tag or release was created. The existing public `v1.0.0` release and `master` were left untouched; `master` remains `b90dbff945b284460d75eb6087b29cd55e5d868c`.
- Final acceptance still includes: install the exact newest packaged ZIP on Windows, confirm both optional CLI folders are found, and verify any real inference/audio/GPU behavior. Hosted CI validates builds/package integrity; it does not prove real RTX 3050 Ti inference or real audio quality.

- No transcription runtime source changed in the readme prerequisite commit. The PE import check documents a deployment prerequisite for the two external command-line engines only.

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

- The final release bundle's checksum file and engine manifest were independently recomputed against the downloaded ZIP contents. This supplements (does not replace) the hosted build's package-verification step.
