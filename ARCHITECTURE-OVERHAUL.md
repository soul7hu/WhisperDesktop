## 92D GitHub-side closure and patch-replay restoration — 2026-12-30

**Current status (supersedes the 2026-12-29 live-state section below):** on `arena/fd66756b-whisperdesktop`, validated source `2ca24b4`, the Reliability patch-replay/exact-reproduction gate is green again and the 92D integration matrix is closed on hosted CI. Details and run evidence: the top reconciliation in `overhaul.md`, `TESTING-STATUS.md` (2026-12-30 sections), and `AUDIT-FINDINGS.md` §11.

- **Patch replay:** three defects fixed (`7afede4` two-dot tree diff across unrelated roots; `b24c178` line-ending-only manifest entry made informational; `97ea18a` Patch 159 replay block restored after `d1d1164` deleted both copies). Patches `00-*` and `92b2b2a-*` proven redundant by exact-worktree exclusion replay.
- **92D portable matrix:** five-engine lifecycle harness green since `97ea18a`; `4a62323` drives the previously undriven `Unsupported` outcome (explicit choices fail closed; AutoVulkan→Built-in fallback publishes).
- **92D Windows composition:** `testTranscriptionJobHostEngineComposition` (`2ca24b4`) drives `TranscriptionJobHost` + real `OutputTransaction` through production `TranscriptionJobExecutionServices`/`EngineJobExecutionHost`/`EngineJobHost` in the ATL suite. No new composition/host classes were introduced — the existing coordinator/host/runner pipeline remains the single path.
- **Evidence:** Build Examples `52829919586` and Reliability `52829914566` fully green on `2ca24b4` (incl. ASan/UBSan portable tests, ATL smoke test, patch replay + exact reproduction, app and isolated CLI builds).
- **WhisperDesktopNG evaluation — no architecture change (2026-12-30):** the other repo (`LINSUISHENG034/WhisperDesktopNG`) was inventoried at the user's direction. Adopted: CPU dequant known-answer tests (`551b845`, patch 160; see `TESTING-STATUS.md`). Not adopted: its GPU/WARP test harness, standalone dequant shaders (subset of ours), and vendored whisper.cpp ggml (the three-engine-family architecture stands). Engine/shader/host architecture unchanged.
- **Still pending (local only):** RTX 3050 Ti CUDA inference, Persian GGUF real-audio test, interactive Windows acceptance. The Model Manager hosted milestone remains closed (evidence below, source `983532d`); its architecture notes follow unchanged.

---

## Model Manager overhaul architecture — closed hosted milestone

**Status:** the Model Manager lifecycle architecture and integration are complete for GitHub-hosted acceptance on source `983532d9a9038d14375aa85c586f26a91f149e7c`. This does not close interactive Windows acceptance or physical RTX 3050 Ti CUDA inference. Current testing branch: `arena/fd66756b-whisperdesktop`; inherited upstream base: `5e3848383ba8358d6092174b79eea3f025a05b15`.

**First handoff remains a must-follow rule:** preserve the user's architecture constraints, no-download boundary, evidence requirements, branch protection and failure history. The detailed earlier handoff notes below remain reference, while the latest sections supersede stale in-progress wording. Do not restore removed capabilities or redo completed implementation because an old proposal mentions them.

### Architecture and integration map

| Responsibility | Current integration boundary | Evidence |
|---|---|---|
| Catalogue revision naming and compatibility | `ModelCatalogue.h` generates immutable full-SHA revision names; compatible legacy 12-character names remain discoverable. | Portable catalogue tests and ATL inventory coverage. |
| Managed inventory | `WindowsModelStore::enumerateManagedRevisions` discovers revisions in a validated managed directory and supplies model ID, format, digest identity and path to the UI. | `ModelManagerDlg.cpp` calls the helper in `refreshInventory`; ATL tests changed revisions and legacy discovery. |
| Local update transaction | `WindowsModelStore::installCatalogueRevisionFromFileToDirectory` opens the regular source, validates extension/magic/size/hash, stages a create-new copy, flushes and publishes without replacement. | Update success, wrong hash, cancellation and old-version retention ATL coverage. |
| Handle-based publication | `WindowsModelStore::renameOpenFileNoReplace` uses the pinned directory, verified staging-file handle, offset-based `FILE_RENAME_INFO` sizing and a NUL-terminated absolute destination. | Earlier publication failures corrected; final Build Examples #696 and Reliability #1050 ATL/build steps passed. |
| Protected load boundary | `openVerifiedModelForLoad` pins the validated directory and exact non-reparse file, verifies the digest from the file handle and returns both handles. | `LoadModelDlg.cpp` retains the handles until `Whisper::loadModel` returns; ATL exercises the shared helper and replacement lock. |
| Safe removal | Managed-path/directory checks, exact digest verification, active-model protection and deletion by opened file handle prevent mismatched/reparse-path removal. | ATL wrong-digest, reparse and active-model coverage; successful hosted execution. |
| Import and UI selection | `WindowsModelImporter` preserves copy semantics, duplicate recognition, temporary cleanup and create-new publication. Manager selection reaches the model chooser only after verification; manual Browse remains supported. | ATL import/file-safety regressions and main Windows build; no new engine/model-download path. |

### Lifecycle invariants

1. **No destructive update replacement.** Existing catalogue revisions are immutable. A successful update publishes a distinct hash-named file; a previous working version is not removed as part of update or rollback.
2. **Failure and cancellation preserve the working state.** Staged temporary files are cleaned on failed/cancelled publication. The exact pinned candidate digest is required; format, magic and catalogue size checks cannot be bypassed by filename.
3. **Verify the same object that is loaded.** Managed loading hashes and retains the opened file and validated directory through the loader call, closing the path re-check/use gap. This protection applies to the managed lifecycle, not a claim to rewrite the existing manual Browse architecture.
4. **Fail closed on identity changes.** Active model, wrong digest, reparse point, mismatched managed identity and unsupported filesystem operations cannot be silently accepted.
5. **Compatibility stays intact.** Legacy filenames remain usable after full-digest recovery; import copies rather than moves originals; engine chooser compatibility and successful-load-only settings persistence remain unchanged.
6. **Three-engine product policy is unchanged.** Built-in Whisper, classic whisper.cpp Vulkan (GGML `.bin`) and transcribe.cpp Vulkan (GGUF) remain first-class. No weights are bundled; Silero VAD `.onnx` remains the existing exception. External CUDA support is separate and fail-closed. Native C++/WTL, English UI and Persian RTL correction remain intact.

### Hosted validation record and closure limits

- **Build Examples #696:** run `52652305782`, job `162940278952`, source `983532d9a9038d14375aa85c586f26a91f149e7c`; completed successfully, including app, portable tests, CUDA PE/manifest checks, patch-generator tests, ATL, both Vulkan engine builds and package/release ZIP validation.
- **Reliability #1050:** run `52652305772`, jobs `162940279248` (ASan/UBSan) and `162940279678` (Windows); both completed successfully with zero failed steps. Exact-SHA checkout, patch reproduction/parity, ATL, shaders, app, managed wrappers, Vulkan CLI builds and uploads passed.
- These are results for the validated source above, not proof that subsequent documentation-only commits were rebuilt. No fresh log-content retrieval succeeded in the last reconciliation; the final successful job-step APIs were inspected, and the earlier log-derived failure causes remain documented rather than erased.
- No CUDA artifact, model or other asset was downloaded for this work. The existing run #12 evidence remains preserved: run `52620524727`, transcribe artifact `18190250392` and classic artifact `18189033563`; hosted package validation is not real GPU inference.

**Closed:** version-aware inventory, safe local update/cancellation/failure handling, previous-version rollback retention, protected managed loading, active/reparse/path removal protections, integrated ATL coverage and exact-source Windows CI.

**Still pending:** user-controlled interactive Windows acceptance, broader original-overhaul gates, and real classic `.bin` / transcribe.cpp GGUF inference on the RTX 3050 Ti, including output correctness, cancellation/errors and no silent fallback. Keep these open without blocking later authorized GitHub-side work.

**Completion of this documentation increment:** commit `964dee3e3f15bf676bdfb2b34ac8983f46176fb7` is the roadmap and architecture closure commit, marked `[skip ci]`, committed and normally pushed on `arena/fd66756b-whisperdesktop` in this turn. The final handoff commit records that push; no new source or workflow run is implied. Later source changes must validate their exact new revision before claiming completion. Never force-push, directly update the upstream branch or wait for local GPU testing to continue useful hosted work.

---

## 92D integration checkpoint — 2026-12-30

**Current branch/source:** `arena/fd66756b-whisperdesktop`; the five-engine integration lifecycle harness is implemented in `Tools/PortableTests/IntegrationContractTests.{h,cpp}` and exercises the real `EngineJobHost`, planner, coordinator and `TranscriptionJobRunner` with injected engine outcomes. It covers all five engine variants, output publication/audit, release ordering, cancellation, malformed/empty output, nonzero exits, publication collision and commit/cancel races. It does not execute inference, Windows filesystem operations or a GPU.

**Implemented boundary:** callback observations are copied before the borrowed execution context is released. `TranscribeCppCuda` dispatch is covered by the existing `runGgufCuda` service method. Terminal state is taken from the coordinator snapshot, with runner status used only when the coordinator no longer retains the completed job record.

**Validation status:** local optimized and ASan/UBSan builds passed for the harness at source `f0599d7e90080f62a16b2bff96e2c92353646c41`. Hosted runs on that SHA did not validate the harness: Build Examples `52684463796` failed its portable regression gate, Reliability `52684467477` failed patch-set reproduction, while the separate Reliability sanitizer job passed. Those failures are not evidence of a green integrated acceptance gate.

**Remaining work:** retain or adjust the harness in workflow gates, resolve the hosted portable/patch-manifest issues, rerun exact-revision Build Examples and Reliability, and add or connect Windows ATL application-to-engine/output coverage where appropriate. Physical RTX 3050 Ti inference, real model/audio acceptance and interactive Windows acceptance remain pending. No model weights or CUDA artifacts were downloaded.

**Historical validation:** Build Examples `52652305782` and Reliability `52652305772` passed on earlier source `983532d9a9038d14375aa85c586f26a91f149e7c`; that evidence does not validate this new harness.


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
## Model Manager architecture checkpoint — 2026-12-30

**Branch/HEAD:** \`test/reliability-patches\` / \`983532d9a9038d14375aa85c586f26a91f149e7c\`

The Model Manager is now integrated across catalogue policy, managed filesystem operations, WTL dialog lifecycle and model loading. Revision enumeration is implemented in the WTL-free \`WindowsModelStore::enumerateManagedRevisions\` helper and consumed by \`ModelManagerDlg::refreshInventory\`. Catalogue revisions are immutable full-SHA paths; legacy 12-character names remain recognized. The helper returns model ID, format, digest identity and path, and ATL tests cover two changed full-SHA revisions plus a legacy filename. Legacy files are rehashed to recover the full digest before loading.

Update uses a unique create-new staging file, validates source regular-file identity, extension, GGML/GGUF magic, size bounds and full catalogue SHA-256, flushes, then publishes with a no-overwrite rename. Previous versions are not overwritten. Cancellation and failure clean the staging file and preserve prior versions. Duplicate current revisions are recognized. Import continues to copy the original, preserve duplicate recognition, use temporary-file cleanup and create-new publication.

The load boundary now shares \`WindowsModelStore::openVerifiedModelForLoad\`: it pins the validated managed directory and exact non-reparse file, verifies the expected full SHA-256 from the file handle, and returns handles retained by \`LoadModelDlg\` until \`Whisper::loadModel\` returns. ATL verifies wrong-digest rejection, legacy-prefix-to-full-digest recovery, and replacement/removal blocking while the protected handles are open. Removal remains constrained to the managed directory and expected digest, and checks the active model path. Model chooser engine compatibility, successful-load-only settings persistence and manual Browse remain unchanged.

**Architecture constraints preserved:** C++/WTL; exactly Built-in Whisper, classic whisper.cpp Vulkan and transcribe.cpp/GGUF Vulkan as first-class engines; no model weights bundled; no unrelated engine or manager added. Existing CUDA artifacts and their hosted validation evidence are preserved. Local RTX 3050 Ti inference remains a separate pending acceptance test.

**Exact commits:** \`df5dce548d17a3876e766a414f54286e46d66537\` (publish by protected handle), \`45d695cac31203ed9ec80cb6d4604e16b2c595ba\` (digest-checked removal), \`5d757381b5ba4d08d05b20978fedaa0f315b056f\` (manual-path compatibility), \`345b80c5f3ad208428d67ea26d5bf84f3d1dddfe\` (rename buffer size), \`3824bbd3e5d07111e6bb3c1775b79ac66b22b91f\` (pinned directory rename), \`4668a237e317a3dc1bcf56be67e00c9ed72b692c\` (NUL-terminated rename path), \`fe68d518ad8d1c942d86a1a3ad0b0b7e9cc1e496\` (shared load-helper ATL test), \`0db3f7afc20f6bbd72640370471b30e19a7d966c\` (handle cleanup), \`28b352c29865b35809c137d99e3359df2518c7f9\` (tested revision inventory), \`436690b4e7347d0c5577facf187c237032cc28e9\` (legacy full-digest load test), \`983532d9a9038d14375aa85c586f26a91f149e7c\` (UI digest description).

**Validation:** Build Examples #695 run \`52651716729\` / job \`162938328793\` completed successfully, including app, portable, CUDA manifest, ATL, both Vulkan engine builds and release ZIP verification. Reliability #1049 run \`52651716696\` ASan job \`162938328778\` passed; Windows job \`162938329599\` passed Model Manager ATL and app build, with optional engine packaging still running at last inspection. On exact HEAD \`983532d\`, Build Examples #696 run \`52652305782\` / job \`162940278952\` passed app, portable, CUDA manifest, patch-generator and ATL steps; classic Vulkan passed and transcribe.cpp Vulkan was running. Reliability #1050 run \`52652305772\` ASan job \`162940279248\` passed; Windows job \`162940279678\` passed ATL, shader and app build steps, with optional Vulkan builds running. Check live job status before closing this checkpoint.

**Recorded failures:** early publication errors were traced to variable-tail rename-buffer sizing, unsupported non-null \`RootDirectory\`, and missing NUL backing space; these were corrected. One cancellation ATL assertion was a double-escaped C++ GGML test fixture, corrected in \`3025e7bbc3902bb61cfbf9b0c9e8ddeca18a2094\`; subsequent ATL runs passed.

CUDA run #12 remains preserved: run \`52620524727\`; transcribe artifact \`18190250392\`, SHA-256 \`92ca3165257d62d2ff352c3ec57973b2e4d41cd4580fe55a292409a64f746f16\`; classic artifact \`18189033563\`, SHA-256 \`9c75ce6c2fcac51bb43606f107c91fba5324b8aa8fe1c9be1790baa78f9bd51f\`. No local downloads were made.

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

# WhisperDesktop architecture overhaul — current state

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
- **92D remains open.** Existing portable/ATL tests cover progress and cancellation, process/restore failures, stop-versus-commit arbitration, empty/no-output handling, transcript publication, audit warnings/failures, review/audit persistence and transaction cleanup. The complete cross-engine integrated matrix for progress, cancellation, nonzero process exits, malformed/empty output, review/audit publication and cancellation ordering still needs reconciliation; unit/adapter tests do not close it. **Closure addendum (2026-12-30):** that matrix is now closed on hosted CI — the portable cross-engine harness (`4a62323` completes the `Unsupported`/fallback outcomes) and the Windows ATL application-to-engine/output composition test (`2ca24b4`) are green on exact source `2ca24b4` (Build Examples `52829919586`; Reliability `52829914566`). Remaining 92D items are physical/interactive acceptance only.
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

---

## Remote Windows CUDA build lane — 2026-12-29

## Completed CUDA artifact and integration milestone — 2026-12-29 (historical checkpoint)

- CUDA run #10 `52562499431` on event SHA `c15fbd23a0dfc130263273396db59909107ed50f` completed successfully. Transcribe job `162642873434` and classic job `162642873866` both passed compilation/linking, manifest validation, package checks, GPU-less `--help` smoke and artifact upload.
- Classic artifact `WhisperDesktop-classic-whisper-cuda-x64`: ID `18164817821`, 87,338,792 bytes, SHA-256 `c9ca0ae25bd0182cfd89d6206e6bc93be6f1421010a749d99348265fac2428e7`. Exact source `96ec4d9823e9d0211944172da35f9f29134af990`, GGML tree `95cd75075ba54801c6e80258f78719fa594fd18c`; dynamic CUDA-only build, `GGML_VULKAN=OFF`, SM 8.6. All nine checksum entries and all six x64 PE files validate.
- Transcribe artifact `WhisperDesktop-transcribe-cuda-x64`: ID `18165035290`, 247,614,928 bytes, SHA-256 `92b2129f2eb8213733ffcc539aee0bfcdbc47a257acb9124ed663125b422d21b`. Exact source `fcdf11ce393741db1bf7a84c9d3b6d74c6684866`, GGML tree `ecd3d8ca0a60305f2be05597782071fdac5850eb`; unchanged official native bundle SHA-256 `6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246`. All fourteen checksum entries and all six x64 PE files validate. Native build toolkit 12.9.0/upstream runtime minimum 12.1 are recorded separately from the app-selected runtime floor 12.4.
- Both packages are separate external engine folders. Their CUDA import closure is `cudart64_12.dll`, `cublas64_12.dll`, `cublasLt64_12.dll`, plus Windows driver `nvcuda.dll`. No models, VAD, CUDA runtime DLLs, development toolchains or unrelated engines are included. Transcribe deliberately stages CPU+CUDA only and omits `ggml-vulkan.dll`; upstream capability metadata remains distinct from staged backend metadata.
- Hosted toolchain: Windows 2022 image `20261213.394.1`, MSVC `19.38.33145.0`/toolset `14.38`, CMake `3.31.6`, Ninja `1.13.2`, CUDA Toolkit `12.4.1`, classic NVCC `12.4.131`. The user's PC already has CUDA 12.4 runtime DLLs and VC++ x64 runtime `14.52.37029.00`.
- The app resolves each CUDA executable from its separately selected external engine folder and resolves runtime DLLs from the independent CUDA runtime folder. Classic uses GGML `.bin`; transcribe uses GGUF. Explicit CUDA remains fail-closed. C++/WTL, product version `1.0.0.0`, three bundled engine families and model architecture are unchanged. Build Examples #645 (run `52562499474`) passed app, portable/ATL, both Vulkan builds and release ZIP verification. Actual inference on the RTX 3050 Ti remains pending.

### Previous continuation snapshot — superseded by the current artifact status

- Local and remote branch HEAD: `c15fbd23a0dfc130263273396db59909107ed50f`, pushed as an ordinary fast-forward child of `48a75a2c13c6557c954b73693933d764790d9a4`. Commit `c15fbd23` fixes PowerShell single-item array unrolling in the manifest writer by using a typed `string[]` for runtime DLL paths.
- CUDA run #6 `52554867950`: transcribe job `162609699725` failed in the old dumpbin text parser. Classic job `162609700777` completed all 191 Ninja steps and linked `whisper-cli.exe`, then failed during manifest generation because `$matches[0]` resolved to the first character of a scalar path string. Run #9 `52560854240`: both jobs compiled and linked their CLIs, then failed at the same manifest check. Run #10 `52562499431`: transcribe job `162642873434` succeeded and uploaded artifact `WhisperDesktop-transcribe-cuda-x64` (ID `18165035290`, 247,614,928 bytes, SHA-256 `92b2129f2eb8213733ffcc539aee0bfcdbc47a257acb9124ed663125b422d21b`); classic job `162642873866` is still building.
- Build Examples #641–#645 have all passed both classic whisper.cpp Vulkan and transcribe.cpp GGUF Vulkan builds. Runs #644 and #645 also completed Windows x64 collection, release ZIP verification and artifact upload. Run #645 validated the manifest-array regression under hosted PowerShell 7.
- The transcribe artifact has 14 verified SHA256SUMS entries, six x64 PE files, CPU+CUDA staged backends and the expected three-DLL CUDA runtime closure. It intentionally excludes the Vulkan plugin, CUDA runtime DLLs, models and VAD. Hosted versions are CUDA 12.4.1, MSVC 19.38.33145.0/toolset 14.38, CMake 3.31.6, Ninja 1.13.2 and Windows 2022 image `20261213.394.1`. The local PC already has VC++ redist x64 `14.52.37029.00` and the three CUDA 12.4 runtime DLLs. CLI help smoke passed using CPU companion DLLs; no physical GPU was available on the runner, so actual CUDA inference remains untested.
- Recent cumulative ancestry after `a4ff3b07`: `0653328e7219f2b636e3bd092894eceebf21507e` (PE export parser), `d97c94ad9b312e8dc6c43197e7aa0e735483f022` (handoff checkpoint), `25268d7fe19df412baca20c7708ba2b0a2bcadbc` (PE section-boundary hardening), and `48a75a2c13c6557c954b73693933d764790d9a4d` (explicit Vulkan-off assertion). All are ordinary fast-forward commits.
- Current tip `c15fbd23a0dfc130263273396db59909107ed50f` is the next ordinary fast-forward commit after `48a75a2c13c6557c954b73693933d764790d9a4d`.

### Historical branch snapshot (superseded by the latest continuation above)

### Previous checkpoint — 2026-12-29 16:54 CET (superseded by the latest continuation above)

- Branch HEAD: `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89` locally and remotely. Working changes include the four handoff documents and the PE export-table parser fix.
- CUDA run #6 `52554867950`: transcribe job `162609699725` failed in the old dumpbin text parser. Classic job `162609700777` completed all 191 Ninja steps and linked `whisper-cli.exe`, then failed during manifest generation because `$matches[0]` resolved to the first character of a scalar path string. Run #9 `52560854240` on `48a75a2c` is running both CUDA jobs; run #10 `52562499431` on `c15fbd23` is pending with the fix.
- Build Examples #641 `52554867944` passed both Vulkan engine builds. #642 `52558715828` passed classic Vulkan and is building transcribe Vulkan; #643 `52560117879` passed portable/runtime/patch-generator tests and is building classic Vulkan; #644 `52560854283` is in progress; #645 `52562499474` is in progress on current HEAD.
- Local checks against the preserved exact native bundle passed: 171 exports, all required API names, CUDA runtime closure of exactly `cudart64_12.dll`, `cublas64_12.dll` and `cublasLt64_12.dll`, native v0.6.0 / commit `fcdf11c`, CUDA init result 0 and RTX 3050 Ti SM 8.6 enumeration. This does not prove transcription inference.

Repository: `soul7hu/WhisperDesktop`; branch: `test/reliability-patches`. Current local and remote HEAD: `0653328e7219f2b636e3bd092894eceebf21507e`, cumulative from `7be9ee2c6f50253c4b47a0c3a5ce89f3bf48f21b` by ordinary fast-forward commits only: `cd50e3b07a6df678938ccb14c9a9fd25438cf0a3`, `f2ec08881ab2204b392cdc9f77264465cdfcd3b8`, `2fcf9fac682496397dec31411364d5b4a87db67c`, `e4f003d875e3ee3c7a028447ed3968119efa0994`, `3442669512ae107eccf91fbc2cd9581d3c6bec01`, `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89`, `0653328e7219f2b636e3bd092894eceebf21507e`. Tracked working tree is clean at 0653328e7219f2b636e3bd092894eceebf21507e; untracked .scratch assets remain preserved and unchanged. This section supersedes earlier notes below that say no CUDA workflow may run: the user has now explicitly approved remote GitHub Actions builds. The no-download rule still applies to the user's metered PC; pinned dependencies are downloaded only onto ephemeral hosted runners.

### Earlier hosted-run ledger — 2026-12-29 16:30 CET (superseded by the current continuation above)

- CUDA run #3 `52550785037` on `2fcf9fac682496397dec31411364d5b4a87db67c` got past the runtime regression. Classic job `162592252410` configured CUDA successfully with NVCC 12.4.131, MSVC 19.38 and SM 8.6, but the workflow's CMake-cache regex falsely rejected `GGML_CUDA=ON` before compilation. Transcribe job `162592252949` verified the exact pinned source and selectively staged the official v0.6.0 archive, then `cl /Bv` caused PowerShell 7 to terminate on its expected missing-source stderr diagnostic before CLI compilation. Commit `e4f003d875e3ee3c7a028447ed3968119efa0994` replaces the regex with parsed cache entries and checks the compiler file version.
- CUDA run #4 `52552704479` on `e4f003d875e3ee3c7a028447ed3968119efa0994`: jobs `162598948776` (classic) and `162598948946` (transcribe) have checked out their pinned sources and were still in the hosted MSVC 14.38 installation step at last inspection. Fifth run `52553013133` on `3442669512ae107eccf91fbc2cd9581d3c6bec01` is pending behind the workflow concurrency group. Commit `34426695...` additionally removes the `cl /Bv` call from the transcribe CLI builder and classic artifact evidence; local builder parsing, all 12 embedded workflow PowerShell blocks and `git diff --check` pass. No CUDA CLI or artifact has yet been produced.
- Run #4 progress update: classic job `162598948776` has completed hosted MSVC 14.38 installation/toolchain initialization and is installing CUDA Toolkit 12.4.1. Transcribe job `162598948946` has completed MSVC installation/toolchain initialization and is installing only the CUDA 12.4 runtime packages. Both jobs remain active; compilation has not started.
- Fourth CUDA run outcome (`52552704479`, commit `e4f003d875e3ee3c7a028447ed3968119efa0994`): classic job `162598948776` passed hosted MSVC/CUDA setup, source verification, runtime tests and corrected CUDA-only CMake-cache assertions/configuration, then failed at `build-whisper-cuda-cli.ps1:97` because it expected the CUDA compiler version in `CMakeCache.txt`. CMake actually stores `CMAKE_CUDA_COMPILER_VERSION` in generated compiler metadata (and exposes the selected `CMAKE_CUDA_COMPILER` path); CLI compilation did not begin. Transcribe job `162598948946` passed hosted MSVC/runtime setup, exact source/GGML checks, exact archive SHA/size, selective CPU+CUDA extraction, NativeRoot contract and DLL loading/version checks; hosted GPU probing was correctly skipped. It then failed in `Get-ExportNames` after finding 100 `transcribe_*` names but not recognizing the three required API exports; the parser captured the full name-field tail rather than only the symbol token. No transcribe CLI compilation began.
- Fix commit `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89` makes the classic builder query the selected `CMAKE_CUDA_COMPILER --version` and fall back to `CMakeFiles/**/CMakeCUDACompiler.cmake` metadata when version variables are not cache entries. The transcribe export parser now captures only the first non-whitespace symbol token and reports missing required exports. Local validation passed: `TestCudaRuntimeVersion.ps1` against existing CUDA 12.4 DLLs (including synthetic CMake-metadata and dumpbin-forwarder fixtures), `TestCudaNativeBundleContract.ps1`, and `TestTranscribeCudaRuntime.ps1` (official v0.6.0 DLLs loaded; CUDA initialization result 0; CPU + RTX 3050 Ti SM 8.6 enumerated; not inference). Both builders and the test script parse; all 12 workflow PowerShell blocks parse; `git diff --check` passes.
- Fifth CUDA run `52553013133` on `3442669512ae107eccf91fbc2cd9581d3c6bec01` is active on jobs `162604437968` (transcribe) and `162604438633` (classic), both in hosted MSVC installation at last inspection. It includes the earlier `cl /Bv` removal but not the new CMake metadata/export-parser fixes. Sixth run `52554867950` on current HEAD `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89` is pending behind workflow concurrency. Build Examples run #641 `52554867944` has started SDK setup on that same current HEAD.
- Run #5 progress update: both hosted MSVC 14.38 installations and x64 toolchain initialization steps have passed. Classic is installing CUDA Toolkit 12.4.1; transcribe is installing the CUDA 12.4 runtime-only packages. Both jobs remain active and have not started compilation.
- Fifth CUDA run outcome (`52553013133`, commit `3442669512ae107eccf91fbc2cd9581d3c6bec01`): classic job `162604438633` passed setup, source/runtime checks and CUDA-only CMake configuration, then failed at the old builder's CUDA version lookup in `CMakeCache.txt`; this confirms the cache/configuration fix works, but the run predates the new compiler-metadata fallback. Transcribe job `162604437968` passed bundle identity, selective extraction, NativeRoot/runtime checks, DLL loading and GPU-less probe handling; the old `cl /Bv` failure is gone, but the old export parser still failed to recognize the required API symbols among 100 `transcribe_*` names. Neither CLI compilation began.
- Sixth CUDA run `52554867950` on current HEAD `a4ff3b0730ccd3173c9ddf40b64534df2fec6b89` is now active. Jobs `162609699725` (transcribe) and `162609700777` (classic) have checked out the exact app commit and are checking out their pinned upstream sources. This run contains both latest builder fixes. Build Examples #641 `52554867944` is at the classic whisper.cpp Vulkan build.
- Build Examples runs #636 `52547945238` and #637 `52548428941` completed SUCCESS with app/examples, regression tests, package verification and both Vulkan CLI builds. Run #637 artifacts: `WhisperDesktop-x64` ID `18158075486` (37,773,527 bytes; SHA-256 `602dcf0bcaa558904aa6078652e728ae3b524b03bc6fa1b71e7a5aedc5c27098`), `main-x64` ID `18157502729` (502,156 bytes; SHA-256 `152eb438a47e057f576d478e50445b41ef267da5560dce7f8fec71af4200fa53`), and `WhisperDesktop-release-x64` ID `18156333659` (37,928,802 bytes; SHA-256 `564b0e89308822fa29413966f9da9a1ae40a46ed748aea839bf72905b3e21f5f`). The release-validation ZIP excludes CUDA payloads, models and CrispASR, and intentionally omits private Silero VAD; it is not release-ready. Both runs reported two non-fatal MSVC C4456 shadow warnings in `CudaRuntimeResolver.h` lines 995-996. Build Examples run #638 `52550785128` is still building the transcribe.cpp GGUF Vulkan engine. Run #639 `52552704512` on `e4f003d8...` is at portable C++ regressions; run #640 `52553013107` on `34426695...` is at CompressShaders.

### Architecture and pinned inputs

- Classic `.bin` engine: `ggml-org/whisper.cpp` commit `96ec4d9823e9d0211944172da35f9f29134af990` (v1.9.6), GGML tree `95cd75075ba54801c6e80258f78719fa594fd18c`.
- The official `v1.9.6` GitHub release has no binary assets; no exact-version prebuilt CUDA CLI is available, so the executable is built from the pinned source rather than substituted from another release.
- GGUF engine: `handy-computer/transcribe.cpp` commit `fcdf11ce393741db1bf7a84c9d3b6d74c6684866`, GGML tree `ecd3d8ca0a60305f2be05597782071fdac5850eb`.
- Official transcribe.cpp v0.6.0 Windows CUDA bundle: 260,549,781 bytes, SHA-256 `6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246`. The workflow selectively extracts the exact CPU+CUDA DLL set and licenses; it excludes upstream `ggml-vulkan.dll`. `contract.backends=cuda,vulkan,cpu` is source capability metadata; `staged_backends=cpu,cuda` is the deliberate selected subset.
- The app's external engine-root settings, engine identity, readiness/runtime probe, manifest authentication and execution-host routing already exist in the source base. CUDA binaries remain external and are not added to the standard app/release ZIP. Explicit CUDA continues to fail closed; no CPU/Vulkan fallback is permitted.

### Hosted build implementation

- `.github/workflows/cuda-engine-build.yml` defines separate `windows-2022` jobs and pins `actions/checkout`, `ilammy/msvc-dev-cmd`, `Jimver/cuda-toolkit` and `actions/upload-artifact` to full action commit SHAs.
- Classic job installs the CUDA-12.4-supported MSVC 14.38 side-by-side component on the ephemeral VS 2022 runner, then pins that compiler plus CMake 3.31.6, Ninja 1.13.2 and CUDA Toolkit 12.4.1. It configures dynamic CUDA (`GGML_CUDA=ON`, `GGML_BACKEND_DL=ON`, `BUILD_SHARED_LIBS=ON`), explicitly disables Vulkan, pins `CMAKE_CUDA_ARCHITECTURES=86`, sets CUDA compression to `none` (the pinned GGML default `size` requires CUDA 12.8+), uses toolkit-bundled CCCL and disables CMake FetchContent. No unsupported-host-compiler override is used.
- transcribe job compiles only the pinned CLI sources with hosted MSVC and links them against the exact existing v0.6.0 `transcribe.dll` import surface. It does not rebuild or replace the official CUDA native DLLs. The remote build uses the CUDA 12.4 runtime only for exact dependency-closure/manifest validation. `-SkipCudaDeviceProbe` skips physical GPU initialization only; ABI/version checks, PE import inspection, CLI link/help, bundle hashes and manifest generation still run.
- Separate artifacts: `WhisperDesktop-classic-whisper-cuda-x64` and `WhisperDesktop-transcribe-cuda-x64`. Each includes only its executable, authenticated engine/plugin/companion DLLs, manifest, build evidence, checksums and licenses. No model weights, Silero VAD, CUDA runtime DLLs, Vulkan plugin or development toolchain is packaged.

### Local evidence and current limitations

- Local PowerShell parsing and `Tools/TestCudaRuntimeVersion.ps1` pass in both direct-root and toolkit-root/`bin` layouts (the latter used temporary hard links, not copies). `Tools/TestTranscribeCudaRuntime.ps1` validates the preserved official bundle/runtime, resolves exactly `cudart64_12.dll`, `cublas64_12.dll` and `cublasLt64_12.dll`, loads transcribe v0.6.0, initializes CUDA and enumerates the RTX 3050 Ti (SM 8.6, 4095 MiB). This is device-initialization evidence, not inference.
- Selective extraction was tested against the existing local archive; `ggml-vulkan.dll` stayed excluded. `git diff --check` and `git diff --cached --check` pass. No Visual Studio, C++ tools, CUDA toolkit, sources, packages or runtime assets were installed/downloaded on the user's PC. The existing CUDA 12.4 folder and native bundle are untouched.
- No YAML parser/actionlint is installed locally; all embedded PowerShell blocks parse and GitHub accepted the workflow YAML. First CUDA run `52547945321` failed both jobs at MSVC installation (exit 87); the corrected `setup.exe modify` command with quoted install path and process-level `-Wait` is now verified by both jobs in run #2 `52548428973`, which installed and initialized MSVC 14.38.
- CUDA run #2 `52548428973` installed CUDA 12.4.1/toolkit-runtime components successfully but both jobs failed at `Tools/TestCudaRuntimeVersion.ps1:186`: the test expected DLLs directly under `CUDA_PATH`, while the toolkit stores them under `CUDA_PATH\bin`. The production builders already use `Get-CudaRuntimeDllInventory`; the test now uses that same inventory. Fix commit `2fcf9fac682496397dec31411364d5b4a87db67c` is pushed; run #3 `52550785037` is in progress on that exact SHA, with both jobs at MSVC installation. No CMake configure, engine compilation, CLI validation or CUDA artifact upload has run yet.
- Build Examples runs #636 `52547945238` (job `162582454611`) and #637 `52548428941` (job `162584094301`) both completed SUCCESS: app/examples, runtime/manifest tests, package verification and both Vulkan CLI builds passed. Run #637 artifacts: `WhisperDesktop-x64` ID `18158075486` (37,773,527 bytes; SHA-256 `602dcf0bcaa558904aa6078652e728ae3b524b03bc6fa1b71e7a5aedc5c27098`), `main-x64` ID `18157502729` (502,156 bytes; SHA-256 `152eb438a47e057f576d478e50445b41ef267da5560dce7f8fec71af4200fa53`), and `WhisperDesktop-release-x64` ID `18156333659` (37,928,802 bytes; SHA-256 `564b0e89308822fa29413966f9da9a1ae40a46ed748aea839bf72905b3e21f5f`). The release-validation ZIP contains the app, engines manifest and Vulkan CLIs, while its verifier excludes CUDA payloads, models and CrispASR. It intentionally omits private Silero VAD under the existing CI no-model-download policy, so it is not release-ready. Both runs reported two non-fatal MSVC C4456 shadow warnings in `CudaRuntimeResolver.h` lines 995-996. Build Examples run #638 `52550785128` is still running ATL module tests.
- Hosted runners have no guaranteed NVIDIA GPU. Build/PE/import/manifest/CLI-help success cannot prove GPU execution. Final acceptance requires installing both external artifacts on the user's PC and running real `.bin` classic CUDA and GGUF transcribe CUDA inference on the RTX 3050 Ti. Device enumeration alone is not inference.

## Historical live remote integration and local continuation — 2026-12-29

Repository: `soul7hu/WhisperDesktop`  
Branch: `test/reliability-patches`  
Authoritative branch and reconciled local HEAD: `7be9ee2c6f50253c4b47a0c3a5ce89f3bf48f21b`. The previous local HEAD `42b3b753b46700acbc5240f8eeae5de8bb3b066d` is its exact ancestor (21 commits ahead, zero behind). The local branch was advanced by `--ff-only`; the local Patch 155 work is reapplied as uncommitted changes and preserved in `stash@{0}`. No history was rewritten.

The published ancestry after Patch 152 is cumulative and fast-forward only:
- Patch 153: `b7af590463cbeb5cda5ef4e0321dbf25a4df6e67`.
- Patch 154: `42b3b753b46700acbc5240f8eeae5de8bb3b066d`.
- Exact NativeRoot DLL-set validation: `c43921ca15ef2af6c2f69a49d0fc8a7283797449`.
- Remove CUDA payloads from the app package: `276354aed6239ad2525f25628640ed7e711c3296`, with ZIP path normalization correction `88b23faa17b739a8d01095e3def2fa6617bb7810` broader native-DLL rejection `5ccc9b44d58134bcf476a06149ef67384f8ca156` and expanded CUDA runtime-family rejection `c16f78959cf687aa5bd0934a8c68665c2aadd9ac`.
- External CUDA discovery/settings/routing: `29098a58`, `bc92d9cf`, `ec8f92ef`, `e1211b18`, `e688cada`, `78899b3b`, `de0bd4d3`, followed by handoff/replay records through `332b5c9a`.
- Authenticated transcribe CUDA manifest builder wiring: `7be9ee2c6f50253c4b47a0c3a5ce89f3bf48f21b`.

**CUDA packaging decision (user-confirmed):** do not bundle CUDA executables, `ggml-cuda.dll`, GGML/transcribe native companion DLLs, or CUDA runtime DLLs in WhisperDesktop or its release ZIP. Keep CUDA binaries and runtime external to the app and user-selected/detected. The standard release ZIP is restricted to the three existing app/Built-in/Vulkan executables; its verifier rejects CUDA engine directories, CUDA backend manifests, GGML/transcribe DLLs, and CUDA runtime/driver DLLs. This does not remove either CUDA execution target from the product roadmap.

**Exact NativeRoot validation:** `Tools/CudaNativeBundleContract.psm1` is used by the offline transcribe CLI builder and official-prebuilt manifest writer. It requires the exact five expected DLL basenames at the NativeRoot top level, rejects unexpected or nested DLLs and reparse points, and has negative tests in `Tools/TestCudaNativeBundleContract.ps1`. The intentional CPU+CUDA staged set remains distinct from the archive's upstream `contract.backends=cuda,vulkan,cpu`; the selected `staged_backends=cpu,cuda` remains intentional. The absent `ggml-vulkan.dll` is not a defect.

**External CUDA executable discovery — source integration traced and hardened locally:** GUI settings persist separate classic/transcribe engine roots and a distinct CUDA runtime root; the options dialog rejects reparse-point roots and persists the roots only after validation. GUI and headless job configuration both load the same settings. Readiness probes and both execution hosts route to the selected engine root and authenticate the sidecar with `CudaRuntimeResolver::scan`; explicit CUDA choices probe only their selected engine, avoiding hashes of unrelated large engine folders. Locator presence alone is not readiness. Missing executable/manifest, wrong engine/provenance, changed hashes, reparse points, missing/ambiguous runtime DLLs, unsupported runtime versions and unavailable devices remain fail-closed. The C++/ATL tests were extended for missing external executable, selected-only probes and reparse-point executable/manifest rejection. Native C++/ATL execution is still pending because no compiler is installed.

**Validation status:** the 21-commit remote continuation was fetched with `--filter=blob:none` and fast-forwarded locally; only changed tracked paths were checked out. The original Patch 155 and stash recovery copy remain preserved. No packages, SDKs, runtime files, models, source archives or Actions artifacts were downloaded locally. No Actions workflow was triggered during this continuation. PowerShell/runtime tests and actual native CUDA backend initialization now pass locally; native C++/ATL compilation, CLI builds, generated manifests and inference remain unverified.

**Remaining acceptance:** both genuine CUDA inference paths are still mandatory and unproven: classic whisper.cpp CUDA/GGML `.bin`, and transcribe.cpp CUDA/GGUF. Device initialization/enumeration is not inference. Preserve the existing five-variant product target, keep explicit CUDA fail-closed without silent CPU/Vulkan fallback, and do not weaken source/ABI/runtime provenance to accept incompatible binaries.

**Local uncommitted integration hardening:** the transcribe builder rejects missing/non-directory/reparse RuntimeRoot and source inputs; rollback flags record which CLI/build-info files this invocation actually published, hash-check those files before cleanup, and never delete a manifest. The shared writer uses a unique `CreateNew` temporary file, atomic same-directory no-overwrite `File.Move`, ownership-safe cleanup, exact sidecar placement beside the executable, and regular-file/directory checks for all authenticated inputs. `Get-CudaRuntimeDllInventory` mirrors the native resolver's bounded recursive Toolkit-bin selection and skips reparse points; both builders and the writer use it. A new classic `build-whisper-cuda-cli.ps1` requires the pinned v1.9.6 source and an already-configured CUDA CMake build tree, builds only the `whisper-cli` target (no configure/fetch), and emits the manifest beside the executable. The GUI/headless settings path, selected-only CUDA readiness probe, and both execution hosts are covered by focused regression checks. `CudaRuntimeResolver` now rejects reparse-point executable/manifest files. The new `Tools/TestTranscribeCudaRuntime.ps1` verifies the pinned native bundle, recursively resolves its import closure and performs actual CUDA backend initialization/device enumeration using existing files. Original Patch 155 `.scratch\patch155-manifest-builder-atomic.patch` and `stash@{0}` remain preserved; all current edits are local/uncommitted.


**Remote CI evidence for the discovery commits:** runs `52480974694`, `52481038061`, and `52481173345` failed application compilation during identity/locator corrections; `52481238847` and `52481266492` compiled but failed portable tests on stale expectations; `52481371804` (`78899b3b`) and `52481456941` (`de0bd4d3`) passed the complete Build Examples job. No workflow run exists for final remote manifest-builder HEAD `7be9ee2`, and no workflow was triggered during this local continuation. Intermediate commits missing `[skip ci]` caused those historical runs; Build Examples restored WebView2/NuGet/ONNX dependencies on hosted runners. Do not dispatch workflows under the current no-download policy.

> Historical source pointer (Patch 152 snapshot; superseded by live reconciliation in overhaul.md): last published commit is Patch 152 `39348e115d75570fa09b79fb5f1b2cc1b2e60df5`; read-only GitHub branch metadata rechecked the live remote at the same SHA, without fetching repository objects. The worktree contains uncommitted Patch 153 and Patch 154 candidates. Patch 153 SHA-256 `fc7fdbd7b39b81efcb6f062d3ae4c7732e670a067b125e689bfca9fc317f0007` (7 paths, exact-base replay/byte parity passed); Patch 154 SHA-256 `8a4e16d5a48c488b36bea6cbf8ce410b322a2e9bf59bc87526e5c3cec053dd02` (3 paths, replay from post-Patch-153/byte parity passed).

**Metered connection is a hard project constraint:** do not download anything else without explicit approval—not models, runtime DLLs, CUDA Toolkit, engine bundles, source trees, CI artifacts or dependencies. Preserve the existing archive and extracted DLLs; do not delete or move them. The network-fetching `transcribe-cuda-cli.yml` workflow has been removed from the local candidate and was not rerun.

The existing archive `.scratch\transcribe-native-0.6.0-windows-x86_64-cuda.tar.gz` is 260,549,781 bytes with SHA-256 `6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246`. The selected extraction contains only CPU+CUDA plugin files; the archive's `ggml-vulkan.dll` is intentionally excluded. The extracted DLL sizes and pinned hashes were rechecked. Its `transcribe.dll` reports v0.6.0 / commit `fcdf11c`; using the user's existing CUDA 12.4 runtime, backend initialization succeeds and enumerates CPU plus the RTX 3050 Ti (SM 8.6, 4095 MiB). The resolved CUDA runtime closure is exactly `cudart64_12.dll`, `cublas64_12.dll`, and `cublasLt64_12.dll`; no dependency is unresolved or ambiguous. This is native CUDA device-initialization evidence, not inference.

Build Examples #628 (run `52446892338`, job `162243203057`, source `39348e1`) passed the no-Silero gate, app build, portable/PowerShell/patch-generator tests, ATL, classic Vulkan, GGUF Vulkan and packaging. Artifact metadata: ID `18114707165`, 37,925,343 bytes, SHA-256 `60d1a570638226ca7ea3a9d6f8ee4205f25480df34f3005bc8ee651494c9bf03`; not downloaded. Upstream Watch #232 passed. The previous transcribe CUDA CLI workflow #2 (`52446892343`, job `162243203429`) failed before compile because nested `powershell.exe` lacked `Get-FileHash`; the script also used `.DllName` instead of `.Name`. Both script issues are corrected in the candidate; the old workflow's network download was removed. No Reliability run was created.

Patch 153's C++ resolver accepts legacy v4 and new v5 manifests. V5 pins the official bundle identity, dynamic `ggml-cuda.dll` mode and exact CUDA architecture list `75;80;86;89;90`; it distinguishes CUDA build toolkit 12.9.0, upstream runtime minimum 12.1 and application runtime floor 12.4. These provenance fields participate in `buildIdentity`. Build Examples, release-ZIP and Reliability validators now reject v4 provenance leakage and enforce the v5 contract; Reliability also validates runtime closure/allowlist parity and companion reparse points. The PowerShell writer verifies archive SHA/size, exact source commit/GGML tree/upstream/six-patch list, contract, pinned DLL hashes, runtime closure and app runtime floor, and creates the manifest with no-overwrite semantics. The offline CLI builder validates the already-extracted files without re-extracting, rejects reparse-point inputs/existing outputs, builds in a fresh separate intermediate directory, and rolls back a newly created CLI if build-info publication fails.

Patch 154 fixes a confirmed classic CUDA lifecycle leak: after `Disposition::Written`, `CudaExecutionHost` previously returned success without `session.releaseResources(true)`, leaving a completed chunk workspace/lease behind. Successful publication now uses `completeWrittenOutput`; failed publication retains the checkpoint for resume. ATL coverage checks success cleanup, failed-output retention and resume. Reliability has a separate Patch 154 replay guard.

The parallel static audit found no other verified regression in CUDA routing or the shared reliability pipeline. The legacy `VulkanOutputCoordinator` name is a compatibility wrapper that forwards directly to engine-neutral `EngineOutputCoordinator` with `Backend::Cuda`; CUDA does not invoke Vulkan command/device-log parsing. GGUF CUDA maps the driver CUDA ordinal to the transcribe registry device by normalized UUID and passes the correct GGML registry index. Classic CUDA records ordinal/UUID in its execution/resume fingerprint. The shared coordinator still handles cancellation/HRESULT precedence, VAD remapping, PCM reuse, audio verification/repeat detection, missing-segment checks, review publication and audit persistence. AutoVulkan remains a selection policy, not a sixth execution variant.

Offline discovery searched all mounted drives C:/D:/E:/F: and likely source/cache/developer roots. Neither exact upstream source checkout/archive or matching CUDA executable/import library exists in the accessible workspace; the exact upstream commit objects are absent from the app repo's object database. No MSVC/ATL, Clang, GCC/MinGW, CMake, Ninja, NVCC or VS Build Tools were found; no WSL distro, Docker or Podman is available. The additional Handy transcribe DLL is a different Vulkan-only build and is rejected. Local PowerShell/runtime/patch-generator/Patch 88 tests, workflow PowerShell block parsing, `git diff --check`, and both clean patch replays passed. **Not verified:** native C++/ATL compilation, CLI build/`--help`, GGUF inference or classic `.bin` CUDA inference. No CI ran on these candidates.

## Historical Patch 149–152 notes (superseded where they conflict with the current source pointer)

Upstream watch #220 (run `52439715350`) succeeded on Patch 140 SHA with zero source-check failures. Review-only findings: whisper.cpp mainline is 305 commits beyond pinned v1.9.6 with 296 code-path changes; Silero VAD v6.3 is newer than pinned v6.2.1. Neither update is adopted. The pinned transcribe.cpp source remains current. Keep the approved pins and no-VAD-download rule.

Patch 141 CI root cause: Build Examples #616 passed the no-Silero gate and application MSVC build, then failed the portable engine-manifest test because two assertions still expected classic CUDA `Planned` and transcribe.cpp CUDA `Unsupported`. Both Windows CUDA variants resolve to `Availability::Bundled`; with runtime evidence unknown they correctly return `RuntimeUnknown` and remain not ready. Patch 141 fixes both assertions and explicitly verifies availability and fail-closed state.

ATL test compile root cause: Build Examples #617 and #618 compiled the application and all portable/PowerShell/patch-generator tests, then ATL compilation failed because `AtlModuleTests.cpp` used `VulkanOutputReview::{Cue,Services,Request,run}` without including the compatibility header that defines `namespace VulkanOutputReview = TranscriptionReviewPipeline`. Patch 144 adds `VulkanOutputReview.h`; its two-path replay passed with zero mismatches. Build Examples #620 is the first natural CI validation of this include fix.

No-VAD CI policy: Patch 145 adds `paths-ignore: '**'` to the Reliability workflow's push and pull-request triggers. This prevents automatic source changes from entering a workflow that downloads Silero VAD. The Build Examples workflow remains the automatic validation path and has an explicit no-Silero gate. Do not manually dispatch Reliability under the current user restriction.

ATL follow-up: Patch 144 fixed the missing compatibility alias include; Build Examples #620 then exposed that the local `EngineServices` mock in `testHeadlessTranscriptionJobExecution` did not implement the new pure-virtual `IEngineJobServices::runCuda`. Patch 146 adds a stub that follows the mock's existing call/result behavior. Patch 147 expands the Reliability source-audit extension allowlist to `.py`, `.ps1` and `.psm1`, matching all 219 entries in `patches/expected-files.txt`; local coverage found zero unsupported entries. Build Examples #622/#623 validate these follow-ups without triggering the VAD workflow.

ATL follow-up 2: Build Examples #622 compiled the application and all prior portable/PowerShell/patch-generator tests, then exposed a second `EngineServices` mock in `testTranscriptionJobExecutionServices` that also lacked `runCuda()`. The same test called `TranscriptionJobExecutionServicesFactory::create` with the old signature, omitting `CudaExecutionHost::Session` and `TranscribeCudaExecutionHost::Session`. Patch 148 implements the method and passes both default sessions. Build Examples #624 is the first natural CI validation of this full correction.

ATL follow-up 3: Build Examples #624 exposed older ATL tests that still described the pre-Patch-137 API. Patch 149 removes the invalid CUDA flag from `VulkanChunkRunner::Request` tests (Vulkan chunking remains Vulkan-only), updates `requestsVulkan` to `requestsExternalEngine`, expects all four family/backend probes, passes both CUDA sessions to `EngineJobExecutionServicesAdapter`, and updates CUDA manifest fixtures/calls for runtime allowlist, dynamic dependencies, runtime closure and pinned `BuildSpec`. Build Examples #625 is the first natural CI validation of these test corrections.

Build-environment audit: Build Examples uses `windows-2022`. The official GitHub Actions Windows 2022 runner software inventory does not list CUDA Toolkit/NVCC (it includes MSVC, CMake and LLVM). No CUDA setup action was added because it would download prohibited toolkit components. The hosted runner therefore cannot build the pinned CUDA executables without a prohibited toolkit install.

Historical transcribe.cpp CUDA artifact audit: at exact v0.6.0 commit `fcdf11ce393741db1bf7a84c9d3b6d74c6684866`, official `cuda-windows.yml` builds a native DLL bundle with CUDA Toolkit 12.9.0 and does not publish `transcribe-cli.exe`. The archive itself remains a native bundle, not a CLI. The current workflow reuses that exact bundle unchanged, compiles the CLI from pinned Windows source, records the bundle's upstream runtime minimum 12.1 separately from the application's selected 12.4 runtime floor, and validates native initialization on the existing CUDA 12.4 runtime. The absence of `ggml-vulkan.dll` in the selected CPU+CUDA staging is intentional.

No-VAD workflow correction: Patch 142 adds `Tools/PortableTests/EngineManifestTests.cpp` to the Reliability `paths-ignore` list. Patch 143 adds its own and Patch 142's manifest paths to the same list. Patch 142 and 143 each replayed byte-for-byte (1 path, zero mismatches). The latest Patch 143 push created Build Examples #619 and upstream watch #223; no Reliability run was created for its SHA.

## Current implementation checkpoint — Patch 137 integration — 2026-12-28

The current approved architecture has three engine families and five execution variants: Built-in Whisper/DirectCompute; classic whisper.cpp `.bin` on Vulkan and CUDA; transcribe.cpp GGUF on Vulkan and CUDA. Auto Vulkan remains a policy choice. Explicit CUDA is fail-closed and must never route through Vulkan parsing or silently use CPU/Vulkan.

Patch 137 worktree integration includes:

- Dedicated `CudaExecutionHost` for classic `.bin` and `TranscribeCudaExecutionHost` for GGUF, each with its own command construction, device selection, process/result parsing and backend identity. The transcribe.cpp host consumes its batch-JSONL header plus exact per-file row contract; recognized output-truncation/repetition rows are partial results and remain fail-closed for explicit CUDA.
- Engine-neutral `EngineOutputCoordinator` and `TranscriptionReviewPipeline`, with the existing `VulkanOutputCoordinator` retained as a compatibility wrapper. VAD remapping, repeat/suspicious-line checks, audio verification, missing-segment fallback, review/audit publication, warnings, writer HRESULTs and cancellation ordering are shared rather than duplicated. `VulkanCli::repeating` remains distinct from `AudioVerify::findSuspects`, including the `audioVerify=0` path.
- WTL-free audio input/preparation and PCM ownership are shared by the Vulkan and CUDA hosts. Classic CUDA chunk/resume identity includes engine kind, backend, `.bin` format, executable hash, runtime/plugin fingerprint, device, thread settings, VAD fingerprint and chunk ranges.
- Runtime manifest v4 pins the engine commit, exact GGML tree identity, executable hash, optional `ggml-cuda.dll` hash, all app-side companion DLL hashes, minimum CUDA runtime version, explicit runtime-DLL allowlist and CUDA compute architecture 8.6. The manifest generator verifies the pinned Git source/tree, CMake CUDA option, toolchain version and explicit `CMAKE_CUDA_ARCHITECTURES`. The resolver memory-maps large PE files, verifies x64/DLL architecture and dependency closure, matches the selected device UUID to the driver-enumerated device, includes CUDA device UUID/PCI/compute capability in its fingerprint, and stages only declared runtime DLLs. It rejects unmanifested GGML DLLs from the selected runtime folder.
- Headless CLI and queue paths now include both CUDA variants. Queued CUDA jobs snapshot their own thread/device options; selecting CUDA does not set the legacy Vulkan-enabled setting.

The earlier local llama.cpp test established that the existing CUDA 12.4 runtime folder and driver can enumerate the RTX 3050 Ti. The later exact v0.6.0 native test also loaded `transcribe.dll`, initialized CUDA with result `0` and enumerated the same SM 8.6 GPU using that runtime. The native bundle's CUDA 12.9.0 build-toolkit provenance does not equal its declared upstream runtime minimum (12.1); the current application manifest records its selected minimum as 12.4. Neither initialization test proves actual transcription inference.

The application always resolves bundled `silero_vad.onnx` beside the executable. CI still downloads the VAD asset, and the user has not authorized publishing the local VAD file; do not trigger packaging workflows. No CUDA components or model weights may be downloaded.

Patch 137 commit `b565a71878ad6a58cb1f29ce759caddbe378d6dd` is published in the current branch ancestry; it is not a real-inference acceptance. Compatible prebuilt executables remain an external prerequisite, and native compilation/ATL execution must be reported separately from portable/PowerShell checks.

### Patch 137 continuation review and local validation — 2026-12-29

- Confirmed origin and local branch tip both equal `38ff1ac5d951c84c404f75958cc6c2c310c047ca`; Patch 140 follows Patch 139 `4f3d6cc` and Patch 138 `3c8dbfa`, preserving the Patch 137 and earlier ancestry. Ordinary fast-forward push succeeded; no force-push occurred.
- Corrected PE import-table terminator validation: a static-import null descriptor and delay-import null descriptor must be entirely zero, not merely have a zero DLL-name field. ATL regression assertions cover both valid and malformed terminators.
- Corrected `CudaRuntimeVersion.psm1` to require the complete declared import/delay-import directory to fit inside the mapped PE section and file before reading descriptors. The runtime C++ scanner already enforced this range check.
- Corrected PowerShell PE import-name reads to stop at the available raw bytes in the containing section, matching the C++ `readCString` boundary. Added a synthetic x64 PE fixture whose DLL name terminator exists only in an overlay beyond the section; the scanner accepts the valid fixture and rejects the cross-boundary fixture. Reliability now runs this no-download test after Patch 137 replay.
- Aligned PowerShell and C++ dependency-name policy: reject control/DEL and non-ASCII bytes, path/drive/semicolon characters, non-`.dll` names and names of four or fewer characters. Both scanners also cap static and delay-import directories at 16 MiB and 4096 descriptors. The PowerShell fixture suite now checks control-byte, semicolon and oversized static/delay directories in addition to the section-boundary case.
- Centralized the matching PowerShell basename rule as `Test-CudaSafeDllName`; the PE scanner, manifest `RuntimeDlls`/`DynamicDlls` allowlists, and engine companion names now use the same validator. Added direct valid/invalid basename assertions.
- Added the corresponding ATL fixture for the C++ memory-mapped scanner: a valid in-section import name is accepted, while a NUL only in the file overlay is rejected. The test is registered alongside the existing 600 MB sparse-PE mapping test; native execution is pending the unavailable MSVC toolchain.
- Corrected `EngineOutputCoordinator` ordering so chunk/process/exit/parser failures remain `Failed` before a valid SubRipWords request can choose the built-in output path. ATL regression cases cover failed process/chunk/reader, process `S_FALSE`, nonzero exit, cancellation precedence and the valid SubRipWords fallback.
- Confirmed GGUF device selection treats the UI value as a CUDA ordinal, matches the selected driver device to the transcribe.cpp global registry by normalized UUID, then passes the registry index to `--device`. Fixed the CLI registry parser to accept the upstream `GPU-` UUID prefix; the ATL fixture covers CPU registry index 0 / CUDA registry index 1 and includes the required JSONL `load_ms` header and result `text` field.
- Corrected the ATL negative JSONL fixture to provide a valid `load_ms` header before asserting that an untimed result row is rejected. Preserved CUDA registry diagnostics by appending audio-preparation notes rather than overwriting earlier device-enumeration notes.
- Corrected both CUDA process-result adapters to append their diagnostic tails into the shared `std::deque<std::string>` contract: the classic host uses a deque overload, while transcribe.cpp uses the string overload. Added ATL regression assertions for ordered deque retention and empty-string handling.
- Added portable dispatch regressions proving both CUDA variants remain `Unsupported` without invoking the built-in adapter or reopening audio, even when `allowBuiltinFallback=true`; the existing runtime fallback remains Vulkan-only.
- Progress limitation: the pinned transcribe.cpp batch JSONL protocol emits a load header and then a completed result, without incremental decode progress records. The wrapper can report phase transitions (roughly 10% until the result, then 95–99%); cancellation still terminates the child. Do not invent time-based progress until the upstream protocol exposes trustworthy progress.
- Passed locally: Patch generator mixed-line-ending/EOF regression; Patch 88 repair guard; CUDA runtime version tests; PowerShell parsing of the manifest/headless/runtime scripts; clean Patch 137 replay and exact byte parity for all 76 manifest paths in both the Windows checkout and CI-style LF checkout; `git -c core.whitespace=cr-at-eol diff --check`.
- The PowerShell scanner inspected the existing CUDA 12.4 runtime DLLs (cudart 12.4.0, cuBLAS/cuBLASLt 12.4.5) and the 798,257,152-byte llama.cpp `ggml-cuda.dll` as x64 PE, reading 16 imports without loading it. This is inspection evidence only; it does not establish ABI compatibility.
- Local search found only Vulkan `whisper-cli.exe` and `transcribe-cli.exe` in existing WhisperDesktop packages. No CUDA CLI was found in Documents\Ai, Documents\ChatGpt, Downloads, Desktop, OneDrive, AppData\Local\Programs, ProgramData, C:\tools, C:\src or D:. No model or runtime was downloaded.
- Official artifact metadata was checked without downloading: the pinned whisper.cpp v1.9.6 release has no assets. The b5907 CUDA 12.4 x64 ZIP (735,571,214 bytes; SHA-256 `34f872ce724ca1ff0a4afca481853e5ee74250f8cb22153e499f953562846039`) is built from commit/tree `5eaee0cc9024eb9e9a99469199920c8b7f5cb9ec` / `335c169e80e1ba676d7c804f76af64137f9049e7`; b5454's other x64 CUDA 12.4 ZIP (684,913,404 bytes; SHA-256 `afef0b881c500958921c3f5523b50e59ee2ec9b6f5cbd25b324c51ed308a957a`) is built from commit `d1be6fde11ac6e0407606b4e42fe72d34add8037` / GGML tree `f9ac573f5aefe1259135fe0b617fa7ff302fa4a0`. Neither matches pinned commit/tree `96ec4d9823e9d0211944172da35f9f29134af990` / `bf31a3c3535eea85fef3bb7e5b4fee55132dc1c3`; the other Windows CUDA assets are ARM64-only. The pinned transcribe.cpp v0.6.0 Windows CUDA native bundle (260,549,781 bytes; SHA-256 `6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246`) is built with CUDA 12.9.0, excludes CUDA runtime DLLs and is not a `transcribe-cli.exe`; neither family provides an accepted artifact for the current 12.4 runtime/build-identity contract.
- Exact GGML source-tree comparison rules out the local llama.cpp plugin for both engines: local build commit `e7f360d90a42e0fc26b1e0b539f67c044a0a7a71` has GGML subtree `94400f9c30c117c058858fd2292733a0a3c36878`, versus pinned whisper.cpp `95cd75075ba54801c6e80258f78719fa594fd18c` and pinned transcribe.cpp `ecd3d8ca0a60305f2be05597782071fdac5850eb`. The local plugin was not loaded; matching CUDA 12.4 DLL versions and device enumeration do not establish ABI compatibility.
- Rechecked transcribe.cpp v0.6.0 `examples/cli/asr.cpp`: its `--batch-jsonl` path emits the `batch_header`/`load_ms` record before per-file results. Existing GGUF Vulkan and CUDA parser header/result expectations are correct. The contrary initial hypothesis came from inspecting `main.cpp` without following its dispatch to `asr.cpp`; no parser code change was retained. Patch 140 therefore contains only the headless CUDA `useVulkan=false` assertion correction and the stderr fixture redirection correction.
- Native C++ compilation and ATL execution remain pending locally: no `cl`, MSBuild, CMake, Clang, GCC, NVCC, Ninja, `devenv` or `vswhere` was found under PATH, Program Files, ProgramData or the user-local program roots; Visual Studio/CUDA registry roots are absent. WSL has no installed distribution and Docker/Podman are unavailable. Build Examples #616 (run `52439715315`) was naturally triggered by Patch 140 and is in progress; its explicit no-Silero policy gate precedes build/test/package steps. Reliability was skipped by path filters. Real `.bin` and GGUF CUDA inference remain unverified and both hosts stay fail-closed.


## Patch 130 output-cleanup assertion refinement — 2026-12-28

The cancellation harness now verifies the cleanup contract implemented by `OutputTransaction.h`: after CTRL+BREAK and exit 130, the final transcript is absent, no sibling `<output>.part.*` staging file remains, and no final audit sidecar or audit-writing file remains. The report exposes `stagingArtifactsAbsent` and `finalAuditAbsent`.

On the user's Windows machine, the current script's parser and native helper compiled. A positive fixture passed the CTRL+BREAK process-group path and all cleanup checks. A deliberately faulty fixture that left `cancelled.srt.part.fixture` was rejected, proving the new guard catches a leaked staging file. This is harness-level validation only; the actual WhisperDesktop process has not yet been cancelled during real inference.

Local model/audio assets are available for the next stage: medium GGML, large-v3-turbo GGML, Persian-tuned GGUF, JFK WAV and a 3m18s Columbia WMA sample. The exact current app artifact must be downloaded from the authenticated GitHub Actions page before real tests; older local package hashes do not match the current build.

## 92C headless execution, settings migration and UI contract — 2026-12-28

The current headless path is now covered at the engineering/test boundary:

- wWinMain detects argument-driven execution, attaches the parent console for JSONL, initializes AppState with headless mode and avoids the GUI dialog path.
- HeadlessCommandLineHost validates paths, applies the canonical model path to AppState before reload, installs the console cancellation registration and runs the shared job execution path. A stopped job maps to exit code 130.
- HeadlessModelPathPolicy keeps AppState.source.path, sizeInBytes and found synchronized with the validated model path while preserving the selected implementation. An explicit CLI model override is not persisted to settings.
- HeadlessSavedPreferences uses UINT32_MAX for missing engineChoice and rememberedWhisperEngineChoice. The headless host uses the same missing-value sentinel for lastWhisperEngineChoice, allowing legacyVulkanEnabled to migrate to AutoVulkan/Built-in consistently with the GUI. Portable tests cover the invalid legacy CrispAsr value and both legacy Vulkan toggle states.
- The existing Patch 125 manifest covers the host/configuration change; Patch 128 covers the smoke harness; Patch 131 covers the model-loading UI and management-layer regression tests. No redundant patch manifest was added. Current Reliability #937 confirms all three cumulative replays and exact source parity.

The current product decision is three engine families and five execution variants: Built-in Whisper/DirectCompute; classic whisper.cpp `.bin` on Vulkan and CUDA; transcribe.cpp GGUF on Vulkan and CUDA. Auto Vulkan is a policy, not a sixth variant. TranscribeDlg and LoadModelDlg expose all five variants plus Auto Vulkan. The headless CLI accepts all five variants and rejects CrispASR. Legacy CrispASR enum/adapter code remains dormant for compatibility only and is not packaged. CUDA is not allowed to fall back silently to Vulkan or CPU.

The smoke harness accepts CRLF and LF SRT cue lines and checks .part.* and audit-writing temporary-file cleanup after normal publication, no-overwrite conflict, hard-link rejection and explicit replacement. It also checks preservation of a pre-existing audit sidecar on conflict. The harness now accepts all five execution variants plus Auto Vulkan; synthetic fixtures validate command-policy wiring only and do not perform inference. The cancellation fixture received real Windows CTRL_BREAK_EVENT, exited 130 and cleaned transcript/audit staging. A deliberately leaking fixture was rejected. This is not actual WhisperDesktop CUDA runtime acceptance.

Exact-SHA validation: Reliability #934/Build Examples #554 passed on e3cbf3a; Reliability #935/Build Examples #555 passed on a8930f2; Reliability #937/Build Examples #557 passed on c9d185b. Portable ASan/UBSan passed 15/15; current Reliability Windows passed 33/33; current Build Examples passed all 21 applicable steps. Non-fatal MSVC C4003 macro warnings were observed in upstream ggml-vulkan.cpp, but both Vulkan CLI builds and package verification passed.

The #547 artifact is historical and is not a current 92C prerequisite; the later #608 package is the accepted real-world checkpoint. The user confirms all Whisper models are already available locally; never download or replace weights. Existing local audio/model paths must be checked before proposing an inference test.

92C real-world acceptance is satisfied by the later #608 package, which demonstrated Built-in/classic Vulkan inference, output safety, cancellation and discrete NVIDIA GPU use. CUDA acceptance remains open until compatible pinned classic whisper.cpp and transcribe.cpp CUDA executables are available, their declared runtime dependencies resolve against the user's existing local runtime, and actual `.bin` plus GGUF inference is verified. A compatible prebuilt CUDA executable can run without the complete Toolkit; building a new backend still requires development components. Model Manager, installer/portable checks, Explorer drag/drop and 92D integration remain separate roadmap items.


## Patch 124 closeout — exact-SHA validation and artifacts — 2026-12-27 22:32 CET

Patch 124 is closed. Both required workflows passed on the same candidate SHA `2565a40502e4aa9d34e163f3c6e00bfb907b51be`: Reliability #52165728330 and Build Examples #52165728284. Reliability Windows job `161308851074` and portable ASan/UBSan job `161308851438` both succeeded; Windows included ATL/CComObject tests, app/managed builds and both Vulkan CLI builds/smokes. Reliability artifact #17998642762 (39,600,387 bytes) SHA-256 `f28ba7c760ad3a5291af46984f51c859a1013f4d6b06f123cbb6c48b48a394e9`; independently downloaded ZIP verified. Manifest hashes match classic `c27c451305826c93d6abc4917fac273ff2ea422b19cf687c65f466a10d40ff86` and GGUF `3eff7c85c60e5501e0de9cecf057a9b3edbede05035930952a3d42cbd8f955b8`; Silero VAD hash `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`. No model weights, CrispASR or Parakeet found. Build Examples release artifact #17999320397 SHA-256 `d7fb3f772f6d3ff772aeedfdfbce69fc8331ce84bf811e66426c5446416dd4f8`; embedded ZIP checksums matched `SHA256SUMS.txt`.

The corrected Patch 124 replay guard verified the source was already included in generated Patch 92 and skipped the empty duplicate. The first attempt's replay failure remains in the testing ledger. The four-document source pointer now distinguishes branch tip `f19002413a8709b57a36b4fe27b01724f4e36323` (documentation-only), source-changing Patch 124 `af1a283d0179cb2ac5544902959801a6d55b5ee7`, and validated source checkpoint `2565a40502e4aa9d34e163f3c6e00bfb907b51be`.

92C is not complete. `wWinMain` still enters the GUI startup/dialog loop unconditionally. Next Patch 125 must wire the existing parser and WTL-free job composition into a no-dialog runtime while preserving saved settings, COM/Media Foundation/model-session lifetimes, JSON events, cancellation, deterministic exit codes and the existing output transaction. Do not duplicate execution or output hosts.


## Decisions
- Keep the application and existing inference engines in C++ for this overhaul.
- Do not rewrite the DirectCompute engine, Vulkan integrations, audio pipeline or transcript editor.
- Keep the clean-baseline patch workflow, but generate and validate patch updates consistently.
- Put orchestration, output ownership, settings and engine planning behind testable interfaces independent of WTL.
- Preserve saved user preferences when changing engines.
- A cancelled or failed job must never replace an existing transcript.

## Stage 0 — Protect files and user settings
- Create a unique sibling staging file exclusively for each output job.
- Give one output transaction ownership of the staging file and cleanup.
- Distinguish Completed, Stopped and Failed outcomes.
- Serialize Stop against the start of publication.
- Publish only completed jobs with usable transcript content.
- Publish the audit sidecar under the final transcript name after transcript publication.
- Preserve Whisper VAD/Vulkan preferences when CrispASR is selected.
- Make CrispASR automatic model downloads opt-in for fresh settings.

## Stage 1 — Make quality guards effective and economical
- Detect text-only verification candidates before loading PCM a second time.
- Add a compact digital-silence map to the streaming audio path; retain the strict near-zero threshold.
- Improve retry-exhaustion handling and record uncertain intervals.
- Improve near-repeat text matching without treating a repeated phrase as proof of hallucination.
- Make verification status explicit: checked, repaired, preserved, inconclusive or not checked.

## Stage 2 — Extract the management layer
- Introduce a WTL-free JobCoordinator with Preparing, Running, Verifying and Committing states.
- Add a cancellation token and job-ID-tagged progress events.
- Add a pure EnginePlanner which reports the selected engine, constraints and fallback reasons.
- Wrap built-in Whisper DirectCompute, classic whisper.cpp Vulkan/GGML and transcribe.cpp Vulkan/GGUF behind separate first-class adapters. Keep CrispASR only as legacy external compatibility; it is not part of the bundled-engine set or standard package.
- Introduce typed, versioned settings with migration from existing registry values.
- Keep the C++17 baseline; design narrow interfaces so a future non-C++ component remains possible.

## Stage 3 — Validate and operate at scale
- Chunk external engines with timeline-preserving overlap and de-duplication.
- Add a job journal, crash recovery and safe resume.
- Verify external engine manifests and hashes at runtime.
- Add integration tests for output publication, cancellation, model restoration and CLI parsing.
- Add Windows software-adapter tests and real-GPU smoke tests.

## Stage 4 — Improve the user experience
- Offer three first-class bundled Whisper engine choices at job start: built-in DirectCompute Whisper, classic whisper.cpp Vulkan/GGML, and transcribe.cpp Vulkan/GGUF. Auto Vulkan is a selection policy over the two CLI engines, not a fourth engine. CrispASR is legacy external compatibility only and is not part of the standard application bundle.
- Show each engine's availability, model/input compatibility, relevant GPU/backend requirements, and any fallback reason before transcription; make unsupported or unavailable choices clear rather than silently substituting another engine.
- Expose each engine's own settings in the UI and persist them independently, so switching engines does not overwrite another engine's saved configuration.
- Keep all manual engine choices inside the same job coordination, cancellation, verification, and output-transaction path; manual selection must not bypass reliability safeguards.
- Show the planned engine and explain why it was chosen.
- Preview the exact destination and explicit Replace / Save numbered copy choices.
- Replace completion pop-ups with an in-window result panel.
- Add a review surface for preserved, repaired and uncertain spans with audio A/B. The native review window shows timestamped decisions, reasons and before/heard text; it plays the representative A/B clips used by the repeat verifier and separately lists built-in Whisper uncertain intervals. It reuses the existing RTL-aware transcript editor rather than replacing it.
- Extend the existing RTL-aware transcript editor; do not replace working functionality.
- Add queueing, drag-and-drop, headless jobs and a model manager after the job system is stable.

## Work log
- Initial implementation: exclusive per-job output transaction, typed completion outcome,
  cancellation-safe publication, audit-sidecar publication, preference preservation and
  opt-in CrispASR model downloads.
- Additional initial hardening: quiet transcribe.cpp JSONL invocation, retry-history reset after
  exhausted decode attempts, and disabled persisted Git checkout credentials.
- Stage 1 follow-up: wait for the worker callback before dialog teardown, stop gracefully on close,
  pre-scan transcript text before any second full-file PCM load, and publish audit reports only after
  a complete staged write. Audit-file errors warn without invalidating the transcript.
- Windows runtime and real GPU behavior remain pending CI and user-device validation.

- Stage 1 repeat guard: only periodic loops inside one decode window trigger retries; near-identical
  text across adjacent windows is logged and preserved as potentially genuine repeated speech or lyrics.

- Stage 2 foundation: added a WTL-free JobCoordinator with job IDs, cancellation tokens, tagged progress events, and a serialized commit boundary; connected it to the dialog's Stop/commit lifecycle and ignored stale worker notifications.
- Stage 2 engine planning: added a pure engine planner for built-in Whisper, whisper.cpp Vulkan, transcribe.cpp Vulkan and CrispASR; the dialog now selects from model format, duration, output requirements and installed tools, and displays the selected engine/fallback reason.
- Stage 2 settings: formalized a version-1 typed settings snapshot and a non-destructive migration marker; legacy registry keys remain in place and their values are preserved.
- A WTL-free adapter interface/registry is in place and covered by portable tests. Generic engine selection and the Vulkan-to-built-in fallback policy now also live in `EngineDispatcher.h` and have direct portable tests. Patch 52 extracts CrispASR's child-process/model-release lifecycle into `CrispAsrProcessAdapter.h`, with injectable runner, cancellation/result mapping and tests. Its WAV preparation and settings/command resolution remain host-owned; classic Vulkan, GGUF Vulkan and built-in Whisper execution are still being separated behind complete concrete adapters.

- Stage 2 adapter dispatch: the selected engine now executes through a registered adapter for all four paths. A callback adapter translates the existing HRESULT-style engine functions into Completed / Cancelled / Unsupported / Failed results; the built-in Whisper body is isolated as its own entry point, while both Vulkan adapters and CrispASR continue using their established implementations. Vulkan Unsupported remains a controlled fallback to built-in Whisper.
- Optional Vulkan executables in packaged Windows builds now have a UTF-8 SHA-256 manifest. The application verifies a listed engine before using it, rejects tampered/mismatched binaries when a manifest is present, and retains compatibility with manually installed engines when no manifest exists.

- Patch 52 — CrispASR process boundary: moved child-process execution, cancellation/result classification, bounded diagnostics, progress/stage notifications and Whisper model release/restore into the WTL-free `CrispAsrProcessAdapter.h`. The dialog retains Media Foundation WAV preparation, registry/settings and command construction, and the common output transaction. Portable tests exercise success, cancellation, process failures and model restoration. Reliability workflow #341 validated ordered patch replay (01–52), exact source equality, Windows/Linux tests, both Vulkan CLI builds and both artifacts. This is a process-lifecycle extraction, not yet the complete end-state concrete adapter.
- Patch 54 separates the classic whisper.cpp SRT one-shot process/result path and transcribe.cpp GGUF JSONL one-shot path into distinct WTL-free components. The classic component retains progress parsing, bounded diagnostics and discrete-GPU retry; the GGUF component retains its strict batch protocol. WAV preparation, VAD, model restoration, verification, output publication and the shared `VulkanChunkRunner` remain host/shared orchestration. Validation is pending.
- Next Stage 2 step: split classic whisper.cpp and transcribe.cpp GGUF/Vulkan one-shot process/result handling into separate WTL-free implementations while keeping `VulkanChunkRunner` as the shared production long-recording/resume orchestrator. Preserve each CLI contract, Vulkan device selection/retry and output semantics.


## Stage 3 — chunk/resume foundation

- Added a portable timeline-aware chunk planner with overlapping input windows and exclusive core ownership, so boundary cues are emitted by one chunk only.
- Chunk merge removes only near-identical text at the same timestamp; repeated refrains at distinct times remain intact.
- Added a strict, versioned job journal. Resume identity includes the source and model fingerprints, output path, engine, language, translation/VAD profile, and exact chunk plan.
- Windows storage helpers atomically publish checkpoint and journal files, verify checkpoint SHA-256 values before reuse, and hold an exclusive per-job workspace lease. WAV slicing validates 16 kHz mono PCM input and writes flushed, correctly sized chunk WAVs.
- The Windows Vulkan path now uses the journal for prepared WAV recordings longer than 45 minutes. It writes overlapping chunk WAVs, runs each window through the selected Vulkan CLI, and saves each completed SRT/JSONL result atomically with its SHA-256 in the journal.
- Repeating the same source, model, output destination, engine binary, language, translation and VAD profile automatically resumes verified checkpoints. Stop and process interruption retain completed chunks; successful transcript publication removes the workspace. A corrupt or mismatched checkpoint is recomputed rather than trusted.
- The existing VAD packing map is applied after chunk merging, so subtitle times are restored to the original recording timeline. Short recordings continue through the existing one-shot Vulkan path.
- The production chunk orchestration now lives in a WTL-free VulkanChunkRunner component used directly by the dialog. Process launch is injected so Windows tests can exercise the exact checkpoint/restart loop with a deterministic mock runner for both classic SRT and transcribe.cpp JSONL batches.
- The current chunk runner launches a separate CLI process for each window, which means the CLI reloads its model per chunk. This is a startup/performance trade-off for independent checkpointing; keeping the classic CLI resident is a possible later optimization.
- Windows validation now executes file-system smoke tests for output publication (replace refusal, successful replacement, audit sidecar and empty-output preservation), WAV inspection/slicing, exclusive workspace locking, checkpoint hash verification, automatic resume with a refreshed job ID, and checkpoint invalidation after corruption.
- Added a no-throw scope-exit guard to the C++17 management layer and used it to attempt Vulkan model restoration on every exit path. The direct successful path still reports restore failures normally; exceptional exits no longer bypass the restoration attempt.


## Stage 4 — result and review experience

- The transcription dialog keeps the latest result visible in the window, including an initial placeholder, running state, failure, stopped/no-speech outcome, and successful completion.
- Successful results show the actual engine selected by the planner, media duration, processing time, speed, verification/VAD notes, and the final published output path.
- The “Open transcript” action is available only when the job has successfully published a transcript file. It opens that exact path using the user's default Windows application.
- When a destination already exists, the prompt shows the exact path and offers Replace, a numbered copy, or Cancel. The existing transactional publish still protects the previous file until the new transcript is complete.
- The existing RTL-aware transcript editor and terminology review remain the editing surface; this stage extends the surrounding workflow rather than replacing that editor.

- Stage 4 audio review: retain the median repeated-cue comparison pair in each verifier entry; expose preserved/repaired spans and built-in Whisper uncertain intervals in a native review window; generate short temporary PCM previews only from audio already resident in memory. Preview files are removed on the next job or when the transcription window closes.

- Stage 3 integration-test boundary: the new Windows integration test calls the extracted production runner using a synthetic 100-second WAV and injected process output, including Stop-after-checkpoint, process failure, malformed SRT, resume/reuse, merge/timestamp translation, and GGUF JSONL parsing. This targets production orchestration and storage integration, but still does not run a real model, Vulkan device, long recording, or full application restart on the user's GPU.

- The WTL-free engine dispatcher owns only registry selection and the established Vulkan-Unsupported fallback. It does not own model execution, GPU selection, inference options, or backend-specific processing; those remain in their corresponding engine implementations during extraction.


## Stage 2 — Built-in Whisper timestamp boundary (Patch 55 validated)

- Patch 55 extracts packed-to-source restoration of segment, token, DTW and uncertain-interval timestamps into WTL-free `BuiltinVadTimeline.h`.
- Existing cut-boundary ownership, duration clamp, valid zero DTW start and missing-start sentinel are retained and portable-tested.
- Reliability workflow #351 passed Windows x64 and Linux ASan/UBSan, exact patch replay/source parity, app/interop and both Vulkan CLI builds. No real audio/GPU validation is implied.


## Stage 2 — Built-in Whisper VAD policy boundary (Patch 56 CI-validated)

- Initial source commit: `ff31292e6564b5520f92e00f734207f1cf732aa4`; Patch 56 replay-context correction commit: `436cbbcc3422f365c6b8defa86ba176c8d52a756`.
- Patch 56 extracts only the built-in VAD path-selection policy: detection cancel/failure, empty speech regions, insufficient savings, packed inference failure, no-word results and successful-Stop partial-result behavior.
- Silero ONNX inference, VadPlan packing, Whisper DirectCompute inference, DTW, audio verification, model lifetime and output publication remain in their current implementations.
- Run #352 passed Linux ASan/UBSan but Windows patch replay failed because Patch 56 lacked context. The correction adds three unchanged lines around hunks; no product code or tests changed.
- Run #353 passed completely: both Windows x64 and Linux ASan/UBSan jobs succeeded, both Vulkan CLI builds completed and both artifacts were uploaded. See `PROJECT-HANDOFF.md` §29.


## Stage 2 — Built-in Whisper PCM buffer boundary (Patch 57 CI-validated)

- Patch 57 extracts the dialog-local COM-backed `Whisper::iAudioBuffer` implementation into `BuiltinWhisperAudioBuffer.h`.
- The current mono PCM copy, 16 kHz sample rate, 1.3-second minimum, one-second trailing zero padding and source-sample-to-100 ns timestamp conversion are preserved; input/padding/time overflow checks were added.
- Windows ATL tests cover PCM preservation, padding, mono/stereo access, time mapping, null/empty input and oversized values.
- No DirectCompute inference, Silero VAD algorithm, VAD packing, timestamp remapping, DTW, audio-verification decisions, external engine or output publication behavior is intentionally changed.
- Run [#354](https://github.com/soul7hu/WhisperDesktop/actions/runs/51027740003) fully passed: clean replay 01–57 and exact parity, DTW/ATL tests including the new PCM-buffer COM contract, DirectCompute shader checks, WebView2/editor checks, native app/managed interop, both Vulkan CLIs, Linux ASan/UBSan and both artifacts.
- The packaged classic whisper.cpp and transcribe.cpp GGUF executables' `engines.manifest` SHA-256 values were checked against their extracted bytes.
- Patch 57 is a validated Stage 2 host-adapter boundary, not a change to the inference backend. Real-audio and physical-GPU behavior remain unverified by CI.


## December 22, 2026 — built-in Whisper extraction checkpoint

Patch 56's VAD fallback/continuation policy extraction passed the complete reliability workflow #353. Patch 57 isolates the COM-backed PCM audio-buffer adapter from the dialog and adds Windows ATL contract tests. This is not an inference-engine rewrite: keep current DirectCompute/GPU inference, VAD detection/packing, DTW and audio-verification semantics intact. Continue with the next built-in boundary only after Patch 57 passes its own full clean-reconstruction workflow.


## December 22, 2026 — clean baseline and upstream review record

The clean-source workflow remains intentionally pinned to `080e7e1037a3e5d322adf462a57e1cfe57c4da1f`. Live `master` is one commit ahead at `b90dbff945b284460d75eb6087b29cd55e5d868c`, whose only change is the application resource version moving to 1.0.0. The candidate contains the same 1.0.0 version; run #354 clean replay and exact source parity passed. Do not rebase the patch stack automatically.

The upstream watcher run #59 flagged the whisper.cpp development branch and Silero VAD v6.3 for manual review only. The stable whisper.cpp v1.9.6 pin and Silero v6.2.1 model pin remain unchanged. No upstream code/model/runtime changes were imported. See `docs/UPSTREAM_MAINTENANCE.md` for the report artifact, comparison details and adoption gates.


## Next built-in Whisper extraction — source review only

Patch 58 now extracts the duplicated `sFullParams` option application into `BuiltinWhisperParams.h`. The helper is invoked after `fullDefaultParams` for both the original and recreated context. Its Windows ATL tests protect language/translation, PrintRealtime clearing, word timestamp flag, callback/user-data wiring and consistency after context recreation. Run #355 must pass clean replay, source parity, ATL/app/CLI builds and Linux ASan/UBSan before another extraction is selected. The DirectCompute inference engine, Silero inference/VAD plan, DTW, audio-verification policy and output transaction remain protected boundaries.


## Patch 58 — built-in Whisper decode-parameter configuration (CI pending)

- Source commit: `f1fa9285c7f852ac29e8605d6b3f078249faa037`; reliability workflow [#355](https://github.com/soul7hu/WhisperDesktop/actions/runs/51032496610).
- A narrow WTL-independent helper applies the existing decode overrides after `fullDefaultParams` on both fresh and recreated contexts. The original options and flag-default semantics are retained.
- ATL regression tests cover normal/word-output flags, language, callbacks/user-data, unrelated flag preservation and context-recreation parity.
- Linux sanitizer job passed. Windows was in setup at the latest status check. Patch 58 remains a candidate; keep Patch 57 as the latest green checkpoint until full run #355 succeeds.


## Authoritative implementation checkpoint — December 22, 2026

Patch 58 (`f1fa9285c7f852ac29e8605d6b3f078249faa037`) is fully CI-validated by [reliability run #355](https://github.com/soul7hu/WhisperDesktop/actions/runs/51032496610). Both Windows x64 and Linux ASan/UBSan jobs passed. The clean baseline reconstruction replayed patches 01–58 and passed exact source parity. Windows validated the parameter-helper ATL tests, DirectCompute shader generation, app and managed builds, both optional Vulkan CLIs, GGUF `--help` smoke test and both artifacts. The Windows ZIP and `engines.manifest` were independently inspected; both CLI executable hashes matched. Full details are in `PROJECT-HANDOFF.md` §34.

Earlier notes in this document that describe Patch 58 or run #355 as pending are superseded by this checkpoint.

## Patch 59 — cross-engine transcript result/output contract (design review only)

Before coding, audit the built-in Whisper VAD/full-file result stores and the independent CrispASR and Vulkan/CLI output paths. Define ownership and lifetime for segment text, start/end timestamps, optional per-word tokens, uncertainty, speakers and engine metadata. Preserve RTL text and punctuation, cancellation, audio-verification edits and output-unit counts. Specify golden tests for Text, timestamped Text, SRT, word-level SRT and WebVTT before modifying any current writer. Do not implement Patch 59 until the adapters are understood and the contract can be tested independently of WTL.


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


## Patch 59 — shared segment cue model (source candidate; CI pending)

Source commit `552045538220eaa8296823d04431fc4b5eb13243`; [workflow #356](https://github.com/soul7hu/WhisperDesktop/actions/runs/51075477602). The existing `VulkanCli::Cue` was the segment-level result already used by both Vulkan engines and the audio verification subsystem. This patch moves the three fields (100 ns begin/end timestamps and UTF-8 text) to a new WTL-free `TranscriptModel::Cue`, then keeps `VulkanCli::Cue` as an alias. AudioVerify now depends directly on the neutral header instead of importing Vulkan CLI APIs. Portable tests protect alias identity and preservation of timestamps/Persian-UTF-8 text.

This is deliberately not a unified serializer. CrispASR emits format-specific CLI files (CSV timestamped text and its own word-SRT alignment); built-in Whisper word-level SRT uses native tokens and DTW; Vulkan results are segment-only. Those differences remain intact. Windows job `157706670474` and Linux sanitizer job `157706671245` were running at the last check. Patch 58/run #355 remains the latest green checkpoint.


## Authoritative Patch 59 completion — December 22, 2026

Patch 59 source commit `552045538220eaa8296823d04431fc4b5eb13243` passed [reliability workflow #356](https://github.com/soul7hu/WhisperDesktop/actions/runs/51075477602). Both Windows x64 and Linux ASan/UBSan succeeded. Patches 01–59 replayed from the pinned baseline with exact source parity; DTW and ATL tests, shader/editor, app/interop, both optional Vulkan CLI builds and both uploads passed. The package was downloaded and checked: `engines.manifest` hashes match the actual classic and GGUF CLI executables. See `PROJECT-HANDOFF.md` §35.

## Patch 60 — portable segment serializer (next)

Implement a WTL-free, sink-based serializer for the segment-level Text, timestamped Text, SRT and WebVTT formats. Golden tests must preserve the current BOM, CRLF, cue ordering, leading-space/tab trimming, UTF-8 bytes and timestamp semantics (100 ns ticks, fractional milliseconds truncated, hours above 99). Keep the application's RTL post-processing outside the serializer. Do not merge the built-in Whisper token/DTW word-level SRT path or CrispASR's CSV and CLI-generated word SRT into this segment serializer. Require exact golden-byte equality before replacing the current production writer calls.


## Patch 60 — first validation failure and correction

Run [#357](https://github.com/soul7hu/WhisperDesktop/actions/runs/51080894868) failed in the portable golden test on both Windows and Linux because the empty-SRT assertion reused the preceding WebVTT output string. The serializer's four non-empty golden outputs were not reported as failing; the test returned at the empty-format section. Correction commit `a2314659aeebe97587218de0ed1a3d80abb660c9` resets the result string before both empty-SRT and empty-WebVTT checks and updates the numbered patch. Corrected run [#358](https://github.com/soul7hu/WhisperDesktop/actions/runs/51081823319) is pending. Patch 59 remains the last green checkpoint.


## Patch 60 validation recovery — December 22, 2026

Two early attempts exposed test/replay issues, not an inference regression:
1. [Run #357](https://github.com/soul7hu/WhisperDesktop/actions/runs/51080894868) failed because empty-format golden tests reused the previous output string.
2. [Run #358](https://github.com/soul7hu/WhisperDesktop/actions/runs/51081823319) passed Linux portable golden tests but failed Windows patch replay because manually edited unified hunk counts corrupted the numbered patch.

The corrected candidate `4d3bf9c89dd747fe3517e58af6d553f38f98d1c7` regenerates `patches/60-portable-segment-serializer.patch` from the Patch 59 baseline with valid hunk counts. [Run #359](https://github.com/soul7hu/WhisperDesktop/actions/runs/51082395614) is the current full validation. Patch 59/run #356 remains the latest green checkpoint.


## Patch 60 final validation — December 22, 2026

Patch 60 source candidate `4d3bf9c89dd747fe3517e58af6d553f38f98d1c7` passed [reliability run #359](https://github.com/soul7hu/WhisperDesktop/actions/runs/51082395614). Both Windows x64 and Linux ASan/UBSan passed; clean reconstruction replayed patches 01–60 and exact source parity passed. All portable golden serializer tests, DTW/ATL, DirectCompute shader generation, editor checks, native app and managed interop, both optional Vulkan CLIs and artifact uploads succeeded. The final package was downloaded and inspected; the CLI executable hashes match `engines.manifest`. Full artifact IDs, digests and nested ZIP details are in `PROJECT-HANDOFF.md` §39.

## Patch 61 — Vulkan cue serializer integration (review only)

The shared segment serializer currently serves built-in Whisper Text/timestamped Text/SRT/WebVTT. The Vulkan engines expose `VulkanCli::Cue`, now an alias of `TranscriptModel::Cue`. Audit whether those cue results should feed the shared serializer instead of relying on the CLI-produced SRT file path. Do not change the CLI command protocol, SRT parser validation, no-speech behavior, cue order/timestamps, cancellation or audio verification without exact parity tests. Keep CrispASR's format-native output and Whisper word-token/DTW SRT independent. No Patch 61 code is committed yet.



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



## Patch 62 — streaming model-cue serializer (candidate; CI pending)

The shared writer is refactored to use a cue accessor, preserving the existing `write(CueView*)` entry point while allowing `writeModel(TranscriptModel::Cue*)` to adapt one cue at a time without allocating a second O(n) vector. All format output remains in one loop. New portable tests check immediate stop on sink failure at both the BOM and a later cue. Patch 62 is committed as `e8f9c6f8bdb9edc0ea2ae69218cfafd14b11fc14`; [run #365](https://github.com/soul7hu/WhisperDesktop/actions/runs/51093776882) is pending.

Run #364 failed its portable golden-byte test because the first generated candidate doubled the backslashes in C++ CRLF string escapes. The correction commit restores the original single-backslash escape spelling; do not treat run #364 as a C++ application-build result, because the early portable gate stopped the run. Patch 61/run #363 remains the latest green checkpoint until #365 passes.


## Patch 62 — CI-validated streaming model-cue serializer

Patch 62 commit `e8f9c6f8bdb9edc0ea2ae69218cfafd14b11fc14` passed [reliability run #365](https://github.com/soul7hu/WhisperDesktop/actions/runs/51093776882). The common serializer now streams owned model cues one at a time, eliminating its temporary O(n) `std::vector<CueView>` while preserving the existing public CueView API and segment-level byte output. Windows x64 and Linux ASan/UBSan passed, both Vulkan CLIs built, and the package/source artifacts were uploaded and inspected.

## Patch 63 — built-in Whisper segment streaming adapter (CI in progress)

Patch 63 adds a templated `TranscriptSerializer::writeSegments` adapter so built-in Whisper `sSegment` values are mapped to one CueView at a time. `writeSegmentCues` no longer creates a temporary O(n) CueView vector for segment-level Text, timestamped Text, SRT or WebVTT. Word-level SRT/DTW remains on its token-aware path. No inference, VAD, audio verification or output transaction behavior is intentionally changed.

The initial Patch 63 run #366 failed only the new portable test because its BOM expectation used the wrong escape spelling. Corrected commit `d1a5443f4442f196fb0ec23f80bbef0a80b804fe` is under [run #367](https://github.com/soul7hu/WhisperDesktop/actions/runs/51099081012). Keep Patch 62 as the latest green checkpoint until run #367 passes the complete Windows/Linux reliability matrix and uploads.


## Patch 64 — serializer scratch-buffer reuse (review only; gated on Patch 63)

The current shared `TranscriptSerializer::detail::writeRange` creates a fresh `std::string line` inside the cue loop. Timestamp formatting also returns temporary strings, while `appendPadded` currently uses `std::to_string`. A narrow follow-up could reduce per-cue heap churn by:

- Moving the output line buffer outside the cue loop and clearing it for reuse.
- Replacing temporary-returning timestamp formatting with an `appendTimestamp(std::string&, ...)` helper.
- Appending unsigned decimal fields directly into the destination buffer using a small stack digit array (no per-number string allocation).
- Keeping the existing public `write(CueView*)`, `writeModel(TranscriptModel::Cue*)` and `writeSegments(sSegment*)` adapter APIs unchanged.
- Preserving BOM, CRLF, punctuation, timestamp truncation, minimum two-digit hours (uncapped above 99), cue numbering, UTF-8 bytes, sink call ordering and early-stop behavior exactly.

This is a performance/allocation-churn hypothesis, not a measured result. Do not claim a speed improvement without measurement. Add or retain golden-byte tests for all four formats, including 0/1/99/100+ hour timestamps, leading whitespace, empty cues and failing sinks. Patch 64 must not change word-level SRT/DTW or the file-write/error/cancellation contract.

Patch 64 is **not implemented**. Start only after Patch 63 passes workflow #367 completely; preserve Patch 62 as the latest green checkpoint until then.


## Patch 63 package inspection — source handoff files

The successful run #367 source wrapper (artifact `17565096954`) was inspected. The nested archive contains Patch 63 and the core project/testing/architecture handoff files, but it does not contain the separate `REVIEWS-AND-AUDITS.md` or `docs/UPSTREAM_MAINTENANCE.md`. These files are present in the repository branch; they were not copied into the clean reconstructed tree by the existing package script.

The reliability workflow's source-packaging step has now been fixed in a workflow-only `[skip ci]` commit: it copies all seven continuity files from the checked-out candidate branch into the source archive, and explicitly verifies their presence before upload. This does not change application code or numbered patch replay, and it does not alter run #367's already-uploaded artifact. The next reliability run will verify the updated packaging behavior.


## Authoritative Patch 63 checkpoint — December 22, 2026

Patch 63 (`d1a5443f4442f196fb0ec23f80bbef0a80b804fe`) passed [reliability run #367](https://github.com/soul7hu/WhisperDesktop/actions/runs/51099081012). Both Windows x64 and Linux ASan/UBSan jobs passed. Clean replay of patches 01–63 and exact source parity passed; segment streaming portable tests, DTW/ATL, DirectCompute, editor, native app/managed builds, both optional Vulkan CLIs and artifact uploads succeeded. The Windows archive was inspected; both engine CLI hashes match the manifest. See `PROJECT-HANDOFF.md` §43.

The source ZIP packager has been corrected in workflow-only commit `0c0918fc61780dfccb2d6611e5a1ea2ae7e79fbb` to include all seven continuity handoffs from the candidate branch and assert they exist. This will be checked in the next reliability run.

## Patch 64 — serializer scratch-buffer reuse (implementation candidate; run #368 pending)

The next safe optimization is to retain one output `std::string` across the `writeRange` cue loop and append timestamps and unsigned numbers directly into it rather than allocate temporary strings per field. Preserve all existing bytes, leading-whitespace rules, BOM, line endings, timestamp truncation, uncapped hours above 99, sink order and early-stop behavior. Keep the public CueView, model and Whisper segment adapters unchanged. Add golden tests for all four formats, including 0/1/99/100+ hour boundaries and failed sinks. Do not claim a speed improvement without a benchmark. Patch 64 has not been implemented.


## Patch 64 implementation checkpoint — December 22, 2026

Patch 64 is the next narrow serializer optimization after Patch 63/run #367 passed. It reuses the line buffer in `TranscriptSerializer::detail::writeRange` and appends timestamp and integer fields directly, avoiding per-cue temporary strings. Preserve all formatting bytes and sink semantics; keep the existing three writer adapters, word-level SRT/DTW and file transaction untouched. Portable golden tests cover all four formats, timestamp rollover at 99/100 hours, maximum `uint64_t` and early sink failure. Do not claim a speed improvement without measurement. Patch 63 remains the last green checkpoint until Patch 64's own run passes.


## Patch 64 — implementation and validation checkpoint

Patch 64 (`9e02868c647dde489ae6ea8580a159ff3baa31c0`) now reuses the serializer line buffer across cues and appends timestamps and unsigned numbers directly. It removes explicit per-cue string-return temporaries while preserving the public writer adapter APIs. Portable golden tests cover all four output formats, exact CRLF/BOM output, timestamp boundaries through maximum `uint64_t`, and synchronous sink early stop.

[Run #368](https://github.com/soul7hu/WhisperDesktop/actions/runs/51105471575) is in progress: Windows has passed initial portable logic and is setting up .NET; Linux has passed management-layer tests and is compiling Stage 3 tests under sanitizers. Run #367/Patch 63 remains the last green checkpoint until full run #368 succeeds. No measured performance improvement is claimed.


## Authoritative Patch 64 checkpoint — December 22, 2026

Patch 64 (`9e02868c647dde489ae6ea8580a159ff3baa31c0`) passed [reliability run #368](https://github.com/soul7hu/WhisperDesktop/actions/runs/51105471575). Both Windows x64 and Linux ASan/UBSan jobs passed. Clean replay of patches 01–64 and exact source parity passed; golden serializer boundary tests, DTW/ATL, DirectCompute, editor, native app/managed builds, both optional Vulkan CLIs and uploads succeeded. The source ZIP continuity fix was verified: all seven handoff files are present in its nested archive. The x64 package's CLI hashes match `engines.manifest`. See `PROJECT-HANDOFF.md` §46.

## Patch 65 — serializer benchmark (design only)

Measure whether Patch 64 reduces allocations and improves throughput compared with the pre-Patch64 serializer. Use a separate opt-in benchmark, prebuilt identical cue data, and a non-allocating byte/hash sink. Require byte parity; warm both paths and report repeated median/spread, throughput and allocation counts/bytes if counted portably. Do not add a timing threshold to the main reliability CI, and do not claim a performance gain without measurements. Patch 65 is not implemented.

## Implementation reconciliation — December 22, 2026

This dated audit supersedes older "next stage" labels when they describe work already present in the current branch. It records source inventory and CI evidence; it does not claim that every end-user scenario has been manually exercised.

### Confirmed implementation already present

- **Engine-adapter/dispatch layer:** the branch contains the engine manifest/planning/dispatch and process-adapter modules. Representative files include `.github/crispasr.lock.json`, `Examples/WhisperDesktop/CrispAsrCommand.h`, `Examples/WhisperDesktop/CrispAsrEngineLocator.h`, `Examples/WhisperDesktop/CrispAsrProcessAdapter.h`, `Examples/WhisperDesktop/EngineDispatcher.h`, `Examples/WhisperDesktop/EngineManifest.h`, `Examples/WhisperDesktop/TranscribeCppVulkanEngine.h`, `Examples/WhisperDesktop/VulkanEngineLocator.h`, `Examples/WhisperDesktop/VulkanEngineProcess.h`, `Examples/WhisperDesktop/WhisperCppVulkanEngine.h`, `Examples/WhisperDesktop/WindowsEngineManifest.h`, `Examples/WhisperDesktop/WindowsVulkanEngineLocator.h`, `Tools/PortableTests/EngineManifestTests.cpp`, `docs/CRISPASR_UPDATING.md`, `patches/14-crispasr-engine.patch`, `patches/15-crispasr-model-selection.patch`, `patches/16-crispasr-backend-detection.patch`, `patches/17-crispasr-thewhisper-backend.patch`, `patches/35-crispasr-adapter-dispatch.patch`, `patches/36-crispasr-command-builder.patch`, `patches/38-crispasr-settings-resolution.patch`, `patches/39-crispasr-model-restoration-guard.patch`, `patches/40-crispasr-process-result-classifier.patch`, `patches/42-crispasr-engine-locator.patch`, `patches/52-crispasr-process-adapter.patch`, `tools/update-crispasr.ps1`. Keep this as implemented backend groundwork; do not restart the adapter extraction merely because earlier roadmap text still calls it the next Stage 2 item.
- **Journal/resume groundwork:** the branch contains these job-journal/checkpoint files: `Examples/WhisperDesktop/JobJournal.h`, `Examples/WhisperDesktop/JobJournalStore.h`, `patches/49-stage3-checkpoint-restart-integration.patch`. This is implementation inventory, not proof of manual crash/restart validation on the user's Windows machine.
- **Audio verification and review:** `AudioVerify.h` produces verification/report data; `AudioReview.h` describes review items including paired A/B audio; `AudioReviewStorage.h` preserves clip files; `TranscribeDlg.cpp` integrates the report and review dialog; `Tools/PortableTests/AudioVerifyTests.h` covers verifier behavior. The A/B review surface and uncertain-span reporting are already present. Do not duplicate this feature as an unimplemented Stage 4 task.

### Patch 65 validation checkpoint

Patch 65 is the opt-in serializer benchmark and is fully validated by reliability run #370:

- Run: https://github.com/soul7hu/WhisperDesktop/actions/runs/51121714711
- Tested source commit: `8b7a52475f97b2c31783d9ba818a720f287ff198`
- Conclusion: `success`; all 2 reported jobs completed successfully.
- Windows x64 and Linux ASan/UBSan jobs both passed, including Patch 65 clean replay, source verification, and benchmark parity smoke checks.
- Patch 65 does not change application transcription, GPU inference, or production serializer behavior. Its timing output is informational; no flaky performance threshold is applied.

### Next architectural stage — user-facing engine management

The project-wide goal remains a modular application whose UI can select, configure, and control each supported engine on demand. The next stage is an evidence-led audit of the actual user-facing path:

1. Inventory the current controls/menu/settings for engine choice, model selection, language/format options, per-engine configuration, and execution status/cancellation.
2. Map each visible choice to `EngineManifest`, `EnginePlan`, and the dispatcher/adapter registry. Identify any engine that is implemented in the backend but cannot be selected or configured from the UI.
3. Implement the smallest cohesive UI integration slice, with portable tests for selection/plan resolution and a Windows build/reliability run.
4. Preserve current working paths and do not change default engine behavior without evidence and regression tests.

Do not mark the overall overhaul complete based on backend modules alone. Outstanding evidence includes manual Windows/MSVC use, real-audio review/playback, and GPU inference on the user's RTX 3050 Ti machine; hosted CI is not a substitute for those checks.

## Engine choice becomes a user-facing control — Patch 66

The existing management layer now receives a stable persisted `EngineChoice` from the transcription screen. The selector exposes built-in Whisper, automatic Vulkan, explicit classic-GGML whisper.cpp Vulkan, explicit GGUF transcribe.cpp Vulkan, and CrispASR. Automatic mode keeps the previous five-minute policy and built-in fallback. Explicit Vulkan is strict: its model format and required output capability are validated, and unsupported execution is surfaced rather than silently switching engines. Existing registry values remain the migration source when no new selection is stored. Patches 66–68 passed the complete reliability workflow #373.


## Patch 69 — per-engine Vulkan configuration boundary

The Patch 66 selector completed engine choice but did not yet expose the classic whisper.cpp CLI's existing `threads` and `device` options. Patch 69 adds a separate persisted profile (`whisperCppVulkanThreads`, `whisperCppVulkanDevice`) and a small options dialog. Values are applied to classic-GGML one-shot and chunked jobs only. A manual device index is respected; the existing automatic selection path still prefers a discrete GPU. Long-recording resume identity includes the configured device alongside threads.

This is not yet a unified settings framework. Built-in Whisper keeps its current model/Advanced GPU settings; CrispASR keeps its separate options/profile; transcribe.cpp GGUF continues to use the current batch-command defaults because no user device/thread options are wired through the current wrapper. Do not pass speculative CLI flags. Patch 69 is pending the complete reliability workflow; Patch 68/run #373 is the latest green checkpoint.


### Patch 69 validation attempt #374 — test-fixture correction

Reliability run #374 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51153068938) reached the portable management-layer tests on both Windows and Linux. The only reported test failure was the new manual-device case: the fixture contained double-escaped newline sequences, so its synthetic SRT output contained literal backslash characters and was rejected by the existing SRT validator. The command assertions for `-t 6` and `-dev 1`, the device-list callback, and the one-process manual-device path completed without separate failures. Corrected the synthetic SRT fixture to use real C++ newline escapes in both the working test source and Patch 69 replay file. No production engine code changed in this correction. A fresh workflow run is required before Patch 69 can be marked green.


## Patch 69 closeout — reliability workflow #375

Patch 69 is fully validated in [run #375](https://github.com/soul7hu/WhisperDesktop/actions/runs/51153679583). Windows x64 and Linux ASan/UBSan jobs passed; the Windows run replayed the full stack through Patch 69, verified exact source parity, built the main application/managed interop and both optional Vulkan CLIs, and uploaded both source and x64 artifacts. Hosted CI does not replace user's local GPU/audio checks.

## Patch 70 — expose transcribe.cpp GGUF runtime options

The pinned transcribe.cpp revision `fcdf11ce393741db1bf7a84c9d3b6d74c6684866` explicitly supports `--threads N` and `--device N`. Its CLI defaults are all CPU cores and automatic device selection. It normalizes `--threads 0` to one thread, so Patch 70 omits the option when the stored value is zero; it also omits `--device` when the saved device is -1.

The existing options dialog now chooses its settings profile based on the selected engine/model format. Classic-GGML and GGUF keep separate registry values. For GGUF, the command builder passes only positive thread counts and nonnegative device indexes. The existing long-recording resume profile already contains both thread and device values, so no additional journal identity field is required. Regression tests assert omission of defaults and inclusion of explicit options at both builder and adapter levels.

Patch 70 remains pending the complete reliability run. Do not mark the overall overhaul complete based on hosted CI alone; local GPU enumeration, inference and real-audio review remain release checks.


## Patch 70 closeout — GGUF configuration

Patch 70 is fully validated in [reliability workflow #376](https://github.com/soul7hu/WhisperDesktop/actions/runs/51158691925). Both Windows x64 and Linux ASan/UBSan succeeded; the main application, managed interop and both optional Vulkan CLIs built, and the source/x64 artifacts uploaded. The GGUF CLI settings are mapped to the pinned transcribe.cpp `--threads` / `--device` options with engine-specific persistence and default omission.

## Patch 71 — CrispASR options access from active transcription

CrispASR already had a full options dialog with saved backend/model/runtime settings, but its button was only available on the model-selection screen. Patch 71 adds an active-screen entry point without cloning the dialog or changing its settings keys: a small public opener is defined in `LoadModelDlg.cpp` and declared in `CrispAsrOptions.h`; both screens call it. The transcription-screen button is shown only when the selected engine is CrispASR and is included in the pending UI control set, so it is disabled during a running job. Patch 71 is pending reliability validation.


### Patch 71 replay repair — workflow #377

Reliability run #377 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51161890805) passed the Linux ASan/UBSan job and Windows portable tests, then stopped at the clean-source replay of `patches/71-crispasr-options-access.patch`. The failing hunk attempted to add `Examples/WhisperDesktop/CrispAsrOptions.h` to `patches/expected-files.txt`. The clean-build workflow copies the candidate branch's `patches/expected-files.txt` into the temporary build tree before replaying the patch stack, so the new entry is already present at that point. The hunk is therefore redundant and fails on duplicate context. Removed only that expected-files diff from Patch 71's replay file; the manifest entry remains in the branch for source parity, and the new header's add-file hunk remains in Patch 71. No production C++/resource code changed in this repair. A fresh workflow run is required.


## Patch 71 closeout — CrispASR settings access

Patch 71 is fully validated by [reliability workflow #378](https://github.com/soul7hu/WhisperDesktop/actions/runs/51163163232). The model-selection and active-transcription screens now call the same `showCrispAsrOptions` helper to open the existing CrispASR options dialog. Existing setting keys and validation remain the single source of truth. Windows clean replay/source parity, main application/interop builds, both optional Vulkan CLIs, both artifacts, and the full Linux ASan/UBSan suite passed.

## Built-in Whisper advanced settings — intentional load-time scope

The Built-in Whisper `ModelAdvancedDlg` persists GPU shader flags and the adapter name. `AppState::reloadModel()` reads these values into `Whisper::sModelSetup` only when it actually loads the model; if `model` is already non-null it returns `S_OK` without reinitializing the current model. Therefore this dialog remains on the model-selection screen, where those choices are applied as part of model loading. Do not copy it onto the active transcription screen without an explicit, safe model unload/reload interaction. The Back path already returns users to the model screen.

## Next stage — engine choice and settings isolation

The next audit is to exercise the transitions among Built-in Whisper, automatic Vulkan, explicit classic-GGML Vulkan, explicit GGUF Vulkan and CrispASR, confirming each setting profile survives engine changes and no engine reads or overwrites another engine's configuration. Keep the existing load-time boundary for Built-in Whisper. Add only concrete missing portable tests or narrow UI feedback; no additional adapter or settings framework is justified without a specific gap.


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


 
## Patch 73 closeout — reliability workflow #382

- Patch 73 is fully CI-validated. [Workflow #382](https://github.com/soul7hu/WhisperDesktop/actions/runs/51177979407) passed on repaired candidate `f9c86bf4e51d330ce4079e3e10ab4ae8b96b979d`: Windows x64 job `158064769608` and Linux ASan/UBSan job `158064768884` succeeded.
- Patch 73 adds a stateful portable regression sequence across Built-in, explicit classic GGML, explicit GGUF, CrispASR, restoration, Auto, and legacy-choice fallback. It is test-focused; no production engine or GPU path was modified in this patch.
- Windows built the app and managed interop, compiled both optional Vulkan CLI tools, collected binaries, and uploaded the source and x64 artifacts. Linux sanitizer and management suites passed.
- Artifact IDs/digests: x64 `17599091993` / `93a613e1b7fc358d67a67ce6c6568fcd9f786b30c8a4564f6c9f8674363ab263`; source `17599846836` / `576b31678fca6dbc068b035b32a36f264f8d350d27dcb208b825d7e2d05ba91b`.
- Next: audit the actual UI/registry lifecycle for engine preference writes, legacy migration, CrispASR restoration, per-engine Vulkan profile persistence, and model-screen re-entry. Add code only for a demonstrated inconsistency. Interactive Windows testing and physical GPU/audio checks remain manual release gates. Built-in DirectCompute and its load-time-only GPU controls remain protected boundaries.

 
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

- Packaging boundary: Built-in Whisper DirectCompute remains the default in-process engine; the classic whisper.cpp and transcribe.cpp Vulkan executables remain separate optional CLI engines with SHA-256 manifest entries; CrispASR remains an external optional install, not part of the standard release ZIP.

## Final package prerequisites and readme update — December 23, 2026

- Added the optional-engine Microsoft Visual C++ x64 runtime prerequisite to `Examples/WhisperDesktop/Readme.txt` in commit `38fdf074039282724da702c94b1b91ea38572bef`. The note names the Microsoft Visual C++ 2015–2022 Redistributable (x64) and links to Microsoft's official `vc_redist.x64.exe` download. This applies only to optional `whisper-cli.exe` and `transcribe-cli.exe`; the Built-in Whisper DirectCompute path is separate.
- Evidence for the prerequisite came from PE import inspection of the actual packaged binaries: the optional classic and GGUF CLIs import Microsoft C++ runtime DLLs plus `vulkan-1.dll`; the app executable and `Whisper.dll` do not import those optional CLI runtime DLLs.
- The preceding package candidate `e4724d37500a2209f66ea19707b953fd9f7a0ce7` passed both final workflows: Build Examples run #10 at `https://github.com/soul7hu/WhisperDesktop/actions/runs/51224140521` and Reliability test build #388 at `https://github.com/soul7hu/WhisperDesktop/actions/runs/51224140592`. Both workflows completed successfully; Linux ASan/UBSan completed all 14 steps.
- The release artifacts from run #10 were downloaded and inspected. `WhisperDesktop.zip` had the app, `Whisper.dll`, `Readme.txt`, the full MPL-2.0 `LICENSE`, ONNX Runtime DLLs, pinned Silero VAD model, full ONNX Runtime MIT notice, engine manifest, both optional Vulkan CLIs and their license files. `main.zip` included `main.exe`, `Whisper.dll`, `Readme.txt`, and `LICENSE`. Both optional CLI hashes matched `engines.manifest`; both ZIP checksums matched `SHA256SUMS.txt`; the app and engine version metadata remains 1.0.0.0.
- Exact artifact IDs from run #10: release-ready bundle `17617382583`, app files `17617981467`, companion main files `17618270805`. Expiry was 2027-01-22. These artifacts are the `e4724d3` candidate and do not yet include the newer runtime-prerequisite readme line.
- Commit `38fdf074039282724da702c94b1b91ea38572bef` triggers the current readme-updated verification runs: Build Examples run #11 `https://github.com/soul7hu/WhisperDesktop/actions/runs/51227195405`; Reliability test build #390 `https://github.com/soul7hu/WhisperDesktop/actions/runs/51227195422`. At the time this note was written, the release workflow had reached the isolated transcribe.cpp Vulkan build, the reliability Windows job was in the classic whisper.cpp Vulkan build, and the Linux ASan/UBSan job had passed. Await their final conclusions and use only their artifacts for the final downloadable package.
- No public tag or release was created. The existing public `v1.0.0` release and `master` were left untouched; `master` remains `b90dbff945b284460d75eb6087b29cd55e5d868c`.
- Final acceptance still includes: install the exact newest packaged ZIP on Windows, confirm both optional CLI folders are found, and verify any real inference/audio/GPU behavior. Hosted CI validates builds/package integrity; it does not prove real RTX 3050 Ti inference or real audio quality.

- Packaging responsibility now explicitly includes optional CLI runtime requirements. This deployment note does not change the in-process Built-in DirectCompute engine, engine dispatcher, saved settings, or transcript/output management.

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

- The standard release bundle has three first-class Whisper paths: Built-in DirectCompute, classic whisper.cpp Vulkan and transcribe.cpp GGUF Vulkan. CrispASR remains a non-bundled legacy external compatibility path. No other engine executable or model weights are shipped.


## Current overhaul roadmap reconciliation — December 23, 2026

This status supersedes earlier dated "Next stage" / "pending" notes when they conflict. The core reliability and engine-management foundations are implemented, but the complete product roadmap is **not finished**.

### Stage status

- **Stage 0 — file/output and preference safety: implemented.** Per-job output staging and ownership, typed Completed/Stopped/Failed outcomes, cancellation-safe publication, audit-sidecar publication, replacement protection, CrispASR preference isolation and opt-in fresh-install model downloads are present.
- **Stage 1 — verification and retry quality guards: implemented.** Transcript pre-scan avoids unnecessary second PCM loads; repeat detection does not treat genuine repeated speech/lyrics as proof of hallucination; retry exhaustion and uncertain intervals are surfaced; verification/review status is represented in review data.
- **Stage 2 — WTL-free management foundation: implemented and hosted-CI validated.** Job coordination/cancellation/progress, engine planning/dispatch, built-in/classic-Vulkan/GGUF-Vulkan/CrispASR execution paths, settings migration and isolated profiles, model/process helpers, and portable contract tests are present. Do not restart adapter extraction wholesale; add boundaries only for a demonstrated coupling or failure.
- **Stage 3 — chunking, journal and resume: implementation and test foundation complete.** Timeline-preserving chunk plans, deduplication, checkpoint hashes, job journal/workspace leases, resume/recompute behavior, and Windows integration tests with injected process results exist. A real long-recording/restart test with actual installed engines and physical GPU is not proved by hosted CI. Earlier Windows interactive testing was reported complete by the user, but no detailed evidence was attached.
- **Stage 4 — user-facing engine controls and result/review: core functionality implemented.** The active transcription screen offers three first-class bundled Whisper engines: Built-in DirectCompute, classic-GGML whisper.cpp Vulkan, and GGUF transcribe.cpp Vulkan; Auto Vulkan is a policy across the two CLI engines. Each engine has independent persisted settings and readiness feedback. CrispASR remains only as legacy external compatibility and is excluded from the standard bundle. Model-screen precedence, progress/results, output-conflict choices, A/B review, uncertain-span surface and RTL-aware editor are integrated.

### Work still on the roadmap

1. **Engine readiness before job launch — core preflight implemented (Patch 75, fully CI-validated).** The dialog now checks loaded model, supported format, output constraints, exact optional CLI availability and packaged SHA-256 integrity before job creation for explicit Vulkan choices; Auto Vulkan exposes its conditional candidate and runtime selection continues in the worker. Actual physical Vulkan device/GPU backend readiness and real audio inference remain device-acceptance checks, not guarantees made by static preflight.
2. **Model manager — catalogue and secure installer foundation implemented (Patches 76–77); UI/lifecycle still open.** The app now has a pinned/licensed seven-model GGML catalogue, size/format/SHA-256 verification, cancellable HTTPS download into a sibling temporary file and atomic no-overwrite publication under LocalAppData. Remaining: installed inventory UI, explicit Download/Cancel/Use flows, safe managed-only removal/update, import/verification of local files and licence/source presentation. Preserve all manual model paths and never download silently.
3. **Multi-job queue — not implemented.** Add queue ownership/state on top of the stable JobCoordinator: per-job IDs, independent cancellation/progress, sequential execution initially, output collision protection, and recovery after interruption. Do not create a second orchestration path.
4. **Drag-and-drop — not implemented.** Accept supported media files into the same validated queue/job path; define duplicate, unsupported-file and output-destination behavior.
5. **Headless jobs — not implemented.** Add a non-WTL entry point/CLI over the same settings, EnginePlanner, adapters, JobCoordinator and output transactions. Define machine-readable progress/result/error and exit-code contracts; do not fork transcription logic.
6. **Performance follow-up — optional, evidence-gated.** `VulkanChunkRunner` starts a CLI per chunk, reloading the model each time; a resident-process runner may reduce startup cost but must preserve checkpoint isolation and cancellation. Patch 65's benchmark is a parity/measurement tool, not proof that production serialization was optimized. Make changes only after measured need and output parity.
7. **Final package acceptance — still open.** Reliability/release CI and ZIP/hash inspection pass, but the exact newest packaged ZIP still needs installation/smoke testing on Windows. The earlier interactive engine/GPU/audio validation remains user-reported, not independently evidenced in this repository.

### Recommended implementation order

1. Finish the engine-readiness/preflight UX audit and portable tests for every engine/model/output combination.
2. Implement the model manager's catalogue, safe download/install and integrity contract.
3. Implement a sequential multi-job queue, then drag-and-drop intake on that queue.
4. Add the headless front end over the exact same job/engine contracts.
5. Run clean replay, source parity, Windows/MSVC, Linux ASan/UBSan, packaging tests and real Windows engine/GPU/audio acceptance for each meaningful stage.

### Current CI closeout

- Reliability workflow [#393](https://github.com/soul7hu/WhisperDesktop/actions/runs/51300028584) passed: Windows job `158472461815` (28/28 steps) and Linux ASan/UBSan job `158472461066` (14/14 steps). Artifacts: x64 `17650940291` (39,514,854 bytes; SHA-256 `61c280d89342113f27fccb1ac003216831434a2ac222b819876e232221318212`); source `17648998762` (14,085,400 bytes; SHA-256 `46893c9374f52d71b07a0c0c90659f4dc8c1861aea120647dcdb31bd034b3b18`).
- Release workflow [#15](https://github.com/soul7hu/WhisperDesktop/actions/runs/51300028578) passed all 20 steps on the documentation-only handoff revision. Release bundle `17649728053` (39,660,158 bytes; SHA-256 `cc5b04730c8684e99621ab641b12228dbdcb7ff96927eff358f11215e1475a12`); separate app `17648339815` (39,515,585 bytes) and main `17649846608` (502,158 bytes).
- These were documentation-only reruns of the product candidate already validated in #391/#13; no product-source change was introduced. Their green status confirms the handoff revision did not disturb the build. No tag, merge to `master`, or public release was performed.

**Do not mark the overall architecture overhaul complete.** The remaining product items above are planned work, not release blockers for the currently built package. The package install check is a separate release-acceptance gate.


## December 23, 2026 — engine-readiness preflight candidate (Patch 75; CI pending)

- Added a persistent readiness line below the engine selector, using the existing `EnginePlanner` rather than creating a parallel selection policy.
- The preflight checks the loaded Whisper model, selected output requirements, word-level timestamp restriction, GGML/GGUF compatibility, the matching optional Vulkan executable and its packaged SHA-256 manifest, and CrispASR executable presence.
- Explicit classic/GGUF Vulkan requests are now rejected on the dialog thread before a job is created when the planner reports a strict incompatibility or missing/unverified engine.
- Auto Vulkan is shown as a conditional candidate: media duration remains authoritative in the job worker; Vulkan is eligible only at five minutes or longer, and built-in Whisper remains the normal fallback.
- The UI states clearly that actual Vulkan device/runtime support and CrispASR model/backend support are checked at launch; the preflight does not claim to prove GPU availability.
- Executable integrity checks are cached while the user edits input/output fields and refreshed when the selected explicit Vulkan engine is about to launch.
- Added portable regression coverage for additional GGUF and Auto-planner missing-model, missing-tool, format, output and word-timestamp outcomes.
- Patch 75 is appended after patch 74 in the clean-source replay workflow. Full Windows/MSVC and Linux ASan/UBSan validation is pending; no physical-GPU or real-audio result is implied.


### Patch 75 replay correction — December 23, 2026

- Reliability workflow #394 (51306980922) passed the full Linux ASan/UBSan job, including the expanded management-layer preflight matrix.
- Its Windows job passed the portable regression suite and tool setup, then stopped at the clean-source replay of Patch 75: the second TranscribeDlg.cpp hunk could not be matched after the preceding helper insertion. No Windows application compilation was reached, so this was a patch-replay failure, not a confirmed product compile failure.
- Corrected patches/75-engine-readiness-preflight.patch by merging the helper insertion and the adjacent control-refresh edit into one contiguous hunk. The remaining Patch 75 hunks and source changes are preserved. A new full reliability run is required before this item can be marked validated.


## Patch 75 closeout — engine readiness preflight (December 23, 2026)

- Patch 75 corrected source candidate: `1243e06fb9e2f8a832e846900ee17e7e30f01058`.
- Reliability workflow [#395](https://github.com/soul7hu/WhisperDesktop/actions/runs/51307923041) completed successfully. Windows job `158499286604` passed all 28 steps; Linux ASan/UBSan job `158499287220` passed all 14 steps.
- The Windows run replayed patches 01–75 from the pinned clean baseline, passed exact source parity, the portable/DTW/ATL/DirectCompute/editor suites, application and interop builds, both optional Vulkan CLI builds, and uploaded both source and x64 artifacts.
- Build Examples workflow [#17](https://github.com/soul7hu/WhisperDesktop/actions/runs/51307923026) also completed successfully (20 steps), including the app, both optional Vulkan CLI builds, package verification and release-ready artifact upload.
- Patch 75 is now fully hosted-CI validated. Real Windows UI behavior, the physical GPU runtime, and representative real-audio inference remain separate device acceptance checks.

## Patch 76 — checksum-pinned model catalogue contract (implementation candidate)

- Added `Examples/WhisperDesktop/ModelCatalogue.h`, a WTL-free C++17 metadata and integrity contract. The first catalogue contains seven Whisper GGML entries: Tiny English-only, Base, Base Q5_1, Small, Small Q8_0, Medium, and Medium Q5_0.
- Every source URL is pinned to Hugging Face repository revision `0b364b566045a405be7225ee1e415a073e04da77`; entries include stable IDs, source attribution, MIT licence metadata, SHA-256, expected file-format magic and conservative file-size bounds.
- The portable validation rejects unsafe filenames, mutable/unapproved download URLs, changed revisions or licence metadata, malformed digests, duplicate catalogue identities, truncated/oversized files, wrong model format and mismatched SHA-256. Managed filenames include a digest prefix to avoid overwriting unrelated model versions.
- Added management-layer regression tests and Visual Studio project/filter registration. The clean reliability workflow now applies `patches/76-managed-model-catalogue.patch` after Patch 75.
- Scope boundary: this is catalogue metadata and a portable verification contract only. It does not download, install, remove or change the selected model yet. Existing manual GGUF/Persian-tuned model paths remain outside the starter catalogue; CrispASR keeps its current separate opt-in download settings.
- Next Model Manager increments: safe cancellable download to a sibling temporary file, full SHA-256 and GGML/GGUF validation, atomic first-install publication, managed inventory/removal that never touches manually selected paths or the active model, and a Windows UI to inspect/use/import managed models. Do not start that lifecycle wiring until this patch passes clean replay, source parity, Windows/MSVC and Linux ASan/UBSan.


## Bundled engine and model policy — December 23, 2026

- The standard application bundle has exactly three first-class Whisper engine paths: (1) built-in Whisper DirectCompute/in-process, (2) classic whisper.cpp Vulkan for GGML, and (3) transcribe.cpp Vulkan for GGUF. All three are peer choices in the same application workflow, with their own readiness/engine settings and shared job, cancellation, verification and output-safety contracts. Auto Vulkan is a selection policy over the two CLI engines, not a fourth engine.
- The package must not contain CrispASR, any other third-party engine executable, or Whisper transcription model weights (.bin/.gguf). **Exception: the pinned Silero VAD .onnx model is a required bundled base-app asset**, placed beside WhisperDesktop.exe as `silero_vad.onnx`. It supports the existing VAD feature; it is not a transcription model and not a fourth engine. CrispASR code/settings remain temporarily as a legacy external compatibility path, but no CrispASR executable/model is redistributed.
- ONNX Runtime DLLs and the pinned Silero VAD model ship together so the base application includes the complete VAD dependency. VAD remains user-toggleable; existing startup discovery auto-selects the bundled model, while users may still browse to a compatible local alternative. Whisper transcription weights remain separately selected or explicitly installed through Model Manager. No Whisper weights are downloaded silently at app runtime.
- Release/test packaging must include exactly one approved ONNX model at the app root (`silero_vad.onnx`), verify it against the SHA-256 pin in `.github/upstream-sources.json`, and reject every other .onnx file as well as all .bin/.gguf model weights, CrispASR executables and unapproved engine executables. The only optional engine executables allowed are `vulkan/whisper-cli.exe` and `gguf-vulkan/transcribe-cli.exe`.
- Patch 77 introduces a WTL-free content-length policy, a Windows WinHTTP downloader restricted to immutable Whisper catalogue entries, a unique sibling .part file, cancellation/progress checkpoints, size/magic/full-SHA validation and no-overwrite atomic publication under %LOCALAPPDATA%\WhisperDesktop\Models. It does not trigger a Whisper-weight download by itself; the UI integration remains the next increment.


## Patch 77 — final validation of the then-current no-model package (December 23, 2026)

- Reliability workflow #400 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51388296406) completed successfully against `b976b89643d40c4f862dfa7aa1a48a3fbd980f25`: Windows job `158775900762` passed 28/28 steps and Linux ASan/UBSan job `158775900096` passed 14/14 steps. Clean replay of patches 01–77, exact source parity, download-policy tests, native app/interop, DirectCompute shaders and both optional Vulkan CLIs passed.
- Reliability artifacts: `WhisperDesktop-test-x64` ID `17687162129`, 37,572,547 bytes, SHA-256 `0b921dbfc3e478adef4c8246d717e24937199471c3ab6e5035ae2c75d0fdfaa7`; `WhisperDesktop-test-source` ID `17688380471`, 14,127,702 bytes, SHA-256 `b4f591ab2e61f35d5e2caba4b6176d52aed4d66037708dcbc86c4f105da3931f`.
- Build Examples #22 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51388296265) passed all 20 steps: application, both optional Vulkan CLI builds, package collection, strict ZIP assertions and upload. Release bundle ID `17687236034`, 37,725,594 bytes, SHA-256 `7568bed284372acc5d43c3c8d94d54d84a3aaf95bc686a75dcf1665f63071bb3`; app artifact ID `17687287171`, 37,572,573 bytes; companion main artifact ID `17687905629`, 502,155 bytes. Artifacts expire 2027-01-22.
- Downloaded and inspected the exact release bundle artifact `17687236034`. The outer ZIP digest is `7568bed284372acc5d43c3c8d94d54d84a3aaf95bc686a75dcf1665f63071bb3`. Its `SHA256SUMS.txt` values match the extracted inner ZIPs: `WhisperDesktop.zip` `3994c836bad22ea8fbb4b3c522a026d323768340f9c13f3c90680289a8420074`; `main.zip` `4d3c33468eadcb84fb2266850e0b1766ebc8cda5da7f75466c0f1523746f18ba`.
- The extracted app archive contains exactly three executable files: `WhisperDesktop.exe`, `vulkan/whisper-cli.exe`, and `gguf-vulkan/transcribe-cli.exe`. No `.bin`, `.gguf`, or `.onnx` model files and no CrispASR executable are present. `engines.manifest` contains only the two optional Vulkan paths and both listed SHA-256 values were independently recomputed against the actual executables and matched.
- ONNX Runtime DLLs remain runtime libraries; no VAD model is bundled. The README explains that optional VAD requires a compatible local ONNX model, and that Whisper model weights must be selected locally or installed explicitly via the future UI.
- The package therefore conforms to the three-engine/no-model bundle rule. Real Windows install/run, physical-GPU inference and representative-audio quality checks remain separate acceptance work; hosted CI and archive inspection do not substitute for them.
- No merge, tag or public release was performed; `master` and the existing public release remain unchanged.



## Silero VAD base-app asset correction — December 23, 2026

- Product decision confirmed by the user: bundle the pinned Silero VAD model because it is required as part of WhisperDesktop's base application work. This is an explicit exception to the earlier no-model package rule.
- Bundle `silero_vad.onnx` at the root of the WhisperDesktop application folder, beside `WhisperDesktop.exe`. `TranscribeDlg::onInitDialog` already searches that exact location when no custom VAD model path is saved, so no new model path convention or user download flow is needed.
- The VAD checkbox remains independently user-controlled; bundling the asset does not silently enable VAD for every transcription.
- Use the existing exact Silero v6.2.1 source pin and SHA-256 in `.github/upstream-sources.json`. Both release and reliability packaging download from the pinned tag, verify the SHA-256, copy the file to the app root, and assert that this is the only permitted `.onnx` asset.
- Keep Whisper transcription model weights (.bin/.gguf) out of the app package and continue to provision them only through explicit Model Manager actions or user-selected local files. The three first-class bundled transcription engines remain unchanged: built-in DirectCompute Whisper, classic whisper.cpp Vulkan/GGML, and transcribe.cpp Vulkan/GGUF. CrispASR remains external legacy compatibility only.
- `THIRD_PARTY_NOTICES.md` already carries Silero's MIT notice; retain it in the package. Update package documentation and CI assertions to distinguish the required Silero support model from downloadable transcription weights.
- The earlier Patch 77 no-`.onnx` artifact inspection remains a valid historical observation for that exact artifact, but it is no longer the desired package policy. A fresh release/reliability run must validate the corrected bundle before it is treated as accepted.


## Local compute backends and CUDA runtime import — user decision, December 23, 2026

- Product direction confirmed by the user: the UI must expose locally available compute/runtime options so a user can reuse acceleration software already installed for other local AI projects. CUDA is explicitly in scope; the user has CUDA 12.4 locally and wants to point WhisperDesktop at that folder.
- When the user selects a CUDA Toolkit/runtime folder, provide a scan action that inspects the selected folder and relevant subdirectories for CUDA-related DLLs. Inventory candidate DLL names, file versions, PE architecture, and locations; resolve the dependency set required by the selected CUDA-capable engine; and report which components were found, missing, incompatible, or ambiguous. Do not blindly load every DLL found in the folder.
- Treat a selected folder as a discovery root, not proof that CUDA is usable. Validate NVIDIA hardware/driver, 64-bit architecture, CUDA runtime compatibility, the engine build's actual CUDA support, and all required dependent DLLs before marking CUDA ready. Toolkit compiler/development components are not automatically runtime dependencies. Avoid changing global PATH or system-wide DLL search configuration; use a controlled per-process DLL search/load strategy and show the resolved paths.
- Support automatic detection plus manual folder selection/import. Persist the chosen root and resolved runtime profile per engine (or per compatible engine profile), independently from model and engine selection. Re-scan when the path changes or a dependency changes; expose a clear readiness state and diagnostic explanation.
- CUDA is a compute backend/runtime capability, not a fourth transcription engine. Preserve exactly three first-class bundled transcription engines: built-in Whisper DirectCompute, classic whisper.cpp Vulkan/GGML, and transcribe.cpp Vulkan/GGUF. Each engine declares its supported backends; do not offer CUDA for an engine binary that was not built to use it. Existing DirectCompute/Vulkan paths must remain intact.
- Backend policy should support Auto and explicit user selection among only compatible/ready backends. Auto must be deterministic and explain its choice. If an explicitly selected backend fails, do not silently claim acceleration or silently switch to CPU; show the failure and require/offer an explicit fallback decision. Record actual engine, backend, runtime version and fallback reason in job results/logs.
- Benchmark CUDA against Vulkan/DirectCompute on the same hardware, model, audio and settings before changing defaults or claiming a speed advantage. User's report of higher tokens/second in another local AI project motivates investigation but is not evidence of Whisper speedup.
- Implementation order: (1) audit current engine build configurations and available CUDA-capable Whisper backend candidates; (2) define a portable backend capability/readiness contract and tests; (3) implement Windows CUDA folder scanner/runtime resolver and safe loader; (4) add per-engine UI/settings; (5) add a genuinely CUDA-enabled compatible engine build only where justified; (6) benchmark and run real-device acceptance. Do not compromise or replace the working DirectCompute/Vulkan implementations during discovery.
- This is a new confirmed product requirement, not an implemented feature. No CUDA scanner, CUDA-enabled engine, UI or CUDA runtime loading is claimed to exist yet.


## CUDA feasibility audit — December 23, 2026 (source review only)

### Engine/backend capability findings

| First-class engine | Current implementation/build | CUDA finding for Windows | Decision |
|---|---|---|---|
| Built-in Whisper | In-process DirectCompute implementation under `Whisper/ML` and `Whisper/D3D`; `Whisper/ML/Device.cpp` creates the existing Direct3D compute device and shaders. | No CUDA backend or CUDA build option exists in this engine. Adding CUDA here would require a separate inference implementation/backend, not merely pointing at a toolkit folder. | Keep DirectCompute unchanged. Do not expose CUDA for Built-in Whisper in this stage. |
| Classic whisper.cpp (GGML) | Pinned upstream `ggml-org/whisper.cpp` v1.9.6, commit `96ec4d9823e9d0211944172da35f9f29134af990`. Current workflow builds only `GGML_VULKAN=ON`; app locator expects `vulkan/whisper-cli.exe`. | **Strong Windows CUDA candidate.** The pinned whisper.cpp CMake maps CUDA to `GGML_CUDA`; ggml's CUDA CMake calls `find_package(CUDAToolkit)`, enables CUDA language and has MSVC-specific Windows link handling. The pinned README documents `cmake -B build -DGGML_CUDA=1`; its build system explicitly supports Windows/MSVC. | First engine to prototype as a separate CUDA-enabled build of the same whisper.cpp engine. Keep the existing Vulkan executable and package intact. |
| transcribe.cpp (GGUF) | Pinned upstream `handy-computer/transcribe.cpp`, commit `fcdf11ce393741db1bf7a84c9d3b6d74c6684866`. Current workflow builds `TRANSCRIBE_VULKAN=ON`; app locator expects `gguf-vulkan/transcribe-cli.exe`. | **Not currently an approved Windows CUDA path.** The pinned CMake exposes `TRANSCRIBE_CUDA` and maps it to `GGML_CUDA`, but labels the option “Linux + nvcc”; the README documents CUDA for Linux, while its Windows build guide documents CPU and Vulkan only. The vendored ggml CUDA backend has MSVC-aware code, but that alone does not establish that transcribe.cpp's complete CUDA configuration is supported/tested on Windows. | Keep GGUF Vulkan as-is. Revisit only with a dedicated Windows CUDA proof build and upstream-supported toolchain evidence; do not show CUDA as ready in the Windows UI yet. |

### CUDA 12.4 / RTX 3050 Ti implications

- The pinned whisper.cpp ggml CUDA CMake recognizes architecture 86 as the RTX 3000/Ampere family and lists it as supported from CUDA 11.1. CUDA 12.4 is therefore a plausible toolkit for a targeted `CMAKE_CUDA_ARCHITECTURES=86` prototype. This is a source-level compatibility assessment, not a local compile or inference result.
- The pinned ggml CUDA CMake has an explicit Windows/MSVC link path. For Windows it links `CUDA::cudart_static`, `CUDA::cublas`, and `CUDA::cublasLt`; therefore do not assume that pointing to a CUDA folder means every runtime DLL is unnecessary. The CUDA runtime itself is statically linked in that path, while cuBLAS/cuBLASLt are dynamic dependencies. The final required DLL set must be derived from the actual built executable and its transitive PE imports, not guessed from a generic list.
- The NVIDIA kernel driver interface (for example `nvcuda.dll`) is driver-provided and must not be copied from the Toolkit or bundled as an app dependency. Driver presence/version and runtime compatibility are separate readiness checks.
- Current CI workflows build the classic CLI with `GGML_VULKAN=ON` and the GGUF CLI with `TRANSCRIBE_VULKAN=ON`; neither currently builds a CUDA variant. Existing packaged engine paths, SHA-256 manifest entries, and runtime locator are Vulkan-specific. A CUDA binary must be a separate backend variant for the same engine, not a fourth engine and not a replacement for the known-working Vulkan build.

### Architecture consequences and next implementation step

1. Keep engine identity separate from compute backend. The product still has exactly three first-class transcription engines; CUDA/Vulkan/DirectCompute are compatible backend capabilities, not additional engines.
2. Add a portable capability/readiness contract first: engine identity, supported backend set, requested backend, build capability, model/input compatibility, runtime requirements, readiness result, and explicit fallback reason. Add deterministic portable tests before changing Windows UI or process launch.
3. For classic whisper.cpp, prototype a second pinned Windows build with `GGML_CUDA=ON` and `CMAKE_CUDA_ARCHITECTURES=86`, using the installed CUDA 12.4 toolkit and MSVC. Keep the Vulkan build as a separate output. Validate CLI smoke, GPU enumeration, actual CUDA execution, model compatibility, package imports and manifest hashes.
4. Runtime discovery must inspect a user-selected root and relevant subdirectories, identify DLL versions/architecture and recursively resolve the dependencies of the selected CUDA CLI. Do not load every DLL. For an external CLI, prefer a child-process-only environment/DLL search configuration rather than mutating global PATH or loading CUDA into the GUI process. `ExternalProcessRunner.h` currently passes a null environment to `CreateProcessW`, so a narrowly scoped child-environment extension will be needed if the selected runtime directory is not already discoverable.
5. The current engine locator uses fixed Vulkan paths (`vulkan/whisper-cli.exe` and `gguf-vulkan/transcribe-cli.exe`). A backend-aware locator/manifest must select and verify the correct executable without weakening existing SHA-256 checks.
6. Do not change defaults or claim CUDA is faster until CUDA and Vulkan are benchmarked on the same RTX 3050 Ti, model, audio and settings. The existing DirectCompute and Vulkan paths remain protected.

### Evidence and limits

- Local source: `Whisper/ML/Device.cpp`, `Whisper/ML/MlContext.cpp`, `Examples/WhisperDesktop/VulkanCli.h`, `VulkanEngineLocator.h`, `WindowsVulkanEngineLocator.h`, `ExternalProcessRunner.h`, `.github/workflows/build.yml`, `.github/workflows/reliability-test.yml`, and `.github/upstream-sources.json`.
- Pinned upstream references: [whisper.cpp v1.9.6 CMake](https://github.com/ggml-org/whisper.cpp/blob/96ec4d9823e9d0211944172da35f9f29134af990/CMakeLists.txt), [ggml CUDA backend CMake](https://github.com/ggml-org/whisper.cpp/blob/96ec4d9823e9d0211944172da35f9f29134af990/ggml/src/ggml-cuda/CMakeLists.txt), [whisper.cpp CUDA build instructions](https://github.com/ggml-org/whisper.cpp/blob/96ec4d9823e9d0211944172da35f9f29134af990/README.md), [transcribe.cpp CMake](https://github.com/handy-computer/transcribe.cpp/blob/fcdf11ce393741db1bf7a84c9d3b6d74c6684866/CMakeLists.txt), and [transcribe.cpp Windows build guide](https://github.com/handy-computer/transcribe.cpp/blob/fcdf11ce393741db1bf7a84c9d3b6d74c6684866/docs/build-windows.md).
- This was a source/configuration audit only. No CUDA build, DLL scan, runtime load, GPU inference, or benchmark was performed. No CUDA feature is implemented or CI-validated by this audit.


## Portable engine/backend capability contract — Patch 79

- Added WTL-free `EngineBackend.h` as a source-of-truth capability/readiness contract, separate from the existing persisted engine-choice values and current Vulkan-specific dispatch. This is a first contract/test slice; it does not yet change the UI, engine execution, runtime loading, defaults or fallback behavior.
- The matrix represents exactly three first-class engines: Built-in Whisper supports its published Windows DirectCompute implementation; classic whisper.cpp supports CPU/Vulkan/CUDA; transcribe.cpp supports CPU/Vulkan on Windows, with CUDA recorded as Linux-only according to the pinned source documentation. CrispASR remains excluded from the bundled-engine matrix.
- Readiness distinguishes unsupported pair, missing built binary, incompatible model, missing backend runtime, missing driver and missing device. CPU readiness does not require GPU runtime/driver/device. Evaluation never selects another backend or silently falls back.
- Portable management tests cover the matrix and each readiness failure. Next: connect actual per-binary build capability and runtime probe results to this contract, then implement the Windows CUDA runtime scanner and a separate classic whisper.cpp CUDA build. Existing Vulkan and Built-in DirectCompute execution remain unchanged.
- Patch 79 CI status is pending until the clean numbered-patch replay, source parity, Windows/MSVC and Linux sanitizer jobs complete.


## Patch 79 — CI closeout and CUDA integration boundary review (December 23, 2026)

- Patch 79 commit: `677befe61d0b3ef09c57d39c3468767e7b8c1ea8`. Reliability workflow [#416](https://github.com/soul7hu/WhisperDesktop/actions/runs/51430508786) passed: Windows x64 29/29 steps and Linux ASan/UBSan 14/14. Build Examples [#38](https://github.com/soul7hu/WhisperDesktop/actions/runs/51430508704) completed successfully with 20 successful steps and one conditional step skipped. Branch HEAD was confirmed at the Patch 79 commit before this documentation update.
- Clean numbered-patch replay and exact source parity passed in Reliability #416; the Windows application/examples build and Linux sanitizer tests passed. This validates the portable capability contract, not CUDA execution.
- CUDA implementation boundary review: current classic whisper.cpp integration is not a generic process backend. `VulkanCli.h`, `VulkanProcessOutput.h`, `VulkanEngineProcess.h`, `VulkanChunkRunner.h`, and `WindowsVulkanEngineLocator.h` contain Vulkan-specific command construction, output parsing, device selection/retry, executable location and chunk execution assumptions. CUDA emits different device/log diagnostics; simply substituting a CUDA executable would misreport readiness/progress and could mishandle device selection.
- The current chunk journal identity is Vulkan-oriented. Before sharing resume infrastructure with CUDA, include engine family, compute backend, executable identity/hash and backend profile in checkpoint identity; never reuse Vulkan chunks as CUDA checkpoints or vice versa.
- `ExternalProcessRunner.h` currently starts child processes with a null environment pointer. A selected CUDA runtime directory must be made available only to the selected child process through a controlled environment/DLL-search strategy. Do not modify global PATH and do not load arbitrary CUDA DLLs into the GUI process.
- The engine locator and package manifest currently identify Vulkan binaries at fixed paths. Add a backend-aware manifest/locator mapping while preserving SHA-256 verification and keeping the Vulkan executable/package path unchanged.
- Next implementation slice: introduce a portable explicit engine-choice-to-(engine family, compute backend) mapping and backend-aware executable identity. Preserve legacy persisted engine choice values; keep Auto Vulkan policy distinct from compute-backend Auto. Add deterministic tests for unsupported choices and explicit-backend failure without silent fallback. Then build a separate pinned classic whisper.cpp CUDA CLI and derive its runtime dependency closure from the actual PE imports.
- No CUDA scanner, CUDA executable, CUDA UI, CUDA runtime loader, real-device inference or benchmark is implemented by Patch 79 or this review. Keep transcribe.cpp Windows CUDA deferred; preserve Built-in DirectCompute and both Vulkan paths.


## Patch 80 — engine/backend selection mapping (CI pending)

- Added a WTL-free mapping layer between existing concrete engine choices and the Patch 79 engine-family/compute-backend contract.
- Built-in Whisper maps to DirectCompute; classic whisper.cpp maps to Vulkan; transcribe.cpp maps to Vulkan. CrispASR is explicitly external and outside the three-engine bundled contract.
- AutoVulkan remains an engine-planning policy, not a backend. Legacy choices require existing settings resolution. Backend Automatic remains unresolved for a separate readiness-aware policy. Explicit unsupported requests return UnsupportedBackend and never fall back.
- Persisted EngineChoice values are unchanged. This mapping is not wired into UI, dispatch, runtime probes or process launch. Patch 80 CI is pending.


## Patch 80 validation correction — December 23, 2026

Patch 80 remains a candidate only. Reliability #419 failed during Windows clean patch replay because the final hunk's declared line counts were one too high on both sides; Linux ASan/UBSan passed 14/14, but Windows source parity/build were not reached. The corrected final hunk is `@@ -196,2 +196,3 @@`. Require a programmatic full-hunk count audit and a fresh green replay/build before connecting this mapping layer to readiness policy or UI/dispatch. Build Examples #41 was still running at the recorded checkpoint.


## Patch 80 replay-boundary correction — December 23, 2026

Patch 80's third replay attempt passed diff syntax and applied Patch 79, but its own clean apply check failed in the portable test file, expected-files manifest and reliability workflow. The manifest/workflow are branch-side replay harness inputs and must not be included as numbered product-source patch hunks against the pinned-master worktree. The mapping test is now anchored to main() and Patch 79's test registration rather than a fragile line/context location. Programmatic hunk counts pass; full CI replay and Windows compilation remain pending.


## Patch 80 replay-context correction — December 23, 2026

Reliability #421 showed that Patch 80's test insertion hunk had internally consistent line counts but invalid semantic context: existing `main()` lines were encoded as additions. The patch is corrected to preserve the three existing lines as context and add only the mapping-test invocation. Patch 80 remains pending full clean replay, source parity, Windows/MSVC and Linux sanitizer validation. Do not start Patch 81 until validated.


## Patch 80 pre-change hunk coordinate correction — December 23, 2026

Reliability #422 confirmed Patch 80 still failed while applying its test-file hunk. The line anchor had been copied from the post-change branch tree: the mapping test itself adds 40 lines before `main()`, so the clean tree after Patch 79 has `main()` at line 545 rather than 585. Corrected the unified-diff hunk coordinate to 545; no C++ logic changed. Patch 80 remains pending full clean replay, source parity, Windows/MSVC and Linux sanitizer validation. Do not begin Patch 81 until validated.


## Patch 80 sixth replay failure — paired hunk-coordinate correction (December 23, 2026)

Reliability #423 applied Patches 01–79, passed Linux ASan/UBSan 14/14, then failed at Patch 80's ManagementLayerTests.cpp:545 hunk. The old-side line anchor was correct, but the patch had first inserted one include line at the top of the same file. Unified-diff coordinates on the new side therefore had to advance by one. Corrected @@ -545,3 +545,44 @@ to @@ -545,3 +546,44 @@. This changes patch coordinates only, not C++ logic. Patch 80 remains pending full replay/parity/MSVC/Linux validation; Build Examples #45 must be checked separately. Do not start Patch 81 yet.


## Patch 80 seventh replay failure — corrected post-Patch-79 coordinates (December 23, 2026)

Reliability #427 applied Patches 01–79 and passed the Windows portable tests plus Linux ASan/UBSan, but Patch 80 still failed at `ManagementLayerTests.cpp:545`. The prior paired-coordinate diagnosis was incomplete: the final tree's `main()` is at line 585; Patch 80 contributes 40 lines before `main()` for its new test and one line at the top for its include. Removing both Patch 80 changes places `main()` at line 544 in the post-Patch-79 target tree. The new-side coordinate is 545 after the include insertion. Corrected the hunk to `@@ -544,3 +545,44 @@`. No C++ logic changed. Require fresh full replay/parity/MSVC/Linux validation and Build Examples success. Do not start Patch 81.


## Patch 80 eighth replay failure — exact source-tree anchor (December 23, 2026)

Reliability #431 applied Patches 01–79, passed Windows portable tests and Linux ASan/UBSan, then failed Patch 80 at `ManagementLayerTests.cpp:544`. Earlier line calculations were unreliable because they were inferred from the final branch file. The exact post-Patch-79 implementation tree at commit `677befe61d0b3ef09c57d39c3468767e7b8c1ea8` was fetched and inspected: its `main()` begins at line 546. Patch 80's earlier include insertion adds one line on the new side, so the correct paired hunk is `@@ -546,3 +547,44 @@`. Updated the patch in commit `ddd444ae4c00428224ca33326d98794b9a1c9040`. No C++ logic changed. Patch 80 remains pending fresh replay/parity/MSVC/Linux validation and independent Build Examples success. Patch 81 remains blocked.


## Patch 80 ninth replay failure — test coverage made anchor-independent (December 23, 2026)

Reliability #435 again failed Patch 80 at the test insertion before `main()`, despite the prior source-line correction. Repeated line-coordinate adjustments are not an acceptable strategy. Removed the 40-line test-function/main-registration hunk entirely. The portable management-layer test still includes `EngineBackendSelection.h`; mapping regression coverage now lives in compile-time `static_assert` checks inside that header. These validate engine-family mappings, CrispASR external status, AutoVulkan and Legacy policy statuses, CUDA support boundaries, and persisted EngineChoice values. This avoids line-sensitive edits to the test file's `main()` while ensuring the portable test target compiles the checks. Redesign committed as `4d7fbcfb4f189d9461e0652f13aac95709967986`. Fresh full CI replay/parity/MSVC/Linux validation and Build Examples remain required; Patch 81 remains blocked.


## Patch 80 test-structure cleanup — 2026-12-23

The Patch 80 redesign intentionally moved engine/backend mapping regression checks from a runtime test function into compile-time `static_assert` checks in `EngineBackendSelection.h`. The obsolete `testEngineBackendSelectionMapping()` function (40 lines) and its call in `ManagementLayerTests.cpp` were inadvertently left in the branch, but were absent from the numbered patch replay. Reliability #440 exposed this exact parity drift: branch line 545 was the function declaration; clean replay had `int main()` there; branch/replay line counts were 1269/1228. Removed the redundant function and registration in `1385382634a6b54481f194a9a6dc5ac1c49dc693`. No runtime product behavior or mapping contract changed; compile-time assertions remain. Fresh CI validation is required before marking Patch 80 complete.


## Patch 80 validation result — 2026-12-23

Patch 80 is now **validated** after the replay-parity cleanup. Final tested commit: `6212a3fb549e5a802cc75c53efa5ea0bd5afa66c`.
- Reliability #441 (`51449809626`): success. Windows clean patch replay/parity and validation/build passed; Windows portable tests passed; Linux ASan/UBSan suite passed.
- Build Examples #62 (`51449809705`): success. Release x64 application and bundled whisper.cpp Vulkan / transcribe.cpp GGUF Vulkan builds and packaging passed.
- The duplicate `testEngineBackendSelectionMapping()` runtime function and registration were removed in `1385382634a6b54481f194a9a6dc5ac1c49dc693`; equivalent mapping checks remain as compile-time assertions in `EngineBackendSelection.h`.

This validates CI compilation, portable tests, patch reconstruction, and packaging. It does not replace real-hardware GPU inference, CUDA runtime, or real-audio acceptance tests, which remain separate roadmap work.

## Patch 82 — backend-aware executable discovery integrated (validated 2026-12-24)

- Added a portable generic executable locator policy plus a Windows filesystem/manifest wrapper. The dialog's current bundled Vulkan CLI discovery now uses this generic locator rather than the Vulkan-only locator entry point.
- The two bundled executable identities resolve to the existing package paths: classic whisper.cpp Vulkan at `vulkan/whisper-cli.exe`; transcribe.cpp Vulkan at `gguf-vulkan/transcribe-cli.exe`.
- Discovery is gated by the identity's Bundled status. Planned whisper.cpp Windows CUDA and unsupported transcribe.cpp Windows CUDA are rejected before probing; no fake or missing CUDA executable is advertised. Existing optional-engine SHA-256 verification is preserved.
- Portable regression coverage includes both bundled paths, both CUDA non-bundled/unsupported boundaries, and empty app-root handling.
- Reliability #450 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51466339514) and Build Examples #72 (https://github.com/soul7hu/WhisperDesktop/actions/runs/51466339492) both passed on commit `a55208e41ca425e6994d09c851c2edf7aeb6450b`. The first Patch 82 replay attempt failed because its numbered patch redundantly modified branch-side replay-harness files; those two redundant hunks were removed without changing product code, then full replay/build validation passed.
- Status: generic backend-aware binary discovery is integrated and CI-validated. This is not CUDA implementation or GPU acceptance.
- Next architectural slice: connect per-engine build capability and runtime/device probe results to readiness, distinguishing unsupported, binary missing, runtime missing, driver missing and device missing. Keep explicit backend failures visible and never silently fall back. After this contract is wired, implement the classic whisper.cpp Windows CUDA build and derive its required runtime DLL closure from actual PE imports; keep transcribe.cpp Windows CUDA unsupported unless a real Windows build and GPU inference prove otherwise.

## Patch 83 — evidence-based readiness contract (2026-12-24; validation pending)

Added `EngineReadiness.h` as a portable C++17 contract with distinct evidence states (not required, unknown, present, missing) and readiness outcomes. The intended invariant is that unknown evidence is never treated as present.

- Bundled executable identities must have a verified binary and compatible model.
- Vulkan/CUDA additionally require positive runtime evidence.
- GPU backends require positive driver and device evidence; in-process DirectCompute does not require a separate runtime.
- Planned Windows whisper.cpp CUDA remains Planned; Windows transcribe.cpp CUDA remains Unsupported.
- Portable regression tests cover unknown/present/missing Vulkan runtime, unknown driver/device, model incompatibility, in-process DirectCompute, and both Windows CUDA boundaries.
- The header is registered in the Windows project and filters, and the numbered patch is replayed after Patch 82.

**Current limitation:** this is a readiness assessment contract, not yet a real probe implementation. Existing UI readiness has not yet been replaced/wired to actual Windows runtime/device evidence. Do not display this contract as proof of GPU availability until concrete probes feed it.

**Validation history:** initial commit `6810523e88881a04b152bc3e8607f65b2620c650` passed the Linux sanitizer job but failed Windows clean-source replay because the Patch 83 test hunk counts were malformed (`corrupt patch` at line 143). Corrected patch-file hunk counts in `923504c77ec8b1e3d8393c5cbad79a70908d349c`. Reliability #51475209466 was queued on that corrected commit; full validation remains pending.


### Patch 83 replay status update — 2026-12-24

The latest-head Reliability run #51475280058 passed the complete Linux ASan/UBSan suite but failed Windows clean-source replay at Patch 83 line 143. A recount exposed two remaining malformed hunk headers in the numbered patch (the include insertion and portable test insertion). Both were corrected in patch commit `2f68794753265dc27aa37623f49378625ce147d8`; all five hunk headers were programmatically checked against their actual body line counts. This second correction supersedes the insufficient first correction `923504c...`. The readiness design and scope are unchanged. Patch 83 remains validation-pending until fresh full replay/parity, Windows build, sanitizer and Build Examples workflows pass on the corrected HEAD.


### Patch 83 replay correction — blank context lines (2026-12-24)

A further Windows replay failure (#51476173628) showed that Patch 83 still contained two unprefixed empty lines inside the final test hunk; Git rejected the patch at line 148. The prior hunk recount had omitted these blank context lines and the final context line, leading to an incorrect 5/53 count. Restored both blank lines as unified-diff context and corrected the hunk to `@@ -249,7 +249,55 @@`. Programmatic recount now confirms all five hunk headers match their actual body counts. Correction commit: `cbb9ffffb0f7885c3d0ea77107f5b7b723da9ff4`. This changes patch serialization only; no readiness behavior or tests changed. Validation is still pending on the fresh Reliability and Build Examples runs triggered by this commit.


### Patch 83 replay correction — missing terminal newline (2026-12-24)

Reliability #51476930257 on documented HEAD `878110d681832ef62b8a428e116b63afad27e199` passed every Linux ASan/UBSan test but Windows clean-source replay failed at Patch 83 line 198. Inspection showed the final unified-diff hunk counts were already correct at 7 old / 55 new lines; the patch file itself ended immediately after the final context line and had no terminating newline. The failure was therefore an unterminated patch file, not another hunk-count defect. The temporary attempt to change the final hunk to 6/54 was incorrect and was immediately reverted. Final correction restores `@@ -249,7 +249,55 @@` and adds the terminal newline. Patch commits: temporary count edit `ddfa4b42d776887dc9e64515c4837761a6a16aa5`; final correction `e9b870f7fcc071cacb3eb1b92a161b9694bbdf18`. A fresh audit confirms all five hunk headers match their bodies exactly, no malformed lines remain, and the patch ends with a newline. New Reliability #51478168923 and Build Examples #51478168969 are running on the temporary commit `ddfa4b42...`; those runs do not validate the final newline fix. New runs for final HEAD should be used for acceptance. Patch 83 remains unvalidated until clean-source replay, parity, Windows/MSVC, Linux sanitizers and Build Examples pass on the final documented HEAD.


## Patch 83 replay-context correction (2026-12-24)

Patch 83's Windows clean-source replay failure on Reliability #51478291826 was caused by a stale insertion context in `Tools/PortableTests/EngineManifestTests.cpp`: Patch 82 had already reorganized the test body, invalidating Patch 83's older SRT-test context. The readiness test block itself was retained unchanged. Its insertion is now anchored to the stable final engine-manifest test summary line, with a minimal 1-old/49-new hunk. This is a patch-stack compatibility correction, not a change to readiness behavior. Patch 83 remains pending full clean replay, source parity, Windows/MSVC, Linux sanitizer and independent Build Examples validation.


## Patch 83 exact source-parity repair (2026-12-24)

Reliability #51479169765 showed that the context-only replay hunk fix let Patch 83 apply, but its reconstructed test block did not exactly reproduce `Tools/PortableTests/EngineManifestTests.cpp`: the replay omitted the blank separator and one line of the DirectCompute explanation, causing a three-line source-parity mismatch at line 284. The hunk is now regenerated from the exact branch file, retaining the complete block and blank separator (1-old/53-new). The source-parity test remains strict. Patch 83 is still pending full Reliability and Build Examples success.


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


## Readiness integration audit — next implementation slice (2026-12-24)

Patch 83 is CI-validated, but its portable assessment contract is not yet connected to the Windows preflight UI. Review of the current branch found that `TranscribeDlg::engineReadinessPlan()` still caches the selected external executable's presence and manifest/hash verification, then `updateEngineReadiness()` can describe an explicit Vulkan engine as **Ready** after those package checks while explicitly deferring runtime/device support until launch. The built-in path can also say **Ready** merely because a model is loaded. These messages overstate what has actually been measured.

The current Vulkan process-output parser does recognize `ggml_vulkan` device-enumeration lines, but those observations arrive from an actual child-engine run; they are not currently a preflight probe. The generic binary locator proves only that the expected packaged executable exists and passes the optional manifest check. Neither fact proves that a Vulkan ICD/driver initialized or that a compatible physical device was registered.

**Confirmed next-step decision:** wire Patch 83's evidence model into the UI/preflight flow before attempting backend-specific runtime probing. Report package/model evidence separately from runtime, driver and device evidence. Unknown must remain visibly unknown; do not label an engine GPU-ready based only on its executable or on a loaded model. Do not silently substitute another explicitly selected engine. Auto Vulkan may retain its existing documented planning policy, but its displayed explanation must distinguish policy choice from measured GPU readiness.

**Probe implementation constraints:**
- Audit the exact pinned CLI revisions before relying on any device-list command or output format. Do not copy flags from current upstream documentation into the pinned binaries without verification.
- Prefer an engine-specific, short-lived child-process probe where the pinned CLI supports a safe device enumeration mode. Keep GPU initialization isolated from the GUI process.
- Keep Vulkan loader/runtime, driver initialization and actual compatible-device enumeration as separate evidence where the underlying API permits it. A loader DLL being present is not proof of an ICD or physical device.
- If a layer cannot yet be probed reliably, keep it Unknown and explain that it will be confirmed during engine startup. Do not manufacture Present evidence from DXGI adapter presence, registry entries, filenames or package manifests.
- The CUDA runtime scanner/loader remains a separate future slice. It must use actual CUDA-capable engine build evidence and a dependency closure derived from the built PE imports; no global PATH changes or blind DLL loading.

This is a staged correction to readiness truthfulness, not a change to the three-engine package policy or to inference/fallback behavior. Real-device Vulkan/CUDA acceptance remains separate from CI compilation and portable tests.


## Patch 84 — wire evidence-based readiness into preflight UI (implementation in validation)

Patch 84 connects the Patch 83 assessment contract to the existing Windows preflight display. The selected engine is mapped through `EngineBackendSelection`; verified package/model evidence is passed to `EngineReadiness`; runtime, driver and device remain Unknown until a real backend-specific probe supplies them. The built-in Whisper UI no longer calls DirectCompute ready based only on a loaded model, and explicit/Auto Vulkan UI no longer calls GPU readiness proven based only on executable integrity and model format. This does not change inference execution or fallback policy.

- Implementation commit: `07a6a9333d8e9e43a5f1ad31dfac563548faa764`.
- Patch: `patches/84-wire-evidence-readiness-to-ui.patch`.
- First Reliability run #51487800588 failed during clean-source patch replay because two nearby UI hunks overlapped in their context ranges. The failure occurred before source parity and MSVC compilation; it was not a compiler/test failure.
- Corrective commit: `e5cb9329a312c01c53fcdf8c0b62ef3d41b24ecc`. The built-in and Auto Vulkan changes are now one combined hunk. All four Patch 84 hunk counts were programmatically recounted and match their bodies.
- Reliability #51488116373 and Build Examples #51488116437 are running on the corrected commit at the time of this entry. Patch 84 remains **validation-pending** until clean replay, exact source parity, Windows/MSVC, Linux sanitizers and Build Examples pass.
- The Release app compile in the first Build Examples run #51487800484 succeeded before packaging/optional engine builds completed. This is partial build evidence only.
- No backend runtime/driver/device probe was added. This patch makes the current UI honest about unknown evidence; actual device probing remains the next implementation slice.


## Patch 85 — pinned transcribe.cpp device-probe protocol contract (2026-12-24)

- Exact upstream pin reviewed: `handy-computer/transcribe.cpp` commit `fcdf11ce393741db1bf7a84c9d3b6d74c6684866`.
- Its pinned `examples/cli/main.cpp` explicitly implements `--list-devices` as a standalone query: it requires no model or audio, calls `transcribe_init_backends_default()`, and prints each registered device's `name`, `kind`, and `type`. Vulkan GPU/IGPU devices are labeled `kind=vulkan` and `type=gpu|igpu`.
- Added WTL-free `TranscribeDeviceProbe.h` to parse that exact output and map only a successful, positive Vulkan GPU/IGPU enumeration to Present runtime/driver/device evidence. CPU-only output, a failed process, malformed lines, and absence of a Vulkan device leave all three fields Unknown; the parser never guesses which layer is missing.
- Added portable regression coverage for discrete/integrated Vulkan devices, CPU filtering, and failed/no-device evidence. This patch is a protocol/parser contract only; it does not yet launch the probe or change the UI.
- Exact whisper.cpp pin reviewed: `ggml-org/whisper.cpp` commit `96ec4d9823e9d0211944172da35f9f29134af990`. Its pinned CLI has no `--list-devices` option; `--help`/`--version` exit before backend/model initialization. Do not invent a flag or use full model transcription as a cheap preflight probe. Keep whisper.cpp Vulkan evidence Unknown until safe, pinned-binary behavior is proven or actual engine startup supplies positive evidence.
- Built-in DirectCompute probing remains a separate future slice. No CUDA runtime scanner/loader or inference behavior is changed.
- CI validation is pending. Next integration slice: run the transcribe.cpp probe in a bounded, isolated child process without blocking the UI, consume this parser, and preserve Unknown for engines/probe layers that cannot be positively established.


### Patch 85 code-review correction — allocation safety (2026-12-24)

- Review found that the portable parser's `field()` and `parseHeading()` helpers allocate `std::string` storage, so declaring them `noexcept` could terminate the process on allocation failure.
- Removed the incorrect `noexcept` qualifiers from those allocating helpers in both the product header and its replay patch. Parsing semantics and evidence policy are unchanged.
- The initial Patch 85 CI runs on `00ef28a04e7caa2f5b6806ea4838c86de826b905` are superseded for acceptance; validate the corrected HEAD instead.


### Patch 85 clean-replay correction — test include anchor (2026-12-24)

- Reliability run #51491324916 on the initial Patch 85 correction commit failed while checking Patch 85 against the clean source tree at the first hunk in `Tools/PortableTests/EngineManifestTests.cpp`, before compilation.
- Root cause: the generated include hunk placed the new header after `VulkanEngineLocator.h`, while the committed branch source places it immediately after `EngineReadiness.h`. The diff hunk also carried placeholder zero blob IDs for an existing file.
- Corrected the include hunk order to match the committed source exactly and removed placeholder index metadata. No parser logic, test assertions, or strict parity checks were changed.
- Recounted all Patch 85 hunks; clean replay and source parity must pass on the next HEAD before this patch can be accepted.


## Patch 86 — bounded transcribe.cpp device-probe process adapter (2026-12-24)

- Extended the shared hidden child-process runner with an optional timeout; existing transcription callers retain their previous unlimited duration by default.
- Added `TranscribeDeviceProbeRunner.h`, which invokes only the pinned transcribe.cpp CLI's standalone `--list-devices` command, in its executable directory, with a 10-second default deadline and the existing kill-on-close Job Object isolation.
- Timeout, cancellation, nonzero exit, and missing Vulkan device never become positive readiness evidence. Only a normally exited process with a parsed Vulkan GPU/IGPU result is accepted.
- The adapter is compiled into the Windows application but is not yet scheduled asynchronously or wired into the readiness UI. That is the next patch; the function's contract explicitly requires a worker thread.
- No transcription command, engine selection, fallback, model loading, or CUDA behavior changes.
- CI validation is pending.


Patch 86 validation correction — clean replay (2026-12-24)

- Reliability #486 failed at the exact-source parity step after all earlier patches, including Patch 86, applied successfully. Portable tests and the sanitizer job passed.
- Root cause was isolated to the generated Patch 86 hunk for `WhisperDesktop.vcxproj.filters`: it duplicated the existing `TranscribeCppVulkanEngine.h` filter block and misplaced the following `<Filter>`/`</ClInclude>` lines. The committed product `.filters` file itself is correctly structured.
- Corrected `patches/86-bounded-transcribe-device-probe-runner.patch` to insert only the `TranscribeDeviceProbeRunner.h` entry between the existing transcribe.cpp and BuiltinVad entries. No product source, runtime behavior, or test strictness was changed.
- Correction commit: `9b4b79b2f53d1dc7fa1037dc90ab489df21b6665`. The corrected Patch 86 is included in the fully replayed and source-parity-verified stack through Patch 87; see the Patch 87 acceptance record below.

## Patch 87 — asynchronous transcribe.cpp device-probe UI integration (2026-12-24)

- Added a dedicated background-worker integration for the bounded Patch 86 `--list-devices` probe. The UI thread does not run the process or wait for GPU initialization.
- Probe scope is limited to transcribe.cpp Vulkan/GGUF, including Auto when the selected model routes to transcribe.cpp. It does not claim readiness for classic whisper.cpp or built-in DirectCompute.
- Results are generation-tagged; changing the engine invalidates older probe results. Selecting CrispASR explicitly invalidates/cancels the transcribe.cpp probe so a stale result cannot update the current engine's readiness.
- Closing the dialog cancels the probe and waits for worker teardown. A positive result requires normal process completion, exit code 0, and a parsed Vulkan GPU/IGPU device. Timeout, cancellation, nonzero exit, missing executable, parse failure, and no device do not become positive evidence.
- The worker uses Patch 86's bounded hidden-process runner and Job Object containment. Probe integration does not alter engine selection, inference, fallback, model selection, or defaults.
- Added portable tests for generation/state mapping and stale-result rejection.
- Initial Windows build found an ATL overload-resolution issue with the worker notification. The call was corrected to explicit `::PostMessageW(...)` to avoid ATL's `CWindow::PostMessage` overload.
- A follow-up review found that switching to CrispASR also had to invalidate an outstanding transcribe.cpp probe. That invalidation was added.
- The first corrected replay attempt failed because Patch 87 redundantly re-added `TranscribeDeviceProbeState.h` to `patches/expected-files.txt`, although Patch 86 had already registered it. The redundant replay hunk was removed; product source and tests were unchanged by this replay-only correction.
- Final branch commit: `19377a6832b884d4e2b13d6102c358e784364c24`.
- Reliability [#501](https://github.com/soul7hu/WhisperDesktop/actions/runs/51603517199): **success**. Windows clean patch replay, exact source parity and MSVC build passed; Linux AddressSanitizer/UBSan portable tests passed.
- Build Examples [#123](https://github.com/soul7hu/WhisperDesktop/actions/runs/51603517142): **success**. Release x64 application build and packaging passed.
- Both workflows tested the same final implementation commit. Patch 87 is **CI-validated**. Because Reliability replays the full numbered patch stack, the corrected Patch 86 and Patch 87 replay are both covered.
- Acceptance boundary: CI does not prove a real Vulkan device on every machine or validate actual inference/GPU performance. The transcribe.cpp probe is the only preflight device probe currently wired. whisper.cpp Vulkan remains Unknown until a safe method is proven for its pinned CLI; built-in DirectCompute probing remains a separate future task. CUDA remains separate and unimplemented.

### Next implementation slice

Proceed with a source-backed design for built-in Whisper DirectCompute readiness evidence. First inspect the actual DirectCompute initialization/device-selection path and its Windows API contracts. Do not equate DXGI adapter enumeration, a driver DLL, or a registry entry with a working DirectCompute device. Prefer a small isolated probe or a narrowly exposed result from the actual engine initialization path; keep unknown evidence Unknown, avoid loading GPU runtime DLLs into the GUI, and do not change inference/fallback behavior. Implement only after the evidence source can prove driver initialization and a compatible compute device.


## Patch 88 validation checkpoint — replay correction pending

Patch 88's purpose remains to report positive DirectCompute readiness only when a loaded built-in Whisper model's implementation is GPU or Hybrid, reflecting successful D3D11 device/shader initialization. It does not change inference or fallback behavior. Portable tests cover unloaded GPU, loaded GPU/Hybrid, CPU-reference and unknown implementations.

The latest Reliability run #523 failed before compilation during clean replay of Patch 88 at `TranscribeDlg.cpp:1400`; Linux ASan/UBSan passed. Build Examples #145 passed Release x64 but is not evidence of clean replay. The failure was a hunk-position/context mismatch, not an application compile/test failure. Commit `2425f5a1c08e629d54892aced4fcae62419b15c4` consolidates the Auto-readiness insertion and call-site argument change into one context-rich hunk anchored at old line 1398/new line 1402, accounting for the four-line insertion in the earlier explicit built-in readiness hunk. This correction is awaiting fresh Reliability and Build Examples validation. Patch 88 remains pending; do not advance based on the earlier green sanitizer/build-only results.


## Patch 88 replay follow-up — minimal Auto hunks

Reliability #527 failed during clean replay at `TranscribeDlg.cpp:1398`; portable ASan/UBSan tests passed, and Build Examples #149 passed Release x64. This remains a patch replay failure, not a compiler or runtime failure. The prior context-rich Auto hunk did not match the clean source after Patch 87.

Correction commit `78da9c7adf6d0aaca0e769ad9c48552851188da5` splits that change into two minimal hunks: insert the built-in DirectCompute evidence calculation directly before the existing Auto readiness call, and update only the existing call's final argument. This is a replay-context adjustment; intended readiness behavior is unchanged. Fresh Reliability and Build Examples validation is pending; Patch 88 remains unaccepted.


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


## Patch 88 replay investigation update — 2026-12-25

Reliability #547 confirms that the verbose and recount checks both fail on the Auto-readiness hunk at `TranscribeDlg.cpp:1393`. The exact expected context is visible in the post-Patch-87 source, but this alone does not establish that the hunk applies correctly after earlier Patch 88 hunks. The next step is sequential hunk isolation on the exact replay target. This is diagnostic work only; Patch 88 remains pending and Stage 2/3 progression is blocked until clean replay and full Windows build pass on one commit.


## Patch 88 replay investigation — Reliability #548

Sequential hunk isolation shows Patch 88's first four TranscribeDlg.cpp hunks apply, while the fifth hunk fails even in isolation against the exact post-Patch-87 source. The expected surrounding source statements are present, so the latest correction converts only that insertion to a zero-context hunk at the verified insertion point. This avoids reliance on the failing context block. No product behavior changes. Patch 88 remains pending until clean replay and full Build Examples pass on one commit.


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



## December 25, 2026 — Patch 88 accepted; next roadmap stage

- Patch 88 (built-in DirectCompute readiness evidence) is **accepted** on branch head `a58c4c11b16836d441a5141c438fec7d7d7552f3`.
- Reliability [#603](https://github.com/soul7hu/WhisperDesktop/actions/runs/51803594343) passed on this exact commit: committed Patch 88 integrity/replay, exact source parity, all Windows portable/DTW/ATL/shader/editor/application/interop/Vulkan CLI/package steps, and Linux ASan/UBSan.
- Build Examples [#225](https://github.com/soul7hu/WhisperDesktop/actions/runs/51803594305) also passed on the same exact commit. This closes the long-running Patch 88 replay gate; the earlier #599–#602 failures are superseded by this complete green evidence.
- The final workflow correction replaced all 15 remaining `$env:BUILD_DIR` references with a path derived directly from `$env:RUNNER_TEMP`. No application behavior was changed by that workflow-only correction.
- **Next roadmap stage:** continue the Model Manager UI/lifecycle work already identified in the December 23 roadmap reconciliation. Audit the current model catalogue, downloader, settings and model-screen flows first; then implement installed-model inventory and explicit Download/Cancel/Use flows, safe managed-only removal/update, and import/verification for local model files. Preserve manually selected model paths, never download silently, and keep model management separate from engine management.
- Do not begin multi-job queue or drag-and-drop work before the Model Manager lifecycle is complete and validated. Keep the final Windows install/smoke test and physical GPU/real-audio acceptance as separate release gates.


## Patch 89 — local model import and integrity verification (implementation submitted; CI pending)

- Add explicit user-initiated import of local GGML `.bin` and GGUF `.gguf` files to the managed Models folder. Import copies the source; it never edits or deletes the original.
- The importer checks extension against file magic, stages the copy under a unique temporary name, checks cancellation during copy, flushes it, calculates SHA-256, and publishes with a same-directory no-overwrite move. The managed filename contains the full digest, allowing inventory reconstruction without a mutable sidecar.
- Catalogue models retain pinned publisher-checksum verification. Imported models are explicitly local integrity-only: their recorded digest detects later changes but does not authenticate the publisher, validate the complete model structure, or establish engine compatibility.
- Model Manager lists catalogue and imported copies; local copies have asynchronous Verify and Use, cancellation-aware import, and managed-copy-only removal with active-model protection. Existing manual Browse remains unchanged.
- Portable tests cover extension/magic agreement, unsupported formats, digest validation, managed-name generation and parsing. Windows copy, worker lifetime, file-system and UI behavior require the Patch 89 reliability and Build Examples runs. Real GGUF loading remains a separate user-device test.
- The reliability workflow generates Patch 89 from the exact clean post-Patch-88 worktree using a committed path manifest, rather than manual unified-diff offsets. Acceptance remains pending until replay, exact source parity, all Windows/Linux tests and Build Examples pass on the same SHA.


## December 25, 2026 — Patch 89 first validation failures and corrections

- Reliability #606 (run `51811445253`) ran all Linux ASan/UBSan suites successfully, including portable, management-layer, engine-manifest and Stage 3 tests. Windows portable logic tests also passed.
- Windows source parity did not complete because the Prepare step detected that the committed Patch 88 artifact differed from the canonical post-Patch-87 diff. It regenerated and pushed the canonical Patch 88 artifact as commit `8d0d8547bf764b39e29d9c005ee02e44eeb36f41` (SHA-256 `f037c3bdca55f561d945ba285f405d2bb333858a0b32e3c21bef0abd9278a87b`). The step's `exit 0` ended only that PowerShell step; subsequent parity then ran against the still-unpatched clean worktree and failed. This is a workflow control-flow defect, not evidence that Patch 89 source files failed to apply. A fresh run on the canonical-artifact head is required.
- Build Examples #228 (run `51811445196`) reached the main application compile and found three concrete MSVC errors in the new Patch 89 code: `StringFromGUID2` requires a GUID reference, not a pointer; two `makeUtf16` calls passed `std::string` instead of `const char*`. Corrected these exact call sites in the follow-up commit.
- The Linux management-layer suite passed with the new import-policy tests. No Windows application build or full patch replay is yet accepted.
- Next gate: run Reliability and Build Examples on the same updated head. Verify canonical Patch 88 replay/parity first, then generated Patch 89 application/parity, and continue through all Windows build/package and Linux sanitizer steps. Patch 89 remains pending.


## December 25, 2026 — Patch 89 accepted; sequential queue foundation begins

- Patch 89 is **accepted** on branch test/reliability-patches, commit ef4a947776e80d706de7f3522fd845fac75d3895.
- Reliability [#607](https://github.com/soul7hu/WhisperDesktop/actions/runs/51811845958) passed both Windows x64 and Linux ASan/UBSan jobs. Windows validated committed Patch 88 replay, generated Patch 89 application, exact source parity, portable/DTW/ATL/shader/editor/application/interop/Vulkan/package checks. Linux ASan/UBSan passed portable, management-layer, engine-manifest and Stage 3 suites.
- Build Examples [#229](https://github.com/soul7hu/WhisperDesktop/actions/runs/51811845866) passed on the same exact SHA. Patch 89 local .bin/.gguf import, digest-based managed inventory, asynchronous integrity verification and managed-copy-only removal are CI-validated. Full model structure, publisher authenticity and physical GPU loading remain outside that guarantee.
- The Model Manager lifecycle gate is complete: catalogue download/cancel/use, managed-only removal, explicit local import/verify/use, and manual Browse preservation are implemented. No model is downloaded silently; model weights remain outside the application package.
- **Next roadmap item:** sequential multi-job queue. Keep one inference job active at a time; each queued item must own an immutable settings snapshot, stable queue identity, independent pending/cancelled/completed/failed status and a reserved output destination. Reuse the existing JobCoordinator, OutputTransaction, engine planner, verification and publication path. Do not introduce parallel GPU jobs or a second transcription implementation.
- Drag-and-drop is the next intake feature after the queue is integrated and validated. Headless execution follows the same shared job contracts. Windows installation and physical GPU/real-audio validation remain separate release gates.

## Patch 90A — WTL-free sequential queue state foundation (CI pending)

- Add SequentialJobQueue as a WTL-free queue-state model. Each item owns a copied QueueJobSpec; queue IDs are stable UI identities and remain separate from the active JobCoordinator worker ID.
- Enforce one active queue item, FIFO activation, progress updates scoped to the active queue ID, terminal state transitions, cancellation of pending items and rejection of duplicate output reservations.
- Keep the existing single-job JobCoordinator as the sole owner of cancellation-versus-commit synchronization. The queue only decides which immutable request is activated next.
- Portable tests cover FIFO order, exclusive activation, settings snapshot preservation, progress routing, duplicate destination rejection, pending cancellation and terminal states.
- This is the queue foundation only, not the finished UI queue or crash-recovery journal. Patch 90B will integrate queue capture, UI list/status, sequential dispatch and safe close/cancel behavior. Drag-and-drop remains a later patch.
- Reliability must regenerate/apply Patch 90 from the exact post-Patch-89 clean tree and prove exact source parity; Linux sanitizer and Windows application/build checks remain pending until the workflow completes.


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


## December 25, 2026 — Patch 90B accepted; sequential queue is now integrated

Patch 90A and Patch 90B are accepted on exact branch head `6cd807a85e9e46ebef6eacd5edc3544455308608`.

- Reliability [#623](https://github.com/soul7hu/WhisperDesktop/actions/runs/51825961626) passed on this exact SHA. It validated committed Patch 88 replay, generated Patch 89 and Patch 90 application, exact source parity, portable logic, both DTW suites, ATL/CComObject lifetime, ONNX/VAD model verification, DirectCompute shader compilation/regeneration, editor validation, the native app and managed interop, both optional Vulkan CLIs, Windows x64 collection and both artifact uploads. Linux portable/management/engine-manifest/Stage 3 suites passed under ASan/UBSan.
- Build Examples [#244](https://github.com/soul7hu/WhisperDesktop/actions/runs/51825961625) passed on the same exact SHA, including the Release x64 app, both Vulkan CLI builds, collection, packaging and ZIP verification.
- Patch 90A supplies the WTL-free FIFO queue state model: immutable request snapshots, stable queue IDs, one active item, progress, terminal states, pending cancellation and duplicate-output reservation.
- Patch 90B integrates native queue controls and sequential dispatch into the existing Transcribe dialog. Each queued job restores its captured language, translation, engine, VAD path, audio-verification setting, Vulkan thread/device settings and output/replace choice before using the existing transcription path. The next item is dispatched only after the existing worker completion notification is synchronized with `work.wait()`; no parallel inference worker is introduced.
- CrispASR queue requests are rejected explicitly; its legacy manual single-file path remains. Queue jobs continue to use the common engine planner, JobCoordinator, cancellation, verification and OutputTransaction publication path.
- Reliability artifacts: Windows x64 artifact ID `17865325289`, 39,551,415 bytes, SHA-256 `0a7dc612d1e1d49863f250e3063fd0699ee8ebe3ea84bb8a8eaf08f2e29bac89`; source artifact ID `17864559175`, 14,292,366 bytes, SHA-256 `616027caa678aad3596656b4265a430e62e0d4b38c33882ed6bce8e6320d5e17`. Both expire January 24, 2027. Preparation evidence artifact ID `17863448371`, 116,080 bytes, SHA-256 `0b3947131a423c5a1caa1d8c98c2fce14add32c9d447ece3070a0bb79f8cf42d`.
- Historical failures #613–#622 are superseded, not ignored: #613 hit a transient Silero VAD download failure; #616–#621 exposed malformed generated Patch 90 diffs caused by legacy bare-CR/missing-EOF-newline source files and repeated line-ending normalization; #620 was cancelled by a newer push; #622 found `LanguageDropdown.h` omitted from `patches/expected-files.txt`. The source files were normalized before patch generation and the missing header was added as a distinct manifest line. #623 then passed complete replay and parity. Earlier #608/#610/#612 recovery causes are retained in the detailed testing log.

### Next implementation step — Patch 91: multi-file drag-and-drop queue intake

Add Windows Explorer drag-and-drop as an intake path into the existing sequential queue, not as a second transcription path. Accept supported audio/media files only; create one immutable queue request per file using the current selected engine, language, translation, VAD, Vulkan, verification and output-format settings; derive a distinct output name per input; auto-number collisions rather than overwrite; reject folders/unsupported files and cap the number accepted in one drop. Keep one active inference job, the current output transaction and all cancellation/publication safeguards. CrispASR remains excluded from queue intake. Add portable tests for extension filtering and deterministic output-name/collision policy, then validate Windows message handling and queue integration. Manual Explorer testing remains a separate UI acceptance check.


## December 25, 2026 — Patch 91 accepted; multi-file Explorer queue intake

- Patch 91 source implementation was validated on commit `6a839370bda85ddf1ebf99da1dd3d9b2ae590729`.
- Reliability [#628](https://github.com/soul7hu/WhisperDesktop/actions/runs/51830204319) passed on that exact source SHA. It passed clean reconstruction and ordered patch application, exact source parity, Windows portable/DTW/ATL/DirectCompute/editor/application/interop checks, both optional Vulkan CLI builds, package collection, and Linux ASan/UBSan portable/management/engine-manifest/Stage 3 suites.
- Build Examples [#249](https://github.com/soul7hu/WhisperDesktop/actions/runs/51830204295) passed on the same SHA, including the Release x64 app, both Vulkan CLIs, artifact collection, release ZIP assembly and ZIP verification.
- The reliability workflow regenerated the canonical Patch 88 artifact and pushed it as commit `4406841d4f0d0948ef7de662f646b2b4f146bf2e`. A compare against `6a839370...` confirms this follow-up changes only `patches/88-builtin-directcompute-readiness-evidence.patch`; product source is unchanged. Run #628 applied and verified the generated canonical artifact in its clean worktree. This documentation commit is the first push after canonicalization and will revalidate the committed artifact at the current branch head.
- Patch 91 adds Explorer drag-and-drop to the existing sequential queue: one immutable queue request per supported file; supported extensions mirror the file picker; a 100-file limit; directories/unsupported files skipped; per-input output names; automatic numbered collision avoidance; no silent overwrite; drop while transcription is active rejected; CrispASR queue intake excluded; and no automatic queue start. The normal JobCoordinator, engine planner/adapters, cancellation and OutputTransaction path remain in use.
- Patch 91's final workflow history: Build Examples #246 failed on intermediate commit `c570b7cd...` because `TranscribeDlg.cpp` did not include `QueueDropPolicy.h`, leaving the drop-policy symbols undeclared. The include/forwarding correction was committed as `7837b750...`; Build Examples #247 passed on that intermediate revision. Build Examples #248 passed on `9259e1e...`. Reliability #625, #626 and #627 were cancelled by newer pushes and are superseded, not product failures. The final #628/#249 pair is green on the same source SHA.
- Reliability artifacts: Windows x64 ID `17866540771`, 39,555,210 bytes, SHA-256 `42c706c1ceef9e120ab5c02db8f01f457eca578fd68bf31f343c61b3529b2b4a`; patched source ID `17865787717`, 14,300,075 bytes, SHA-256 `452ebf7f73822fddbcc3dbd32c00d963daff58b128a5d4cafa374ae4758d4a10`; Patch 88 preparation evidence ID `17865574342`, 125,457 bytes, SHA-256 `1b3c5496b0f7f63a347756646770686993d0d297e918f6e3669c8ee189b803d8`.
- Build Examples artifacts: Windows x64 ID `17866741198`, 39,555,232 bytes, SHA-256 `e949d3519c809212c19afcdc470241a613fad946fed8feb5d6f1c6a9b74edb46`; release-ready bundle ID `17866123936`, 39,700,534 bytes, SHA-256 `1744f692ec28b4369bff32728456d35427626dae054cf5f175fc4fe0580abb14`; companion main artifact ID `17866048327`, 502,160 bytes, SHA-256 `74c2aa8dffafd4feab11123703217d49bbd23e4e92d01333de9270af178309b2`. These artifacts expire January 24, 2027.
- The release bundle was downloaded and inspected. Its outer checksum matched the GitHub artifact digest; `SHA256SUMS.txt` matched the inner `WhisperDesktop.zip` (`7106ef589f730c3789b59aeaecbada2013a65ab1ae5934d3ba749ce94192869e`) and `main.zip` (`d856021e5d99dc0c279a89d7c6369662245cdb7f1fa7b8ce9a500b5276c0bd4a`). The two packaged engine executables matched `engines.manifest`: classic whisper.cpp `522aa3e5c8d4f6e6adab6bbe20de723588e75d761fff09bf457f10264a1b86f6`; transcribe.cpp GGUF `3c80de946bbaa45e56ce95a60208b1f770e2e90bbf907302a1ff6cb7972c924f`.
- **Manual acceptance still pending:** on Windows, drop several supported files from Explorer onto the queue list and onto the dialog; confirm one item per file, FIFO single-job execution, correct per-input destinations, numbered collision handling, unsupported-file/folder skipping, clear rejection while a job is active, and preservation of existing outputs. Hosted CI does not exercise the Explorer shell interaction.

## Next implementation stage — Patch 92: shared headless transcription jobs

The target is a real non-interactive execution path that reuses the same production job pipeline as the GUI. Do not create a second transcription implementation, instantiate a hidden dialog as a shortcut, or bypass the queue/job coordinator, engine planner/adapters, Vulkan chunk/resume path, audio verification or transactional output publication.

### Entry-point and execution audit (confirmed on the current source)

- `wWinMain` currently ignores `lpCmdLine`, initializes ATL, constructs `AppState`, calls `AppState::startup()`, and always enters the model-selection dialog loop. There is no command-line parser or headless startup branch.
- `AppState::startup()` owns COM initialization, registry access/settings migration, Media Foundation initialization, logging and common-control registration. `findModelSource()` reads the saved model path/implementation from the registry; `reloadModel()` loads the model with the saved GPU flags/adapter.
- `LoadModelDlg` owns the interactive model-selection/load workflow. `TranscribeDlg::show()` calls modal `DoModal()`; its controls are currently the source of the input/output paths, engine, language, translation, VAD and output-format choices.
- `TranscribeDlg::onTranscribe()` combines validation, registry writes, interactive overwrite prompts, UI state changes, JobCoordinator start and ThreadPoolWork submission.
- `TranscribeDlg::poolCallback()` owns the current worker-side OutputTransaction and invokes the member `transcribe()`. It posts HWND messages; `onCallbackStatus()` waits for the thread-pool callback and updates the UI/queue. The worker and result lifecycle therefore remain coupled to a live dialog HWND.
- `TranscribeDlg::transcribe()` creates the audio reader/buffer, builds the EngineRequest/EnginePlan and adapter registry, and registers callbacks that capture the dialog. Built-in, classic Vulkan, GGUF Vulkan and legacy CrispASR implementations are still member methods using dialog-owned state.
- Reusable foundations already exist: WTL-free `JobCoordinator`, `EnginePlanner`, adapter/dispatch contracts, `SequentialJobQueue` request snapshots, `VulkanChunkRunner`, and the Windows `OutputTransaction`. The current queue dispatch calls back into `onTranscribe()`; it is not itself a headless host.

### Patch 92 implementation sequence

1. **92A — immutable request and CLI contract:** define a WTL-free request/configuration type and strict wide-argument parser with portable tests. Specify explicit input, output/no-output, format, engine, language/translation, VAD, audio-verification and replacement choices. Reject unknown/duplicate/conflicting options and invalid paths/settings before starting a job. Preserve saved model settings by default; any explicit model override must be opt-in and must never trigger a download.
2. **92B — shared job runner boundary:** move worker execution, cancellation/commit arbitration, OutputTransaction ownership, result classification and progress/diagnostic events behind a reusable runner/host contract. The GUI becomes one event consumer; headless mode becomes another. Keep engine execution implementations and their existing adapter/chunk behavior intact while removing their dependency on HWND/UI-owned mutable state in controlled slices.
3. **92C — headless startup and reporting:** branch from `wWinMain` before showing dialogs, initialize only the runtime services required by the job, load the selected/saved model explicitly, run one request through the shared runner, report progress/errors to the console, and return documented deterministic process exit codes. No MessageBox, hidden dialog, automatic model download or silent engine substitution.
4. **92D — integration validation:** use fake/injected adapters for deterministic request, progress, cancellation, failure, empty-output and publication tests; add Windows command-line startup/build tests. Real model, real audio and physical GPU checks remain separate manual gates.

Initial headless scope is one job per process. Batch/multi-file command-line scheduling can follow only after one headless job shares the GUI runner safely. Keep the three first-class bundled engines (built-in DirectCompute, classic whisper.cpp Vulkan/GGML, transcribe.cpp Vulkan/GGUF); do not add CrispASR to the standard package or headless first-class engine list. Preserve the existing manual legacy CrispASR GUI path. Do not start implementation until this audit and sequence are reflected in the current branch and the exact-head documentation-validation workflows pass.


## December 25, 2026 — Patch 92A implementation: immutable headless request and parser

- Patch 92A introduces `HeadlessJobRequest.h`, a WTL-free C++17 request contract and strict wide-argument parser. It is not yet connected to `wWinMain`; that belongs to the later runtime integration slice.
- Request captures input/output selection, output format, engine, language, translation, model-path override, VAD choice/model path, audio-verification override and explicit output replacement.
- Defaults are deliberate: built-in engine, English, SubRip output, saved VAD preference, saved audio-verification preference, translation off, no model override, and no replacement. The caller must explicitly choose either `--output` or `--no-output`.
- Supported first-class engine names: `builtin`, `auto-vulkan`, `whispercpp-vulkan`, `transcribecpp-vulkan`. CrispASR is explicitly rejected from headless first-class mode; legacy GUI support is unchanged.
- Supported formats: `text`, `text-timestamps`, `srt`, `vtt`, `srt-words`. `--model` is an explicit path override only; the request contract contains no model-download action.
- Conflicting, duplicate, unknown, missing-value, malformed language/path, input-equals-output and invalid no-output/replacement combinations are rejected before execution. Parser does not claim that paths exist or that the selected engine/model is compatible; runtime validation remains required.
- Portable management tests cover success/defaults, all formats/engines, language normalization, explicit model/VAD/audio settings, help, unknown/positional arguments, duplicate and conflicting options, unsupported CrispASR, invalid language/path, output collisions and no-output conflicts.
- Reliability workflow now reconstructs Patch 92A from the exact clean post-Patch-91 tree using the committed path manifest, applies it, and includes the new source files in source parity checks.
- Patch 92A does not implement a runner, touch the current GUI transcription lifecycle, or add command-line startup. Next: validate parser and patch replay on both workflows, then record exact evidence before 92B.



## December 25, 2026 — Patch 92A accepted; parser and clean replay validation complete

- Patch 92A source commit under test: `c4e92a962afb88bce1972cb818fcedf95b65978b`.
- Reliability [#633](https://github.com/soul7hu/WhisperDesktop/actions/runs/51836364377) passed on that exact SHA. Windows portable tests, clean patch reconstruction/application, source parity, application build, both optional Vulkan CLI builds, package collection and Linux ASan/UBSan management tests completed successfully.
- Build Examples [#254](https://github.com/soul7hu/WhisperDesktop/actions/runs/51836364374) passed on the same SHA, including the Release x64 app, both Vulkan CLI builds, release bundle collection and ZIP verification.
- Reliability artifacts: Windows x64 ID `17867999306` (39,555,210 bytes); patched source ID `17867879788` (14,314,845 bytes); Patch 88 preparation evidence ID `17867509776` (128,895 bytes). Build Examples artifacts: release bundle ID `17868821392` (39,700,413 bytes); main x64 ID `17868063355` (502,158 bytes); Windows x64 ID `17867848956` (39,555,232 bytes). They expire January 24, 2027.
- Failure history: Reliability on intermediate commit `836f67819f7cb4f2c0f129c17ab346a644ec668a` failed in the new no-output/format parser test because its fixture also supplied `--output`, making the parser's `ConflictingOptions` response correct. The fixture was corrected to isolate `--format` plus `--no-output`; the final #633 run passed. A later superseded run was cancelled by a newer push; it is not counted as a product failure. Build Examples on the earlier intermediate source passed, but only #254 is the paired final evidence.
- The current branch subsequently advanced to `1857f21355d47b497500988481a57b715517dba0`. GitHub compare confirms that this single commit changes only the canonical generated Patch 88 artifact, not Patch 92A product source. No workflow had yet run on this exact branch head when this checkpoint was prepared; the documentation update therefore triggers exact-head validation before 92B begins.

### Next step — Patch 92B: extract the shared transcription runner

After the exact-head documentation-validation workflows pass, extract the existing worker execution and output lifecycle behind a reusable runner/host contract. This is a structural extraction, not a second transcription implementation. GUI and future headless mode must both use the same runner, engine planner/adapters, JobCoordinator cancellation/commit arbitration, OutputTransaction publication, audio verification and Vulkan chunk/resume behavior. Preserve one active inference job, the current three-engine first-class policy and legacy GUI-only CrispASR behavior. Introduce a WTL-free job context plus progress/diagnostic/result events; keep HWND notifications in the GUI event consumer only. Add fake/injected-adapter tests for runner success, failure, cancellation, output collision and commit arbitration before wiring headless startup in 92C. Do not instantiate a hidden dialog or bypass the existing worker/transaction safety.


## December 25, 2026 — Patch 92B shared transcription runner implementation and validation

Patch 92B extracts a WTL-free shared transcription job runner and routes the existing GUI worker lifecycle through it. The runner owns job lifecycle/result classification, progress and diagnostic event emission, cancellation-versus-commit arbitration, OutputTransaction publication, audit-report handling and workspace cleanup. The GUI remains the event consumer and continues to provide the existing Windows transcription/engine services; this is not a second inference implementation and does not yet add command-line startup.

Implementation source commit: `65b72c26b42e854fbbb1eb0ea97c8e207c0cd399` (the final implementation correction changes the empty-transcript HRESULT to the correct `HRESULT_FROM_WIN32(ERROR_NO_DATA)` value). The implementation introduces `TranscriptionJobRunner.h` and portable management-layer tests for runner outcomes and lifecycle behavior. Existing JobCoordinator, EnginePlanner/adapters, OutputTransaction, audio verification and Vulkan chunk/resume behavior remain the required shared foundations.

Paired CI validation on the exact implementation SHA:
- Reliability [#638](https://github.com/soul7hu/WhisperDesktop/actions/runs/51844013465) — passed.
- Build Examples [#259](https://github.com/soul7hu/WhisperDesktop/actions/runs/51844013172) — passed.

Reliability #638 completed the clean patch reconstruction/replay and exact source parity, portable management and runner tests, Linux ASan/UBSan, DTW and ATL checks, DirectCompute/editor checks, Windows app and managed interop builds, optional engine builds and packaging. Build Examples #259 passed the Windows Release application and optional engine build/package checks. Both runs tested `65b72c26b42e854fbbb1eb0ea97c8e207c0cd399`.

After those runs, the branch advanced by one automated canonicalization commit, `bd2b4e1e6511cb760e1c9ffec8a050e5391ba36b`, whose only changed path is `patches/88-builtin-directcompute-readiness-evidence.patch`. GitHub compare confirms it changes no product source. The automated bot push did not trigger a workflow run on that exact head. This handoff commit records the result and triggers paired exact-head validation; do not begin 92C until both workflows pass on the new exact head.

### Next — Patch 92C: real headless startup

Implement the `wWinMain` command-line branch before any dialog is created. Initialize only the runtime services needed for a headless job, resolve saved model/GPU settings or an explicit model override, validate all files and engine prerequisites before starting, and execute one immutable `HeadlessJobRequest` through the same shared runner used by the GUI. Provide console progress/diagnostics and documented deterministic exit codes. Headless mode must not show MessageBoxes, create a hidden dialog, download models automatically, silently change engines or bypass OutputTransaction/JobCoordinator safety. Preserve one active inference job and the three first-class bundled engines. Follow with 92D fake-adapter integration tests and manual Windows/model/GPU/audio validation.


## December 25, 2026 — Post-92B architecture audit: execution-host extraction required

A follow-up source audit found that Patch 92B provides a reusable lifecycle/orchestration shell but does not yet detach the actual engine execution from the GUI dialog. `TranscriptionJobRunner` accepts a `RunnerServices::execute` callback; the current GUI callback invokes `TranscribeDlg::transcribe()`. That method and its engine callbacks still read/write dialog-owned `transcribeArgs` and capture the dialog. The current `poolCallback()` also supplies transaction, commit-boundary, workspace cleanup and diagnostic callbacks that capture dialog state and post HWND messages.

Therefore, do not claim that a headless host can safely execute a transcription yet. Do not implement 92C by creating a hidden dialog, invoking dialog member functions without a visible window, or duplicating the inference pipeline.

### Required prerequisite slice — Patch 92B2: dialog-independent execution host

1. Define a per-job execution context with immutable request/configuration and separately owned mutable runtime state; do not copy the existing atomic/vector-heavy `TranscribeArgs` wholesale.
2. Move first-class built-in, classic whisper.cpp Vulkan and transcribe.cpp GGUF/Vulkan execution behind a dialog-independent host/service boundary. Preserve the existing planner/adapters and their GPU behavior.
3. Replace engine-to-dialog progress/error callbacks with host-neutral progress, diagnostic, stage and cancellation interfaces. The GUI translates those events into HWND messages; a future console host writes them to stdout/stderr.
4. Keep OutputTransaction, commit arbitration, audio-verification reports, Vulkan resume workspace leases and model restoration under explicit job-scoped ownership, not incidental dialog members.
5. Keep legacy manual CrispASR GUI compatibility isolated; CrispASR is not added to the headless first-class engine list.
6. Add fake-host/adapter tests and retain all existing GUI, queue, cancellation and output-preservation behavior.

Only after 92B2 is reviewed and validated should Patch 92C add the `wWinMain` headless branch. The current runner orchestration tests on implementation SHA `65b72c26b42e854fbbb1eb0ea97c8e207c0cd399` remain valid evidence for that slice, but do not validate this missing host extraction. The later automated canonicalization commit and documentation commits have not yet received paired workflow results on their exact branch heads; verify the exact head as part of the next implementation validation.


## December 25, 2026 — Patch 92B2A: host-neutral engine callback seam (partial)

Patch 92B2 has been split into smaller, reviewable slices after the source audit showed the 92B lifecycle runner still calls `TranscribeDlg::transcribe()`. This first slice introduces `EngineExecutionEvents.h`, a WTL/HWND/CString-free callback contract (`IEngineExecutionEvents`) for new-segment delivery, progress delivery and execution-state queries. The built-in Whisper callback user-data is now the correctly adjusted interface pointer, rather than a hard-coded `TranscribeDlg*`. The GUI implements the interface and translates events into its existing segment logger/progress bar/state. A fake portable host exercises event forwarding and the allow/stop/reject state contract.

Implementation commits: `8c2b6e1c82347398c5dcdde6cb12a107daa2da34`, `cbca3c8905bf3c86c231a9f888174f9516169efd`, and `3fd84a93676ffc54a66a27d2f76919b73cb9fc71`. The first CI attempt on `8c2b6e1c` was superseded: Reliability #641 was cancelled after the next source push; Build Examples #262 was still running at the time of this record. The later commits add the multiple-inheritance pointer adjustment and a fake-host test. Therefore **92B2A is not accepted until paired workflows pass on the exact branch head after this handoff/manifest commit**.

Important scope boundary: this is only the callback seam. `TranscribeDlg::transcribe()`, `transcribeBuiltin()`, `transcribeVulkan()`, their execution state and output transaction/workspace callbacks are still dialog-owned. Do not claim a headless execution host exists yet. The next slice, **92B2B**, must move the first-class built-in, classic whisper.cpp Vulkan and transcribe.cpp GGUF/Vulkan execution methods and their job state behind a dialog-independent host/context, retaining the existing engine planner/adapters and safe output pipeline. CrispASR remains a legacy GUI-only path and must not enter the headless engine set.


## December 25, 2026 — Patch 92B2A build failure and correction

The first Windows validation of the callback seam failed at compile time. MSVC reported that `TranscribeDlg` was abstract and that the three `IEngineExecutionEvents` overrides had no declarations in the class. Root cause: `TranscribeDlg.h` uses CRLF line endings; the initial scripted insertion searched for an LF-only line and silently did not insert the declarations, while the implementation methods and interface inheritance were added. This was caught by Build Examples #262 (and the same defect was present in the subsequent superseded source attempt). No inference/runtime defect was involved.

Correction commit: `9ff31de8733dd5878c4fcd2e65b141117d2ee529` adds all three override declarations while preserving CRLF. This is the current code head before the next handoff update. Build Examples #265 and Reliability #644 were triggered on the preceding documentation commit `e1bdcb3406967d4c42c34575d9dc3338d4131ef3`, so they do not include this correction. The next paired runs must validate the exact corrected head. Earlier #641/#642 were cancelled by newer pushes; #262/#263 failed for the missing declarations and are retained as failures, not passes.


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


## December 26, 2026 — Patch 92B2B2B session extraction accepted

The first built-in Whisper session-ownership slice is accepted on exact branch head `68eb0df01244c99e6ab05486c232a926f754a5c2`. Reliability [#662](https://github.com/soul7hu/WhisperDesktop/actions/runs/51862540595) and Build Examples [#282](https://github.com/soul7hu/WhisperDesktop/actions/runs/51862540587) both completed successfully on that same SHA. Reliability passed portable tests with AddressSanitizer/UBSan and Windows clean replay, source parity and build validation. Build Examples passed the Windows Release x64 application build and packaging.

The replay manifest correction is therefore confirmed. The earlier Reliability #658 failure remains in the history as a genuine clean-replay manifest omission; the fix was to add the new header path to the Patch 92B2B1 generator input patch, not merely the final expected-files list. The final source-parity gate was not weakened.

**Remaining 92B2B2B work:** the dialog still owns VAD detection/packing/fallback, packed and full-file inference orchestration, timeline/result handling, audio-verification coordination, uncertain-interval review publication and transcript writing. Do not mark the executor extraction complete or begin 92C headless startup yet.

**Next bounded extraction:** move the built-in VAD execution branch (Silero detection, plan decision, packed inference, fallback decision and packed-result timeline restoration) behind a WTL-free executor contract. Keep audio-review publication, audio verification and final serialization at the host boundary for this first move. Pass cancellation and progress through explicit job services; return typed outcome, segments/tokens, uncertain intervals and VAD notes rather than writing dialog fields. Preserve the existing VAD policy and timeline helpers exactly. Add focused tests for cancellation, detection failure, no-speech, insufficient savings, packed-run failure, no-word result and successful packed output before attempting the larger full-file/audio-verification extraction.


## December 26, 2026 — Patch 92B2B2B VAD executor extraction (implementation pending CI)

A second extraction slice moves the optional VAD accelerator path from `TranscribeDlg::transcribeBuiltin()` into the WTL-free `BuiltinVadExecutor` contract. The executor owns Silero detection, cancellation classification, speech-plan creation, packed PCM creation, built-in Whisper packed inference, full-file fallback decisions, result ownership, segment/token copying, source-timeline remapping, skipped-silence measurement and uncertain-interval remapping. The returned result retains the COM transcription object because copied segment/token text pointers are owned by that result.

The dialog remains the host: it translates typed fallback reasons into existing user-facing notes, appends uncertain-decode review items, obtains reader duration and timing diagnostics, coordinates audio verification, and serializes the selected output format. Full-file inference, callback routing, Whisper session lifetime, Vulkan/CrispASR paths and output transaction ownership are unchanged. The executor uses the existing loaded Whisper context and GPU path; Silero remains the existing CPU ONNX detector.

Existing Stage 3 portable tests cover VAD policy branches (detection cancellation/failure, no speech, insufficient savings, packed-run cancellation/failure, no-word fallback and successful packed result) plus packed/source timeline mapping, DTW sentinels and uncertain interval mapping. This extraction requires paired Reliability and Build Examples validation on one exact SHA. CI compilation is not a physical GPU/audio smoke test.


## December 26, 2026 — Patch 92B2B2B VAD executor accepted; next extraction

The VAD executor slice is accepted on implementation SHA `902307ddf16f6419daae87ced0d0f7bfa4e4967c`. Reliability [#666](https://github.com/soul7hu/WhisperDesktop/actions/runs/51867138885) and Build Examples [#286](https://github.com/soul7hu/WhisperDesktop/actions/runs/51867138921) both completed successfully on that exact SHA. Reliability passed portable AddressSanitizer/UBSan tests and Windows clean replay/source-parity/build validation; Build Examples passed the Windows Release x64 build and packaging. Branch head subsequently advanced by one patch-artifact-only canonicalization commit, `3c2f0fd7bbac60e54443dc37b7161a05b65df767`; no product source changed in that commit.

This accepts the VAD execution boundary only. It does not imply real-audio or physical-GPU validation, and it does not complete the dialog-independent built-in executor.

Next bounded slice: extract the remaining full-file built-in Whisper inference and result handling from `TranscribeDlg::transcribeBuiltin()` into the WTL-free execution boundary. First audit the exact remaining method and its direct dependencies, then define explicit request/result and host-service contracts for model/context access, cancellation/callback/progress, audio verification/review handoff and transcript serialization. Preserve the current DirectCompute inference, VAD fallback/reset behavior, callback router, segment/token ownership, word timestamps and output formats. Keep UI publication, output transaction/commit, Vulkan/CrispASR and resume workspace ownership host-side. Do not start 92C until the complete dialog-independent execution host is implemented and validated.


## December 26, 2026 — Patch 92B2B2B full-file inference boundary accepted

The next built-in extraction slice introduces the WTL-free `BuiltinWhisperFullFileExecutor`. It now owns the original full-file run-mode choice (`runFull` for word-level output, `runStreamed` otherwise), progress-sink construction, progress-tick accounting, uncertain-interval retrieval/copying and optional result retrieval. Its result retains the COM transcription object so segment/token text remains valid. The dialog still owns model reload/session construction, VAD orchestration and fallback notes, audio-verification coordination, review publication, timing diagnostics, transcript serialization and output transaction.

Paired validation passed on exact SHA `7e3a28b49c979d21e978cc114c3750fa3dd989c8`: Reliability [#669](https://github.com/soul7hu/WhisperDesktop/actions/runs/51870574487) and Build Examples [#289](https://github.com/soul7hu/WhisperDesktop/actions/runs/51870574529). Reliability passed portable ASan/UBSan, clean-source patch replay/exact source parity, Windows validation and optional Vulkan CLI builds. Build Examples passed the Windows Release x64 app build, both optional Vulkan CLI builds and packaging. This is CI evidence, not physical-GPU or real-audio validation.

Next bounded work: define the remaining explicit host-service seams for model reload/context configuration, cancellation and stage/progress events, audio-verification/review handoff and transcript serialization. Move only responsibilities that can be made WTL-free without taking UI publication or output transaction ownership into the executor. Preserve the existing VAD and full-file paths, result lifetimes, progress behavior, timestamps and output semantics. 92C remains blocked until the complete execution host is implemented and validated.


## December 26, 2026 — Built-in Whisper audio-verification decoder boundary

The Whisper audio re-decoder and audio-verification orchestration are now extracted into WTL-free `BuiltinWhisperAudioVerifier.h`. It owns the reusable Whisper context for clip re-decodes, the NoContext/translation/language parameters, clip-to-source timestamp offsets, token-confidence aggregation, energy/Silero speech-map combination and fail-closed `AudioVerify::Report` behavior. Both built-in Whisper and Vulkan transcription paths call the same extracted verifier. The dialog still owns audio source loading, verification preference, progress-stage display, review-item/clip publication, audit sidecar writing and warning notes.

Build Examples #291 failed with MSVC C3861 (`auditCues` identifier not found) at the Vulkan verification call. The same API subsequently passed paired validation #673/#293 on `3bc3336f56a098902aabe53c3bcc88b241e75369`, so the precise original cause is unconfirmed; do not record a missing call-site migration as a proven root cause. The final accepted commit gives the entry point the distinct name `verifyWithBuiltinWhisper`. Reliability #671 was cancelled as superseded, not counted as a failure.

Paired validation passed on exact SHA `d499e99588c1476f465527f5726e89399d16fccc`: Reliability [#672](https://github.com/soul7hu/WhisperDesktop/actions/runs/51873099653) and Build Examples [#292](https://github.com/soul7hu/WhisperDesktop/actions/runs/51873099658). Reliability passed portable ASan/UBSan, clean-source replay/exact source parity, Windows validation and optional Vulkan CLI builds. Build Examples passed the Windows Release x64 app, both optional Vulkan CLI builds and packaging. This is CI evidence only, not physical-GPU or real-audio verification.

Next: define the remaining WTL-free host-service contracts for model reload/context configuration, stage/progress/cancellation reporting, audio source loading and review/report publication, and transcript writing. Keep UI publication and the output transaction/commit boundary host-owned. Do not start 92C until the complete dialog-independent execution host is implemented and validated.


## December 26, 2026 — Built-in audio-verification extraction validated

The Vulkan/built-in audio re-decode implementation is now separated into the WTL-free `BuiltinWhisperAudioVerifier.h`. The component owns the per-clip Whisper decoder/context, clip PCM creation, inference parameters, segment/token confidence extraction and source-timeline remapping; the verifier coordinates energy/Silero speech maps, suspicious-cue verification, cancellation and fail-closed behavior. The dialog continues to own job-stage publication, audio-review item persistence, audit-report writing, fallback decisions and output commit. The entry point is named `verifyWithBuiltinWhisper`.

Validation accepted on exact SHA `0032c0c31fff95e68b1c9054abcd4a94e823caf2`:
- Reliability #674: success — portable tests with ASan/UBSan; clean-source patch replay/source parity; Windows x64 test build; DTW reference/word-boundary and capture-layout regression checks; ATL module/CComObject lifetime smoke test; optional whisper.cpp Vulkan and transcribe.cpp Vulkan CLI builds.
- Build Examples #294: success — Windows Release x64 app, whisper.cpp Vulkan tool, transcribe.cpp GGUF/Vulkan CLI, binary collection and release ZIP packaging.
- Earlier Build Examples #291 failed with MSVC C3861 at the new `auditCues` call. The same API subsequently passed paired runs #673/#293 on `3bc3336f56a098902aabe53c3bcc88b241e75369`; the final `0032c0c` commit gives the entry point a distinct explicit name and both final workflows passed. The original C3861 was not reproducible in the subsequent paired build, so do not claim a proven compiler root cause.
- Reliability #671 was cancelled after its portable sanitizer job passed; it is superseded by #673 and #674. Reliability #673 and Build Examples #293 both succeeded on their exact same SHA `3bc3336f56a098902aabe53c3bcc88b241e75369`.

CI does not establish physical GPU/audio smoke-test results. Next: continue with the remaining host-service boundaries (model/context setup, progress/cancellation, audio-review publication and transcript/output services) without moving WTL publication or output transaction ownership into the executor. 92C remains blocked.

## December 26, 2026 — Next bounded slice: explicit built-in host-service contract

The current source audit confirms these remaining dialog responsibilities:
- Model/session setup: `appState.reloadModel()`, model access, `BuiltinWhisperParams::Configuration`, session initialization/reset.
- Execution coordination: cancellation reads, callback-router access, progress ticks/callbacks and job-stage messages.
- Verification/review host work: loading source PCM when needed, audio-verification preference, report sidecar writing, review item/clip persistence and uncertain-interval review publication.
- Output: Text/TextTimestamps/SubRip/WebVTT already use the WTL-free `TranscriptSerializer`; SubRipWords still depends on DTW word-boundary resolution and dialog-owned file writing.
- The dialog and output transaction remain authoritative for UI publication, destination selection, atomic commit/replace and cancellation-before-commit behavior.

Next implementation slice should introduce a small WTL-free execution-host contract first, limited to model reload/access, cancellation state, execution-event callbacks, progress and neutral stage notifications. Adapt the dialog as its host without changing execution behavior. Do not mix review-file persistence or transcript output into this first interface; design those as separate host contracts after the execution contract is validated. Preserve the existing callback router and COM lifetimes. Add focused portable contract tests where possible, then require the paired Reliability and Build Examples workflows on one exact SHA. 92C remains blocked.


## December 26, 2026 — Built-in host-services contract, first slice accepted

A WTL-free `IBuiltinWhisperHostServices` contract is now defined in `BuiltinWhisperHostServices.h`. The dialog implements the host adapter and currently supplies model reload/owned COM model access, cancellation state, the existing execution-event router, progress reporting and neutral stage notifications. `BuiltinWhisperSession` now has an initialization overload that obtains its model through the host contract; `transcribeBuiltin` uses the host for startup stage, execution-event configuration and its initial cancellation check. Existing model/context lifetime, callback router and UI behavior are preserved.

This is deliberately only the first host-service slice. Existing executor paths still receive some cancellation/progress values directly; migrate those in later bounded steps. Audio source loading, review/report persistence, uncertain-interval publication, transcript serialization and output transaction remain dialog/host responsibilities. The contract does not expose WTL types.

Paired validation passed on exact SHA `ed92b57e162e9bb5205d4096b3cfbba0ec62002b`:
- Reliability #678 (`51878689867`): **success** — portable ASan/UBSan, clean replay/source parity, Windows x64 validation, DTW regressions, ATL lifetime smoke test and both optional Vulkan CLI builds.
- Build Examples #298 (`51878689889`): **success** — Windows Release x64 app, both optional Vulkan CLI builds and release packaging.
No physical GPU or real-audio smoke test is implied.

Next: route the remaining full-file and VAD executor cancellation/progress/event plumbing through this host contract, preserving the existing callback router and progress tick semantics. Then define separate host contracts for audio review/report publication and transcript writing. 92C remains blocked.


## December 26, 2026 — Built-in execution host-service migration accepted

The first host-service contract is now used by the execution components, not merely declared. `IBuiltinWhisperHostServices` supplies:
- Model reload and an owned COM model reference.
- Cancellation query and the cancellation atomic used by Silero.
- Existing `IEngineExecutionEvents` router access.
- The Whisper progress callback and progress-tick storage.
- Neutral built-in stage notifications.

`BuiltinWhisperSession` obtains the model through the host. `BuiltinVadExecutor` obtains cancellation and progress state through the host. `BuiltinWhisperFullFileExecutor` obtains the streamed progress callback/user-data and word-level progress ticks through the host. `BuiltinWhisperAudioVerifier` obtains cancellation through the same contract. `TranscribeDlg` implements the adapter; UI stage mapping remains inside it. The Vulkan path still uses its existing orchestration and only uses the host contract when invoking the shared verifier.

Paired validation passed on exact SHA `69c15bf0c68eb42dec6e10b8ed71259f737130a2`:
- Reliability #681 (`51880185845`): **success** — portable ASan/UBSan, clean replay/source parity, Windows x64 test build, DTW regression tests, ATL lifetime smoke test and both optional Vulkan CLI builds.
- Build Examples #301 (`51880185848`): **success** — Windows Release x64 app, both optional Vulkan CLI builds and release packaging.
No physical GPU or real-audio smoke test is implied.

Next bounded slice: define separate WTL-free host contracts for audio-review/uncertain-interval publication and audit sidecar persistence, then extract the remaining SubRipWords writer/host output seam without changing DTW word-boundary behavior or output transaction ownership. 92C remains blocked.


## December 26, 2026 — Review/report host-service boundary validated

Implementation SHA: `a9e979c6a09853328a87b8907ae4295236e6fc5b`.

A separate WTL-free `ITranscriptionReviewServices` contract is now defined alongside `IBuiltinWhisperHostServices` in `Examples/WhisperDesktop/BuiltinWhisperHostServices.h`. `TranscribeDlg` implements the adapter. Existing verification-review publication, uncertain-interval publication and audit-report persistence calls route through the service methods. Both built-in Whisper and Vulkan orchestration continue to use the same host-owned publication/persistence behavior. Review item data, preview-clip folder, job identity, staging output path, audit format and helper logic remain unchanged. Output transaction and commit ownership remain in the dialog/host. This is a contract/routing boundary, not a relocation of persistence logic out of `TranscribeDlg`; no WTL types are exposed by the interface.

Paired exact-SHA validation:
- Reliability #683 (`51885055765`): **success** — both jobs completed successfully, including portable sanitizer/replay/source-parity and Windows validation/build job.
- Build Examples #303 (`51885055679`): **success** — Windows Release x64 build and packaging job completed successfully.
- Both workflows tested the exact same implementation SHA above.

No physical GPU or real-audio smoke test is implied. Next bounded slice: inspect and extract the `SubRipWords` word-grouping/timing-resolution logic into a WTL-free seam, preserving DTW intervals, fallback timing, leading-space handling, CJK token grouping, special tokens, existing `printTime` formatting and UTF-8 BOM/output behavior. Keep the output transaction and final file commit host-owned. 92C remains blocked.


## December 26, 2026 — SubRipWords extraction and regression evidence reconciled

SubRip word grouping and timing resolution were extracted into the WTL-free Examples/WhisperDesktop/TranscriptSerializer.h helper. TranscribeDlg::writeSubRipWords retains UTF-8 BOM emission, file writes, existing printTime formatting and the output transaction boundary. The helper preserves DTW/fallback timing, CJK token boundaries, special-token handling and leading-space/tab trimming. Both VAD and full-file result paths continue to use the word serializer.

Implementation history:
- 66ab7a86cf09ed334a08cdaa376ae9381a54aa5a: initial SubRipWords extraction and regression tests.
- Reliability #690 (51929120580) failed on the word-cue regression. The diagnostic proved the fixture contained the two literal characters backslash and t, not a tab. Serializer behavior was correct; the fixture was wrong.
- 6e0a389e8cb98de47aadb907a5732270840d3032: corrected leading-space fixture. Reliability #702 (51932338073) and Build Examples #322 (51932338062) both passed on this exact SHA.
- The #702/#322 pass did not prove leading-tab coverage. db569e83b67604c4c44c0b11b17334e89a038eaa added an independent leading-tab case using the C++ hexadecimal escape.
- Reliability #704 (51933931883) was cancelled after its sanitizer job passed and while the Windows job was still in optional Vulkan setup/build. It had no failed job/step; later branch pushes superseded it.
- Build Examples #324 (51933931873) completed successfully on exact SHA db569e83b67604c4c44c0b11b17334e89a038eaa. Its Release x64 build and both optional Vulkan CLIs passed. The release artifact was inspected; see TESTING-STATUS.md.

The SubRipWords code is accepted at implementation level, but its final exact-SHA paired CI closure is carried forward to the current coordinator/lifecycle validation pair. Do not describe #704 as passed.

## December 26, 2026 — WTL-free planning/dispatch coordinator integrated

Implementation:
- 8b59eeafb765aa6af44498779e69087749cd0895: added Examples/WhisperDesktop/EngineExecutionCoordinator.h, a WTL-free composition of the existing planner, adapter registry and dispatcher.
- 45b8b22dc59726b2d3592dae0a041a42c888da13: integrated it into TranscribeDlg::transcribe(). The dialog retains Windows media/model discovery, UI diagnostics and backend host callbacks; the coordinator owns plan notification, callback adapter registration, dispatch and fallback policy.
- 389b8323cd57436af81176a4f14e98856f9a2601: added coordinator composition tests for unsupported-only fallback, explicit format/output rejection, exact five-minute and unknown-duration planning, unavailable Vulkan selection, cancellation suppression, reusable PCM, failed result and reader preparation failure.
- 2bba9cf6693a9c354a10fa2902b4bd98923a43e0: clean-replay Patch 93 manifest now includes ManagementLayer.h, EngineExecutionContext.h, ManagementLayerTests.cpp and the new coordinator header, so those later edits are regenerated from the post-92B2B1 base instead of being omitted from clean replay.

The coordinator delegates to existing planEngine, EngineAdapterRegistry and EngineDispatch; it does not duplicate those frameworks. Auto Vulkan retains model-format/engine-availability checks, output requirement, word-timestamp restriction and known duration >= five minutes. Explicit Vulkan incompatibility is a hard preflight failure. Only a Vulkan Unsupported result may fallback; cancellation and Failed never fallback. Reader reopen occurs only when no reusable full PCM buffer exists. Output staging/publication remains with TranscriptionJobRunner and OutputTransaction.

## December 26, 2026 — JobCoordinator is now the sole cancellation/commit authority

The previous EngineExecutionContext duplicated the JobCoordinator state machine in private atomics. That duplication created a double-transition hazard: the runner had already entered Committing before the dialog's commit-boundary callback asked the context to enter Committing independently. The same duplication existed on Stop.

Implementation:
- 5d67504d17eaf3db87816465ec8c3cd2b031764d: JobCoordinator now exposes job-ID-scoped snapshots, latches cancellation through terminal Stopped, and treats repeated beginCommit for the same Committing job as idempotent.
- 67ce8bf7cdffd211d320eb3bdf7df774373ba9d3: EngineExecutionContext no longer owns execution-state/cancellation atomics; state queries and transitions delegate to JobCoordinator by immutable job ID, while event forwarding remains.
- 61eb88a6d2dbbc9429c04423f293ea3a6e1dc8db: dialog construction/cancellation/state queries use the coordinator-backed context and remove the duplicate context start transition.
- 92deab46e0cf764e1f4d1c6202e167204034c4d0 and 389b8323cd57436af81176a4f14e98856f9a2601: tests cover stale job IDs, cancellation latching, idempotent commit, event suppression, and a repeated cancel-versus-commit race.

This is a lifecycle ownership consolidation, not yet a WTL-independent concrete execution host. The engine callbacks still capture dialog-owned COM/Media Foundation/audio/output state. The dialog remains the Windows host. 92C headless startup remains explicitly blocked.

## Confirmed scope and next boundary

- Bundled first-class transcription engines remain exactly built-in Whisper, classic whisper.cpp Vulkan and transcribe.cpp/GGUF Vulkan. No Whisper model weights are bundled. The required Silero VAD ONNX file is bundled.
- CrispASR is not an approved bundled engine. Its legacy compatibility code must not expand the packaged engine set.
- Keep GPU execution paths; no accidental CPU fallback. Local CUDA-folder recursive discovery, dependency/version/architecture inspection and selective DLL loading remain pending. A folder alone is not evidence that a CUDA engine is usable.
- Product version remains 1.0.0 on master. Preserve English UI and Persian RTL corrections. Rust migration remains out of scope.
- Next substantial extraction: replace dialog-capturing engine lambdas with an owned, WTL-free execution host and concrete host-owned adapters. Move model/media/VAD/workspace/process/review/progress/output services behind narrow host contracts, preserve COM/event-sink lifetime, and keep TranscriptionJobRunner/OutputTransaction as the publication boundary. Do not mark 92C headless startup complete until a headless host can execute without constructing TranscribeDlg or WTL.


## December 26, 2026 — Coordinator integration coverage extended

The coordinator integration suite was extended in commit db73bd815a2b24a926ab33c2d5de5d93e6158b3b to cover GGUF auto-selection to transcribe.cpp Vulkan, cancellation already requested before dispatch, and exceptions crossing the host callback boundary. The existing test suite also covers the five-minute duration boundary, unknown duration, output requirement, unavailable Vulkan engine, Unsupported-only fallback, cancellation during execution, reusable PCM versus reader reopen, failed engine results, and fallback input preparation failure.

The coordinator remains a WTL-free policy/composition layer. Concrete engine callbacks still capture dialog-owned COM/Media Foundation and output objects, so the next execution-host milestone remains pending and 92C headless startup remains blocked. The exact-SHA paired CI run for the current source and documentation checkpoint is required before accepting this extension.


## December 26, 2026 — Patch 94: job-scoped Vulkan execution host

Implementation commit: `dbd703da250bba79cab07f7bdcf63b09d75b8713`.

Changed areas:
- Added `Examples/WhisperDesktop/VulkanExecutionHost.h`, a WTL-free request/services/result boundary.
- Integrated a job-scoped host in `TranscribeDlg::poolCallback`; the host now owns the Vulkan workspace lease until the job runner finishes and releases/cleans it according to transcript publication.
- Moved model release/restore, one-shot classic/GGUF process execution, long-recording chunk/resume execution, result cues/diagnostics and workspace cleanup into the host.
- Added ATL integration coverage for one-shot execution, chunked execution, model release/restore order, cancellation, restore failure and successful workspace cleanup.
- The host's callbacks remain implemented by the dialog adapter; they still bridge to COM model state, progress/stages and process launching. This is a concrete extraction, not a fully WTL-independent application execution host.

Validation/failure history:
- Reliability #51967046161 and Build Examples #51967046125 failed in Windows compilation. The adapter attempted to construct a `CancellationToken` from the chunk runner's const atomic reference and used a mismatched process callback. Commit `abc56c3db9e3c4b77011d3bd076d56ee88b4dcb5` forwards the original job token and uses the exact line-handler type.
- Reliability #51967508957 then passed sanitizer/portable checks and DTW regressions but failed ATL assertions in the new host integration tests. The fixtures contained literal backslash-n rather than line breaks, and the chunk test used a 1 ms WAV with a 0.5 ms maximum chunk duration.
- Commit `003c3286735e0b3155026f3b799876c11738bb11` corrects those fixtures: 100-second WAV, 60-second maximum chunk duration, 10-second overlap, valid SRT timestamps and process-line callback coverage. The exact-SHA pair #51968505543/#51968505563 was still running at this checkpoint.
- Build Examples #51967509040 on `abc56c3...` was still running after the main application build and classic Vulkan CLI build; the transcribe.cpp GGUF CLI was in progress.

The cancellation/commit authority remains JobCoordinator. Output staging/publication remains owned by TranscriptionJobRunner/OutputTransaction. Preserve cancellation-versus-commit arbitration and do not clean resumable workspaces before successful publication.

## December 26, 2026 — Patch 95: Vulkan VAD audio preparation

Implementation commit: `f3bea89e287528aa6574cfecdc17372f576a7492`.

- Added `Examples/WhisperDesktop/VulkanAudioPreparation.h`, a WTL-free backend helper with an injected Silero detector service.
- It owns VAD enablement, cancellation handling, detected speech regions, `VadPlan` construction, the packed PCM buffer, source-timeline mapping and the existing user-facing VAD notes.
- `TranscribeDlg::transcribeVulkan` now delegates that policy and keeps the result alive until the temporary WAV has been written; the existing audio verifier still receives the original detected speech regions.
- ATL fake-detector tests cover VAD disabled, long-silence compaction, detector failure/fail-open behavior, no speech, savings below ten percent, and cancellation.
- The implementation preserves the previous 10% savings threshold and all existing note text. Detector failure remains fail-open to full-recording transcription. Cancellation suppresses later work.
- Reliability #51968116212 and Build Examples #51968116174 were still in progress at this checkpoint. The sanitizer sub-job had succeeded; Windows validation and Release packaging had not yet completed.

## December 26, 2026 — Mandatory three-engine release packaging

Workflow commit: `733e909a8edc58c97fbac86aceeb4bf2c4d597dd`.

- Both classic whisper.cpp Vulkan and transcribe.cpp/GGUF Vulkan CLI builds now run on every Build Examples event, including master. They no longer use `continue-on-error` or branch conditions that could omit them.
- Classic CLI `--help` and the existing GGUF CLI `--help` smoke checks must succeed.
- Collection fails if either CLI is absent. `engines.manifest` must contain exactly the two approved CLI paths and valid SHA-256 values.
- Release ZIP validation requires the built-in app/Whisper DLL, both Vulkan CLIs, Silero VAD and the manifest; it rejects model weights, extra ONNX models and CrispASR executables.
- The executable inventory must be exactly `WhisperDesktop.exe`, `vulkan/whisper-cli.exe` and `gguf-vulkan/transcribe-cli.exe`.
- The validator hashes the actual CLI entries inside `WhisperDesktop.zip`, verifies those hashes against the manifest, verifies the ZIP's Silero VAD entry against the pinned source hash, and checks that the ZIP manifest equals the validated staging manifest. Existing outer ZIP checksums remain generated and uploaded.
- Reliability #51968735683 and Build Examples #51968735644 were in progress at this checkpoint. The later Upstream update watch generated bot commit `02321517c5c300f3ba7d0cca7721bfe2e814203d`, which canonicalizes Patch 88 from the post-Patch-87 source. That bot commit is an ancestor of the next documentation checkpoint and must be included in exact-HEAD validation.

## December 26, 2026 — Cumulative validation and remaining execution-host boundary

The successful pairs on `b3dbc971...` (#51962417543/#51962417558) and `b17a3a70...` (#51963472651/#51963472636) establish that the coordinator/lifecycle work and the no-cancel workflow policy were validated on exact SHAs. Later descendant runs are retained rather than cancelled; they build cumulative descendants.

Reliability and Build Examples now explicitly check out `${{ github.sha }}` with `fetch-depth: 0`. Reliability replays the cumulative patch stack from its pinned clean base and checks exact source parity. Build Examples builds the complete checked-out commit. Neither workflow has a concurrency cancellation group.

SubRipWords remains implementation-complete but is not formally closed until the explicit real-tab regression is included in a successful exact-SHA pair. The earlier #704 cancellation is not a failure, but it is not a pass.

92C headless startup remains blocked. The next substantial extraction is the Media Foundation audio-reader/WAV writer and temporary audio-file ownership, followed by the remaining verification/review/output host responsibilities. Keep the three-engine product policy, no model weights, bundled Silero VAD, GPU paths, product version 1.0.0, English UI, Persian RTL and future selective CUDA dependency discovery unchanged.


## December 26, 2026 — Patch 95 regression correction: preserve VAD note prefix

Reliability #51968116212 on `f3bea89...`, #51968505543 on `003c328...` and #51968735683 on `733e909...` all passed sanitizer and the preceding Windows checks, then failed one ATL assertion: `prepared.notes.find(L"Speech detection skipped ") == 0`. The existing note intentionally begins with a newline, so the correct position is 1. This was a test expectation error, not a production behavior regression. The test now explicitly documents and checks the leading newline. No note formatting or runtime behavior was changed.


## December 26, 2026 — Patch 96: WTL-free Vulkan audio-input host

Patch 96 moves temporary audio preparation and temporary WAV ownership out of `TranscribeDlg`.

- Added `VulkanAudioInputHost.h`, a WTL-free host using standard C++, Win32, ATL file/COM primitives and Media Foundation interfaces.
- A GUID-named workspace owns temporary Vulkan audio files and cleans them up through RAII, including nested content while avoiding traversal through reparse points.
- PCM-to-16 kHz mono PCM16 WAV writing, Media Foundation source-reader streaming/resampling with the existing mono/stereo policy, cancellation/progress reporting and WAV sample loading now live behind the host.
- Vulkan preserves its reusable full-buffer path and VAD-packed PCM selection; it uses the Media Foundation reader path only when no reusable full PCM buffer exists. The classic output prefix retains its directory separator; GGUF input list and model alias stay within the job workspace.
- The CrispASR legacy GUI-only path delegates to the shared WAV writer through a narrow adapter. CrispASR remains excluded from the standard package.
- Windows ATL tests cover PCM round-trip, Media Foundation conversion, sample count/progress, pre-start cancellation and explicit/destructor-driven workspace cleanup.
- Reliability replay now applies Patch 96 after Patch 95 from a committed file-path manifest, then checks the cumulative branch source for exact parity.

Implementation is pending exact-SHA CI. Do not accept Patch 96 until Reliability and Build Examples both pass on its exact cumulative HEAD, including ATL tests, sanitizers, both approved Vulkan CLI builds and actual package inspection.

Next boundary: move Vulkan audio verification, review/report persistence and transcript-result publication behind host-owned service contracts. Preserve COM model/session ownership, callback/event-sink lifetime, JobCoordinator cancellation/commit arbitration and OutputTransaction. 92C headless startup remains blocked until the complete execution host is genuinely WTL-independent.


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


## December 26, 2026 — job-owned cancellation and paired validation checkpoint

Live branch HEAD is `17147ba535794e2e786f98e08440a1ca1a584f66` (parent `599c2d12a7996a2a96de2fc741bae149b3c3a643`). The implementation now uses one shared cancellation state per accepted job. `JobCoordinator::beginJob()` creates it; the returned `CancellationToken` retains ownership, and both `EngineExecutionContext` and `VulkanJobServices` carry the token by value. `TranscribeArgs::cancelRequested` is removed. Stale tokens retain their own job state and cannot alias a later job. Allocation failure returns an empty job handle. Copy/move ownership is explicit; no `const_cast` or raw cancellation pointer accessor is used.

The job service also owns COM references for audio-reader/full-buffer/source-reader inputs, review-host state, callback adapters and the job staging-file adapter. The executor continues to call the existing `VulkanOutputCoordinator` and `VulkanOutputReview`; no duplicate output/result coordinator was added. Existing WAV cancellation checks and output flush-failure propagation remain in place and are covered by ATL tests.

The following exact-SHA pair passed on `17147ba535794e2e786f98e08440a1ca1a584f66`:
- Reliability #52007578256: portable ASan/UBSan, Windows source replay/parity, ATL/CComObject smoke test, app build, both Vulkan CLI builds and uploads all succeeded.
- Build Examples #52007578215: Release x64 app, classic whisper.cpp Vulkan, transcribe.cpp/GGUF Vulkan, package verification and artifact uploads all succeeded.

The package was downloaded and inspected. It contains the built-in app, both approved Vulkan CLI engines, ONNX Runtime and the pinned Silero VAD model; no Whisper `.bin`/`.gguf` weights, CrispASR or Parakeet files are present. Engine-manifest hashes, pinned Silero hash and both nested ZIP checksums match. Release resource version check confirms 1.0.0.0. See the latest `TESTING-STATUS.md` entry for exact artifact IDs and hashes.

Recent failed runs were resolved, not discarded: ATL include/link integration (#51997382781, #51999704753, #51999998607); ATL API/fixture compile issues (#52000317310, #52001054099, #52004105829, #52004389208, #52005383592, #52005424575); executor success-fixture output status (#52002219469, #52002323537); patch manifest omissions (#52002792794, #52002934060, #52006900146); stale writer test API (#52003328862); old cancellation API call sites (#52006610292, #52006688007, #52006777592); and namespace qualification (#52007222558, #52007432407). Detailed causes and exact fixes are recorded in `overhaul.md` and `TESTING-STATUS.md`.

### Next architecture boundary

The next implementation milestone is not another coordinator. It is the remaining adapter/ownership extraction from `TranscribeDlg`: move engine request construction, callback wiring and result mapping out of `TranscribeDlg::transcribe()`/ `transcribeVulkan()` into a job-scoped execution host. The host must own the model-session adapter, event sink, COM/audio readers and buffers, review service, staging writer and execution workspaces through review/audit/commit. The dialog should only create the job request, consume generic events and display the result. Reuse `EngineExecutionCoordinator`, `VulkanJobExecutor`, `VulkanJobServices`, `VulkanOutputCoordinator`, `TranscriptionJobRunner` and `OutputTransaction`.

92C remains blocked until no invoked service depends on `TranscribeDlg`, WTL controls or dialog-capturing callbacks. No physical GPU/audio test is implied by CI success.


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

## Architecture checkpoint — 2026-12-26 — EngineJobHost vertical slice

### New boundary
EngineJobHost.h is a WTL-free synchronous orchestration layer. IEngineJobServices supplies concrete backend operations; EngineJobHost::run builds the immutable request, wires existing callbacks, calls EngineExecutionCoordinator, and maps the neutral result. No service reference or invocation is retained after the synchronous call.

### Dialog adapter
TranscribeDlg::EngineJobServicesAdapter is a private nested adapter defined in TranscribeDlg.cpp. It delegates to existing built-in, Vulkan and Crisp compatibility methods, reopens the Media Foundation reader for fallback when no reusable PCM buffer exists, refreshes VulkanJobServices audio owners, and preserves planned-engine/stage/reason notifications. The dialog no longer owns callback assembly or coordinator result mapping in TranscribeDlg::transcribe.

### Tests
testEngineJobHost() exercises real EngineExecutionCoordinator dispatch with fake services: Auto Classic Vulkan fallback, reusable-buffer fallback, GGUF Vulkan selection, explicit model-format rejection, Crisp compatibility, built-in native-code preservation, Legacy Crisp/Builtin paths, cancellation before/during callbacks, and fallback preparation failure. The portable ASan/UBSan job passed.

### Still outside this boundary
TranscribeDlg::poolCallback still owns model-session setup, VulkanExecutionHost, VulkanJobServices, OutputTransaction, output file and RunnerServices. The adapter borrows these objects for a synchronous call. EngineExecutionContext and VulkanJobServices still use the dialog-backed event sink; this does not close 92C.

### Next architectural question
Next slice: introduce a WTL-free TranscriptionJobHost that owns OutputTransaction, the no-output CAtlFile, final-path snapshot, RunnerServices callback composition and the synchronous TranscriptionJobRunner::run call. Keep a narrow TranscribeDlg::TranscriptionJobServicesAdapter for execute(CAtlFile&), outputUnits(), final-path/staging-path propagation, commit-boundary UI, audit warning, event and resource-release callbacks.
Preserve RunnerServices callback order and releaseResources exactly once, including pre-run exceptions/jobId==0. Snapshot and notify the final path before calling Runner when hasOutput is true; otherwise a cancellation accepted before beginOutput can restore an empty path. Do not change no-output behavior.
Add ATL host tests for pre-cancel/final-path preservation, beginOutput failure, execute failure cleanup, cancellation before commit, successful transcript/audit publication, publish failure, audit warning, staging cleanup and callback order. Existing portable TranscriptionJobRunner tests already cover most state-machine cases; avoid duplicating them.
Keep AppStateVulkanModelSession, VulkanExecutionHost, VulkanJobServices, review host and the dialog-backed event sink outside this slice. 92C remains blocked until those dependencies and callbacks no longer reach TranscribeDlg. Reuse VulkanOutputCoordinator; do not create VulkanTranscriptResultHost.

Exact-head verification: Release run #52016835250 and Reliability run #52016835255 both completed successfully on source commit 3e741c50458652fe44d5e87f77692c7c0ef10be5. The guard-commit pair #52015909973/#52015909959 also completed successfully.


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


## Patch 112 accepted and Patch 113 runtime-probe extraction — 2026-12-27

Patch 112's WTL-free Vulkan request/execution host is validated on exact HEAD `6b16f60d6b846847c3a00b1a4ac286a3dc18e4f0`; paired Reliability/Build Examples runs and the three-engine package inventory are recorded in `overhaul.md` and `TESTING-STATUS.md`. The current Patch 113 slice moves model-format and packaged Vulkan-engine probing behind a WTL-free host. It must preserve the existing `WindowsEngineBinaryLocator`/manifest-hash path, selected-format reason text, duration facts and EngineJobHost inputs. This is not the 92C headless boundary: the dialog still owns audio opening, UI event routing, and other job-scoped service callbacks. The next architecture stages remain service/event-sink decoupling, audio verification/review/output ownership, then 92C/92D.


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

The WTL-free `ITranscriptionJobObserver` now owns transaction/output notifications; `ITranscriptionJobServices` is limited to execution/output units. `TranscriptionJobServicesAdapter::execute()` still calls `dialog_.transcribe()`; Patch 116 targets that remaining WTL execution boundary. Keep `TranscriptionJobHost`, `TranscriptionJobRunner` and `OutputTransaction` authoritative; preserve final-path snapshot before cancellation, staging path/audit path updates, begin/publish failures, audit warning semantics, commit boundary ordering, releaseResourcesOnce behavior, diagnostic routing, and the worker/UI wait boundary. Add fake observer tests for ordering and resource release. A following slice must move the body of `TranscribeDlg::transcribe` behind a WTL-free engine-job execution host; do not claim 92C headless startup is complete until `TranscriptionJobServicesAdapter` no longer calls the dialog. Preserve the current `VulkanJobContext` lifetime and reviewSnapshot ownership when doing so.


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

## Patch 117 design checkpoint — historical proposal, implemented and validated below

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


## Patch 117 — engine services, WTL result bridge and legacy callback

Patch 117 moves the core engine-service adapter out of `TranscribeDlg.cpp` into WTL-free `EngineJobExecutionServicesAdapter.h`. It maps immutable configuration and the prepared reader/PCM snapshot to the existing built-in and Vulkan hosts, and maps their neutral results to the WTL-free observer contract. It delegates to the authoritative `BuiltinWhisperExecutionHost`, `VulkanJobExecutionHost`, `VulkanJobExecutor`, and `VulkanJobServices`; it does not create another executor, transaction or output coordinator.

The service contracts are now split:
- `IEngineJobServices`: built-in Whisper, Vulkan, and builtin fallback only.
- `ILegacyEngineJobServices`: optional external compatibility callback, borrowed only during synchronous `EngineJobHost::run()`.
- `EngineJobUiObserverAdapter`: dialog-owned WTL result/notification bridge.
- `LegacyCrispAsrAdapter`: dialog-owned WTL compatibility adapter, passed only for Crisp/legacy settings. It is not a bundled engine.

The first source SHA `ba3ef74f990c639b14515529416657bf077e9ede` failed Reliability #52132666749 and Build Examples #52132666739. Root causes were an unupdated portable test fake still overriding the removed core Crisp method and an unqualified reference to the namespaced new adapter in `TranscribeDlg.cpp`; subsequent `CA2W` diagnostics were cascading. The correction SHA `293b8b4f189aceb2dc09c5db588a3d481ff67db1` separates the portable legacy fake, qualifies the adapter, adds cancellation assertions and normalizes project-filter line endings.

Corrected exact-SHA pair #52133352239 / #52133352206 is pending on `293b8b4...`. Patch 117 remains provisional until Windows/ATL, portable ASan/UBSan, both Vulkan engine builds and package verification pass. The remaining 92C boundary is still `TranscriptionJobServicesAdapter` plus dialog-owned runtime/model-session/service composition; remove that dependency next while preserving callback and model-session lifetimes. 92D integrated acceptance remains separate.



## Patch 117 — validated implementation and package evidence — 2026-12-27

Implementation commit `ba3ef74f990c639b14515529416657bf077e9ede`; corrected source checkpoint `293b8b4f189aceb2dc09c5db588a3d481ff67db1`. Exact paired Reliability #52133352239 and Build Examples #52133352206 both passed on the corrected SHA.

The core service mapping is now in WTL-free `EngineJobExecutionServicesAdapter.h`; it delegates to `BuiltinWhisperExecutionHost`, `VulkanJobExecutionHost`, `VulkanJobExecutor` and `VulkanJobServices`. Core `IEngineJobServices` has only built-in/Vulkan/fallback operations. Optional `ILegacyEngineJobServices` carries external compatibility; dialog-only `LegacyCrispAsrAdapter` is passed only for Crisp/legacy settings. `EngineJobUiObserverAdapter` remains the WTL result bridge. The execution adapter borrows COM/audio/job objects synchronously; it does not retain them or duplicate execution/output policy.

The first SHA `ba3ef74...` failed #52132666749 and #52132666739. Portable fixture still overrode the removed core Crisp method; Windows call site failed to qualify the new namespaced adapter, producing cascading conversion errors. Correction `293b8b4...` fixed the fixture split, qualified the adapter, added cancellation coverage, normalized project filters and included the portable test file in Patch 117 replay metadata. No corrected-pair failure remains.

Release artifact `17985803975` was downloaded and inspected (39,739,943 bytes; outer SHA-256 `9063cfeaea813f194d6170d68b5240bb4efde45f6e412c68cd9490a1334c8373`). Nested app ZIP hash `7d1a0028fd8e874d89cd9ad02bc6004d7d471661b20c68fcbe32b4c843c4327f` and main ZIP hash `4921e0e1689b8e0852cd6885c5a99cee1c6987988802c2a23346901db5eb1112` match `SHA256SUMS.txt`. The app ZIP has 15 entries. Manifest hashes match classic Vulkan `15fd35a411101a5b8430c28f01da41eb996ee425059b3b409726c705ce057cb0` and GGUF Vulkan `0a24552b201ca0747275c944bf3a2286babc8716d861e471e6aa317d6a99f8a1`. Silero VAD SHA-256 is `1a153a22f4509e292a94e67d6f9b85e8deb25b4988682b7e174c65279d8788e3`; no `.bin`/`.gguf` weights or CrispASR paths were found.

### Remaining 92C boundary

- `TranscriptionJobServicesAdapter` still captures `TranscribeDlg&` for dialog result state, error mapping, `activeExecutionContext`, preparation callbacks and `outputUnits()`.
- `poolCallback` still composes the AppState-backed model-session factory, `VulkanJobContext`, review snapshot, and UI service/observer adapters.
- `EngineExecutionContext` forwards callbacks through a borrowed `IEngineExecutionEvents*`; `TranscribeDlg` currently implements that interface. `VulkanJobServices` also borrows its model session, event sink and transcript-file owner. Preserve those lifetimes and the callback cancellation gates.
- `TranscriptionJobHost`, `TranscriptionJobRunner` and `OutputTransaction` remain authoritative for transaction lifecycle, cancellation/commit arbitration, publication and cleanup. The next slice should move execution/preparation/result ownership into a WTL-free service/result object, then extract job-context/service composition and the actual headless startup path. Do not mark 92C complete merely because one adapter becomes WTL-free.


## Patch 118 — WTL-free concrete transcription-job service (source candidate)

Implementation commit `c3ded3f60326486c55b996067a625ba38a3114a5` adds `TranscriptionJobExecutionServices.h`. This component owns `EngineJobExecutionHost::Prepared` state, performs preparation, creates engine services through injected factories, invokes the existing `EngineJobExecutionHost::run`/ `EngineJobHost` path, and publishes a neutral result to an injected observer. It is WTL-free and can be constructed in ATL tests without `TranscribeDlg`. It reuses existing execution and transaction boundaries.

Correction commits:
- `7a8d5624c6859f15500cdacc851cd593ec7334e6`: corrected nested UI observer name and mutable prepared factory access; first build still failed because the observer contract was inadvertently changed to mutable.
- `9da6f66c6fd684a995245c67676f72707aa08ee4`: restored `onPrepared(const Prepared&)` while preserving mutable prepared references only for engine/legacy factories.

The exact-SHA pair on `9da6f66...` is Reliability #52140329898 and Build Examples #52140329831. Portable ASan/UBSan, ATL/CComObject and application compilation have passed so far; classic Vulkan CLI builds were active at the last inspection. Patch 118 remains pending until both workflows finish and artifacts are inspected.

The first failures are retained in the testing ledger: the initial source used a namespace-qualified name for a nested dialog class and passed const prepared COM pointers to adapters requiring mutable references; the first correction then broke the const observer override. The current correction addresses those compiler diagnostics.

### Remaining 92C composition boundary

The worker's `poolCallback` still creates the AppState-backed model-session factory and `VulkanJobContext`, wires preparation and engine factories, and creates UI result/transaction observers. `EngineExecutionContext` still forwards events to a raw `IEngineExecutionEvents*` implemented directly by `TranscribeDlg`. The optional Crisp adapter also calls the dialog's legacy implementation. Extract job-context/service composition and make the event sink an injected adapter (with a no-op/headless implementation) so the invoked graph can be constructed and executed without a dialog. Preserve the existing COM/ATL, PCM, cancellation, output, review/audit, HRESULT and callback lifetimes. No duplicate executor, output coordinator or transaction is permitted.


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



## CUDA backend and bundled Silero VAD — 2026-12-28

The classic whisper.cpp CUDA choice is now present in the TranscribeDlg selector and headless CLI. It remains a backend variant of the classic GGML engine, not a fourth engine. EngineBinaryIdentity marks it Planned; no CUDA CLI is built or packaged, and VulkanJobExecutor fails closed before the Vulkan command/result path. The next CUDA implementation must use a separate adapter and exact pinned whisper.cpp v1.9.6 CLI contract (`--device`, `--threads`, `--model`, `--file`, `--output-file`, `--output-srt`; do not pass `--no-gpu`). The CUDA runtime resolver inspects the PE import closure, x64 architecture, core DLL versions, driver API and device list, then limits the child PATH to directories containing resolved dependencies. It is not yet a complete CUDA loader or execution implementation.

Silero VAD is application-owned: GUI transcription, queue, drag/drop and headless saved-default paths resolve `silero_vad.onnx` beside the executable and ignore stale registry paths. Explicit CLI `--vad-model` remains a deliberate override. The last stale browse prompt was corrected in source commit 46cb338614b10c6307a011cecfa667fe1b8893f9.


## Current CUDA, VAD and headless smoke boundary — 2026-12-28

The CUDA choice is visible in the transcription selector and headless CLI, but it remains Planned. It is a compute backend for classic whisper.cpp, not a fourth engine. There is no CUDA CLI in the package and no dedicated CUDA command/result/chunk adapter; the executor fails closed before Vulkan parsing. The next implementation must use the pinned whisper.cpp v1.9.6 backend-specific CLI contract (`--device`, `--threads`, `--model`, `--file`, `--output-file`, `--output-srt`) and keep CUDA command/result parsing separate from Vulkan.

Silero VAD is application-owned: GUI transcription, queue, drag/drop and headless saved-default paths resolve `silero_vad.onnx` beside the executable and ignore stale registry paths. Explicit CLI `--vad-model` remains an override. The main headless smoke test now requires and passes the bundled VAD path; the local fixture only verified path forwarding, not ONNX execution. Actual VAD inference remains part of 92C acceptance.


## Live reconciliation — 2026-12-28, source HEAD 3100d2ce07d6e5d47479f45cc80cc55f342c8c76

Reliability #988 (run 52356697447) and Build Examples #608 (run 52356697501) passed on this exact SHA. Reliability Windows job 161937916797 passed all 33 steps; portable ASan/UBSan job 161937917404 passed all 15. Build Examples job 161937911793 passed all 21 steps, including classic whisper.cpp Vulkan, transcribe.cpp/GGUF Vulkan, package ZIP checks and artifact upload.

The UI selection gap is corrected: LoadModelDlg now exposes the classic whisper.cpp CUDA (GGML) option and uses the tested `modelScreenEngineChoiceFromIndex` mapping. TranscribeDlg also exposes CUDA selection. CUDA remains a classic GGML compute backend, not a fourth first-class engine. **Selection is not execution**: no CUDA CLI is built or packaged, no backend-specific CUDA command/result/chunk adapter exists, and the executor still fails closed before Vulkan parsing. Preserve that boundary until a dedicated CUDA implementation is validated.

Recent corrected regressions: #982/#602 exposed a stale model-screen mapping helper; `e6c82e2` fixed it. #983 then exposed a missing comma in the Patch 133 workflow path array; `46cf8df` fixed replay and #984/#604 passed. #985/#605, #986/#606 and #987/#607 passed after Media Foundation path normalization, valid WAV fixture construction and source-reader release before shutdown. #988/#608 passed after the cancellation harness waits for incomplete progress to settle and confirms the child is still alive before CTRL+BREAK.

The cancellation workflow validates the PowerShell harness syntax and a deterministic console process-group fixture. The fixture uses placeholder model/audio and does not run inference; do not claim actual WhisperDesktop cancellation. Local synthetic tests also cover JSONL/output safety and missing bundled VAD behavior. Actual VAD/Whisper inference and physical GPU use remain untested.

Build Examples #608 uploaded release artifact 18077740119 (39,822,779 bytes; SHA-256 `11396c43e06dd8d0f748f6bb04d621610aa05c2961d6e3d27183559070ad13fd`). The workflow verifies ZIP inventory, exact approved executables, VAD and engine hashes, manifest parity, and rejects model weights/CrispASR. This artifact must not replace the exact #547 artifact reserved for human download.

92C remains open until the user supplies the exact #547 ZIP and compatible model/audio, then real Built-in and classic Vulkan inference, actual-app CTRL+BREAK/exit 130/cleanup, real ONNX VAD and physical Vulkan GPU use are demonstrated. Persian GGUF needs its own model and recording. CUDA execution, Model Manager, installer/portable acceptance, Explorer drag/drop and 92D remain open.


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

## 2026-12-28 — CUDA runtime folder and execution boundary

### Runtime folder contract
`CudaRuntimeResolver.h` now separates the user-selected folder from the directory actually scanned:
- Direct DLL bundle: if the selected folder contains root-level DLLs, scan that folder recursively.
- Conventional Toolkit root: if there are no root-level DLLs but a non-reparse `bin` exists, scan `bin`.
- Runtime bundle without `bin`: scan the selected root recursively.
- Reject reparse-point roots and Toolkit `bin`; keep the existing recursion depth/file-count bounds and duplicate-import rejection.
- Resolve the executable's static/delay import closure only. The returned child search path contains only directories holding required DLLs; never add the entire 1.4 GB folder indiscriminately.

The options dialog persists the selected path under the existing `cudaToolkitRoot` setting for compatibility. It now describes this as a runtime folder or Toolkit root.

### Current call-site map
- `TranscribeDlg.cpp`: CUDA folder picker and persisted `cudaToolkitRoot` value.
- `EngineJobRuntimeProbe.h`: resolves the installed CUDA executable and calls `CudaRuntimeResolver::scan` for readiness.
- `EngineExecutionContext.h`: carries `cudaToolkitRoot` in the immutable job configuration.
- `EngineJobHost.h`: CUDA callback currently enters the shared Vulkan-named service callback.
- `EngineJobExecutionServicesAdapter.h`: Vulkan service guard accepts the planned CUDA engine family and constructs a Vulkan job request.
- `VulkanJobExecutor.h`: identifies `ComputeBackend::Cuda`, verifies the CUDA executable, runtime DLL closure and selected device, then deliberately returns unsupported before Vulkan parsing/audio preparation.
- `VulkanCli.h`: `parseDevice` recognizes `ggml_vulkan` output and must never be used for CUDA device discovery.
- `VulkanChunkRunner.h`: maps `classicCuda` to `EngineKind::WhisperCppCuda`, but currently returns `E_NOTIMPL` before creating workspace/journal state.
- `JobWorkspace.h`: stable key includes journal engine kind and profile. The profile already distinguishes backend and executable identity, but the CUDA `backendFingerprint` is empty today.
- `EngineJobRuntimeProbe.h` / `HeadlessCommandLineHost.h` / `TranscribeDlg.cpp`: Silero VAD default path is the app directory's `silero_vad.onnx`.

### Correct CUDA CLI contract
Pinned whisper.cpp v1.9.6 is commit `96ec4d9823e9d0211944172da35f9f29134af990`. The CLI uses `-dev/--device`; `-ng/--no-gpu` disables GPU, while GPU is enabled by default and the default device is 0. Use a dedicated CUDA command/result/process/chunk adapter. Share only backend-neutral progress/subtitle primitives; do not parse CUDA logs as Vulkan device records.

### Journal safety before enabling CUDA
CUDA and classic Vulkan already have distinct `EngineKind` values and backend profile strings, and the workspace stable key includes both. However, the current CUDA backend fingerprint is empty. Add a deterministic fingerprint from the resolved CUDA DLL closure (at least path/version/size and preferably SHA-256), driver API version, selected device identity and compute capability, then persist it in the journal profile. Preserve executable SHA, model/VAD fingerprints, threads/device, chunk ranges, output transaction semantics and cancellation ordering.

### Final CI validation
Reliability run #992 completed successfully on source SHA 125e5a3. The Windows job passed cumulative patch replay, ATL/CComObject smoke tests, both Vulkan CLI builds and the final transcribe-cli --help smoke test; the portable ASan/UBSan job also passed. Build Examples #612 also succeeded. The only build warnings were from upstream Vulkan/ggml sources; no job failed.

### Build constraint
A runtime DLL folder is not necessarily a CUDA compiler installation. A local CUDA CLI build needs `nvcc`, CUDA headers/import libraries and the pinned whisper.cpp source configured with `GGML_CUDA=ON`; use architecture 86 for the RTX 3050 Ti. No CUDA toolkit download is permitted. The exact path and compiler contents of the user's 1.4 GB folder remain unverified.

## 2026-12-28 — Actual local CUDA bundle and resolver boundary

The user-provided local folder is `C:\Users\HU\Documents\Ai\llama-b13717-bin-win-cuda-12.4-x64`. A read-only recursive PowerShell inventory confirmed:
- Present: `cudart64_12.dll`, `cublas64_12.dll`, `cublasLt64_12.dll`, `ggml-cuda.dll` (798 MB), and llama.cpp prebuilt tools including `llama-cli.exe`.
- Absent: `nvcc.exe`, `ptxas.exe`, `cuda_runtime.h`, `cublas_v2.h`, `cudart.lib`, `cublas.lib`, `nvrtc.lib`, `nvJitLink.lib`, and Compute Sanitizer.
- Therefore the folder is a runtime/prebuilt bundle, not a CUDA SDK. It is not sufficient evidence that the pinned whisper.cpp CUDA CLI can be compiled locally. Do not download the missing compiler/toolkit files.
- The folder contains an unrelated GGUF model. Do not use it for Whisper or load it during CUDA checks.

Important newly confirmed resolver gap: `CudaRuntimeResolver::inspectPe` follows PE static imports and delay imports only. Its own comment acknowledges dynamic loads are outside the allowlist. The supplied bundle includes `ggml-cuda.dll`, which is commonly a dynamically discovered GGML backend plugin in plugin-enabled llama.cpp builds. Do not assume it is used by the pinned whisper.cpp build, or that its GGML backend ABI matches. If the eventual CUDA Whisper executable dynamically loads a backend plugin, the resolver must accept that plugin as an explicit, trusted dependency root, recursively inspect its imports, include its resolved paths in the child search path, and fingerprint the plugin plus transitive dependencies. Alternatively, prove the Whisper executable statically links its CUDA backend and has no runtime plugin load. Never blindly add the entire CUDA folder to PATH or load every DLL.

Completed 2026-12-28: user ran `llama-cli.exe --version` and `--list-devices` from the supplied local bundle. Version: `1.2.0-dev` (build 13717, commit `e7f360d90`), Clang 22.1.8, Windows x86_64. Device: `CUDA0: NVIDIA GeForce RTX 3050 Ti Laptop GPU (4095 MiB, 3295 MiB free)`. Both exit codes were 0; no model was loaded. This proves CUDA runtime initialization/device enumeration for this llama.cpp build only, not Whisper CUDA compatibility or transcription.



## 2026-12-28 — Approved CUDA scope expanded to both model formats

The approved target is now **CUDA for both classic GGML `.bin` and transcribe.cpp GGUF**, in addition to the existing Vulkan paths. This is a deliberate product decision, not a claim that both are currently implemented. There are three engine families (Built-in Whisper, classic whisper.cpp, transcribe.cpp) and five concrete execution variants (Built-in DirectCompute, classic Vulkan, classic CUDA, GGUF Vulkan, GGUF CUDA); Auto Vulkan remains a policy.

### Runtime rule

Do not require a complete CUDA Toolkit merely to execute a prebuilt CUDA-enabled CLI. Runtime execution needs a compatible executable, its actual CUDA runtime/plugin dependency closure, the NVIDIA driver and a working device. NVCC, headers and import libraries are source-build requirements only. The user's existing llama.cpp bundle has already enumerated the RTX 3050 Ti successfully without loading a model. That proves only the llama.cpp runtime path; its `ggml-cuda.dll` must not be presumed ABI-compatible with the pinned whisper.cpp or transcribe.cpp builds. No model or CUDA component downloads are permitted.

### Backend-specific contracts

- Classic whisper.cpp CUDA (`.bin`): separate `runCuda` service/host, CUDA command and process/result contract, driver/device discovery, plugin-aware dependency closure, cancellation and chunk/resume handling. The pinned whisper.cpp CLI uses `-dev/--device`; do not pass `-ng/--no-gpu`. Never parse CUDA output with Vulkan device parsers.
- transcribe.cpp CUDA (GGUF): distinct engine/backend identity and CLI protocol, not a flag added to the Vulkan-only parser. The pinned transcribe.cpp commit exposes `TRANSCRIBE_CUDA` but its CMake option comment and README currently say Linux + NVCC. A Windows-capable build/port is a prerequisite; retain an explicit unsupported result on Windows until the actual pinned/approved build proves support.
- Resume journals: include engine identity, executable SHA-256, resolved runtime/plugin closure fingerprint, CUDA driver API level, device identity and compute capability, model/VAD fingerprints, threads/options and chunk policy. A changed backend or dependency closure must not reuse previous checkpoints.
- Shared code may cover audio preparation, cancellation and output transaction primitives only. Backend-specific command construction, logs/device selection, result validation and chunk protocols remain separate.
- Silero VAD path is always the bundled `<exe-dir>\\silero_vad.onnx`.

### Safe sequence

First split the existing classic CUDA callback away from `runVulkan` without enabling execution. Then add classic CUDA one-shot execution and its tests; next add the CUDA chunk/journal fingerprint. In parallel, establish transcribe.cpp Windows CUDA feasibility. Only then add the GGUF CUDA engine choice/identity and its dedicated adapter. Do not enable either CUDA choice based on folder presence or a llama.cpp-only device check.



## Patch 134 implementation — classic CUDA service isolation (2026-12-28)

At branch tip `4a05b4514da331f770db986b1b0136a06d6870ad`, classic CUDA dispatch has been separated from Vulkan:
- Added `IEngineJobServices::runCuda`; `EngineJobHost` routes `WhisperCppCuda` through it.
- Removed `WhisperCppCuda` from `EngineDispatch::isVulkanEngine`. This prevents a CUDA unsupported result from being treated as a Vulkan result eligible for the Vulkan-to-built-in fallback policy.
- Added a dedicated `EngineJobExecutionServicesAdapter::runCuda` guard. It validates the immutable job/engine/output-format contract, emits a clear unavailable diagnostic and returns `E_NOTIMPL` until the CUDA process/result host exists. It does not call `VulkanJobExecutionHost`, `VulkanCli` or Vulkan output parsing.
- Added portable and ATL regression coverage. Patch 134's manifest and exact post-Patch-133 replay/generation step are wired into Reliability.

This deliberately preserves fail-closed behavior; it does not yet execute CUDA. Next: implement the classic whisper.cpp CUDA request/command/process/result path with driver-based device identity, then chunk/resume fingerprinting. GGUF CUDA remains a separate later slice because the pinned transcribe.cpp source documents CUDA as Linux + NVCC; Windows support needs a reviewed build/port before readiness can be enabled. CI has not run because VAD packaging still downloads its pinned ONNX asset.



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

