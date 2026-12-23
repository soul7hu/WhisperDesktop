# Managing the optional CrispASR runtime

CrispASR is an optional external command-line engine. The standard
WhisperDesktop Windows package does not bundle it. The application looks
for CrispASR\crispasr.exe (or crispasr\crispasr.exe) beside
WhisperDesktop.exe.

The lock file .github/crispasr.lock.json records the upstream Windows
x86-64 Vulkan distribution reviewed for this integration. The lock is a pin
for controlled provisioning; its presence does not mean the runtime is
included in every build.

## Provisioning a pinned copy

From the repository root, run PowerShell 7 with the version in the lock file:

    pwsh -NoProfile -File .\tools\update-crispasr.ps1 -Version v0.8.61

The script checks the official CrispASR GitHub release, requires the Windows
x86-64 Vulkan ZIP asset, reads its published SHA-256 digest, and updates only
.github/crispasr.lock.json. Review the resulting lock-file change before
committing it.

For a local runtime installation, download the pinned
crispasr-windows-x86_64-vulkan.zip asset from
https://github.com/CrispStrobe/CrispASR/releases and extract its contents into
a folder named CrispASR next to WhisperDesktop.exe. Confirm that
CrispASR\crispasr.exe exists. Keep the upstream license file with the
distribution. Model weights are downloaded separately and keep their own
licenses; the CrispASR engine's MIT license does not apply to model weights.

## Update policy

Use the exact published stable tag. Update the version, release tag, asset size,
and SHA-256 in .github/crispasr.lock.json through the updater script, then
review the lock diff. Do not edit download URLs or version values in workflow
files by hand.

Any change to the executable name or package layout, command-line options,
subtitle output, model downloads, or backend listing requires a corresponding
integration review. Run the application-level engine tests and a real
transcription test after changing the pinned runtime.

## Compatibility and licensing notes

The Windows Vulkan distribution is selected so end users do not need a bundled
CUDA runtime. The Vulkan loader is provided by the system graphics driver.
Models remain independent downloads. In particular, Quds v4 is CC-BY-NC-4.0
and is restricted to non-commercial use; check each selected model card before
using or redistributing model files.
