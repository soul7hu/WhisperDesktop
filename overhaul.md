# WhisperDesktop overhaul — authoritative project index

Repository: soul7hu/WhisperDesktop  
Branch: test/reliability-patches  
Purpose: this file is the short canonical entry point. The detailed architecture history, current handoff and validation ledger live in the three documents linked below.

## Source of truth and continuity rule

1. The live Git branch and exact source commits are authoritative for implementation.
2. overhaul.md is the canonical project index and current decision/next-step summary.
3. ARCHITECTURE-OVERHAUL.md records architectural decisions, accepted extractions and design history.
4. PROJECT-HANDOFF.md records current branch state, implementation history, constraints, next milestone and pause/resume instructions.
5. TESTING-STATUS.md records exact workflow IDs/SHA, job-level outcomes, failures/root causes, artifacts and validation limitations.

Before every pause or handoff, recheck live branch HEAD/history, inspect relevant workflow jobs (not just run summaries), reconcile all four files, and clearly distinguish confirmed facts, proposals and pending work. A green run on a different SHA, a single sanitizer job or an intermediate step is not a paired pass.

## Current checkpoint — December 26, 2026

- Last source implementation checkpoint: 389b8323cd57436af81176a4f14e98856f9a2601.
- Last clean-replay manifest checkpoint: 2bba9cf6693a9c354a10fa2902b4bd98923a43e0.
- Documentation updates are recorded in the current branch; recheck the live branch before acting because CI automation may advance it.
- SubRipWords extraction is implemented. Its confirmed fixture failure was caused by a literal backslash-plus-t fixture, not serializer behavior. Build Examples #324 passed on db569e8; Reliability #704 was cancelled after its sanitizer job passed and Windows validation was superseded. The explicit real-tab test was added, but final exact-SHA paired closure remains pending.
- A WTL-free EngineExecutionCoordinator now composes existing planning, adapter registry and dispatch and is integrated into TranscribeDlg::transcribe().
- JobCoordinator is now the single cancellation/commit state authority; EngineExecutionContext delegates by job ID and retains event forwarding.
- The concrete backend execution host is not yet independent of WTL: callbacks still capture dialog-owned COM/Media Foundation/audio/output state. 92C headless startup remains blocked.

## Non-negotiable product constraints

- Exactly three bundled first-class transcription engines: built-in Whisper, classic whisper.cpp Vulkan, and transcribe.cpp/GGUF Vulkan.
- No bundled Whisper model weights. Bundle the required Silero VAD .onnx.
- No CrispASR or other third-party engine bundling.
- Preserve future modular/on-demand engine management.
- Preserve GPU execution paths; no accidental CPU fallback.
- Future local CUDA support must recursively inspect a selected CUDA folder, versions, architectures and dependencies, then load only the required DLL dependency closure. Folder presence alone is not proof of capability.
- Product version remains 1.0.0 on master.
- Preserve English UI and Persian RTL fixes.
- Rust migration is out of scope.

## Current validation facts

- Build Examples #324 (51933931873) passed on exact SHA db569e83b67604c4c44c0b11b17334e89a038eaa.
- Reliability #704 (51933931883) was cancelled, not failed: its ASan/UBSan job passed; its Windows job was cancelled during optional Vulkan setup/build after later branch pushes.
- The #324 release package contained WhisperDesktop.exe, Whisper.dll, the two optional Vulkan CLIs, silero_vad.onnx, and engines.manifest; no model weights or CrispASR. Outer/nested SHA256 sums, CLI manifest hashes and pinned Silero hash were verified.
- CI is not evidence of physical GPU execution or real-audio quality.
- Current coordinator/lifecycle implementation requires a new completed paired Reliability + Build Examples run on one exact current SHA.

## Next substantial milestone

Extract a concrete WTL-independent execution host with owned backend adapters and narrow host contracts for model/media/VAD/workspace/process/review/progress/output. Preserve COM/event-sink lifetime and keep TranscriptionJobRunner/OutputTransaction as the output publication boundary. Then validate with headless fake-host integration tests and Windows CI. Do not declare 92C headless startup complete until the host runs without constructing TranscribeDlg or WTL.

## Detailed handoff documents

- [Architecture and accepted design history](ARCHITECTURE-OVERHAUL.md)
- [Project handoff and next actions](PROJECT-HANDOFF.md)
- [Testing status, workflow evidence and package ledger](TESTING-STATUS.md)
