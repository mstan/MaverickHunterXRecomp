#!/usr/bin/env python3
"""Black-box tests for the thin-repository purity audit."""

from __future__ import annotations

import importlib.util
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest import mock


def _this_file() -> Path:
    text = str(__file__).replace("\\", "/")
    path = Path(text)
    return (path if path.is_absolute() else Path.cwd() / path).resolve()


REPOSITORY_ROOT = _this_file().parents[1]
SCRIPT = REPOSITORY_ROOT / "tools" / "audit_repo.py"
SPEC = importlib.util.spec_from_file_location("audit_repo", SCRIPT)
if SPEC is None or SPEC.loader is None:
    raise RuntimeError(f"cannot load purity auditor from {SCRIPT}")
AUDITOR = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(AUDITOR)


class RepositoryPurityTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temporary_directory = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary_directory.name) / "thin-repo"
        self.root.mkdir()
        subprocess.run(
            ["git", "init", "-q", str(self.root)], check=True
        )
        for relative in AUDITOR.ALLOWED_FILES:
            path = self.root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            if relative in AUDITOR.REVIEWED_ARTWORK:
                path.write_bytes((REPOSITORY_ROOT / relative).read_bytes())
            elif relative.endswith(".py"):
                path.write_text('"""Test fixture."""\n', encoding="utf-8")
            elif relative.endswith(".toml"):
                path.write_text("schema_version = 1\n", encoding="utf-8")
            elif relative == ".gitignore":
                path.write_text("*.cso\nbuild*/\n", encoding="utf-8")
            else:
                path.write_text(f"text fixture for {relative}\n", encoding="utf-8")

    def tearDown(self) -> None:
        self.temporary_directory.cleanup()

    def run_audit(self) -> subprocess.CompletedProcess[str]:
        return subprocess.run(
            [str(Path(__import__("sys").executable)), str(SCRIPT), "--root", str(self.root)],
            capture_output=True,
            text=True,
        )

    def test_cygwin_managed_drive_colon_matches_ascii_drive_colon(self) -> None:
        encoded = "C\uf03a/Users/PathRegression/build"
        self.assertEqual(
            AUDITOR.portable_path(encoded),
            AUDITOR.portable_path("C:/Users/PathRegression/build"),
        )

    def test_accepts_only_matching_canonical_engine_gitlink(self) -> None:
        revision = '1' * 40
        (self.root / '.gitmodules').write_text(
            '[submodule "engine"]\n\tpath = engine\n\turl = https://github.com/mstan/pspllr.git\n')
        (self.root / 'psprecomp.pin').write_text('sha = ' + revision + '\n')
        subprocess.run(['git', '-C', str(self.root), 'update-index', '--add', '--cacheinfo',
                        '160000,' + revision + ',engine'], check=True)
        self.assertEqual(self.run_audit().returncode, 0)
        (self.root / 'psprecomp.pin').write_text('sha = ' + '2' * 40 + '\n')
        result = self.run_audit()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('gitlink and psprecomp.pin disagree', result.stderr)

    def test_rejects_unreviewed_nested_repository(self) -> None:
        subprocess.run(['git', '-C', str(self.root), 'update-index', '--add', '--cacheinfo',
                        '160000,' + '1' * 40 + ',unreviewed'], check=True)
        result = self.run_audit()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('not an ordinary stage-0 file', result.stderr)

    def test_rejects_ambiguous_private_use_and_control_paths(self) -> None:
        with self.assertRaisesRegex(AUDITOR.PurityError, "ambiguous"):
            AUDITOR.portable_path("C:/Users/bad\uf041path")
        with self.assertRaisesRegex(AUDITOR.PurityError, "forbidden"):
            AUDITOR.portable_path("C:/Users/bad\tpath")

    def test_git_transport_timeout_is_reported_without_a_process_cutoff(self) -> None:
        timeout = subprocess.TimeoutExpired(["git", "ls-files"], 10)
        with mock.patch.object(AUDITOR.subprocess, "run", side_effect=timeout) as run:
            with self.assertRaisesRegex(AUDITOR.PurityError, "timed out"):
                AUDITOR._git(self.root, "ls-files", "-z")
            self.assertNotIn("timeout",run.call_args.kwargs)

    def test_private_use_root_entry_is_rejected_before_git_traversal(self) -> None:
        (self.root / ("C" + "\uf03a")).mkdir()
        with mock.patch.object(
            AUDITOR,
            "_git",
            side_effect=AssertionError("Git must not run before path preflight"),
        ):
            with self.assertRaisesRegex(AUDITOR.PurityError, "refusing Git traversal"):
                AUDITOR.audit(self.root)

    def test_accepts_exact_allowlisted_text_and_ignored_local_cso(self) -> None:
        (self.root / "local.cso").write_bytes(b"CISO\0local user bytes")
        completed = self.run_audit()
        self.assertEqual(completed.returncode, 0, completed.stderr)

    def test_rejects_changed_artwork_in_worktree_and_index(self) -> None:
        path = self.root / "assets/boxart.jpg"
        original = path.read_bytes()
        path.write_bytes(b"\xff\xd8unreviewed image\xff\xd9")
        completed = self.run_audit()
        self.assertNotEqual(completed.returncode, 0)
        self.assertIn("reviewed artwork identity mismatch", completed.stderr)
        subprocess.run(["git", "-C", str(self.root), "add", "assets/boxart.jpg"], check=True)
        path.write_bytes(original)
        completed = self.run_audit()
        self.assertNotEqual(completed.returncode, 0)
        self.assertIn("index assets/boxart.jpg", completed.stderr)

    def test_rejects_unignored_extra_file(self) -> None:
        (self.root / "notes.txt").write_text("not allowlisted\n", encoding="utf-8")
        completed = self.run_audit()
        self.assertNotEqual(completed.returncode, 0)
        self.assertIn("forbidden", completed.stderr)

    def test_rejects_force_added_game_content(self) -> None:
        payload = self.root / "forced.cso"
        payload.write_bytes(b"CISO\0game bytes")
        subprocess.run(
            ["git", "-C", str(self.root), "add", "-f", "forced.cso"],
            check=True,
        )
        completed = self.run_audit()
        self.assertNotEqual(completed.returncode, 0)
        self.assertIn("forced.cso", completed.stderr)

    def test_rejects_disguised_binary_in_worktree(self) -> None:
        (self.root / "README.md").write_bytes(b"CISO" + b"\0" * 64)
        completed = self.run_audit()
        self.assertNotEqual(completed.returncode, 0)
        self.assertIn("binary/game-content signature", completed.stderr)

    def test_rejects_disguised_binary_staged_behind_clean_worktree(self) -> None:
        readme = self.root / "README.md"
        readme.write_bytes(b"CISO" + b"\0" * 64)
        subprocess.run(
            ["git", "-C", str(self.root), "add", "README.md"],
            check=True,
        )
        readme.write_text("clean-looking worktree text\n", encoding="utf-8")
        completed = self.run_audit()
        self.assertNotEqual(completed.returncode, 0)
        self.assertIn("index README.md", completed.stderr)


class CheckoutTests(unittest.TestCase):
    def test_a_checkout_has_the_committed_bytes(self) -> None:
        """Git for Windows rewrites line endings unless a file is marked."""
        if not (REPOSITORY_ROOT / ".git").exists():
            self.skipTest("not a checkout")
        lines = subprocess.run(["git", "ls-files", "--eol"], cwd=REPOSITORY_ROOT, capture_output=True, text=True, encoding="utf-8", check=True).stdout.splitlines()
        rows = [line.split("\t")[0].split() + [line.split("\t")[1]] for line in lines if not line.endswith("\tengine")]
        self.assertEqual([row for row in rows if row[2] != "attr/-text" or row[0][2:] != row[1][2:]], [])


if __name__ == "__main__":
    unittest.main()
