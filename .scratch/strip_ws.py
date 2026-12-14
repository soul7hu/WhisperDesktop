#!/usr/bin/env python3
"""
Strip trailing whitespace from every line of the given files, preserving each
line's own EOL style (CRLF stays CRLF, LF stays LF). Whitespace-only lines
become genuinely empty (but keep their EOL).

This makes the regenerated patches pass the workflow's `git diff --check` gate.
"""
import io, sys

CR = b"\r"
SP = b" \t"


def clean(path):
    raw = io.open(path, "rb").read()
    parts = raw.split(b"\n")
    out = []
    changed = 0
    for line in parts:
        had_cr = line.endswith(CR)
        body = line[:-1] if had_cr else line
        stripped = body.rstrip(SP)
        # a line that is nothing but tabs/spaces (or CR) becomes empty
        if stripped == b"" and body != b"":
            stripped = b""
        if stripped != body:
            changed += 1
        out.append(stripped + (CR if had_cr else b""))
    io.open(path, "wb").write(b"\n".join(out))

    # verify
    bad = 0
    for line in io.open(path, "rb").read().split(b"\n"):
        body = line[:-1] if line.endswith(CR) else line
        if body != body.rstrip(SP):
            bad += 1
    print(f"{path}: {changed} line(s) cleaned, {bad} trailing-WS line(s) remain")
    return bad


rc = 0
for p in sys.argv[1:]:
    rc |= clean(p)
sys.exit(1 if rc else 0)
