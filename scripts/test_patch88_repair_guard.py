#!/usr/bin/env python3
"""Self-tests for the Patch 88 branch-repair safety gate."""
from __future__ import annotations
import subprocess
import tempfile
from pathlib import Path
from patch88_repair_guard import verify_patch88_repair_base


def git(root: Path, *args: str) -> str:
    return subprocess.run(["git", "-C", str(root), *args], check=True, capture_output=True, text=True).stdout.strip()


def commit(root: Path, message: str) -> str:
    git(root, "add", "-A")
    git(root, "commit", "-m", message)
    return git(root, "rev-parse", "HEAD")


def init_repo(root: Path) -> None:
    root.mkdir(parents=True, exist_ok=True)
    git(root, "init")
    git(root, "config", "user.name", "Patch88 Guard Tests")
    git(root, "config", "user.email", "patch88-guard-tests@example.invalid")


def add_worktree(repo: Path, path: Path, sha: str) -> Path:
    git(repo, "worktree", "add", "--detach", str(path), sha)
    return path


def main() -> int:
    with tempfile.TemporaryDirectory(prefix="patch88-guard-") as temp:
        root = Path(temp)
        repo = root / "repo"
        init_repo(repo)
        (repo / "patches").mkdir()
        (repo / "patches" / "01-base.patch").write_bytes(b"base-01\n")
        (repo / "patches" / "87-final.patch").write_bytes(b"base-87\n")
        (repo / "source.txt").write_text("baseline\n", encoding="utf-8")
        event_sha = commit(repo, "post-87 baseline")
        event_root = add_worktree(repo, root / "event", event_sha)

        (repo / "source.txt").write_text("branch source advanced\n", encoding="utf-8")
        branch_tip = commit(repo, "advance source without changing base patches")
        repair_root = add_worktree(repo, root / "repair-safe", branch_tip)
        safe = verify_patch88_repair_base(event_root, repair_root, event_sha)
        assert safe["safe"], safe
        assert safe["event_patch_count"] == 2

        (repo / "patches" / "01-base.patch").write_bytes(b"changed-base-01\n")
        mismatch_tip = commit(repo, "change Patch 01")
        mismatch_root = add_worktree(repo, root / "repair-mismatch", mismatch_tip)
        mismatch = verify_patch88_repair_base(event_root, mismatch_root, event_sha)
        assert not mismatch["safe"], mismatch
        assert any(item["path"] == "patches/01-base.patch" for item in mismatch["hash_mismatches"])

        (repo / "patches" / "02-extra.patch").write_bytes(b"extra-base-02\n")
        extra_tip = commit(repo, "add unexpected base patch")
        extra_root = add_worktree(repo, root / "repair-extra", extra_tip)
        extra = verify_patch88_repair_base(event_root, extra_root, event_sha)
        assert not extra["safe"], extra
        assert "patches/02-extra.patch" in extra["extra_in_repair"]

        unrelated = root / "unrelated"
        init_repo(unrelated)
        (unrelated / "patches").mkdir()
        (unrelated / "patches" / "01-base.patch").write_bytes(b"base-01\n")
        (unrelated / "patches" / "87-final.patch").write_bytes(b"base-87\n")
        (unrelated / "source.txt").write_text("unrelated history\n", encoding="utf-8")
        commit(unrelated, "unrelated root")
        not_ancestor = verify_patch88_repair_base(event_root, unrelated, event_sha)
        assert not not_ancestor["safe"], not_ancestor
        assert "not an ancestor" in not_ancestor["reason"]

        for worktree in (event_root, repair_root, mismatch_root, extra_root):
            subprocess.run(["git", "-C", str(repo), "worktree", "remove", "--force", str(worktree)],
                           check=False, capture_output=True, text=True)

    print("Patch 88 repair guard tests passed (safe descendant, hash mismatch, file-set mismatch, non-ancestor).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
