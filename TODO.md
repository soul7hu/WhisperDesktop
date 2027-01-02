# TODO

1. **CUDA reliability and identity**
   - Move job-time CUDA driver/device API calls into a bounded, cancellable child process.
   - Preserve UUID/PCI identity when mapping CUDA ordinals to engine-specific device indices.
   - Cache verified dependency hashes by stable file identity; revalidate and pin the exact files used for execution.
   - Validate on Windows and the RTX 3050 Ti. Never silently fall back to CPU.

2. **Reduce TranscribeDlg**
   - Move queue management, engine dispatch, output coordination, and review responsibilities into the existing job/output/review modules.
   - Preserve cancellation, HRESULT ordering, VAD remapping, audio verification, audit persistence, and callback lifetimes.
   - Do not add new responsibilities or redundant host layers to the dialog.

3. **Unified transcription workspace**
   - Bring model and engine selection together with the existing transcription settings in the main workspace.
   - Keep Model Manager as a secondary action.
   - Make the page fit above the taskbar at 100%, 125%, and 150% DPI, including small work areas.

4. **Engine scope**
   - Keep exactly the three approved engine families: Built-in Whisper, whisper.cpp Vulkan, and transcribe.cpp Vulkan.
   - Remove remaining legacy CrispASR UI/routing where it conflicts with this scope.
   - Do not add adaptive accelerator selection before real-hardware acceptance.

5. **Acceptance and release**
   - Test capture append, replace, cancellation, failure cleanup, and existing-file protection.
   - Run interactive Windows UI/DPI tests and real RTX 3050 Ti CUDA/Vulkan transcription tests.
   - Prepare exactly one combined final application download after the requested reliability, architecture, workspace, and validation work is complete.
