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
