#!/usr/bin/env python3
"""Validate the game manifest and materialize one verified CSO snapshot."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import struct
import subprocess
import sys
import tempfile
import tomllib
from typing import Any, BinaryIO, NamedTuple
import unicodedata


CANONICAL_GAME = {
    "id": "megaman-x-maverick-hunter",
    "title": "Mega Man Maverick Hunter X",
    "platform": "psp",
}
CANONICAL_MACHINE = {
    "model_generation": "01g",
    "firmware_version": "6.61",
    "ram_mib": 32,
}
CANONICAL_INPUT = {
    "role": "commercial_umd_dump",
    "path": "Megaman Maverick Hunter X.cso",
    "format": "cso",
    "hash_algorithm": "sha256",
}
TOP_LEVEL_KEYS = frozenset({"schema_version", "game", "machine", "input"})
INPUT_KEYS = frozenset(
    {
        "status",
        "role",
        "path",
        "format",
        "hash_algorithm",
        "byte_size",
        "sha256",
    }
)
WINDOWS_ABSOLUTE = re.compile(r"^[A-Za-z]:[\\/]")
CISO_HEADER = struct.Struct("<4sIQIBB2s")
SUBPROCESS_TIMEOUT_SECONDS = 10


class ManifestError(RuntimeError):
    """Raised when a manifest, source CSO, or verified contract is invalid."""


class CsoInfo(NamedTuple):
    logical_size: int
    block_size: int
    block_count: int
    header_size: int
    alignment_shift: int


class VerifiedInput(NamedTuple):
    relative_path: Path
    byte_size: int
    sha256: str
    materialized_path: Path | None
    contract_path: Path | None


def portable_path(raw_path: str | os.PathLike[str]) -> Path:
    """Normalize native, Cygwin, and PowerShell-style paths."""
    text = os.fspath(raw_path)
    normalized: list[str] = []
    decoded_drive_colon = False
    for position, character in enumerate(text):
        codepoint = ord(character)
        category = unicodedata.category(character)
        # Cygwin managed mounts encode an otherwise-illegal byte as
        # U+F000 + byte. Decode only byte 0x3A in the drive-colon position.
        if 0xF000 <= codepoint <= 0xF0FF:
            decoded = chr(codepoint - 0xF000)
            if position == 1 and re.fullmatch(r"[A-Za-z]", text[0]) and decoded == ":":
                normalized.append(decoded)
                decoded_drive_colon = True
                continue
            raise ManifestError(
                f"ambiguous Cygwin managed-name byte U+{codepoint:04X} in path"
            )
        if category.startswith("C"):
            raise ManifestError(
                f"control/private-use character U+{codepoint:04X} is forbidden in paths"
            )
        normalized.append(character)
    text = "".join(normalized)
    if decoded_drive_colon and not WINDOWS_ABSOLUTE.match(text):
        raise ManifestError("managed-name drive colon is not followed by an absolute path")

    if os.name == "posix" and WINDOWS_ABSOLUTE.match(text):
        try:
            conversion = subprocess.run(
                ["cygpath", "-u", "--", text],
                check=True,
                capture_output=True,
                text=True,
                timeout=SUBPROCESS_TIMEOUT_SECONDS,
            )
        except (OSError, subprocess.CalledProcessError, subprocess.TimeoutExpired) as error:
            raise ManifestError(f"cannot normalize Windows path {text!r}: {error}") from error
        text = conversion.stdout.strip()
    elif os.name == "posix":
        text = text.replace("\\", "/")

    path = Path(text)
    if not path.is_absolute():
        path = Path.cwd() / path
    return path.resolve()


def _require_exact_keys(table: dict[str, Any], expected: frozenset[str], label: str) -> None:
    actual = frozenset(table)
    missing = sorted(expected - actual)
    unknown = sorted(actual - expected)
    if missing or unknown:
        details: list[str] = []
        if missing:
            details.append(f"missing {', '.join(missing)}")
        if unknown:
            details.append(f"unknown {', '.join(unknown)}")
        raise ManifestError(f"{label} keys are not canonical: {'; '.join(details)}")


def _require_table(manifest: dict[str, Any], key: str) -> dict[str, Any]:
    value = manifest[key]
    if type(value) is not dict:
        raise ManifestError(f"[{key}] must be a table")
    return value


def _require_canonical_values(
    table: dict[str, Any], expected: dict[str, str | int], label: str
) -> None:
    _require_exact_keys(table, frozenset(expected), label)
    for key, canonical in expected.items():
        value = table[key]
        if type(value) is not type(canonical) or value != canonical:
            raise ManifestError(f"{label}.{key} must be exactly {canonical!r}")


def validate_manifest_schema(manifest: Any) -> dict[str, Any]:
    if type(manifest) is not dict:
        raise ManifestError("manifest root must be a table")
    _require_exact_keys(manifest, TOP_LEVEL_KEYS, "manifest")
    if type(manifest["schema_version"]) is not int or manifest["schema_version"] != 1:
        raise ManifestError("schema_version must be the integer 1")

    game = _require_table(manifest, "game")
    machine = _require_table(manifest, "machine")
    input_table = _require_table(manifest, "input")
    _require_canonical_values(game, CANONICAL_GAME, "game")
    _require_canonical_values(machine, CANONICAL_MACHINE, "machine")
    _require_exact_keys(input_table, INPUT_KEYS, "input")

    for key, canonical in CANONICAL_INPUT.items():
        value = input_table[key]
        if type(value) is not str or value != canonical:
            raise ManifestError(f"input.{key} must be exactly {canonical!r}")

    status_value = input_table["status"]
    if type(status_value) is not str or status_value not in {"available", "invalid"}:
        raise ManifestError("input.status must be exactly 'available' or 'invalid'")
    if type(input_table["byte_size"]) is not int or input_table["byte_size"] < 1:
        raise ManifestError("input.byte_size must be a positive integer")
    digest = input_table["sha256"]
    if type(digest) is not str or not re.fullmatch(r"[0-9a-f]{64}", digest):
        raise ManifestError("input.sha256 must be 64 lowercase hexadecimal digits")
    return manifest


def load_manifest(manifest_path: Path) -> dict[str, Any]:
    try:
        parsed = tomllib.loads(manifest_path.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, tomllib.TOMLDecodeError) as error:
        raise ManifestError(f"cannot read manifest: {error}") from error
    return validate_manifest_schema(parsed)


def validate_cso(source: BinaryIO, physical_size: int) -> CsoInfo:
    if physical_size < CISO_HEADER.size:
        raise ManifestError("CSO is truncated before its 24-byte header")
    source.seek(0)
    header = source.read(CISO_HEADER.size)
    if len(header) != CISO_HEADER.size:
        raise ManifestError("CSO header read was truncated")

    magic, header_size, logical_size, block_size, version, align, reserved = (
        CISO_HEADER.unpack(header)
    )
    if magic != b"CISO":
        raise ManifestError(f"bad CSO magic: expected CISO, found {magic.hex()}")
    if header_size < CISO_HEADER.size or header_size > physical_size:
        raise ManifestError(f"invalid CSO header size {header_size}")
    if version != 1:
        raise ManifestError(f"unsupported CSO version {version}; expected 1")
    if reserved != b"\0\0":
        raise ManifestError("CSO reserved header bytes must be zero")
    if logical_size < 1:
        raise ManifestError("CSO logical size must be positive")
    if block_size < 2048 or block_size & (block_size - 1):
        raise ManifestError("CSO block size must be a power of two and at least 2048")
    if align > 31:
        raise ManifestError("CSO alignment shift must be at most 31")

    block_count = (logical_size + block_size - 1) // block_size
    index_count = block_count + 1
    index_size = index_count * 4
    index_end = header_size + index_size
    if index_end > physical_size:
        raise ManifestError(
            f"CSO index table is truncated: needs {index_end} bytes, file has {physical_size}"
        )

    source.seek(header_size)
    index_bytes = source.read(index_size)
    if len(index_bytes) != index_size:
        raise ManifestError("CSO index table read was truncated")

    previous = -1
    last = -1
    for position, (raw_offset,) in enumerate(struct.iter_unpack("<I", index_bytes)):
        shifted = (raw_offset & 0x7FFFFFFF) << align
        if position == 0 and shifted < index_end:
            raise ManifestError(
                f"CSO first data offset {shifted} overlaps header/index ending at {index_end}"
            )
        if shifted < previous:
            raise ManifestError(
                f"CSO index offsets are not monotonic at entry {position}"
            )
        if shifted > physical_size:
            raise ManifestError(
                f"CSO index entry {position} points past file end: {shifted} > {physical_size}"
            )
        previous = shifted
        last = shifted

    if last > physical_size:
        raise ManifestError("CSO last index offset is outside the physical file")
    return CsoInfo(logical_size, block_size, block_count, header_size, align)


def _same_open_file(before: os.stat_result, after: os.stat_result) -> bool:
    fields = ("st_dev", "st_ino", "st_size", "st_mtime_ns", "st_ctime_ns")
    return all(getattr(before, field, None) == getattr(after, field, None) for field in fields)


def _copy_and_hash(source: BinaryIO, destination: BinaryIO | None) -> tuple[int, str]:
    source.seek(0)
    digest = hashlib.sha256()
    count = 0
    while True:
        chunk = source.read(1024 * 1024)
        if not chunk:
            break
        digest.update(chunk)
        count += len(chunk)
        if destination is not None:
            destination.write(chunk)
    return count, digest.hexdigest()


def _write_contract(
    contract_path: Path, materialized_path: Path, size: int, digest: str, cso: CsoInfo
) -> None:
    contract_parent = contract_path.parent.resolve()
    materialized = materialized_path.resolve(strict=True)
    if not materialized.is_relative_to(contract_parent):
        raise ManifestError("materialized input must reside beneath the contract directory")
    relative_materialized = materialized.relative_to(contract_parent).as_posix()
    payload = {
        "schema_version": 1,
        "format": "cso",
        "hash_algorithm": "sha256",
        "sha256": digest,
        "byte_size": size,
        "materialized_path": relative_materialized,
        "cso": {
            "logical_size": cso.logical_size,
            "block_size": cso.block_size,
            "block_count": cso.block_count,
        },
    }
    contract_parent.mkdir(parents=True, exist_ok=True)
    handle, temporary_name = tempfile.mkstemp(prefix=".verified-input-", dir=contract_parent)
    try:
        with os.fdopen(handle, "w", encoding="utf-8", newline="\n") as output:
            json.dump(payload, output, indent=2, sort_keys=True)
            output.write("\n")
            output.flush()
            os.fsync(output.fileno())
        os.replace(temporary_name, contract_path)
    except BaseException:
        try:
            os.unlink(temporary_name)
        except FileNotFoundError:
            pass
        raise


def verify_and_materialize(
    manifest_path: Path,
    materialize_dir: Path | None = None,
    contract_path: Path | None = None,
) -> VerifiedInput:
    manifest_path = manifest_path.resolve(strict=True)
    manifest = load_manifest(manifest_path)
    input_table = manifest["input"]
    repository_root = manifest_path.parent.resolve()
    relative_path = Path(input_table["path"])
    input_candidate = repository_root / relative_path
    if input_candidate.is_symlink():
        raise ManifestError("selected input must not be a symlink")
    input_path = input_candidate.resolve(strict=True)
    if not input_path.is_relative_to(repository_root):
        raise ManifestError("input.path escapes the repository root")
    if input_path.is_symlink() or not input_path.is_file():
        raise ManifestError("selected input must be a non-symlink regular file")
    if contract_path is not None and materialize_dir is None:
        raise ManifestError("a contract requires --materialize-dir")
    if materialize_dir is not None:
        materialize_dir = materialize_dir.resolve()
    if contract_path is not None:
        contract_path = contract_path.resolve()
        if not materialize_dir.is_relative_to(contract_path.parent):
            raise ManifestError(
                "materialize directory must reside beneath the contract directory"
            )

    temporary_path: Path | None = None
    destination_handle: BinaryIO | None = None
    try:
        with input_path.open("rb", buffering=0) as source:
            before = os.fstat(source.fileno())
            if not stat.S_ISREG(before.st_mode):
                raise ManifestError("selected input handle is not a regular file")
            if before.st_size != input_table["byte_size"]:
                raise ManifestError(
                    f"size mismatch: expected {input_table['byte_size']}, found {before.st_size}"
                )
            cso = validate_cso(source, before.st_size)
            if input_table["status"] != "available":
                raise ManifestError("game.toml marks the selected input invalid/unavailable")

            if materialize_dir is not None:
                materialize_dir.mkdir(parents=True, exist_ok=True)
                descriptor, temporary_name = tempfile.mkstemp(
                    prefix=".cso-snapshot-", dir=materialize_dir
                )
                temporary_path = Path(temporary_name)
                destination_handle = os.fdopen(descriptor, "w+b", buffering=0)

            count, digest = _copy_and_hash(source, destination_handle)
            after = os.fstat(source.fileno())
            if not _same_open_file(before, after) or count != before.st_size:
                raise ManifestError("source changed while its verified snapshot was materialized")
            if digest != input_table["sha256"]:
                raise ManifestError(
                    f"SHA-256 mismatch: expected {input_table['sha256']}, found {digest}"
                )

            materialized_path: Path | None = None
            if destination_handle is not None and temporary_path is not None:
                destination_handle.flush()
                os.fsync(destination_handle.fileno())
                destination_handle.close()
                destination_handle = None
                materialized_path = materialize_dir / f"{digest}.cso"
                if materialized_path.is_symlink():
                    materialized_path.unlink()
                elif materialized_path.exists():
                    materialized_path.chmod(stat.S_IWRITE | stat.S_IREAD)
                os.replace(temporary_path, materialized_path)
                temporary_path = None
                materialized_path.chmod(stat.S_IREAD)

            resolved_contract: Path | None = None
            if contract_path is not None:
                if materialized_path is None:
                    raise ManifestError("contract creation requires a materialized input")
                resolved_contract = contract_path
                _write_contract(resolved_contract, materialized_path, count, digest, cso)

            return VerifiedInput(
                relative_path, count, digest, materialized_path, resolved_contract
            )
    except FileNotFoundError as error:
        raise ManifestError(f"selected input is missing: {relative_path}") from error
    finally:
        if destination_handle is not None:
            destination_handle.close()
        if temporary_path is not None:
            try:
                temporary_path.unlink()
            except FileNotFoundError:
                pass


def check_contract(contract_path: Path) -> VerifiedInput:
    contract_path = contract_path.resolve(strict=True)
    try:
        contract = json.loads(contract_path.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        raise ManifestError(f"cannot read verified-input contract: {error}") from error
    expected_keys = {
        "schema_version",
        "format",
        "hash_algorithm",
        "sha256",
        "byte_size",
        "materialized_path",
        "cso",
    }
    if type(contract) is not dict or set(contract) != expected_keys:
        raise ManifestError("verified-input contract keys are not canonical")
    if contract["schema_version"] != 1 or type(contract["schema_version"]) is not int:
        raise ManifestError("contract schema_version must be the integer 1")
    if contract["format"] != "cso" or contract["hash_algorithm"] != "sha256":
        raise ManifestError("contract format/hash algorithm is not canonical")
    digest = contract["sha256"]
    size = contract["byte_size"]
    relative = contract["materialized_path"]
    if type(digest) is not str or not re.fullmatch(r"[0-9a-f]{64}", digest):
        raise ManifestError("contract SHA-256 is invalid")
    if type(size) is not int or size < 1 or type(relative) is not str:
        raise ManifestError("contract size/path is invalid")
    relative_path = Path(relative)
    if relative_path.is_absolute() or ".." in relative_path.parts:
        raise ManifestError("contract materialized_path must stay beneath the contract")
    materialized_candidate = contract_path.parent / relative_path
    if materialized_candidate.is_symlink():
        raise ManifestError("contract materialized input must not be a symlink")
    materialized = materialized_candidate.resolve(strict=True)
    if not materialized.is_relative_to(contract_path.parent.resolve()):
        raise ManifestError("contract materialized_path escapes its directory")
    if materialized.name != f"{digest}.cso":
        raise ManifestError("materialized filename is not content-addressed by contract SHA-256")

    cso_contract = contract["cso"]
    if type(cso_contract) is not dict or set(cso_contract) != {
        "logical_size",
        "block_size",
        "block_count",
    }:
        raise ManifestError("contract CSO geometry keys are not canonical")
    if any(type(value) is not int or value < 1 for value in cso_contract.values()):
        raise ManifestError("contract CSO geometry values must be positive integers")

    with materialized.open("rb", buffering=0) as source:
        before = os.fstat(source.fileno())
        if before.st_size != size:
            raise ManifestError("materialized input size does not match contract")
        cso = validate_cso(source, before.st_size)
        count, actual_digest = _copy_and_hash(source, None)
        after = os.fstat(source.fileno())
    if not _same_open_file(before, after) or count != size:
        raise ManifestError("materialized input changed while checking its contract")
    if actual_digest != digest:
        raise ManifestError("materialized input digest does not match contract")
    if cso_contract != {
        "logical_size": cso.logical_size,
        "block_size": cso.block_size,
        "block_count": cso.block_count,
    }:
        raise ManifestError("materialized CSO geometry does not match contract")
    return VerifiedInput(relative_path, size, digest, materialized, contract_path)


def main() -> int:
    script_path = portable_path(__file__)
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", default=str(script_path.parents[1] / "game.toml"))
    parser.add_argument("--materialize-dir")
    parser.add_argument("--contract")
    parser.add_argument("--check-contract")
    arguments = parser.parse_args()
    try:
        if arguments.check_contract:
            result = check_contract(portable_path(arguments.check_contract))
            print(
                f"verified contract {result.contract_path}: "
                f"{result.byte_size} bytes, sha256={result.sha256}"
            )
        else:
            materialize_dir = (
                portable_path(arguments.materialize_dir)
                if arguments.materialize_dir
                else None
            )
            contract_path = portable_path(arguments.contract) if arguments.contract else None
            result = verify_and_materialize(
                portable_path(arguments.manifest), materialize_dir, contract_path
            )
            suffix = (
                f", materialized={result.materialized_path}, contract={result.contract_path}"
                if result.materialized_path
                else ""
            )
            print(
                f"verified {result.relative_path}: {result.byte_size} bytes, "
                f"sha256={result.sha256}{suffix}"
            )
    except (ManifestError, OSError) as error:
        print(f"input verification failed: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
