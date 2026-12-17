#!/usr/bin/env python3
"""Regenerate the source patches and their coverage manifest.

Run from any working directory after fetching origin/master:
    python scripts/regenerate_patches.py

Patches 01-04 reconstruct the reviewed baseline. Patch 05 adds the A-01 DTW capture
layout fix and its regression test. Patch 06 adds the upstream-compatible DTW path and
word-boundary corrections. Patch 07 carries follow-up reliability and subtitle fixes. Patch 08 adds transcribe.cpp Whisper GGUF compatibility. CI applies them in order and verifies the final source tree.
"""
from pathlib import Path
import os
import subprocess

ROOT = Path(__file__).resolve().parents[1]
os.chdir(ROOT)

BASE = "origin/master"
PATCH_BASE = "a4910a078ad037769ca355b6b0c22cf6206aa7e7"
PATCH05_BASE = "e106d46463daa4764e6c2cea6d580f18f1167047"
PATCH06_BASE = "26cfeabdab3ffc8f8e83b6912faa92266c781003"
PATCH07_BASE = "4cfec2fa7ed1f33c215641bc0c15332c67e88f40"
HEAD = None  # None means compare with the checked-out tree, including local edits.

BUILD_EXT = (
    ".cpp", ".h", ".c", ".hlsl", ".hlsli", ".vcxproj", ".filters",
    ".rc", ".sln", ".props", ".cs",
)
GENERATED = {
    "Whisper/D3D/shaderNames.cpp",
    "Whisper/D3D/shaderNames.h",
}


def git(*args):
    result = subprocess.run(["git", *args], capture_output=True, text=True)
    if result.returncode:
        raise SystemExit(f"git {' '.join(args)} failed:\n{result.stderr}")
    return result.stdout


def source_paths(paths):
    return sorted({
        path for path in paths
        if path.endswith(BUILD_EXT)
        and path not in GENERATED
        and not path.startswith(".scratch/")
    })


target = [] if HEAD is None else [HEAD]
all_changed = source_paths(git("diff", "--name-only", BASE, *target).splitlines())
baseline_changed = source_paths(git("diff", "--name-only", BASE, PATCH_BASE).splitlines())
patch05_changed = source_paths(git("diff", "--name-only", PATCH_BASE, PATCH05_BASE).splitlines())
incremental_changed = source_paths(git("diff", "--name-only", PATCH05_BASE, PATCH06_BASE).splitlines())
review_changed = source_paths(git("diff", "--name-only", PATCH06_BASE, PATCH07_BASE).splitlines())
compat_changed = source_paths(git("diff", "--name-only", PATCH07_BASE, *target).splitlines())

# Explicit ownership keeps conceptual groups stable in the original reviewed baseline.
P02 = [
    "Whisper/Whisper/Vocabulary.cpp",
    "Whisper/Whisper/MelStreamer.cpp",
    "Examples/WhisperDesktop/LoadModelDlg.cpp",
    "Examples/WhisperDesktop/SileroVad.cpp",
    "Examples/WhisperDesktop/SileroVad.h",
    "Whisper/Whisper/voiceActivityDetection.h",
    "Examples/WhisperDesktop/Resource.h",
    "Examples/WhisperDesktop/WhisperDesktop.rc",
    "Examples/WhisperDesktop/WhisperDesktop.vcxproj",
    "WhisperNet/API/eLanguage.cs",
    "WhisperNet/Internal/iTranscribeResult.cs",
    "WhisperPS/Internal/iTranscribeResult.cs",
]
P03 = ["Whisper/Whisper/voiceActivityDetection.cpp"]
P04 = ["Whisper/Whisper/ModelImpl.cpp"]

groups = {2: P02, 3: P03, 4: P04}
manual = [path for group in groups.values() for path in group]
duplicates = sorted({path for path in manual if manual.count(path) > 1})
if duplicates:
    raise SystemExit(f"files assigned to multiple baseline patches: {duplicates}")

not_changed = sorted(set(manual) - set(baseline_changed))
if not_changed:
    raise SystemExit(f"explicit baseline ownership refers to unchanged/non-source files: {not_changed}")

owner = {}
for number, group in groups.items():
    for path in group:
        owner[path] = number
for path in baseline_changed:
    owner.setdefault(path, 1)

unassigned = sorted(set(baseline_changed) - set(owner))
if unassigned:
    raise SystemExit(f"unassigned baseline source files: {unassigned}")

by_patch = {
    number: sorted(path for path, assigned in owner.items() if assigned == number)
    for number in (1, 2, 3, 4)
}
baseline_names = {
    1: "patches/01-reviewed-performance-and-loader.patch",
    2: "patches/02-additional-reliability-fixes.patch",
    3: "patches/03-explicit-math-header.patch",
    4: "patches/04-explicit-attention-dimension-cast.patch",
}


def write_patch(name, revisions, files):
    result = subprocess.run(
        [
            "git", "diff", "--no-color", "--no-ext-diff",
            "--src-prefix=a/", "--dst-prefix=b/",
            *revisions, "--", *files,
        ],
        capture_output=True,
        text=True,
    )
    if result.returncode:
        raise SystemExit(f"could not generate {name}:\n{result.stderr}")
    if not result.stdout.strip():
        raise SystemExit(f"{name} would be empty; check patch ownership and PATCH_BASE")
    Path(name).write_text(result.stdout, encoding="utf-8", newline="\n")
    print(f"{name:58} {len(result.stdout.splitlines()):5} lines  {len(files):2} files")


for number in (1, 2, 3, 4):
    write_patch(baseline_names[number], [BASE, PATCH_BASE], by_patch[number])

if not patch05_changed:
    raise SystemExit("patch 05 would be empty; expected A-01 source changes after PATCH_BASE")
write_patch(
    "patches/05-dtw-capture-layout-tests.patch",
    [PATCH_BASE, PATCH05_BASE],
    patch05_changed,
)

if not incremental_changed:
    raise SystemExit("patch 06 would be empty; expected incremental DTW/timing source changes")
write_patch(
    "patches/06-dtw-reference-word-timing.patch",
    [PATCH05_BASE, PATCH06_BASE],
    incremental_changed,
)

if not review_changed:
    raise SystemExit("patch 07 would be empty; expected code-review fixes")
write_patch(
    "patches/07-code-review-fixes.patch",
    [PATCH06_BASE, PATCH07_BASE],
    review_changed,
)

if not compat_changed:
    raise SystemExit("patch 08 would be empty; expected transcribe.cpp Whisper GGUF compatibility changes")
write_patch(
    "patches/08-transcribe-cpp-whisper-gguf.patch",
    [PATCH07_BASE] if HEAD is None else [PATCH07_BASE, HEAD],
    compat_changed,
)

covered = set(baseline_changed) | set(patch05_changed) | set(incremental_changed) | set(review_changed) | set(compat_changed)
missing = sorted(set(all_changed) - covered)
unexpected = sorted(covered - set(all_changed))
if missing or unexpected:
    raise SystemExit(
        f"patch coverage differs from branch source changes; missing={missing}, unexpected={unexpected}"
    )

Path("patches/expected-files.txt").write_text(
    "\n".join(all_changed) + "\n", encoding="utf-8", newline="\n"
)
print(f"patches/expected-files.txt                              {len(all_changed):5} files")
print(f"Coverage: {len(all_changed)} unique source files across patches 01..08.")
for number in (1, 2, 3, 4):
    print(f"  patch 0{number}: {len(by_patch[number])} baseline files")
print(f"  patch 05: {len(patch05_changed)} A-01 files")
print(f"  patch 06: {len(incremental_changed)} A-09/A-07 files")
print(f"  patch 07: {len(review_changed)} code-review fix files")
print(f"  patch 08: {len(compat_changed)} GGUF compatibility files")
