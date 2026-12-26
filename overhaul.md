# WhisperDesktop overhaul — authoritative project index

This file is the required starting point for every WhisperDesktop overhaul session. Read it, then reconcile the live branch with the detailed architecture history, operational handoff and testing ledger before changing code.

## Canonical records

- `ARCHITECTURE-OVERHAUL.md` — decisions, design constraints and chronological implementation history.
- `PROJECT-HANDOFF.md` — concise live branch state, next milestone and pause/resume procedure.
- `TESTING-STATUS.md` — exact workflow IDs/SHA, job outcomes, failure diagnoses, package inspection and validation limits.

A paired pass means Reliability and Build Examples both complete successfully on the same exact commit SHA. A sanitizer-only success, a running/queued job, a cancelled run, or success on a different SHA is not a paired pass.

## Live source checkpoint — December 26, 2026

Repository: `soul7hu/WhisperDesktop`
Branch: `test/reliability-patches`
Source parent before this documentation checkpoint: `02321517c5c300f3ba7d0cca7721bfe2e814203d`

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

- Exactly three bundled first-class transcription engines: built-in Whisper, classic whisper.cpp Vulkan and transcribe.cpp/GGUF Vulkan.
- Bundle the required Silero VAD ONNX model.
- Do not bundle Whisper model weights, CrispASR or other third-party transcription engines.
- Preserve modular/on-demand engine management and GPU execution paths; never silently fall back to CPU.
- Future local CUDA support must recursively inspect folders, DLL versions, architectures and dependencies, then load only the required dependency closure. A folder alone is not proof of CUDA capability.
- Keep product version 1.0.0 on master.
- Preserve the English UI and Persian RTL corrections.
- Rust migration remains out of scope.

## Current blockers and next substantial milestone

1. Finish exact-SHA Reliability and Build Examples runs, including the mandatory classic and GGUF CLI builds, package inventory, manifest and ZIP hash checks.
2. Formally close SubRipWords only after its real leading-tab regression is included in a successful exact-SHA pair.
3. Continue the concrete execution-host extraction. The next large boundary is Media Foundation audio-reader/WAV preparation and temporary-file ownership; then move remaining verification/review/output responsibilities behind host-owned services while preserving COM and event-sink lifetimes.
4. Keep 92C headless startup blocked until execution can run without constructing `TranscribeDlg` or WTL.
5. Continue the remaining management-layer roadmap, CUDA dependency discovery/selective loading and manual integration checks.

CI does not establish physical GPU execution or real-audio quality. Explorer drag/drop, physical GPU/audio smoke testing and CUDA runtime discovery remain pending.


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
