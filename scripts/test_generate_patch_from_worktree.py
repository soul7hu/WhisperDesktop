#!/usr/bin/env python3
"""Regression test for mixed line endings and missing final newlines."""
from __future__ import annotations

import subprocess
import sys
import tempfile
import json
import shutil
from pathlib import Path


def run(command: list[str], cwd: Path) -> None:
    subprocess.run(command, cwd=cwd, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)


def main() -> int:
    git = shutil.which("git")
    with tempfile.TemporaryDirectory(prefix="patch-generator-test-") as temporary:
        root = Path(temporary)
        base = root / "base"
        target = root / "target"
        base.mkdir()
        target.mkdir()

        (base / "mixed.txt").write_bytes(b"first\r\nold\fline\vwith\x1ccontrols\r\nlast old")
        (target / "mixed.txt").write_bytes(b"first\r\nnew\fline\vwith\x1ccontrols\nlast new")
        (base / "deleted.txt").write_bytes(b"remove me\r\n")
        (target / "added.txt").write_bytes(b"new file\r\n")

        manifest = root / "manifest.patch"
        manifest.write_text(
            "diff --git a/mixed.txt b/mixed.txt\n"
            "diff --git a/deleted.txt b/deleted.txt\n"
            "diff --git a/added.txt b/added.txt\n"
            "diff --git a/removed-from-both.txt b/removed-from-both.txt\n",
            encoding="utf-8",
        )
        output = root / "generated.patch"
        report = root / "report.json"
        generator = Path(__file__).with_name("generate_patch_from_worktree.py")
        generator_source = generator.read_text(encoding="utf-8")
        if "Patch 88" in generator_source:
            raise AssertionError("generic patch generator still contains Patch 88-specific wording")
        run([sys.executable, str(generator), "--base-root", str(base), "--target-root", str(target),
             "--manifest-patch", str(manifest), "--output", str(output), "--report", str(report)], root)

        patch = output.read_bytes()
        lines = patch.splitlines()
        headers = [line for line in lines if line.startswith(b"diff --git ")]
        if len(headers) != 3:
            raise AssertionError(f"expected 3 standalone diff headers, got {len(headers)}")
        if not patch.endswith(b"\n"):
            raise AssertionError("generated patch does not end with a newline")
        if b"\\ No newline at end of file\n" not in patch:
            raise AssertionError("missing final-newline marker was not emitted")
        report_data = json.loads(report.read_text(encoding="utf-8"))
        if report_data.get("no_newline_markers") != 2:
            raise AssertionError(f"expected 2 EOF markers, got {report_data.get('no_newline_markers')}")
        if report_data.get("paths_from_manifest") != ["mixed.txt", "deleted.txt", "added.txt", "removed-from-both.txt"]:
            raise AssertionError("generator report did not preserve the manifest path list")
        if report_data.get("skipped_absent_paths") != ["removed-from-both.txt"]:
            raise AssertionError("generator did not explicitly report the stale path absent from both trees")
        if len(report_data.get("changed_files", [])) != 3:
            raise AssertionError("generator reported the wrong number of actual changed files")

        # Verify the generated patch is accepted and reproduces the exact target
        # bytes, including CRLF/LF distinctions and files without final newline.
        if git:
            run([git, "init", "-q"], base)
            run([git, "config", "core.autocrlf", "false"], base)
            run([git, "config", "user.name", "Patch Generator Test"], base)
            run([git, "config", "user.email", "patch-generator@example.invalid"], base)
            run([git, "add", "--all"], base)
            run([git, "commit", "-m", "base fixture"], base)
            run([git, "apply", "--check", str(output)], base)
            run([git, "apply", str(output)], base)

            for name in ("mixed.txt", "added.txt"):
                if (base / name).read_bytes() != (target / name).read_bytes():
                    raise AssertionError(f"applied patch did not reproduce target bytes for {name}")
            if (base / "deleted.txt").exists():
                raise AssertionError("deleted file still exists after applying generated patch")
        else:
            print("Git apply check skipped locally; Reliability runner performs it.")

    print("Patch generator mixed-line-ending/no-final-newline regression passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
