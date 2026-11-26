#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Validate qualified external inputs, then run their pinned platform build entry."""
from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path, PurePosixPath
import re
import stat
import shutil
import subprocess
import sys
import tomllib

ROOT = Path(__file__).resolve().parents[1]
AOT = "Core/MIPS/NativeXmbAot.inl"


class CheckpointError(ValueError):
    pass


def manifest():
    value = tomllib.loads((ROOT / "game.toml").read_text(encoding="utf-8"))
    if value.get("schema_version") != 2 or value["input"]["format"] != "iso":
        raise CheckpointError("unsupported checkpoint manifest")
    return value


def engine_pin():
    pins = re.findall(r"^sha = ([0-9a-f]{40})$", (ROOT / "psprecomp.pin").read_text(), re.M)
    if len(pins) != 1:
        raise CheckpointError("expected exactly one engine checkpoint pin")
    return pins[0]


def regular(path: Path):
    # Reject links before resolve(), including Windows directory junctions.
    for part in (path, *path.parents):
        info = part.lstat()
        if stat.S_ISLNK(info.st_mode) or getattr(info, "st_file_attributes", 0) & 0x400:
            raise CheckpointError(f"linked/reparse input: {part}")
    info = path.stat()
    if not stat.S_ISREG(info.st_mode):
        raise CheckpointError(f"not a regular input: {path}")
    return info


def verify_file(path: Path, expected: dict):
    info = regular(path)
    if type(expected.get("bytes")) is not int or info.st_size != expected["bytes"]:
        raise CheckpointError(f"input size mismatch: {path}")
    with path.open("rb") as stream:
        before = os.fstat(stream.fileno())
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
        after = os.fstat(stream.fileno())
    if (before.st_size, before.st_mtime_ns) != (after.st_size, after.st_mtime_ns):
        raise CheckpointError(f"input changed while hashing: {path}")
    if digest != expected["sha256"]:
        raise CheckpointError(f"input SHA256 mismatch: {path}")


def validate_identity(identity: dict, qualified: dict, platform: str = 'windows'):
    if identity.get("pspllr_source_commit") != qualified["build_origin"] or identity.get("runtime_build_source_commit") != qualified["build_origin"]:
        raise CheckpointError("qualified build origin mismatch")
    exe = identity.get("executable", {})
    if (exe.get("sha256"), exe.get("bytes")) != (qualified["executable_sha256"], qualified["executable_bytes"]):
        raise CheckpointError("qualified executable origin mismatch")
    selected = identity.get("selected_backends", {})
    for key in ("cpu", "atrac", "movie", "model", "jit", "ir", "loading", "image_digest"):
        if type(selected.get(key)) is not type(qualified[key]) or selected.get(key) != qualified[key]:
            raise CheckpointError(f"qualified backend mismatch: {key}")
    expected_host = 'owned-win32-window' if platform == 'windows' else 'owned-sdl3-linux-window'
    if selected.get("host") != expected_host or selected.get("playtest_diagnostics") != "pspllr-playtest-diagnostics-v1":
        raise CheckpointError("qualified window/diagnostic selection mismatch")
    if platform == 'linux' and selected.get('graphics') != 'opengl':
        raise CheckpointError('qualified Linux graphics selection mismatch')
    if identity.get("static_instructions") != qualified["aot_sites"] or identity.get("cpu_source_sha256") != qualified["aot_sha256"]:
        raise CheckpointError("qualified AOT identity mismatch")
    rows = identity.get("frozen_runtime_sources", [])
    if len(rows) != qualified["frozen_sources"]:
        raise CheckpointError("qualified frozen source count mismatch")
    seen = set()
    for row in rows:
        name = row["relative"]
        path = PurePosixPath(name)
        if not name or "\\" in name or ":" in name or path.is_absolute() or any(p in (".", "..") for p in name.split("/")) or name.casefold() in seen:
            raise CheckpointError("unsafe or duplicate frozen source path")
        seen.add(name.casefold())
        if type(row.get("bytes")) is not int or not 0 < row["bytes"] <= 64 * 1024 * 1024 or not re.fullmatch(r"[0-9a-f]{64}", row.get("sha256", "")):
            raise CheckpointError("invalid frozen source pin")
    aot = [row for row in rows if row["relative"] == AOT]
    if len(aot) != 1 or aot[0]["sha256"] != qualified["aot_sha256"]:
        raise CheckpointError("qualified AOT source pin mismatch")
    return rows


def validate_source(source: Path, config: dict, platform: str = 'windows'):
    if platform not in ('windows', 'linux'):
        raise CheckpointError('unsupported source platform')
    qualified = config['qualified' if platform == 'windows' else 'qualified_linux']
    source = source.absolute()
    identity_file = source / "build-identity.json"
    # Inspect the raw spelling's file and ancestors before resolve() could hide
    # a symlink/junction, then enforce containment on the actual physical path.
    size = regular(identity_file).st_size
    source = source.resolve(strict=True)
    if source.is_relative_to(ROOT.resolve(strict=True)):
        raise CheckpointError("keep private corresponding source outside this thin repository")
    identity_file = source / "build-identity.json"
    if size > 262144:
        raise CheckpointError("oversized source identity")
    verify_file(identity_file, {"bytes": qualified["build_identity_bytes"],
                                "sha256": qualified["build_identity_sha256"]})
    identity = json.loads(identity_file.read_bytes())
    rows = validate_identity(identity, qualified, platform)
    script = source / ('Build.cmd' if platform == 'windows' else 'Build.sh')
    verify_file(script, {"bytes": qualified["build_script_bytes"], "sha256": qualified["build_script_sha256"]})
    # Check the executable-specific generated code first. Wrong AOT cannot be
    # hidden behind missing unrelated files in a partial copied source tree.
    for row in sorted(rows, key=lambda row: row["relative"] != AOT):
        verify_file(source / "runtime" / row["relative"], row)
    return dict(source=str(source), build_origin=identity["runtime_build_source_commit"],
                frozen_sources=len(rows), aot_sha256=qualified["aot_sha256"], platform=platform)


def verify_image(image: Path, config: dict):
    row = config["input"]
    verify_file(image.absolute(), {"bytes": row["byte_size"], "sha256": row["sha256"]})
    return dict(path=str(image.absolute()), sha256=row["sha256"], bytes=row["byte_size"],
                disc_id=config["game"]["disc_id"], disc_version=config["game"]["disc_version"])


def prepare_migration(source: Path, output: Path):
    """Keep admitted kit immutable; use the exact pinned engine's adapter."""
    source = source.resolve(strict=True)
    output = output.absolute().resolve()
    if output.exists() or output.is_relative_to(source) or source.is_relative_to(output) or output.is_relative_to(ROOT.resolve()):
        raise CheckpointError('use a fresh output outside the input kit and game repository')
    engine = ROOT / 'engine'
    revision = subprocess.check_output(['git', '-C', str(engine), 'rev-parse', 'HEAD'], text=True).strip()
    if revision != engine_pin():
        raise CheckpointError('initialize the exact engine submodule before building')
    adapter = engine / 'tools/pspref/pspllr_shared_services.py'
    spec = importlib.util.spec_from_file_location('mhx_shared_persistence', adapter)
    if not spec or not spec.loader:
        raise CheckpointError('missing pinned engine adapter')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    files = module.apply({}, source / 'runtime')
    shutil.copytree(source, output)
    rows = []
    for name, data in files.items():
        path = output / 'runtime' / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        rows.append(dict(path=name, bytes=len(data), sha256=hashlib.sha256(data).hexdigest()))
    (output / 'shared-services.json').write_text(json.dumps(dict(
        engine=revision, core=module.CORE_REVISION, original_source=str(source), files=rows), indent=2)+'\n')
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, help="external private package's Source folder")
    parser.add_argument("--image", type=Path, help="external owned USA v1.01 ISO; never copied")
    parser.add_argument('--platform', choices=('windows', 'linux'), default='windows' if os.name == 'nt' else 'linux',
                        help='source platform to verify/rebuild (default: current host)')
    parser.add_argument("--verify-only", action="store_true", help="read-only validation; no compiler/app launch")
    parser.add_argument('--output', type=Path, help='fresh private corresponding-source build folder outside the repository')
    args = parser.parse_args()
    try:
        if not args.source and not args.image:
            raise CheckpointError("supply --source and/or --image")
        if not args.verify_only and not args.source:
            raise CheckpointError("building requires --source; input verification uses --verify-only")
        if not args.verify_only and not args.output:
            raise CheckpointError('building the current engine requires --output; the admitted input kit remains unchanged')
        config = manifest()
        report = dict(engine_repository=config["engine"]["repository"], engine_checkpoint=engine_pin(),
                      source=validate_source(args.source, config, args.platform) if args.source else None,
                      image=verify_image(args.image, config) if args.image else None)
        print(json.dumps(dict(status="VERIFIED_INPUTS_ONLY", **report)), flush=True)
        if args.verify_only:
            return 0
        if args.platform == 'linux':
            if sys.platform != 'linux':
                raise CheckpointError('the supplied Linux source rebuild requires a native Linux host')
        elif os.name != "nt":
            raise CheckpointError("the supplied qualified application rebuild requires Windows/MSVC")
        build_source = prepare_migration(args.source, args.output)
        if args.platform == 'linux':
            return subprocess.call(['bash', str(build_source / 'Build.sh')], cwd=build_source)
        cmd = r"C:\Windows\System32\cmd.exe"
        env = dict(os.environ, MHX_BUILD_SCRIPT=str(build_source / "Build.cmd"))
        # Delegate the exact hash-admitted script; no new generation/build API.
        return subprocess.call(f'"{cmd}" /d /v:off /s /c ""%MHX_BUILD_SCRIPT%""',
                               executable=cmd, cwd=build_source, env=env)
    except (ValueError, OSError, KeyError, TypeError, subprocess.CalledProcessError) as error:
        print(f"checkpoint validation failed: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
