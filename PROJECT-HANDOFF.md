# WhisperDesktop — operational project handoff

## Live repository

- Repository: `soul7hu/WhisperDesktop`
- Branch: `test/reliability-patches`
- Source parent at this handoff refresh: `02321517c5c300f3ba7d0cca7721bfe2e814203d`
- The source branch retains all ancestors from `b3dbc971...` and `b17a3a70...`; do not reset, snapshot-rebuild or cherry-pick only the newest patch.

## Read before work

1. Read root `overhaul.md`.
2. Read the relevant recent sections of `ARCHITECTURE-OVERHAUL.md`.
3. Read the latest run ledger in `TESTING-STATUS.md`.
4. Re-fetch the live branch HEAD and Actions runs before editing.

These files are authoritative. Reconcile them with the live source before pausing.

## Current implementation

- WTL-free `EngineExecutionCoordinator` owns planning/dispatch/fallback composition; it reuses existing management components.
- `JobCoordinator` is the only cancellation/commit state authority. `EngineExecutionContext` delegates by job ID.
- Patch 94 (`dbd703d...`) introduces `VulkanExecutionHost.h` for job-scoped Vulkan one-shot/chunk execution, model release/restore, workspace lease and cleanup. `TranscribeDlg` is still the adapter and still owns model/COM/media/review/output integration.
- `abc56c3...` fixes the const-atomic cancellation-token adapter by forwarding the original job token.
- Patch 95 (`f3bea89...`) introduces `VulkanAudioPreparation.h`, moving VAD decision, packed PCM and timeline ownership out of `TranscribeDlg`.
- `003c328...` upgrades the host integration fixture to a realistic 100-second WAV, realistic chunk settings and valid SRT timings.
- `733e909...` makes both approved Vulkan CLI builds mandatory and strengthens actual ZIP/manifest/hash validation.
- `0232151...` is the Upstream update watch bot's Patch 88 canonicalization commit after `733e909...`.

This is meaningful extraction, but it is not yet a fully independent concrete execution host. The dialog still supplies callbacks backed by COM/Media Foundation and owns further audio/review/output integration. **92C headless startup remains blocked.**

## Workflow policy and cumulative history

- Reliability and Build Examples have no concurrency cancellation group; do not reintroduce one that replaces active or pending runs.
- Both workflows explicitly check out `${{ github.sha }}` with full history. A run must build its event SHA, not silently follow a later branch tip.
- Reliability starts from its pinned clean base, replays the cumulative patch stack, and checks exact source parity against the branch source.
- Build Examples builds the complete checked-out commit and now requires the two external Vulkan CLIs on master and the test branch.
- The Upstream update watch may add a Patch 88 canonicalization commit. Treat it as a normal ancestor; verify the new live HEAD and validate it in a later exact-SHA pair.
- Never cancel useful runs to shorten the queue. A cancelled run means its SHA is not validated; a later cumulative descendant pair can validate all inherited source changes.

## Recent CI snapshot

Successful exact-SHA pairs:
- `b3dbc971...`: Reliability #51962417543 + Build Examples #51962417558.
- `b17a3a70...`: Reliability #51963472651 + Build Examples #51963472636.

Failure and correction history:
- `dbd703d...`: Reliability #51967046161 and Build Examples #51967046125 failed in Windows compilation of the first Vulkan host integration. The callback tried to construct a CancellationToken from a const atomic reference. `abc56c3...` fixes this by forwarding the original job token.
- `abc56c3...`: Reliability #51967508957 failed in ATL host tests. The SRT fixtures contained literal backslash-n sequences, and the WAV fixture was only 1 ms while the test forced a 0.5 ms chunk limit. `003c328...` uses valid SRT, a 100-second WAV and 60-second/10-second chunk/overlap values.
- `f3bea89...`: Reliability #51968116212 and Build Examples #51968116174 were in progress at last inspection.
- `003c328...`: Reliability #51968505543 and Build Examples #51968505563 were in progress.
- `733e909...`: Reliability #51968735683 and Build Examples #51968735644 were in progress.
- Upstream update watch #51968116229 succeeded and produced `0232151...`.

Inspect job-level conclusions and logs. Do not count an in-progress run, sanitizer-only success or a different SHA as a paired pass.

## Next implementation order

1. Finish and inspect the active exact-SHA pairs and release artifact from the mandatory-engine workflow.
2. Close SubRipWords after a successful cumulative exact-SHA pair includes the explicit real-tab regression.
3. Extract Media Foundation audio-reader/WAV writing and temporary WAV ownership from `TranscribeDlg` into WTL-free backend services. Preserve PCM reuse, reader reopen policy, cancellation and progress.
4. Continue moving audio verification, review/report persistence and transcript output behind owned host contracts. Preserve COM references, event sinks, callback lifetime and output transaction arbitration.
5. Only then reconsider 92C headless startup.

## Product constraints

- Exactly three bundled engines: built-in Whisper, classic whisper.cpp Vulkan and transcribe.cpp/GGUF Vulkan.
- Required Silero VAD ONNX is bundled; no Whisper model weights.
- No CrispASR or other third-party transcription engines bundled.
- Preserve GPU paths; no accidental CPU fallback.
- Future CUDA import must recursively inspect DLL versions, architecture and dependency closure and load only required DLLs. Folder presence alone is not capability.
- Product version 1.0.0 on master; English UI and Persian RTL fixes preserved.
- Rust migration is out of scope.

## Pending manual validation

- Explorer multi-file drag/drop queue smoke test.
- Physical GPU smoke test on the user's RTX 3050 Ti, verifying Vulkan/GGUF paths and no CPU fallback.
- Real-audio smoke tests for English and Persian, including RTL output.
- CUDA 12.4 folder discovery, dependency inspection and selective DLL loading.
- These are not claimed as complete by CI.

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
