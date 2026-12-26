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
