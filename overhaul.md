# WhisperDesktop overhaul — authoritative project index

Repository: soul7hu/WhisperDesktop  
Branch: test/reliability-patches

## Source of truth

The live Git branch and exact commits are authoritative for implementation. This file is the canonical project index. Before pausing, reconcile it with ARCHITECTURE-OVERHAUL.md, PROJECT-HANDOFF.md and TESTING-STATUS.md, and inspect exact workflow jobs rather than relying on summaries.

- ARCHITECTURE-OVERHAUL.md — accepted design history and architecture decisions.
- PROJECT-HANDOFF.md — current branch, constraints, next milestone and pause/resume procedure.
- TESTING-STATUS.md — exact workflow IDs/SHA, job outcomes, failure causes, artifacts and validation limits.

A paired pass means both Reliability and Build Examples completed successfully on the same exact SHA. A sanitizer-only pass, queued/in-progress job, cancelled run, or success on another SHA is not a paired pass.

## Current implementation checkpoint — December 26, 2026

- Source/test checkpoint: db73bd815a2b24a926ab33c2d5de5d93e6158b3b.
- Patch 93 replay manifest checkpoint: 2bba9cf6693a9c354a10fa2902b4bd98923a43e0.
- SubRipWords grouping/timing is extracted. The confirmed regression failure was a fixture containing literal backslash + t rather than a real tab. Build Examples #324 passed on db569e8; Reliability #704 was cancelled after sanitizer success and during Windows optional Vulkan setup. The real-tab regression exists, but final exact-SHA paired closure remains pending.
- A WTL-free EngineExecutionCoordinator composes existing planning, adapter registration, dispatch and fallback, and is integrated into TranscribeDlg::transcribe().
- JobCoordinator is the sole cancellation/commit state authority. EngineExecutionContext delegates by job ID and preserves event forwarding.
- The concrete backend execution host remains dialog-backed: callbacks still capture COM/Media Foundation/audio/output state. 92C headless startup is explicitly blocked.

## Non-negotiable product constraints

- Exactly three bundled first-class engines: built-in Whisper, classic whisper.cpp Vulkan and transcribe.cpp/GGUF Vulkan.
- No bundled Whisper model weights; bundle the required Silero VAD ONNX.
- No CrispASR or other third-party engine bundling.
- Preserve modular/on-demand engine management and GPU execution paths; no accidental CPU fallback.
- Future local CUDA support must recursively inspect folders, DLL versions, architectures and dependencies, then load only the required dependency closure. Folder presence alone is not proof of capability.
- Product version 1.0.0 on master; preserve English UI and Persian RTL corrections.
- Rust migration is out of scope.

## Validation facts

Build Examples #324 (51933931873) passed on exact SHA db569e83b67604c4c44c0b11b17334e89a038eaa. Reliability #704 (51933931883) was cancelled, not failed: ASan/UBSan passed; Windows validation was cancelled during optional Vulkan setup after later branch pushes. The inspected package contained WhisperDesktop.exe, Whisper.dll, classic and GGUF Vulkan CLIs, silero_vad.onnx and engines.manifest; it contained no model weights or CrispASR. Outer/nested SHA256 sums, CLI manifest hashes and pinned Silero hash matched. CI does not establish physical GPU or real-audio behavior.

The latest coordinator/lifecycle source and this documentation checkpoint still require a new completed exact-SHA Reliability + Build Examples pair.

## Next substantial milestone

Extract a concrete WTL-independent execution host with owned backend adapters and explicit model/media/VAD/workspace/process/review/progress/output host contracts. Preserve COM/event-sink lifetime and keep TranscriptionJobRunner/OutputTransaction as the output-publication boundary. Validate with headless fake-host integration tests. Do not declare 92C headless startup complete until execution works without constructing TranscribeDlg or WTL.
