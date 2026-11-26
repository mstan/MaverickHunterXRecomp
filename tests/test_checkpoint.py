#!/usr/bin/env python3
"""Source admission controls; never compile or execute the PSP application."""
import copy
import importlib.util
import json
import os
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("mhx_build", ROOT / "tools/build.py")
BUILD = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(BUILD)


class CheckpointControls(unittest.TestCase):
    def test_wrong_engine_rejects_before_source_copy(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / 'Source'
            source.mkdir()
            sentinel = source / 'sentinel.txt'
            sentinel.write_text('original source stays unchanged')
            output = Path(directory) / 'candidate'
            with mock.patch.object(BUILD.subprocess, 'check_output', return_value='0' * 40 + '\n'), \
                    mock.patch.object(BUILD.shutil, 'copytree', side_effect=AssertionError('must reject before copying')):
                with self.assertRaisesRegex(BUILD.CheckpointError, 'exact engine submodule'):
                    BUILD.prepare_migration(source, output)
            self.assertFalse(output.exists())
            self.assertEqual(sentinel.read_text(), 'original source stays unchanged')

    def test_current_manifest_keeps_input_and_build_origin_separate(self):
        config = BUILD.manifest()
        self.assertEqual(config["game"]["disc_id"], "ULUS10068")
        self.assertEqual(config["game"]["disc_version"], "1.01")
        self.assertNotIn("path", config["input"])
        self.assertEqual(config["input"]["format"], "iso")
        self.assertRegex(BUILD.engine_pin(), r"^[0-9a-f]{40}$")

    def test_wrong_actual_input_rejects_before_reading_as_a_game(self):
        with tempfile.TemporaryDirectory() as directory:
            image = Path(directory) / "wrong.iso"
            image.write_bytes(b"not the admitted ISO")
            with self.assertRaisesRegex(BUILD.CheckpointError, "size mismatch"):
                BUILD.verify_image(image, BUILD.manifest())

    def test_parent_spelling_cannot_hide_source_inside_thin_repository(self):
        # PSPLLR is the sibling checkout used by this stand-up. A portable
        # fallback uses the existing tests directory as a harmless pivot.
        pivot = ROOT.parent / "PSPLLR"
        if not pivot.is_dir():
            pivot = ROOT / "tests"
            spelling = pivot / ".." / "private-source"
        else:
            spelling = pivot / ".." / ROOT.name / "private-source"
        private = ROOT / "private-source"
        created = not private.exists()
        private.mkdir(exist_ok=True)
        try:
            with tempfile.TemporaryDirectory(prefix="containment-control-", dir=private) as directory:
                source = Path(directory) / "Source"
                source.mkdir()
                (source / "build-identity.json").write_text("{}")
                raw = spelling / source.parent.name / "Source"
                self.assertEqual(raw.resolve(), source.resolve())
                with self.assertRaisesRegex(BUILD.CheckpointError, "outside this thin repository"):
                    BUILD.validate_source(raw, BUILD.manifest())
        finally:
            if created:
                private.rmdir()  # Empty only; never remove an existing private profile/tree.

    @unittest.skipUnless(os.environ.get("MHX_TEST_SOURCE"), "set MHX_TEST_SOURCE to the real private Source folder")
    def test_actual_source_positive_and_wrong_origin_aot_rejections(self):
        source = Path(os.environ["MHX_TEST_SOURCE"])
        config = BUILD.manifest()
        self.assertEqual(BUILD.validate_source(source, config)["frozen_sources"], 93)
        identity = json.loads((source / "build-identity.json").read_bytes())
        wrong = copy.deepcopy(identity)
        wrong["selected_backends"]["loading"] = "reference"
        with self.assertRaisesRegex(BUILD.CheckpointError, "backend mismatch: loading"):
            BUILD.validate_identity(wrong, config["qualified"])
        wrong = copy.deepcopy(identity)
        wrong['selected_backends']['host']='owned-sdl3-linux-window'
        with self.assertRaisesRegex(BUILD.CheckpointError,'window/diagnostic selection mismatch'):
            BUILD.validate_identity(wrong,config['qualified'])
        wrong = copy.deepcopy(identity)
        wrong["runtime_build_source_commit"] = "0" * 40
        with self.assertRaisesRegex(BUILD.CheckpointError, "build origin mismatch"):
            BUILD.validate_identity(wrong, config["qualified"])
        wrong = copy.deepcopy(identity)
        next(row for row in wrong["frozen_runtime_sources"] if row["relative"] == BUILD.AOT)["sha256"] = "0" * 64
        with self.assertRaisesRegex(BUILD.CheckpointError, "AOT source pin mismatch"):
            BUILD.validate_identity(wrong, config["qualified"])
        # A real corrupt source file must also reject, not merely a wrong row.
        # Only 3 tiny authored/copied metadata files; no bulk source/AOT copy.
        with tempfile.TemporaryDirectory() as directory:
            private = Path(directory)
            shutil.copyfile(source / "Build.cmd", private / "Build.cmd")
            shutil.copyfile(source / "build-identity.json", private / "build-identity.json")
            bad_aot = private / "runtime" / BUILD.AOT
            bad_aot.parent.mkdir(parents=True)
            bad_aot.write_bytes(b"corrupt AOT; do not compile")
            with self.assertRaisesRegex(BUILD.CheckpointError, "input size mismatch"):
                BUILD.validate_source(private, config)
        for name in ("../escape.cpp", "/absolute.cpp", "C:/escape.cpp", "Core/../escape.cpp"):
            wrong = copy.deepcopy(identity)
            wrong["frozen_runtime_sources"][0]["relative"] = name
            with self.subTest(name=name), self.assertRaisesRegex(BUILD.CheckpointError, "unsafe"):
                BUILD.validate_identity(wrong, config["qualified"])


if __name__ == "__main__":
    unittest.main()
