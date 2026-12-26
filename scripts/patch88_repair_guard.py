#!/usr/bin/env python3
"""Safety gate for regenerating Patch 88 from an event-pinned post-87 tree."""
from __future__ import annotations
import argparse
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path
from typing import Any

_BASE_PATCH = re.compile(r"^(?:0[1-9]|[1-7][0-9]|8[0-7])-[^/]+\.patch$")


def _git(root: Path, *args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(["git", "-C", str(root), *args], check=False, capture_output=True, text=True)


def _patch_hashes(root: Path) -> dict[str, str]:
    patch_dir = root / "patches"
    if not patch_dir.is_dir():
        return {}
    result: dict[str, str] = {}
    for path in sorted(patch_dir.iterdir(), key=lambda p: p.name):
        if path.is_file() and _BASE_PATCH.fullmatch(path.name):
            result[path.relative_to(root).as_posix()] = hashlib.sha256(path.read_bytes()).hexdigest()
    return result


def verify_patch88_repair_base(event_root: Path | str, repair_root: Path | str, event_sha: str) -> dict[str, Any]:
    event_root, repair_root = Path(event_root).resolve(), Path(repair_root).resolve()
    if not event_root.is_dir() or not repair_root.is_dir():
        raise ValueError("event and repair roots must both be existing directories")
    if not event_sha:
        raise ValueError("event SHA must not be empty")
    tip = _git(repair_root, "rev-parse", "HEAD")
    if tip.returncode != 0:
        raise RuntimeError(f"cannot resolve repair worktree HEAD: {tip.stderr.strip()}")
    branch_tip = tip.stdout.strip().lower()
    ancestry = _git(repair_root, "merge-base", "--is-ancestor", event_sha, branch_tip)
    is_ancestor = ancestry.returncode == 0

    event_hashes, repair_hashes = _patch_hashes(event_root), _patch_hashes(repair_root)
    event_names, repair_names = set(event_hashes), set(repair_hashes)
    missing, extra = sorted(event_names - repair_names), sorted(repair_names - event_names)
    mismatches = [
        {"path": name, "event_sha256": event_hashes[name], "repair_sha256": repair_hashes[name]}
        for name in sorted(event_names & repair_names) if event_hashes[name] != repair_hashes[name]
    ]
    reasons: list[str] = []
    if not is_ancestor:
        reasons.append(f"event SHA {event_sha.lower()} is not an ancestor of fetched branch tip {branch_tip}")
    if not event_hashes:
        reasons.append("no numbered Patch 01-87 files were found in the event checkout")
    if missing:
        reasons.append("base patch files missing from repair worktree: " + ", ".join(missing))
    if extra:
        reasons.append("extra base patch files in repair worktree: " + ", ".join(extra))
    if mismatches:
        reasons.append("base patch SHA-256 mismatch: " + ", ".join(item["path"] for item in mismatches))
    safe = not reasons
    return {
        "safe": safe,
        "reason": "; ".join(reasons) if reasons else "event ancestry and Patch 01-87 hashes match",
        "event_sha": event_sha.lower(),
        "branch_tip": branch_tip,
        "event_patch_count": len(event_hashes),
        "repair_patch_count": len(repair_hashes),
        "event_patches": event_hashes,
        "repair_patches": repair_hashes,
        "missing_from_repair": missing,
        "extra_in_repair": extra,
        "hash_mismatches": mismatches,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--event-root", required=True, type=Path)
    parser.add_argument("--repair-root", required=True, type=Path)
    parser.add_argument("--event-sha", required=True)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    try:
        report = verify_patch88_repair_base(args.event_root, args.repair_root, args.event_sha)
    except Exception as exc:
        print(f"Patch 88 repair guard error: {exc}", file=sys.stderr)
        return 1
    encoded = json.dumps(report, indent=2, sort_keys=True) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded, encoding="utf-8")
    print(encoded, end="")
    return 0 if report["safe"] else 2


if __name__ == "__main__":
    raise SystemExit(main())
