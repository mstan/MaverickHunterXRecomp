#!/usr/bin/env python3
"""Black-box and unit tests for schema, CSO, and snapshot verification."""

from __future__ import annotations

import copy
import hashlib
import importlib.util
import io
import json
import os
from pathlib import Path
import stat
import struct
import subprocess
import sys
import tempfile
import unittest


def _this_file() -> Path:
    text = str(__file__).replace("\\", "/")
    path = Path(text)
    return (path if path.is_absolute() else Path.cwd() / path).resolve()


REPOSITORY_ROOT = _this_file().parents[1]
SCRIPT = REPOSITORY_ROOT / "tools" / "verify_input_manifest.py"
SPEC = importlib.util.spec_from_file_location("verify_input_manifest", SCRIPT)
if SPEC is None or SPEC.loader is None:
    raise RuntimeError(f"cannot load verifier from {SCRIPT}")
VERIFIER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(VERIFIER)


def make_cso(
    *,
    magic: bytes = b"CISO",
    header_size: int = 24,
    logical_size: int = 4096,
    block_size: int = 2048,
    version: int = 1,
    align: int = 0,
    offsets: list[int] | None = None,
) -> bytes:
    block_count = (logical_size + block_size - 1) // block_size
    index_count = block_count + 1
    data_start = header_size + index_count * 4
    if offsets is None:
        offsets = [data_start + index * block_size for index in range(index_count)]
    header = struct.pack(
        "<4sIQIBB2s",
        magic,
        header_size,
        logical_size,
        block_size,
        version,
        align,
        b"\0\0",
    )
    padding = b"\0" * (header_size - len(header))
    index = b"".join(struct.pack("<I", value) for value in offsets)
    final_offset = data_start + block_count * block_size
    payload = bytes((position % 251) + 1 for position in range(final_offset - data_start))
    return header + padding + index + payload


def canonical_manifest(payload: bytes, *, status: str = "available") -> str:
    return (
        "schema_version = 1\n\n"
        "[game]\n"
        'id = "megaman-x-maverick-hunter"\n'
        'title = "Mega Man Maverick Hunter X"\n'
        'platform = "psp"\n\n'
        "[machine]\n"
        'model_generation = "01g"\n'
        'firmware_version = "6.61"\n'
        "ram_mib = 32\n\n"
        "[input]\n"
        f'status = "{status}"\n'
        'role = "commercial_umd_dump"\n'
        'path = "Megaman Maverick Hunter X.cso"\n'
        'format = "cso"\n'
        'hash_algorithm = "sha256"\n'
        f"byte_size = {len(payload)}\n"
        f'sha256 = "{hashlib.sha256(payload).hexdigest()}"\n'
    )


def canonical_dict(payload: bytes) -> dict[str, object]:
    return {
        "schema_version": 1,
        "game": dict(VERIFIER.CANONICAL_GAME),
        "machine": dict(VERIFIER.CANONICAL_MACHINE),
        "input": {
            "status": "available",
            **VERIFIER.CANONICAL_INPUT,
            "byte_size": len(payload),
            "sha256": hashlib.sha256(payload).hexdigest(),
        },
    }


class ManifestSchemaTests(unittest.TestCase):
    def setUp(self) -> None:
        self.payload = make_cso()

    def test_accepts_only_complete_canonical_schema(self) -> None:
        VERIFIER.validate_manifest_schema(canonical_dict(self.payload))
        tables = {
            "game": set(VERIFIER.CANONICAL_GAME),
            "machine": set(VERIFIER.CANONICAL_MACHINE),
            "input": set(VERIFIER.INPUT_KEYS),
        }
        for table, keys in tables.items():
            for key in keys:
                candidate = copy.deepcopy(canonical_dict(self.payload))
                del candidate[table][key]  # type: ignore[index]
                with self.subTest(table=table, missing=key):
                    with self.assertRaisesRegex(VERIFIER.ManifestError, "missing"):
                        VERIFIER.validate_manifest_schema(candidate)

    def test_rejects_boolean_schema_version(self) -> None:
        candidate = canonical_dict(self.payload)
        candidate["schema_version"] = True
        with self.assertRaisesRegex(VERIFIER.ManifestError, "integer 1"):
            VERIFIER.validate_manifest_schema(candidate)

    def test_rejects_unknown_keys(self) -> None:
        candidate = canonical_dict(self.payload)
        candidate["derived_bytes"] = "hidden"
        with self.assertRaisesRegex(VERIFIER.ManifestError, "unknown derived_bytes"):
            VERIFIER.validate_manifest_schema(candidate)

    def test_rejects_noncanonical_case(self) -> None:
        candidate = canonical_dict(self.payload)
        candidate["game"]["platform"] = "PSP"  # type: ignore[index]
        with self.assertRaisesRegex(VERIFIER.ManifestError, "exactly 'psp'"):
            VERIFIER.validate_manifest_schema(candidate)


class CsoStructureTests(unittest.TestCase):
    def validate(self, payload: bytes):
        return VERIFIER.validate_cso(io.BytesIO(payload), len(payload))

    def test_accepts_synthetic_valid_cso(self) -> None:
        info = self.validate(make_cso())
        self.assertEqual(info.logical_size, 4096)
        self.assertEqual(info.block_size, 2048)
        self.assertEqual(info.block_count, 2)

    def test_rejects_all_zero_input(self) -> None:
        with self.assertRaisesRegex(VERIFIER.ManifestError, "bad CSO magic"):
            self.validate(b"\0" * 128)

    def test_rejects_truncated_header_and_index(self) -> None:
        with self.assertRaisesRegex(VERIFIER.ManifestError, "truncated"):
            self.validate(b"CISO")
        payload = make_cso(logical_size=8192)[:32]
        with self.assertRaisesRegex(VERIFIER.ManifestError, "index table is truncated"):
            self.validate(payload)

    def test_rejects_bad_magic(self) -> None:
        with self.assertRaisesRegex(VERIFIER.ManifestError, "bad CSO magic"):
            self.validate(make_cso(magic=b"NOPE"))

    def test_rejects_nonmonotonic_index(self) -> None:
        data_start = 24 + 3 * 4
        payload = make_cso(offsets=[data_start, data_start + 2048, data_start + 1024])
        with self.assertRaisesRegex(VERIFIER.ManifestError, "not monotonic"):
            self.validate(payload)

    def test_rejects_out_of_range_index(self) -> None:
        valid = make_cso()
        data_start = 24 + 3 * 4
        payload = make_cso(
            offsets=[data_start, data_start + 2048, len(valid) + 1]
        )
        with self.assertRaisesRegex(VERIFIER.ManifestError, "past file end"):
            self.validate(payload)

    def test_rejects_invalid_header_fields(self) -> None:
        with self.assertRaisesRegex(VERIFIER.ManifestError, "header size"):
            self.validate(make_cso(header_size=20))
        with self.assertRaisesRegex(VERIFIER.ManifestError, "version"):
            self.validate(make_cso(version=2))
        with self.assertRaisesRegex(VERIFIER.ManifestError, "logical size"):
            self.validate(make_cso(logical_size=0))
        with self.assertRaisesRegex(VERIFIER.ManifestError, "power of two"):
            self.validate(make_cso(block_size=1024))


class SnapshotContractTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temporary_directory = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary_directory.name) / "repository"
        self.root.mkdir()
        self.payload = make_cso()
        self.input_path = self.root / VERIFIER.CANONICAL_INPUT["path"]
        self.input_path.write_bytes(self.payload)
        self.manifest_path = self.root / "game.toml"
        self.manifest_path.write_text(canonical_manifest(self.payload), encoding="utf-8")

    def tearDown(self) -> None:
        self.temporary_directory.cleanup()

    def test_materializes_content_addressed_snapshot_and_contract(self) -> None:
        contract = self.root / "output" / "verified-input.json"
        materialize_dir = contract.parent / "verified-inputs"
        result = VERIFIER.verify_and_materialize(
            self.manifest_path, materialize_dir, contract
        )
        digest = hashlib.sha256(self.payload).hexdigest()
        self.assertEqual(result.materialized_path.name, f"{digest}.cso")
        self.assertEqual(result.materialized_path.read_bytes(), self.payload)
        contract_data = json.loads(contract.read_text(encoding="utf-8"))
        self.assertEqual(
            contract_data["materialized_path"], f"verified-inputs/{digest}.cso"
        )
        checked = VERIFIER.check_contract(contract)
        self.assertEqual(checked.sha256, digest)

        second = VERIFIER.verify_and_materialize(
            self.manifest_path, materialize_dir, contract
        )
        self.assertEqual(second.materialized_path, result.materialized_path)

        self.input_path.write_bytes(b"changed after snapshot")
        self.assertEqual(result.materialized_path.read_bytes(), self.payload)
        VERIFIER.check_contract(contract)

    def test_contract_rejects_tampered_materialization(self) -> None:
        contract = self.root / "output" / "verified-input.json"
        result = VERIFIER.verify_and_materialize(
            self.manifest_path, contract.parent / "verified-inputs", contract
        )
        result.materialized_path.chmod(stat.S_IWRITE | stat.S_IREAD)
        result.materialized_path.write_bytes(self.payload[:-1] + b"X")
        with self.assertRaisesRegex(VERIFIER.ManifestError, "digest"):
            VERIFIER.check_contract(contract)

    def test_invalid_manifest_status_fails_closed(self) -> None:
        self.manifest_path.write_text(
            canonical_manifest(self.payload, status="invalid"), encoding="utf-8"
        )
        with self.assertRaisesRegex(VERIFIER.ManifestError, "invalid/unavailable"):
            VERIFIER.verify_and_materialize(self.manifest_path)


class InvocationRegressionTests(unittest.TestCase):
    def test_cygwin_managed_drive_colon_matches_ascii_drive_colon(self) -> None:
        encoded = "C\uf03a/Users/PathRegression/build"
        self.assertEqual(
            VERIFIER.portable_path(encoded),
            VERIFIER.portable_path("C:/Users/PathRegression/build"),
        )

    def test_rejects_ambiguous_private_use_and_control_paths(self) -> None:
        with self.assertRaisesRegex(VERIFIER.ManifestError, "ambiguous"):
            VERIFIER.portable_path("C:/Users/bad\uf041path")
        with self.assertRaisesRegex(VERIFIER.ManifestError, "forbidden"):
            VERIFIER.portable_path("C:/Users/bad\npath")

    def test_powershell_backslash_invocation_resolves_default_manifest(self) -> None:
        completed = subprocess.run(
            [sys.executable, r".\tools\verify_input_manifest.py"],
            cwd=REPOSITORY_ROOT,
            capture_output=True,
            text=True,
            timeout=30,
        )
        self.assertEqual(completed.returncode, 1)
        self.assertIn("bad CSO magic", completed.stderr)
        self.assertNotIn("No such file or directory", completed.stderr)


if __name__ == "__main__":
    unittest.main()
