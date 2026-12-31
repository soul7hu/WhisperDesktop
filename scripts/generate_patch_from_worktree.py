#!/usr/bin/env python3
"""Generate a cumulative source patch from two exact worktree snapshots.

The committed patch file supplies the intended file list only. The actual
unified diff is regenerated from the clean cumulative worktree and the exact
checked-out branch source. This removes manual hunk-offset/context editing.
Files without a final newline are marked explicitly so the next file header
cannot be concatenated onto the final hunk line.
"""
from __future__ import annotations

import argparse
import difflib
import hashlib
import json
import re
from pathlib import Path


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def split_source_lines(text: str) -> list[str]:
    """Split on LF only, preserving each line's exact ending.

    str.splitlines() also breaks at VT/FF/FS/GS/RS/NEL/LS/PS, which turns an
    ordinary content character into a bogus patch line boundary and can emit
    a patch git apply rejects (T8)."""
    lines: list[str] = []
    start = 0
    for index, char in enumerate(text):
        if char == "\n":
            lines.append(text[start:index + 1])
            start = index + 1
    if start < len(text):
        lines.append(text[start:])
    return lines


def endings(data: bytes) -> dict[str, int]:
    return {
        "crlf": data.count(b"\r\n"),
        "lf_only": data.count(b"\n") - data.count(b"\r\n"),
        "cr_only": data.count(b"\r") - data.count(b"\r\n"),
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--base-root", required=True, type=Path)
    parser.add_argument("--target-root", required=True, type=Path)
    parser.add_argument("--manifest-patch", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--report", required=True, type=Path)
    args = parser.parse_args()

    manifest_text = args.manifest_patch.read_text(encoding="utf-8")
    paths: list[str] = []
    for line in manifest_text.splitlines():
        match = re.match(r"^diff --git a/(.+) b/(.+)$", line)
        if not match:
            continue
        old_name, new_name = match.groups()
        if old_name != new_name or old_name.startswith("/") or ".." in Path(old_name).parts:
            raise SystemExit(f"Unsafe or renamed patch manifest path: {line}")
        if old_name not in paths:
            paths.append(old_name)
    if not paths:
        raise SystemExit("Patch manifest contains no diff --git paths")

    chunks: list[str] = []
    report_files: list[dict[str, object]] = []
    skipped_absent_paths: list[str] = []
    no_newline_markers = 0
    for relative in paths:
        old_path = args.base_root / relative
        new_path = args.target_root / relative
        old_exists = old_path.is_file()
        new_exists = new_path.is_file()
        if not old_exists and not new_exists:
            # Historical manifests can retain a path removed from both exact
            # snapshots. It contributes no final source bytes, so report and
            # skip it instead of failing an otherwise reproducible patch.
            skipped_absent_paths.append(relative)
            continue
        old_bytes = old_path.read_bytes() if old_exists else b""
        new_bytes = new_path.read_bytes() if new_exists else b""
        if b"\0" in old_bytes or b"\0" in new_bytes:
            raise SystemExit(f"Binary file is not supported by this source-patch generator: {relative}")
        if old_bytes == new_bytes:
            continue

        old_text = old_bytes.decode("utf-8", errors="surrogateescape")
        new_text = new_bytes.decode("utf-8", errors="surrogateescape")
        old_lines = split_source_lines(old_text)
        new_lines = split_source_lines(new_text)
        from_name = f"a/{relative}" if old_exists else "/dev/null"
        to_name = f"b/{relative}" if new_exists else "/dev/null"

        chunks.append(f"diff --git a/{relative} b/{relative}\n")
        if not old_exists:
            chunks.append("new file mode 100644\n")
        elif not new_exists:
            chunks.append("deleted file mode 100644\n")
        diff_lines = difflib.unified_diff(
            old_lines, new_lines, fromfile=from_name, tofile=to_name,
            n=3, lineterm="\n"
        )
        for diff_line in diff_lines:
            if diff_line and diff_line[0] in " +-" and not diff_line.endswith("\n"):
                chunks.append(diff_line + "\n")
                chunks.append("\\ No newline at end of file\n")
                no_newline_markers += 1
            else:
                chunks.append(diff_line)
        report_files.append({
            "path": relative,
            "old_exists": old_exists,
            "new_exists": new_exists,
            "old_bytes": len(old_bytes),
            "new_bytes": len(new_bytes),
            "old_sha256": sha256(old_bytes) if old_exists else None,
            "new_sha256": sha256(new_bytes) if new_exists else None,
            "old_line_endings": endings(old_bytes),
            "new_line_endings": endings(new_bytes),
        })

    if not chunks:
        raise SystemExit("Patch manifest generated no changes; refusing an empty candidate")

    output_bytes = "".join(chunks).encode("utf-8", errors="surrogateescape")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(output_bytes)
    report = {
        "method": "diff exact base worktree against target worktree using the committed patch manifest",
        "paths_from_manifest": paths,
        "changed_files": report_files,
        "skipped_absent_paths": skipped_absent_paths,
        "no_newline_markers": no_newline_markers,
        "generated_patch_bytes": len(output_bytes),
        "generated_patch_sha256": sha256(output_bytes),
    }
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
