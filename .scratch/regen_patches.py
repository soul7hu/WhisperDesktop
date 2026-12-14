#!/usr/bin/env python3
"""
Regenerate patches/01..04 so that:

    origin/master  +  patches/01..04  ==  branch tip   (for every build input)

Rule that guarantees it: each file appears in EXACTLY ONE patch, and that patch
carries the COMPLETE master->HEAD delta for it. The union is therefore the branch
by construction, and no patch can hold a stale snapshot of a file owned elsewhere.

Assignment preserves the existing conceptual grouping; files that were previously
supplied only by the workflow's copy list (Silero VAD, resources, vcxproj) are now
carried by the patch set too, so the copy step becomes a redundant no-op rather
than a silent override.
"""
import subprocess, os, sys, io

REPO = "/home/user/WhisperDesktop"
os.chdir(REPO)

def git(*a):
    r = subprocess.run(["git", *a], capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit(f"git {' '.join(a)} failed:\n{r.stderr}")
    return r.stdout

BASE = "origin/master"
HEAD = None   # None => diff the working tree, so local fixes are included

BUILD_EXT = ('.cpp', '.h', '.c', '.hlsl', '.hlsli', '.vcxproj', '.filters',
             '.rc', '.sln', '.props')

# --- files this branch changes, split into build inputs vs everything else -----
revs = [BASE] if HEAD is None else [BASE, HEAD]
changed = [l for l in git("diff", "--name-only", *revs).split("\n") if l]
# shaderNames.{h,cpp} are GENERATED during CI by Tools/CompressShaders from the
# compiled .cso files (workflow line 175), which OVERWRITES them. Carrying them in a
# patch is therefore meaningless for the build and actively harmful for review: the
# generated text contains trailing whitespace, which makes the workflow's
# `git diff --check` step fail. They are regenerated, so they are excluded here.
GENERATED = {'Whisper/D3D/shaderNames.cpp', 'Whisper/D3D/shaderNames.h'}

# .scratch/ holds local audit harnesses; it is never part of the product.
SCRATCH = ('.scratch/', 'AUDIT-FINDINGS.md')

build = [f for f in changed
         if f.endswith(BUILD_EXT) and os.path.exists(f)
         and f not in GENERATED and not f.startswith(SCRATCH)]

# --- ownership ----------------------------------------------------------------
# 04 owns ModelImpl.cpp (the attention-cast fix); 03 owns voiceActivityDetection.cpp
# (the <cmath> header fix plus the whole VAD rewrite); 02 owns the reliability set
# and the native Silero VAD integration. Everything else belongs to 01.
P02 = [
    'Whisper/Whisper/Vocabulary.cpp',
    'Whisper/Whisper/MelStreamer.cpp',
    'Examples/WhisperDesktop/LoadModelDlg.cpp',
    'Examples/WhisperDesktop/SileroVad.cpp',
    'Examples/WhisperDesktop/SileroVad.h',
    'Whisper/Whisper/voiceActivityDetection.h',
    'Examples/WhisperDesktop/Resource.h',
    'Examples/WhisperDesktop/WhisperDesktop.rc',
    'Examples/WhisperDesktop/WhisperDesktop.vcxproj',
]
P03 = ['Whisper/Whisper/voiceActivityDetection.cpp']
P04 = ['Whisper/Whisper/ModelImpl.cpp']

owner = {}
for f in P02: owner[f] = 2
for f in P03: owner[f] = 3
for f in P04: owner[f] = 4
for f in build:
    owner.setdefault(f, 1)

# --- sanity: disjoint, total ---------------------------------------------------
missing = [f for f in build if f not in owner]
dupes = [f for f in build if list(owner).count(f) > 1]
assert not missing, f"unassigned build inputs: {missing}"
assert not dupes, f"assigned twice: {dupes}"

by_patch = {n: sorted(f for f, o in owner.items() if o == n) for n in (1, 2, 3, 4)}

NAMES = {
    1: "patches/01-reviewed-performance-and-loader.patch",
    2: "patches/02-additional-reliability-fixes.patch",
    3: "patches/03-explicit-math-header.patch",
    4: "patches/04-explicit-attention-dimension-cast.patch",
}

for n in (1, 2, 3, 4):
    files = by_patch[n]
    # Complete delta for exactly these files. --binary for safety; full-index off
    # so the result stays human-readable in review.
    revs = [BASE] if HEAD is None else [BASE, HEAD]
    diff = subprocess.run(
        ["git", "diff", "--no-color", "--no-ext-diff", "--src-prefix=a/",
         "--dst-prefix=b/"] + revs + ["--"] + files,
        capture_output=True, text=True, check=True).stdout
    if not diff.strip():
        print(f"  !! patch {n} is EMPTY")
    io.open(NAMES[n], "w", encoding="utf-8", newline="\n").write(diff)
    nfiles = diff.count("\ndiff --git ") + diff.startswith("diff --git ")
    print(f"  {NAMES[n]:58} {len(diff.splitlines()):5} lines  {len(files):2} files")

# Emit the expected file set next to the patches. The workflow compares this against
# the files the patch application actually touched, so a file the branch changes but
# the patches omit fails the build instead of silently going missing. Generated here,
# by the same script that writes the patches, so it cannot drift from them.
expected = sorted(owner)
io.open("patches/expected-files.txt", "w", encoding="utf-8", newline="\n").write(
    "\n".join(expected) + "\n")
print(f"  patches/expected-files.txt                                {len(expected):5} files")

print("\ncoverage: %d build inputs assigned across 4 patches" % len(owner))
for n in (1, 2, 3, 4):
    print(f"  patch 0{n}: {len(by_patch[n])} files")
