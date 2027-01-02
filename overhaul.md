# WhisperDesktop overhaul

This is the concise working summary. Checked-in source and Git history are authoritative; this file records current decisions and the next milestone, not a duplicate activity log. No patch-replay machinery. See [ARCHITECTURE.md](ARCHITECTURE.md) for stable boundaries and [TODO.md](TODO.md) for the active task list.

## Product constraints

- Windows C++/WTL application, English UI, preserve Persian RTL correction, master product version 1.0.0. No C# or Rust migration.
- Exactly three first-class engine families: Built-in Whisper, classic whisper.cpp Vulkan (GGML .bin), and transcribe.cpp Vulkan (GGUF).
- Do not bundle Whisper model weights. Bundle the required Silero VAD ONNX model.
- Keep CrispASR and other third-party engines out of the product until the separate modular Engine Manager exists. Model Manager remains a distinct, secondary action.
- Preserve Vulkan/CUDA execution paths. Never silently fall back to CPU. A selected CUDA folder is not proof of capability; validate and load only the required dependency closure.

## Confirmed architecture

- Transcription dialogs are UI surfaces; queue, execution, output, review, and cancellation responsibilities belong in the existing management modules, not back in TranscribeDlg.
- OutputTransaction stages capture output and publishes only after successful completion. Append mode copies the existing destination into staging.
- NVIDIA Driver API probing runs in a bounded child process. The desktop validates the bounded response, caches identity against the verified runtime fingerprint, and revalidates/pins the exact dependency files used for execution.

## Current work

- Transactional capture and CUDA crash containment/identity handling are implemented in source. The verified baseline passed Reliability, Build Examples, and the separate Windows CUDA-engine workflows.
- A work-area fit and scroll viewport have been added to TranscribeDlg: initial sizing uses the monitor work area (excluding the taskbar), the footer stays visible, content scrolls when necessary, and DPI changes recapture layout. The first Windows compile exposed Win32 LONG/int mismatches; these were corrected. The replacement Build Examples and Reliability runs are in progress. Interactive UI acceptance is not yet established.
- The model-selection and transcription screens are still separate. The intended merge is to embed the existing model loader as a child panel in the main workspace, reuse its worker/cancellation path, retain one engine selector, keep parent resize anchoring to direct children, and leave Model Manager as a secondary action.

## Release gate

- Finish CI verification of the work-area fit/scroll change and test it interactively at 100%, 125%, and 150% DPI, including small work areas.
- Merge model selection/implementation settings into the main transcription workspace without adding redundant loader/host layers; verify model loading, cancellation, engine changes, and Model Manager.
- Run real RTX 3050 Ti CUDA/Vulkan acceptance, including missing/partial runtime and driver reset/TDR cases. Verify there is no silent CPU fallback.
- Prepare exactly one combined final application download after the requested UI, reliability, and hardware acceptance work is complete.
