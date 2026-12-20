# Updating the bundled CrispASR engine

The application uses CrispASR as a separate command-line process. The Windows test
package deliberately uses the upstream **Windows x86-64 Vulkan** distribution; it
does not bundle CUDA runtimes or model weights.

## Normal release update

From the repository root, run this PowerShell 7 command with the version you want:

```powershell
pwsh -NoProfile -File .\tools\update-crispasr.ps1 -Version v0.8.62
```

Replace `v0.8.62` with the actual published stable release tag. The script:

1. Checks the official CrispASR GitHub release.
2. Requires the Windows x86-64 Vulkan ZIP asset.
3. Reads the SHA-256 digest published by GitHub.
4. Updates only `.github/crispasr.lock.json` with the tag, asset size, and digest.

Review and commit the updated lock file. Do not edit the download URL or version in
the workflow by hand.

## What CI checks

The test-branch workflow downloads the exact asset recorded in the lock file, checks
both its byte size and SHA-256 digest, extracts it, and verifies that `crispasr.exe`
starts and lists its backends. It then packages the runtime under
`WhisperDesktop/CrispASR` and includes an `UPSTREAM_VERSION.txt` receipt.

This protects against a missing, truncated, or unexpected release asset. It also
makes the exact CrispASR build in a test package easy to identify later.

## When a code change is needed

A normal compatible release update should require only the lock-file update above.
The C++ integration does not need to change just because the CrispASR version number
changed.

Review `patches/14-crispasr-engine.patch` only when upstream changes something the
application depends on, such as:

- the executable name or package layout;
- command-line option names or accepted values;
- SRT, VTT, CSV, or text output behavior;
- model download behavior or the backend-list command.

If any of those contracts change, update the CrispASR argument construction and
related UI/defaults, then run the full test-branch workflow and a real transcription
test before treating the new version as usable.

Keep the Vulkan asset selected unless there is a specific reason to change GPU
runtime. Do not replace it with a CUDA archive as a routine version update. Models
remain separate downloads and keep their own model-card licenses; the CrispASR
engine's MIT license does not override those licenses.
