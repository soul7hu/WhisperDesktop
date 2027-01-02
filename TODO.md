# TODO

1. **CUDA reliability and identity**
   - [x] Isolate NVIDIA Driver API probing in a bounded, cancellable child process; validate a bounded versioned response and cache driver/device identity against the verified runtime fingerprint.
   - [x] Preserve UUID/PCI identity when mapping CUDA ordinals to engine-specific device indices.
   - [x] Cache dependency hashes by stable file identity; revalidate and pin the exact files used for execution.
   - [ ] Validate on the actual Windows system and RTX 3050 Ti, including both CUDA engines, missing/partial runtime, device removal, driver reset/TDR, and no silent CPU fallback.

2. **Reduce TranscribeDlg**
   - Move queue management, engine dispatch, output coordination, and review responsibilities into the existing job/output/review modules.
   - Preserve cancellation, HRESULT ordering, VAD remapping, audio verification, audit persistence, and callback lifetimes.
   - Do not add new responsibilities or redundant host layers to the dialog.

3. **Unified transcription workspace**
   - Bring model and engine selection together with the existing transcription settings in the main workspace.
   - Keep Model Manager as a secondary action.
   - [ ] Verify the committed work-area fit, pinned footer, and scroll viewport on Windows at 100%, 125%, and 150% DPI, including small work areas; compile/interactive validation is still pending.
   - [ ] Integrate model path and implementation selection from LoadModelDlg into this same workspace, remove the separate initial model screen, and keep Model Manager as a secondary action.
   - [ ] Embed the existing model-loading dialog as a child panel, reuse its worker/cancellation path, use the main workspace's engine selector as the single source of truth, and wait for worker completion before destroying the panel.
   - [ ] Keep parent resize anchoring to direct child windows so the embedded panel's internal controls retain their own layout.

4. **Engine scope**
   - Keep exactly the three approved engine families: Built-in Whisper, whisper.cpp Vulkan, and transcribe.cpp Vulkan.
   - Remove remaining legacy CrispASR UI/routing where it conflicts with this scope.
   - Do not add adaptive accelerator selection before real-hardware acceptance.

5. **Acceptance and release**
   - [x] Stage live capture output through `OutputTransaction`; append copies the existing destination and cancellation/failure discards staging. ATL coverage includes append, BOM, cancellation cleanup, race protection, replace/no-replace, and flush failure.
   - [ ] Run interactive capture tests for append, replace, cancellation, failure cleanup, and existing-file protection.
   - [ ] Run interactive Windows UI/DPI tests and real RTX 3050 Ti CUDA/Vulkan transcription tests.
   - [ ] Prepare exactly one combined final application download after the requested reliability, architecture, workspace, and validation work is complete.
