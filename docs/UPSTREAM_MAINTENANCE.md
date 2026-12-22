# Upstream maintenance map

This project has several separate ASR paths. They must be watched and updated
independently; they are not one interchangeable "Whisper version".

## 1. What comes from where

| Component | What this project uses | Update approach |
|---|---|---|
| Built-in Whisper engine | Native C++/GPU code in Whisper/, derived from Const-me/Whisper through sffxzzp/WhisperDesktop | Review and port selected engine changes. Never overwrite the local engine wholesale. |
| Clean-source base | The local master commit used to start the build before the numbered custom patches are applied | Track its exact SHA; changes may require patch-stack regeneration. Never advance it automatically. |
| whisper.cpp | Optional whisper-cli.exe built with Vulkan | Move to a tested stable tag and exact commit. |
| ggml | Tensor/backend core bundled inside whisper.cpp | Track separately for visibility, but update through a compatible whisper.cpp release. |
| transcribe.cpp | Optional GGUF Vulkan CLI | Pin and build an exact upstream commit. |
| Silero VAD | ONNX model used by our VAD integration | Update model tag and SHA-256 together; run VAD regression tests. |
| ONNX Runtime | Windows x64 CPU SDK used by the VAD path | Update SDK version, archive size, and SHA-256 together. |
| CrispASR | Separate optional ASR engine | Uses its own lock file and updater. |
| OpenAI Whisper | Model/tokenizer behavior reference | Watch for relevant changes; not compiled into this app. |

The exact build-time pins live in .github/upstream-sources.json. This includes the
local master commit used as the clean-source starting point before custom patches
are applied. CrispASR's separate pin lives in .github/crispasr.lock.json. The build
workflow reads these files rather than keeping version numbers scattered through
PowerShell steps.

## 2. Current upstream findings (20 December 2026)

- **Built-in engine source:** the original Const-me repository has a few later
  README/resource/package metadata commits, but the latest upstream code change in
  the engine source lineage is from July 2023. The current comparison is filtered to
  the actual engine directories, so documentation-only changes do not look like
  engine fixes.
- **Intermediate fork:** the sffxzzp parent fork currently has no commits beyond the
  baseline recorded in the source registry.
- **whisper.cpp:** the pinned stable release is v1.9.6. Its development branch has
  moved ahead substantially, but those unreleased commits are tracked separately and
  are not built automatically.
- **ggml:** the current ggml release is newer than the ggml version bundled with the
  pinned whisper.cpp. It must not be dropped into whisper.cpp by itself; use the
  version selected by a tested whisper.cpp release.
- **transcribe.cpp:** the pinned commit is currently the head of its main branch.
- **Silero VAD:** v6.3 is available while this project remains pinned to v6.2.1.
  The v6.3 release notes describe the model as a drop-in replacement, but it should
  still be tested against our long-audio, pause, music/no-speech, stop/cancel, and
  segmentation cases before adoption.
- **ONNX Runtime:** the pinned v1.32.0 release is also the latest stable release
  observed by the watcher.
- **OpenAI Whisper:** the reference branch has not moved beyond the recorded SHA.
- **CrispASR:** remains independently pinned and checked by the CrispASR update path.

These are observations, not automatic upgrade instructions. The watcher refreshes
them on each run.

## 3. Check for new updates

Run from the repository root using PowerShell 7:

~~~powershell
pwsh -NoProfile -File .\tools\check-upstreams.ps1
~~~

It creates upstream-report.md and upstream-report.json.

The Upstream update watch GitHub Actions workflow runs the same check manually
and is configured for a weekly check. GitHub only starts scheduled workflows from
the repository's default branch. While this work remains on
test/reliability-patches, use the workflow's Run workflow button on that branch;
the weekly schedule becomes active after this workflow is intentionally merged into
the default branch.

When actionable source or release changes are found, the workflow opens or refreshes
one upstream review handoff in this repository. This repository has Issues disabled, so the watcher now leaves its job summary/artifact as the report and the maintainer records follow-up findings in this document and `PROJECT-HANDOFF.md`. It never merges code or changes pins by itself.

## 4. Updating a build-time component

Use one command per component:

~~~powershell
pwsh -NoProfile -File .\tools\update-engine-pins.ps1 -Source whisper.cpp
pwsh -NoProfile -File .\tools\update-engine-pins.ps1 -Source transcribe.cpp
pwsh -NoProfile -File .\tools\update-engine-pins.ps1 -Source silero-vad
pwsh -NoProfile -File .\tools\update-engine-pins.ps1 -Source onnxruntime
~~~

Each command updates only the relevant pin in .github/upstream-sources.json.
It does not merge upstream source code, add model weights to the application, or
make a release. Review the changed JSON, commit it on the test branch, and let the
reliability workflow rebuild the exact pinned revision.

For CrispASR, use the separate tools/update-crispasr.ps1 helper. Its package size
and SHA-256 are recorded in .github/crispasr.lock.json.

## 5. Updating the built-in Whisper engine safely

The built-in native engine is the part that needs the most care. It is not a
submodule that can be pulled forward with one version bump. Our branch contains
many local reliability, DTW, VAD, timing, Vulkan, GGUF, and UI changes.

The clean-source build starts from the exact local base SHA in
.github/upstream-sources.json and applies the numbered patches in order. The watcher
also compares this base with the current master branch. A change to this base is a
local patch-stack maintenance event, not an upstream release update. Preserve this
separation:

1. Fetch and review the exact upstream compare link reported for Const-me/Whisper.
2. Select only relevant source-code commits. Do not copy README, branding, or unrelated
   UI changes just because they are in the same upstream history.
3. Port the selected change as a new numbered patch after the existing patch stack,
   or deliberately revise an existing patch if the code change belongs there.
4. Add the patch to the clean-source workflow and update the patch/source manifest.
5. Run the full reliability workflow and compare real audio results before adopting it.

For changes from whisper.cpp, the process is a port, not a merge: the built-in
engine and the optional whisper.cpp CLI are distinct implementations with different
GPU/runtime code. A fix in whisper.cpp may be useful, but it must be translated into
our native engine and tested rather than pasted blindly.

Do not upgrade ggml independently of whisper.cpp. Do not update Silero or ONNX
Runtime without their matching hashes. Do not replace the Vulkan build with CUDA as
a routine update.

## 6. What the checks protect

- Every compiled external tool stays pinned to an exact tag or commit.
- Model/runtime downloads are checked against SHA-256 before compilation or packaging.
- The watcher shows new stable releases and relevant unreleased source commits.
- Local changes remain in the patch stack and are verified by the clean-source build.
- The app's Whisper engine, standalone whisper.cpp, GGUF CLI, VAD runtime, and CrispASR
  remain separate so one upstream update cannot silently change another engine.


## 7. Latest watcher snapshot — December 22, 2026

- [Upstream update watch run #59](https://github.com/soul7hu/WhisperDesktop/actions/runs/51027739968) completed successfully with **zero failed checks**. Report artifact ID `17532139958`, SHA-256 `126376326a3e47ffa659763021ac6d84667f7fe7d21427d561a66907ae3b0014`, expiration January 21, 2027.
- **whisper.cpp development branch:** baseline `96ec4d9823e9d0211944172da35f9f29134af990` to `c331e9ca30b539cb5104150cabd654b6d6cd011c`; 305 commits and 296 relevant code-path changes are marked for review. The optional CLI remains pinned to stable v1.9.6 at the original SHA. Review CLI protocol, Vulkan backend/device selection, GGUF/ggml compatibility and upstream fixes before a deliberate adoption; do not track development head automatically.
- **Silero VAD:** upstream v6.3 is available; local model/API remains pinned to v6.2.1. Test long audio, long pauses, songs/music/no-speech, Stop/cancel and segmentation/timestamp parity before updating the model tag and SHA-256 together.
- **Other sources:** transcribe.cpp, ONNX Runtime and CrispASR pins were current. The original Const-me engine lineage had only documentation/resource/package metadata changes, no relevant engine-code changes. ggml v1.3.0 is a parent-only release and must move only through a compatible tested whisper.cpp parent.
- **No adoption occurred:** `.github/upstream-sources.json`, bundled models, engines and runtime pins were not changed by this report.
- **Tracking limitation:** repository Issues are disabled (the GitHub create-issue API returned HTTP 410). No issue was created. This document and `PROJECT-HANDOFF.md` hold the review trail until a separate tracking mechanism is available.


## 8. Latest watcher run #60 — December 22, 2026

- [Run #60](https://github.com/soul7hu/WhisperDesktop/actions/runs/51032496572) completed successfully at 2026-12-22 10:20:16 UTC: **2 actionable items, 0 failed checks**.
- Report artifact [17535597067](https://github.com/soul7hu/WhisperDesktop/actions/runs/51032496572/artifacts/17535597067), 2,798 bytes, SHA-256 `e2fb9181fc3c7ed20f82e06e9abe631581f0903d678b6748da4321845965f413`.
- It confirms the same two review candidates from run #59: whisper.cpp development branch (305 commits / 296 code-path changes) while stable v1.9.6 remains current; Silero VAD v6.3 while the project remains pinned to v6.2.1. No upgrade is authorized by the watcher result.
- Const-me/Whisper has 5 changed metadata/documentation/resource files and zero relevant engine-code changes. The intermediate fork, transcribe.cpp, ONNX Runtime, OpenAI Whisper reference and CrispASR remain at their latest checked pins; ggml v1.3.0 is a parent-only update.
- No source, model, runtime or engine pins were modified. Keep the two items in manual review until their own compatibility and audio regression matrices pass.


## 9. Latest watcher run #61 — December 22, 2026

- [Run #61](https://github.com/soul7hu/WhisperDesktop/actions/runs/51075477786) completed successfully with **2 actionable review items and 0 failed checks**.
- Report artifact [17554036451](https://github.com/soul7hu/WhisperDesktop/actions/runs/51075477786/artifacts/17554036451), 2,799 bytes, SHA-256 `e714e7f7c971b88d579b73bf61c8ef19c2ba3bc44da5f782939c48dc820c4fa4`.
- Findings are unchanged: review the 305-commit / 296-code-path whisper.cpp development-branch delta without changing stable v1.9.6; review Silero VAD v6.3 without changing the v6.2.1 pin until long audio/long pauses/music/no-speech/Stop/segmentation regressions pass.
- The Const-me engine lineage has only documentation/resource/metadata edits and zero relevant engine-code changes. The intermediate fork, transcribe.cpp, ONNX Runtime and CrispASR pins are current. No engine, source, model or runtime pins were changed.
- This remains a review-only report; the repository Issues feature is disabled. The report and follow-up remain in this document and `PROJECT-HANDOFF.md`.


## 10. Latest watcher run #62 — December 22, 2026

- [Run #62](https://github.com/soul7hu/WhisperDesktop/actions/runs/51080895054) completed successfully with **2 actionable review items and 0 failed checks**.
- Report artifact [17555288323](https://github.com/soul7hu/WhisperDesktop/actions/runs/51080895054/artifacts/17555288323), 2,798 bytes, SHA-256 `64764a380fa238d968380e25bee40e0904e07cc5badf215a321f2fe782c9c49e`.
- Findings remain unchanged: 305 commits / 296 code-path changes on the whisper.cpp development branch for manual review; stable v1.9.6 remains pinned. Silero VAD v6.3 remains a manual review item while the project stays pinned to v6.2.1. Const-me contains zero relevant engine-code changes; intermediate fork, transcribe.cpp, ONNX Runtime and CrispASR are current.
- No pins, engines, models or runtime dependencies were changed by the watcher.


## 10. Watcher run #62 — December 22, 2026

- [Run #62](https://github.com/soul7hu/WhisperDesktop/actions/runs/51080895054) completed successfully with **2 actionable items and 0 failed checks**.
- Report artifact [17555288323](https://github.com/soul7hu/WhisperDesktop/actions/runs/51080895054/artifacts/17555288323), 2,798 bytes, SHA-256 `64764a380fa238d968380e25bee40e0904e07cc5badf215a321f2fe782c9c49e`.
- The two manual-review items remain the 305-commit / 296-code-path whisper.cpp development delta (stable v1.9.6 remains pinned) and Silero VAD v6.3 (project pin remains v6.2.1). No engine, source, model, runtime or dependency pins changed.


## 11. Latest watcher run #65 — December 22, 2026

- [Run #65](https://github.com/soul7hu/WhisperDesktop/actions/runs/51098455368) completed successfully with the same **2 actionable review items and 0 failed checks**.
- Report artifact [17563833140](https://github.com/soul7hu/WhisperDesktop/actions/runs/51098455368/artifacts/17563833140), 2,798 bytes, SHA-256 `e9bdd78378fae69c5835df3abd0ee44a9c3cabef2a5a3b2eb7382b03f47731cf`.
- Findings remain the whisper.cpp development-branch delta (305 commits / 296 code-path changes; stable v1.9.6 unchanged) and Silero VAD v6.3 (local pin v6.2.1 unchanged). Const-me still has zero relevant engine-code changes; the other checked pins remain current.
- No source, model, engine or runtime pins were changed.


## 12. Watcher run #66 — December 22, 2026

- [Run #66](https://github.com/soul7hu/WhisperDesktop/actions/runs/51105471221) completed successfully with the latest upstream pin comparison.
- Report artifact [17567730188](https://github.com/soul7hu/WhisperDesktop/actions/runs/51105471221/artifacts/17567730188), 2,798 bytes, SHA-256 `46058af02898c711e950baa40391e7a9d6c07955b3fc20c3090f564a00047e3a`.
- The watcher reported zero failed checks. Keep upstream findings review-only; do not infer an upgrade is required from the presence of a new development commit.
- No model, source, engine or runtime pins were changed by this watcher run.


## 13. Patch 64 reliability checkpoint — December 22, 2026

Patch 64 was validated in [reliability run #368](https://github.com/soul7hu/WhisperDesktop/actions/runs/51105471575) with Windows x64 and Linux ASan/UBSan success. This is not an upstream dependency update; no engine/model/runtime pins were changed by Patch 64. The run also verified the source archive packaging fix that includes all seven project handoffs in the nested source ZIP.
