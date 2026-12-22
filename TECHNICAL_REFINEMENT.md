# Refine an existing Persian transcript

Build WhisperCpp.sln in Release x64. In Transcribe Audio File, choose **Refine existing output...** and select a UTF-8 TXT, segment SRT or VTT export (up to 4 MiB). This is separate from transcription and never opens or changes the normal output path. The original transcript is preserved.

The offline engine proposes candidates from two conservative sources:

- A spelled-letter matcher for common acronyms (VPN, DNS, API, AES, GGUF, VAD, ASR, and others).
- A small curated Persian-to-English pronunciation list for terms such as «ریوز» → Reuse and «یوزج» → Usage. These are exact phrase candidates, not unrestricted fuzzy guesses.

Every proposed correction still requires explicit approval. The optional **audio-assisted second pass** asks for the original audio and re-decodes only timestamped candidate cues using a fresh context from the application's already-loaded built-in Whisper model. It does not need another ASR model, model download, VAD model, internet connection or LLM. The second pass is evidence for review, not automatic permission to edit.

Audio-assisted review is limited to timestamped TXT, segment SRT and VTT cues, recordings up to 90 minutes, cues no longer than 23 seconds, and at most 24 re-decodes. Each clip includes up to two seconds of surrounding audio on both sides. A candidate is marked as supported only when the second decode contains the exact dictionary target, at least two unchanged neighboring words, a unique alignment, and a minimum token probability of 0.80. This threshold is a heuristic, not calibrated accuracy; the same recognizer can repeat its mistakes. Candidates without usable timestamps or confirmation remain manually reviewable.

For output originally produced by the external GGUF Vulkan CLI, audio-assisted review still uses the application's built-in Whisper model. It does not load or invoke the external GGUF CLI a second time.

Audio for a 90-minute recording can require roughly 346 MB of mono PCM memory. If the original audio is unavailable, choose transcript-only review. Plain TXT without timestamps also remains transcript-only.

The accepted edits are saved to a separate numbered `.refined` copy. The output is first written to a unique temporary file in the same folder, flushed, then renamed into place without replacing an existing file. Timestamps, cue numbering, line endings and all unaccepted bytes are preserved. No raw second-pass sidecar is written.

Use segment-level SRT, not word-level SRT. The SRT format itself does not identify whether cues came from segment or word output, so the standalone tool cannot reliably infer that distinction. VTT metadata blocks and subtitle lines containing markup are skipped. Arabic yeh/kaf variants, zero-width non-joiners, and common Persian punctuation are normalized only for matching, not in the output.

## Verification

Run the portable tests:

```sh
g++ -std=c++17 -O2 Tools/PortableTests/main.cpp -o portable-tests
./portable-tests
```

On Windows, compare transcript-only review with audio-assisted review using the same recording. Include timestamped TXT, segment SRT and VTT; test a known acronym, a multiword alias, a mismatching second decode, Cancel, repeated saves, filename collisions and a recording above the 90-minute limit. Listen to every accepted correction. The second pass does not replace human review.

## Status reconciliation — December 22, 2026

The current branch already contains the engine adapter/dispatch groundwork, job journal/checkpoint groundwork, and integrated A/B audio-review/uncertain-span reporting. See `ARCHITECTURE-OVERHAUL.md` and the dated project handoff for the concrete source inventory. Earlier lines calling those extractions the next step are historical and must not be used as the current next action without re-checking the source tree.

Patches 66–68 are fully green in reliability run #373 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51146344607), including Windows x64 and Linux ASan/UBSan, both optional Vulkan CLI builds and artifact uploads. The next narrow configuration gap is classic whisper.cpp Vulkan: Patch 69 adds persisted CPU thread and GPU device settings, one-shot/chunk wiring, and resume-profile identity. Manual Windows, real-audio and local GPU validation remain outstanding.

## Patch 66 — engine-choice boundary

Keep user intent distinct from capability resolution. Automatic Vulkan is a policy choice and may fall back to built-in Whisper under the existing rules; an explicit engine choice is a contract and must not silently change engines. The planner therefore returns an `allowBuiltinFallback` policy with the selected adapter. A classic-GGML selection cannot run a GGUF model, a transcribe.cpp GGUF selection cannot run a classic GGML model, both external engines require a transcript output path, and word-level SRT remains on built-in Whisper. Explicit Vulkan is not subject to the automatic five-minute threshold. Portable tests cover these policy distinctions.


## Patch 69 — classic whisper.cpp Vulkan options

The UI exposes CPU threads (0 = CLI default) and GPU device index (-1 = automatic) only for the classic-GGML whisper.cpp route. Automatic selection keeps the existing discrete-GPU preference; explicit selection is not overridden. The device index is included in the long-recording resume profile. The GGUF/transcribe.cpp batch command remains unchanged pending verification against its pinned CLI's supported flags. Patch 69 awaits full CI.


### Patch 69 validation attempt #374 — test-fixture correction

Reliability run #374 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51153068938) reached the portable management-layer tests on both Windows and Linux. The only reported test failure was the new manual-device case: the fixture contained double-escaped newline sequences, so its synthetic SRT output contained literal backslash characters and was rejected by the existing SRT validator. The command assertions for `-t 6` and `-dev 1`, the device-list callback, and the one-process manual-device path completed without separate failures. Corrected the synthetic SRT fixture to use real C++ newline escapes in both the working test source and Patch 69 replay file. No production engine code changed in this correction. A fresh workflow run is required before Patch 69 can be marked green.


## Patch 69 final validation — December 22, 2026

Reliability workflow #375 succeeded: https://github.com/soul7hu/WhisperDesktop/actions/runs/51153679583. Windows x64 and Linux ASan/UBSan passed. The Windows application, managed interop, whisper.cpp Vulkan CLI and transcribe.cpp Vulkan CLI builds passed, and both source/x64 artifacts uploaded. Manual GPU/audio validation remains outstanding.

## Patch 70 — GGUF CLI settings

The pinned transcribe.cpp commit `fcdf11ce393741db1bf7a84c9d3b6d74c6684866` documents and parses `--threads N` and `--device N`. Default `n_threads=0` means all cores; the CLI's explicit `--threads 0` parser value is clamped to 1, so do not pass it. Default `device_index=-1` means automatic selection; a nonnegative value selects an exact device index reported by `--list-devices`. Patch 70 keeps those saved values separate from classic whisper.cpp and emits only explicit overrides. CI pending.


## Patch 70 final validation — December 22, 2026

Reliability workflow #376 passed on Windows x64 and Linux ASan/UBSan: https://github.com/soul7hu/WhisperDesktop/actions/runs/51158691925. The main application, managed interop, both optional Vulkan CLI builds and both artifact uploads succeeded. No local GPU/audio result is implied.

## Patch 71 — reuse the CrispASR options dialog

Keep one implementation of the CrispASR options and one set of registry keys. The existing model screen calls the shared `showCrispAsrOptions(AppState&, HWND)` helper; the transcription screen calls the same helper when CrispASR is the selected engine. The button must be part of the pending control set so it cannot change settings during an active job. Patch 71 awaits CI validation.


### Patch 71 replay repair — workflow #377

Reliability run #377 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51161890805) passed the Linux ASan/UBSan job and Windows portable tests, then stopped at the clean-source replay of `patches/71-crispasr-options-access.patch`. The failing hunk attempted to add `Examples/WhisperDesktop/CrispAsrOptions.h` to `patches/expected-files.txt`. The clean-build workflow copies the candidate branch's `patches/expected-files.txt` into the temporary build tree before replaying the patch stack, so the new entry is already present at that point. The hunk is therefore redundant and fails on duplicate context. Removed only that expected-files diff from Patch 71's replay file; the manifest entry remains in the branch for source parity, and the new header's add-file hunk remains in Patch 71. No production C++/resource code changed in this repair. A fresh workflow run is required.


## Patch 71 final validation — December 22, 2026

Reliability workflow #378 passed: https://github.com/soul7hu/WhisperDesktop/actions/runs/51163163232. Windows x64 and Linux ASan/UBSan both succeeded, including clean patch replay/source parity, main application/interop, both optional Vulkan CLI builds and both artifact uploads.

### Built-in Whisper Advanced GPU settings boundary

The existing `ModelAdvancedDlg` persists `gpuFlags` and the GPU adapter selection. `AppState::reloadModel()` reads those values into `Whisper::sModelSetup` when `model == nullptr`; if the model is already active, it returns immediately. Keep these controls on the model screen unless implementing an explicit unload/reload workflow, so changes are not presented as active when they have not been applied to the loaded model.

Next focus: engine-choice transitions and strict per-engine settings isolation across all five UI choices. Manual GPU/audio checks remain outstanding.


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
