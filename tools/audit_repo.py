#!/usr/bin/env python3
"""Fail closed unless the thin game repository contains only reviewed source and pinned artwork."""

from __future__ import annotations

import argparse
import ast
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys
import tomllib
import unicodedata


ALLOWED_FILES = frozenset(
    {
        ".gitattributes",
        ".gitignore",
        ".github/raid-discord.png",
        "CMakeLists.txt",
        "LICENSE",
        "LICENSES/GPL-3.0.txt",
        "LICENSING.md",
        "README.md",
        "recompile-coverage.json",
        "mods/plans.json",
        "src/mods/mhx_runtime_hooks.cpp",
        "docs/images/mhx-internal-4x.png",
        "docs/images/mhx-launcher.png",
        "docs/images/mhx-native-1x.png",
        "docs/images/mhx-ultrawide-21x9.png",
        "docs/images/mhx-widescreen.png",
        "game.toml",
        "mods/catalog.json",
        "assets/README.md",
        "assets/boxart.jpg",
        "assets/buster.ico",
        "mods/preloaded/packages/mhx.enhancement.widescreen/1.0.0/manifest.toml",
        "psprecomp.pin",
        "seeds/README.md",
        "seeds/entrypoints.toml",
        "src/mods/README.md",
        "src/mods/mhx_image_admission.h",
        "src/mods/mhx_widescreen.h",
        "src/mods/mhx_loading.h",
        "tests/mhx_image_digest_contract.cpp",
        "tests/mhx_loading_contract.cpp",
        "tests/mhx_background_contract.cpp",
        "tests/mhx_activation_contract.cpp",
        "tests/mhx_boundary_contract.cpp",
        "tests/mhx_chill_sky_contract.cpp",
        "tests/mhx_dialogue_contract.cpp",
        "tests/mhx_warning_contract.cpp",
        "tests/mhx_pause_contract.cpp",
        "tests/mhx_boomer_sky_contract.cpp",
        "tests/mhx_encounter_contract.cpp",
        "tests/mhx_entry_contract.cpp",
        "tests/mhx_escape_presentation_contract.cpp",
        "tests/mhx_launch_sky_contract.cpp",
        "tests/mhx_pause_layout_contract.cpp",
        "tests/mhx_paused_upload_contract.cpp",
        "tests/mhx_spark_backdrop_contract.cpp",
        "tests/mhx_spark_detail_contract.cpp",
        "tests/mhx_sting_contract.cpp",
        "tests/mhx_storm_cloud_contract.cpp",
        "tests/mhx_storm_respawn_contract.cpp",
        "tests/mhx_storm_sky_contract.cpp",
        "tests/mhx_widescreen_contract.cpp",
        "tests/test_repo_purity.py",
        "tools/audit_repo.py",
        "tools/mhx_widescreen.py",
    }
)
OPTIONAL_FILES = frozenset({'.gitmodules'})
ENGINE_MODULE = r'\s*\[submodule "engine"\]\s+path\s*=\s*engine\s+url\s*=\s*https://github\.com/mstan/pspllr(?:\.git)?\s*'
REVIEWED_ARTWORK = {
    ".github/raid-discord.png": (573522, "859a33c989d49f72b704fa9fabacddf202ad0188522ca42a4cd742dbfc055e87"),
    "assets/boxart.jpg": (96252, "1dcaabefae73dcedb6ce0d0b8cd9faee1c47d67b47dac758e0f732d8226e8381"),
    "assets/buster.ico": (213190, "d59e5c267c31c3106904266dfe6c6ed0fe0f091ee06b2524f53f1dd997cca60c"),
    # README screenshots captured from the recompiled game; reviewed by identity.
    "docs/images/mhx-internal-4x.png": (310087, "43442f569916d7c6e7caa1fc8231f04afe197ce9b3e1b59f263c07ead3bf8294"),
    "docs/images/mhx-launcher.png": (141539, "a6c0bc716ccd7f0a4c59c83df3f41ce315d2a7ec631837cac34dc30112c9ad0a"),
    "docs/images/mhx-native-1x.png": (61735, "1fe31dc137480079310a8a6ecd0d0d06be0c7302840b23813512f5a2aac568f5"),
    "docs/images/mhx-ultrawide-21x9.png": (1251805, "96c77b8d2b295eed17d9889e5e75f5b1fd19087ac23be592cb086ed28b657f0e"),
    "docs/images/mhx-widescreen.png": (875139, "8097151e8b9d239ff8704985880d3817c14fc2e4269e503a502c8cad37d5460c"),
}
MAX_TEXT_SIZE = 256 * 1024
WINDOWS_ABSOLUTE = re.compile(r"^[A-Za-z]:[\\/]")
BINARY_PREFIXES = (b"CISO", b"\x7fELF", b"\0PBP", b"PK\x03\x04")


class PurityError(RuntimeError):
    """Raised when repository contents violate the thin-repo policy."""


def portable_path(raw_path: str | os.PathLike[str]) -> Path:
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
            raise PurityError(
                f"ambiguous Cygwin managed-name byte U+{codepoint:04X} in path"
            )
        if category.startswith("C"):
            raise PurityError(
                f"control/private-use character U+{codepoint:04X} is forbidden in paths"
            )
        normalized.append(character)
    text = "".join(normalized)
    if decoded_drive_colon and not WINDOWS_ABSOLUTE.match(text):
        raise PurityError("managed-name drive colon is not followed by an absolute path")

    if os.name == "posix" and WINDOWS_ABSOLUTE.match(text):
        try:
            conversion = subprocess.run(
                ["cygpath", "-u", "--", text],
                check=True,
                capture_output=True,
                text=True,
            )
        except (OSError, subprocess.CalledProcessError, subprocess.TimeoutExpired) as error:
            raise PurityError(f"cannot normalize Windows path {text!r}: {error}") from error
        text = conversion.stdout.strip()
    elif os.name == "posix":
        text = text.replace("\\", "/")
    path = Path(text)
    if not path.is_absolute():
        path = Path.cwd() / path
    return path.resolve()


def _git(root: Path, *arguments: str) -> bytes:
    try:
        return subprocess.run(
            ["git", "-C", str(root), *arguments],
            check=True,
            capture_output=True,
        ).stdout
    except subprocess.TimeoutExpired as error:
        raise PurityError(
            "git inventory request timed out"
        ) from error
    except (OSError, subprocess.CalledProcessError) as error:
        raise PurityError(f"git inventory failed: {error}") from error


def _paths(output: bytes) -> set[str]:
    return {
        item.decode("utf-8", "strict").replace("\\", "/")
        for item in output.split(b"\0")
        if item
    }


def _validate_payload(path: str, data: bytes, source: str) -> None:
    if path in REVIEWED_ARTWORK:
        size, digest = REVIEWED_ARTWORK[path]
        if len(data) != size or hashlib.sha256(data).hexdigest() != digest:
            raise PurityError(f"{source} {path} reviewed artwork identity mismatch")
        return
    _validate_text(path, data, source)


def _validate_text(path: str, data: bytes, source: str) -> None:
    if len(data) > MAX_TEXT_SIZE:
        raise PurityError(f"{source} {path} exceeds the {MAX_TEXT_SIZE}-byte text limit")
    if data.startswith(BINARY_PREFIXES):
        raise PurityError(f"{source} {path} begins with a binary/game-content signature")
    if b"\0" in data:
        raise PurityError(f"{source} {path} contains NUL bytes")
    try:
        text = data.decode("utf-8", "strict")
    except UnicodeDecodeError as error:
        raise PurityError(f"{source} {path} is not UTF-8 text") from error
    forbidden_controls = [
        character
        for character in text
        if ord(character) < 32 and character not in "\t\n\r"
    ]
    if forbidden_controls:
        raise PurityError(f"{source} {path} contains binary control characters")
    if path == '.gitmodules' and not re.fullmatch(ENGINE_MODULE, text):
        raise PurityError('engine submodule must use its canonical repository')
    if path.endswith(".py"):
        try:
            ast.parse(text, filename=path)
        except SyntaxError as error:
            raise PurityError(f"{source} {path} is not valid Python: {error}") from error
    if path.endswith(".toml"):
        try:
            tomllib.loads(text)
        except tomllib.TOMLDecodeError as error:
            raise PurityError(f"{source} {path} is not valid TOML: {error}") from error


def audit(root: Path) -> None:
    root = root.resolve(strict=True)
    if not (root / ".git").exists():
        raise PurityError(f"not a Git repository: {root}")
    try:
        top_level_names = [entry.name for entry in os.scandir(root)]
    except OSError as error:
        raise PurityError(f"cannot inspect repository root: {error}") from error
    for name in top_level_names:
        if re.fullmatch(r"[A-Za-z]:", name):
            raise PurityError(
                "repository root contains an ambiguous managed drive-like "
                "entry; refusing Git traversal"
            )
        for character in name:
            if unicodedata.category(character).startswith("C"):
                raise PurityError(
                    "repository root contains an ambiguous control/private-use "
                    f"entry U+{ord(character):04X}; refusing Git traversal"
                )
    visible = _paths(
        _git(root, "ls-files", "-z", "--cached", "--others", "--exclude-standard")
    )
    stage_records = _git(root, "ls-files", "--stage", "-z").split(b"\0")
    links = {}
    for record in stage_records:
        if not record:
            continue
        metadata, raw_path = record.split(b"\t", 1)
        mode, object_id, stage = metadata.decode('ascii').split()
        path = raw_path.decode('utf-8', 'strict').replace('\\', '/')
        if mode == '160000' and path == 'engine' and stage == '0':
            links[path] = object_id
        elif stage != '0' or mode not in {'100644', '100755'}:
            raise PurityError(f'index entry {path} is not an ordinary stage-0 file')
    if links:
        modules = root / '.gitmodules'
        if not modules.is_file() or modules.is_symlink():
            raise PurityError('engine gitlink needs ordinary .gitmodules')
        text = modules.read_text(encoding='utf-8')
        if not re.fullmatch(ENGINE_MODULE, text):
            raise PurityError('engine submodule must use its canonical repository')
        pins = re.findall(r'^sha = ([0-9a-f]{40})$', (root/'psprecomp.pin').read_text(), re.M)
        if pins != [links['engine']]:
            raise PurityError('engine gitlink and psprecomp.pin disagree')
    missing = sorted(ALLOWED_FILES - visible)
    forbidden = sorted(visible - ALLOWED_FILES - OPTIONAL_FILES - links.keys())
    if missing or forbidden:
        details: list[str] = []
        if missing:
            details.append(f"missing required files: {', '.join(missing)}")
        if forbidden:
            details.append(f"forbidden tracked/staged/unignored files: {', '.join(forbidden)}")
        raise PurityError("; ".join(details))

    tracked = _paths(_git(root, "ls-files", "-z", "--cached"))
    for relative in sorted(ALLOWED_FILES | (visible & OPTIONAL_FILES)):
        worktree_path = root / relative
        if worktree_path.is_symlink() or not worktree_path.is_file():
            raise PurityError(f"worktree entry {relative} is not a non-symlink regular file")
        _validate_payload(relative, worktree_path.read_bytes(), "worktree")
        if relative in tracked:
            index_data = _git(root, "show", f":{relative}")
            _validate_payload(relative, index_data, "index")


def main() -> int:
    script_path = portable_path(__file__)
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", default=str(script_path.parents[1]))
    arguments = parser.parse_args()
    try:
        root = portable_path(arguments.root)
        audit(root)
    except (PurityError, OSError, UnicodeError, subprocess.SubprocessError) as error:
        print(f"repository purity audit failed: {error}", file=sys.stderr)
        return 1
    print(f"repository purity audit passed: {root}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
